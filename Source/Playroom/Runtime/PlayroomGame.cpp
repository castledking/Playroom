#include "Runtime/PlayroomGame.h"
#include "Runtime/PlayroomContent.h"
#include "Runtime/PlayroomScene.h"
#include "Runtime/PlayroomSurvey.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Kismet/KismetSystemLibrary.h"

APlayroomGameMode::APlayroomGameMode()
{
    DefaultPawnClass = APlayroomPawn::StaticClass();
    HUDClass = APlayroomHUD::StaticClass();
}

AActor* APlayroomGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    if (AActor* Existing = Super::ChoosePlayerStart_Implementation(Player))
    {
        return Existing;
    }
    return GetWorld()->SpawnActor<APlayerStart>();
}

APlayroomPawn::APlayroomPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Scene = CreateDefaultSubobject<UPlayroomScene>(TEXT("Playroom"));
    SetRootComponent(Scene);
    Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(Scene);
    Eyes->bUsePawnControlRotation = false;
    Eyes->bConstrainAspectRatio = false;
    Eyes->bOverrideAspectRatioAxisConstraint = true;
    Eyes->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
    Eyes->PostProcessSettings.bOverride_AutoExposureBias = true;
    Eyes->PostProcessSettings.AutoExposureBias = 0.f;
}

namespace
{
FString AutosavePath(int32 Slot, int32 Index)
{
    return FPaths::ProjectSavedDir() / TEXT("SaveGames/Autosaves") /
           FString::Printf(TEXT("Playroom_%d_%d.sav"), Slot, Index + 1);
}

play::SlotInfo ReadAutosaveInfo(int32 Slot, int32 Index)
{
    const FString Path = AutosavePath(Slot, Index);
    auto& Files = IFileManager::Get();
    if (!Files.FileExists(*Path))
    {
        return {};
    }
    const auto Time = Files.GetTimeStamp(*Path);
    return {true, TCHAR_TO_UTF8(*Time.ToString(TEXT("%Y-%m-%d  %H:%M:%S UTC"))), Time.GetTicks()};
}

bool WriteAutosave(int32 Slot, const std::vector<uint8_t>& Bytes)
{
    auto* Save = CastChecked<UPlayroomSave>(UGameplayStatics::CreateSaveGameObject(UPlayroomSave::StaticClass()));
    Save->Layout.Append(Bytes.data(), int32(Bytes.size()));
    TArray<uint8> Buffer;
    if (!UGameplayStatics::SaveGameToMemory(Save, Buffer))
    {
        return false;
    }
    auto& Files = IFileManager::Get();
    auto Write = [&](int32 Index, const play::SlotInfo& Latest)
    {
        const FString Path = AutosavePath(Slot, Index);
        const FString Temp = Path + TEXT(".tmp");
        if (Files.MakeDirectory(*FPaths::GetPath(Path), true) && FFileHelper::SaveArrayToFile(Buffer, *Temp))
        {
            // Unreal reports whole seconds on Linux. Two quick pauses must
            // still put the last edit first when the game is restarted.
            if (Latest.occupied && Files.GetTimeStamp(*Temp).GetTicks() <= Latest.ticks)
            {
                Files.SetTimeStamp(*Temp, FDateTime(Latest.ticks) + FTimespan::FromSeconds(1));
            }
            if (Files.Move(*Path, *Temp, true))
            {
                return true;
            }
        }
        Files.Delete(*Temp);
        return false;
    };
    auto Remove = [&](int32 OldSlot, int32 Index)
    {
        const FString Path = AutosavePath(OldSlot, Index);
        if (!Files.Delete(*Path))
        {
            UE_LOG(LogTemp, Warning, TEXT("Could not remove old autosave %s"), *Path);
        }
    };
    return play::rotateAutosaves(Slot, ReadAutosaveInfo, Write, Remove);
}

bool ControlHeld(const APlayerController* PC)
{
    return PC && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl));
}

// Fresh and migrated profiles could sit on the lowest scalability resolution
// tier in a 1440x810 window, so the room rendered far below the display's
// native resolution and upscaled (visibly pixelated on 1440p/4K screens).
// Default every game launch to borderless fullscreen at the desktop
// resolution with Epic scalability at 100% resolution scale. That is true
// 4K on a 4K display and native 1440p here, with no mode switch. Players who
// manage their own settings can pass -PlayroomKeepSettings; explicit
// -ResX/-ResY/-Windowed overrides still win for the run via ApplySettings.
void ApplyDisplayQuality()
{
    if (GIsEditor || FParse::Param(FCommandLine::Get(), TEXT("PlayroomKeepSettings")))
    {
        return;
    }
    UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
    if (!Settings)
    {
        return;
    }
    Settings->SetOverallScalabilityLevel(3); // Epic
    Settings->SetResolutionScaleValueEx(100.f);
    Settings->SetDynamicResolutionEnabled(false);
    const FIntPoint Desktop = Settings->GetDesktopResolution();
    if (Desktop.X >= 1920 && Desktop.Y >= 1080)
    {
        Settings->SetFullscreenMode(EWindowMode::WindowedFullscreen);
        Settings->SetScreenResolution(Desktop);
    }
    Settings->ApplySettings(true);
    Settings->ConfirmVideoMode();
    const FIntPoint Applied = Settings->GetScreenResolution();
    float ScaleNormalized = 0, ScaleValue = 0, MinScale = 0, MaxScale = 0;
    Settings->GetResolutionScaleInformationEx(ScaleNormalized, ScaleValue, MinScale, MaxScale);
    UE_LOG(LogTemp, Display, TEXT("Playroom display: %dx%d fullscreen mode %d, resolution scale %.0f%%"),
           Applied.X, Applied.Y, int32(Settings->GetFullscreenMode()), double(ScaleValue));
}
} // namespace

void APlayroomPawn::BeginPlay()
{
    Super::BeginPlay();
    ApplyDisplayQuality();
    SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
    const play::RoomOptions Options{RecessSize.X, RecessSize.Y, ClosetSize.X, ClosetSize.Y, ClosetSize.Z, StairSlopeDegrees};
    auto Room = play::makeRoom(RoomSize.X, RoomSize.Y, RoomSize.Z, Options);
    for (const auto& Definition : AdditionalItems)
    {
        if (Definition && !Definition->Install(Room))
        {
            UE_LOG(LogTemp, Warning, TEXT("Playroom rejected item %s"), *Definition->GetPathName());
        }
    }
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("PlayroomSurvey")))
    {
        Survey = MakeShared<FPlayroomSurvey>(Room);
    }
#endif
    Scene->LightRoom(Room);
    Session = MakeUnique<play::Sandbox>(std::move(Room));
#if !UE_BUILD_SHIPPING
    int32 RailSlot = 0;
    if (FParse::Value(FCommandLine::Get(), TEXT("PlayroomRailSurvey="), RailSlot))
    {
        if (LoadLayout(RailSlot))
        {
            Survey = MakeShared<FPlayroomSurvey>();
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot load the railway survey layout."));
            FPlatformMisc::RequestExit(false);
        }
    }
#endif
    if (!Survey)
    {
        InitialLayout = Session->save();
        auto ReadExample = [](const TCHAR* Name, std::vector<uint8_t>& Layout)
        {
            TArray<uint8> Template;
            if (!FFileHelper::LoadFileToArray(Template, *(FPaths::ProjectDir() / TEXT("Examples") / Name)))
            {
                return;
            }
            if (auto* Save = Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromMemory(Template)))
            {
                if (!Save->Layout.IsEmpty())
                {
                    Layout.assign(Save->Layout.GetData(), Save->Layout.GetData() + Save->Layout.Num());
                }
            }
        };
        ReadExample(TEXT("GrandTourR40.sav"), GrandTour);
        ReadExample(TEXT("CityExpress.sav"), CityExpress);
        ShowTitle();
    }
    UpdateScene();
}

void APlayroomPawn::EndPlay(const EEndPlayReason::Type Reason)
{
    UpdateFrameLimit(true);
    CaptureAutosave();
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (auto* InputSystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            if (Controls)
            {
                InputSystem->RemoveMappingContext(Controls);
            }
        }
    }
    Super::EndPlay(Reason);
}

void APlayroomPawn::SetupPlayerInputComponent(UInputComponent* Component)
{
    Super::SetupPlayerInputComponent(Component);
    auto* Enhanced = CastChecked<UEnhancedInputComponent>(Component);
    auto* PC = CastChecked<APlayerController>(GetController());
    auto* InputSystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!InputSystem)
    {
        return;
    }
    if (Controls)
    {
        InputSystem->RemoveMappingContext(Controls);
    }
    Controls = NewObject<UInputMappingContext>(this);
    auto Bind = [&](const FKey& Key, FString Code, bool bAxis = false) {
        auto* Action = NewObject<UInputAction>(Controls.Get());
        Action->ValueType = bAxis ? EInputActionValueType::Axis1D : EInputActionValueType::Boolean;
        Controls->MapKey(Action, Key);
        Enhanced->BindAction(Action, bAxis ? ETriggerEvent::Triggered : ETriggerEvent::Started, this,
                             &APlayroomPawn::Input, Code);
        if (Code == TEXT("w") || Code == TEXT("a") || Code == TEXT("s") || Code == TEXT("d") ||
            Code == TEXT("space") || Code == TEXT("c") || Code == TEXT("shift") || Code == TEXT("alt"))
        {
            Enhanced->BindAction(Action, ETriggerEvent::Triggered, this, &APlayroomPawn::Held, Code);
        }
    };
    Bind(EKeys::MouseX, TEXT("mousex"), true);
    Bind(EKeys::MouseY, TEXT("mousey"), true);
    Bind(EKeys::LeftMouseButton, TEXT("lmb"));
    Bind(EKeys::RightMouseButton, TEXT("rmb"));
    Bind(EKeys::MouseScrollUp, TEXT("wheelup"));
    Bind(EKeys::MouseScrollDown, TEXT("wheeldown"));
    Bind(EKeys::Tab, TEXT("tab"));
    Bind(EKeys::Escape, TEXT("escape"));
    Bind(EKeys::Enter, TEXT("enter"));
    Bind(EKeys::BackSpace, TEXT("backspace"));
    Bind(EKeys::Delete, TEXT("delete"));
    Bind(EKeys::Up, TEXT("up"));
    Bind(EKeys::Down, TEXT("down"));
    Bind(EKeys::Left, TEXT("left"));
    Bind(EKeys::Right, TEXT("right"));
    Bind(EKeys::PageUp, TEXT("pageup"));
    Bind(EKeys::PageDown, TEXT("pagedown"));
    Bind(EKeys::Home, TEXT("home"));
    Bind(EKeys::End, TEXT("end"));
    Bind(EKeys::LeftBracket, TEXT("leftbracket"));
    Bind(EKeys::RightBracket, TEXT("rightbracket"));
    Bind(EKeys::Equals, TEXT("plus"));
    Bind(EKeys::Hyphen, TEXT("minus"));
    Bind(EKeys::F5, TEXT("f5"));
    Bind(EKeys::F9, TEXT("f9"));
    Bind(EKeys::SpaceBar, TEXT("space"));
    Bind(EKeys::LeftShift, TEXT("shift"));
    Bind(EKeys::LeftAlt, TEXT("alt"));
    const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two,   EKeys::Three, EKeys::Four,
                           EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
    for (int32 i = 0; i < 10; ++i)
    {
        Bind(Digits[i], FString::FromInt(i));
    }
    for (TCHAR C = TEXT('A'); C <= TEXT('Z'); ++C)
    {
        const FString Letter = FString::Chr(C);
        Bind(FKey(FName(*Letter)), Letter.ToLower());
    }
    InputSystem->AddMappingContext(Controls, 0);
    PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
    PC->bShowMouseCursor = false;
}

void APlayroomPawn::Input(const FInputActionValue& Value, FString Code)
{
    if (!Session)
    {
        return;
    }
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }
    const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
    const bool bCtrl = ControlHeld(PC);
    const double Sensitivity = bShift ? .045 : .115;
    if (Code == TEXT("lmb") && HasMenu())
    {
        MenuPointer(true);
    }
    else if (Code == TEXT("mousex") || Code == TEXT("mousey"))
    {
        // On recapture the first relative sample can include the entire
        // distance the pointer travelled in the menu (SDL on Linux).
        bReceivedMotion = true;
        if (!bMenuCursor && !bRecapturePending)
        {
            const double Delta = Value.Get<float>() * Sensitivity;
            const bool bHorizontal = Code == TEXT("mousex");
            Session->look(bHorizontal ? Delta : 0, bHorizontal ? 0 : Delta);
        }
    }
    else if (Session->menuOpen())
    {
        Session->press(TCHAR_TO_UTF8(*Code), bCtrl, bShift);
    }
    else if (Menu.open())
    {
        ApplyMenu(Menu.press(TCHAR_TO_UTF8(*Code)));
    }
    else if (Code == TEXT("escape") && Session->canPause())
    {
        CaptureAutosave();
        RefreshSlots();
        Menu.show(false, Session->slot());
    }
    else if (Code == TEXT("f5") || Code == TEXT("f9"))
    {
        if (Code == TEXT("f9"))
        {
            CaptureAutosave();
        }
        RefreshSlots();
        ApplyMenu(Menu.quick(Code == TEXT("f5") ? play::MenuCommand::Save : play::MenuCommand::Load, Session->slot()));
    }
    else
    {
        Session->press(TCHAR_TO_UTF8(*Code), bCtrl, bShift);
    }
}

void APlayroomPawn::Held(const FInputActionValue& Value, FString Code)
{
    if (bMenuCursor || !Session || HasMenu())
    {
        return;
    }
    // Copy and duplicate still reach Input, but must not move the camera.
    if ((Code == TEXT("c") || Code == TEXT("d")) && ControlHeld(Cast<APlayerController>(GetController())))
    {
        return;
    }
    if (Code == TEXT("w"))
    {
        Move.forward += 1;
    }
    if (Code == TEXT("s"))
    {
        Move.forward -= 1;
    }
    if (Code == TEXT("a"))
    {
        Move.right -= 1;
    }
    if (Code == TEXT("d"))
    {
        Move.right += 1;
    }
    if (Code == TEXT("space"))
    {
        Move.up += 1;
    }
    if (Code == TEXT("c"))
    {
        Move.up -= 1;
    }
    if (Code == TEXT("alt"))
    {
        Move.fast = true;
    }
    if (Code == TEXT("shift"))
    {
        Move.precise = true;
    }
}

void APlayroomPawn::MenuPointer(bool bClick)
{
    auto* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController())
    {
        return;
    }
    const bool bOpen = HasMenu();
    if (bOpen != bMenuCursor)
    {
        bMenuCursor = bOpen;
        PC->bShowMouseCursor = bOpen;
        if (bOpen)
        {
            PC->SetInputMode(FInputModeGameAndUI().SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock)
                                 .SetHideCursorDuringCapture(false));
        }
        else
        {
            PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
            bRecapturePending = true;
        }
        LastPointer = {-1., -1.};
    }
    if (!bOpen)
    {
        return;
    }
    int32 W, H;
    float X, Y;
    PC->GetViewportSize(W, H);
    if (W > 0 && H > 0 && PC->GetMousePosition(X, Y))
    {
        // A stationary pointer must not change a keyboard selection.
        const FVector2D Point(X, Y);
        if (bClick || (LastPointer.X >= 0 && Point != LastPointer))
        {
            if (Session->menuOpen())
            {
                Session->pointer(double(X) / W, double(Y) / H, double(W) / H, bClick);
            }
            else
            {
                ApplyMenu(Menu.pointer(double(X) / W, double(Y) / H, double(W) / H, bClick));
            }
        }
        LastPointer = Point;
    }
}

void APlayroomPawn::UpdateFrameLimit(bool bFocused)
{
    // An unfocused copy can otherwise fill the GPU rendering its title
    // railway. Keep the simulation running and restore the player's cap.
    constexpr float BackgroundLimit = 15.f;
    if (!GEngine)
    {
        return;
    }
    if (!bFocused && !ForegroundLimit.IsSet())
    {
        const float Limit = GEngine->GetMaxFPS();
        if (Limit <= 0 || Limit > BackgroundLimit)
        {
            ForegroundLimit = Limit;
            GEngine->SetMaxFPS(BackgroundLimit);
        }
    }
    else if (bFocused && ForegroundLimit.IsSet())
    {
        if (GEngine->GetMaxFPS() == BackgroundLimit)
        {
            GEngine->SetMaxFPS(ForegroundLimit.GetValue());
        }
        ForegroundLimit.Reset();
    }
}

void APlayroomPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Session)
    {
        return;
    }
    if (!GIsEditor && !Survey && !FApp::IsUnattended())
    {
        UpdateFrameLimit(FApp::HasFocus());
    }
    // Suppress both axes of the recapture sample, even if the first
    // physical motion comes several frames after the menu closed.
    if (bReceivedMotion)
    {
        bRecapturePending = false;
        bReceivedMotion = false;
    }
    MenuPointer();
    if (!Menu.open() || Menu.title())
    {
        Session->tick(DeltaSeconds, Move);
        if (!Menu.open() && !Survey && Recovery.due(*Session, DeltaSeconds))
        {
            CaptureAutosave();
        }
    }
    Move = {};
    UpdateScene();
}

void APlayroomPawn::UpdateScene()
{
    int32 W = 1600, H = 900;
    if (auto* PC = Cast<APlayerController>(GetController()))
    {
        PC->GetViewportSize(W, H);
    }
    const double Aspect = H > 0 && W > 0 ? double(W) / H : 16. / 9;
    Session->updateFrame(LastFrame, Aspect);
    if (Menu.title() && Menu.tourAvailable)
    {
        // Frame the running railway to the right of the title panel.
        LastFrame.camera = {{65, 122, 109}, 26, -20, 84};
    }
    if (Menu.open() && !Session->menuOpen())
    {
        Menu.draw(LastFrame, Aspect);
    }
#if !UE_BUILD_SHIPPING
    if (Survey)
    {
        Survey->Update(LastFrame, *Session, *Eyes, Aspect);
    }
#endif
    const auto& View = LastFrame.camera;
    Eyes->SetRelativeLocationAndRotation({View.pos.x, View.pos.y, View.pos.z},
                                         FRotator(View.pitch, View.yaw, View.roll));
    Eyes->SetFieldOfView(float(View.fov));
    Scene->Present(LastFrame);
}

bool APlayroomPawn::Retrieve(const FString& ItemKey)
{
    return Session && Session->retrieve(TCHAR_TO_UTF8(*ItemKey));
}
bool APlayroomPawn::PlaceHeldItem()
{
    return Session && Session->place();
}
bool APlayroomPawn::UseObject(int32 ObjectId)
{
    return Session && Session->operate(ObjectId);
}
bool APlayroomPawn::ReturnToStorage(int32 ObjectId)
{
    return Session && Session->store(ObjectId);
}
int32 APlayroomPawn::FocusedObject() const
{
    return Session ? Session->focus().id : 0;
}
void APlayroomPawn::UndoEdit(bool bRedo)
{
    if (Session)
    {
        Session->undo(bRedo);
    }
}

bool APlayroomPawn::SaveLayout(int32 Slot)
{
    if (!Session || Slot < 1 || Slot > 9)
    {
        return false;
    }
    auto* Save = CastChecked<UPlayroomSave>(UGameplayStatics::CreateSaveGameObject(UPlayroomSave::StaticClass()));
    const auto Bytes = Session->save();
    Save->Layout.Append(Bytes.data(), int32(Bytes.size()));
    const FString Name = FString::Printf(TEXT("Playroom_%d"), Slot);
    // Keep one previous payload alongside each occupied slot. If the
    // backup cannot be written, don't touch the player's existing save.
    if (UGameplayStatics::DoesSaveGameExist(Name, 0))
    {
        TArray<uint8> Previous;
        if (!UGameplayStatics::LoadDataFromSlot(Previous, Name, 0) ||
            !UGameplayStatics::SaveDataToSlot(Previous, Name + TEXT("_previous"), 0))
        {
            Session->notice("Cannot back up this slot. Try an empty slot.");
            return false;
        }
    }
    const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, Name, 0);
    if (bSaved)
    {
        Session->setSlot(Slot);
        Recovery.start(*Session);
    }
    Session->notice(bSaved ? "Layout saved   ·   Slot " + std::to_string(Slot) : "Could not save this layout");
    return bSaved;
}

bool APlayroomPawn::LoadLayout(int32 Slot)
{
    if (!Session || Slot < 1 || Slot > 9)
    {
        return false;
    }
    auto* Save =
        Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromSlot(FString::Printf(TEXT("Playroom_%d"), Slot), 0));
    return RestoreLayout(Save, Slot);
}

bool APlayroomPawn::RestoreLayout(UPlayroomSave* Save, int32 Slot)
{
    if (!Save || Save->Layout.IsEmpty() || Save->Layout.Num() > 16 * 1024 * 1024)
    {
        Session->notice("No readable layout in this slot");
        return false;
    }
    const auto* Data = Save->Layout.GetData();
    if (!Session->load(std::vector<uint8_t>(Data, Data + Save->Layout.Num())))
    {
        return false;
    }
    Session->setSlot(Slot);
    Recovery.start(*Session);
    return true;
}

void APlayroomPawn::CaptureAutosave()
{
    if (Session && !Survey && !Menu.title() && !Recovery.capture(*Session, WriteAutosave))
    {
        Session->notice("Could not write autosave.");
        UE_LOG(LogTemp, Warning, TEXT("Failed to write autosave for slot %d"), Recovery.slot());
    }
}

void APlayroomPawn::RefreshSlots()
{
    Menu.autosaves = play::recentAutosaves(ReadAutosaveInfo);
    for (int32 Slot = 1; Slot <= 9; ++Slot)
    {
        const FString Name = FString::Printf(TEXT("Playroom_%d"), Slot);
        auto& Info = Menu.slots[Slot - 1];
        Info = {};
        if (!UGameplayStatics::DoesSaveGameExist(Name, 0))
        {
            continue;
        }
        Info.occupied = true;
        const FString Path = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Name + TEXT(".sav"));
        const auto Time = IFileManager::Get().GetTimeStamp(*Path);
        Info.ticks = Time.GetTicks();
        Info.stamp = Info.ticks ? TCHAR_TO_UTF8(*Time.ToString(TEXT("%Y-%m-%d  %H:%M UTC"))) : "Saved layout";
    }
}

void APlayroomPawn::ShowTitle()
{
    Recovery.stop();
    RefreshSlots();
    Menu.tourAvailable = !GrandTour.empty() && Session->load(GrandTour);
    Menu.cityAvailable = !CityExpress.empty();
    if (!Menu.tourAvailable)
    {
        Session->load(InitialLayout);
    }
    Menu.show(true, Menu.firstEmpty());
}

void APlayroomPawn::ApplyMenu(play::MenuCommand Command)
{
    using Cmd = play::MenuCommand;
    switch (Command)
    {
    case Cmd::None:
        return;
    case Cmd::NewRoom:
    case Cmd::Tour:
    case Cmd::CityExpress:
        if (!Menu.start(*Session, Command, InitialLayout, GrandTour, CityExpress))
        {
            return;
        }
        Recovery.start(*Session);
        break;
    case Cmd::Save:
        if (!SaveLayout(Menu.slot()))
        {
            Menu.error = "Save failed. Try another slot.";
            return;
        }
        break;
    case Cmd::Load:
        if (!LoadLayout(Menu.slot()))
        {
            Menu.error = "Cannot open this slot. Choose another.";
            return;
        }
        break;
    case Cmd::RestoreAuto:
    {
        const FString Path = AutosavePath(Menu.slot(), Menu.autoIndex());
        const int64 Size = IFileManager::Get().FileSize(*Path);
        TArray<uint8> Bytes;
        if (Size <= 0 || Size > 17 * 1024 * 1024 || !FFileHelper::LoadFileToArray(Bytes, *Path) ||
            !RestoreLayout(Cast<UPlayroomSave>(UGameplayStatics::LoadGameFromMemory(Bytes)), Menu.slot()))
        {
            Menu.error = "Cannot open this autosave. Try another version.";
            return;
        }
        Session->notice("Restored autosave for slot " + std::to_string(Menu.slot()));
        break;
    }
    case Cmd::Controls:
        Session->press("h");
        return;
    case Cmd::Title:
        ShowTitle();
        return;
    case Cmd::Quit:
        UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false);
        return;
    case Cmd::Resume:
        break;
    }
    Menu.close();
}
