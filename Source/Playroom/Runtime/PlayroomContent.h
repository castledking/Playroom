#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PlayroomContent.generated.h"

namespace play { struct Room; }

UENUM(BlueprintType)
enum class EPlayroomForm : uint8 { Box, Cylinder, Sphere };

USTRUCT(BlueprintType)
struct FPlayroomShape
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Center = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Size = FVector(10);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRotator Rotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FColor Color = FColor::White;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EPlayroomForm Form = EPlayroomForm::Box;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSolid = true;
};

USTRUCT(BlueprintType)
struct FPlayroomSocket
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Location = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float OutwardYaw = 180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Compatibility = TEXT("standard");
};

UENUM(BlueprintType)
enum class EPlayroomTravel : uint8 { Both, FromTo, ToFrom };

UENUM(BlueprintType)
enum class EPlayroomVehicle : uint8 { None, Engine, Carriage };

USTRUCT(BlueprintType)
struct FPlayroomPath
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 From = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 To = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector FirstControl = FVector(10,0,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector SecondControl = FVector(20,0,0);
    /** Used for a buffer stop (To = -1). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Terminal = FVector(30,0,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EPlayroomTravel Travel = EPlayroomTravel::Both;
};

/** Define either a toy/prop with local shapes or a track with sockets and cubic paths. */
UCLASS(BlueprintType)
class PLAYROOM_API UPlayroomItem : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Key;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Category = TEXT("Furniture");
    UPROPERTY(EditAnywhere, BlueprintReadOnly) EPlayroomVehicle Vehicle = EPlayroomVehicle::None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FPlayroomShape> Shapes;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FPlayroomSocket> Sockets;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FPlayroomPath> Paths;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 SwitchSocket = -1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float BufferLength = 0;

    bool Install(play::Room& Room) const;
};
