// Private/AINPCFramework/DA_DutyDefinition.cpp
#include "AINPCFramework/DA_DutyDefinition.h"

FPrimaryAssetId UDA_DutyDefinition::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("DutyDefinition")), GetFName());
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_DutyDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(!dutyTag.IsValid()){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: dutyTag is empty"), *GetName())));
        result = EDataValidationResult::Invalid;
    }
    if(!subtree.IsValid()){
        context.AddWarning(FText::FromString(FString::Printf(TEXT("%s: subtree is not set: the NPC idles in the Duty state"), *GetName())));
    }
    return result;
}
#endif
