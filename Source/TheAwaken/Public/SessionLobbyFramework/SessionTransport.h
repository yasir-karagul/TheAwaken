#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionLobbyFramework/04Delegates/D_SessionLobbyFramework.h"
#include "SessionTransport.generated.h"

/** How host and guest talk before the engine connects (Step 6). The base class fails closed, like UPlatformAuthProvider:
 *  every function answers failure at once. Nothing else in B20 touches a platform SDK. */
UCLASS(Abstract)
class THEAWAKEN_API USessionTransport : public UObject{
    GENERATED_BODY()

public:
    // ---- host ----
    virtual void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone);
    virtual void updateRoom(const FS_RoomInfo& info);
    virtual void closeRoom(const FGameplayTag& reason);   // members get onRoomEnded with this reason
    virtual void kickFromRoom(const FString& peerId, const FGameplayTag& reason);
    virtual bool isFriendOfHost(const FString& peerId) const;
    virtual void getRoomMembers(TArray<FS_PlayerSlot>& members) const;
    virtual void signalStart(const FString& connectAddress);
    virtual void sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict);   // to the connection that claimed, not to the id it claimed (G16)
    /** The id the platform itself vouches for on this connection. Empty when the transport cannot say (Null). EOS: the remote product user id. */
    virtual FString getVerifiedRemoteId(const FString& sourceKey) const;
    virtual void sendInvite(const FString& peerId);
    /** Step 20b (tablet). Host. The friends that are online now, from both platform lists. Fills out; an empty array when it cannot say. */
    virtual void getOnlineFriends(TArray<FS_FriendEntry>& out) const;
    virtual FString getHostConnectAddress() const;

    // ---- guest ----
    virtual void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone);
    virtual void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone);
    virtual void leaveRoom();
    virtual void sendClaim(const FS_JoinClaim& claim);

    // Every callback below is raised on the game thread (check IsInGameThread in the EOS version).
    FD_SessionClaimReceived onClaimReceived;       // host
    FD_SessionRoomMember onRoomMemberJoined;       // host
    FD_SessionRoomMember onRoomMemberLeft;         // host
    FD_SessionVerdictReceived onVerdictReceived;   // guest
    FD_SessionStartSignal onStartSignal;           // guest
    FD_SessionRoomEnded onRoomEnded;               // guest: kicked from the room, or the room closed
    FD_SessionLinkOpened onLinkOpened;             // this machine: the game was started by an invitation link
};
