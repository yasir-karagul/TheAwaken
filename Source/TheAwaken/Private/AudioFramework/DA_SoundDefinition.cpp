#include "AudioFramework/DA_SoundDefinition.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "Engine/AssetManager.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FPrimaryAssetType UDA_SoundDefinition::getAssetType(){
    return FPrimaryAssetType(TEXT("SoundDefinition"));
}

FPrimaryAssetId UDA_SoundDefinition::makeAssetId(const FGameplayTag& tag){
    if(!tag.IsValid()){
        return FPrimaryAssetId();
    }
    return FPrimaryAssetId(getAssetType(), tag.GetTagName());
}

FPrimaryAssetId UDA_SoundDefinition::GetPrimaryAssetId() const{
    return makeAssetId(soundTag);
}

#if WITH_EDITOR
EDataValidationResult UDA_SoundDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    static const FGameplayTag soundRoot = FGameplayTag::RequestGameplayTag(TEXT("Audio.Sound"), false);
    if(!soundTag.IsValid() || (soundRoot.IsValid() && !soundTag.MatchesTag(soundRoot)) || soundTag.MatchesTagExact(soundRoot)){
        fail(TEXT("soundTag must be a tag under Audio.Sound, for example Audio.Sound.Combat.Hit."));
    }

    if(sounds.Num() == 0){
        fail(TEXT("sounds is empty: a definition needs at least one sound."));
    }
    for(int32 i = 0; i < sounds.Num(); ++i){
        if(sounds[i].IsNull()){
            fail(FString::Printf(TEXT("sounds[%d] is empty."), i));
        }
    }

    if(soundClass.IsNull()){
        fail(TEXT("soundClass is empty: every sound goes through one of the six classes."));
    }

    if(volumeRange.X > volumeRange.Y || volumeRange.X <= 0.0 || volumeRange.Y <= 0.0){
        fail(TEXT("volumeRange needs 0 < X <= Y."));
    }
    if(pitchRange.X > pitchRange.Y || pitchRange.X <= 0.0 || pitchRange.Y <= 0.0){
        fail(TEXT("pitchRange needs 0 < X <= Y."));
    }
    if(cooldownSeconds < 0.0f){
        fail(TEXT("cooldownSeconds must not be negative."));
    }

    // A concurrency group with no attenuation is a mistake in practice: the group counts sounds that are never culled by distance.
    if(attenuation.IsNull() && !concurrency.IsNull()){
        fail(TEXT("concurrency is set but attenuation is empty: name the attenuation of this sound as well."));
    }

    // The class lives on the sound asset itself. The first variant stands for all of them.
    if(sounds.Num() > 0 && !sounds[0].IsNull() && !soundClass.IsNull()){
        const USoundBase* first = sounds[0].LoadSynchronous();
        const USoundClass* expected = soundClass.LoadSynchronous();
        if(first != nullptr && expected != nullptr && first->GetSoundClass() != expected){
            fail(FString::Printf(TEXT("sounds[0] has sound class %s but soundClass is %s. Set the class on the sound asset."),
                first->GetSoundClass() ? *first->GetSoundClass()->GetName() : TEXT("None"), *expected->GetName()));
        }
    }

    return result;
}
#endif
