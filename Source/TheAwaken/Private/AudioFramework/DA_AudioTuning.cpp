#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/AudioValidation.h"
#include "AudioFramework/AwakenAudioSettings.h"
#include "Engine/DataTable.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogAudioTuning, Log, All);

const UDA_AudioTuning* UDA_AudioTuning::get(){
    const UAwakenAudioSettings* settings = UAwakenAudioSettings::get();
    if(settings == nullptr || settings->tuning.IsNull()){
        static bool isWarned = false;   // get() is called by every sampler: one warning, not one per call
        if(!isWarned){
            isWarned = true;
            UE_LOG(LogAudioTuning, Warning, TEXT("No audio tuning asset is named in Project Settings > Game > Awaken Audio. Audio runs with no data."));
        }
        return nullptr;
    }
    return settings->tuning.LoadSynchronous();
}

#if WITH_EDITOR
EDataValidationResult UDA_AudioTuning::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };

    if(mappingTable.IsNull()){ fail(TEXT("mappingTable is empty.")); }
    if(footstepTable.IsNull()){ fail(TEXT("footstepTable is empty.")); }
    if(surfaceMap.IsNull()){ fail(TEXT("surfaceMap is empty.")); }
    if(musicRules.IsNull()){ fail(TEXT("musicRules is empty.")); }
    if(masterClass.IsNull() || musicClass.IsNull() || effectsClass.IsNull() || voiceClass.IsNull() || ambientClass.IsNull() || uiClass.IsNull()){
        fail(TEXT("All six sound classes must be set."));
    }
    if(userVolumesMix.IsNull()){ fail(TEXT("userVolumesMix is empty.")); }

    if(maxVoices < 1){ fail(TEXT("maxVoices must be at least 1.")); }
    if(hearingDistance <= 0.0f){ fail(TEXT("hearingDistance must be above 0.")); }
    if(fullScore <= 0.0f){ fail(TEXT("fullScore must be above 0.")); }
    if(dangerExit > dangerEnter){ fail(TEXT("dangerExit is above dangerEnter.")); }
    if(shelteredExit > shelteredEnter){ fail(TEXT("shelteredExit is above shelteredEnter.")); }
    if(listenerSampleSeconds <= 0.0f){ fail(TEXT("listenerSampleSeconds must be above 0.")); }
    if(musicSampleSeconds <= 0.0f){ fail(TEXT("musicSampleSeconds must be above 0.")); }
    if(thunderSpeed <= 0.0f){ fail(TEXT("thunderSpeed must be above 0.")); }
    if(!thunderSoundTag.IsValid()){ context.AddWarning(FText::FromString(TEXT("thunderSoundTag is empty: lightning will be silent."))); }

    // Loading the tables here makes the data check of the tuning asset a check of both tables.
    if(!mappingTable.IsNull()){
        TArray<FString> errors, warnings;
        AudioValidation::validateMappingTable(mappingTable.LoadSynchronous(), errors, warnings);
        for(const FString& text : errors){ fail(TEXT("mappingTable: ") + text); }
        for(const FString& text : warnings){ context.AddWarning(FText::FromString(TEXT("mappingTable: ") + text)); }
    }
    if(!footstepTable.IsNull()){
        TArray<FString> errors, warnings;
        AudioValidation::validateFootstepTable(footstepTable.LoadSynchronous(), errors, warnings);
        for(const FString& text : errors){ fail(TEXT("footstepTable: ") + text); }
        for(const FString& text : warnings){ context.AddWarning(FText::FromString(TEXT("footstepTable: ") + text)); }
    }
    return result;
}
#endif
