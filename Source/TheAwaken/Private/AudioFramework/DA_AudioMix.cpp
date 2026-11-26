#include "AudioFramework/DA_AudioMix.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "Engine/AssetManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_AudioMix::getAssetType(){
    return FPrimaryAssetType(TEXT("AudioMix"));
}

FPrimaryAssetId UDA_AudioMix::makeAssetId(const FGameplayTag& tag){
    if(!tag.IsValid()){
        return FPrimaryAssetId();
    }
    return FPrimaryAssetId(getAssetType(), tag.GetTagName());
}

FPrimaryAssetId UDA_AudioMix::GetPrimaryAssetId() const{
    return makeAssetId(mixTag);
}

#if WITH_EDITOR
EDataValidationResult UDA_AudioMix::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    if(!mixTag.IsValid() || !AudioTags::getMixTags().Contains(mixTag)){
        fail(TEXT("mixTag must be one of the seven Audio.Mix tags of Doc R09 3.5."));
    }
    if(soundMix.IsNull()){
        fail(TEXT("soundMix is empty."));
    }
    return result;
}
#endif
