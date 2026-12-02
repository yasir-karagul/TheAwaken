// Private/AINPCFramework/DA_BossPhaseDefinition.cpp
#include "AINPCFramework/DA_BossPhaseDefinition.h"

FPrimaryAssetId UDA_BossPhaseDefinition::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("BossPhaseDefinition")), GetFName());
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_BossPhaseDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(phases.Num() == 0){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: phases is empty"), *GetName())));
        return EDataValidationResult::Invalid;
    }
    for(int32 index = 1; index < phases.Num(); index++){
        if(phases[index].triggers.Num() == 0){
            context.AddError(FText::FromString(FString::Printf(TEXT("%s: phase %d has no trigger and can never be entered"), *GetName(), index)));
            result = EDataValidationResult::Invalid;
        }
        for(const FS_BossPhaseTriggerRow& trigger : phases[index].triggers){
            if(trigger.kind == E_BossPhaseTrigger::HealthBelowFraction && (trigger.value <= 0.0f || trigger.value >= 1.0f)){
                context.AddError(FText::FromString(FString::Printf(TEXT("%s: phase %d HealthBelowFraction must be between 0 and 1"), *GetName(), index)));
                result = EDataValidationResult::Invalid;
            }
        }
    }
    return result;
}
#endif
