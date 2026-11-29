#include "AudioFramework/DA_VoicePool.h"
#include "Engine/AssetManager.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_VoicePool::getAssetType(){
    return FPrimaryAssetType(TEXT("VoicePool"));
}

FPrimaryAssetId UDA_VoicePool::makeAssetId(const FGameplayTag& tag){
    if(!tag.IsValid()){
        return FPrimaryAssetId();
    }
    return FPrimaryAssetId(getAssetType(), tag.GetTagName());
}

FPrimaryAssetId UDA_VoicePool::GetPrimaryAssetId() const{
    return makeAssetId(voiceTag);
}

bool UDA_VoicePool::hasExactlyOneLine(const FGameplayTag& voiceTag){
    if(!voiceTag.IsValid() || !UAssetManager::IsInitialized()){
        return false;
    }
    const FSoftObjectPath path = UAssetManager::Get().GetPrimaryAssetPath(makeAssetId(voiceTag));
    if(!path.IsValid()){
        return false;
    }
    const UDA_VoicePool* pool = Cast<UDA_VoicePool>(path.TryLoad());
    return pool != nullptr && pool->lines.Num() == 1;
}

#if WITH_EDITOR
EDataValidationResult UDA_VoicePool::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    static const FGameplayTag voiceRoot = FGameplayTag::RequestGameplayTag(TEXT("Audio.Voice"), false);
    if(!voiceTag.IsValid() || (voiceRoot.IsValid() && !voiceTag.MatchesTag(voiceRoot)) || voiceTag.MatchesTagExact(voiceRoot)){
        fail(TEXT("voiceTag must be a tag under Audio.Voice."));
    }
    if(lines.Num() == 0){
        fail(TEXT("lines is empty: a pool needs at least one line."));
    }
    for(int32 i = 0; i < lines.Num(); ++i){
        const FS_VoiceLine& line = lines[i];
        if(line.sound.IsNull() && line.textKey.IsNone()){
            fail(FString::Printf(TEXT("lines[%d] has no sound and no textKey: there is nothing to play and nothing to show."), i));
        }
        for(const TPair<FName, TSoftObjectPtr<USoundBase>>& pair : line.soundByCulture){
            if(pair.Value.IsNull()){
                fail(FString::Printf(TEXT("lines[%d] has an empty voice for culture %s."), i, *pair.Key.ToString()));
            }
        }
    }
    return result;
}
#endif
