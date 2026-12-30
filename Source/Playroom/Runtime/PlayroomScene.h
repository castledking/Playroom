#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "PlayroomScene.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMesh;
namespace play { struct Frame; struct Room; }

/** Instanced replacement for the blockout. Static groups only change after an edit. */
UCLASS(ClassGroup=(Playroom), meta=(BlueprintSpawnableComponent))
class PLAYROOM_API UPlayroomScene : public USceneComponent
{
    GENERATED_BODY()
public:
    UPlayroomScene();
    void LightRoom(const play::Room& Room);
    void Present(const play::Frame& Frame);

    UPROPERTY(EditAnywhere, Category="Art") TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY(EditAnywhere, Category="Art") TObjectPtr<UMaterialInterface> Ghost;
    /** Mesh in cm, local origin matches its shape recipe. Use "right.branch" for the alternate points. */
    UPROPERTY(EditDefaultsOnly, Category="Art") TMap<FName,TObjectPtr<UStaticMesh>> MeshOverrides;
private:
    UPointLightComponent* Light(FVector Pos, FLinearColor Color, float Power, float Radius, bool bShadows);
    UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> ReadingLamps;
    UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> BridgeLamps;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> LampFinish;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> LampGlass;
    UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> DeskLamps;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> TrackFinish;
    TMap<FString,uint32> TrackIndices;
    TMap<FName,uint32> OverrideIndices;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Primitives;
    UPROPERTY(Transient) TMap<uint32,TObjectPtr<UInstancedStaticMeshComponent>> Groups;
    TMap<uint32, TArray<FTransform>> PreviousMovingBatches;
    uint32 Revision=0;
};
