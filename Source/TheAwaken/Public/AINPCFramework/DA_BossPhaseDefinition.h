// Public/AINPCFramework/DA_BossPhaseDefinition.h
// Doc B12 8.2, guide Step 20. An ordered list of phases; phase 0 is the boss's first. Primary asset type BossPhaseDefinition.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "DA_BossPhaseDefinition.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_BossPhaseDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Phases") TArray<FS_BossPhase> phases;
};
