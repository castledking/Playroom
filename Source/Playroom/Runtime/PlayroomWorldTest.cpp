#include "Runtime/PlayroomGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputComponent.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "Runtime/PlayroomScene.h"

// Run with -game so the configured default map, game mode and player all participate.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayroomWorldTest, "Playroom.World.BuildAndRun",
                                 EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FPlayroomWorldTest::RunTest(const FString& Parameters)
{
    APlayerController* Player = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        if (Context.WorldType == EWorldType::Game && Context.World())
        {
            Player = GEngine->GetFirstLocalPlayerController(Context.World());
            break;
        }
    }
    auto* Pawn = Player ? Cast<APlayroomPawn>(Player->GetPawn()) : nullptr;
    if (!TestNotNull(TEXT("Default game possesses the playroom pawn"), Pawn))
    {
        return false;
    }
    auto* Input = Cast<UEnhancedPlayerInput>(Player->PlayerInput);
    auto* Component = Cast<UEnhancedInputComponent>(Pawn->InputComponent);
    if (!TestNotNull(TEXT("Enhanced player input"), Input) || !TestNotNull(TEXT("Enhanced input component"), Component))
    {
        return false;
    }

    // Action injection bypasses the raw axis configuration used by a physical mouse.
    TestEqual(TEXT("Horizontal input uses raw counts"), Input->GetMouseSensitivityX(), 1.f);
    TestEqual(TEXT("Vertical input uses raw counts"), Input->GetMouseSensitivityY(), 1.f);
    const auto* Viewport = Pawn->GetWorld()->GetGameViewport();
    TestTrue(TEXT("Placement material is translucent"),
             Pawn->Scene->Ghost && Pawn->Scene->Ghost->GetBlendMode() == BLEND_Translucent);

    const TArray<UInputComponent*> Stack{Component};
    auto Press = [&](FKey Key, FInputActionValue Value = FInputActionValue(true)) {
        for (const auto& Mapping : Input->GetEnhancedActionMappingsView())
        {
            if (Mapping.Key == Key && Mapping.Action)
            {
                Input->InjectInputForAction(Mapping.Action, Value);
                Input->ProcessInputStack(Stack, 1.f / 60, false);
                Input->ProcessInputStack(Stack, 1.f / 60, false); // Release before repeating a key.
                return true;
            }
        }
        AddError(FString::Printf(TEXT("Missing Enhanced Input mapping for %s"), *Key.ToString()));
        return false;
    };
    Pawn->Tick(1.f / 60);
    TestTrue(TEXT("Title offers the built-in railway"), std::any_of(Pawn->GetPlayroomFrame().hud.begin(),
        Pawn->GetPlayroomFrame().hud.end(), [](const play::Ink& Line) { return Line.text == "Play Grand Tour"; }));
    Press(EKeys::N);
    Pawn->Tick(1.f / 60);
    Press(EKeys::MouseX, FInputActionValue(1.f));
    Pawn->Tick(1.f / 60);
    TestTrue(TEXT("The click capturing the mouse reaches the placement action"),
             Viewport && Viewport->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
    auto InstanceCount = [&]() {
        int32 Count = 0;
        for (const auto* Group : TInlineComponentArray<UInstancedStaticMeshComponent*>(Pawn))
        {
            if (Group->IsRegistered() && Group->GetStaticMesh())
            {
                Count += Group->GetInstanceCount();
            }
        }
        return Count;
    };

    auto FixtureCount = [&]() {
        int32 Count = 0;
        for (auto* Mesh : TInlineComponentArray<UProceduralMeshComponent*>(Pawn))
        {
            if (Mesh->IsRegistered() && Mesh->GetNumSections() && Mesh->GetMaterial(0))
            {
                ++Count;
                TestTrue(TEXT("Lamp fittings remain opaque"), Mesh->GetMaterial(0)->GetBlendMode() == BLEND_Opaque);
                TestTrue(TEXT("Jade glass has its own translucent material"),
                         Mesh->GetMaterial(1) && Mesh->GetMaterial(1)->GetBlendMode() == BLEND_Translucent);
                const auto* Panes = Mesh->GetProcMeshSection(1);
                if (TestNotNull(TEXT("Lamp shade mesh"), Panes))
                {
                    const auto& Vertices = Panes->ProcVertexBuffer;
                    TestTrue(TEXT("All glass vertices let some light through"), !Vertices.IsEmpty() &&
                        std::all_of(Vertices.begin(), Vertices.end(), [](const auto& Vertex) {
                            return Vertex.Color.A > 0 && Vertex.Color.A < 255;
                        }));
                }
            }
        }
        return Count;
    };
    TestEqual(TEXT("A single jade lamp is present"), FixtureCount(), 1);
    const auto& Parts = Pawn->GetPlayroomFrame().parts;
    const auto Lamp = std::find_if(Parts.begin(), Parts.end(), [](const auto& Part) {
        return Part.model == "desk.lamp";
    });
    if (!TestTrue(TEXT("Table lamp is independently selectable"), Lamp != Parts.end()))
    {
        return false;
    }
    const auto LampId = Lamp->id;
    const auto Bulb = Lamp->pose.world(play::Room::lampLight);
    auto HasLightAt = [&](play::Vec3 Position) {
        for (const auto* Light : TInlineComponentArray<UPointLightComponent*>(Pawn))
        {
            if (Light->IsRegistered() && Light->GetRelativeLocation().Equals(FVector(Position.x, Position.y, Position.z)))
            {
                return true;
            }
        }
        return false;
    };
    TestTrue(TEXT("Table lamp light over desktop"), HasLightAt(Bulb));
    if (TestTrue(TEXT("Store writing desk"), Pawn->ReturnToStorage(1)))
    {
        Pawn->Tick(1.f / 60);
        TestEqual(TEXT("Storing the desk leaves the lamp"), FixtureCount(), 1);
        TestTrue(TEXT("Light settles with the lamp"), HasLightAt({Bulb.x, Bulb.y, play::Room::lampLight.z}));
        Pawn->UndoEdit();
        Pawn->Tick(1.f / 60);
    }
    if (TestTrue(TEXT("Store table lamp"), Pawn->ReturnToStorage(LampId)))
    {
        Pawn->Tick(1.f / 60);
        TestEqual(TEXT("Storing the lamp removes its mesh"), FixtureCount(), 0);
        TestFalse(TEXT("Storing the lamp removes its light"), HasLightAt(Bulb));
        Pawn->UndoEdit();
        Pawn->Tick(1.f / 60);
        TestEqual(TEXT("Undo restores the lamp once"), FixtureCount(), 1);
        TestTrue(TEXT("Undo restores the lamp light"), HasLightAt(Bulb));
    }
    const int32 RoomInstances = InstanceCount();
    TestTrue(TEXT("Room geometry registered"), RoomInstances > 0);
    if (!Press(EKeys::MouseY, FInputActionValue(-400.f)))
    {
        return false;
    }
    auto CheckQuickPiece = [&](const FKey& Key, const char* Model) {
        if (!Press(Key) || !Press(EKeys::LeftMouseButton))
        {
            return false;
        }
        Pawn->Tick(1.f / 60);
        const bool Placed = TestTrue(FString::Printf(TEXT("Placed %s"), UTF8_TO_TCHAR(Model)),
                                     !Parts.empty() && Parts.back().model == Model && InstanceCount() > RoomInstances);
        Pawn->UndoEdit();
        Pawn->Tick(1.f / 60);
        return Placed;
    };
    if (!CheckQuickPiece(EKeys::Six, "half") || !CheckQuickPiece(EKeys::Seven, "metric.tower") ||
        !CheckQuickPiece(EKeys::Eight, "metric.strut") || !CheckQuickPiece(EKeys::Nine, "metric.bridge.red") ||
        !CheckQuickPiece(EKeys::Zero, "metric.bridge.blue"))
    {
        return false;
    }
    // Aim with the mapped mouse axes, using the spawned actor's real camera.
    auto AimAt = [&](play::Vec3 Target) {
        const auto Camera = Pawn->GetPlayroomFrame().camera;
        const auto Delta = Target - Camera.pos;
        const double Yaw = play::deg(FMath::Atan2(Delta.y, Delta.x));
        const double Pitch = play::deg(FMath::Asin(Delta.z / Delta.length()));
        Press(EKeys::MouseX, FInputActionValue(float((Yaw - Camera.yaw) / .115)));
        Press(EKeys::MouseY, FInputActionValue(float((Pitch - Camera.pitch) / .115)));
        Pawn->Tick(1.f / 60);
    };
    auto Place = [&](FKey Key, const char* Model) {
        Press(Key);
        Press(EKeys::LeftMouseButton);
        Pawn->Tick(1.f / 60);
        return TestTrue(FString::Printf(TEXT("Clicked to place %s"), UTF8_TO_TCHAR(Model)),
                        !Parts.empty() && Parts.back().model == Model);
    };
    const auto Original = Pawn->GetPlayroomFrame().camera;
    // Enter the cargo truck from the ordinary catalogue, drive it with
    // Enhanced Input, then park and recover the build camera and layout.
    for (const FKey& Key : {EKeys::Tab, EKeys::T, EKeys::R, EKeys::U, EKeys::C, EKeys::K, EKeys::Enter})
    {
        Press(Key);
    }
    Press(EKeys::LeftMouseButton);
    Pawn->Tick(1.f / 60);
    if (!TestTrue(TEXT("Truck placed directly on the floor"), Parts.back().model == "alpine.truck" &&
                  FMath::Abs(Parts.back().pose.pos.z) < .001))
    {
        return false;
    }
    const auto Parked = Parts.back().pose.pos;
    Press(EKeys::M);
    Press(EKeys::W);
    Pawn->Tick(.2f);
    TestTrue(TEXT("Manual throttle moves the truck"), Parts.back().pose.pos.x > Parked.x + 1);
    Press(EKeys::Escape);
    Pawn->Tick(1.f / 60);
    TestTrue(TEXT("Parking returns to the original camera"),
             (Pawn->GetPlayroomFrame().camera.pos - Original.pos).length() < .01);
    Pawn->UndoEdit();
    Pawn->UndoEdit();
    Pawn->Tick(1.f / 60);
    if (!Place(EKeys::Seven, "metric.tower"))
    {
        return false;
    }
    const auto Middle = Parts.back().pose.world({2 * play::towerHalfSpan, 0, play::metric::rise});
    AimAt(Middle);
    if (!Place(EKeys::Two, "short"))
    {
        return false;
    }
    TestTrue(TEXT("Straight attached to middle exit without a strut"),
             (Parts.back().pose.pos - Middle).length() < .001);
    Pawn->UndoEdit();
    Pawn->UndoEdit();
    AimAt({115, 150, 0});
    if (!Place(EKeys::Eight, "metric.strut"))
    {
        return false;
    }
    const auto Near = Parts.back().pose.pos;
    AimAt(Near + play::Vec3{0, 0, play::metric::rise});
    if (!Place(EKeys::Nine, "metric.bridge.red"))
    {
        return false;
    }
    const auto Span = Parts.back().pose;
    TestTrue(TEXT("Bridge legs seated on trestle"),
             (Span.world({play::suspensionInset, 0, -2 * play::metric::rise}) - Near).length() < .001);
    const auto Far = Span.world({play::longRun - play::suspensionInset, 0, -play::metric::rise});
    AimAt(Far);
    if (!Place(EKeys::Eight, "metric.strut"))
    {
        return false;
    }
    TestTrue(TEXT("Second trestle slid beneath far feet"),
             (Parts.back().pose.world({0, 0, play::metric::rise}) - Far).length() < .001);
    Pawn->UndoEdit();
    Pawn->UndoEdit();
    Pawn->UndoEdit();
    AimAt(Original.pos + Original.forward() * 150);
    Press(EKeys::One);
    Pawn->Tick(1.f / 60);
    if (!TestTrue(TEXT("Valid curve preview"), !Parts.empty() && Parts.back().id == -2 && Parts.back().valid) ||
        !Press(EKeys::LeftMouseButton))
    {
        return false;
    }
    for (int32 I = 0; I < 7; ++I)
    {
        if (!Press(EKeys::F))
        {
            return false;
        }
    }
    Pawn->Tick(1.f / 60);
    int32 Curves = 0;
    for (const auto& Part : Parts)
    {
        Curves += Part.model == "curve" ? 1 : 0;
    }
    TestEqual(TEXT("All curves in the scene"), Curves, 8);
    TestTrue(TEXT("Placed tracks add mesh instances"), InstanceCount() > RoomInstances);
    bool bSharedCurve = false;
    for (const auto* Group : TInlineComponentArray<UInstancedStaticMeshComponent*>(Pawn))
    {
        if (Group->GetInstanceCount() == 8 && Group->GetMaterial(0) &&
            Group->GetMaterial(0)->GetName() == TEXT("M_Track"))
        {
            bSharedCurve = true;
        }
    }
    TestTrue(TEXT("All eight curves share one moulded track mesh"), bSharedCurve);
    if (!TestTrue(TEXT("Retrieve engine"), Pawn->Retrieve(TEXT("engine"))) ||
        !TestTrue(TEXT("Place engine"), Pawn->PlaceHeldItem()) || !Press(EKeys::T))
    {
        return false;
    }
    Pawn->Tick(1.f / 60);
    if (!TestTrue(TEXT("Locomotive visible"), !Parts.empty() && Parts.back().model == "engine"))
    {
        return false;
    }
    const play::Vec3 Start = Parts.back().pose.pos;
    // The engine is the only object moving in this room. Its instance groups
    // stay fixed, so only per-instance history can reproject these pixels.
    TMap<UInstancedStaticMeshComponent*, FTransform> Sampled;
    for (auto* Group : TInlineComponentArray<UInstancedStaticMeshComponent*>(Pawn))
    {
        FTransform Current;
        if (Group->GetInstanceTransform(0, Current))
        {
            Sampled.Add(Group, Current);
        }
    }
    Pawn->Tick(1.f / 60);
    int32 MovingGroups = 0;
    for (const auto& Sample : Sampled)
    {
        FTransform Current, Previous;
        if (Sample.Key->GetInstanceTransform(0, Current) && !Current.Equals(Sample.Value))
        {
            ++MovingGroups;
            TestTrue(TEXT("Train instance retains its previous pose"),
                     Sample.Key->GetInstancePrevTransform(0, Previous) && Previous.Equals(Sample.Value));
        }
    }
    TestTrue(TEXT("Train motion reached the mesh instances"), MovingGroups > 0);
    Pawn->Scene->Present(Pawn->GetPlayroomFrame());
    for (const auto& Sample : Sampled)
    {
        FTransform Current, Previous;
        if (Sample.Key->GetInstancePrevTransform(0, Previous))
        {
            TestTrue(TEXT("Stationary instances have zero velocity"),
                     Sample.Key->GetInstanceTransform(0, Current) && Previous.Equals(Current));
        }
    }
    for (int32 I = 0; I < 48; ++I)
    {
        Pawn->Tick(.25f);
    }
    const play::Vec3 AfterLap = Parts.back().pose.pos;
    Pawn->Tick(.2f);
    TestTrue(TEXT("Train travelled around the loop"), (AfterLap - Start).length() > 20);
    TestTrue(TEXT("Motor still moving after a lap"), (Parts.back().pose.pos - AfterLap).length() > 1);

    // Walk the route from the real spawn with Enhanced Input while the loop runs.
    // Read the actual hinge from the scene so edits to the plan move the test too.
    const auto Door = Parts[1].pose.pos + play::Vec3{46, -10, 0};
    auto WalkTo = [&](play::Vec3 Target, double Speed = 186.) {
        auto Delta = Target - Pawn->GetPlayroomFrame().camera.pos;
        float Seconds = float(FMath::Sqrt(Delta.x * Delta.x + Delta.y * Delta.y) / Speed);
        AimAt(Target);
        while (Seconds > 0)
        {
            Press(EKeys::W);
            Pawn->Tick(FMath::Min(.2f, Seconds));
            Seconds -= .2f;
        }
    };
    WalkTo({Door.x, 122, 159});
    WalkTo({Door.x, Door.y - 115, 159});
    AimAt(Door + play::Vec3{0, 0, 80});
    if (!TestEqual(TEXT("Reach the low door"), Pawn->FocusedObject(), -1))
    {
        return false;
    }
    Press(EKeys::E);
    for (int32 I = 0; I < 6; ++I)
    {
        Pawn->Tick(.2f);
    }
    TestTrue(TEXT("Cupboard swung inward"), Parts[1].pose.yaw > 90);
    WalkTo(Door + play::Vec3{0, 12, 159});
    TestTrue(TEXT("Cannot walk upright under landing"), Pawn->GetPlayroomFrame().camera.pos.y < Door.y);
    Press(EKeys::C);
    for (int32 I = 0; I < 5; ++I)
    {
        Press(EKeys::W);
        Pawn->Tick(.2f);
    }
    const auto Eye = Pawn->GetPlayroomFrame().camera.pos;
    TestTrue(TEXT("Walked through crouching"), Eye.y > Door.y && Eye.z < 100);
    const auto Tote = std::find_if(Parts.begin(), Parts.end(),
                                   [](const auto& Part) { return Part.model == "bin.track"; });
    if (Tote == Parts.end())
    {
        AddError(TEXT("No track tote in scene"));
        return false;
    }
    const auto Bin = Tote->id;
    AimAt(Tote->pose.pos + play::Vec3{0, 0, 20});
    TestEqual(TEXT("Reached the track tote"), Pawn->FocusedObject(), Bin);
    Press(EKeys::E);
    Pawn->Tick(1.f / 60);
    const auto& HUD = Pawn->GetPlayroomFrame().hud;
    TestTrue(TEXT("Tote releases mouse capture and displays track miniatures"),
             Player->bShowMouseCursor && std::any_of(HUD.begin(), HUD.end(), [](const play::Ink& Line) {
                 return Line.icon && Line.icon->key == "curve";
             }));
    for (const FKey& Key : {EKeys::C, EKeys::U, EKeys::R, EKeys::V, EKeys::E, EKeys::Enter})
    {
        Press(Key);
    }
    Pawn->Tick(1.f / 60);
    TestFalse(TEXT("Choosing a toy returns mouse control to the game"), Player->bShowMouseCursor);
    const auto BeforeCapture = Pawn->GetPlayroomFrame().camera;
    Press(EKeys::MouseX, FInputActionValue(800.f));
    Press(EKeys::MouseY, FInputActionValue(-500.f));
    Pawn->Tick(1.f / 60);
    TestEqual(TEXT("No yaw jump on mouse recapture"), Pawn->GetPlayroomFrame().camera.yaw, BeforeCapture.yaw);
    TestEqual(TEXT("No pitch jump on mouse recapture"), Pawn->GetPlayroomFrame().camera.pitch, BeforeCapture.pitch);
    const bool bCurve = std::any_of(HUD.begin(), HUD.end(), [](const play::Ink& Line) {
        return Line.icon && Line.icon->key == "curve";
    });
    TestTrue(TEXT("Retrieved a curve from storage"), Parts.back().id == -2 && bCurve);
    AimAt(Door + play::Vec3{0, 93, 0});
    Press(EKeys::LeftMouseButton);
    Pawn->Tick(1.f / 60);
    if (!TestTrue(TEXT("Used the retrieved track"), Parts.back().model == "curve"))
    {
        return false;
    }

    // Turn past the open leaf and cross the dry curb under the lower flight.
    constexpr double CrouchSpeed = 96.;
    const play::Vec3 Aisle{Door.x, Door.y + 115, Eye.z};
    const play::Vec3 Ridge{play::Room::stairCenterX(), Door.y, Eye.z};
    const play::Vec3 Corner{Ridge.x, Aisle.y, Eye.z};
    WalkTo(Aisle, CrouchSpeed);
    WalkTo(Corner, CrouchSpeed);
    WalkTo(Ridge, CrouchSpeed);
    TestTrue(TEXT("Stepped onto the three-inch ridge"),
             (Pawn->GetPlayroomFrame().camera.pos - Ridge - play::Vec3{0, 0, 7.62}).length() < .5);
    WalkTo(Ridge - play::Vec3{0, 150, 0}, CrouchSpeed);
    const auto Under = Pawn->GetPlayroomFrame().camera.pos;
    TestTrue(TEXT("Stepped down and stopped at the low treads"),
             Under.y < Ridge.y - 23 && Under.y > Ridge.y - 100 && FMath::Abs(Under.z - Eye.z) < .5);
    WalkTo(Corner, CrouchSpeed);
    WalkTo(Aisle, CrouchSpeed);
    return TestTrue(TEXT("Crossed back to the track tote"),
                    (Pawn->GetPlayroomFrame().camera.pos - Aisle).length() < .5);
}
#endif
