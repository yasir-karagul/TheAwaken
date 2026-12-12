#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

/** B20 Step 22. What the EOS transport sends on its own P2P socket. B05's checks run before any engine connection exists, so the
 *  claim and the verdict need a channel of their own (conflict 4). Pure code, no SDK: the shapes are tested without EOS
 *  (Awaken.SessionLobby.Wire). */
enum class E_SessionWireKind : uint8{
    None = 0,
    Claim = 1,       // guest to host: FS_JoinClaim
    Verdict = 2,     // host to guest: FS_JoinVerdictPacket
    Start = 3,       // host to the room: the connect address (signalStart)
    RoomEnded = 4    // host to one member (kick, ban) or to all (closeRoom): the reason tag
};

/** Which class runs the session transport (Step 22). */
enum class E_SessionTransportPick : uint8{
    Configured,   // the class set in Project Settings > Awaken Session and Lobby, and it is not the EOS one
    Eos,          // UEosSessionTransport: EOS is compiled in, its platform runs and a player is signed in to EOS Connect
    Null          // UNullSessionTransport: the fallback, in-process only (no other PC can find or join)
};

class THEAWAKEN_API FSessionWire{
public:
    // ---- packets ----
    /** One P2P packet: 'A' 'W' version kind messageId(2, little endian) index count, then a piece of the UTF-8 JSON payload. */
    static constexpr uint8 magic0 = 'A';
    static constexpr uint8 magic1 = 'W';
    static constexpr uint8 version = 1;
    static constexpr int32 headerBytes = 8;
    /** A message larger than this is never sent and never put together (a claim with its ID token is about 2 KB). */
    static constexpr int32 maxMessageBytes = 32768;

    /** Splits one message into packets of at most maxPacketBytes (EOS: EOS_P2P_MAX_PACKET_SIZE). Empty when it does not fit. */
    static TArray<TArray<uint8>> splitMessage(E_SessionWireKind kind, uint16 messageId, const FString& payload, int32 maxPacketBytes);

    static FString claimToPayload(const FS_JoinClaim& claim);
    static bool payloadToClaim(const FString& payload, FS_JoinClaim& claim);
    static FString verdictToPayload(const FS_JoinVerdictPacket& verdict);
    static bool payloadToVerdict(const FString& payload, FS_JoinVerdictPacket& verdict);
    static FString startToPayload(const FString& connectAddress);
    static bool payloadToStart(const FString& payload, FString& connectAddress);
    static FString roomEndedToPayload(const FGameplayTag& reason);
    /** An unknown tag name gives an empty tag, never a made-up one. */
    static bool payloadToRoomEnded(const FString& payload, FGameplayTag& reason);

    // ---- source keys (G16) ----
    /** The source key of a P2P sender: its Product User Id (as EOS reports it, lower case) and the socket name. */
    static FString makeSourceKey(const FString& productUserId);
    /** The Product User Id inside a source key made by makeSourceKey. Empty for anything else. */
    static FString remoteIdFromSourceKey(const FString& sourceKey);
    static const TCHAR* socketName();   // the EOS P2P socket of B20, separate from the engine's net driver
    static constexpr uint8 channel = 97;   // B20's packets are read on this channel only

    // ---- the room (EOS lobby attributes) ----
    /** Everything in FS_RoomInfo but the room id, as text. No password, hash or secret is in FS_RoomInfo (acceptance 3). */
    static void roomToAttributes(const FS_RoomInfo& info, TMap<FString, FString>& attributes);
    /** False when a key is missing or a value does not parse: not an Awaken room of this layout. */
    static bool attributesToRoom(const TMap<FString, FString>& attributes, FS_RoomInfo& info);
    static TArray<FString> attributeKeys();
    /** B20 3.2. Open: everyone. Locked: only a friend of the host (on Steam or Epic). Hidden: never in a list, only by link. */
    static bool isListedFor(E_SessionVisibility visibility, const FString& hostId, const TSet<FString>& localFriendIds);
    /** The EOS lobby permission level as its number (EOS_ELobbyPermissionLevel): 0 PUBLICADVERTISED, 2 INVITEONLY.
     *  Locked is advertised too, and isListedFor hides it from non-friends: JOINVIAPRESENCE only reaches Epic friends, never Steam ones. */
    static int32 lobbyPermissionFor(E_SessionVisibility visibility);

    // ---- which transport (Step 22) ----
    /** Pure. why is the text the log prints. */
    static E_SessionTransportPick chooseTransport(bool hasConfiguredClass, bool configuredIsEos, bool eosCompiledIn, bool eosReady, FString& why);
};

/** Puts packets back together, one message in flight per sender. Packets of one sender arrive in order (EOS reliable ordered). */
class THEAWAKEN_API FSessionWireAssembler{
public:
    /** True when this packet completed a message: kind and payload are then set. A bad packet is dropped, and so is that sender's unfinished message. */
    bool addPacket(const FString& senderKey, const uint8* data, int32 size, E_SessionWireKind& kind, FString& payload);
    void forgetSender(const FString& senderKey);
    void reset();
    int32 getPendingCount() const{
        return partials.Num();
    }

    /** Senders with an unfinished message at the same time. A new sender past this is dropped. */
    static constexpr int32 maxPendingSenders = 64;

private:
    struct FPartial{
        E_SessionWireKind kind = E_SessionWireKind::None;
        uint16 messageId = 0;
        uint8 count = 0;
        uint8 nextIndex = 0;
        TArray<uint8> bytes;
    };
    TMap<FString, FPartial> partials;
};
