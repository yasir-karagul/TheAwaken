#pragma once
#include "CoreMinimal.h"
#include "SessionLobbyFramework/SessionTransport.h"
#include "EosSessionTransport.generated.h"

struct FEosSessionTransportState;

/** Step 22. USessionTransport over EOS: one EOS lobby per server (create, find, join, leave, kick, invite) and B20's own P2P
 *  socket for the claim, the verdict, the start signal and the room-ended reason (conflict 4). It runs on the EOS platform and the
 *  EOS Connect player that OnlineSubsystemEOS created for K11 (AwakenEosAuth): no second platform, no second login.
 *
 *  Visibility (B20 3.2, acceptance 5): Open and Locked lobbies are advertised, Hidden ones are invite only and joined by id (the
 *  link). A Locked lobby is listed only to a friend of its host, and the host's door refuses a non-friend (NotFriend).
 *
 *  Without the EOS SDK (EOSShared off) or without a signed-in EOS player, every function fails closed like the base class.
 *  Callbacks are raised on the game thread. The log category is LogAwakenEosTransport. Needs two real PCs to test (Step 22 check). */
UCLASS()
class THEAWAKEN_API UEosSessionTransport : public USessionTransport{
    GENERATED_BODY()

public:
    // ---- host ----
    virtual void createRoom(const FS_RoomInfo& info, TFunction<void(bool ok, const FString& roomId)> onDone) override;
    virtual void updateRoom(const FS_RoomInfo& info) override;
    virtual void closeRoom(const FGameplayTag& reason) override;
    virtual void kickFromRoom(const FString& peerId, const FGameplayTag& reason) override;
    virtual bool isFriendOfHost(const FString& peerId) const override;
    virtual void getRoomMembers(TArray<FS_PlayerSlot>& members) const override;
    virtual void signalStart(const FString& connectAddress) override;
    virtual void sendVerdict(const FString& sourceKey, const FS_JoinVerdictPacket& verdict) override;
    virtual FString getVerifiedRemoteId(const FString& sourceKey) const override;
    virtual void sendInvite(const FString& peerId) override;
    /** Step 20b. The friends of isFriendOfHost's set that are online now. A Steam friend: Steam's persona state, name and game. An Epic
     *  friend: EOS presence and the EOS display name. A friend with no EOS id, or whose state is not known yet, is not listed (fails closed).
     *  Each call also asks for a newer list (rate-limited by friendListRefreshSeconds), so the next call can show more. */
    virtual void getOnlineFriends(TArray<FS_FriendEntry>& out) const override;
    virtual FString getHostConnectAddress() const override;

    /** Step 20b rule, pure (tested without the SDK). False when the friend is offline: not listed. A friend playing another product is
     *  InAnotherGame; one playing ours, or online in no game (launcher, Steam client), is Online. An empty ownProduct means "unknown":
     *  then nobody is marked InAnotherGame. Products are compared as text (EOS product id, or the Steam app id in decimal). */
    static bool pickFriendStatus(bool online, const FString& friendProduct, const FString& ownProduct, E_FriendStatus& outStatus);

    // ---- guest ----
    virtual void findRooms(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone) override;
    virtual void joinRoom(const FString& roomId, TFunction<void(bool ok, const FGameplayTag& failReason)> onDone) override;
    virtual void leaveRoom() override;
    virtual void sendClaim(const FS_JoinClaim& claim) override;

    virtual void PostInitProperties() override;
    virtual void BeginDestroy() override;

    /** True when this build has the EOS SDK, OnlineSubsystemEOS's platform is running and a player is signed in to EOS Connect. The subsystem chooses this transport only then. */
    static bool isEosReady();

private:
    /** Starts the EOS side on first use (the player signs in after the game instance starts). Null when EOS is not usable. */
    FEosSessionTransportState* getState();

    /** Step 22: a game started by an invitation link (awaken://join/ROOMID/SECRET on the command line) raises onLinkOpened once. */
    bool checkCommandLineLink(float deltaTime);

    TSharedPtr<FEosSessionTransportState> state;
};
