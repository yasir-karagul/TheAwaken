#include "SessionHandshakeFramework/EosAuthProvider.h"
#include "SessionHandshakeFramework/PlatformAuthRules.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"   // LogAwakenHandshake
#include "EosConnectAuth.h"

// K11. Rules for every body: call back on the game thread, call back exactly once, and return an id the provider verified itself.

E_StoreKind UEosAuthProvider::getStoreKind() const{
    return E_StoreKind::Epic;
}

FString UEosAuthProvider::getLocalAccountId() const{
    return AwakenEosAuth::getLocalProductUserId();   // the EOS Connect id: the peer id and the PlayerIdentity on every store
}

FString UEosAuthProvider::getLocalStoreAccountId() const{
    return AwakenEosAuth::getLocalEpicAccountId();   // EOS_Connect_VerifyIdToken reports this id for an Epic login
}

void UEosAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    FS_PackedAuthToken token;
    token.eosIdToken = AwakenEosAuth::copyLocalIdToken();
    if(token.eosIdToken.IsEmpty()){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("No EOS ID token: the local player is not signed in to EOS Connect. The host will refuse the join."));
    }
    onDone(FPlatformAuthRules::packToken(token));   // empty when signed out
}

void UEosAuthProvider::verifyEosPart(const FString& peerId, const FS_PeerAuthToken& claim,
    TFunction<void(const FS_OwnershipResult& ownership, const FS_PackedAuthToken& token)> onDone){
    FS_PackedAuthToken token;
    if(!FPlatformAuthRules::unpackToken(claim.token, token)){
        UE_LOG(LogAwakenHandshake, Log, TEXT("The claim of %s holds no readable EOS ID token. Refused."), *peerId);
        onDone(FS_OwnershipResult(), token);
        return;
    }
    const FS_PeerAuthToken claimCopy = claim;
    AwakenEosAuth::verifyIdToken(peerId, token.eosIdToken,
        [peerId, claimCopy, token, onDone = MoveTemp(onDone)](const FS_VerifiedPlatformToken& verified){
            FString reason;
            const FS_OwnershipResult ownership = FPlatformAuthRules::checkVerifiedToken(verified, peerId, claimCopy, AwakenEosAuth::makeHostPolicy(), reason);
            if(!ownership.verified){
                UE_LOG(LogAwakenHandshake, Log, TEXT("The ID token of %s is refused: %s."), *peerId, *reason);
            }
            onDone(ownership, token);
        });
}

void UEosAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    // Ownership on the Epic store: EOS issues a Connect ID token for an Epic login only to an account signed in to this product's
    // deployment. A store entitlement check (EOS_Ecom) needs a trusted server and is still open in review B05-02.
    verifyEosPart(peerId, claim, [onDone = MoveTemp(onDone)](const FS_OwnershipResult& ownership, const FS_PackedAuthToken& token){
        onDone(ownership);
    });
}

void UEosAuthProvider::queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone){
    AwakenEosAuth::queryDisplayName(peerId, MoveTemp(onDone));
}

void UEosAuthProvider::releasePeer(const FString& peerId){
    // A verified ID token holds no session on the host: nothing to end.
}
