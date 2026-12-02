#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_ClimbKind.generated.h"

class UDA_ClimbAnimSet;

// R07 3.17: one climb kind (Ladder, Rope). A new kind is a new Locomotion.ClimbKind leaf plus a new asset; nothing in R07 names a ladder.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ClimbKind : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("ClimbKind"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kind", meta = (Categories = "Locomotion.ClimbKind")) FGameplayTag kindTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kind") TSoftObjectPtr<UDA_ClimbAnimSet> animSet;
    // cm per second.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kind", meta = (ClampMin = "0")) float climbSpeedUp = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kind", meta = (ClampMin = "0")) float climbSpeedDown = 0.0f;
    // Degrees each way the camera may turn from the route facing (Doc B04 owns the clamp).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Kind", meta = (ClampMin = "0", ClampMax = "180")) float climbLookLimit = 0.0f;
    // Where the climber hangs, from the route point, in the route frame (X = facing, Z = up).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Offsets") FVector mountBottomOffset = FVector::ZeroVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Offsets") FVector mountTopOffset = FVector::ZeroVector;
    // PROPOSED (guide): where the climber stands after a dismount, from that end, in the route frame.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Offsets") FVector landingBottomOffset = FVector::ZeroVector;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Offsets") FVector landingTopOffset = FVector::ZeroVector;
};
