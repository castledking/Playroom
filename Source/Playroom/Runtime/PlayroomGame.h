#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SaveGame.h"
#include "Core/Sandbox.h"
#include "Core/GameMenu.h"
#include "PlayroomGame.generated.h"

class UCameraComponent;
class UInputMappingContext;
class UTexture2D;
class UPlayroomItem;
class UPlayroomScene;
struct FInputActionValue;

UCLASS()
class PLAYROOM_API UPlayroomSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) TArray<uint8> Layout;
};

UCLASS()
class PLAYROOM_API APlayroomGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APlayroomGameMode();
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
};

UCLASS()
class PLAYROOM_API APlayroomHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    UPROPERTY(Transient) TMap<FString, TObjectPtr<UTexture2D>> Icons;
    UPROPERTY(Transient) TMap<int32, TObjectPtr<UTexture2D>> Corners;
};

UCLASS(Blueprintable, Config=Game)
class PLAYROOM_API APlayroomPawn : public APawn
{
    GENERATED_BODY()
public:
    APlayroomPawn();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Component) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Playroom") TObjectPtr<UCameraComponent> Eyes;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Playroom") TObjectPtr<UPlayroomScene> Scene;
    UPROPERTY(Config, EditDefaultsOnly, Category="Playroom") FVector RoomSize = FVector(724,840,260);
    UPROPERTY(Config, EditDefaultsOnly, Category="Playroom") FVector2D RecessSize = FVector2D(224,310);
    UPROPERTY(Config, EditDefaultsOnly, Category="Playroom") FVector ClosetSize = FVector(204,230,159);
    UPROPERTY(Config, EditDefaultsOnly, Category="Playroom", meta=(ClampMin="20",ClampMax="70")) double StairSlopeDegrees = 45;
    UPROPERTY(EditDefaultsOnly, Category="Playroom") TArray<TObjectPtr<UPlayroomItem>> AdditionalItems;
    UFUNCTION(BlueprintCallable, Category="Playroom") bool Retrieve(const FString& ItemKey);
    UFUNCTION(BlueprintCallable, Category="Playroom") bool PlaceHeldItem();
    UFUNCTION(BlueprintCallable, Category="Playroom") bool UseObject(int32 ObjectId);
    UFUNCTION(BlueprintCallable, Category="Playroom") bool ReturnToStorage(int32 ObjectId);
    UFUNCTION(BlueprintPure, Category="Playroom") int32 FocusedObject() const;
    UFUNCTION(BlueprintCallable, Category="Playroom") void UndoEdit(bool bRedo=false);
    UFUNCTION(BlueprintCallable, Category="Playroom") bool SaveLayout(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Playroom") bool LoadLayout(int32 Slot);

    const play::Frame& GetPlayroomFrame() const { return LastFrame; }
private:
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Controls;
    TUniquePtr<play::Sandbox> Session;
    play::Frame LastFrame;
    TOptional<float> ForegroundLimit;
    void UpdateFrameLimit(bool bFocused);
    play::GameMenu Menu;
    play::Autosave Recovery;
    std::vector<uint8_t> InitialLayout;
    std::vector<uint8_t> GrandTour;
    std::vector<uint8_t> CityExpress;
    void RefreshSlots();
    void CaptureAutosave();
    bool RestoreLayout(UPlayroomSave* Save, int32 Slot);
    void ShowTitle();
    void ApplyMenu(play::MenuCommand Command);
    bool HasMenu() const { return Menu.open() || (Session && Session->menuOpen()); }
    play::Motion Move;
    TSharedPtr<struct FPlayroomSurvey> Survey;
    void Input(const FInputActionValue& Value, FString Code);
    void Held(const FInputActionValue& Value, FString Code);
    void UpdateScene();
    void MenuPointer(bool bClick = false);
    bool bMenuCursor = false;
    bool bRecapturePending = false;
    bool bReceivedMotion = false;
    FVector2D LastPointer{-1., -1.};
};
