#pragma once
#include "CoreMinimal.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "SessionLobbyFramework/00Enums/E_SessionLobbyFramework.h"
#include "S_SessionLobbyFramework.generated.h"   // always the last include

/** The answer of every B20 command. Same shape as FS_GameFlowResult. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool success = false;
    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;

    static FS_SessionResult ok(){
        FS_SessionResult result;
        result.success = true;
        return result;
    }
    static FS_SessionResult fail(const FGameplayTag& reason){
        FS_SessionResult result;
        result.failReasonTag = reason;
        return result;
    }
};

/** G1. What a guest may know. Copied to the guest once, in the join verdict, and never replicated again (B20 5). */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionSettings{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) int32 maxPlayers = 8;   // data, never a constant in code (B20 3.5)
    UPROPERTY(BlueprintReadWrite) E_SessionVisibility visibility = E_SessionVisibility::Hidden;   // the screen chooses; Hidden is the safe default
    UPROPERTY(BlueprintReadWrite) bool hasPassword = false;
    UPROPERTY(BlueprintReadWrite) int32 buildNumber = 0;
    UPROPERTY(BlueprintReadWrite) FString contentHash;
    UPROPERTY(BlueprintReadWrite) FString hostIdentityId;
    UPROPERTY(BlueprintReadWrite) FString hostDisplayName;
};

/** G1. Host only. Never sent, never replicated, never logged. */
USTRUCT()
struct THEAWAKEN_API FS_SessionSecrets{
    GENERATED_BODY()

    UPROPERTY() int32 hashVersion = 1;
    UPROPERTY() FString passwordSalt;
    UPROPERTY() FString passwordHash;   // empty = no password
    UPROPERTY() FString inviteSecret;   // new for every session (G2)
};

/** The World-save record, key Session (G3). Doc R13 3.9: kept only when someone next saves. */
USTRUCT()
struct THEAWAKEN_API FS_SessionSaveRecord{
    GENERATED_BODY()

    UPROPERTY() int32 hashVersion = 1;
    UPROPERTY() FString passwordSalt;
    UPROPERTY() FString passwordHash;
    UPROPERTY() TArray<FString> bannedIds;   // PlayerIdentity.primaryId values, trimmed lower case
    // K34 gap: bleed-outs whose hold ran out (or was still running at the save). playerIdentity holds the B20 slot id.
    // Added after release of version 1: an older file has none, which tagged serialization reads as empty.
    UPROPERTY() TArray<FS_PendingAwayDeath> pendingDeaths;
};

/** Host side, runtime only, never saved (B20 4). The sourceKey field is gone (correction to Step 2). */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PlayerSlot{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString identityId;
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) E_SlotState state = E_SlotState::Connected;
    UPROPERTY() double stateUntilRealTime = 0.0;   // end of the grace period or the away hold
    TWeakObjectPtr<APlayerState> playerState;
};

/** Step 20b (tablet, PROPOSED). One row of the Server Friends Invite tab. The transport fills everything except isInServer. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FriendEntry{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString peerId;        // the id sendInvite takes (EOS product user id)
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) FName platformTag;     // Steam or Epic, for the small tag in the row
    UPROPERTY(BlueprintReadOnly) E_FriendStatus status = E_FriendStatus::Online;
    UPROPERTY(BlueprintReadOnly) bool isInServer = false;   // filled by USessionSubsystem, not by the transport
};

/** One entry of the server list and the data of the room (B20 3.3). No save data, never the password. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RoomInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FString roomId;
    UPROPERTY(BlueprintReadWrite) FString hostDisplayName;
    UPROPERTY(BlueprintReadWrite) int32 playerCount = 0;
    UPROPERTY(BlueprintReadWrite) int32 maxPlayers = 8;
    UPROPERTY(BlueprintReadWrite) int32 buildNumber = 0;
    UPROPERTY(BlueprintReadWrite) FString contentHash;
    UPROPERTY(BlueprintReadWrite) E_SessionVisibility visibility = E_SessionVisibility::Hidden;
    UPROPERTY(BlueprintReadWrite) bool hasPassword = false;
};

/** What the guest sends to the host before any engine connection (B05 "claim"). */
USTRUCT()
struct THEAWAKEN_API FS_JoinClaim{
    GENERATED_BODY()

    UPROPERTY() FString peerId;
    UPROPERTY() FString authToken;
    UPROPERTY() E_StoreKind store = E_StoreKind::None;
    UPROPERTY() FString storeAccountId;
    UPROPERTY() FS_PeerBuildInfo buildInfo;
    UPROPERTY() E_JoinRoute route = E_JoinRoute::List;
    UPROPERTY() FString inviteSecret;
    UPROPERTY() FString password;
};

/** The host's answer. allowed true means: connect now to connectAddress. */
USTRUCT()
struct THEAWAKEN_API FS_JoinVerdictPacket{
    GENERATED_BODY()

    UPROPERTY() FString peerId;
    UPROPERTY() bool allowed = false;
    UPROPERTY() FGameplayTag failReasonTag;
    UPROPERTY() FString connectAddress;
    UPROPERTY() FS_SessionSettings settings;   // sent once (B20 5)
    UPROPERTY() FString keptUntilText;         // set with SessionFull for an away player: when the character is kept until (B20 3.5)
};

// ---- Message payloads (B20 6). Each channel has its own struct (B06 decision D10). ----
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionOpenedMessage{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FS_SessionSettings settings;
};

/** Session.PlayerJoined and Session.PlayerLeft. playerState is valid on the host for PlayerLeft; reason is host side only. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionPlayerMessage{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString identityId;
    UPROPERTY(BlueprintReadOnly) FString displayName;
    UPROPERTY(BlueprintReadOnly) E_LeaveCause cause = E_LeaveCause::LeftByChoice;
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
    TWeakObjectPtr<APlayerState> playerState;   // not for Blueprint: the host-side cleanups need it (PROPOSED addition to B20 6)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionEndedMessage{   // Session.Ended and Session.Removed
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionReconnectMessage{   // Session.Reconnecting and Session.ReconnectFailed
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 attempt = 0;
    UPROPERTY(BlueprintReadOnly) int32 maxAttempts = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionHandoverMessage{   // Session.HandoverRequested
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString fromIdentityId;
    UPROPERTY(BlueprintReadOnly) FString fromDisplayName;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SessionChatMessage{   // Session.Chat.Message
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString senderName;
    UPROPERTY(BlueprintReadOnly) FString text;
};

// ---- Handover (Step 18). The contract of the Save extension (18.1) and the wire both use these. ----
USTRUCT()
struct THEAWAKEN_API FS_HandoverFileInfo{
    GENERATED_BODY()
    UPROPERTY() FString relativePath;   // inside the slot folder. Never a rooted path, never with ..
    UPROPERTY() int64 bytes = 0;
    UPROPERTY() FString md5;
};

/** The players whose character files and held states go into the copy. */
USTRUCT()
struct THEAWAKEN_API FS_HandoverIdentitySet{
    GENERATED_BODY()
    UPROPERTY() TArray<FString> ids;
};

USTRUCT()
struct THEAWAKEN_API FS_HandoverManifest{
    GENERATED_BODY()
    UPROPERTY() TArray<FS_HandoverFileInfo> files;
    UPROPERTY() int64 totalBytes = 0;
    UPROPERTY() FString suggestedSlotName;
    UPROPERTY() FString newWorldId;
    UPROPERTY() FS_SessionSettings settings;          // visibility etc. for the new host's createServer
    UPROPERTY() TArray<FString> previousPlayerIds;    // for the invitations after the restart
};

/** Kept on the new host's machine after a verified copy. The main menu reads it (Step 18.3, row 10). */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PendingHandover{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString slotName;
    UPROPERTY(BlueprintReadOnly) FS_SessionSettings settings;
    UPROPERTY(BlueprintReadOnly) TArray<FString> previousPlayerIds;

    bool isValid() const{
        return !slotName.IsEmpty();
    }
};
