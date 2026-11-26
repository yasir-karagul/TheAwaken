// Public/SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "E_SurvivalTickFramework.generated.h"

// Doc B03 section 5. Fixed and small: adding a fifth meter is a deliberate code change.
// Tier index is deliberately not an enum (tier count and meaning differ per meter): it is a plain integer
// resolved against the TierThresholds of the meter's DA_SurvivalMeterDefinition.
UENUM(BlueprintType)
enum class E_SurvivalMeterType : uint8{
    Hunger,
    Thirst,
    Fatigue,
    Illness
};

// Doc B03 3.2a and 3.3 (PROPOSED name). What a successful sleep does to a meter. Chosen per meter in the data asset.
UENUM(BlueprintType)
enum class E_SurvivalSleepRule : uint8{
    // Illness: sleeping does not change it.
    None,
    // Hunger and Thirst: the sleep cost of 3.2a (the value after waking is a share of the value before).
    Cost,
    // Fatigue: back to Rested (the maximum).
    ResetToMax
};
