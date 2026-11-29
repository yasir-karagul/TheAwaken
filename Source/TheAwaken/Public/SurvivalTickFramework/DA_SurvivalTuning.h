// Public/SurvivalTickFramework/DA_SurvivalTuning.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CosmeticEventsEnvironmentPresentationFramework/00Enums/E_CosmeticEventsEnvironmentPresentationFramework.h"
#include "DA_SurvivalTuning.generated.h"

// PROPOSED (guide addition to Doc B03 8): the numbers that belong to no single meter. All PLACEHOLDERS to tune in playtest.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SurvivalTuning : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // ---- The meter timer (Doc02 5: a repeating server timer, never Tick) ----
    // Real seconds between steps. Each step converts the elapsed real seconds to in-game hours (Doc R12 GetRealSecondsPerGameDay).
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "0.5"))
    float stepIntervalSeconds = 5.0f;

    // A step never covers more real seconds than this (a hitch must not starve the player in one go).
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "1"))
    float maxStepSeconds = 30.0f;

    // Direct health loss is paid in whole chunks of this many points, so a player is not hit by 0.1 point every step.
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "0.1"))
    float hpDrainChunk = 1.0f;

    // ---- Illness (3.4) ----
    // Illness points per in-game hour for each registered source (UntreatedWater, SpoiledFood, RawMeat, Blood). Cold comes from Doc B14.
    UPROPERTY(EditDefaultsOnly, Category = "Illness")
    TMap<FGameplayTag, float> illnessSourceRatesPerGameHour;

    // The summed rate is limited (Index A100). Starting value: twice the strongest single source.
    UPROPERTY(EditDefaultsOnly, Category = "Illness", meta = (ClampMin = "0"))
    float illnessRateCapPerGameHour = 10.0f;

    // Multiplies the number Doc B14 returns from GetColdExposureRate before warm clothing is applied.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0"))
    float coldRateScale = 1.0f;

    // The warm-armor hook (Doc B03 amendment A26-A45): each point of warmth (Doc R05 getTotalWarmth) removes this share of the cold rate.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0", ClampMax = "1"))
    float coldReductionPerWarmthPoint = 0.01f;

    // The most warm clothing can remove.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0", ClampMax = "1"))
    float maxColdReduction = 0.8f;

    // One-shot Illness bump when the player enters freezing water (Doc B14 3.5, Survival.Event.Immersion).
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0"))
    float immersionIllnessBump = 10.0f;

    // ---- Blood (3.7) ----
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "1"))
    float bloodMaxAmount = 100.0f;

    // Water bodies that wash blood off (3.7: a river or the sea).
    UPROPERTY(EditDefaultsOnly, Category = "Blood")
    TArray<E_WaterKind> bloodWashWaterKinds = {E_WaterKind::River, E_WaterKind::Sea};

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodWashInWaterPerGameHour = 60.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodWashInRainPerGameHour = 20.0f;

    // Rain washes only from this rain strength (Doc B14 getRainStrength, 0 to 100) ...
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "100"))
    float rainWashMinStrength = 20.0f;

    // ... and only while the shelter value (0 to 1, Doc B14) is below this, and the player is not indoors.
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "1"))
    float rainWashMaxShelter = 0.5f;

    // PROPOSED: blood at or above this amount can make the player ill (a roll each time the amount rises across it).
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodIllnessThreshold = 40.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "1"))
    float bloodIllnessChance = 0.3f;

    // In-game hours the Blood source lasts (the same SourceDuration rule as eating and drinking sources, 3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodSourceDurationHours = 6.0f;

    float getSourceRate(const FGameplayTag& sourceTag) const{
        const float* rate = illnessSourceRatesPerGameHour.Find(sourceTag);
        return rate != nullptr ? *rate : 0.0f;
    }

    bool washesInWaterKind(E_WaterKind kind) const{
        return bloodWashWaterKinds.Contains(kind);
    }
};
