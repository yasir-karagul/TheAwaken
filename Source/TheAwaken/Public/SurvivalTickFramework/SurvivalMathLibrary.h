// Public/SurvivalTickFramework/SurvivalMathLibrary.h
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "SurvivalMathLibrary.generated.h"

// The pure arithmetic of Doc B03: numbers in, numbers out, no world and no game instance. Tier 1 tests run against it
// in seconds (Doc B22 3.7). USurvivalMeterComponent only gathers the inputs and calls these.
UCLASS()
class THEAWAKEN_API USurvivalMathLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()
public:
    // 3.1. The tier a value falls in. Entry 0 of tierThresholds is ignored (tier 0 is the default).
    // worseWhenHigher false: tier i (i >= 1) begins when value <= tierThresholds[i]. true: when value >= tierThresholds[i].
    // The highest tier whose threshold is crossed wins.
    static int32 computeTier(float value, const TArray<float>& tierThresholds, bool worseWhenHigher);

    // Data check: from entry 1 on, every threshold is strictly worse than the one before it.
    static bool areThresholdsOrdered(const TArray<float>& tierThresholds, bool worseWhenHigher);

    // 3.1. One step of the baseline change. The result stays between 0 and maxValue.
    static float stepValue(float value, float ratePerGameHour, float gameHours, float maxValue);

    // Doc03 section 3.1 / Doc R12 3.1: real seconds to in-game hours (24 hours make one in-game day).
    static float secondsToGameHours(float realSeconds, float realSecondsPerGameDay);

    // 3.2a. The value after a sleep: first round the value to a whole point, then test it against half of the maximum,
    // then multiply and round to a whole point again. A result of exactly half a point rounds up (Index A96, question 142).
    static float applySleepCost(float valueBeforeSleep, float maxValue, float halfFraction, float highFactor, float lowFactor);

    // 3.4. The Illness rate per in-game hour: different sources add, the same source never stacks with itself (the
    // strongest entry of a tag counts), and the sum has a cap (Index A100). A cap below zero means no cap.
    static float sumIllnessRate(const TArray<FS_IllnessSource>& sources, float rateCap);

    // 3.7. The blood amount after washing for some in-game hours. Never below zero.
    static float washBlood(float amount, float washPerGameHour, float gameHours);

    // Round half up, with a tiny allowance so 10.5 stored as 10.499999 still rounds up.
    static float roundToWholePoint(float value);
};
