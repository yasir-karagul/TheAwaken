#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_ClimbAnimSet.generated.h"

class UAnimMontage;
class UAnimSequenceBase;

// R07 3.17: the animations of one climb kind. There are no first-person arm versions (problem 3).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ClimbAnimSet : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(TEXT("ClimbAnimSet"), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mount") TSoftObjectPtr<UAnimMontage> mountBottom;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mount") TSoftObjectPtr<UAnimMontage> mountTop;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loop") TSoftObjectPtr<UAnimSequenceBase> climbUp;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loop") TSoftObjectPtr<UAnimSequenceBase> climbDown;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loop") TSoftObjectPtr<UAnimSequenceBase> hold;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dismount") TSoftObjectPtr<UAnimMontage> dismountTop;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dismount") TSoftObjectPtr<UAnimMontage> dismountBottom;
    // PROPOSED (guide): the speed (cm/s) the loops were authored at, for the play rate (Step 12).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loop", meta = (ClampMin = "0")) float authoredSpeedUp = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loop", meta = (ClampMin = "0")) float authoredSpeedDown = 0.0f;
};
