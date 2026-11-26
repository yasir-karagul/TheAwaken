#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "GameplayEffect.h"   // TSubclassOf<UGameplayEffect>::Get() needs the complete type
#include "SurvivalTickFramework/SurvivalMathLibrary.h"

bool UDA_SurvivalMeterDefinition::isDefinitionValid(FString& problem) const{
    const int32 tierCount = tierThresholds.Num();
    if(tierCount < 2){
        problem = TEXT("needs at least two tiers (tier 0 and one debuff tier)");
        return false;
    }
    if(tierEffects.Num() != tierCount){
        problem = FString::Printf(TEXT("tierEffects has %d entries, tierThresholds has %d: they must be parallel"), tierEffects.Num(), tierCount);
        return false;
    }
    if(tierEffects[0].Get() != nullptr){
        problem = TEXT("tierEffects[0] must be empty: tier 0 has no debuff");
        return false;
    }
    if(hpDrainPerGameHourByTier.Num() != 0 && hpDrainPerGameHourByTier.Num() != tierCount){
        problem = TEXT("hpDrainPerGameHourByTier must be empty or parallel to tierThresholds");
        return false;
    }
    if(!USurvivalMathLibrary::areThresholdsOrdered(tierThresholds, worseWhenHigher)){
        problem = TEXT("tierThresholds must get worse with every tier (descending when a low value is bad, ascending when a high value is bad)");
        return false;
    }
    if(maxValue <= 0.0f){
        problem = TEXT("maxValue must be above zero");
        return false;
    }
    return true;
}