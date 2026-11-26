// Public/SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "S_SurvivalTickFramework.generated.h"

// Doc B03 section 7. The runtime instance of one meter. Replicated to the owning client only (section 10).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalMeterState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(BlueprintReadOnly)
    float currentValue = 0.0f;

    // Index into the TierThresholds of the definition. 0 is the state with no debuff.
    UPROPERTY(BlueprintReadOnly)
    int32 currentTierIndex = 0;

    // Illness only: which sources are active, for the "why am I sick" display (Survival.IllnessSource.*).
    UPROPERTY(BlueprintReadOnly)
    TArray<FGameplayTag> activeSourceTags;
};

// One standing contribution to the Illness meter (3.4). Server only, never replicated: the tags replicate through
// FS_SurvivalMeterState.activeSourceTags.
USTRUCT()
struct THEAWAKEN_API FS_IllnessSource{
    GENERATED_BODY()

    UPROPERTY()
    FGameplayTag sourceTag;

    // Illness points per in-game hour.
    UPROPERTY()
    float ratePerGameHour = 0.0f;

    // In-game hours left. Only read when hasDuration is true (eating and drinking sources). Cold has no duration.
    UPROPERTY()
    float timeLeftHours = 0.0f;

    UPROPERTY()
    bool hasDuration = false;
};

// Doc B03 section 9. Survival.Meter.TierChanged. Delivery: Server, then local to the owning player (Doc02 19.2).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalTierChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    // The Survival.Meter.* tag of the meter. The Camera adapter uses it as its filter.
    UPROPERTY(BlueprintReadOnly)
    FGameplayTag meterTag;

    UPROPERTY(BlueprintReadOnly)
    int32 oldTier = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 newTier = 0;
};

// Doc B03 section 9. Survival.Meter.CriticalThresholdReached: the meter just entered its first tier that costs health.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalCriticalMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag meterTag;
};

// PROPOSED (closes Camera open item row 4, "the blood amount message"). Survival.Blood.Changed, local to the owning player.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalBloodChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    float amount = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float maxAmount = 100.0f;
};

// ---- Save records (Doc B03 section 7 and 11, Doc R13). Only SaveGame properties are saved, never renamed or reordered (Doc02 19.3). ----

// An eating or drinking source with its time left. Cold is not saved: it is derived from the world after loading.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_IllnessSourceSaveRecord{
    GENERATED_BODY()

    // The tag name, not the tag: a renamed tag then fails soft on load.
    UPROPERTY(SaveGame)
    FName sourceTag;

    UPROPERTY(SaveGame)
    float timeLeftHours = 0.0f;
};

// Tier is not stored: it is derived from currentValue on load against the thresholds of that day.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalMeterSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(SaveGame)
    float currentValue = 0.0f;

    // Illness only.
    UPROPERTY(SaveGame)
    TArray<FS_IllnessSourceSaveRecord> activeSources;
};

// The record of the Character save (Doc B03 section 11). The wrapper exists because Save stores one struct per participant.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    TArray<FS_SurvivalMeterSaveRecord> meters;

    // Section 3.7: the blood amount is saved with the meters.
    UPROPERTY(SaveGame)
    float bloodAmount = 0.0f;
};
