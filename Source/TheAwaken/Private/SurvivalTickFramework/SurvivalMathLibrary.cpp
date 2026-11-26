#include "SurvivalTickFramework/SurvivalMathLibrary.h"

int32 USurvivalMathLibrary::computeTier(float value, const TArray<float>& tierThresholds, bool worseWhenHigher){
    for(int32 tier = tierThresholds.Num() - 1; tier >= 1; tier--){
        const bool crossed = worseWhenHigher ? value >= tierThresholds[tier] : value <= tierThresholds[tier];
        if(crossed){
            return tier;
        }
    }
    return 0;
}

bool USurvivalMathLibrary::areThresholdsOrdered(const TArray<float>& tierThresholds, bool worseWhenHigher){
    for(int32 tier = 2; tier < tierThresholds.Num(); tier++){
        const bool worse = worseWhenHigher ? tierThresholds[tier] > tierThresholds[tier - 1] : tierThresholds[tier] < tierThresholds[tier - 1];
        if(!worse){
            return false;
        }
    }
    return true;
}

float USurvivalMathLibrary::stepValue(float value, float ratePerGameHour, float gameHours, float maxValue){
    return FMath::Clamp(value + ratePerGameHour * gameHours, 0.0f, maxValue);
}

float USurvivalMathLibrary::secondsToGameHours(float realSeconds, float realSecondsPerGameDay){
    if(realSecondsPerGameDay <= 0.0f || realSeconds <= 0.0f){
        return 0.0f;
    }
    return realSeconds / realSecondsPerGameDay * 24.0f;
}

float USurvivalMathLibrary::roundToWholePoint(float value){
    return static_cast<float>(FMath::FloorToInt(value + 0.5f + 0.0001f));
}

float USurvivalMathLibrary::applySleepCost(float valueBeforeSleep, float maxValue, float halfFraction, float highFactor, float lowFactor){
    const float shown = roundToWholePoint(valueBeforeSleep);
    if(shown <= 0.0f){
        return 0.0f;
    }
    const float factor = shown >= maxValue * halfFraction ? highFactor : lowFactor;
    return roundToWholePoint(shown * factor);
}

float USurvivalMathLibrary::sumIllnessRate(const TArray<FS_IllnessSource>& sources, float rateCap){
    float sum = 0.0f;
    for(int32 index = 0; index < sources.Num(); index++){
        // The same source never stacks with itself: only the strongest entry of a tag counts.
        bool isStrongestOfItsTag = true;
        for(int32 other = 0; other < sources.Num(); other++){
            if(other == index || sources[other].sourceTag != sources[index].sourceTag){
                continue;
            }
            const bool otherIsStronger = sources[other].ratePerGameHour > sources[index].ratePerGameHour;
            const bool tieGoesToTheEarlierEntry = sources[other].ratePerGameHour == sources[index].ratePerGameHour && other < index;
            if(otherIsStronger || tieGoesToTheEarlierEntry){
                isStrongestOfItsTag = false;
                break;
            }
        }
        if(isStrongestOfItsTag){
            sum += FMath::Max(0.0f, sources[index].ratePerGameHour);
        }
    }
    return rateCap >= 0.0f ? FMath::Min(sum, rateCap) : sum;
}

float USurvivalMathLibrary::washBlood(float amount, float washPerGameHour, float gameHours){
    return FMath::Max(0.0f, amount - washPerGameHour * gameHours);
}
