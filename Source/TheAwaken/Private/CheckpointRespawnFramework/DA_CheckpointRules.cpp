#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "Misc/DataValidation.h"
#include "UObject/StrongObjectPtr.h"

const UDA_CheckpointRules* UDA_CheckpointRules::get(){
    // Held strongly: a weak cache would be dropped at every garbage collection and reloaded (and test edits lost).
    static TStrongObjectPtr<UDA_CheckpointRules> cached;
    if(cached.IsValid()){
        return cached.Get();
    }
    UDA_CheckpointRules* loaded = UCheckpointSettings::get()->rules.LoadSynchronous();
    if(loaded == nullptr){
        static bool logged = false;
        if(!logged){
            logged = true;
            UE_LOG(LogAwakenCheckpoint, Error, TEXT("No DA_CheckpointRules set in Project Settings -> Awaken Checkpoint: using the class defaults"));
        }
        return GetDefault<UDA_CheckpointRules>();
    }
    cached.Reset(loaded);
    return loaded;
}

TArray<FString> UDA_CheckpointRules::validate() const{
    TArray<FString> errors;
    // S2-F16: 0 or less, or above 100, is refused.
    if(respawnHealthPercent <= 0.0f || respawnHealthPercent > 100.0f){
        errors.Add(TEXT("respawnHealthPercent must be above 0 and at most 100 (S2-F16)"));
    }
    if(respawnMeterPercent <= 0.0f || respawnMeterPercent > 100.0f){
        errors.Add(TEXT("respawnMeterPercent must be above 0 and at most 100 (S2-F16)"));
    }
    // S2-F07: the bleed-out always ends inside the away hold.
    const float awayHold = UAwakenSaveSettings::get()->awayHoldSeconds;
    if(bleedOutSeconds >= awayHold){
        errors.Add(FString::Printf(TEXT("bleedOutSeconds (%.0f) must be shorter than the away hold (%.0f) (S2-F07)"), bleedOutSeconds, awayHold));
    }
    return errors;
}

#if WITH_EDITOR
EDataValidationResult UDA_CheckpointRules::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);
    for(const FString& error : validate()){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *error)));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif
