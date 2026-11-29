#include "CharacterAnimationFramework/DA_ClimbKind.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ClimbKind::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const TCHAR* text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(!kindTag.IsValid()){
        fail(TEXT("kindTag is empty: a climb kind is a Locomotion.ClimbKind leaf (3.17)."));
    }
    if(animSet.IsNull()){
        fail(TEXT("animSet is empty (3.17)."));
    }
    if(climbSpeedUp <= 0.0f || climbSpeedDown <= 0.0f){
        fail(TEXT("climbSpeedUp and climbSpeedDown must be above zero (3.17)."));
    }
    if(climbLookLimit <= 0.0f){
        fail(TEXT("climbLookLimit must be above zero (3.14)."));
    }
    return result;
}
#endif
