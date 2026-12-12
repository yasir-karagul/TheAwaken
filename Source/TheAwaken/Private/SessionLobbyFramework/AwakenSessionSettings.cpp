#include "SessionLobbyFramework/AwakenSessionSettings.h"
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

namespace{
    /** B16's own JoinSession rule: the one place that number lives. 0 when the rule is missing. */
    float getJoinCoverTimeoutSeconds(){
        const UAwakenLoadingSettings* loading = GetDefault<UAwakenLoadingSettings>();
        const FS_LoadingReasonRule* rule = loading != nullptr ? loading->findRule(T_Loading_Reason_JoinSession.GetTag()) : nullptr;
        return rule != nullptr ? rule->timeoutSeconds : 0.0f;
    }
}

UAwakenSessionSettings::UAwakenSessionSettings(){
    CategoryName = TEXT("Awaken");
    SectionName = TEXT("Session");
}

const UAwakenSessionSettings* UAwakenSessionSettings::get(){
    return GetDefault<UAwakenSessionSettings>();
}

bool UAwakenSessionSettings::isValid(FString& problem) const{
    const UAwakenSaveSettings* save = UAwakenSaveSettings::get();
    if(save != nullptr && dropGraceSeconds >= save->awayHoldSeconds){
        problem = TEXT("dropGraceSeconds must be shorter than awayHoldSeconds (G10)");
        return false;
    }
    if(reconnectTries < 1){
        problem = TEXT("reconnectTries must be at least 1");
        return false;
    }
    if(eosBucketId.IsEmpty()){
        problem = TEXT("eosBucketId must not be empty (Step 22)");
        return false;
    }
    if(chatBurst < 1){
        problem = TEXT("chatBurst must be at least 1");
        return false;
    }
    // G14: one admission lifetime, and it has to cover a slow level load (B16 JoinSession timeout).
    const UAwakenHandshakeSettings* handshake = UAwakenHandshakeSettings::get();
    if(handshake != nullptr && handshake->admissionLifetimeSeconds <= getJoinCoverTimeoutSeconds()){
        problem = TEXT("admissionLifetimeSeconds must be larger than the JoinSession timeout of B16 (G14)");
        return false;
    }
    return true;
}
