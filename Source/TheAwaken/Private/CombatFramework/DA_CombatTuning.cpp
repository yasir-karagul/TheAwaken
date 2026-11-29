#include "CombatFramework/DA_CombatTuning.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

// R03 3.9 and Doc02 19.8: the data check fails on a value that would make a rule meaningless.
EDataValidationResult UDA_CombatTuning::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(meleeArcRays < 1){
        context.AddError(FText::FromString(TEXT("meleeArcRays must be at least 1")));
        result = EDataValidationResult::Invalid;
    }
    if(baseSwingSeconds <= 0.0f || baseFullDrawSeconds <= 0.0f){
        context.AddError(FText::FromString(TEXT("baseSwingSeconds and baseFullDrawSeconds must be above 0")));
        result = EDataValidationResult::Invalid;
    }
    if(blockMitigationFraction < 0.0f || blockMitigationFraction > 1.0f){
        context.AddError(FText::FromString(TEXT("blockMitigationFraction must be between 0 and 1")));
        result = EDataValidationResult::Invalid;
    }
    if(arrowBreakChance < 0.0f || arrowBreakChance > 1.0f){
        context.AddError(FText::FromString(TEXT("arrowBreakChance must be between 0 and 1")));
        result = EDataValidationResult::Invalid;
    }
    if(minimumAttackDamage < 0.0f){
        context.AddError(FText::FromString(TEXT("minimumAttackDamage cannot be negative")));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif
