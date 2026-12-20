#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "SessionHandshakeFramework/03Interfaces/BPI_JoinGateSource.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSession, Log, All);   // Doc B22 3.9

// Declared here, not in 04Delegates: UHT reads only headers with UCLASS or USTRUCT (same note as USaveSubsystem).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_SessionResultEvent, FS_SessionResult, result);

class USessionTransport;
class USessionHandshakeSubsystem;
class UGameFlowSubsystem;
class USaveSubsystem;
class ULoadingScreenSubsystem;
class USessionRelayComponent;
class USessionHeldLifeBook;
class UNetDriver;
class APlayerController;
class APawn;
struct FS_GameFlowEmptyMessage;
struct FS_PeerJoinAcceptedMessage;
struct FS_PeerJoinRejectedMessage;
struct FS_PlayerIdentityReplicatedMessage;
struct FS_LoadingMessage;

/** Chat rate limit, one per identity (Step 17). */
struct FS_ChatBucket{
    double tokens = 0.0;
    double lastSeconds = 0.0;
};

/** Host side of a handover in progress (Step 18). Runtime only. */
struct FS_HandoverRun{
    E_HandoverPhase state = E_HandoverPhase::None;
    TWeakObjectPtr<APlayerController> target;
    FString targetId;
    FString tempFolder;
    FS_HandoverManifest manifest;
    int32 fileIndex = 0;
    int32 offset = 0;
    double lastSentSeconds = 0.0;
    FTSTicker::FDelegateHandle confirmTimer;
    FTSTicker::FDelegateHandle watchTimer;
};

/** Target side of a handover in progress (Step 18). Runtime only. */
struct FS_HandoverReceive{
    bool active = false;
    FS_HandoverManifest manifest;
    FString folder;
    int32 fileIndex = 0;
    int32 expectedOffset = 0;
};

UCLASS()
class THEAWAKEN_API USessionSubsystem : public UGameInstanceSubsystem, public IBPI_JoinGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static USessionSubsystem* get(const UObject* worldContext);

    /** Raised when createServer finishes, for the lobby screen. */
    UPROPERTY(BlueprintAssignable, Category = "Session") FD_SessionResultEvent onServerCreated;
    /** Raised on the host when a handover ends without a result for the old session: HandoverDeclined, HandoverFailed, HandoverNoRoom (PROPOSED: the spec gives the host a message, not a channel). */
    UPROPERTY(BlueprintAssignable, Category = "Session") FD_SessionResultEvent onHandoverResult;

    // ---- Host commands (B20 4). A refusal carries a Session.FailReason.* tag. ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult createServer(const FS_SessionSettings& requested, const FString& passwordText, bool clearSavedPassword);
    /** The spec says StartServer(). B06 needs to know new world or continue, so the two inputs are added. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult startServer(bool isNewWorld, const FS_NewGameSettings& newGameSettings);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult setVisibility(E_SessionVisibility visibility);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult removePlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult banPlayer(const FString& identityId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult unbanPlayer(const FString& identityId);
    /** Step 20b (tablet, PROPOSED). Host. A new secret: every link given out before stops working. Players already in the server stay. Read the new link with getInviteLink(). */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult resetInviteLink();
    /** Step 20b (tablet, PROPOSED). Host. The online friends, with isInServer set for those already seated. Empty for a guest. */
    UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_FriendEntry> getInvitableFriends() const;
    /** Step 20b (tablet, PROPOSED). Host. Sends a platform invitation to a friend the transport listed. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult inviteFriend(const FString& peerId);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult requestHostHandover(const FString& identityId);
    /** The host may cancel while it waits for the answer or during the copy. The old session is untouched. */
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult cancelHandover();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult endSession(FGameplayTag reason);

    // ---- Guest commands ----
    void findOpenSessions(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone);   // C++ only: the callback is a TFunction
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinSession(const FS_RoomInfo& room, const FString& password);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult joinByLink(const FString& link);
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult respondToHandover(bool accept);

    // ---- Both ----
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSession();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult leaveSessionAnyway();
    UFUNCTION(BlueprintCallable, Category = "Session") FS_SessionResult sendChat(const FString& text);

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionPhase getPhase() const;
    UFUNCTION(BlueprintPure, Category = "Session") E_SessionRole getRole() const;
    UFUNCTION(BlueprintPure, Category = "Session") bool isHost() const;
    /** True in any co-op session on this machine. Replaces the NM_Standalone test of LocalUIManager::updatePause (Step 20). */
    UFUNCTION(BlueprintPure, Category = "Session") bool isCoopSession() const;
    UFUNCTION(BlueprintPure, Category = "Session") FS_SessionSettings getSettings() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getInviteLink() const;
    UFUNCTION(BlueprintPure, Category = "Session") TArray<FString> getBannedIds() const;
    /** Host: the lobby members before the start, the slots after. Guest: the connected PlayerStates. */
    UFUNCTION(BlueprintCallable, Category = "Session") TArray<FS_PlayerSlot> getConnectedPlayers() const;
    UFUNCTION(BlueprintPure, Category = "Session") FString getDisplayLabel(const APlayerState* playerState) const;
    /** Guest: the host has not started yet and this machine waits in the room (Step 12). */
    UFUNCTION(BlueprintPure, Category = "Session") bool isWaitingForStart() const;
    /** The join-failed screen reads it for SessionFull when an away character is kept (B20 3.5). */
    UFUNCTION(BlueprintPure, Category = "Session") FString getLastKeptUntilText() const;
    /** The main menu reads the last end reason once after the level change, then clears it (Step 16). */
    UFUNCTION(BlueprintPure, Category = "Session") FGameplayTag getLastEndReason() const;
    UFUNCTION(BlueprintCallable, Category = "Session") void clearLastEndReason();
    /** The new host's main menu reads this after a handover (Step 18.3, row 10). */
    UFUNCTION(BlueprintPure, Category = "Session") FS_PendingHandover getPendingHandover() const;
    UFUNCTION(BlueprintCallable, Category = "Session") void clearPendingHandover();

    // ---- IBPI_JoinGateSource (Step 8) ----
    virtual FGameplayTag evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const override;

    // ---- Called by the GameMode, the relay, the PlayerState and the save participant (Steps 8 to 19). Not Blueprint. ----
    FGameplayTag evaluateEngineDoor(const FString& peerId) const;
    void handlePlayerLoggedIn(APlayerController* controller);
    /** Step 13. Called by PawnLeavingGame and by Logout. True when the session owns this leave (it ran now or earlier), false when it is not ours. Safe to call twice. */
    bool handleLeaving(APlayerController* controller);
    /** The one way the host drops a connection (Step 13). Runs the leave, then closes the connection with the reason as the kick text (G8). */
    void kickPlayer(APlayerController* controller, E_LeaveCause cause, const FGameplayTag& reason);
    void noteLeaveAnnounced(const APlayerController* controller);
    void handleKickedByHost(const FGameplayTag& reason);
    void handleChatRequest(APlayerController* sender, const FString& text);   // Step 17, called by the relay
    void raiseChat(const FString& senderName, const FString& text);
    void notifyRestoreFinished();                                             // Step 12, called by the relay
    void notifyPlayerStateEnded(const APlayerState* playerState);             // Step 10, called by AAwakenPlayerState::EndPlay
    /** Step 10, client side. Raises Session.PlayerJoined once per identity. USessionSubsystem calls it itself from the Session.PlayerIdentity.Replicated listener. */
    void notifyPlayerIdentityReplicated(const APlayerState* playerState);
    FS_SessionSaveRecord getSaveRecord() const;
    void applyRestoredRecord(const FS_SessionSaveRecord& record);
    /** Step 19. B06 calls it right after startAgain() succeeds on the host: the Away slots go, connected players stay seated. */
    void handleStartAgain();
    /** K34 (B02 CP9.6). The GameMode calls it after B06's player restore succeeded (P6). A player who returns inside the hold gets the life
     *  state they left in (still Downed with the same bleed-out end, still Restrained, the respawn under way), or the outcome of their kept
     *  pawn while they were away (bled out: the bag drops at the death spot and the respawn runs; revived: DownedRevivePercent). */
    void applyHeldLifeState(APlayerController* controller);
    /** K34: B20's held life states, also B02's IBPI_AwayDeathResolver. Tests read it. */
    USessionHeldLifeBook* getHeldLifeBook() const { return heldLifeBook; }

    // ---- Handover, relay side (Step 18) ----
    void handleHandoverResponse(APlayerController* sender, bool accept);
    void handleHandoverReady(APlayerController* sender, bool hasRoom);
    void handleHandoverAck(APlayerController* sender, int32 fileIndex, int32 nextOffset);
    void handleHandoverDone(APlayerController* sender, bool verified);
    void handleHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName);
    void handleHandoverOffer(const FS_HandoverManifest& manifest);
    void handleHandoverChunk(int32 fileIndex, int32 offset, const TArray<uint8>& bytes);

    /** Reads the identity of a PlayerState (B05). Public because the dev console commands use it. */
    FS_PlayerIdentity getIdentityOf(const APlayerState* playerState) const;

    /** Awaken.Session.Dump. Never prints secrets. */
    void dumpState() const;

#if !UE_BUILD_SHIPPING
    /** Awaken.Session.DevHost: role Host, phase Running, the Null transport and the host's own slot (Step 21). */
    void devForceHost();
    void devAddFriend(const FString& peerId);
#endif

private:
    // accessors
    USessionHandshakeSubsystem* getHandshake() const;
    UGameFlowSubsystem* getGameFlow() const;
    ULoadingScreenSubsystem* getLoading() const;
    USaveSubsystem* getSave() const;
    UGameplayMessageSubsystem* getMessages() const;
    USessionRelayComponent* getRelayOf(const APlayerController* controller) const;
    USessionRelayComponent* getLocalRelay() const;
    APlayerController* getLocalController() const;

    void createTransport();
    void bindTransport();
    /** Step 22. While Idle: chooses the transport again (EOS may have started after Initialize) and swaps it when the choice changed. */
    void refreshTransportChoice();
    /** Step 22. A platform invitation (EOS overlay) carries no B20 secret: join by room id; the host's door still asks for a password. */
    FS_SessionResult joinByPlatformInvite(const FString& targetRoomId);
    FS_RoomInfo makeRoomInfo() const;
    void refreshRoom();
    void resetAll();
    void abandonGuestJoin();
    void onReadyForGameplay(FGameplayTag channel, const FS_GameFlowEmptyMessage& message);
    void onPreExit();

    // transport events
    void onRoomMemberJoined(const FString& peerId, const FString& displayName);
    void onRoomMemberLeft(const FString& peerId, const FString& displayName);
    void onRoomEnded(const FGameplayTag& reason);
    void onVerdictReceived(const FS_JoinVerdictPacket& verdict);
    void onStartSignal(const FString& connectAddress);
    void onLinkOpened(const FString& linkRoomId, const FString& linkSecret);
    bool onPendingLinkTick(float deltaTime);

    // door (Step 9)
    void handleClaim(const FString& sourceKey, const FS_JoinClaim& claim);
    bool beginAdmission(const FString& sourceKey, const FString& peerId);
    void endAdmission(const FString& peerId);
    bool onAdmissionExpired(float deltaTime, FString peerId);
    int32 countSeats(const FString& exceptId) const;
    void refuse(const FString& sourceKey, const FString& peerId, const FGameplayTag& reason);
    void refuseFull(const FString& sourceKey, const FString& peerId);
    bool isLockedOut(const FString& sourceKey);
    void noteWrongPassword(const FString& sourceKey);
    void onHandshakeAccepted(FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message);
    void onHandshakeRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message);
    void onIdentityReplicated(FGameplayTag channel, const FS_PlayerIdentityReplicatedMessage& message);
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);

    // identity helpers
    APlayerController* findControllerWithIdentity(const FString& id) const;
    APlayerController* findOtherControllerWithIdentity(const FString& id, const APlayerController* except) const;
    bool isKnownPlayer(const FString& id) const;
    void raisePlayerMessage(const FGameplayTag& channel, const FS_PlayerSlot& slot, E_LeaveCause cause, APlayerState* playerState, const FGameplayTag& detail = FGameplayTag());
    void raiseLocalRefusal(const FGameplayTag& reason);
    void raiseEndMessages(const FGameplayTag& reason);
    bool takeChatToken(const FString& identityId);
    FS_SessionResult removeInternal(const FString& id, E_LeaveCause cause);

    // guest (Step 12)
    FS_SessionResult beginGuestJoin(const FString& targetRoomId);
    void sendClaimNow();
    void armVerdictTimeout();
    void cancelVerdictTimeout();
    bool onVerdictTimeout(float deltaTime);
    void startWorldStateWatch();
    bool tickWorldState(float deltaTime);
    bool isWorldStateReceived() const;
    bool isCarrierReady(const UObject* carrier) const;

    // reconnect (Step 15)
    void onNetworkFailure(UWorld* world, UNetDriver* driver, ENetworkFailure::Type failureType, const FString& errorString);
    void beginReconnect();
    void scheduleReconnectTry();
    bool onReconnectTimer(float deltaTime);
    void onReconnectTryFailed(const FGameplayTag& reason);
    void cancelReconnect();
    bool isReconnecting() const;
    void finishAsGuest(const FGameplayTag& reason);

    // leaving (Step 13)
    bool runLeave(APlayerController* controller, const E_LeaveCause* forcedCause, const FGameplayTag& detail);
    void noteKeptPawn(const FString& id, APawn* pawn, bool isDowned);
    void removeKeptPawn(const FString& id);
    void armHoldTimer(const FString& id);
    void disarmHoldTimer(const FString& id);
    bool onHoldExpired(float deltaTime, FString id);
    bool onPawnGraceExpired(float deltaTime, FString id);

    // handover (Step 18)
    bool onHandoverConfirmTimeout(float deltaTime);
    bool onHandoverWatch(float deltaTime);
    void sendNextHandoverChunk();
    void failHandover(const FGameplayTag& reason);
    void resetHandover();
    void resetHandoverReceive();
    void finishHandoverReceive();

    UPROPERTY(Transient) TObjectPtr<USessionTransport> transport;
    UPROPERTY(Transient) TObjectPtr<USessionHeldLifeBook> heldLifeBook;   // K34: held life states and the away outcomes, by identity

    E_SessionPhase phase = E_SessionPhase::Idle;
    E_SessionRole role = E_SessionRole::None;
    FS_SessionSettings settings;
    FS_SessionSecrets secrets;                  // host only (G1)
    FString roomId;
    bool lobbyPasswordWasSet = false;           // a password typed in the lobby beats the saved one (Step 8)

    TMap<FString, FS_PlayerSlot> slots;         // host only, by identity id
    TSet<FString> bannedIds;                    // host only: the runtime truth, saved by Step 8
    TSet<FString> lobbyBans;                    // bans made before the world exists, merged at restore step 2b
    TMap<FString, FString> admissionSources;    // peerId to source key, while the admission window runs
    TMap<FString, FTSTicker::FDelegateHandle> admissionTimers;
    TMap<FString, int32> attemptsBySource;

    TSet<TWeakObjectPtr<const APlayerController>> announcedLeaves;   // a guest pressed Exit Server (noteLeaveAnnounced)
    TSet<TWeakObjectPtr<const APlayerController>> leavesDone;        // runLeave already ran for this controller
    TMap<FString, TWeakObjectPtr<APawn>> keptPawns;                  // identity to the frozen pawn
    TMap<FString, FTSTicker::FDelegateHandle> pawnTimers;            // dropGraceSeconds
    TMap<FString, FTSTicker::FDelegateHandle> holdTimers;            // awayHoldSeconds
    bool leaveAnywayConfirmed = false;                               // one use (Step 16)
    TMap<FString, FS_ChatBucket> chatBuckets;                        // Step 17
    TMap<FString, int32> wrongPasswordsBySource;                     // G15
    TMap<FString, double> lockedUntilBySource;                       // G15, real time

    // guest
    bool awaitingVerdict = false;                                    // a claim was sent and no verdict came yet (G16)
    bool waitingForStart = false;
    bool reconnecting = false;
    bool endHandled = false;                                         // an explicit end already arrived through the kick text
    int32 reconnectAttempt = 0;
    FString joinPassword;
    FString joinInviteSecret;
    E_JoinRoute joinRoute = E_JoinRoute::List;
    TSet<FString> announcedJoins;                                    // client side: identities already announced as joined
    FTSTicker::FDelegateHandle reconnectTimer;
    FTSTicker::FDelegateHandle verdictTimer;
    FTSTicker::FDelegateHandle worldStateTicker;

    // survive resetAll: the screens read them after the session is gone
    FString lastKeptUntilText;
    FGameplayTag lastEndReason;
    FS_PendingHandover pendingHandover;

    // invitation link that arrived before the main menu was ready (Step 22)
    FString pendingLinkRoom;
    FString pendingLinkSecret;
    FTSTicker::FDelegateHandle pendingLinkTimer;

    // handover
    FS_HandoverRun handover;
    FS_HandoverReceive handoverReceive;

    mutable TSet<FName> warnedCarriers;

    FGameplayMessageListenerHandle readyHandle;
    FGameplayMessageListenerHandle acceptedHandle;
    FGameplayMessageListenerHandle rejectedHandle;
    FGameplayMessageListenerHandle identityHandle;
    FGameplayMessageListenerHandle loadingFinishedHandle;
    FDelegateHandle networkFailureHandle;
    FDelegateHandle preExitHandle;
};
