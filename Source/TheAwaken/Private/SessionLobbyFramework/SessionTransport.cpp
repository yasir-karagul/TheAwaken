#include "SessionLobbyFramework/SessionTransport.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"

// Every body fails closed (Step 6).

void USessionTransport::createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone){
    onDone(false, FString());
}

void USessionTransport::updateRoom(const FS_RoomInfo& info){
}

void USessionTransport::closeRoom(const FGameplayTag& reason){
}

void USessionTransport::kickFromRoom(const FString& peerId, const FGameplayTag& reason){
}

bool USessionTransport::isFriendOfHost(const FString& peerId) const{
    return false;
}

void USessionTransport::getRoomMembers(TArray<FS_PlayerSlot>& members) const{
    members.Reset();
}

void USessionTransport::signalStart(const FString& connectAddress){
}

void USessionTransport::sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict){
}

FString USessionTransport::getVerifiedRemoteId(const FString& sourceKey) const{
    return FString();
}

void USessionTransport::sendInvite(const FString& peerId){
}

void USessionTransport::getOnlineFriends(TArray<FS_FriendEntry>& out) const{
    out.Reset();   // fails closed: a transport that cannot list friends lists none
}

FString USessionTransport::getHostConnectAddress() const{
    return FString();
}

void USessionTransport::findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
    onDone(TArray<FS_RoomInfo>());
}

void USessionTransport::joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone){
    onDone(false, T_Session_FailReason_PlatformError.GetTag());
}

void USessionTransport::leaveRoom(){
}

void USessionTransport::sendClaim(const FS_JoinClaim& claim){
}
