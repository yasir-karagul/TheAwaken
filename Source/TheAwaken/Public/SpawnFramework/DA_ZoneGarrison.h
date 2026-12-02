// Public/SpawnFramework/DA_ZoneGarrison.h
// Doc R14 §8, 3.4, 3.5, guide Step 3. One asset per enemy zone or dungeon. Primary asset type ZoneGarrison.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SpawnFramework/01Structs/S_SpawnFramework.h"
#include "DA_ZoneGarrison.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ZoneGarrison : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // The B12 zone it fills.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Garrison") FName zoneId;
    // PROPOSED (guide, problem 12): ordered by minDaysPassed.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Garrison") TArray<FS_GarrisonStage> stages;
    // 3.5: "about 10 in-game days, tunable, per zone".
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regarrison", meta = (ClampMin = "1")) int32 regarrisonDays = 10;
    // Main world only; a dungeon reads its DT_DungeonDefinition row's respawnsEnemies (Step 13).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regarrison") bool canRegarrison = true;
    // PROPOSED (guide, problem 34): None = main world.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regarrison") FName dungeonId;

    // The last stage whose minDaysPassed - dayShift is at or below daysPassed; null when none qualifies yet (S5-F30). Beyond the last stage
    // the last one keeps applying (A93).
    const FS_GarrisonStage* activeStage(int64 daysPassed, int32 dayShift) const;
    void collectProblems(TArray<FString>& errors, TArray<FString>& warnings) const;
};
