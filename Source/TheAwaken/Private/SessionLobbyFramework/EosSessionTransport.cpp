#include "SessionLobbyFramework/EosSessionTransport.h"
#include "SessionLobbyFramework/SessionWire.h"
#include "SessionLobbyFramework/SessionRules.h"
#include "SessionLobbyFramework/AwakenSessionSettings.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/EosConnectAuth.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogAwakenEosTransport, Log, All);

// Step 22. Every SDK name below was checked against the EOS SDK headers shipped with UE 5.8 (Engine/Source/ThirdParty/EOSSDK).
// What could not be checked without two PCs is listed in the Step 22 report (live checklist).

#if AWAKEN_WITH_EOS
#include "EOSShared.h"
#include "EOSSharedTypes.h"
#include "eos_sdk.h"
#include "eos_lobby.h"
#include "eos_p2p.h"
#include "eos_friends.h"
#include "eos_connect.h"
#include "eos_presence.h"

#if AWAKEN_WITH_STEAMWORKS
#include "SessionHandshakeFramework/SteamAuthProvider.h"
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END
#endif

namespace{
    /** The SDK calls back during EOS_Platform_Tick, which EOSShared runs on the game thread. Hop anyway, so the promise holds. */
    // Prefixed: EosConnectAuth.cpp has a helper of the same name, and a unity build can put both files in one unit.
    void transportRunOnGameThread(TFunction<void()> work){
        if(IsInGameThread()){
            work();
            return;
        }
        AsyncTask(ENamedThreads::GameThread, MoveTemp(work));
    }

    FString idToString(EOS_ProductUserId id){
        return id != nullptr ? LexToString(id).ToLower() : FString();   // the peer id form of K11 (lower case)
    }

    EOS_ProductUserId idFromString(const FString& id){
        if(id.IsEmpty()){
            return nullptr;
        }
        const EOS_ProductUserId user = EOS_ProductUserId_FromString(TCHAR_TO_UTF8(*id));
        return EOS_ProductUserId_IsValid(user) == EOS_TRUE ? user : nullptr;
    }

    FString transportUtf8OrEmpty(const char* text){
        return text != nullptr ? FString(UTF8_TO_TCHAR(text)) : FString();
    }

    FGameplayTag joinFailFor(EOS_EResult result){
        return result == EOS_EResult::EOS_Lobby_TooManyPlayers ? T_Session_JoinFailReason_SessionFull.GetTag() : T_Session_FailReason_PlatformError.GetTag();
    }

    void EOS_CALL onLobbyLeft(const EOS_Lobby_LeaveLobbyCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode) && data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Log, TEXT("EOS_Lobby_LeaveLobby %s: %s"), *transportUtf8OrEmpty(data->LobbyId), *LexToString(data->ResultCode));
        }
    }

    void EOS_CALL onLobbyDestroyed(const EOS_Lobby_DestroyLobbyCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode)){
            UE_LOG(LogAwakenEosTransport, Log, TEXT("EOS_Lobby_DestroyLobby %s: %s"), *transportUtf8OrEmpty(data->LobbyId), *LexToString(data->ResultCode));
        }
    }

    void EOS_CALL onLobbyUpdated(const EOS_Lobby_UpdateLobbyCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode) && data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Lobby_UpdateLobby failed: %s"), *LexToString(data->ResultCode));
        }
    }

    void EOS_CALL onMemberKicked(const EOS_Lobby_KickMemberCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode) && data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Lobby_KickMember failed: %s"), *LexToString(data->ResultCode));
        }
    }

    void EOS_CALL onInviteSent(const EOS_Lobby_SendInviteCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode)){
            UE_LOG(LogAwakenEosTransport, Log, TEXT("EOS_Lobby_SendInvite: %s"), *LexToString(data->ResultCode));
        }
    }
}

/** Everything that touches the SDK. Owned by one UEosSessionTransport; notifications get a raw pointer to it and are removed in stop(). */
struct FEosSessionTransportState : public TSharedFromThis<FEosSessionTransportState>{
    TWeakObjectPtr<UEosSessionTransport> owner;

    EOS_HPlatform platform = nullptr;
    EOS_HLobby lobby = nullptr;
    EOS_HP2P p2p = nullptr;
    EOS_HConnect connect = nullptr;
    EOS_HFriends friends = nullptr;
    EOS_HPresence presence = nullptr;   // Step 20b: online state of Epic friends (null is allowed: those friends are then not listed)
    EOS_ProductUserId localUser = nullptr;
    EOS_P2P_SocketId socketId = {};

    EOS_NotificationId memberStatusNotify = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId inviteAcceptedNotify = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId joinAcceptedNotify = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId connectionRequestNotify = EOS_INVALID_NOTIFICATIONID;
    FTSTicker::FDelegateHandle receiveTicker;

    // ---- host ----
    FString hostedLobbyId;
    FS_RoomInfo roomInfo;
    TMap<FString, FString> members;   // Product User Id (lower case) to display name; the host itself is not in it
    TSet<FString> friendIds;          // Epic and Steam friends of the local player, as Product User Ids (lower case)
    /** Step 20b: where each friend of friendIds came from, so getOnlineFriends can ask that platform for the name and online state. */
    struct FFriendRecord{
        FString epicAccountId;        // set when the friend is an Epic friend
        FString steamId;              // set when the friend is a Steam friend (decimal SteamID64)
    };
    TMap<FString, FFriendRecord> friendRecords;   // Product User Id (lower case) to its sources; the keys are friendIds
    double friendsFetchedAt = -1.0;
    bool friendsFetching = false;
    TArray<TFunction<void()>> friendsWaiting;

    // ---- guest ----
    FString joinedLobbyId;
    FString hostUserId;               // the owner of the joined lobby: the only sender a guest listens to
    TMap<FString, EOS_HLobbyDetails> searchResults;

    FSessionWireAssembler assembler;
    uint16 nextMessageId = 1;

    ~FEosSessionTransportState(){
        stop();
    }

    FString localId() const{
        return idToString(localUser);
    }

    /** True while OnlineSubsystemEOS still owns the platform this state was made on (it is gone at engine shutdown). */
    bool platformAlive() const{
        return platform != nullptr && AwakenEosAuth::getPlatformHandle() == platform;
    }

    // ========================================================================
    // Start and stop
    // ========================================================================

    bool start(){
        const EOS_HPlatform currentPlatform = AwakenEosAuth::getPlatformHandle();
        if(currentPlatform == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("No EOS platform is running: the EOS session transport fails closed."));
            return false;
        }
        const EOS_ProductUserId user = AwakenEosAuth::getLocalUserHandle();
        if(user == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("The local player is not signed in to EOS Connect: the EOS session transport fails closed."));
            return false;
        }
        if(platform != currentPlatform){
            stop();
            platform = currentPlatform;
            lobby = EOS_Platform_GetLobbyInterface(platform);
            p2p = EOS_Platform_GetP2PInterface(platform);
            connect = EOS_Platform_GetConnectInterface(platform);
            friends = EOS_Platform_GetFriendsInterface(platform);
            presence = EOS_Platform_GetPresenceInterface(platform);
            if(lobby == nullptr || p2p == nullptr || connect == nullptr){
                UE_LOG(LogAwakenEosTransport, Error, TEXT("The EOS platform has no lobby, P2P or Connect interface."));
                platform = nullptr;
                return false;
            }
            socketId.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
            FCStringAnsi::Strncpy(socketId.SocketName, TCHAR_TO_ANSI(FSessionWire::socketName()), EOS_P2P_SOCKETID_SOCKETNAME_SIZE);
            registerLobbyNotifications();
            TWeakPtr<FEosSessionTransportState> weakThis = AsShared();
            receiveTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([weakThis](float deltaTime){
                TSharedPtr<FEosSessionTransportState> pinned = weakThis.Pin();
                if(!pinned.IsValid()){
                    return false;
                }
                pinned->receivePackets();
                return true;
            }), 0.0f);
            UE_LOG(LogAwakenEosTransport, Log, TEXT("EOS session transport started (socket %s, channel %d)."), FSessionWire::socketName(), FSessionWire::channel);
        }
        if(user != localUser){
            if(connectionRequestNotify != EOS_INVALID_NOTIFICATIONID){
                EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p, connectionRequestNotify);
                connectionRequestNotify = EOS_INVALID_NOTIFICATIONID;
            }
            localUser = user;
            EOS_P2P_AddNotifyPeerConnectionRequestOptions options = {};
            options.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;
            options.LocalUserId = localUser;
            options.SocketId = &socketId;
            connectionRequestNotify = EOS_P2P_AddNotifyPeerConnectionRequest(p2p, &options, this, &onConnectionRequest);
            friendsFetchedAt = -1.0;   // another player: another friend list
        }
        return true;
    }

    void registerLobbyNotifications(){
        EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions statusOptions = {};
        statusOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
        memberStatusNotify = EOS_Lobby_AddNotifyLobbyMemberStatusReceived(lobby, &statusOptions, this, &onMemberStatus);

        EOS_Lobby_AddNotifyLobbyInviteAcceptedOptions inviteOptions = {};
        inviteOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYINVITEACCEPTED_API_LATEST;
        inviteAcceptedNotify = EOS_Lobby_AddNotifyLobbyInviteAccepted(lobby, &inviteOptions, this, &onInviteAccepted);

        EOS_Lobby_AddNotifyJoinLobbyAcceptedOptions joinOptions = {};
        joinOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYJOINLOBBYACCEPTED_API_LATEST;
        joinAcceptedNotify = EOS_Lobby_AddNotifyJoinLobbyAccepted(lobby, &joinOptions, this, &onJoinAccepted);
    }

    void stop(){
        FTSTicker::GetCoreTicker().RemoveTicker(receiveTicker);
        receiveTicker.Reset();
        if(platformAlive()){
            if(!hostedLobbyId.IsEmpty()){
                destroyLobbyQuietly(hostedLobbyId);
            }
            if(!joinedLobbyId.IsEmpty()){
                leaveLobbyQuietly(joinedLobbyId);
            }
            if(memberStatusNotify != EOS_INVALID_NOTIFICATIONID){
                EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived(lobby, memberStatusNotify);
            }
            if(inviteAcceptedNotify != EOS_INVALID_NOTIFICATIONID){
                EOS_Lobby_RemoveNotifyLobbyInviteAccepted(lobby, inviteAcceptedNotify);
            }
            if(joinAcceptedNotify != EOS_INVALID_NOTIFICATIONID){
                EOS_Lobby_RemoveNotifyJoinLobbyAccepted(lobby, joinAcceptedNotify);
            }
            if(connectionRequestNotify != EOS_INVALID_NOTIFICATIONID){
                EOS_P2P_RemoveNotifyPeerConnectionRequest(p2p, connectionRequestNotify);
            }
            if(localUser != nullptr){
                EOS_P2P_CloseConnectionsOptions closeOptions = {};
                closeOptions.ApiVersion = EOS_P2P_CLOSECONNECTIONS_API_LATEST;
                closeOptions.LocalUserId = localUser;
                closeOptions.SocketId = &socketId;
                EOS_P2P_CloseConnections(p2p, &closeOptions);   // B20's socket only: the engine's net driver keeps its own
            }
            releaseSearchResults();
        }
        // After shutdown the handles are dead: forget them without calling the SDK.
        searchResults.Reset();
        memberStatusNotify = EOS_INVALID_NOTIFICATIONID;
        inviteAcceptedNotify = EOS_INVALID_NOTIFICATIONID;
        joinAcceptedNotify = EOS_INVALID_NOTIFICATIONID;
        connectionRequestNotify = EOS_INVALID_NOTIFICATIONID;
        hostedLobbyId.Reset();
        joinedLobbyId.Reset();
        hostUserId.Reset();
        members.Reset();
        assembler.reset();
        platform = nullptr;
        lobby = nullptr;
        p2p = nullptr;
        connect = nullptr;
        friends = nullptr;
        presence = nullptr;
        localUser = nullptr;
    }

    // ========================================================================
    // P2P: B20's own socket
    // ========================================================================

    bool sendMessage(const FString& peerId, E_SessionWireKind kind, const FString& payload){
        const EOS_ProductUserId remote = idFromString(peerId);
        if(remote == nullptr || localUser == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("Nothing sent: %s is not a Product User Id, or this player is signed out."), *peerId);
            return false;
        }
        const TArray<TArray<uint8>> packets = FSessionWire::splitMessage(kind, nextMessageId++, payload, EOS_P2P_MAX_PACKET_SIZE);
        if(packets.Num() == 0){
            UE_LOG(LogAwakenEosTransport, Error, TEXT("A message of kind %d is larger than %d bytes and was not sent."), static_cast<int32>(kind), FSessionWire::maxMessageBytes);
            return false;
        }
        for(const TArray<uint8>& packet : packets){
            EOS_P2P_SendPacketOptions options = {};
            options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
            options.LocalUserId = localUser;
            options.RemoteUserId = remote;
            options.SocketId = &socketId;
            options.Channel = FSessionWire::channel;
            options.DataLengthBytes = static_cast<uint32_t>(packet.Num());
            options.Data = packet.GetData();
            options.bAllowDelayedDelivery = EOS_TRUE;   // queue until the connection is open: the first claim opens it
            options.Reliability = EOS_EPacketReliability::EOS_PR_ReliableOrdered;
            options.bDisableAutoAcceptConnection = EOS_FALSE;
            const EOS_EResult result = EOS_P2P_SendPacket(p2p, &options);
            if(result != EOS_EResult::EOS_Success){
                UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_P2P_SendPacket to %s failed: %s"), *peerId, *LexToString(result));
                return false;
            }
        }
        return true;
    }

    void receivePackets(){
        if(p2p == nullptr || localUser == nullptr){
            return;
        }
        const uint8 channel = FSessionWire::channel;
        for(int32 handled = 0; handled < 64; handled++){   // a bounded drain per frame
            uint32_t size = 0;
            EOS_P2P_GetNextReceivedPacketSizeOptions sizeOptions = {};
            sizeOptions.ApiVersion = EOS_P2P_GETNEXTRECEIVEDPACKETSIZE_API_LATEST;
            sizeOptions.LocalUserId = localUser;
            sizeOptions.RequestedChannel = &channel;   // B20's channel only: never take the net driver's packets
            if(EOS_P2P_GetNextReceivedPacketSize(p2p, &sizeOptions, &size) != EOS_EResult::EOS_Success){
                return;
            }
            TArray<uint8> buffer;
            buffer.SetNumUninitialized(FMath::Max<int32>(static_cast<int32>(size), 1));
            EOS_P2P_ReceivePacketOptions receiveOptions = {};
            receiveOptions.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
            receiveOptions.LocalUserId = localUser;
            receiveOptions.MaxDataSizeBytes = static_cast<uint32_t>(buffer.Num());
            receiveOptions.RequestedChannel = &channel;
            EOS_ProductUserId peer = nullptr;
            EOS_P2P_SocketId socket = {};
            uint8_t channelOut = 0;
            uint32_t written = 0;
            if(EOS_P2P_ReceivePacket(p2p, &receiveOptions, &peer, &socket, &channelOut, buffer.GetData(), &written) != EOS_EResult::EOS_Success){
                return;
            }
            if(FCStringAnsi::Strcmp(socket.SocketName, socketId.SocketName) != 0){
                continue;   // same channel, another socket: not ours
            }
            handlePacket(idToString(peer), buffer.GetData(), static_cast<int32>(written));
        }
    }

    void handlePacket(const FString& peer, const uint8* data, int32 size){
        E_SessionWireKind kind = E_SessionWireKind::None;
        FString payload;
        if(peer.IsEmpty() || !assembler.addPacket(peer, data, size, kind, payload)){
            return;
        }
        UEosSessionTransport* transport = owner.Get();
        if(transport == nullptr){
            return;
        }
        switch(kind){
            case E_SessionWireKind::Claim:{
                FS_JoinClaim claim;
                if(hostedLobbyId.IsEmpty()){
                    UE_LOG(LogAwakenEosTransport, Log, TEXT("A claim from %s arrived while this machine hosts no room: dropped."), *peer);
                }else if(!FSessionWire::payloadToClaim(payload, claim)){
                    UE_LOG(LogAwakenEosTransport, Warning, TEXT("A malformed claim from %s was dropped."), *peer);
                }else{
                    transport->onClaimReceived.Broadcast(FSessionWire::makeSourceKey(peer), claim);   // the door checks the claimed id against getVerifiedRemoteId (G16)
                }
                break;
            }
            case E_SessionWireKind::Verdict:{
                FS_JoinVerdictPacket verdict;
                if(peer != hostUserId){
                    UE_LOG(LogAwakenEosTransport, Warning, TEXT("A verdict from %s, who is not the host of the joined room, was dropped."), *peer);
                }else if(FSessionWire::payloadToVerdict(payload, verdict)){
                    transport->onVerdictReceived.Broadcast(verdict);
                }
                break;
            }
            case E_SessionWireKind::Start:{
                FString address;
                if(peer == hostUserId && FSessionWire::payloadToStart(payload, address)){
                    transport->onStartSignal.Broadcast(address);
                }
                break;
            }
            case E_SessionWireKind::RoomEnded:{
                FGameplayTag reason;
                if(peer == hostUserId && FSessionWire::payloadToRoomEnded(payload, reason)){
                    endJoinedRoom(reason, true);
                }
                break;
            }
            default:
                break;
        }
    }

    static void EOS_CALL onConnectionRequest(const EOS_P2P_OnIncomingConnectionRequestInfo* data){
        if(data == nullptr || data->ClientData == nullptr){
            return;
        }
        FEosSessionTransportState* self = static_cast<FEosSessionTransportState*>(data->ClientData);
        const FString remote = idToString(data->RemoteUserId);
        // A host takes every connection (the door decides); a guest only its room's host.
        if(self->hostedLobbyId.IsEmpty() && (remote.IsEmpty() || remote != self->hostUserId)){
            UE_LOG(LogAwakenEosTransport, Log, TEXT("A P2P connection request from %s was ignored."), *remote);
            return;
        }
        EOS_P2P_AcceptConnectionOptions options = {};
        options.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
        options.LocalUserId = self->localUser;
        options.RemoteUserId = data->RemoteUserId;
        options.SocketId = &self->socketId;
        const EOS_EResult result = EOS_P2P_AcceptConnection(self->p2p, &options);
        if(result != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_P2P_AcceptConnection for %s failed: %s"), *remote, *LexToString(result));
        }
    }

    // ========================================================================
    // Lobby: host
    // ========================================================================

    struct FCreateCall{
        TWeakPtr<FEosSessionTransportState> state;
        FS_RoomInfo info;
        TFunction<void(bool ok, const FString& roomId)> onDone;
    };

    void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone){
        if(!hostedLobbyId.IsEmpty()){
            destroyLobbyQuietly(hostedLobbyId);   // one room per server
            hostedLobbyId.Reset();
            members.Reset();
        }
        const FTCHARToUTF8 bucket(*UAwakenSessionSettings::get()->eosBucketId);
        EOS_Lobby_CreateLobbyOptions options = {};
        options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
        options.LocalUserId = localUser;
        options.MaxLobbyMembers = static_cast<uint32_t>(FMath::Clamp(info.maxPlayers, 2, 64));
        options.PermissionLevel = static_cast<EOS_ELobbyPermissionLevel>(FSessionWire::lobbyPermissionFor(info.visibility));
        options.bPresenceEnabled = EOS_FALSE;          // Steam players have no EOS presence; the link and the list are the ways in
        options.bAllowInvites = EOS_TRUE;
        options.BucketId = bucket.Get();
        options.bDisableHostMigration = EOS_TRUE;      // the host is the listen server: its room ends with it
        options.bEnableRTCRoom = EOS_FALSE;
        options.bEnableJoinById = EOS_TRUE;            // the invitation link joins by id, also for Hidden (invite only) rooms
        options.bRejoinAfterKickRequiresInvite = EOS_FALSE;   // B20 3.7: a removed player may come back; the ban list is the host's door
        EOS_Lobby_CreateLobby(lobby, &options, new FCreateCall{AsShared(), info, MoveTemp(onDone)}, &onCreateLobby);
    }

    static void EOS_CALL onCreateLobby(const EOS_Lobby_CreateLobbyCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;
        }
        FCreateCall* call = static_cast<FCreateCall*>(data->ClientData);
        const bool ok = data->ResultCode == EOS_EResult::EOS_Success;
        const FString lobbyId = transportUtf8OrEmpty(data->LobbyId);
        TSharedPtr<FEosSessionTransportState> self = call->state.Pin();
        if(!ok){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Lobby_CreateLobby failed: %s"), *LexToString(data->ResultCode));
        }else if(self.IsValid()){
            self->hostedLobbyId = lobbyId;
            self->roomInfo = call->info;
            self->roomInfo.roomId = lobbyId;
            self->members.Reset();
            self->applyRoom();
            self->refreshFriends([](){});
            UE_LOG(LogAwakenEosTransport, Log, TEXT("Room %s created (visibility %d)."), *lobbyId, static_cast<int32>(call->info.visibility));
        }
        TFunction<void(bool, const FString&)> onDone = MoveTemp(call->onDone);
        const bool reported = ok && self.IsValid();
        delete call;
        transportRunOnGameThread([onDone = MoveTemp(onDone), reported, lobbyId](){ onDone(reported, reported ? lobbyId : FString()); });
    }

    /** Writes roomInfo into the lobby: permission (visibility may change) and the attributes of FS_RoomInfo. */
    void applyRoom(){
        if(hostedLobbyId.IsEmpty() || localUser == nullptr){
            return;
        }
        const FTCHARToUTF8 lobbyIdUtf8(*hostedLobbyId);
        EOS_Lobby_UpdateLobbyModificationOptions modificationOptions = {};
        modificationOptions.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
        modificationOptions.LocalUserId = localUser;
        modificationOptions.LobbyId = lobbyIdUtf8.Get();
        EOS_HLobbyModification modification = nullptr;
        const EOS_EResult result = EOS_Lobby_UpdateLobbyModification(lobby, &modificationOptions, &modification);
        if(result != EOS_EResult::EOS_Success || modification == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Lobby_UpdateLobbyModification failed: %s"), *LexToString(result));
            return;
        }
        EOS_LobbyModification_SetPermissionLevelOptions permissionOptions = {};
        permissionOptions.ApiVersion = EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST;
        permissionOptions.PermissionLevel = static_cast<EOS_ELobbyPermissionLevel>(FSessionWire::lobbyPermissionFor(roomInfo.visibility));
        EOS_LobbyModification_SetPermissionLevel(modification, &permissionOptions);

        TMap<FString, FString> attributes;
        FSessionWire::roomToAttributes(roomInfo, attributes);
        for(const TPair<FString, FString>& attribute : attributes){
            const FTCHARToUTF8 key(*attribute.Key);
            const FTCHARToUTF8 value(*attribute.Value);
            EOS_Lobby_AttributeData attributeData = {};
            attributeData.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
            attributeData.Key = key.Get();
            attributeData.Value.AsUtf8 = value.Get();
            attributeData.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
            EOS_LobbyModification_AddAttributeOptions addOptions = {};
            addOptions.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
            addOptions.Attribute = &attributeData;
            addOptions.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
            const EOS_EResult added = EOS_LobbyModification_AddAttribute(modification, &addOptions);   // the SDK copies key and value
            if(added != EOS_EResult::EOS_Success){
                UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_LobbyModification_AddAttribute %s failed: %s"), *attribute.Key, *LexToString(added));
            }
        }
        EOS_Lobby_UpdateLobbyOptions updateOptions = {};
        updateOptions.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
        updateOptions.LobbyModificationHandle = modification;
        EOS_Lobby_UpdateLobby(lobby, &updateOptions, nullptr, &onLobbyUpdated);
        EOS_LobbyModification_Release(modification);
    }

    void updateRoom(const FS_RoomInfo& info){
        if(hostedLobbyId.IsEmpty()){
            return;
        }
        roomInfo = info;
        roomInfo.roomId = hostedLobbyId;
        applyRoom();
        refreshFriends([](){});   // rate-limited by friendListRefreshSeconds
    }

    void closeRoom(const FGameplayTag& reason){
        if(hostedLobbyId.IsEmpty()){
            return;
        }
        const FString payload = FSessionWire::roomEndedToPayload(reason);
        for(const TPair<FString, FString>& member : members){
            sendMessage(member.Key, E_SessionWireKind::RoomEnded, payload);   // the reason first: the lobby's CLOSED status carries none
        }
        destroyLobbyQuietly(hostedLobbyId);
        UE_LOG(LogAwakenEosTransport, Log, TEXT("Room %s closed: %s"), *hostedLobbyId, *reason.ToString());
        hostedLobbyId.Reset();
        members.Reset();
    }

    void kickFromRoom(const FString& peerId, const FGameplayTag& reason){
        const FString target = peerId.ToLower();
        if(hostedLobbyId.IsEmpty() || members.Remove(target) == 0){
            return;
        }
        sendMessage(target, E_SessionWireKind::RoomEnded, FSessionWire::roomEndedToPayload(reason));
        const FTCHARToUTF8 lobbyIdUtf8(*hostedLobbyId);
        EOS_Lobby_KickMemberOptions options = {};
        options.ApiVersion = EOS_LOBBY_KICKMEMBER_API_LATEST;
        options.LobbyId = lobbyIdUtf8.Get();
        options.LocalUserId = localUser;
        options.TargetUserId = idFromString(target);
        EOS_Lobby_KickMember(lobby, &options, nullptr, &onMemberKicked);
    }

    void signalStart(const FString& connectAddress){
        const FString payload = FSessionWire::startToPayload(connectAddress);
        for(const TPair<FString, FString>& member : members){
            sendMessage(member.Key, E_SessionWireKind::Start, payload);
        }
    }

    void sendInvite(const FString& peerId){
        const EOS_ProductUserId target = idFromString(peerId);
        if(hostedLobbyId.IsEmpty() || target == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("No invitation sent to %s: no room, or not a Product User Id."), *peerId);
            return;
        }
        const FTCHARToUTF8 lobbyIdUtf8(*hostedLobbyId);
        EOS_Lobby_SendInviteOptions options = {};
        options.ApiVersion = EOS_LOBBY_SENDINVITE_API_LATEST;
        options.LobbyId = lobbyIdUtf8.Get();
        options.LocalUserId = localUser;
        options.TargetUserId = target;
        EOS_Lobby_SendInvite(lobby, &options, nullptr, &onInviteSent);
    }

    void destroyLobbyQuietly(const FString& lobbyId){
        const FTCHARToUTF8 lobbyIdUtf8(*lobbyId);
        EOS_Lobby_DestroyLobbyOptions options = {};
        options.ApiVersion = EOS_LOBBY_DESTROYLOBBY_API_LATEST;
        options.LocalUserId = localUser;
        options.LobbyId = lobbyIdUtf8.Get();
        EOS_Lobby_DestroyLobby(lobby, &options, nullptr, &onLobbyDestroyed);
    }

    void leaveLobbyQuietly(const FString& lobbyId){
        const FTCHARToUTF8 lobbyIdUtf8(*lobbyId);
        EOS_Lobby_LeaveLobbyOptions options = {};
        options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
        options.LocalUserId = localUser;
        options.LobbyId = lobbyIdUtf8.Get();
        EOS_Lobby_LeaveLobby(lobby, &options, nullptr, &onLobbyLeft);
    }

    // ========================================================================
    // Lobby: member events, invitations
    // ========================================================================

    static void EOS_CALL onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* data){
        if(data != nullptr && data->ClientData != nullptr){
            static_cast<FEosSessionTransportState*>(data->ClientData)->handleMemberStatus(transportUtf8OrEmpty(data->LobbyId), idToString(data->TargetUserId), data->CurrentStatus);
        }
    }

    void handleMemberStatus(const FString& lobbyId, const FString& target, EOS_ELobbyMemberStatus status){
        UEosSessionTransport* transport = owner.Get();
        if(transport == nullptr || lobbyId.IsEmpty()){
            return;
        }
        if(lobbyId == hostedLobbyId){
            if(status == EOS_ELobbyMemberStatus::EOS_LMS_CLOSED){
                UE_LOG(LogAwakenEosTransport, Warning, TEXT("The backend closed the hosted room %s."), *lobbyId);
                hostedLobbyId.Reset();
                members.Reset();
                return;
            }
            if(target.IsEmpty() || target == localId()){
                return;
            }
            if(status == EOS_ELobbyMemberStatus::EOS_LMS_JOINED){
                if(!members.Contains(target)){
                    members.Add(target, FString());
                    UE_LOG(LogAwakenEosTransport, Log, TEXT("%s joined room %s."), *target, *lobbyId);
                    transport->onRoomMemberJoined.Broadcast(target, FString());
                    requestDisplayName(target);
                    refreshFriends([](){});
                }
            }else if(status == EOS_ELobbyMemberStatus::EOS_LMS_LEFT || status == EOS_ELobbyMemberStatus::EOS_LMS_DISCONNECTED
                || status == EOS_ELobbyMemberStatus::EOS_LMS_KICKED){
                if(members.Remove(target) > 0){
                    assembler.forgetSender(target);
                    UE_LOG(LogAwakenEosTransport, Log, TEXT("%s left room %s (status %d)."), *target, *lobbyId, static_cast<int32>(status));
                    transport->onRoomMemberLeft.Broadcast(target, FString());
                }
            }
            return;
        }
        if(lobbyId == joinedLobbyId){
            const bool kickedMe = status == EOS_ELobbyMemberStatus::EOS_LMS_KICKED && target == localId();
            if(status == EOS_ELobbyMemberStatus::EOS_LMS_CLOSED || kickedMe){
                endJoinedRoom(FGameplayTag(), false);   // no reason on the wire (or it came first): the subsystem says ConnectionLost
            }
        }
    }

    void requestDisplayName(const FString& target){
        TWeakPtr<FEosSessionTransportState> weakThis = AsShared();
        AwakenEosAuth::queryDisplayName(target, [weakThis, target](const FString& name){
            TSharedPtr<FEosSessionTransportState> pinned = weakThis.Pin();
            if(pinned.IsValid() && pinned->members.Contains(target)){
                pinned->members[target] = name;
            }
        });
    }

    static void EOS_CALL onInviteAccepted(const EOS_Lobby_LobbyInviteAcceptedCallbackInfo* data){
        if(data == nullptr || data->ClientData == nullptr){
            return;
        }
        FEosSessionTransportState* self = static_cast<FEosSessionTransportState*>(data->ClientData);
        self->raisePlatformInvite(transportUtf8OrEmpty(data->LobbyId));
    }

    static void EOS_CALL onJoinAccepted(const EOS_Lobby_JoinLobbyAcceptedCallbackInfo* data){
        if(data == nullptr || data->ClientData == nullptr){
            return;
        }
        FEosSessionTransportState* self = static_cast<FEosSessionTransportState*>(data->ClientData);
        EOS_Lobby_CopyLobbyDetailsHandleByUiEventIdOptions options = {};
        options.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLEBYUIEVENTID_API_LATEST;
        options.UiEventId = data->UiEventId;
        EOS_HLobbyDetails details = nullptr;
        if(EOS_Lobby_CopyLobbyDetailsHandleByUiEventId(self->lobby, &options, &details) != EOS_EResult::EOS_Success || details == nullptr){
            return;
        }
        EOS_LobbyDetails_CopyInfoOptions infoOptions = {};
        infoOptions.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
        EOS_LobbyDetails_Info* info = nullptr;
        if(EOS_LobbyDetails_CopyInfo(details, &infoOptions, &info) == EOS_EResult::EOS_Success && info != nullptr){
            self->raisePlatformInvite(transportUtf8OrEmpty(info->LobbyId));
            EOS_LobbyDetails_Info_Release(info);
        }
        EOS_LobbyDetails_Release(details);
    }

    /** A platform invitation carries no B20 secret: onLinkOpened with an empty secret. The subsystem joins by room id and the host's door
     *  still asks for the password (Step 22 note in the report). */
    void raisePlatformInvite(const FString& lobbyId){
        UEosSessionTransport* transport = owner.Get();
        if(transport == nullptr || lobbyId.IsEmpty()){
            return;
        }
        UE_LOG(LogAwakenEosTransport, Log, TEXT("A platform invitation to room %s was accepted."), *lobbyId);
        transport->onLinkOpened.Broadcast(lobbyId, FString());
    }

    // ========================================================================
    // Lobby: guest
    // ========================================================================

    struct FFindCall{
        TWeakPtr<FEosSessionTransportState> state;
        EOS_HLobbySearch search = nullptr;
        TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone;
    };

    void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
        TWeakPtr<FEosSessionTransportState> weakThis = AsShared();
        refreshFriends([weakThis, onDone = MoveTemp(onDone)]() mutable{   // Locked rooms are listed by the friend set
            TSharedPtr<FEosSessionTransportState> pinned = weakThis.Pin();
            if(!pinned.IsValid()){
                onDone(TArray<FS_RoomInfo>());
                return;
            }
            pinned->startSearch(MoveTemp(onDone));
        });
    }

    void startSearch(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
        EOS_Lobby_CreateLobbySearchOptions createOptions = {};
        createOptions.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
        createOptions.MaxResults = 50;
        EOS_HLobbySearch search = nullptr;
        const EOS_EResult created = EOS_Lobby_CreateLobbySearch(lobby, &createOptions, &search);
        if(created != EOS_EResult::EOS_Success || search == nullptr){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Lobby_CreateLobbySearch failed: %s"), *LexToString(created));
            transportRunOnGameThread([onDone = MoveTemp(onDone)](){ onDone(TArray<FS_RoomInfo>()); });
            return;
        }
        const FTCHARToUTF8 bucket(*UAwakenSessionSettings::get()->eosBucketId);
        EOS_Lobby_AttributeData parameter = {};
        parameter.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
        parameter.Key = EOS_LOBBY_SEARCH_BUCKET_ID;
        parameter.Value.AsUtf8 = bucket.Get();
        parameter.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
        EOS_LobbySearch_SetParameterOptions parameterOptions = {};
        parameterOptions.ApiVersion = EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST;
        parameterOptions.Parameter = &parameter;
        parameterOptions.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
        EOS_LobbySearch_SetParameter(search, &parameterOptions);

        EOS_LobbySearch_FindOptions findOptions = {};
        findOptions.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
        findOptions.LocalUserId = localUser;
        EOS_LobbySearch_Find(search, &findOptions, new FFindCall{AsShared(), search, MoveTemp(onDone)}, &onFind);
    }

    static void EOS_CALL onFind(const EOS_LobbySearch_FindCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;
        }
        FFindCall* call = static_cast<FFindCall*>(data->ClientData);
        TArray<FS_RoomInfo> rooms;
        TSharedPtr<FEosSessionTransportState> self = call->state.Pin();
        if(data->ResultCode == EOS_EResult::EOS_Success && self.IsValid()){
            rooms = self->collectResults(call->search);
        }else if(data->ResultCode != EOS_EResult::EOS_NotFound){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_LobbySearch_Find failed: %s"), *LexToString(data->ResultCode));
        }
        EOS_LobbySearch_Release(call->search);
        TFunction<void(const TArray<FS_RoomInfo>&)> onDone = MoveTemp(call->onDone);
        delete call;
        transportRunOnGameThread([onDone = MoveTemp(onDone), rooms = MoveTemp(rooms)](){ onDone(rooms); });
    }

    TArray<FS_RoomInfo> collectResults(EOS_HLobbySearch search){
        releaseSearchResults();
        TArray<FS_RoomInfo> rooms;
        EOS_LobbySearch_GetSearchResultCountOptions countOptions = {};
        countOptions.ApiVersion = EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
        const uint32_t count = EOS_LobbySearch_GetSearchResultCount(search, &countOptions);
        const FString me = localId();
        for(uint32_t index = 0; index < count; index++){
            EOS_LobbySearch_CopySearchResultByIndexOptions copyOptions = {};
            copyOptions.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
            copyOptions.LobbyIndex = index;
            EOS_HLobbyDetails details = nullptr;
            if(EOS_LobbySearch_CopySearchResultByIndex(search, &copyOptions, &details) != EOS_EResult::EOS_Success || details == nullptr){
                continue;
            }
            FString lobbyId;
            FString ownerId;
            EOS_LobbyDetails_CopyInfoOptions infoOptions = {};
            infoOptions.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
            EOS_LobbyDetails_Info* info = nullptr;
            if(EOS_LobbyDetails_CopyInfo(details, &infoOptions, &info) == EOS_EResult::EOS_Success && info != nullptr){
                lobbyId = transportUtf8OrEmpty(info->LobbyId);
                ownerId = idToString(info->LobbyOwnerUserId);
                EOS_LobbyDetails_Info_Release(info);
            }
            TMap<FString, FString> attributes;
            for(const FString& key : FSessionWire::attributeKeys()){
                const FTCHARToUTF8 keyUtf8(*key);
                EOS_LobbyDetails_CopyAttributeByKeyOptions attributeOptions = {};
                attributeOptions.ApiVersion = EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST;
                attributeOptions.AttrKey = keyUtf8.Get();
                EOS_Lobby_Attribute* attribute = nullptr;
                if(EOS_LobbyDetails_CopyAttributeByKey(details, &attributeOptions, &attribute) == EOS_EResult::EOS_Success && attribute != nullptr){
                    if(attribute->Data != nullptr && attribute->Data->ValueType == EOS_ELobbyAttributeType::EOS_AT_STRING){
                        attributes.Add(key, transportUtf8OrEmpty(attribute->Data->Value.AsUtf8));
                    }
                    EOS_Lobby_Attribute_Release(attribute);
                }
            }
            FS_RoomInfo room;
            room.roomId = lobbyId;
            const bool listed = !lobbyId.IsEmpty() && ownerId != me && FSessionWire::attributesToRoom(attributes, room)
                && FSessionWire::isListedFor(room.visibility, ownerId, friendIds);
            if(listed){
                rooms.Add(room);
                searchResults.Add(lobbyId, details);   // kept for EOS_Lobby_JoinLobby until the next search
            }else{
                EOS_LobbyDetails_Release(details);
            }
        }
        UE_LOG(LogAwakenEosTransport, Log, TEXT("Room search: %u lobbies in the bucket, %d listed."), count, rooms.Num());
        return rooms;
    }

    void releaseSearchResults(){
        for(TPair<FString, EOS_HLobbyDetails>& entry : searchResults){
            EOS_LobbyDetails_Release(entry.Value);
        }
        searchResults.Reset();
    }

    struct FJoinCall{
        TWeakPtr<FEosSessionTransportState> state;
        FString lobbyId;
        TFunction<void(bool ok, const FGameplayTag& failReason)> onDone;
    };

    void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone){
        if(!joinedLobbyId.IsEmpty() && joinedLobbyId == roomId && !hostUserId.IsEmpty()){
            transportRunOnGameThread([onDone = MoveTemp(onDone)](){ onDone(true, FGameplayTag()); });   // a reconnect while still in the room
            return;
        }
        if(!joinedLobbyId.IsEmpty()){
            leaveRoom();
        }
        FJoinCall* call = new FJoinCall{AsShared(), roomId, MoveTemp(onDone)};
        const FTCHARToUTF8 lobbyIdUtf8(*roomId);
        if(EOS_HLobbyDetails* details = searchResults.Find(roomId)){
            EOS_Lobby_JoinLobbyOptions options = {};
            options.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
            options.LobbyDetailsHandle = *details;
            options.LocalUserId = localUser;
            options.bPresenceEnabled = EOS_FALSE;
            EOS_Lobby_JoinLobby(lobby, &options, call, &onJoinLobby);
        }else{
            EOS_Lobby_JoinLobbyByIdOptions options = {};   // the invitation link, or a room no search has listed
            options.ApiVersion = EOS_LOBBY_JOINLOBBYBYID_API_LATEST;
            options.LobbyId = lobbyIdUtf8.Get();
            options.LocalUserId = localUser;
            options.bPresenceEnabled = EOS_FALSE;
            EOS_Lobby_JoinLobbyById(lobby, &options, call, &onJoinLobbyById);
        }
    }

    static void EOS_CALL onJoinLobby(const EOS_Lobby_JoinLobbyCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode)){
            finishJoin(static_cast<FJoinCall*>(data->ClientData), data->ResultCode);
        }
    }

    static void EOS_CALL onJoinLobbyById(const EOS_Lobby_JoinLobbyByIdCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode)){
            finishJoin(static_cast<FJoinCall*>(data->ClientData), data->ResultCode);
        }
    }

    static void finishJoin(FJoinCall* call, EOS_EResult result){
        TSharedPtr<FEosSessionTransportState> self = call->state.Pin();
        bool ok = result == EOS_EResult::EOS_Success && self.IsValid();
        FGameplayTag failReason;
        if(ok){
            const FString lobbyOwner = self->readLobbyOwner(call->lobbyId);
            if(lobbyOwner.IsEmpty()){
                UE_LOG(LogAwakenEosTransport, Warning, TEXT("Joined room %s, but its host cannot be read: leaving."), *call->lobbyId);
                self->leaveLobbyQuietly(call->lobbyId);
                ok = false;
                failReason = T_Session_FailReason_PlatformError.GetTag();
            }else{
                self->joinedLobbyId = call->lobbyId;
                self->hostUserId = lobbyOwner;
                self->assembler.forgetSender(lobbyOwner);
                UE_LOG(LogAwakenEosTransport, Log, TEXT("Joined room %s of host %s."), *call->lobbyId, *lobbyOwner);
            }
        }else{
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("Joining room %s failed: %s"), *call->lobbyId, *LexToString(result));
            failReason = joinFailFor(result);
        }
        TFunction<void(bool, const FGameplayTag&)> onDone = MoveTemp(call->onDone);
        delete call;
        transportRunOnGameThread([onDone = MoveTemp(onDone), ok, failReason](){ onDone(ok, failReason); });
    }

    FString readLobbyOwner(const FString& lobbyId) const{
        const FTCHARToUTF8 lobbyIdUtf8(*lobbyId);
        EOS_Lobby_CopyLobbyDetailsHandleOptions options = {};
        options.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
        options.LobbyId = lobbyIdUtf8.Get();
        options.LocalUserId = localUser;
        EOS_HLobbyDetails details = nullptr;
        if(EOS_Lobby_CopyLobbyDetailsHandle(lobby, &options, &details) != EOS_EResult::EOS_Success || details == nullptr){
            return FString();
        }
        EOS_LobbyDetails_GetLobbyOwnerOptions ownerOptions = {};
        ownerOptions.ApiVersion = EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
        const FString lobbyOwner = idToString(EOS_LobbyDetails_GetLobbyOwner(details, &ownerOptions));
        EOS_LobbyDetails_Release(details);
        return lobbyOwner;
    }

    void leaveRoom(){
        if(joinedLobbyId.IsEmpty()){
            return;
        }
        leaveLobbyQuietly(joinedLobbyId);
        UE_LOG(LogAwakenEosTransport, Log, TEXT("Left room %s."), *joinedLobbyId);
        joinedLobbyId.Reset();
        assembler.forgetSender(hostUserId);
        hostUserId.Reset();
    }

    /** The guest's room ended: kicked, banned or closed. Raised once. */
    void endJoinedRoom(const FGameplayTag& reason, bool leaveLobby){
        if(joinedLobbyId.IsEmpty()){
            return;
        }
        if(leaveLobby){
            leaveLobbyQuietly(joinedLobbyId);
        }
        UE_LOG(LogAwakenEosTransport, Log, TEXT("Room %s ended for this guest: %s"), *joinedLobbyId, reason.IsValid() ? *reason.ToString() : TEXT("no reason"));
        joinedLobbyId.Reset();
        assembler.forgetSender(hostUserId);
        hostUserId.Reset();
        if(UEosSessionTransport* transport = owner.Get()){
            transport->onRoomEnded.Broadcast(reason);
        }
    }

    void sendClaim(const FS_JoinClaim& claim){
        if(hostUserId.IsEmpty()){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("No claim sent: this machine is in no room."));
            return;
        }
        sendMessage(hostUserId, E_SessionWireKind::Claim, FSessionWire::claimToPayload(claim));
    }

    // ========================================================================
    // Friends (Locked servers, conflict 7): Epic friends and Steam friends, both mapped to Product User Ids
    // ========================================================================

    struct FFriendFetch{
        TWeakPtr<FEosSessionTransportState> state;
        TArray<FString> epicIds;
        TArray<FString> steamIds;
        TMap<FString, FFriendRecord> found;   // Product User Id to the account(s) it was found through
        int32 pending = 0;
    };

    struct FFriendCall{
        TSharedPtr<FFriendFetch> fetch;
        EOS_EExternalAccountType type = EOS_EExternalAccountType::EOS_EAT_EPIC;
        TArray<FString> ids;
    };

    void refreshFriends(TFunction<void()> then){
        const double now = FPlatformTime::Seconds();
        if(friendsFetchedAt >= 0.0 && now - friendsFetchedAt < UAwakenSessionSettings::get()->friendListRefreshSeconds){
            then();
            return;
        }
        friendsWaiting.Add(MoveTemp(then));
        if(friendsFetching){
            return;
        }
        friendsFetching = true;
        TSharedPtr<FFriendFetch> fetch = MakeShared<FFriendFetch>();
        fetch->state = AsShared();
#if AWAKEN_WITH_STEAMWORKS
        if(USteamAuthProvider::isSteamRunning() && SteamFriends() != nullptr){
            const int32 count = SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
            for(int32 index = 0; index < count; index++){
                const CSteamID friendId = SteamFriends()->GetFriendByIndex(index, k_EFriendFlagImmediate);
                fetch->steamIds.Add(FString::Printf(TEXT("%llu"), friendId.ConvertToUint64()));   // EOS maps Steam accounts by the decimal SteamID64
            }
        }
#endif
        const FString epicAccount = AwakenEosAuth::getLocalEpicAccountId();
        if(!epicAccount.IsEmpty() && friends != nullptr){
            EOS_Friends_QueryFriendsOptions options = {};
            options.ApiVersion = EOS_FRIENDS_QUERYFRIENDS_API_LATEST;
            options.LocalUserId = EOS_EpicAccountId_FromString(TCHAR_TO_UTF8(*epicAccount));
            EOS_Friends_QueryFriends(friends, &options, new TSharedPtr<FFriendFetch>(fetch), &onQueryFriends);
        }else{
            mapFriends(fetch);
        }
    }

    static void EOS_CALL onQueryFriends(const EOS_Friends_QueryFriendsCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;
        }
        TSharedPtr<FFriendFetch>* holder = static_cast<TSharedPtr<FFriendFetch>*>(data->ClientData);
        TSharedPtr<FFriendFetch> fetch = *holder;
        delete holder;
        TSharedPtr<FEosSessionTransportState> self = fetch->state.Pin();
        if(!self.IsValid()){
            return;
        }
        if(data->ResultCode == EOS_EResult::EOS_Success && self->friends != nullptr){
            EOS_Friends_GetFriendsCountOptions countOptions = {};
            countOptions.ApiVersion = EOS_FRIENDS_GETFRIENDSCOUNT_API_LATEST;
            countOptions.LocalUserId = data->LocalUserId;
            const int32_t count = EOS_Friends_GetFriendsCount(self->friends, &countOptions);
            for(int32_t index = 0; index < count; index++){
                EOS_Friends_GetFriendAtIndexOptions friendOptions = {};
                friendOptions.ApiVersion = EOS_FRIENDS_GETFRIENDATINDEX_API_LATEST;
                friendOptions.LocalUserId = data->LocalUserId;
                friendOptions.Index = index;
                const EOS_EpicAccountId friendId = EOS_Friends_GetFriendAtIndex(self->friends, &friendOptions);
                if(friendId != nullptr){
                    fetch->epicIds.Add(LexToString(friendId));
                }
            }
        }else{
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Friends_QueryFriends failed: %s"), *LexToString(data->ResultCode));
        }
        self->mapFriends(fetch);
    }

    void mapFriends(const TSharedPtr<FFriendFetch>& fetch){
        TArray<FFriendCall*> calls;
        auto addBatches = [&calls, &fetch](EOS_EExternalAccountType type, const TArray<FString>& ids){
            for(int32 first = 0; first < ids.Num(); first += EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_MAX_ACCOUNT_IDS){
                FFriendCall* call = new FFriendCall{fetch, type, {}};
                const int32 end = FMath::Min(ids.Num(), first + EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_MAX_ACCOUNT_IDS);
                for(int32 index = first; index < end; index++){
                    call->ids.Add(ids[index]);
                }
                calls.Add(call);
            }
        };
        addBatches(EOS_EExternalAccountType::EOS_EAT_EPIC, fetch->epicIds);
        addBatches(EOS_EExternalAccountType::EOS_EAT_STEAM, fetch->steamIds);
        if(calls.Num() == 0 || connect == nullptr || localUser == nullptr){
            for(FFriendCall* call : calls){
                delete call;
            }
            finishFriends(fetch->found);
            return;
        }
        fetch->pending = calls.Num();
        for(FFriendCall* call : calls){
            TArray<TArray<ANSICHAR>> utf8Ids;   // owns the text until the call returns; the SDK copies it
            utf8Ids.Reserve(call->ids.Num());
            TArray<const char*> pointers;
            for(const FString& id : call->ids){
                const FTCHARToUTF8 converted(*id);
                TArray<ANSICHAR>& buffer = utf8Ids.AddDefaulted_GetRef();
                buffer.Append(converted.Get(), converted.Length());
                buffer.Add('\0');
            }
            for(const TArray<ANSICHAR>& buffer : utf8Ids){
                pointers.Add(buffer.GetData());
            }
            EOS_Connect_QueryExternalAccountMappingsOptions options = {};
            options.ApiVersion = EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_API_LATEST;
            options.LocalUserId = localUser;
            options.AccountIdType = call->type;
            options.ExternalAccountIds = pointers.GetData();
            options.ExternalAccountIdCount = static_cast<uint32_t>(pointers.Num());
            EOS_Connect_QueryExternalAccountMappings(connect, &options, call, &onQueryMappings);
        }
    }

    static void EOS_CALL onQueryMappings(const EOS_Connect_QueryExternalAccountMappingsCallbackInfo* data){
        if(data == nullptr || !EOS_EResult_IsOperationComplete(data->ResultCode)){
            return;
        }
        FFriendCall* call = static_cast<FFriendCall*>(data->ClientData);
        TSharedPtr<FFriendFetch> fetch = call->fetch;
        TSharedPtr<FEosSessionTransportState> self = fetch->state.Pin();
        if(self.IsValid() && data->ResultCode == EOS_EResult::EOS_Success && self->connect != nullptr){
            for(const FString& id : call->ids){
                const FTCHARToUTF8 idUtf8(*id);
                EOS_Connect_GetExternalAccountMappingsOptions options = {};
                options.ApiVersion = EOS_CONNECT_GETEXTERNALACCOUNTMAPPING_API_LATEST;
                options.LocalUserId = self->localUser;
                options.AccountIdType = call->type;
                options.TargetExternalUserId = idUtf8.Get();
                const FString mapped = idToString(EOS_Connect_GetExternalAccountMapping(self->connect, &options));
                if(!mapped.IsEmpty()){
                    // A friend who never played has no mapping: not a friend here (fails closed). One player can be both an Epic and a Steam friend.
                    FFriendRecord& record = fetch->found.FindOrAdd(mapped);
                    if(call->type == EOS_EExternalAccountType::EOS_EAT_STEAM){
                        record.steamId = id;
                    }else{
                        record.epicAccountId = id;
                    }
                }
            }
        }else if(data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Connect_QueryExternalAccountMappings failed: %s"), *LexToString(data->ResultCode));
        }
        delete call;
        fetch->pending--;
        if(fetch->pending <= 0 && self.IsValid()){
            self->finishFriends(fetch->found);
        }
    }

    void finishFriends(const TMap<FString, FFriendRecord>& found){
        friendRecords = found;
        friendIds.Reset();
        for(const TPair<FString, FFriendRecord>& entry : friendRecords){
            friendIds.Add(entry.Key);
        }
        friendsFetchedAt = FPlatformTime::Seconds();
        friendsFetching = false;
        UE_LOG(LogAwakenEosTransport, Log, TEXT("Friend set: %d players with an EOS id."), friendIds.Num());
        warmFriendDetails();
        TArray<TFunction<void()>> waiting = MoveTemp(friendsWaiting);
        friendsWaiting.Reset();
        for(TFunction<void()>& then : waiting){
            transportRunOnGameThread(MoveTemp(then));
        }
    }

    // ========================================================================
    // Step 20b: the online friends list (Server Friends, Invite tab)
    // ========================================================================

    static void EOS_CALL onPresenceQueried(const EOS_Presence_QueryPresenceCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode) && data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Verbose, TEXT("EOS_Presence_QueryPresence %s: %s"), *LexToString(data->TargetUserId), *LexToString(data->ResultCode));
        }
    }

    static void EOS_CALL onNamesQueried(const EOS_Connect_QueryProductUserIdMappingsCallbackInfo* data){
        if(data != nullptr && EOS_EResult_IsOperationComplete(data->ResultCode) && data->ResultCode != EOS_EResult::EOS_Success){
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("EOS_Connect_QueryProductUserIdMappings (friend names) failed: %s"), *LexToString(data->ResultCode));
        }
    }

    /** Fills the SDK caches that listOnlineFriends reads: the presence of each Epic friend (and the local player's own, for its product id),
     *  queried once per login (the SDK keeps a friend's presence current after that), and the display names of every mapped friend. */
    void warmFriendDetails(){
        if(localUser == nullptr){
            return;
        }
        const FString epicAccount = AwakenEosAuth::getLocalEpicAccountId();
        if(presence != nullptr && !epicAccount.IsEmpty()){
            const EOS_EpicAccountId localEpic = EOS_EpicAccountId_FromString(TCHAR_TO_UTF8(*epicAccount));
            auto queryOnce = [this, localEpic](EOS_EpicAccountId target){
                if(target == nullptr || EOS_EpicAccountId_IsValid(target) != EOS_TRUE){
                    return;
                }
                EOS_Presence_HasPresenceOptions hasOptions = {};
                hasOptions.ApiVersion = EOS_PRESENCE_HASPRESENCE_API_LATEST;
                hasOptions.LocalUserId = localEpic;
                hasOptions.TargetUserId = target;
                if(EOS_Presence_HasPresence(presence, &hasOptions) == EOS_TRUE){
                    return;
                }
                EOS_Presence_QueryPresenceOptions queryOptions = {};
                queryOptions.ApiVersion = EOS_PRESENCE_QUERYPRESENCE_API_LATEST;
                queryOptions.LocalUserId = localEpic;
                queryOptions.TargetUserId = target;
                EOS_Presence_QueryPresence(presence, &queryOptions, nullptr, &onPresenceQueried);
            };
            queryOnce(localEpic);   // our own presence names our product id
            for(const TPair<FString, FFriendRecord>& entry : friendRecords){
                if(!entry.Value.epicAccountId.IsEmpty()){
                    queryOnce(EOS_EpicAccountId_FromString(TCHAR_TO_UTF8(*entry.Value.epicAccountId)));
                }
            }
        }
        if(connect == nullptr){
            return;
        }
        TArray<EOS_ProductUserId> ids;
        for(const TPair<FString, FFriendRecord>& entry : friendRecords){
            if(EOS_ProductUserId id = idFromString(entry.Key)){
                ids.Add(id);
            }
        }
        for(int32 first = 0; first < ids.Num(); first += EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_MAX_ACCOUNT_IDS){   // same batch size as the mapping query
            const int32 count = FMath::Min(ids.Num() - first, EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_MAX_ACCOUNT_IDS);
            EOS_Connect_QueryProductUserIdMappingsOptions options = {};
            options.ApiVersion = EOS_CONNECT_QUERYPRODUCTUSERIDMAPPINGS_API_LATEST;
            options.LocalUserId = localUser;
            options.ProductUserIds = ids.GetData() + first;
            options.ProductUserIdCount = static_cast<uint32_t>(count);
            EOS_Connect_QueryProductUserIdMappings(connect, &options, nullptr, &onNamesQueried);   // the SDK copies the ids
        }
    }

    /** The name EOS knows for a player (the external account it last signed in with). Empty until warmFriendDetails' query is back. */
    FString eosDisplayName(const FString& productUserId) const{
        const EOS_ProductUserId id = idFromString(productUserId);
        if(connect == nullptr || id == nullptr){
            return FString();
        }
        EOS_Connect_CopyProductUserInfoOptions options = {};
        options.ApiVersion = EOS_CONNECT_COPYPRODUCTUSERINFO_API_LATEST;
        options.TargetUserId = id;
        EOS_Connect_ExternalAccountInfo* info = nullptr;
        FString name;
        if(EOS_Connect_CopyProductUserInfo(connect, &options, &info) == EOS_EResult::EOS_Success && info != nullptr){
            name = transportUtf8OrEmpty(info->DisplayName);
        }
        EOS_Connect_ExternalAccountInfo_Release(info);   // safe on null
        return name;
    }

    /** The product a player's EOS presence names, and whether they are online. False when no presence is cached yet. */
    bool readPresence(EOS_EpicAccountId localEpic, const FString& targetEpic, bool& outOnline, FString& outProduct) const{
        if(presence == nullptr || targetEpic.IsEmpty()){
            return false;
        }
        EOS_Presence_CopyPresenceOptions options = {};
        options.ApiVersion = EOS_PRESENCE_COPYPRESENCE_API_LATEST;
        options.LocalUserId = localEpic;
        options.TargetUserId = EOS_EpicAccountId_FromString(TCHAR_TO_UTF8(*targetEpic));
        EOS_Presence_Info* info = nullptr;
        if(EOS_Presence_CopyPresence(presence, &options, &info) != EOS_EResult::EOS_Success || info == nullptr){
            return false;
        }
        outOnline = info->Status != EOS_Presence_EStatus::EOS_PS_Offline;   // Away and Do Not Disturb still count as online
        outProduct = transportUtf8OrEmpty(info->ProductId);
        EOS_Presence_Info_Release(info);
        return true;
    }

    void listOnlineFriends(TArray<FS_FriendEntry>& out) const{
        out.Reset();
        const FString epicAccount = AwakenEosAuth::getLocalEpicAccountId();
        const EOS_EpicAccountId localEpic = epicAccount.IsEmpty() ? nullptr : EOS_EpicAccountId_FromString(TCHAR_TO_UTF8(*epicAccount));
        FString ownEpicProduct;
        bool ownOnline = false;
        if(localEpic != nullptr){
            readPresence(localEpic, epicAccount, ownOnline, ownEpicProduct);
        }
        FString ownSteamApp;
#if AWAKEN_WITH_STEAMWORKS
        const bool steamUp = USteamAuthProvider::isSteamRunning() && SteamFriends() != nullptr;
        if(steamUp && SteamUtils() != nullptr){
            ownSteamApp = FString::Printf(TEXT("%u"), SteamUtils()->GetAppID());
        }
#endif
        for(const TPair<FString, FFriendRecord>& entry : friendRecords){
            bool listed = false;
            FS_FriendEntry best;
            best.peerId = entry.Key;
            // Each source the friend was found through may list them; an Online answer wins over InAnotherGame.
            auto offer = [&listed, &best](E_FriendStatus status, FName platformTag, const FString& name){
                if(listed && (best.status == E_FriendStatus::Online || status != E_FriendStatus::Online)){
                    return;
                }
                listed = true;
                best.status = status;
                best.platformTag = platformTag;
                if(!name.IsEmpty()){
                    best.displayName = name;
                }
            };
#if AWAKEN_WITH_STEAMWORKS
            if(steamUp && !entry.Value.steamId.IsEmpty()){
                const CSteamID steamId(static_cast<uint64>(FCString::Strtoui64(*entry.Value.steamId, nullptr, 10)));
                const bool online = SteamFriends()->GetFriendPersonaState(steamId) != k_EPersonaStateOffline;
                FriendGameInfo_t game = {};
                const FString friendApp = SteamFriends()->GetFriendGamePlayed(steamId, &game) ? FString::Printf(TEXT("%u"), game.m_gameID.AppID()) : FString();
                E_FriendStatus status;
                if(UEosSessionTransport::pickFriendStatus(online, friendApp, ownSteamApp, status)){
                    offer(status, FName(TEXT("Steam")), transportUtf8OrEmpty(SteamFriends()->GetFriendPersonaName(steamId)));
                }
            }
#endif
            bool online = false;
            FString friendProduct;
            if(localEpic != nullptr && readPresence(localEpic, entry.Value.epicAccountId, online, friendProduct)){
                E_FriendStatus status;
                if(UEosSessionTransport::pickFriendStatus(online, friendProduct, ownEpicProduct, status)){
                    offer(status, FName(TEXT("Epic")), FString());
                }
            }
            if(!listed){
                continue;   // offline, or not known yet: not listed (fails closed)
            }
            if(best.displayName.IsEmpty()){
                best.displayName = eosDisplayName(entry.Key);
            }
            if(best.displayName.IsEmpty()){
                best.displayName = entry.Key.Left(8);   // never empty in the row; the full id is the peerId
            }
            out.Add(best);
        }
        out.Sort([](const FS_FriendEntry& first, const FS_FriendEntry& second){
            if(first.status != second.status){
                return first.status == E_FriendStatus::Online;   // invitable friends first
            }
            return first.displayName < second.displayName;   // FString comparison ignores case
        });
    }
};

#else   // no EOS SDK in this build: the state type exists only so the UObject compiles, and is never made
struct FEosSessionTransportState{
};
#endif

// ============================================================================
// UEosSessionTransport
// ============================================================================

bool UEosSessionTransport::isEosReady(){
#if AWAKEN_WITH_EOS
    // The editor runs an EOS platform with nobody signed in: that is not ready. The subsystem chooses again while Idle, so a later sign-in is picked up.
    return AwakenEosAuth::isAvailable() && AwakenEosAuth::getLocalUserHandle() != nullptr;
#else
    return false;
#endif
}

FEosSessionTransportState* UEosSessionTransport::getState(){
#if AWAKEN_WITH_EOS
    if(!state.IsValid()){
        state = MakeShared<FEosSessionTransportState>();
        state->owner = this;
    }
    return state->start() ? state.Get() : nullptr;
#else
    return nullptr;
#endif
}

void UEosSessionTransport::PostInitProperties(){
    Super::PostInitProperties();
    if(!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)){
        // Next tick: the subsystem binds onLinkOpened right after it creates the transport.
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float deltaTime){
            return checkCommandLineLink(deltaTime);
        }), 0.0f);
    }
}

bool UEosSessionTransport::checkCommandLineLink(float deltaTime){
    static bool consumed = false;   // once per process: a second transport (after a reselect) must not join again
    if(consumed){
        return false;
    }
    consumed = true;
    const TCHAR* cursor = FCommandLine::Get();
    FString token;
    while(FParse::Token(cursor, token, false)){
        if(!token.StartsWith(TEXT("awaken://"), ESearchCase::IgnoreCase)){
            continue;
        }
        FString linkRoom;
        FString linkSecret;
        if(FSessionRules::parseInviteLink(token, linkRoom, linkSecret)){
            UE_LOG(LogAwakenEosTransport, Log, TEXT("The game was started by an invitation link to room %s."), *linkRoom);
            onLinkOpened.Broadcast(linkRoom, linkSecret);   // the subsystem queues it until the main menu (Step 22)
        }else{
            UE_LOG(LogAwakenEosTransport, Warning, TEXT("An awaken:// argument on the command line is not a valid invitation link."));
        }
        break;
    }
    return false;
}

void UEosSessionTransport::BeginDestroy(){
#if AWAKEN_WITH_EOS
    if(state.IsValid()){
        state->stop();
        state.Reset();
    }
#endif
    Super::BeginDestroy();
}

void UEosSessionTransport::createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->createRoom(info, MoveTemp(onDone));
        return;
    }
#endif
    Super::createRoom(info, MoveTemp(onDone));
}

void UEosSessionTransport::updateRoom(const FS_RoomInfo& info){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->updateRoom(info);
    }
#endif
}

void UEosSessionTransport::closeRoom(const FGameplayTag& reason){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->closeRoom(reason);
    }
#endif
}

void UEosSessionTransport::kickFromRoom(const FString& peerId, const FGameplayTag& reason){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->kickFromRoom(peerId, reason);
    }
#endif
}

bool UEosSessionTransport::isFriendOfHost(const FString& peerId) const{
#if AWAKEN_WITH_EOS
    return state.IsValid() && state->friendIds.Contains(peerId.ToLower());   // cached and instant; unknown is not a friend
#else
    return Super::isFriendOfHost(peerId);
#endif
}

bool UEosSessionTransport::pickFriendStatus(bool online, const FString& friendProduct, const FString& ownProduct, E_FriendStatus& outStatus){
    if(!online){
        return false;
    }
    const bool elsewhere = !friendProduct.IsEmpty() && !ownProduct.IsEmpty() && !friendProduct.Equals(ownProduct, ESearchCase::IgnoreCase);
    outStatus = elsewhere ? E_FriendStatus::InAnotherGame : E_FriendStatus::Online;
    return true;
}

void UEosSessionTransport::getOnlineFriends(TArray<FS_FriendEntry>& out) const{
    out.Reset();
#if AWAKEN_WITH_EOS
    if(!state.IsValid() || !state->platformAlive() || state->localUser == nullptr){
        return;   // no EOS player: nobody listed (fails closed, like the base)
    }
    state->refreshFriends([](){});   // rate-limited by friendListRefreshSeconds; a newer list shows on a later call
    state->listOnlineFriends(out);
#endif
}

void UEosSessionTransport::getRoomMembers(TArray<FS_PlayerSlot>& result) const{
    result.Reset();
#if AWAKEN_WITH_EOS
    if(!state.IsValid()){
        return;
    }
    for(const TPair<FString, FString>& member : state->members){
        FS_PlayerSlot slot;
        slot.identityId = member.Key;
        slot.displayName = member.Value;
        result.Add(slot);
    }
#endif
}

void UEosSessionTransport::signalStart(const FString& connectAddress){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->signalStart(connectAddress);
    }
#endif
}

void UEosSessionTransport::sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict){
#if AWAKEN_WITH_EOS
    const FString remote = FSessionWire::remoteIdFromSourceKey(sourceKey);
    FEosSessionTransportState* eos = getState();
    if(eos != nullptr && !remote.IsEmpty()){
        eos->sendMessage(remote, E_SessionWireKind::Verdict, FSessionWire::verdictToPayload(verdict));   // to the connection that claimed (G16)
    }
#endif
}

FString UEosSessionTransport::getVerifiedRemoteId(const FString& sourceKey) const{
#if AWAKEN_WITH_EOS
    return FSessionWire::remoteIdFromSourceKey(sourceKey);   // the P2P sender: EOS authenticated it, whatever the claim says
#else
    return Super::getVerifiedRemoteId(sourceKey);
#endif
}

void UEosSessionTransport::sendInvite(const FString& peerId){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->sendInvite(peerId);
    }
#endif
}

FString UEosSessionTransport::getHostConnectAddress() const{
#if AWAKEN_WITH_EOS
    const EOS_ProductUserId user = AwakenEosAuth::getLocalUserHandle();
    if(user != nullptr){
        return FString::Printf(TEXT("%s%s%s"), EOS_CONNECTION_URL_PREFIX, EOS_URL_SEPARATOR, *LexToString(user));   // EOS:<ProductUserId>, what NetDriverEOS connects to
    }
#endif
    return Super::getHostConnectAddress();
}

void UEosSessionTransport::findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->findRooms(MoveTemp(onDone));
        return;
    }
#endif
    Super::findRooms(MoveTemp(onDone));
}

void UEosSessionTransport::joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->joinRoom(roomId, MoveTemp(onDone));
        return;
    }
#endif
    Super::joinRoom(roomId, MoveTemp(onDone));
}

void UEosSessionTransport::leaveRoom(){
#if AWAKEN_WITH_EOS
    if(state.IsValid()){
        state->leaveRoom();
    }
#endif
}

void UEosSessionTransport::sendClaim(const FS_JoinClaim& claim){
#if AWAKEN_WITH_EOS
    if(FEosSessionTransportState* eos = getState()){
        eos->sendClaim(claim);
    }
#endif
}
