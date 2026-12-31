#include "Runtime/PlayroomGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Runtime/PlayroomContent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayroomSaveTest, "Playroom.Railway.SaveRoundTrip",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayroomSaveTest::RunTest(const FString& Parameters)
{
    play::Sandbox Game;
    for (int32 i = 0; i < 84; ++i)
    {
        Game.tick(1. / 60., {1, 0, 0});
    }
    Game.look(0, -55);
    Game.press("1");
    if (!TestTrue(TEXT("First curve placed"), Game.place()))
    {
        return false;
    }
    for (int32 i = 0; i < 7; ++i)
    {
        if (!TestTrue(TEXT("Curve extended"), Game.extend()))
        {
            return false;
        }
    }
    TestEqual(TEXT("Loop closed"), int32(Game.network().links().size()), 8);
    Game.press("4");
    if (!TestTrue(TEXT("Locomotive placed"), Game.place()))
    {
        return false;
    }
    Game.press("t");
    Game.tick(.1);
    const auto Bytes = Game.save();
    auto* Save = CastChecked<UPlayroomSave>(UGameplayStatics::CreateSaveGameObject(UPlayroomSave::StaticClass()));
    Save->Layout.Append(Bytes.data(), int32(Bytes.size()));
    TArray<uint8> Buffer;
    if (!TestTrue(TEXT("SaveGame serialization"), UGameplayStatics::SaveGameToMemory(Save, Buffer)))
    {
        return false;
    }
    auto* Loaded = Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromMemory(Buffer));
    if (!TestNotNull(TEXT("SaveGame class"), Loaded) || Loaded->Layout.IsEmpty())
    {
        return false;
    }
    // Exercise the platform save service in an isolated slot, leaving the player's nine layouts alone.
    const FString Slot = TEXT("PlayroomTest_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    if (!TestTrue(TEXT("Write temporary slot"), UGameplayStatics::SaveGameToSlot(Save, Slot, 0)))
    {
        return false;
    }
    auto* DiskCopy = Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    TestTrue(TEXT("Remove temporary slot"), UGameplayStatics::DeleteGameInSlot(Slot, 0));
    TestTrue(TEXT("Disk and memory payloads match"), DiskCopy && DiskCopy->Layout == Loaded->Layout);
    play::Sandbox Restored;
    const auto* Data = Loaded->Layout.GetData();
    if (!TestTrue(TEXT("Restore payload"), Restored.load(std::vector<uint8_t>(Data, Data + Loaded->Layout.Num()))))
    {
        return false;
    }
    TestTrue(TEXT("Same connections and vehicle state"), Bytes == Restored.save());
    for (int32 i = 0; i < 900; ++i)
    {
        Restored.tick(1. / 60.);
    }
    TestTrue(TEXT("Motor kept turning"), Bytes != Restored.save());
    return true;
}

#if WITH_EDITOR
// Exercise shipped saves directly without depending on the player's save slots.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayroomExamplesTest, "Playroom.Railway.ExampleLayouts",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayroomExamplesTest::RunTest(const FString& Parameters)
{
    for (const FString& Name : {FString(TEXT("StationLoop")), FString(TEXT("Highlands")),
                                FString(TEXT("GrandTour")), FString(TEXT("GrandTourR40")), FString(TEXT("CityExpress"))})
    {
        const FString File = FPaths::Combine(FPaths::ProjectDir(), TEXT("Examples"), Name + TEXT(".sav"));
        TArray<uint8> Buffer;
        if (!TestTrue(TEXT("Read ") + Name, FFileHelper::LoadFileToArray(Buffer, *File)))
        {
            return false;
        }
        auto* Save = Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromMemory(Buffer));
        if (!TestNotNull(TEXT("Deserialize ") + Name, Save) || Save->Layout.IsEmpty())
        {
            return false;
        }
        play::Sandbox Session;
        const auto* Data = Save->Layout.GetData();
        const std::vector<uint8_t> Bytes(Data, Data + Save->Layout.Num());
        if (!TestTrue(TEXT("Restore ") + Name, Session.load(Bytes)))
        {
            return false;
        }
        // Older layouts migrate in memory. The R40 example should already be current.
        const auto Current = Session.save();
        const bool bCity = Name == TEXT("CityExpress");
        if (Name == TEXT("GrandTourR40") || bCity)
        {
            TestTrue(TEXT("New example needs no migration"), Current == Bytes);
        }
        TestTrue(TEXT("Preserve the complete layout of ") + Name,
                 Session.load(Current) && Session.save() == Current);
        const bool Highlands = Name != TEXT("StationLoop") && !bCity;
        int32 Tower = 0, Station = 0;
        TArray<int32> Running;
        for (const auto& [Id, Item] : Session.layout().objects)
        {
            if (Item.motor() && Item.running)
            {
                Running.Add(Id);
            }
            if (!Item.stored && Item.key == "tower")
            {
                Tower = Id;
            }
            if (!Item.stored && Item.key == "grand.hall")
            {
                Station = Id;
            }
        }
        TestEqual(TEXT("Running engines in ") + Name, Running.Num(), Highlands || bCity ? 2 : 1);
        if (Highlands)
        {
            int32 Connections = 0;
            for (const auto& Link : Session.network().links())
            {
                Connections += (Link.a == Tower || Link.b == Tower);
            }
            TestEqual(TEXT("Every upper tower socket connected"), Connections, 4);
        }
        bool Under = false, Across = false, bPortal = false;
        for (int32 Step = 0; Step < 480; ++Step)
        {
            Session.tick(.25);
            for (const auto Id : Running)
            {
                const auto* Engine = Session.layout().get(Id);
                if (!Engine || !Engine->running)
                {
                    AddError(TEXT("Unexpected stop in ") + Name);
                    return false;
                }
                if (bCity)
                {
                    const auto& Rail = Session.layout().objects.at(Engine->at.id);
                    bPortal |= Rail.key == "city" && Engine->at.path == 0;
                    if (const auto* Hall = Session.layout().get(Station))
                    {
                        const auto Local = Hall->pose.local(Session.network().sample(Engine->at).pos);
                        Under |= Rail.key == "long" && FMath::Abs(Local.z) < .001 &&
                                 FMath::Abs(Local.y + play::halfRun) < .001 && Local.x > 0 && Local.x < play::longRun;
                        Across |= Engine->at.id == Station && Engine->at.path == 0;
                    }
                }
                else if (const auto* Arch = Session.layout().get(Tower))
                {
                    const auto Local = Arch->pose.local(Session.network().sample(Engine->at).pos);
                    Under |= Engine->at.id != Tower && FMath::Abs(Local.z) < .001 &&
                             FMath::Abs(Local.x - play::towerHalfSpan) < 4 && FMath::Abs(Local.y) < 1;
                    Across |= Engine->at.id == Tower && Engine->at.path == 0;
                }
            }
        }
        if (bCity)
        {
            TestTrue(TEXT("Trains used the city portal and both station levels"), bPortal && Under && Across);
        }
        if (Highlands)
        {
            TestTrue(TEXT("Trains passed through both storeys"), Under && Across);
        }
    }
    return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayroomContentTest, "Playroom.Railway.ItemAssets",
                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayroomContentTest::RunTest(const FString& Parameters)
{
    auto Room = play::makeRoom();
    auto* EngineItem = NewObject<UPlayroomItem>();
    EngineItem->Key = TEXT("test.shunter");
    EngineItem->Vehicle = EPlayroomVehicle::Engine;
    TestTrue(TEXT("Install a motor archetype with default geometry"), EngineItem->Install(Room));
    auto* Prop = NewObject<UPlayroomItem>();
    Prop->Key = TEXT("test.box");
    Prop->Shapes.AddDefaulted();
    TestTrue(TEXT("Install a new prop"), Prop->Install(Room));
    TestFalse(TEXT("Reject a duplicate prop"), Prop->Install(Room));
    auto* Track = NewObject<UPlayroomItem>();
    Track->Key = TEXT("test.straight30");
    Track->Sockets.AddDefaulted(2);
    Track->Sockets[1].Location = FVector(30, 0, 0);
    Track->Sockets[1].OutwardYaw = 0;
    Track->Paths.AddDefaulted();
    TestTrue(TEXT("Install a new spline track"), Track->Install(Room));
    play::Sandbox Session(std::move(Room));
    Session.look(0, -46);
    if (!TestTrue(TEXT("Place new track"), Session.retrieve("test.straight30") && Session.place()))
    {
        return false;
    }
    TestTrue(TEXT("Add a compatible stock track"), Session.retrieve("short") && Session.extend());
    TestTrue(TEXT("New engine fits track"), Session.retrieve("test.shunter") && Session.place());
    TestTrue(TEXT("Prop available from catalogue"), Session.retrieve("test.box"));
    return true;
}
#endif
