// Public/SpawnFramework/DA_SpawnWaveDefinition.h
// Doc R14 §8, 3.8, guide Step 3. One asset per ambient population group. Primary asset type SpawnWaveDefinition.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "SpawnFramework/01Structs/S_SpawnFramework.h"
#include "DA_SpawnWaveDefinition.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SpawnWaveDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wave", meta = (Categories = "Spawn.Group")) FGameplayTag populationGroupTag;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wave") TArray<FS_SpawnWaveEntry> entries;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Budget") E_PopulationScalingMode scalingMode = E_PopulationScalingMode::PerPlayerCount;
    // PROPOSED (guide, problem 29): the group budget before player scaling.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Budget", meta = (ClampMin = "1")) int32 maxAlive = 5;

    // The data check that needs only this asset. Each line names the asset and the field.
    void collectProblems(TArray<FString>& errors) const;
};
