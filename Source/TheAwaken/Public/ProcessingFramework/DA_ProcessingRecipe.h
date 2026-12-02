#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_ProcessingRecipe.generated.h"

// B10 §6: one transformation. A new food, crop or smelt is a new asset, never new code (3.1).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ProcessingRecipe : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("ProcessingRecipe"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), recipeId);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif

    // The stable id (Doc02 19.3): jobs and saves store it. R01's linkedProcessingRecipe names it. Never rename after release.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName recipeId;

    // §6 InputItemID. For a container recipe: the item INSIDE the Portable Container (unclean water).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe") FName inputItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe") FName outputItemId;
    // Per finished unit. A container recipe converts the whole content instead (PD10).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "1")) int32 outputQuantity = 1;
    // §6 Duration, in GAME seconds (PD7). The boil is PLACEHOLDER 600 (10 in-game minutes, 3.6). Unused by a growth recipe.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "0")) int32 durationSeconds = 600;
    // §6 RequiredStationTag: the station must carry it (3.1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (Categories = "Station")) FGameplayTag requiredStationTag;

    // §6 bIsGrowthType (3.2): days, not seconds; Ready waits for a Harvest.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth") bool isGrowthType = false;
    // 3.5: growing days needed (Spring, Summer, Fall rollovers; the partial day at planting never counts).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1", EditCondition = "isGrowthType")) int32 growthDays = 3;

    // §6 bRepeatWhileInputAvailable (3.4): one unit of a fed stack per cycle, furnace and sawmill.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mode") bool repeatWhileInputAvailable = false;
    // PD10 (3.6): the input is a Portable Container holding inputItemId; at the end its WHOLE content becomes outputItemId.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mode") bool convertsContainerContents = false;
};
