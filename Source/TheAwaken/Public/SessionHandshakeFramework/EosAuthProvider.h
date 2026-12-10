#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "SessionHandshakeFramework/PlatformAuthRules.h"
#include "EosAuthProvider.generated.h"

/** K11. The provider of the Epic Games Store build. The guest sends its EOS Connect ID token; the host has the EOS backend verify it
 *  (EOS_Connect_VerifyIdToken) and accepts it only when it was issued to the connecting peer's Product User Id, for an allowed store and
 *  for the store account the guest claimed (FPlatformAuthRules::checkVerifiedToken). Steam guests are verified the same way, so an Epic
 *  host can take Steam players. The verified Product User Id becomes the PlayerIdentity.
 *  Needs the EOSShared plugin (compiled in) and OnlineSubsystemEOS signed in at run time; without them every check fails closed. */
UCLASS()
class THEAWAKEN_API UEosAuthProvider : public UPlatformAuthProvider{
    GENERATED_BODY()

public:
    virtual E_StoreKind getStoreKind() const override;
    virtual FString getLocalAccountId() const override;
    virtual FString getLocalStoreAccountId() const override;
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) override;
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone) override;
    virtual void queryDisplayName(const FString& peerId, TFunction<void(const FString& displayName)> onDone) override;
    virtual void releasePeer(const FString& peerId) override;

protected:
    /** The shared EOS part of the host check: verify the packed token's ID token, then apply the rules. onDone gets the verdict and the
     *  unpacked token (for the Steam provider's extra check). Calls back on the game thread, exactly once. */
    void verifyEosPart(const FString& peerId, const FS_PeerAuthToken& claim,
        TFunction<void(const FS_OwnershipResult& ownership, const FS_PackedAuthToken& token)> onDone);
};
