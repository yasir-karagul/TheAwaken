#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/SessionTransport.h"
#include "NullSessionTransport.generated.h"

/** In-process transport for tests and PIE (Step 6). Two game instances in one process talk through static maps.
 *  The source key of a guest is the name of its transport object, never the id it claims (G16). */
UCLASS()
class THEAWAKEN_API UNullSessionTransport : public USessionTransport{
    GENERATED_BODY()

public:
    virtual void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone) override;
    virtual void updateRoom(const FS_RoomInfo& info) override;
    virtual void closeRoom(const FGameplayTag& reason) override;
    virtual void kickFromRoom(const FString& peerId, const FGameplayTag& reason) override;
    virtual bool isFriendOfHost(const FString& peerId) const override;
    virtual void getRoomMembers(TArray<FS_PlayerSlot>& members) const override;
    virtual void signalStart(const FString& connectAddress) override;
    virtual void sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict) override;
    virtual void sendInvite(const FString& peerId) override;
    virtual void getOnlineFriends(TArray<FS_FriendEntry>& out) const override;
    virtual FString getHostConnectAddress() const override;

    virtual void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone) override;
    virtual void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone) override;
    virtual void leaveRoom() override;
    virtual void sendClaim(const FS_JoinClaim& claim) override;

    virtual void BeginDestroy() override;

    /** Fills the friend set used by Locked-server tests (console command Awaken.Session.DevFriend). */
    void addDevFriend(const FString& peerId);

private:
    static TMap<FString, TWeakObjectPtr<UNullSessionTransport>>& hostsByRoom();
    static TMap<FString, TWeakObjectPtr<UNullSessionTransport>>& guestsBySource();

    FS_RoomInfo roomInfo;
    FString joinedRoomId;                  // guest side
    TMap<FString, FString> members;        // host side: source key to display name
    TSet<FString> devFriendIds;
};
