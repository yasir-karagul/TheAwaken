#include "CharacterAnimationFramework/DA_ClimbAnimSet.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ClimbAnimSet::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto require = [&context, &result](bool isSet, const TCHAR* slot){
        if(!isSet){
            context.AddError(FText::FromString(FString::Printf(TEXT("the climb animation slot %s is empty (R07 3.17)."), slot)));
            result = EDataValidationResult::Invalid;
        }
    };
    require(!mountBottom.IsNull(), TEXT("mountBottom"));
    require(!mountTop.IsNull(), TEXT("mountTop"));
    require(!climbUp.IsNull(), TEXT("climbUp"));
    require(!climbDown.IsNull(), TEXT("climbDown"));
    require(!hold.IsNull(), TEXT("hold"));
    require(!dismountTop.IsNull(), TEXT("dismountTop"));
    require(!dismountBottom.IsNull(), TEXT("dismountBottom"));
    require(authoredSpeedUp > 0.0f && authoredSpeedDown > 0.0f, TEXT("authoredSpeedUp / authoredSpeedDown"));
    return result;
}
#endif
