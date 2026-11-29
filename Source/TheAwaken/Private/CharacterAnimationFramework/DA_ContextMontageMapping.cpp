#include "CharacterAnimationFramework/DA_ContextMontageMapping.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ContextMontageMapping::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    for(int32 index = 0; index < rows.Num(); index++){
        if(!rows[index].sourceMessageTag.IsValid() || rows[index].montage.IsNull()){
            context.AddError(FText::FromString(FString::Printf(TEXT("row %d needs a source message and a montage (Step 15.1)."), index)));
            result = EDataValidationResult::Invalid;
        }
    }
    return result;
}
#endif
