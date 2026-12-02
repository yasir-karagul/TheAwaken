#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "DA_HarvestProfile.generated.h"

// B08 §7.1. One instance per enemy archetype (§13). Adding a new enemy's yield is a designer task, never a code path (3.3).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HarvestProfile : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("HarvestProfile"));
    }
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // 3.6 (HD3, HD6): the dying enemy's tag resolves to this profile; exact match first, then each parent.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Harvest.Archetype")) FGameplayTag archetypeTag;
    // Localization key of the object name in the prompt (Doc R10 3.3: keys, never sentences). PLACEHOLDER values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName displayNameKey;

    // 3.1: the deterministic table. No weights, no chances.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yield") TArray<FS_HarvestYieldEntry> yieldEntries;
    // HD9: also grant the victim's carried weapon (quantity 1, never multiplied). The Bandit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yield") bool includesCarriedWeapon = false;

    // 3.2 (resolved): a harvest tool gives full speed and full yield. Seconds of the hold (a short real-time timer, Doc02 19.4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.1")) float toolDuration = 4.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.01")) float toolYieldMultiplier = 1.0f;
    // 3.2: bare hands still work, slower and with less (never blocked). PROPOSED values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.1")) float bareHandedDuration = 8.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.01")) float bareHandedYieldMultiplier = 0.5f;
    // Doc B18 3.9: how loud the hold is. 0 = quiet. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0")) float harvestNoiseLoudness = 0.2f;

    // 3.4: real seconds an untouched corpse stays. Per profile: a rare monster may persist longer (HD14). PROPOSED values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse", meta = (ClampMin = "1")) float despawnSeconds = 600.0f;
    // 3.2, B07 3.1 (A93): a carried corpse is Heavy. The number of carry slots it fills. PROPOSED 2 (both hands).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse", meta = (ClampMin = "1")) int32 carrySlotCost = 2;
    // The label B07 shows in its slot, its log and its debug view (IBPI_CarryableActor::getCarryLabel).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse") FName carryLabel = TEXT("Corpse");

    float getDuration(E_HarvestToolKind toolKind) const{
        return toolKind == E_HarvestToolKind::Tool ? toolDuration : bareHandedDuration;
    }
    float getYieldMultiplier(E_HarvestToolKind toolKind) const{
        return toolKind == E_HarvestToolKind::Tool ? toolYieldMultiplier : bareHandedYieldMultiplier;
    }
};
