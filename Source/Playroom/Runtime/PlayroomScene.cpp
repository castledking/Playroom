#include "Runtime/PlayroomScene.h"
#include "Core/Frame.h"
#include "Runtime/JadeLamp.h"
#include "Runtime/TrackSurface.h"
#include "Core/Rail.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
FVector Position(play::Vec3 P)
{
    return {P.x, P.y, P.z};
}
constexpr uint32 InvalidBit = 1u << 26;
constexpr uint32 MovingBit = 1u << 27;
constexpr uint32 PreviewBit = 1u << 28;
constexpr uint32 AuthoredBit = 1u << 29;
constexpr uint32 MarkerBit = 1u << 30;
constexpr uint32 LitBit = 1u << 31;
} // namespace

UPlayroomScene::UPlayroomScene()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Primitives.Add(Cube.Object);
    Primitives.Add(Cylinder.Object);
    Primitives.Add(Sphere.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> DefaultMat(
        TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Surface = DefaultMat.Object;
}

UPointLightComponent* UPlayroomScene::Light(FVector Pos, FLinearColor Color, float Power, float Radius, bool bShadows)
{
    auto* Lamp = NewObject<UPointLightComponent>(GetOwner());
    Lamp->SetupAttachment(this);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetRelativeLocation(Pos);
    Lamp->SetLightColor(Color);
    Lamp->SetAttenuationRadius(Radius);
    Lamp->SetIntensityUnits(ELightUnits::Lumens);
    Lamp->SetIntensity(Power);
    Lamp->SetSourceRadius(22.f);
    Lamp->SetCastShadows(bShadows);
    Lamp->RegisterComponent();
    return Lamp;
}

void UPlayroomScene::LightRoom(const play::Room& Room)
{
    for (const auto& Pair : MeshOverrides)
    {
        if (Pair.Value)
        {
            OverrideIndices.Add(Pair.Key, uint32(Primitives.Add(Pair.Value)));
        }
    }
    // Material generation is an editor-only setup step; retain a basic-shape fallback.
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Playroom/M_Surface.M_Surface")))
    {
        Surface = Material;
    }
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Playroom/M_Preview.M_Preview")))
    {
        Ghost = Material;
    }
    TrackFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Playroom/M_Track.M_Track"));
    LampFinish = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Playroom/M_Lamp.M_Lamp"));
    LampGlass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Playroom/M_JadeGlass.M_JadeGlass"));
    Light(Position(Room.mainLight()), {1, .83f, .65f}, 3200, 830, true);
    Light(Position(Room.wingLight()), {1, .83f, .65f}, 1650, 535, true);
    Light(Position(Room.windowLight()), {.84f, .92f, 1}, 570, 600, false);
    Light({-65, 90, 211}, {1, .82f, .57f}, 520, 305, true);
    Light({Room.stairCenterX(), Room.stairFoot() + 95, 273}, {1, .84f, .64f}, 510, 265, true);
    Light({-40, Room.shortWall(), Room.closetHeight + 190}, {1, .86f, .65f}, 800, 440, true);
    Light(Position(Room.closetLight()), {1, .81f, .58f}, 600, 290, true);
    // Warm reflected light reaches the dry floor beyond the inside corner.
    Light({Room.stairCenterX(), Room.shortWall() + 69, Room.closetHeight - 48},
          {1, .84f, .67f}, 185, 290, true);
    Light({Room.stairCenterX(), Room.shortWall() - 3.75 * Room.stairRun(), 44},
          {1, .84f, .69f}, 18, 176, true);
    // Approximate diffuse wall bounce for the small vertical faces of the railway.
    Light({Room.depth * .66, Room.width * .82, 115}, {1, .86f, .74f}, 550, 680, false);
    for (double Side : {.13, .87})
    {
        Light({Room.depth * Side, Room.shortWall() * .56, 110}, {1, .91f, .82f}, 620, 650, false);
    }
}

void UPlayroomScene::Present(const play::Frame& Frame)
{
    const bool bEdited = Frame.revision != Revision;
    int32 Lamps = 0, DeskCount = 0, BridgeCount = 0;
    TMap<uint32, TArray<FTransform>> Batches;
    for (const auto& Part : Frame.parts)
    {
        if (!Part.moving && !bEdited)
        {
            continue;
        }
        const bool bPreview = Part.id == -2;
        const FTransform Parent(FRotator(Part.pitch, Part.pose.yaw, 0), Position(Part.pose.pos));
        const FTransform Body = Part.roll ? FTransform(FRotator(Part.pitch, Part.pose.yaw, Part.roll),
                                                       Parent.GetLocation()) : Parent;
        if (Part.id == play::Part::lightOverlay)
        {
            // One small pool of light under the arch reflects off passing trains.
            const FVector Bulb = Position(Part.pose.world({play::longRun / 2, 0, play::railRise}));
            if (!BridgeLamps.IsValidIndex(BridgeCount))
            {
                auto* Lamp = Light(Bulb, {1.f, .24f, .64f}, 3.f, 20.f, false);
                Lamp->SetSourceRadius(1.4f);
                BridgeLamps.Add(Lamp);
            }
            auto* Lamp = BridgeLamps[BridgeCount++].Get();
            Lamp->SetRelativeLocation(Bulb);
            Lamp->SetVisibility(true);
        }
        const bool bTableLamp = Part.model == "desk.lamp";
        if (bEdited && !bPreview && (bTableLamp || Part.model == "floorlamp"))
        {
            const auto Local = bTableLamp ? play::Room::lampLight : play::Vec3{0, 0, 144};
            const FVector Bulb = Position(Part.pose.world(Local));
            if (!ReadingLamps.IsValidIndex(Lamps))
            {
                ReadingLamps.Add(Light(Bulb, {1.f, .67f, .34f}, 520, 215, false));
            }
            auto* Glow = ReadingLamps[Lamps++].Get();
            Glow->SetRelativeLocation(Bulb);
            Glow->SetAttenuationRadius(bTableLamp ? 155.f : 215.f);
            Glow->SetSourceRadius(bTableLamp ? 6.f : 22.f);
            Glow->SetIntensity(bTableLamp ? 54.f : 520.f);
        }
        if (!OverrideIndices.IsEmpty() && !Part.model.empty())
        {
            if (const uint32* Index = OverrideIndices.Find(FName(UTF8_TO_TCHAR(Part.model.c_str()))))
            {
                Batches.FindOrAdd(AuthoredBit | *Index | (Part.moving ? MovingBit : 0u)).Add(Body);
                continue;
            }
        }
        // A local track mesh is shared by every instance, including previews.
        // Bridge piers and the other structures stay independent of the deck.
        bool bTrackSurface = false;
        if (Part.rail && TrackFinish)
        {
            const bool bRaised = Part.greenRamp || Part.pose.pos.z >= play::metric::rise - .001;
            const FString Name = FString::Printf(TEXT("%s:%d:%d"), UTF8_TO_TCHAR(Part.rail->key.c_str()),
                                                 int32(bRaised), Part.branch);
            uint32& Index = TrackIndices.FindOrAdd(Name, MAX_uint32);
            if (Index == MAX_uint32)
            {
                if (auto* Mesh = MakeTrackSurface(*Part.rail, bRaised, Part.branch, TrackFinish))
                {
                    Index = uint32(Primitives.Add(Mesh));
                }
                else
                {
                    Index = 0; // Use the primitive recipe if no mesh can be built.
                }
            }
            if (Index)
            {
                uint32 Key = AuthoredBit | Index;
                if (bPreview)
                {
                    Key |= MovingBit | PreviewBit | (Part.valid ? 0u : InvalidBit);
                }
                Batches.FindOrAdd(Key).Add(Parent);
                bTrackSurface = true;
            }
        }
        const bool bJade = bTableLamp && !bPreview && LampFinish;
        if (bJade && bEdited)
        {
            if (!DeskLamps.IsValidIndex(DeskCount))
            {
                auto* Fixture = NewObject<UProceduralMeshComponent>(GetOwner());
                Fixture->SetupAttachment(this);
                Fixture->SetMobility(EComponentMobility::Movable);
                Fixture->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Fixture->SetCanEverAffectNavigation(false);
                Fixture->SetMaterial(0, LampFinish);
                Fixture->SetMaterial(1, LampGlass ? LampGlass.Get() : LampFinish.Get());
                BuildJadeLamp(*Fixture);
                Fixture->RegisterComponent();
                DeskLamps.Add(Fixture);
            }
            DeskLamps[DeskCount++]->SetRelativeTransform(Parent);
            continue;
        }
        for (const auto& Block : *Part.shapes)
        {
            if (bTrackSurface && Block.trackProxy)
            {
                continue;
            }
            const uint32 Form = uint32(Block.form);
            if (!Primitives[Form])
            {
                continue;
            }
            const uint32 Tint = bPreview ? (Part.valid ? 0x49edb0u : 0xff4a38u) : Block.color;
            const uint32 Key = Tint | (Form << 24) | (Part.moving ? MovingBit : 0u) |
                               (bPreview ? PreviewBit : 0u) | (Part.id == -3 ? MarkerBit : 0u) |
                               (Part.id == play::Part::lightOverlay ? LitBit : 0u);
            const FVector Size = Primitives[Form]->GetBounds().BoxExtent * 2.;
            const FTransform Local(FRotator(Block.pitch, Block.yaw, Block.roll), Position(Block.center),
                                   Position(Block.size) / Size);
            Batches.FindOrAdd(Key).Add(Local * (Block.chassis ? Parent : Body));
        }
    }
    // Reuse lights between visits. Never allocate a point light for an idle bridge.
    for (int32 Index = BridgeCount; Index < BridgeLamps.Num(); ++Index)
    {
        BridgeLamps[Index]->SetVisibility(false);
    }
    while (bEdited && DeskLamps.Num() > DeskCount)
    {
        DeskLamps.Pop()->DestroyComponent();
    }
    while (bEdited && ReadingLamps.Num() > Lamps)
    {
        ReadingLamps.Pop()->DestroyComponent();
    }
    for (const auto& Entry : Groups)
    {
        if (!bEdited && !(Entry.Key & MovingBit))
        {
            continue;
        }
        const auto* Batch = Batches.Find(Entry.Key);
        if (Entry.Value->GetInstanceCount() && (!Batch || Batch->Num() != Entry.Value->GetInstanceCount()))
        {
            // UE 5.9 ClearInstances leaves the previous-transform array intact.
            // Reset it before AddInstances seeds the new rows at zero velocity.
            Entry.Value->SetHasPerInstancePrevTransforms(false);
            Entry.Value->ClearInstances();
            PreviousMovingBatches.Remove(Entry.Key);
        }
    }

    for (auto& Batch : Batches)
    {
        const uint32 Key = Batch.Key;
        auto& Group = Groups.FindOrAdd(Key);
        if (!Group)
        {
            Group = NewObject<UInstancedStaticMeshComponent>(GetOwner());
            Group->SetupAttachment(this);
            // Fixed track and support batches can use cached point-light
            // shadows. Rebuilding their render state on edits invalidates the
            // cache. Only the train, door and preview batches move every frame.
            Group->SetMobility((Key & MovingBit) ? EComponentMobility::Movable : EComponentMobility::Stationary);
            Group->SetStaticMesh(Primitives[(Key & AuthoredBit) ? (Key & 0xffffffu) : ((Key >> 24) & 3)]);
            Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->SetCanEverAffectNavigation(false);
            Group->SetCastShadow(!(Key & (PreviewBit | MarkerBit | LitBit)));
            // The preview material is unlit and compensates for exposure. Its
            // translucent color also works as a bright lens above a dark insert.
            UMaterialInterface* Base = (Key & (PreviewBit | LitBit)) && Ghost ? Ghost.Get() : Surface.Get();
            if (Base && (!(Key & AuthoredBit) || (Key & PreviewBit)))
            {
                auto* Dynamic = UMaterialInstanceDynamic::Create(Base, Group.Get());
                const uint32 RGB = (Key & AuthoredBit) ? ((Key & InvalidBit) ? 0xff4a38u : 0x49edb0u) : Key;
                const FColor Tint(uint8(RGB >> 16), uint8(RGB >> 8), uint8(RGB), 255);
                const float Strength = (Key & LitBit) && Ghost ? 2.6f : 1.f;
                Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Tint) * Strength);
                Group->SetMaterial(0, Dynamic);
            }
            Group->RegisterComponent();
        }
        const bool bMoving = (Key & MovingBit) != 0;
        if (!Group->GetInstanceCount())
        {
            Group->SetHasPerInstancePrevTransforms(bMoving);
            Group->AddInstances(Batch.Value, false, false, false);
        }
        else if (bMoving)
        {
            // The component itself never moves. TSR needs each instance's last
            // pose, even on the first stationary frame after a train stops.
            // Layout edits and loads can replace objects at the same indices.
            const auto& Previous = bEdited ? Batch.Value : PreviousMovingBatches.FindChecked(Key);
            Group->BatchUpdateInstancesTransforms(0, Batch.Value, Previous, false, false, false);
        }
        else
        {
            Group->BatchUpdateInstancesTransforms(0, Batch.Value, false, true, true);
        }
        if (bMoving)
        {
            PreviousMovingBatches.Add(Key, MoveTemp(Batch.Value));
        }
    }
    Revision = Frame.revision;
}
