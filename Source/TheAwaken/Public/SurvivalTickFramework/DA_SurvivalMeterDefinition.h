// Public/SurvivalTickFramework/DA_SurvivalMeterDefinition.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "DA_SurvivalMeterDefinition.generated.h"

class UGameplayEffect;

// Doc B03 8.1. One asset per meter: Hunger, Thirst, Fatigue, Illness. A fifth meter is a new asset (and a new enum value).
// Every number here is a PLACEHOLDER set in playtest (Doc B03 13, Index A100; Doc00 2.7: numbers are data).
// The three tier arrays are PARALLEL: index i describes tier i. Tier 0 is the state with no debuff, so tierThresholds[0]
// is ignored and tierEffects[0] stays empty.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SurvivalMeterDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    // Text key of the meter name (Doc R10 3.3: player-facing text is a key, never a sentence).
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    FName meterNameKey;

    UPROPERTY(EditDefaultsOnly, Category = "Meter", meta = (ClampMin = "1"))
    float maxValue = 100.0f;

    // At world creation (3.1, Index A106 S3-F15): Hunger, Thirst and Fatigue start at the maximum, Illness at 0.
    UPROPERTY(EditDefaultsOnly, Category = "Meter", meta = (ClampMin = "0"))
    float startValue = 100.0f;

    // False for Hunger, Thirst and Fatigue (a LOW value is bad). True for Illness (a HIGH value is bad).
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    bool worseWhenHigher = false;

    // Value change per in-game hour, SIGNED (Hunger: negative, it empties). Unused by Illness, which sums its sources (3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Decay")
    float baselineDecayRatePerGameHour = 0.0f;

    // The value at which tier i BEGINS. Hunger (a low value is bad) walks downward: tier i starts when value <= threshold.
    // Illness (a high value is bad) walks upward: tier i starts when value >= threshold. Entry 0 is ignored.
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<float> tierThresholds;

    // The Infinite GameplayEffect applied while the meter sits in tier i. Entry 0 stays empty. Each effect must include the
    // penalties of the lower tiers, because only one tier effect per meter is active at a time.
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<TSubclassOf<UGameplayEffect>> tierEffects;

    // Text key of each tier name, for the UI (for example Survival.Hunger.Tier2.Name).
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<FName> tierNameKeys;

    // Direct health loss per in-game hour in tier i (0 = none). PROPOSED: replaces bBottomTierDrainsHP and
    // HPDrainRatePerGameHour of the spec, because Illness drains in two tiers (3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Health drain")
    TArray<float> hpDrainPerGameHourByTier;

    // The DamageType.* tag the drain is sent with (Starvation, Dehydration or Illness). Body damage: armor does not reduce it.
    UPROPERTY(EditDefaultsOnly, Category = "Health drain")
    FGameplayTag drainDamageTypeTag;

    // Hunger and Thirst only (3.8): the meter counts as hungry or thirsty from this tier on. -1 = the meter never limits regeneration.
    // Starting value 2 (Hungry or Dehydrated), Doc R08 item 31.
    UPROPERTY(EditDefaultsOnly, Category = "Health regeneration")
    int32 healthRegenLimitTierIndex = -1;

    // Doc B02 respawn (Index A96, question 140): true for Hunger and Thirst, which a respawn sets to RespawnMeterPercent of the maximum.
    // False for Fatigue and Illness, which a respawn leaves alone. A flag of its own, so a later change to sleepRule never changes what a respawn does.
    UPROPERTY(EditDefaultsOnly, Category = "Respawn")
    bool resetsOnRespawn = false;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep")
    E_SurvivalSleepRule sleepRule = E_SurvivalSleepRule::None;

    // 3.2a, confirmed gameplay rules kept as data: a value at or above this share of the maximum keeps highFactor, below it keeps lowFactor.
    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostHalfFraction = 0.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostHighFactor = 0.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostLowFactor = 0.3f;

    int32 getTierCount() const{
        return tierThresholds.Num();
    }

    float getHpDrainForTier(int32 tierIndex) const{
        return hpDrainPerGameHourByTier.IsValidIndex(tierIndex) ? hpDrainPerGameHourByTier[tierIndex] : 0.0f;
    }

    // The first tier that costs health, or INDEX_NONE. CriticalThresholdReached fires on entering it.
    int32 getFirstDrainTier() const{
        for(int32 tier = 0; tier < hpDrainPerGameHourByTier.Num(); tier++){
            if(hpDrainPerGameHourByTier[tier] > 0.0f){
                return tier;
            }
        }
        return INDEX_NONE;
    }

    // Data check, run once at start-up. False when the arrays do not line up or the thresholds are not in order.
    bool isDefinitionValid(FString& problem) const;
};
