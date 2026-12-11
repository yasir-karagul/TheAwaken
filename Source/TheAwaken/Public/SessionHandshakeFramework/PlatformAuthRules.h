#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/00Enums/E_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"

/** What the EOS backend said about a guest's Connect ID token (EOS_Connect_VerifyIdToken). Filled by the provider; no SDK type, so the
 *  rules below can be tested without a platform (K11). */
struct THEAWAKEN_API FS_VerifiedPlatformToken{
    /** The backend verified the token's signature and expiry. */
    bool ok = false;
    /** The EOS Product User Id the token was issued to. */
    FString productUserId;
    /** False for a Device ID login (no store account behind it). */
    bool accountInfoPresent = false;
    /** The store the guest signed in to EOS Connect with (Steam or Epic). None for any other identity provider. */
    E_StoreKind store = E_StoreKind::None;
    /** The store's own account id: the Steam id as decimal text, or the Epic account id. */
    FString accountId;
    /** The EOS client the token was issued for. */
    FString clientId;
    /** The EOS deployment the token belongs to. */
    FString deploymentId;
};

/** The two proofs a guest can send in one text field (FS_JoinClaim::authToken). The EOS Connect ID token is always there; the Steam
 *  auth session ticket is added by a Steam guest so a Steam host can also check the app licence. */
struct THEAWAKEN_API FS_PackedAuthToken{
    FString eosIdToken;
    FString steamTicketHex;
};

/** What the host requires of a verified token, from UAwakenHandshakeSettings and the host's own EOS platform. */
struct THEAWAKEN_API FS_PlatformAuthPolicy{
    /** Stores whose players may join. Empty means none: every claim fails. */
    TArray<E_StoreKind> allowedStores;
    /** EOS client ids a token may be issued for. Empty skips the check. */
    TArray<FString> allowedClientIds;
    /** The host's own EOS deployment id. Empty skips the check (the host could not read it). */
    FString expectedDeploymentId;
};

/** Pure rules of the K11 player authentication. The providers call these after the SDK answered; tests call them directly. */
struct THEAWAKEN_API FPlatformAuthRules{
    /** "eos:<jwt>" or "eos:<jwt>|steam:<hex>". A JWT never holds '|' (base64url and dots only). */
    static FString packToken(const FS_PackedAuthToken& token);

    /** False when the text is not in the packToken form or holds no EOS token. */
    static bool unpackToken(const FString& text, FS_PackedAuthToken& outToken);

    /** The host's verdict on a verified token. The result's accountId is the verified EOS Product User Id (lower case) and equals the
     *  peer id, or verified is false. outReason names the failed rule for the log. */
    static FS_OwnershipResult checkVerifiedToken(const FS_VerifiedPlatformToken& verified, const FString& peerId, const FS_PeerAuthToken& claim,
        const FS_PlatformAuthPolicy& policy, FString& outReason);

    /** Hex text of raw bytes, and back. FromHex is false on odd length or a non-hex character. */
    static FString bytesToHex(const TArray<uint8>& bytes);
    static bool hexToBytes(const FString& hex, TArray<uint8>& outBytes);
};
