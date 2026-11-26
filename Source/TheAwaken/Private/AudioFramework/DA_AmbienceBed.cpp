#include "AudioFramework/DA_AmbienceBed.h"
#include "Engine/AssetManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_AmbienceBed::getAssetType(){
    return FPrimaryAssetType(TEXT("AmbienceBed"));
}

FPrimaryAssetId UDA_AmbienceBed::makeAssetId(const FGameplayTag& tag){
    if(!tag.IsValid()){
        return FPrimaryAssetId();
    }
    return FPrimaryAssetId(getAssetType(), tag.GetTagName());
}

FPrimaryAssetId UDA_AmbienceBed::GetPrimaryAssetId() const{
    return makeAssetId(bedTag);
}

#if WITH_EDITOR
EDataValidationResult UDA_AmbienceBed::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    if(!bedTag.IsValid()){
        fail(TEXT("bedTag is empty: the Asset Manager finds a bed by its tag."));
    }
    if(loop.IsNull()){
        fail(TEXT("loop is empty: a bed needs its looping sound."));
    }
    TSet<FName> usedParameters;
    for(int32 i = 0; i < bindings.Num(); ++i){
        const FS_AmbienceBinding& binding = bindings[i];
        if(binding.parameterName.IsNone()){
            fail(FString::Printf(TEXT("bindings[%d] has no parameterName."), i));
            continue;
        }
        if(usedParameters.Contains(binding.parameterName)){
            fail(FString::Printf(TEXT("bindings[%d]: two bindings write the parameter %s."), i, *binding.parameterName.ToString()));
        }
        usedParameters.Add(binding.parameterName);
    }
    return result;
}
#endif
