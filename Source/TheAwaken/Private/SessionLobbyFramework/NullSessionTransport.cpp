#include "SessionLobbyFramework/NullSessionTransport.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Guid.h"

// Doc B22: a console variable for the address the Null host answers with. Default is the local machine.
static TAutoConsoleVariable<FString> cvarDevAddress(
    TEXT("Awaken.Session.DevAddress"),
    TEXT("127.0.0.1"),
    TEXT("What the Null session transport returns as the host connect address."),
    ECVF_Default);

TMap<FString, TWeakObjectPtr<UNullSessionTransport>>& UNullSessionTransport::hostsByRoom(){
    static TMap<FString, TWeakObjectPtr<UNullSessionTransport>> map;
    return map;
}

TMap<FString, TWeakObjectPtr<UNullSessionTransport>>& UNullSessionTransport::guestsBySource(){
    static TMap<FString, TWeakObjectPtr<UNullSessionTransport>> map;
    return map;
}

void UNullSessionTransport::createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone){
    roomInfo = info;
    roomInfo.roomId = TEXT("null-") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    hostsByRoom().Add(roomInfo.roomId, this);
    onDone(true, roomInfo.roomId);   // the Null transport answers at once
}

void UNullSessionTransport::updateRoom(const FS_RoomInfo& info){
    const FString keepId = roomInfo.roomId;
    roomInfo = info;
    roomInfo.roomId = keepId;
}

void UNullSessionTransport::closeRoom(const FGameplayTag& reason){
    // Copy the keys first: a guest's callback may call leaveRoom, which edits members.
    TArray<FString> sources;
    members.GenerateKeyArray(sources);
    members.Reset();
    for(const FString& source : sources){
        UNullSessionTransport* guest = guestsBySource().FindRef(source).Get();
        if(guest != nullptr){
            guest->joinedRoomId.Reset();
            guest->onRoomEnded.Broadcast(reason);
        }
    }
    hostsByRoom().Remove(roomInfo.roomId);
}

void UNullSessionTransport::kickFromRoom(const FString& peerId, const FGameplayTag& reason){
    if(members.Remove(peerId) == 0){
        return;
    }
    UNullSessionTransport* guest = guestsBySource().FindRef(peerId).Get();
    if(guest != nullptr){
        guest->joinedRoomId.Reset();
        guest->onRoomEnded.Broadcast(reason);
    }
}

bool UNullSessionTransport::isFriendOfHost(const FString& peerId) const{
    return devFriendIds.Contains(peerId);
}

void UNullSessionTransport::getRoomMembers(TArray<FS_PlayerSlot>& result) const{
    result.Reset();
    for(const TPair<FString, FString>& member : members){
        FS_PlayerSlot slot;
        slot.identityId = member.Key;
        slot.displayName = member.Value;
        result.Add(slot);
    }
}

void UNullSessionTransport::signalStart(const FString& connectAddress){
    TArray<FString> sources;
    members.GenerateKeyArray(sources);
    for(const FString& source : sources){
        UNullSessionTransport* guest = guestsBySource().FindRef(source).Get();
        if(guest != nullptr){
            guest->onStartSignal.Broadcast(connectAddress);
        }
    }
}

void UNullSessionTransport::sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict){
    UNullSessionTransport* guest = guestsBySource().FindRef(sourceKey).Get();
    if(guest != nullptr){
        guest->onVerdictReceived.Broadcast(verdict);
    }
}

void UNullSessionTransport::sendInvite(const FString& peerId){
    UE_LOG(LogTemp, Log, TEXT("NullSessionTransport: invite to %s (nothing is sent)"), *peerId);
}

void UNullSessionTransport::getOnlineFriends(TArray<FS_FriendEntry>& out) const{
    out.Reset();
    TArray<FString> ids = devFriendIds.Array();
    ids.Sort();   // a TSet has no order; the UI list should not jump around
    for(const FString& id : ids){
        FS_FriendEntry entry;
        entry.peerId = id;
        entry.displayName = id;   // the Null transport has no names: the id is the name
        entry.status = E_FriendStatus::Online;
        out.Add(entry);
    }
}

FString UNullSessionTransport::getHostConnectAddress() const{
    return cvarDevAddress.GetValueOnGameThread();
}

void UNullSessionTransport::findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
    TArray<FS_RoomInfo> rooms;
    for(const TPair<FString, TWeakObjectPtr<UNullSessionTransport>>& entry : hostsByRoom()){
        const UNullSessionTransport* host = entry.Value.Get();
        if(host != nullptr && host->roomInfo.visibility != E_SessionVisibility::Hidden){   // Hidden rooms never appear
            rooms.Add(host->roomInfo);
        }
    }
    onDone(rooms);
}

void UNullSessionTransport::joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone){
    UNullSessionTransport* host = hostsByRoom().FindRef(roomId).Get();
    if(host == nullptr){
        onDone(false, T_Session_FailReason_PlatformError.GetTag());
        return;
    }
    if(host->members.Num() + 1 >= host->roomInfo.maxPlayers){   // the host is a member of a real room: a full room fails the join
        onDone(false, FGameplayTag::RequestGameplayTag(TEXT("Session.JoinFailReason.SessionFull"), false));
        return;
    }
    joinedRoomId = roomId;
    guestsBySource().Add(GetName(), this);
    host->members.Add(GetName(), FString());
    host->onRoomMemberJoined.Broadcast(GetName(), FString());
    onDone(true, FGameplayTag());
}

void UNullSessionTransport::leaveRoom(){
    if(joinedRoomId.IsEmpty()){
        return;
    }
    UNullSessionTransport* host = hostsByRoom().FindRef(joinedRoomId).Get();
    joinedRoomId.Reset();
    if(host != nullptr && host->members.Remove(GetName()) > 0){
        host->onRoomMemberLeft.Broadcast(GetName(), FString());
    }
}

void UNullSessionTransport::sendClaim(const FS_JoinClaim& claim){
    UNullSessionTransport* host = hostsByRoom().FindRef(joinedRoomId).Get();
    if(host != nullptr){
        guestsBySource().Add(GetName(), this);
        host->onClaimReceived.Broadcast(GetName(), claim);   // the source key is this transport's name
    }
}

void UNullSessionTransport::BeginDestroy(){
    for(auto it = hostsByRoom().CreateIterator(); it; ++it){
        if(!it.Value().IsValid() || it.Value().Get() == this){
            it.RemoveCurrent();
        }
    }
    for(auto it = guestsBySource().CreateIterator(); it; ++it){
        if(!it.Value().IsValid() || it.Value().Get() == this){
            it.RemoveCurrent();
        }
    }
    Super::BeginDestroy();
}

void UNullSessionTransport::addDevFriend(const FString& peerId){
    devFriendIds.Add(peerId);
}
