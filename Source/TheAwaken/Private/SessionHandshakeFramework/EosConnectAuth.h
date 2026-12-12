#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/PlatformAuthRules.h"

/** K11. The EOS Connect calls both store providers share. Every player, on Steam or on the Epic store, is signed in to EOS Connect by the
 *  online subsystem (OnlineSubsystemEOS with Steam or Epic as the login platform), so the EOS Product User Id is the one id that both
 *  stores have: it is the peer id of the network connection, the PlayerIdentity and the per-player Character save key.
 *
 *  All functions are safe without EOS: they answer "signed out" or call back with ok = false, so a missing SDK fails closed.
 *  Callbacks always arrive on the game thread, exactly once. */
namespace AwakenEosAuth{
    /** True when the EOS SDK is compiled in and an EOS platform is running (created by OnlineSubsystemEOS). */
    bool isAvailable();

    /** The Product User Id of the local player signed in to EOS Connect, lower case, or empty. */
    FString getLocalProductUserId();

    /** The local player's Epic account id (signed in through Epic Account Services), or empty. */
    FString getLocalEpicAccountId();

    /** The local player's EOS Connect ID token (a JWT), or empty when signed out. */
    FString copyLocalIdToken();

    /** The host asks the EOS backend about a guest's ID token. */
    void verifyIdToken(const FString& productUserId, const FString& jsonWebToken, TFunction<void(const FS_VerifiedPlatformToken& verified)> onDone);

    /** The host's own EOS deployment id, or empty when it cannot be read. */
    FString getLocalDeploymentId();

    /** What the host requires of a guest's token, from UAwakenHandshakeSettings and the host's own EOS platform. */
    FS_PlatformAuthPolicy makeHostPolicy();

    /** The display name EOS holds for a Product User Id (the Steam persona or the Epic display name). Empty when it cannot. */
    void queryDisplayName(const FString& productUserId, TFunction<void(const FString& displayName)> onDone);
}

#if AWAKEN_WITH_EOS
struct EOS_PlatformHandle;
struct EOS_ProductUserIdDetails;

/** B20 Step 22: the EOS session transport runs on the same platform and the same signed-in player as K11. It never creates a
 *  platform and never logs in a second time. */
namespace AwakenEosAuth{
    /** The EOS platform OnlineSubsystemEOS created (EOS_HPlatform), or nullptr. */
    EOS_PlatformHandle* getPlatformHandle();
    /** The local Product User Id signed in to EOS Connect (EOS_ProductUserId), or nullptr. */
    EOS_ProductUserIdDetails* getLocalUserHandle();
}
#endif
