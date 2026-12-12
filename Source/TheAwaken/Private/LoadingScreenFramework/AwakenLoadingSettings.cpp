#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

namespace{

    FS_LoadingReasonRule makeRule(FGameplayTag reason, bool showsCover, float timeoutSeconds, bool mapAlreadyLoaded, std::initializer_list<FGameplayTag> gates){
        FS_LoadingReasonRule rule;
        rule.reasonTag = reason;
        rule.showsCover = showsCover;
        rule.timeoutSeconds = timeoutSeconds;
        rule.mapAlreadyLoaded = mapAlreadyLoaded;
        for(const FGameplayTag& gate : gates){
            rule.requiredGates.AddTag(gate);
        }
        return rule;
    }

}

UAwakenLoadingSettings::UAwakenLoadingSettings(){
    CategoryName = TEXT("Awaken");
    SectionName = TEXT("Loading Screen");
}

const UAwakenLoadingSettings* UAwakenLoadingSettings::get(){
    return GetDefault<UAwakenLoadingSettings>();
}

const TArray<FS_LoadingReasonRule>& UAwakenLoadingSettings::defaultRules(){
    static TArray<FS_LoadingReasonRule> rules;
    if(rules.Num() > 0){
        return rules;
    }
    const FGameplayTag mapLoaded = T_Loading_Gate_MapLoaded;
    const FGameplayTag saveRestored = T_Loading_Gate_SaveRestored;
    const FGameplayTag pawnReady = T_Loading_Gate_PawnReady;
    const FGameplayTag characterRestored = T_Loading_Gate_CharacterRestored;
    const FGameplayTag groundReady = T_Loading_Gate_GroundReady;
    const FGameplayTag shadersReady = T_Loading_Gate_ShadersReady;   // FIX-6 (D10): every covered reason waits for it, up to a time limit

    rules.Add(makeRule(T_Loading_Reason_MenuToWorld, true, 60.0f, false, {mapLoaded, saveRestored, pawnReady, characterRestored, groundReady, shadersReady}));
    rules.Add(makeRule(T_Loading_Reason_ReloadSave, true, 60.0f, false, {mapLoaded, saveRestored, pawnReady, characterRestored, groundReady, shadersReady}));
    rules.Add(makeRule(T_Loading_Reason_JoinSession, true, 90.0f, false, {mapLoaded, pawnReady, characterRestored, groundReady, T_Loading_Gate_WorldStateReceived, T_Loading_Gate_SleepSkipDone, shadersReady}));
    rules.Add(makeRule(T_Loading_Reason_SubLevelEntry, false, 0.0f, false, {}));
    rules.Add(makeRule(T_Loading_Reason_StartAgain, true, 60.0f, true, {mapLoaded, pawnReady, characterRestored, groundReady, shadersReady}));   // PROPOSED: no map load, no save read, no world state (open item 14)
    return rules;
}

const FS_LoadingReasonRule* UAwakenLoadingSettings::findRule(FGameplayTag reasonTag) const{
    for(const FS_LoadingReasonRule& rule : reasonRules){
        if(rule.reasonTag == reasonTag){
            return &rule;
        }
    }
    for(const FS_LoadingReasonRule& rule : defaultRules()){
        if(rule.reasonTag == reasonTag){
            return &rule;
        }
    }
    return nullptr;
}

float UAwakenLoadingSettings::getEffectiveGroundRadius() const{
    return FMath::Min(groundReadyRadiusCm, streamingRangeCm);
}
