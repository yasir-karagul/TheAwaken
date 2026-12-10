#include "SessionHandshakeFramework/PlatformAuthRules.h"

namespace{
    const TCHAR* const EosPrefix = TEXT("eos:");
    const TCHAR* const SteamPrefix = TEXT("steam:");
    const TCHAR* const PartSeparator = TEXT("|");

    FString normalized(const FString& id){
        return id.TrimStartAndEnd().ToLower();
    }
}

FString FPlatformAuthRules::packToken(const FS_PackedAuthToken& token){
    if(token.eosIdToken.IsEmpty()){
        return FString();   // no EOS token, no proof: the host's check fails closed
    }
    FString text = EosPrefix + token.eosIdToken;
    if(!token.steamTicketHex.IsEmpty()){
        text += PartSeparator;
        text += SteamPrefix + token.steamTicketHex;
    }
    return text;
}

bool FPlatformAuthRules::unpackToken(const FString& text, FS_PackedAuthToken& outToken){
    outToken = FS_PackedAuthToken();
    TArray<FString> parts;
    text.ParseIntoArray(parts, PartSeparator, false);
    if(parts.Num() < 1 || parts.Num() > 2){
        return false;
    }
    if(!parts[0].StartsWith(EosPrefix, ESearchCase::CaseSensitive)){
        return false;
    }
    outToken.eosIdToken = parts[0].RightChop(FCString::Strlen(EosPrefix));
    if(outToken.eosIdToken.IsEmpty()){
        return false;
    }
    if(parts.Num() == 2){
        if(!parts[1].StartsWith(SteamPrefix, ESearchCase::CaseSensitive)){
            return false;
        }
        outToken.steamTicketHex = parts[1].RightChop(FCString::Strlen(SteamPrefix));
        if(outToken.steamTicketHex.IsEmpty()){
            return false;
        }
    }
    return true;
}

FS_OwnershipResult FPlatformAuthRules::checkVerifiedToken(const FS_VerifiedPlatformToken& verified, const FString& peerId, const FS_PeerAuthToken& claim,
    const FS_PlatformAuthPolicy& policy, FString& outReason){
    FS_OwnershipResult refused;   // verified is false
    if(!verified.ok){
        outReason = TEXT("the EOS backend did not verify the ID token");
        return refused;
    }
    const FString verifiedId = normalized(verified.productUserId);
    if(verifiedId.IsEmpty() || verifiedId != normalized(peerId)){
        outReason = TEXT("the token belongs to another EOS id than the connecting peer");   // Doc B05 3.5: the verified id must be the connection's id
        return refused;
    }
    if(!verified.accountInfoPresent || verified.store == E_StoreKind::None){
        outReason = TEXT("the token has no Steam or Epic account behind it (Device ID or another identity provider)");
        return refused;
    }
    if(!policy.allowedStores.Contains(verified.store)){
        outReason = TEXT("players of this store may not join this host");
        return refused;
    }
    // The claim's store and store id are what the guest SAID; the token says what EOS verified. They must agree, so a guest cannot point a
    // Steam host's licence check at a different Steam account than the one its token was issued for.
    if(claim.store != verified.store){
        outReason = TEXT("the claimed store is not the store the token was issued for");
        return refused;
    }
    if(verified.accountId.IsEmpty() || !verified.accountId.Equals(claim.storeAccountId.TrimStartAndEnd(), ESearchCase::IgnoreCase)){
        outReason = TEXT("the claimed store account id is not the account the token was issued for");
        return refused;
    }
    if(policy.allowedClientIds.Num() > 0){
        const bool clientAllowed = policy.allowedClientIds.ContainsByPredicate([&verified](const FString& allowed){
            return allowed.Equals(verified.clientId, ESearchCase::IgnoreCase);
        });
        if(!clientAllowed){
            outReason = TEXT("the token was issued for an EOS client this game does not accept");
            return refused;
        }
    }
    if(!policy.expectedDeploymentId.IsEmpty() && !policy.expectedDeploymentId.Equals(verified.deploymentId, ESearchCase::IgnoreCase)){
        outReason = TEXT("the token belongs to another EOS deployment");
        return refused;
    }

    FS_OwnershipResult ownership;
    ownership.verified = true;
    ownership.accountId = verifiedId;   // the EOS Product User Id: the PlayerIdentity and the Character save key (Doc B05 3.5)
    ownership.store = verified.store;
    outReason.Reset();
    return ownership;
}

FString FPlatformAuthRules::bytesToHex(const TArray<uint8>& bytes){
    return BytesToHex(bytes.GetData(), bytes.Num());
}

bool FPlatformAuthRules::hexToBytes(const FString& hex, TArray<uint8>& outBytes){
    outBytes.Reset();
    if(hex.Len() % 2 != 0){
        return false;
    }
    for(const TCHAR character : hex){
        if(!CheckTCharIsHex(character)){
            return false;
        }
    }
    outBytes.SetNumUninitialized(hex.Len() / 2);
    HexToBytes(hex, outBytes.GetData());
    return true;
}
