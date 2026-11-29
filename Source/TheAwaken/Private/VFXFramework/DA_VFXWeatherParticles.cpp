#include "VFXFramework/DA_VFXWeatherParticles.h"

#include "UObject/Class.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/DA_VFXEffectDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_VFXWeatherParticles::getPrimaryAssetType(){
    return FPrimaryAssetType(FName(TEXT("VFXWeatherParticles")));
}

FPrimaryAssetId UDA_VFXWeatherParticles::GetPrimaryAssetId() const{
    if(HasAnyFlags(RF_ClassDefaultObject)){
        return Super::GetPrimaryAssetId();
    }

    return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
}

FGameplayTag UDA_VFXWeatherParticles::getEffectTag(E_WeatherType weatherType) const{
    const FGameplayTag* found = effectByWeather.Find(weatherType);
    return found != nullptr ? *found : FGameplayTag();
}

#if WITH_EDITOR
EDataValidationResult UDA_VFXWeatherParticles::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);

    // Weather effects are Persistent: one effect follows the player for the whole weather period.
    for(const TPair<E_WeatherType, FGameplayTag>& pair : effectByWeather){
        const FString weatherName = UEnum::GetValueAsString(pair.Key);

        if(!pair.Value.IsValid()){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s has an empty tag. Remove the entry for a weather type with no effect."), *weatherName)));
            result = EDataValidationResult::Invalid;
            continue;
        }

        const UDA_VFXEffectDefinition* definition = UDA_VFXEffectDefinition::findDefinitionInEditor(pair.Value);
        if(definition == nullptr){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s uses %s, which no DA_VFXEffect_* defines."), *weatherName, *pair.Value.ToString())));
            result = EDataValidationResult::Invalid;
        }else if(definition->lifetimeMode != E_EffectLifetimeMode::Persistent){
            context.AddError(FText::FromString(FString::Printf(TEXT("effectByWeather: %s uses %s, which must be Persistent."), *weatherName, *pair.Value.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    // The bolt is Temporary: a one-shot.
    if(lightningEffectTag.IsValid()){
        const UDA_VFXEffectDefinition* definition = UDA_VFXEffectDefinition::findDefinitionInEditor(lightningEffectTag);
        if(definition == nullptr){
            context.AddError(FText::FromString(FString::Printf(TEXT("lightningEffectTag %s is not defined by any DA_VFXEffect_*."), *lightningEffectTag.ToString())));
            result = EDataValidationResult::Invalid;
        }else if(definition->lifetimeMode != E_EffectLifetimeMode::Temporary){
            context.AddError(FText::FromString(FString::Printf(TEXT("lightningEffectTag %s must be Temporary."), *lightningEffectTag.ToString())));
            result = EDataValidationResult::Invalid;
        }
    }

    if(strengthParameter.IsNone() || shelterParameter.IsNone()){
        context.AddError(FText::FromString(TEXT("strengthParameter and shelterParameter must be set.")));
        result = EDataValidationResult::Invalid;
    }

    if(updateIntervalSeconds <= 0.0f){
        context.AddError(FText::FromString(TEXT("updateIntervalSeconds must be above 0.")));
        result = EDataValidationResult::Invalid;
    }

    if(!GetName().StartsWith(TEXT("DA_VFXWeatherParticles_"))){
        context.AddWarning(FText::FromString(TEXT("The asset name should start with DA_VFXWeatherParticles_.")));
    }

    return result;
}
#endif
