#include "SessionLobbyFramework/SessionRules.h"
#include "Misc/Guid.h"
#include "Misc/SecureHash.h"

namespace{
    bool isToken(const FString& text){
        if(text.IsEmpty() || text.Len() > 128){
            return false;
        }
        for(int32 index = 0; index < text.Len(); index++){
            const TCHAR letter = text[index];
            if(!FChar::IsAlnum(letter) && letter != TEXT('-') && letter != TEXT('_')){
                return false;
            }
        }
        return true;
    }
}

FString FSessionRules::makeSalt(){
    return FGuid::NewGuid().ToString(EGuidFormats::Digits);
}

FString FSessionRules::makeInviteSecret(){
    // Two GUIDs: 244 random bits on a platform whose CreateGuid is random (Windows). Verify on the platforms you ship.
    return FGuid::NewGuid().ToString(EGuidFormats::Digits) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
}

FString FSessionRules::hashPassword(int32 hashVersion, const FString& salt, const FString& password){
    if(hashVersion != 1){
        return FString();
    }
    const FString joined = salt + TEXT("|") + password;
    FTCHARToUTF8 converter(*joined);
    uint8 digest[20];
    FSHA1::HashBuffer(converter.Get(), converter.Length(), digest);
    for(int32 round = 0; round < 2000; round++){
        uint8 next[20];
        FSHA1::HashBuffer(digest, 20, next);
        FMemory::Memcpy(digest, next, 20);
    }
    return BytesToHex(digest, 20);
}

bool FSessionRules::verifyPassword(const FS_SessionSecrets& secrets, const FString& attempt){
    if(secrets.passwordHash.IsEmpty()){
        return true;   // no password set
    }
    return secretsMatch(secrets.passwordHash, hashPassword(secrets.hashVersion, secrets.passwordSalt, attempt));
}

bool FSessionRules::secretsMatch(const FString& expected, const FString& offered){
    if(expected.IsEmpty() || expected.Len() != offered.Len()){
        return false;
    }
    int32 difference = 0;
    for(int32 index = 0; index < expected.Len(); index++){
        difference |= static_cast<int32>(expected[index]) ^ static_cast<int32>(offered[index]);
    }
    return difference == 0;
}

FString FSessionRules::buildInviteLink(const FString& roomId, const FString& secret){
    return TEXT("awaken://join/") + roomId + TEXT("/") + secret;
}

bool FSessionRules::parseInviteLink(const FString& link, FString& roomId, FString& secret){
    const FString prefix = TEXT("awaken://join/");
    FString rest = link.TrimStartAndEnd();
    if(!rest.StartsWith(prefix, ESearchCase::IgnoreCase)){
        return false;
    }
    rest = rest.Mid(prefix.Len());
    FString roomPart;
    FString secretPart;
    if(!rest.Split(TEXT("/"), &roomPart, &secretPart)){
        return false;
    }
    if(!isToken(roomPart) || !isToken(secretPart)){
        return false;
    }
    roomId = roomPart;
    secret = secretPart;
    return true;
}

bool FSessionRules::sanitizeChat(const FString& raw, int32 maxLength, FString& clean){
    clean.Reset();
    for(int32 index = 0; index < raw.Len(); index++){
        const TCHAR letter = raw[index];
        if(letter == 9 || letter == 10 || letter == 13){
            clean.AppendChar(TEXT(' '));
        }else if(letter >= 32 && letter != 127){
            clean.AppendChar(letter);
        }
    }
    clean.TrimStartAndEndInline();
    return !clean.IsEmpty() && clean.Len() <= maxLength;   // too long is refused, not cut (B20 3.13: the host checks the length)
}

FString FSessionRules::makeDisplayLabel(const FString& name, const FString& identityId, bool isDuplicate){
    return isDuplicate ? name + TEXT(" #") + identityId.Right(4) : name;
}

bool FSessionRules::hasFreeSeat(int32 seatsInUse, int32 maxPlayers){
    return seatsInUse < maxPlayers;
}

bool FSessionRules::shouldKeepPawn(E_LeaveCause cause, bool holdStored, bool isDowned){
    if(!holdStored){
        return false;   // nothing will come back to claim it
    }
    if(cause == E_LeaveCause::ConnectionLost){
        return true;
    }
    return cause == E_LeaveCause::LeftByChoice && isDowned;
}
