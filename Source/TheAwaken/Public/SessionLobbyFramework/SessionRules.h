#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

/** Everything that needs no engine state: password hash, invite link, chat clean-up, display label, seat count. */
class THEAWAKEN_API FSessionRules{
public:
    static FString makeSalt();
    static FString makeInviteSecret();
    /** hashVersion 1 is SHA-1 of salt|password, repeated 2000 times. Never change version 1: add version 2 (SHA-256, Verify that
     *  FSHA256Signature exists in Misc/SecureHash.h) and keep reading 1. */
    static FString hashPassword(int32 hashVersion, const FString& salt, const FString& password);
    static bool verifyPassword(const FS_SessionSecrets& secrets, const FString& attempt);
    /** False when either side is empty. Compares every character, so the time does not tell where they differ. */
    static bool secretsMatch(const FString& expected, const FString& offered);

    /** G2. awaken://join/ROOMID/SECRET. Both parts: letters, digits, minus, underscore, at most 128 characters. */
    static FString buildInviteLink(const FString& roomId, const FString& secret);
    static bool parseInviteLink(const FString& link, FString& roomId, FString& secret);

    /** B20 3.13. Tabs and line breaks become spaces, other control characters go, the ends are trimmed. False when empty or longer than maxLength. */
    static bool sanitizeChat(const FString& raw, int32 maxLength, FString& clean);

    /** B20 3.7: two players with the same name get a short identity suffix. */
    static FString makeDisplayLabel(const FString& name, const FString& identityId, bool isDuplicate);

    static bool hasFreeSeat(int32 seatsInUse, int32 maxPlayers);

    /** B20 3.6. Does a leaver's pawn stay in the world? A pure function: the cause, whether a held state now exists, whether the player is Downed. */
    static bool shouldKeepPawn(E_LeaveCause cause, bool holdStored, bool isDowned);
};
