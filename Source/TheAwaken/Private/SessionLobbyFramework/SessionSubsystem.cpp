#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionLobbyFramework/SessionTransport.h"
#include "SessionLobbyFramework/NullSessionTransport.h"
#include "SessionLobbyFramework/EosSessionTransport.h"
#include "SessionLobbyFramework/SessionWire.h"
#include "SessionLobbyFramework/SessionRules.h"
#include "SessionLobbyFramework/SessionRelayComponent.h"
#include "SessionLobbyFramework/SessionHeldLifeBook.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SessionLobbyFramework/AwakenSessionSettings.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "SessionLobbyFramework/03Interfaces/BPI_WorldStateCarrier.h"

#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SessionHandshakeFramework/PlatformAuthProvider.h"
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"
#include "SessionHandshakeFramework/PlayerIdentityComponent.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "GameFrameworkClassTable/TimeCarrierComponent.h"
#include "GameFrameworkClassTable/WeatherCarrierComponent.h"
#include "GameFrameworkClassTable/DifficultyCarrierComponent.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

DEFINE_LOG_CATEGORY(LogAwakenSession);

namespace{
    template<typename TMessage>
    void broadcastMessage(UGameInstance* gameInstance, const FGameplayTag& channel, const TMessage& message){
        if(gameInstance == nullptr){
            return;
        }
        if(UGameplayMessageSubsystem* messages = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            messages->BroadcastMessage(channel, message);
        }
    }

    /** Session.EndReason is the implicit parent of the six EndReason tags (Verify that RequestGameplayTag finds it). */
    bool isEndReasonTag(const FGameplayTag& tag){
        static const FGameplayTag root = FGameplayTag::RequestGameplayTag(TEXT("Session.EndReason"), false);
        return root.IsValid() && tag.MatchesTag(root);
    }

    /** A malformed manifest must not write outside the received folder (Step 18.3). */
    bool isSafeRelativePath(const FString& path){
        if(path.IsEmpty() || path.Contains(TEXT("..")) || path.Contains(TEXT(":"))){
            return false;
        }
        return !path.StartsWith(TEXT("/")) && !path.StartsWith(TEXT("\\"));
    }

    bool readFileRange(const FString& path, int64 offset, int32 count, TArray<uint8>& bytes){
        TUniquePtr<FArchive> reader(IFileManager::Get().CreateFileReader(*path));
        if(!reader){
            return false;
        }
        const int64 size = reader->TotalSize();
        if(offset < 0 || offset > size){
            return false;
        }
        const int32 toRead = static_cast<int32>(FMath::Min<int64>(count, size - offset));
        bytes.SetNumUninitialized(toRead);
        if(toRead > 0){
            reader->Seek(offset);
            reader->Serialize(bytes.GetData(), toRead);
        }
        return !reader->IsError();
    }

    bool appendFileBytes(const FString& path, const TArray<uint8>& bytes){
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(path), true);
        TUniquePtr<FArchive> writer(IFileManager::Get().CreateFileWriter(*path, FILEWRITE_Append));
        if(!writer){
            return false;
        }
        if(bytes.Num() > 0){
            writer->Serialize(const_cast<uint8*>(bytes.GetData()), bytes.Num());
        }
        writer->Close();
        return !writer->IsError();
    }
}

// ============================================================================
// Lifecycle and accessors
// ============================================================================

void USessionSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    collection.InitializeDependency<USessionHandshakeSubsystem>();
    collection.InitializeDependency<USaveSubsystem>();
    collection.InitializeDependency<UGameFlowSubsystem>();
    collection.InitializeDependency<UInventoryServices>();

    // K34: B20 answers B02's IBPI_AwayDeathResolver (replaces UStubAwayDeathResolver, whichever of the two registers first).
    heldLifeBook = NewObject<USessionHeldLifeBook>(this);
    if(UInventoryServices* registry = GetGameInstance()->GetSubsystem<UInventoryServices>()){
        registry->registerSeam(UBPI_AwayDeathResolver::StaticClass(), heldLifeBook);
    }

    createTransport();
    bindTransport();

    // getMessages() uses the game instance, not a world: a verdict can arrive in the middle of a level travel.
    if(UGameplayMessageSubsystem* messages = getMessages()){
        readyHandle = messages->RegisterListener(T_GameFlow_ReadyForGameplay.GetTag(), this, &USessionSubsystem::onReadyForGameplay);
        acceptedHandle = messages->RegisterListener(T_Session_PeerJoinAccepted.GetTag(), this, &USessionSubsystem::onHandshakeAccepted);
        rejectedHandle = messages->RegisterListener(T_Session_PeerJoinRejected.GetTag(), this, &USessionSubsystem::onHandshakeRejected);
        identityHandle = messages->RegisterListener(T_Session_PlayerIdentity_Replicated.GetTag(), this, &USessionSubsystem::onIdentityReplicated);
        loadingFinishedHandle = messages->RegisterListener(T_Loading_Finished.GetTag(), this, &USessionSubsystem::onLoadingFinished);
    }
    if(GEngine != nullptr){
        networkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &USessionSubsystem::onNetworkFailure);   // Verify the signature in 5.8
    }
    preExitHandle = FCoreDelegates::OnPreExit.AddUObject(this, &USessionSubsystem::onPreExit);
}

void USessionSubsystem::Deinitialize(){
    FCoreDelegates::OnPreExit.Remove(preExitHandle);
    if(GEngine != nullptr){
        GEngine->OnNetworkFailure().Remove(networkFailureHandle);
    }
    readyHandle.Unregister();
    acceptedHandle.Unregister();
    rejectedHandle.Unregister();
    identityHandle.Unregister();
    loadingFinishedHandle.Unregister();
    FTSTicker::GetCoreTicker().RemoveTicker(pendingLinkTimer);
    pendingLinkTimer.Reset();
    resetAll();
    if(UInventoryServices* registry = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UInventoryServices>() : nullptr){
        registry->unregisterSeam(UBPI_AwayDeathResolver::StaticClass(), heldLifeBook);
    }
    if(transport != nullptr){
        transport->onClaimReceived.RemoveAll(this);
        transport->onRoomMemberJoined.RemoveAll(this);
        transport->onRoomMemberLeft.RemoveAll(this);
        transport->onVerdictReceived.RemoveAll(this);
        transport->onStartSignal.RemoveAll(this);
        transport->onRoomEnded.RemoveAll(this);
        transport->onLinkOpened.RemoveAll(this);
    }
    Super::Deinitialize();
}

USessionSubsystem* USessionSubsystem::get(const UObject* worldContext){
    if(worldContext == nullptr || GEngine == nullptr){
        return nullptr;
    }
    const UWorld* world = GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull);
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
}

USessionHandshakeSubsystem* USessionSubsystem::getHandshake() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USessionHandshakeSubsystem>() : nullptr;
}

UGameFlowSubsystem* USessionSubsystem::getGameFlow() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UGameFlowSubsystem>() : nullptr;
}

ULoadingScreenSubsystem* USessionSubsystem::getLoading() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
}

USaveSubsystem* USessionSubsystem::getSave() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
}

UGameplayMessageSubsystem* USessionSubsystem::getMessages() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

APlayerController* USessionSubsystem::getLocalController() const{
    return GetGameInstance() != nullptr ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
}

USessionRelayComponent* USessionSubsystem::getRelayOf(const APlayerController* controller) const{
    return controller != nullptr ? controller->FindComponentByClass<USessionRelayComponent>() : nullptr;
}

USessionRelayComponent* USessionSubsystem::getLocalRelay() const{
    return getRelayOf(getLocalController());
}

void USessionSubsystem::createTransport(){
    // Step 22: EOS when it is compiled in and its platform runs, otherwise the Null transport with a clear warning.
    UClass* configuredClass = nullptr;
    const TSoftClassPtr<USessionTransport>& configured = UAwakenSessionSettings::get()->transportClass;
    if(!configured.IsNull()){
        configuredClass = configured.LoadSynchronous();
        if(configuredClass == nullptr){
            UE_LOG(LogAwakenSession, Warning, TEXT("The configured session transport %s cannot be loaded: choosing one at run time."), *configured.ToString());
        }
    }
    const bool configuredIsEos = configuredClass != nullptr && configuredClass->IsChildOf(UEosSessionTransport::StaticClass());
    FString why;
    const E_SessionTransportPick pick = FSessionWire::chooseTransport(configuredClass != nullptr, configuredIsEos, AWAKEN_WITH_EOS != 0, UEosSessionTransport::isEosReady(), why);
    UClass* transportClass = UNullSessionTransport::StaticClass();
    if(pick == E_SessionTransportPick::Configured){
        transportClass = configuredClass;
    }else if(pick == E_SessionTransportPick::Eos){
        transportClass = configuredIsEos ? configuredClass : UEosSessionTransport::StaticClass();
    }
    if(transport != nullptr && transport->GetClass() == transportClass){
        return;   // same choice: keep the transport and its room
    }
    transport = NewObject<USessionTransport>(this, transportClass);
    if(pick == E_SessionTransportPick::Null){
#if UE_BUILD_SHIPPING
        UE_LOG(LogAwakenSession, Error, TEXT("Session transport: Null, because %s. Co-op is in-process only: no other PC can find or join this game."), *why);
#else
        UE_LOG(LogAwakenSession, Warning, TEXT("Session transport: Null, because %s. Co-op is in-process only: no other PC can find or join this game."), *why);
#endif
    }else{
        UE_LOG(LogAwakenSession, Log, TEXT("Session transport: %s (%s)."), *transportClass->GetName(), *why);
    }
}

void USessionSubsystem::refreshTransportChoice(){
    if(phase != E_SessionPhase::Idle || role != E_SessionRole::None){
        return;   // never swap under a room or a join
    }
    USessionTransport* before = transport;
    createTransport();
    if(transport != before){
        if(before != nullptr){
            before->onClaimReceived.RemoveAll(this);
            before->onRoomMemberJoined.RemoveAll(this);
            before->onRoomMemberLeft.RemoveAll(this);
            before->onVerdictReceived.RemoveAll(this);
            before->onStartSignal.RemoveAll(this);
            before->onRoomEnded.RemoveAll(this);
            before->onLinkOpened.RemoveAll(this);
        }
        bindTransport();
    }
}

void USessionSubsystem::bindTransport(){
    if(transport == nullptr){
        return;
    }
    // Safe to call again: it removes before it adds.
    transport->onClaimReceived.RemoveAll(this);
    transport->onRoomMemberJoined.RemoveAll(this);
    transport->onRoomMemberLeft.RemoveAll(this);
    transport->onVerdictReceived.RemoveAll(this);
    transport->onStartSignal.RemoveAll(this);
    transport->onRoomEnded.RemoveAll(this);
    transport->onLinkOpened.RemoveAll(this);

    transport->onClaimReceived.AddUObject(this, &USessionSubsystem::handleClaim);
    transport->onRoomMemberJoined.AddUObject(this, &USessionSubsystem::onRoomMemberJoined);
    transport->onRoomMemberLeft.AddUObject(this, &USessionSubsystem::onRoomMemberLeft);
    transport->onVerdictReceived.AddUObject(this, &USessionSubsystem::onVerdictReceived);
    transport->onStartSignal.AddUObject(this, &USessionSubsystem::onStartSignal);
    transport->onRoomEnded.AddUObject(this, &USessionSubsystem::onRoomEnded);
    transport->onLinkOpened.AddUObject(this, &USessionSubsystem::onLinkOpened);
}

/** The one place that returns every field to its start value and cancels every ticker (Step 16).
 *  lastKeptUntilText, lastEndReason and pendingHandover stay on purpose: the screens read them after the session is gone. */
void USessionSubsystem::resetAll(){
    FTSTicker& ticker = FTSTicker::GetCoreTicker();
    for(TPair<FString, FTSTicker::FDelegateHandle>& entry : admissionTimers){
        ticker.RemoveTicker(entry.Value);
    }
    for(TPair<FString, FTSTicker::FDelegateHandle>& entry : pawnTimers){
        ticker.RemoveTicker(entry.Value);
    }
    for(TPair<FString, FTSTicker::FDelegateHandle>& entry : holdTimers){
        ticker.RemoveTicker(entry.Value);
    }
    ticker.RemoveTicker(reconnectTimer);
    ticker.RemoveTicker(verdictTimer);
    ticker.RemoveTicker(worldStateTicker);
    reconnectTimer.Reset();
    verdictTimer.Reset();
    worldStateTicker.Reset();

    resetHandover();
    resetHandoverReceive();

    admissionTimers.Reset();
    admissionSources.Reset();
    attemptsBySource.Reset();
    pawnTimers.Reset();
    holdTimers.Reset();
    keptPawns.Reset();
    if(heldLifeBook != nullptr){
        heldLifeBook->reset();
    }
    slots.Reset();
    bannedIds.Reset();
    lobbyBans.Reset();
    announcedLeaves.Reset();
    leavesDone.Reset();
    chatBuckets.Reset();
    wrongPasswordsBySource.Reset();
    lockedUntilBySource.Reset();
    announcedJoins.Reset();

    phase = E_SessionPhase::Idle;
    role = E_SessionRole::None;
    settings = FS_SessionSettings();
    secrets = FS_SessionSecrets();
    roomId.Reset();
    lobbyPasswordWasSet = false;
    joinPassword.Reset();
    joinInviteSecret.Reset();
    joinRoute = E_JoinRoute::List;
    awaitingVerdict = false;
    waitingForStart = false;
    reconnecting = false;
    reconnectAttempt = 0;
    leaveAnywayConfirmed = false;
    endHandled = false;
}

/** A guest whose join failed or was refused: leave the room, go offline, forget everything. */
void USessionSubsystem::abandonGuestJoin(){
    // SIM-LOAD-002: a join that fails after the cover went up used to leave the cover waiting forever. End it with B16's failure dialogue;
    // its Return to Main Menu (or Try Again) is handled by Game Flow.
    if(ULoadingScreenSubsystem* loading = getLoading()){
        if(loading->isLoading() && loading->getState().reason == T_Loading_Reason_JoinSession.GetTag()
            && loading->getState().phase != E_LoadingPhase::Failed){
            loading->failLoading(T_Loading_Reason_JoinSession.GetTag(), T_Session_EndReason_ConnectionLost.GetTag());
        }
    }
    if(transport != nullptr){
        transport->leaveRoom();
    }
    if(USessionHandshakeSubsystem* handshake = getHandshake()){
        handshake->setSessionMode(E_SessionMode::Offline, false);
    }
    resetAll();
}

void USessionSubsystem::onPreExit(){
    // Exit Game, host: best effort. Guests that never get a reason fall into Step 15 and fail after their tries with ConnectionLost.
    if(role == E_SessionRole::Host && transport != nullptr){
        transport->closeRoom(T_Session_EndReason_HostQuit.GetTag());
    }
}

// ============================================================================
// Queries
// ============================================================================

E_SessionPhase USessionSubsystem::getPhase() const{
    return phase;
}

E_SessionRole USessionSubsystem::getRole() const{
    return role;
}

bool USessionSubsystem::isHost() const{
    return role == E_SessionRole::Host;
}

bool USessionSubsystem::isCoopSession() const{
    return role != E_SessionRole::None;
}

FS_SessionSettings USessionSubsystem::getSettings() const{
    return settings;
}

bool USessionSubsystem::isWaitingForStart() const{
    return waitingForStart;
}

FString USessionSubsystem::getLastKeptUntilText() const{
    return lastKeptUntilText;
}

FGameplayTag USessionSubsystem::getLastEndReason() const{
    return lastEndReason;
}

void USessionSubsystem::clearLastEndReason(){
    lastEndReason = FGameplayTag();
}

FS_PendingHandover USessionSubsystem::getPendingHandover() const{
    return pendingHandover;
}

void USessionSubsystem::clearPendingHandover(){
    pendingHandover = FS_PendingHandover();
}

FString USessionSubsystem::getInviteLink() const{
    return roomId.IsEmpty() ? FString() : FSessionRules::buildInviteLink(roomId, secrets.inviteSecret);
}

TArray<FString> USessionSubsystem::getBannedIds() const{
    return bannedIds.Array();
}

TArray<FS_PlayerSlot> USessionSubsystem::getConnectedPlayers() const{
    TArray<FS_PlayerSlot> result;
    if(role == E_SessionRole::Host){
        if(phase == E_SessionPhase::Lobby){
            if(transport != nullptr){
                transport->getRoomMembers(result);   // the world does not exist yet: the room is the list
            }
            return result;
        }
        for(const TPair<FString, FS_PlayerSlot>& entry : slots){
            result.Add(entry.Value);
        }
        return result;
    }
    if(role == E_SessionRole::Guest && GetWorld() != nullptr){
        if(const AGameStateBase* gameState = GetWorld()->GetGameState()){
            for(const APlayerState* playerState : gameState->PlayerArray){
                if(playerState == nullptr){
                    continue;
                }
                FS_PlayerSlot slot;
                slot.identityId = USessionHandshakeSubsystem::normalizePeerId(getIdentityOf(playerState).primaryId);
                slot.displayName = playerState->GetPlayerName();
                slot.state = E_SlotState::Connected;
                slot.playerState = const_cast<APlayerState*>(playerState);
                result.Add(slot);
            }
        }
    }
    return result;
}

FString USessionSubsystem::getDisplayLabel(const APlayerState* playerState) const{
    if(playerState == nullptr){
        return FString();
    }
    const FString name = playerState->GetPlayerName();
    bool isDuplicate = false;
    if(GetWorld() != nullptr){
        if(const AGameStateBase* gameState = GetWorld()->GetGameState()){
            for(const APlayerState* other : gameState->PlayerArray){
                if(other != nullptr && other != playerState && other->GetPlayerName() == name){
                    isDuplicate = true;
                    break;
                }
            }
        }
    }
    return FSessionRules::makeDisplayLabel(name, getIdentityOf(playerState).primaryId, isDuplicate);
}

FS_PlayerIdentity USessionSubsystem::getIdentityOf(const APlayerState* playerState) const{
    if(playerState == nullptr){
        return FS_PlayerIdentity();
    }
    const UPlayerIdentityComponent* component = playerState->FindComponentByClass<UPlayerIdentityComponent>();
    return component != nullptr ? component->getIdentity() : FS_PlayerIdentity();
}

APlayerController* USessionSubsystem::findControllerWithIdentity(const FString& id) const{
    return findOtherControllerWithIdentity(id, nullptr);
}

APlayerController* USessionSubsystem::findOtherControllerWithIdentity(const FString& id, const APlayerController* except) const{
    UWorld* world = GetWorld();
    if(world == nullptr){
        return nullptr;
    }
    for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
        APlayerController* controller = it->Get();
        if(controller == nullptr || controller == except || controller->PlayerState == nullptr){
            continue;
        }
        if(USessionHandshakeSubsystem::normalizePeerId(getIdentityOf(controller->PlayerState).primaryId) == id){
            return controller;
        }
    }
    return nullptr;
}

bool USessionSubsystem::isKnownPlayer(const FString& id) const{
    if(slots.Contains(id)){
        return true;
    }
    if(phase == E_SessionPhase::Lobby && transport != nullptr){
        TArray<FS_PlayerSlot> members;
        transport->getRoomMembers(members);
        for(const FS_PlayerSlot& member : members){
            if(USessionHandshakeSubsystem::normalizePeerId(member.identityId) == id){
                return true;
            }
        }
    }
    return false;
}

FS_RoomInfo USessionSubsystem::makeRoomInfo() const{
    FS_RoomInfo info;
    info.roomId = roomId;
    info.hostDisplayName = settings.hostDisplayName;
    info.maxPlayers = settings.maxPlayers;
    info.buildNumber = settings.buildNumber;
    info.contentHash = settings.contentHash;
    info.visibility = settings.visibility;
    info.hasPassword = settings.hasPassword;
    if(phase == E_SessionPhase::Lobby){
        TArray<FS_PlayerSlot> members;
        if(transport != nullptr){
            transport->getRoomMembers(members);
        }
        info.playerCount = 1 + members.Num();   // the host plus everyone waiting in the room
    }else{
        int32 connected = 0;
        for(const TPair<FString, FS_PlayerSlot>& entry : slots){
            if(entry.Value.state != E_SlotState::Away){
                connected++;
            }
        }
        info.playerCount = connected;
    }
    return info;
}

void USessionSubsystem::refreshRoom(){
    if(role == E_SessionRole::Host && transport != nullptr && !roomId.IsEmpty()){
        transport->updateRoom(makeRoomInfo());
    }
}

// ============================================================================
// Step 7. The host's opening moves. Validate first, change state last.
// ============================================================================

FS_SessionResult USessionSubsystem::createServer(const FS_SessionSettings& requested, const FString& passwordText, bool clearSavedPassword){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError.GetTag());
    }
    if(phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    refreshTransportChoice();   // Step 22

    // The first platform call of the co-op path (B05 3.1). Offline never reaches this function.
    const FS_PlayerIdentity identity = handshake->refreshLocalIdentity();
#if UE_BUILD_SHIPPING
    if(identity.kind != E_PlayerIdKind::PlatformAccount){
        return FS_SessionResult::fail(T_Session_FailReason_NoPlatformAccount.GetTag());
    }
#endif

    FS_SessionSettings chosen = requested;
    chosen.maxPlayers = UAwakenSessionSettings::get()->maxPlayers;   // data, not what the screen sent
    chosen.buildNumber = handshake->getLocalBuildInfo().buildNumber;
    chosen.contentHash = handshake->getLocalBuildInfo().contentHash;
    chosen.hostIdentityId = identity.primaryId;
    chosen.hasPassword = !passwordText.IsEmpty();

    FS_SessionSecrets newSecrets;
    if(chosen.hasPassword){
        newSecrets.passwordSalt = FSessionRules::makeSalt();
        newSecrets.passwordHash = FSessionRules::hashPassword(newSecrets.hashVersion, newSecrets.passwordSalt, passwordText);
    }
    newSecrets.inviteSecret = FSessionRules::makeInviteSecret();   // G2: new for every session

    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    const bool passwordWasSet = chosen.hasPassword || clearSavedPassword;   // a typed password, or an explicit Remove password, beats the saved one (Step 8)
    handshake->getPlatformDisplayName(identity.primaryId, [weakThis, chosen, newSecrets, passwordWasSet](const FString& name) mutable{
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        chosen.hostDisplayName = name;   // empty is fine: the room shows a placeholder
        FS_RoomInfo info;
        info.hostDisplayName = chosen.hostDisplayName;
        info.playerCount = 1;
        info.maxPlayers = chosen.maxPlayers;
        info.buildNumber = chosen.buildNumber;
        info.contentHash = chosen.contentHash;
        info.visibility = chosen.visibility;
        info.hasPassword = chosen.hasPassword;
        self->transport->createRoom(info, [weakThis, chosen, newSecrets, passwordWasSet](bool ok, const FString& newRoomId){
            USessionSubsystem* inner = weakThis.Get();
            if(inner == nullptr){
                return;
            }
            if(!ok){
                inner->onServerCreated.Broadcast(FS_SessionResult::fail(T_Session_FailReason_PlatformError.GetTag()));
                return;
            }
            // State changes happen last (Doc02 6).
            inner->settings = chosen;
            inner->secrets = newSecrets;
            inner->lobbyPasswordWasSet = passwordWasSet;
            inner->roomId = newRoomId;
            inner->role = E_SessionRole::Host;
            inner->phase = E_SessionPhase::Lobby;
            inner->getHandshake()->setSessionMode(E_SessionMode::P2PCoop, true);
            inner->getHandshake()->registerJoinGate(inner);
            inner->bindTransport();
            FS_SessionOpenedMessage message;
            message.settings = inner->settings;
            broadcastMessage(inner->GetGameInstance(), T_Session_Opened.GetTag(), message);
            inner->onServerCreated.Broadcast(FS_SessionResult::ok());

            // Step 18.3, row 10: after a handover the new host invites everyone who was in the old session.
            if(inner->pendingHandover.isValid()){
                for(const FString& previousId : inner->pendingHandover.previousPlayerIds){
                    inner->transport->sendInvite(previousId);
                }
                inner->pendingHandover.previousPlayerIds.Reset();
            }
        });
    });
    return FS_SessionResult::ok();   // the answer arrives in onServerCreated
}

FS_SessionResult USessionSubsystem::startServer(bool isNewWorld, const FS_NewGameSettings& newGameSettings){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase != E_SessionPhase::Lobby){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError.GetTag());
    }
    const FString slotName = gameFlow->getSelectedSlotName();
    const FS_GameFlowResult started = isNewWorld ? gameFlow->startNewGame(slotName, newGameSettings) : gameFlow->continueGame(slotName);
    if(!started.success){
        return FS_SessionResult::fail(started.failReasonTag);   // B06 and R13 reasons are forwarded, never relabelled
    }
    phase = E_SessionPhase::Starting;
    return FS_SessionResult::ok();
}

// B20 3.2: joins are accepted once GameFlow.ReadyForGameplay has fired on the host, never before.
void USessionSubsystem::onReadyForGameplay(FGameplayTag channel, const FS_GameFlowEmptyMessage& message){
    if(role != E_SessionRole::Host || phase != E_SessionPhase::Starting){
        return;
    }
    phase = E_SessionPhase::Running;
    transport->signalStart(transport->getHostConnectAddress());   // the players waiting in the room start their join now
    refreshRoom();
}

FS_SessionResult USessionSubsystem::setVisibility(E_SessionVisibility visibility){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase != E_SessionPhase::Lobby && phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    settings.visibility = visibility;   // visibility and the password are not saved (R13 3.9 saves only the hash and the ban list)
    refreshRoom();
    return FS_SessionResult::ok();
}

// ============================================================================
// Step 8. Ban list, password, and the join gate
// ============================================================================

FGameplayTag USessionSubsystem::evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const{
    if(bannedIds.Contains(USessionHandshakeSubsystem::normalizePeerId(identity.primaryId))){
        return T_Session_JoinFailReason_Banned.GetTag();
    }
    // A Locked server is for the host's friends. A link from anyone else is refused (B20 3.5, Index A87 item 95).
    if(settings.visibility == E_SessionVisibility::Locked && transport != nullptr && !transport->isFriendOfHost(identity.primaryId)){
        return T_Session_JoinFailReason_NotFriend.GetTag();
    }
    return FGameplayTag();   // invalid tag: let the peer through
}

FS_SessionResult USessionSubsystem::banPlayer(const FString& identityId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identityId);
    if(!isKnownPlayer(id)){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
    }
    // Order matters: with the id banned before the kick, a rejoin attempt cannot slip in between.
    bannedIds.Add(id);
    if(phase == E_SessionPhase::Lobby){
        lobbyBans.Add(id);   // the saved list is not loaded yet: merged at restore step 2b
    }
    return removeInternal(id, E_LeaveCause::Banned);
}

FS_SessionResult USessionSubsystem::unbanPlayer(const FString& identityId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identityId);
    bannedIds.Remove(id);   // from BOTH sets, so a lobby unban cannot come back at the merge
    lobbyBans.Remove(id);
    refreshRoom();
    return FS_SessionResult::ok();   // idempotent: it succeeds when the id was in neither
}

// ============================================================================
// Step 20b. Server Friends (tablet, PROPOSED): reset the link, invite a friend
// ============================================================================

FS_SessionResult USessionSubsystem::resetInviteLink(){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase != E_SessionPhase::Lobby && phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    // The secret is checked only at the door (Step 9) and the room data never carries it, so one assignment is the whole reset.
    // Players already inside are not touched. The old link now fails with the normal wrong-secret result. Never logged (Step 21).
    secrets.inviteSecret = FSessionRules::makeInviteSecret();
    return FS_SessionResult::ok();
}

TArray<FS_FriendEntry> USessionSubsystem::getInvitableFriends() const{
    TArray<FS_FriendEntry> result;
    if(role != E_SessionRole::Host || transport == nullptr){
        return result;
    }
    transport->getOnlineFriends(result);
    // "In the server" means holding a seat now: a Connected or Dropped slot, or (before the start) a member of the room.
    // An Away slot holds no seat (B20 3.5), so that friend is still invitable.
    TSet<FString> roomIds;
    if(phase == E_SessionPhase::Lobby){
        TArray<FS_PlayerSlot> members;
        transport->getRoomMembers(members);
        for(const FS_PlayerSlot& member : members){
            roomIds.Add(USessionHandshakeSubsystem::normalizePeerId(member.identityId));
        }
    }
    for(FS_FriendEntry& entry : result){
        const FString id = USessionHandshakeSubsystem::normalizePeerId(entry.peerId);
        const FS_PlayerSlot* slot = slots.Find(id);
        entry.isInServer = (slot != nullptr && slot->state != E_SlotState::Away) || roomIds.Contains(id);
    }
    return result;
}

FS_SessionResult USessionSubsystem::inviteFriend(const FString& peerId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase != E_SessionPhase::Lobby && phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    if(transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_Offline.GetTag());
    }
    // Only an id the transport itself listed may be invited: the UI cannot send an invite to a typed-in id.
    // Both sides are normalized (the Null transport stores lower-case ids), and the id handed to sendInvite is the transport's own spelling.
    const FString wanted = USessionHandshakeSubsystem::normalizePeerId(peerId);
    TArray<FS_FriendEntry> friends;
    transport->getOnlineFriends(friends);
    const FS_FriendEntry* match = friends.FindByPredicate([&wanted](const FS_FriendEntry& entry){
        return USessionHandshakeSubsystem::normalizePeerId(entry.peerId) == wanted;
    });
    if(wanted.IsEmpty() || match == nullptr || match->status != E_FriendStatus::Online){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
    }
    transport->sendInvite(match->peerId);
    return FS_SessionResult::ok();
}

FS_SessionSaveRecord USessionSubsystem::getSaveRecord() const{
    FS_SessionSaveRecord record;
    record.hashVersion = secrets.hashVersion;
    record.passwordSalt = secrets.passwordSalt;
    record.passwordHash = secrets.passwordHash;
    record.bannedIds = bannedIds.Array();
    if(heldLifeBook != nullptr){
        record.pendingDeaths = heldLifeBook->getPendingDeaths();   // K34 gap
    }
    return record;
}

void USessionSubsystem::applyRestoredRecord(const FS_SessionSaveRecord& record){
    if(role != E_SessionRole::Host){
        return;   // offline: nothing to apply; the file keeps its record
    }
    if(!lobbyPasswordWasSet){   // a password typed in the lobby wins over the saved one
        secrets.hashVersion = record.hashVersion;
        secrets.passwordSalt = record.passwordSalt;
        secrets.passwordHash = record.passwordHash;
        settings.hasPassword = !record.passwordHash.IsEmpty();
    }
    bannedIds = TSet<FString>(record.bannedIds).Union(lobbyBans);   // saved bans plus the ones made in the lobby
    lobbyBans.Reset();   // merged: bannedIds is the one truth from here, so no second merge can bring back an unbanned id
    if(heldLifeBook != nullptr){
        heldLifeBook->setPendingDeaths(record.pendingDeaths);   // K34 gap
    }
    refreshRoom();
}

// ============================================================================
// Step 9. The door (host): capacity, then password, then the handshake
// ============================================================================

void USessionSubsystem::handleClaim(const FString& sourceKey, const FS_JoinClaim& claim){
    if(role != E_SessionRole::Host || transport == nullptr){
        return;
    }
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(claim.peerId);
    const FString verifiedId = transport->getVerifiedRemoteId(sourceKey);   // empty when the transport cannot say (Null)
    if(peerId.IsEmpty() || (!verifiedId.IsEmpty() && USessionHandshakeSubsystem::normalizePeerId(verifiedId) != peerId)){   // G16: a claim for someone else's id is dropped
        return;
    }
    if(phase != E_SessionPhase::Running){
        refuse(sourceKey, peerId, T_Session_JoinFailReason_NotAccepting.GetTag());
        return;
    }
    // 1. Capacity, before the platform is asked anything. An identity that already holds a seat keeps it (S1-F08).
    if(!FSessionRules::hasFreeSeat(countSeats(peerId), settings.maxPlayers)){
        refuseFull(sourceKey, peerId);
        return;
    }
    // 2. Password: the list route and a first join only. A valid link secret skips it. A returning identity is not asked again (B20 3.8).
    //    The peerId is still only a claim here. The skip helps nobody who cannot pass the ownership check as that same id (step 3).
    const bool viaLink = claim.route == E_JoinRoute::Link && FSessionRules::secretsMatch(secrets.inviteSecret, claim.inviteSecret);
    const bool isReturning = slots.Contains(peerId);
    if(isLockedOut(sourceKey)){
        return;   // too many wrong guesses from this source: no answer and no hash work (G15)
    }
    if(settings.hasPassword && !viaLink && !isReturning && !FSessionRules::verifyPassword(secrets, claim.password)){
        noteWrongPassword(sourceKey);
        refuse(sourceKey, peerId, T_Session_JoinFailReason_WrongPassword.GetTag());
        return;
    }
    // 3. From now on the guest counts against the limit, for the admission window (S1-F18).
    if(!beginAdmission(sourceKey, peerId)){
        return;   // a third attempt from one source gets no answer, so a flood gets nothing back
    }
    USessionHandshakeSubsystem* handshake = getHandshake();
    handshake->submitPeerAuthToken(peerId, claim.authToken, claim.store, claim.storeAccountId);
    handshake->requestJoinSession(peerId, claim.buildInfo);   // ends in Session.PeerJoinAccepted or PeerJoinRejected
}

int32 USessionSubsystem::countSeats(const FString& exceptId) const{
    TSet<FString> seated;
    for(const TPair<FString, FS_PlayerSlot>& entry : slots){
        if(entry.Value.state != E_SlotState::Away){
            seated.Add(entry.Key);
        }
    }
    for(const TPair<FString, FString>& entry : admissionSources){
        seated.Add(entry.Key);
    }
    seated.Remove(exceptId);
    return seated.Num();
}

bool USessionSubsystem::beginAdmission(const FString& sourceKey, const FString& peerId){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    int32& attempts = attemptsBySource.FindOrAdd(sourceKey);
    if(attempts >= data->maxAttemptsPerSource){
        UE_LOG(LogAwakenSession, Warning, TEXT("Too many attempts from %s. The claim of %s is dropped."), *sourceKey, *peerId);
        return false;
    }
    attempts++;
    admissionSources.Add(peerId, sourceKey);
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Add(peerId, FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionSubsystem::onAdmissionExpired, peerId), UAwakenHandshakeSettings::get()->admissionLifetimeSeconds));   // G14: B05's value, the only one. Real time (Doc02 19.4)
    return true;
}

void USessionSubsystem::endAdmission(const FString& peerId){
    const FString* sourceKey = admissionSources.Find(peerId);
    if(sourceKey != nullptr){
        int32* attempts = attemptsBySource.Find(*sourceKey);
        if(attempts != nullptr && --(*attempts) <= 0){
            attemptsBySource.Remove(*sourceKey);
        }
    }
    admissionSources.Remove(peerId);
    FTSTicker::GetCoreTicker().RemoveTicker(admissionTimers.FindRef(peerId));
    admissionTimers.Remove(peerId);
}

bool USessionSubsystem::onAdmissionExpired(float deltaTime, FString peerId){
    admissionTimers.Remove(peerId);
    endAdmission(peerId);
    if(USessionHandshakeSubsystem* handshake = getHandshake()){
        handshake->releasePeer(peerId);   // the guest never connected: forget its token and end its platform session
    }
    return false;
}

void USessionSubsystem::onHandshakeAccepted(FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message){
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(message.peerId);
    if(role != E_SessionRole::Host || transport == nullptr || !admissionSources.Contains(peerId)){
        return;   // the window already ran out
    }
    FS_JoinVerdictPacket verdict;
    verdict.peerId = peerId;
    verdict.allowed = true;
    verdict.connectAddress = transport->getHostConnectAddress();
    verdict.settings = settings;   // the one copy a guest gets (B20 5)
    transport->sendVerdict(admissionSources.FindRef(peerId), verdict);   // to the connection that claimed, not to the id it claimed (G16)
}

void USessionSubsystem::onHandshakeRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message){
    if(role != E_SessionRole::Host || message.localToRejectedPeer){
        return;   // the guest's own copy of the message is raised by raiseLocalRefusal
    }
    const FString peerId = USessionHandshakeSubsystem::normalizePeerId(message.peerId);
    if(!admissionSources.Contains(peerId)){
        return;
    }
    refuse(admissionSources.FindRef(peerId), peerId, message.failReasonTag);
}

void USessionSubsystem::refuse(const FString& sourceKey, const FString& peerId, const FGameplayTag& reason){
    FS_JoinVerdictPacket verdict;
    verdict.peerId = peerId;
    verdict.allowed = false;
    verdict.failReasonTag = reason;
    if(transport != nullptr){
        transport->sendVerdict(sourceKey, verdict);
    }
    endAdmission(peerId);   // the handshake already released the peer when it refused
}

void USessionSubsystem::refuseFull(const FString& sourceKey, const FString& peerId){
    FS_JoinVerdictPacket verdict;
    verdict.peerId = peerId;
    verdict.allowed = false;
    verdict.failReasonTag = T_Session_JoinFailReason_SessionFull.GetTag();
    // An away player gets the end of the hold as HH:MM and the hold is NOT ended (B20 3.5, S1-F15). The screen turns the text into the R10 message.
    const FS_PlayerSlot* slot = slots.Find(peerId);
    if(slot != nullptr && slot->state == E_SlotState::Away){
        const double remaining = FMath::Max(0.0, slot->stateUntilRealTime - FPlatformTime::Seconds());
        verdict.keptUntilText = (FDateTime::Now() + FTimespan::FromSeconds(remaining)).ToString(TEXT("%H:%M"));
    }
    if(transport != nullptr){
        transport->sendVerdict(sourceKey, verdict);
    }
    endAdmission(peerId);   // no admission exists yet: harmless
}

/** Password guesses (G15): wrong guesses are counted per source. A locked-out source gets no answer and costs no hash work. */
bool USessionSubsystem::isLockedOut(const FString& sourceKey){
    const double* until = lockedUntilBySource.Find(sourceKey);
    if(until == nullptr){
        return false;
    }
    if(FPlatformTime::Seconds() >= *until){
        lockedUntilBySource.Remove(sourceKey);   // the lockout ended: a fresh count
        wrongPasswordsBySource.Remove(sourceKey);
        return false;
    }
    return true;
}

void USessionSubsystem::noteWrongPassword(const FString& sourceKey){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    int32& wrong = wrongPasswordsBySource.FindOrAdd(sourceKey);
    wrong++;
    if(wrong >= data->maxWrongPasswords){
        lockedUntilBySource.Add(sourceKey, FPlatformTime::Seconds() + data->passwordLockoutSeconds);   // real time (Doc02 19.4)
        UE_LOG(LogAwakenSession, Warning, TEXT("Source %s is locked out after %d wrong passwords."), *sourceKey, wrong);
    }
}

// ============================================================================
// Step 10. The engine doors, roster and the lobby callbacks
// ============================================================================

FGameplayTag USessionSubsystem::evaluateEngineDoor(const FString& peerId) const{
    if(role != E_SessionRole::Host || phase != E_SessionPhase::Running){
        return T_Session_JoinFailReason_NotAccepting.GetTag();
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(peerId);
    if(bannedIds.Contains(id)){
        return T_Session_JoinFailReason_Banned.GetTag();
    }
    if(!FSessionRules::hasFreeSeat(countSeats(id), settings.maxPlayers)){   // the peer's own admission is excluded by exceptId
        return T_Session_JoinFailReason_SessionFull.GetTag();
    }
    return FGameplayTag();
}

void USessionSubsystem::handlePlayerLoggedIn(APlayerController* controller){
    if(role != E_SessionRole::Host || controller == nullptr || controller->PlayerState == nullptr){
        return;
    }
    const FS_PlayerIdentity identity = getIdentityOf(controller->PlayerState);   // reads UPlayerIdentityComponent
    if(!identity.isValid()){
        return;
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identity.primaryId);
    // Newest connection wins. The old one goes FIRST: kickPlayer runs the whole leave (Step 13) before it closes the old connection, so the held state,
    // with the old pawn's position, exists before Super::PostLogin starts this player's restore, which then finds it as the HeldState source (Doc B06 P2).
    if(APlayerController* oldController = findOtherControllerWithIdentity(id, controller)){
        kickPlayer(oldController, E_LeaveCause::ConnectionLost, T_Session_EndReason_ConnectionLost.GetTag());
    }
    endAdmission(id);
    disarmHoldTimer(id);   // the hold is being used
    removeKeptPawn(id);    // never two pawns for one identity: the frozen one goes before the restored one spawns
    FS_PlayerSlot& slot = slots.FindOrAdd(id);
    slot.identityId = id;
    slot.displayName = controller->PlayerState->GetPlayerName();
    slot.state = E_SlotState::Connected;
    slot.stateUntilRealTime = 0.0;
    slot.playerState = controller->PlayerState;
    raisePlayerMessage(T_Session_PlayerJoined.GetTag(), slot, E_LeaveCause::LeftByChoice, controller->PlayerState);
    refreshRoom();
}

/** Lobby rule: a member in bannedIds is kicked with Banned. A ban in the saved list, which the lobby cannot see, is enforced at the door once the world has loaded. */
void USessionSubsystem::onRoomMemberJoined(const FString& peerId, const FString& displayName){
    if(role != E_SessionRole::Host || transport == nullptr){
        return;
    }
    if(bannedIds.Contains(USessionHandshakeSubsystem::normalizePeerId(peerId))){
        transport->kickFromRoom(peerId, T_Session_EndReason_Banned.GetTag());
        return;
    }
    refreshRoom();
}

void USessionSubsystem::onRoomMemberLeft(const FString& peerId, const FString& displayName){
    if(role == E_SessionRole::Host){
        refreshRoom();
    }
}

void USessionSubsystem::raisePlayerMessage(const FGameplayTag& channel, const FS_PlayerSlot& slot, E_LeaveCause cause, APlayerState* playerState, const FGameplayTag& detail){
    FS_SessionPlayerMessage message;
    message.identityId = slot.identityId;
    message.displayName = slot.displayName;
    message.cause = cause;
    message.playerState = playerState;
    if(detail.IsValid()){
        message.reasonTag = detail;   // RestoreFailed always arrives with the failure tag as detail
    }else{
        switch(cause){
            case E_LeaveCause::ConnectionLost:
                message.reasonTag = T_Session_EndReason_ConnectionLost.GetTag();
                break;
            case E_LeaveCause::Removed:
                message.reasonTag = T_Session_EndReason_Removed.GetTag();
                break;
            case E_LeaveCause::Banned:
                message.reasonTag = T_Session_EndReason_Banned.GetTag();
                break;
            default:
                break;   // LeftByChoice gives an invalid tag
        }
    }
    broadcastMessage(GetGameInstance(), channel, message);
}

// ============================================================================
// Step 12. The guest side: find, join, load
// ============================================================================

void USessionSubsystem::findOpenSessions(TFunction<void(const TArray<FS_RoomInfo>& rooms)> onDone){
    refreshTransportChoice();   // Step 22: only while Idle
    if(transport == nullptr){
        onDone(TArray<FS_RoomInfo>());
        return;
    }
    transport->findRooms(MoveTemp(onDone));
}

FS_SessionResult USessionSubsystem::joinSession(const FS_RoomInfo& room, const FString& password){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError.GetTag());
    }
    if(phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    // A courtesy check before anything is sent: a list entry already shows the host's build (B05 3.4 step 1).
    FS_PeerBuildInfo roomBuild;
    roomBuild.buildNumber = room.buildNumber;
    roomBuild.contentHash = room.contentHash;
    const FGameplayTag mismatch = handshake->checkVersionCompatibility(roomBuild);
    if(mismatch.IsValid()){
        raiseLocalRefusal(mismatch);
        return FS_SessionResult::fail(mismatch);
    }
    lastKeptUntilText.Reset();
    joinPassword = password;
    joinRoute = E_JoinRoute::List;
    joinInviteSecret.Reset();
    return beginGuestJoin(room.roomId);
}

FS_SessionResult USessionSubsystem::joinByLink(const FString& link){
    FString linkRoom;
    FString linkSecret;
    if(!FSessionRules::parseInviteLink(link, linkRoom, linkSecret)){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());   // PROPOSED: add Session.FailReason.BadLink if the screen needs its own text
    }
    if(phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    lastKeptUntilText.Reset();
    joinPassword.Reset();
    joinRoute = E_JoinRoute::Link;
    joinInviteSecret = linkSecret;
    return beginGuestJoin(linkRoom);   // no list entry, so no courtesy check: the host's door still checks the build
}

FS_SessionResult USessionSubsystem::joinByPlatformInvite(const FString& targetRoomId){
    if(targetRoomId.IsEmpty() || phase != E_SessionPhase::Idle){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    lastKeptUntilText.Reset();
    joinPassword.Reset();
    joinRoute = E_JoinRoute::List;   // no secret: the door treats it like a list entry (password, Locked friend check)
    joinInviteSecret.Reset();
    return beginGuestJoin(targetRoomId);
}

FS_SessionResult USessionSubsystem::beginGuestJoin(const FString& targetRoomId){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || transport == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_PlatformError.GetTag());
    }
    refreshTransportChoice();   // Step 22: before the role is set, while still Idle
    handshake->refreshLocalIdentity();   // the first platform call of the co-op path
    // The role and the phase are set BEFORE joinRoom: a transport that answers at once (Null) must find a guest when the claim is sent.
    role = E_SessionRole::Guest;
    phase = E_SessionPhase::Lobby;   // for a guest: waiting or connecting
    bindTransport();
    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    transport->joinRoom(targetRoomId, [weakThis, targetRoomId](bool ok, const FGameplayTag& failReason){
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        if(!ok){
            self->raiseLocalRefusal(failReason.IsValid() ? failReason : T_Session_FailReason_PlatformError.GetTag());
            self->resetAll();
            return;
        }
        self->roomId = targetRoomId;
        self->getHandshake()->setSessionMode(E_SessionMode::P2PCoop, false);
        self->sendClaimNow();   // a host still in the lobby answers NotAccepting: the guest then waits in the room
    });
    return FS_SessionResult::ok();
}

/** Builds an FS_JoinValidationResult with allowed = false and hands it to the handshake. That raises Session.PeerJoinRejected with
 *  localToRejectedPeer = true, which is what the join-failed screen of B17 listens to. The host-side listener ignores it. */
void USessionSubsystem::raiseLocalRefusal(const FGameplayTag& reason){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr){
        return;
    }
    FS_JoinValidationResult result;
    result.peerId = USessionHandshakeSubsystem::normalizePeerId(handshake->getLocalIdentity().primaryId);
    result.allowed = false;
    result.failReasonTag = reason;
    handshake->receiveRemoteVerdict(result);
}

void USessionSubsystem::sendClaimNow(){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr){
        return;
    }
    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    handshake->requestLocalAuthToken([weakThis](const FString& token){
        USessionSubsystem* self = weakThis.Get();
        if(self == nullptr || self->role != E_SessionRole::Guest || self->transport == nullptr){
            return;
        }
        UPlatformAuthProvider* provider = self->getHandshake()->getProvider();
        FS_JoinClaim claim;
        claim.peerId = self->getHandshake()->getLocalIdentity().primaryId;
        claim.authToken = token;
        claim.store = provider != nullptr ? provider->getStoreKind() : E_StoreKind::None;
        claim.storeAccountId = provider != nullptr ? provider->getLocalStoreAccountId() : FString();   // the new virtual of Step 12
        claim.buildInfo = self->getHandshake()->getLocalBuildInfo();
        claim.route = self->joinRoute;
        claim.inviteSecret = self->joinInviteSecret;
        claim.password = self->joinPassword;
        self->awaitingVerdict = true;   // before the send: a transport that answers at once must find it set
        self->transport->sendClaim(claim);
        if(self->awaitingVerdict){
            self->armVerdictTimeout();
        }
    });
}

void USessionSubsystem::armVerdictTimeout(){
    cancelVerdictTimeout();
    verdictTimer = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionSubsystem::onVerdictTimeout), UAwakenSessionSettings::get()->verdictTimeoutSeconds);   // real time
}

void USessionSubsystem::cancelVerdictTimeout(){
    FTSTicker::GetCoreTicker().RemoveTicker(verdictTimer);
    verdictTimer.Reset();
}

bool USessionSubsystem::onVerdictTimeout(float deltaTime){
    verdictTimer.Reset();
    if(!awaitingVerdict || role != E_SessionRole::Guest){
        return false;
    }
    awaitingVerdict = false;
    raiseLocalRefusal(T_Session_JoinFailReason_Timeout.GetTag());
    if(isReconnecting()){
        onReconnectTryFailed(T_Session_JoinFailReason_Timeout.GetTag());
    }else{
        abandonGuestJoin();
    }
    return false;
}

void USessionSubsystem::onVerdictReceived(const FS_JoinVerdictPacket& verdict){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(handshake == nullptr || role != E_SessionRole::Guest || !awaitingVerdict
        || verdict.peerId != USessionHandshakeSubsystem::normalizePeerId(handshake->getLocalIdentity().primaryId)){
        return;   // a verdict nobody waited for, or one that names someone else's id: ignored (G16)
    }
    awaitingVerdict = false;
    cancelVerdictTimeout();
    if(!verdict.allowed){
        if(verdict.failReasonTag == T_Session_JoinFailReason_NotAccepting.GetTag() && phase == E_SessionPhase::Lobby && !isReconnecting()){
            waitingForStart = true;   // the host has not started yet: stay in the room, wait for onStartSignal
            return;
        }
        lastKeptUntilText = verdict.keptUntilText;   // the join-failed screen reads it for SessionFull
        raiseLocalRefusal(verdict.failReasonTag);
        if(!isReconnecting()){
            abandonGuestJoin();
        }else{
            onReconnectTryFailed(verdict.failReasonTag);   // Step 15
        }
        return;
    }
    settings = verdict.settings;   // the only copy a guest ever gets (B20 5)
    waitingForStart = false;
    phase = E_SessionPhase::Starting;
    if(!isReconnecting() && getGameFlow()->beginGuestJoin().success){
        getLoading()->showLoading(T_Loading_Reason_JoinSession.GetTag());   // the cover of B16 3.2, with its six gates
    }
    startWorldStateWatch();
    if(APlayerController* controller = getLocalController()){
        controller->ClientTravel(verdict.connectAddress, TRAVEL_Absolute);   // the engine door of Step 10 is next
    }
}

void USessionSubsystem::onStartSignal(const FString& connectAddress){
    if(role == E_SessionRole::Guest && waitingForStart){
        waitingForStart = false;
        sendClaimNow();   // the host is ready: ask again
    }
}

void USessionSubsystem::startWorldStateWatch(){
    FTSTicker::GetCoreTicker().RemoveTicker(worldStateTicker);
    worldStateTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::tickWorldState), 0.1f);
}

bool USessionSubsystem::tickWorldState(float deltaTime){
    if(role != E_SessionRole::Guest || phase != E_SessionPhase::Starting){
        return false;   // short-lived: it runs only while a join is loading (Doc02 5)
    }
    if(!isWorldStateReceived()){
        return true;
    }
    getGameFlow()->raiseWorldRestored();   // the guest side of GameFlow.WorldRestored: carriers snap now (G6)
    getLoading()->openGate(T_Loading_Gate_WorldStateReceived.GetTag());
    reconnecting = false;
    reconnectAttempt = 0;
    phase = E_SessionPhase::Running;
    return false;
}

bool USessionSubsystem::isWorldStateReceived() const{
    const AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    if(gameState == nullptr){
        return false;
    }
    return isCarrierReady(gameState->getTime()) && isCarrierReady(gameState->getWeather()) && isCarrierReady(gameState->getDifficulty());
}

bool USessionSubsystem::isCarrierReady(const UObject* carrier) const{
    if(carrier == nullptr){
        return false;
    }
    if(!carrier->GetClass()->ImplementsInterface(UBPI_WorldStateCarrier::StaticClass())){
        const FName className = carrier->GetClass()->GetFName();
        if(!warnedCarriers.Contains(className)){
            warnedCarriers.Add(className);
            UE_LOG(LogAwakenSession, Warning, TEXT("%s does not implement IBPI_WorldStateCarrier: counted as ready."), *className.ToString());
        }
        return true;   // a carrier nobody adapted never blocks the guest
    }
    return IBPI_WorldStateCarrier::Execute_hasInitialState(carrier);
}

/** The host half of PawnReady and CharacterRestored: the host says "your restore is finished". B06 opens those two gates itself only for the local controller. */
void USessionSubsystem::notifyRestoreFinished(){
    if(role != E_SessionRole::Guest){
        return;
    }
    if(ULoadingScreenSubsystem* loading = getLoading()){
        loading->openGate(T_Loading_Gate_PawnReady.GetTag());
        loading->openGate(T_Loading_Gate_CharacterRestored.GetTag());
    }
}

void USessionSubsystem::onLinkOpened(const FString& linkRoomId, const FString& linkSecret){
    pendingLinkRoom = linkRoomId;
    pendingLinkSecret = linkSecret;
    FTSTicker::GetCoreTicker().RemoveTicker(pendingLinkTimer);
    pendingLinkTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onPendingLinkTick), 0.5f);
}

/** Queues an invitation link until Game Flow is in the main menu (Step 22). */
bool USessionSubsystem::onPendingLinkTick(float deltaTime){
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr || gameFlow->getState() != E_GameFlowState::MainMenu || phase != E_SessionPhase::Idle){
        return true;   // not ready yet: try again
    }
    pendingLinkTimer.Reset();
    if(pendingLinkSecret.IsEmpty()){
        joinByPlatformInvite(pendingLinkRoom);   // Step 22: an EOS invitation has a room id and no secret
    }else{
        joinByLink(FSessionRules::buildInviteLink(pendingLinkRoom, pendingLinkSecret));
    }
    pendingLinkRoom.Reset();
    pendingLinkSecret.Reset();
    return false;
}

/** A room that ended while this machine waited in it: kicked, banned or the host closed it. No world exists, so Game Flow is not touched. */
void USessionSubsystem::onRoomEnded(const FGameplayTag& reason){
    if(role != E_SessionRole::Guest || phase != E_SessionPhase::Lobby){
        return;
    }
    const FGameplayTag finalReason = reason.IsValid() ? reason : T_Session_EndReason_ConnectionLost.GetTag();
    raiseEndMessages(finalReason);
    lastEndReason = finalReason;
    abandonGuestJoin();
}

void USessionSubsystem::raiseEndMessages(const FGameplayTag& reason){
    FS_SessionEndedMessage message;
    message.reasonTag = reason;
    if(reason == T_Session_EndReason_Removed.GetTag() || reason == T_Session_EndReason_Banned.GetTag()){
        broadcastMessage(GetGameInstance(), T_Session_Removed.GetTag(), message);
    }
    broadcastMessage(GetGameInstance(), T_Session_Ended.GetTag(), message);
}

// ============================================================================
// Step 13. Leaving: one pipeline, once per leaving connection
// ============================================================================

bool USessionSubsystem::handleLeaving(APlayerController* controller){
    return runLeave(controller, nullptr, FGameplayTag());
}

bool USessionSubsystem::runLeave(APlayerController* controller, const E_LeaveCause* forcedCause, const FGameplayTag& detail){
    if(role != E_SessionRole::Host || phase == E_SessionPhase::Ending || controller == nullptr || controller->PlayerState == nullptr || controller->IsLocalController()){
        return false;   // not ours: the GameMode runs the plain cleanups and the engine its plain pawn handling. The host's own leave is Step 16
    }
    if(leavesDone.Contains(controller)){
        return true;    // the kick, PawnLeavingGame and Logout all call this: the first one did the work
    }
    APlayerState* playerState = controller->PlayerState;
    const FS_PlayerIdentity identity = getIdentityOf(playerState);
    if(!identity.isValid()){
        return false;   // never admitted: nothing was created for it, and the plain cleanups find nothing to undo
    }
    for(auto it = leavesDone.CreateIterator(); it; ++it){
        if(!it->IsValid()){
            it.RemoveCurrent();   // controllers that are gone
        }
    }
    leavesDone.Add(controller);
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identity.primaryId);

    // 1. The cause.
    E_LeaveCause cause = E_LeaveCause::ConnectionLost;
    if(forcedCause != nullptr){
        cause = *forcedCause;
    }else if(announcedLeaves.Remove(controller) > 0){
        cause = E_LeaveCause::LeftByChoice;
    }

    FS_PlayerSlot& slot = slots.FindOrAdd(id);
    slot.identityId = id;
    slot.displayName = playerState->GetPlayerName();

    // K34 (B02 CP9.6): the life state as the player left it, before the cleanups run. Kept only if Save stores the hold (step 3).
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(controller);
    const FS_HeldLifeState heldLife = checkpoints != nullptr ? checkpoints->captureHeldLifeState(playerState) : FS_HeldLifeState();

    // 2. The cleanups. Synchronous, and the pawn is still the player's.
    raisePlayerMessage(T_Session_PlayerLeft.GetTag(), slot, cause, playerState, detail);

    // 3. The held state, with the pawn's position in it.
    bool holdStored = false;
    if(cause == E_LeaveCause::LeftByChoice || cause == E_LeaveCause::ConnectionLost){
        holdStored = getSave()->storeHeldCharacter(playerState);   // R13 3.3
    }else if(cause != E_LeaveCause::RestoreFailed){
        getSave()->discardHeldCharacter(id);   // a removed or banned player keeps no hold
    }                                          // RestoreFailed: Save owns whatever it holds, B20 does not touch it (question 7)

    // 4. The slot follows the answer. No hold, no Away row, and so no "kept until" message that is not true.
    if(holdStored){
        slot.state = E_SlotState::Away;
        slot.stateUntilRealTime = FPlatformTime::Seconds() + UAwakenSaveSettings::get()->awayHoldSeconds;   // G10: one value
        slot.playerState = nullptr;
        armHoldTimer(id);
        heldLifeBook->noteLeave(id, heldLife, UAwakenSaveSettings::get()->awayHoldSeconds);   // the same hold as Save's held character
    }else{
        slots.Remove(id);   // slot is dangling from here: do not use it again
        disarmHoldTimer(id);
        removeKeptPawn(id);
        if(cause != E_LeaveCause::RestoreFailed){
            heldLifeBook->forget(id);   // RestoreFailed: Save keeps its held character, so the life state that goes with it stays too (it expires with it)
        }
    }

    // 5. The pawn, while the controller still has it.
    if(APawn* pawn = controller->GetPawn()){
        const AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(playerState);   // getLifeState is marked TEMPORARY until B02
        const bool isDowned = awakenState != nullptr && awakenState->getLifeState() == E_PlayerLifeState::Downed;
        if(FSessionRules::shouldKeepPawn(cause, holdStored, isDowned)){
            noteKeptPawn(id, pawn, isDowned);
            controller->UnPossess();   // the pawn stays in the world and takes no input
        }else{
            pawn->Destroy();
        }
    }

    // 6. Release the peer, unless a newer connection of the same identity is already admitted: releasePeer ends the platform session of this id, and that session is theirs now.
    if(findOtherControllerWithIdentity(id, controller) == nullptr){
        getHandshake()->releasePeer(id);
    }
    refreshRoom();
    return true;
}

/** Every host-side drop goes through this one function. It runs the leave before the engine kick, because KickPlayer destroys the pawn (Verify),
 *  and the cleanups and the capture need it. */
void USessionSubsystem::kickPlayer(APlayerController* controller, E_LeaveCause cause, const FGameplayTag& reason){
    if(controller == nullptr){
        return;
    }
    runLeave(controller, &cause, reason);
    UWorld* world = controller->GetWorld();
    AGameModeBase* gameMode = world != nullptr ? world->GetAuthGameMode() : nullptr;
    if(gameMode != nullptr && gameMode->GameSession != nullptr){
        gameMode->GameSession->KickPlayer(controller, FText::FromString(reason.ToString()));   // the guest gets the reason as the kick text (G8)
    }
}

void USessionSubsystem::noteLeaveAnnounced(const APlayerController* controller){
    announcedLeaves.Add(controller);
}

/** K34. After B06's P6 the restored pawn exists and the held character (vitals, inventory, position) is applied; the life state goes last. */
void USessionSubsystem::applyHeldLifeState(APlayerController* controller){
    if(role != E_SessionRole::Host || controller == nullptr || controller->PlayerState == nullptr || heldLifeBook == nullptr){
        return;
    }
    const FS_PlayerIdentity identity = getIdentityOf(controller->PlayerState);
    if(!identity.isValid()){
        return;
    }
    heldLifeBook->applyOnReturn(USessionHandshakeSubsystem::normalizePeerId(identity.primaryId), controller->PlayerState);
}

void USessionSubsystem::noteKeptPawn(const FString& id, APawn* pawn, bool isDowned){
    removeKeptPawn(id);   // never two
    keptPawns.Add(id, pawn);
    if(isDowned){
        return;           // a Downed pawn waits for the hold to end: teammates may still revive it (B02 3.5)
    }
    pawnTimers.Add(id, FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onPawnGraceExpired, id), UAwakenSessionSettings::get()->dropGraceSeconds));
}

bool USessionSubsystem::onPawnGraceExpired(float deltaTime, FString id){
    pawnTimers.Remove(id);   // this ticker is finishing: drop its handle first, so removeKeptPawn does not remove it again
    removeKeptPawn(id);
    return false;            // one shot
}

void USessionSubsystem::removeKeptPawn(const FString& id){
    if(FTSTicker::FDelegateHandle* handle = pawnTimers.Find(id)){
        FTSTicker::GetCoreTicker().RemoveTicker(*handle);
        pawnTimers.Remove(id);
    }
    TWeakObjectPtr<APawn> pawn;
    if(keptPawns.RemoveAndCopyValue(id, pawn) && pawn.IsValid()){
        pawn->Destroy();
    }
}

/** The hold timer. Real time, awayHoldSeconds. Save enforces the same time itself (expiresAt in the held state), so the two cannot disagree. */
void USessionSubsystem::armHoldTimer(const FString& id){
    disarmHoldTimer(id);
    holdTimers.Add(id, FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onHoldExpired, id), UAwakenSaveSettings::get()->awayHoldSeconds));
}

void USessionSubsystem::disarmHoldTimer(const FString& id){
    if(FTSTicker::FDelegateHandle* handle = holdTimers.Find(id)){
        FTSTicker::GetCoreTicker().RemoveTicker(*handle);
        holdTimers.Remove(id);
    }
}

bool USessionSubsystem::onHoldExpired(float deltaTime, FString id){
    holdTimers.Remove(id);
    const FS_PlayerSlot* slot = slots.Find(id);
    if(slot != nullptr && slot->state == E_SlotState::Away){
        slots.Remove(id);
        removeKeptPawn(id);
        heldLifeBook->endHold(id);   // K34 gap: a bleed-out stays pending until the next return
        refreshRoom();
    }
    return false;
}

// ============================================================================
// Step 14. Remove and ban
// ============================================================================

FS_SessionResult USessionSubsystem::removePlayer(const FString& identityId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identityId);
    if(!isKnownPlayer(id)){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
    }
    return removeInternal(id, E_LeaveCause::Removed);
}

FS_SessionResult USessionSubsystem::removeInternal(const FString& id, E_LeaveCause cause){
    const FGameplayTag reason = cause == E_LeaveCause::Banned ? T_Session_EndReason_Banned.GetTag() : T_Session_EndReason_Removed.GetTag();
    if(phase == E_SessionPhase::Lobby){
        transport->kickFromRoom(id, reason);   // the world does not exist yet: remove from the room only
        return FS_SessionResult::ok();
    }
    if(APlayerController* controller = findControllerWithIdentity(id)){
        if(controller->IsLocalController()){
            return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());   // the host cannot remove itself: it uses Exit Server
        }
        kickPlayer(controller, cause, reason);   // Step 13: the leave first (cleanups, no hold, no kept pawn), then the connection closes. The guest gets the reason as the kick text (G8)
        return FS_SessionResult::ok();
    }
    if(slots.Contains(id)){   // an Away player: there is no connection, only a hold to end
        disarmHoldTimer(id);
        getSave()->discardHeldCharacter(id);
        slots.Remove(id);
        removeKeptPawn(id);
        heldLifeBook->endHold(id);   // K34 gap: the player may come back later (removed) and returns with the bag of the previous file
        refreshRoom();
        return FS_SessionResult::ok();
    }
    return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
}

// ============================================================================
// Step 15. A dropped connection and the reconnect (guest)
// ============================================================================

void USessionSubsystem::onNetworkFailure(UWorld* world, UNetDriver* driver, ENetworkFailure::Type failureType, const FString& errorString){
    if(role != E_SessionRole::Guest || endHandled){
        return;   // an explicit end already arrived through the kick text
    }
    const FGameplayTag text = FGameplayTag::RequestGameplayTag(FName(*errorString), false);
    if(phase == E_SessionPhase::Starting && text.IsValid()){
        raiseLocalRefusal(text);   // the engine door of Step 10 refused: NotAccepting, Banned, SessionFull
        abandonGuestJoin();
        return;
    }
    if(phase == E_SessionPhase::Starting){
        raiseLocalRefusal(T_Session_JoinFailReason_Timeout.GetTag());
        abandonGuestJoin();
        return;
    }
    if(phase == E_SessionPhase::Running && !isReconnecting()){
        beginReconnect();
    }
}

void USessionSubsystem::beginReconnect(){
    reconnecting = true;
    reconnectAttempt = 0;
    scheduleReconnectTry();
}

void USessionSubsystem::scheduleReconnectTry(){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    FS_SessionReconnectMessage message;
    message.maxAttempts = data->reconnectTries;
    if(reconnectAttempt >= data->reconnectTries){
        message.attempt = reconnectAttempt;
        broadcastMessage(GetGameInstance(), T_Session_ReconnectFailed.GetTag(), message);   // the overlay now offers Leave Server
        return;
    }
    reconnectAttempt++;
    message.attempt = reconnectAttempt;
    broadcastMessage(GetGameInstance(), T_Session_Reconnecting.GetTag(), message);
    reconnectTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onReconnectTimer), data->reconnectWaitSeconds);
}

bool USessionSubsystem::onReconnectTimer(float deltaTime){
    reconnectTimer.Reset();
    if(role != E_SessionRole::Guest || !reconnecting || transport == nullptr){
        return false;
    }
    // Same identity, the door runs again. The password is not asked again: the host has this identity in its roster (Step 9, isReturning).
    joinRoute = E_JoinRoute::List;
    joinPassword.Reset();
    transport->joinRoom(roomId, [weakThis = TWeakObjectPtr<USessionSubsystem>(this)](bool ok, const FGameplayTag& failReason){
        if(USessionSubsystem* self = weakThis.Get()){
            if(ok){
                self->sendClaimNow();
            }else{
                self->onReconnectTryFailed(failReason);
            }
        }
    });
    return false;
}

void USessionSubsystem::onReconnectTryFailed(const FGameplayTag& reason){
    // Final reasons end it at once. Anything else is one more failed try.
    if(reason == T_Session_JoinFailReason_Banned.GetTag() || reason == T_Session_JoinFailReason_VersionMismatch.GetTag()){
        reconnectAttempt = UAwakenSessionSettings::get()->reconnectTries;
    }
    scheduleReconnectTry();
}

void USessionSubsystem::cancelReconnect(){
    FTSTicker::GetCoreTicker().RemoveTicker(reconnectTimer);
    reconnectTimer.Reset();
    reconnecting = false;
    reconnectAttempt = 0;
}

bool USessionSubsystem::isReconnecting() const{
    return reconnecting;
}

// ============================================================================
// Step 16. Host leaves, guest leaves, session ends
// ============================================================================

FS_SessionResult USessionSubsystem::endSession(FGameplayTag reason){
    // 1. Validate. Nothing is torn down until every refusal has been checked.
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase == E_SessionPhase::Idle || phase == E_SessionPhase::Ending){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    if(phase == E_SessionPhase::Starting){
        return FS_SessionResult::fail(T_GameFlow_FailReason_Busy.GetTag());   // the world is loading and cannot be left half way (B06's reason, forwarded)
    }
    const bool leaveAnyway = leaveAnywayConfirmed;
    const bool inWorld = phase == E_SessionPhase::Running;
    if(inWorld){
        if(!leaveAnyway && getSave()->hasPendingSaves()){
            return FS_SessionResult::fail(T_Session_FailReason_SavesPending.GetTag());   // the screen shows SavesPendingPrompt: Cancel or Leave anyway
        }
        const FGameplayTag blocked = getGameFlow()->canReturnToMainMenu(leaveAnyway);
        if(blocked.IsValid()){
            return FS_SessionResult::fail(blocked);   // not InGame (a handover or a Start Again is running), or not the authority
        }
    }

    // 2. Commit. From here the session is going, whatever happens next.
    phase = E_SessionPhase::Ending;   // runLeave returns false: everyone is going, nobody gets a hold
    if(inWorld && GetWorld() != nullptr){
        // Copy the list first: KickPlayer destroys controllers, and destroying while iterating can skip one.
        TArray<TWeakObjectPtr<APlayerController>> guests;
        for(FConstPlayerControllerIterator it = GetWorld()->GetPlayerControllerIterator(); it; ++it){
            APlayerController* controller = it->Get();
            if(controller != nullptr && !controller->IsLocalController()){
                guests.Add(controller);
            }
        }
        AGameModeBase* gameMode = GetWorld()->GetAuthGameMode();
        for(const TWeakObjectPtr<APlayerController>& guest : guests){
            if(guest.IsValid() && gameMode != nullptr && gameMode->GameSession != nullptr){
                gameMode->GameSession->KickPlayer(guest.Get(), FText::FromString(reason.ToString()));   // G8: the reason is the kick text
            }
        }
    }
    transport->closeRoom(reason);
    getHandshake()->setSessionMode(E_SessionMode::Offline, false);
    resetAll();   // also clears leaveAnywayConfirmed and any handover
    if(!inWorld){
        return FS_SessionResult::ok();   // the lobby: the host is in the menu already, there is no world to leave
    }
    const FS_GameFlowResult left = getGameFlow()->returnToMainMenu(leaveAnyway);
    return left.success ? FS_SessionResult::ok() : FS_SessionResult::fail(left.failReasonTag);
}

FS_SessionResult USessionSubsystem::leaveSession(){
    if(role == E_SessionRole::Host){
        return endSession(T_Session_EndReason_HostQuit.GetTag());
    }
    if(role != E_SessionRole::Guest){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    if(phase == E_SessionPhase::Lobby){        // still in the room: no world to leave
        cancelReconnect();
        abandonGuestJoin();
        return FS_SessionResult::ok();
    }
    endHandled = true;
    cancelReconnect();
    if(USessionRelayComponent* relay = getLocalRelay()){
        relay->serverAnnounceLeave();   // best effort: if it is lost, the host just sees ConnectionLost
    }
    finishAsGuest(FGameplayTag());
    return FS_SessionResult::ok();
}

FS_SessionResult USessionSubsystem::leaveSessionAnyway(){
    leaveAnywayConfirmed = true;
    const FS_SessionResult result = leaveSession();
    leaveAnywayConfirmed = false;   // a refusal such as Busy must not leave the prompt switched off for the next press
    return result;
}

void USessionSubsystem::handleKickedByHost(const FGameplayTag& reason){
    if(role != E_SessionRole::Guest){
        return;
    }
    endHandled = true;
    cancelReconnect();
    if(reason.IsValid() && !isEndReasonTag(reason)){
        raiseLocalRefusal(reason);       // Session.PeerJoinRejected: the join-failed screen, the same call Step 15 uses for a refusal while Starting
        finishAsGuest(FGameplayTag());   // no last end reason: it was not a session
        return;
    }
    const FGameplayTag finalReason = reason.IsValid() ? reason : T_Session_EndReason_ConnectionLost.GetTag();
    raiseEndMessages(finalReason);
    lastEndReason = finalReason;   // the main menu reads it after the level change (getLastEndReason)
    finishAsGuest(finalReason);
}

void USessionSubsystem::finishAsGuest(const FGameplayTag& reason){
    if(transport != nullptr){
        transport->leaveRoom();
    }
    getHandshake()->setSessionMode(E_SessionMode::Offline, false);
    resetAll();
    getGameFlow()->leaveAsGuest();   // Step 12. No cover
}

// ============================================================================
// Step 17. Chat
// ============================================================================

FS_SessionResult USessionSubsystem::sendChat(const FString& text){
    if(!isCoopSession() || phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());   // offline has no chat
    }
    USessionRelayComponent* relay = getLocalRelay();
    if(relay == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    relay->serverSendChat(text);   // on the host this is a plain local call
    return FS_SessionResult::ok();
}

void USessionSubsystem::handleChatRequest(APlayerController* sender, const FString& text){
    if(role != E_SessionRole::Host || sender == nullptr || sender->PlayerState == nullptr || GetWorld() == nullptr){
        return;
    }
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    FString clean;
    if(!FSessionRules::sanitizeChat(text, data->chatMaxLength, clean)){
        return;   // empty or too long: dropped, no answer
    }
    if(!takeChatToken(getIdentityOf(sender->PlayerState).primaryId)){
        return;   // too fast: dropped
    }
    const FString label = getDisplayLabel(sender->PlayerState);
    for(FConstPlayerControllerIterator it = GetWorld()->GetPlayerControllerIterator(); it; ++it){
        if(USessionRelayComponent* relay = getRelayOf(it->Get())){
            relay->clientReceiveChat(label, clean);   // includes the host's own controller
        }
    }
}

bool USessionSubsystem::takeChatToken(const FString& identityId){
    const UAwakenSessionSettings* data = UAwakenSessionSettings::get();
    const double now = FPlatformTime::Seconds();
    FS_ChatBucket& bucket = chatBuckets.FindOrAdd(identityId, FS_ChatBucket{static_cast<double>(data->chatBurst), now});
    bucket.tokens = FMath::Min(static_cast<double>(data->chatBurst), bucket.tokens + (now - bucket.lastSeconds) / data->chatMinIntervalSeconds);
    bucket.lastSeconds = now;
    if(bucket.tokens < 1.0){
        return false;
    }
    bucket.tokens -= 1.0;
    return true;
}

void USessionSubsystem::raiseChat(const FString& senderName, const FString& text){
    FS_SessionChatMessage message;
    message.senderName = senderName;
    message.text = text;
    broadcastMessage(GetGameInstance(), T_Session_Chat_Message.GetTag(), message);
}

// ============================================================================
// Step 10 (client side): Joined and Left on every machine
// ============================================================================

void USessionSubsystem::notifyPlayerIdentityReplicated(const APlayerState* playerState){
    if(role != E_SessionRole::Guest || playerState == nullptr){
        return;   // the host raises its own in handlePlayerLoggedIn
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(getIdentityOf(playerState).primaryId);
    if(id.IsEmpty() || announcedJoins.Contains(id)){
        return;
    }
    announcedJoins.Add(id);
    FS_SessionPlayerMessage message;
    message.identityId = id;
    message.displayName = playerState->GetPlayerName();
    message.playerState = const_cast<APlayerState*>(playerState);
    broadcastMessage(GetGameInstance(), T_Session_PlayerJoined.GetTag(), message);
}

/** Session.PlayerIdentity.Replicated (B05) is raised on every machine. A guest announces each identity once. */
void USessionSubsystem::onIdentityReplicated(FGameplayTag channel, const FS_PlayerIdentityReplicatedMessage& message){
    notifyPlayerIdentityReplicated(message.playerState.Get());
}

/** Loading.Finished (B16) for the JoinSession cover: every gate is open and the cover is gone. This is the guest's "CoverGone" (Step 12). */
void USessionSubsystem::onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message){
    if(role != E_SessionRole::Guest || message.reason != T_Loading_Reason_JoinSession.GetTag()){
        return;
    }
    if(UGameFlowSubsystem* gameFlow = getGameFlow()){
        gameFlow->completeGuestJoin();   // state InGame, then GameFlow.ReadyForGameplay on this machine
    }
}

void USessionSubsystem::notifyPlayerStateEnded(const APlayerState* playerState){
    if(role != E_SessionRole::Guest || playerState == nullptr){
        return;   // the host raises its own in Step 13
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(getIdentityOf(playerState).primaryId);
    announcedJoins.Remove(id);
    FS_SessionPlayerMessage message;
    message.identityId = id;
    message.displayName = playerState->GetPlayerName();
    message.playerState = const_cast<APlayerState*>(playerState);
    // the reason is known on the host only: reasonTag stays invalid
    broadcastMessage(GetGameInstance(), T_Session_PlayerLeft.GetTag(), message);
}

// ============================================================================
// Step 19. Start Again (the B20 part)
// ============================================================================

void USessionSubsystem::handleStartAgain(){
    if(role != E_SessionRole::Host){
        return;
    }
    TArray<FString> awayIds;
    for(const TPair<FString, FS_PlayerSlot>& entry : slots){
        if(entry.Value.state == E_SlotState::Away){
            awayIds.Add(entry.Key);
        }
    }
    for(const FString& id : awayIds){
        disarmHoldTimer(id);
        removeKeptPawn(id);
        heldLifeBook->forget(id);
        slots.Remove(id);
    }
    heldLifeBook->clearPendingDeaths();   // K34 gap: a new world has no old deaths to resolve
    refreshRoom();   // connected players stay seated. Visibility, password and bans stay (B20 3.12)
}

// ============================================================================
// Step 18. Host handover
// ============================================================================

FS_SessionResult USessionSubsystem::requestHostHandover(const FString& identityId){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(phase != E_SessionPhase::Running){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    const FString id = USessionHandshakeSubsystem::normalizePeerId(identityId);
    const FS_PlayerSlot* slot = slots.Find(id);
    if(slot == nullptr || slot->state != E_SlotState::Connected){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
    }
    if(handover.state != E_HandoverPhase::None){
        return FS_SessionResult::fail(T_Session_FailReason_HandoverBusy.GetTag());
    }
    if(getSave()->hasPendingSaves()){
        return FS_SessionResult::fail(T_Session_FailReason_SavesPending.GetTag());   // PROPOSED: the capture needs a quiet queue
    }
    APlayerController* target = findControllerWithIdentity(id);
    USessionRelayComponent* relay = getRelayOf(target);
    if(target == nullptr || target->IsLocalController() || relay == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_UnknownPlayer.GetTag());
    }
    handover = FS_HandoverRun();
    handover.state = E_HandoverPhase::Requested;
    handover.target = target;
    handover.targetId = id;
    handover.confirmTimer = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &USessionSubsystem::onHandoverConfirmTimeout), UAwakenSessionSettings::get()->handoverConfirmSeconds);
    relay->clientHandoverRequested(settings.hostIdentityId, settings.hostDisplayName);
    return FS_SessionResult::ok();
}

FS_SessionResult USessionSubsystem::cancelHandover(){
    if(role != E_SessionRole::Host){
        return FS_SessionResult::fail(T_Session_FailReason_NotHost.GetTag());
    }
    if(handover.state == E_HandoverPhase::None){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    resetHandover();   // the old session is untouched
    return FS_SessionResult::ok();
}

bool USessionSubsystem::onHandoverConfirmTimeout(float deltaTime){
    handover.confirmTimer.Reset();
    if(handover.state == E_HandoverPhase::Requested){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
    }
    return false;
}

void USessionSubsystem::handleHandoverResponse(APlayerController* sender, bool accept){
    if(role != E_SessionRole::Host || handover.state != E_HandoverPhase::Requested || sender == nullptr || sender != handover.target.Get()){
        return;   // only the chosen player, only while the host waits for the answer
    }
    FTSTicker::GetCoreTicker().RemoveTicker(handover.confirmTimer);
    handover.confirmTimer.Reset();
    if(!accept){
        failHandover(T_Session_FailReason_HandoverDeclined.GetTag());   // a decline changes nothing, but the host gets a message
        return;
    }
    USessionRelayComponent* relay = getRelayOf(sender);
    if(relay == nullptr){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
        return;
    }
    handover.state = E_HandoverPhase::Exporting;

    // The copy includes the held states of away players (spec). Everyone in the roster is passed; the new host is among them.
    FS_HandoverIdentitySet include;
    TArray<FString> previousIds;
    for(const TPair<FString, FS_PlayerSlot>& entry : slots){
        include.ids.Add(entry.Key);
        if(entry.Key != handover.targetId){
            previousIds.Add(entry.Key);   // the old host included: everybody except the new host is invited after the restart
        }
    }
    FString tempFolder;
    FS_HandoverManifest manifest;
    const FS_SaveResult exported = getSave()->exportHandoverCopy(include, tempFolder, manifest);   // the Save extension of 18.1: you add it
    handover.tempFolder = tempFolder;   // set first, so a failure below deletes it
    if(!exported.success){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
        return;
    }
    manifest.settings = settings;
    manifest.previousPlayerIds = previousIds;
    handover.manifest = manifest;
    handover.state = E_HandoverPhase::Offered;
    handover.lastSentSeconds = FPlatformTime::Seconds();
    handover.watchTimer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USessionSubsystem::onHandoverWatch), 1.0f);
    relay->clientHandoverOffer(manifest);
}

/** A stalled ack (or a target that never answers the offer) for handoverCopySeconds cancels everything. */
bool USessionSubsystem::onHandoverWatch(float deltaTime){
    if(handover.state != E_HandoverPhase::Offered && handover.state != E_HandoverPhase::Copying){
        handover.watchTimer.Reset();
        return false;
    }
    if(FPlatformTime::Seconds() - handover.lastSentSeconds > UAwakenSessionSettings::get()->handoverCopySeconds){
        handover.watchTimer.Reset();
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
        return false;
    }
    return true;
}

void USessionSubsystem::handleHandoverReady(APlayerController* sender, bool hasRoom){
    if(role != E_SessionRole::Host || handover.state != E_HandoverPhase::Offered || sender == nullptr || sender != handover.target.Get()){
        return;
    }
    if(!hasRoom){
        failHandover(T_Session_FailReason_HandoverNoRoom.GetTag());   // refused up front, before any chunk is sent
        return;
    }
    handover.state = E_HandoverPhase::Copying;
    handover.fileIndex = 0;
    handover.offset = 0;
    sendNextHandoverChunk();
}

/** Host, step 6: one chunk in flight. The next chunk goes out only after the ack for the last one: a flood of reliable calls overflows the reliable buffer and closes the connection. */
void USessionSubsystem::sendNextHandoverChunk(){
    if(handover.fileIndex >= handover.manifest.files.Num()){
        return;   // every file sent: wait for serverHandoverDone
    }
    USessionRelayComponent* relay = getRelayOf(handover.target.Get());
    if(relay == nullptr){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
        return;
    }
    const FString path = handover.tempFolder / handover.manifest.files[handover.fileIndex].relativePath;
    TArray<uint8> bytes;
    const int32 chunk = UAwakenSessionSettings::get()->handoverChunkBytes;
    if(!readFileRange(path, handover.offset, chunk, bytes)){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());
        return;
    }
    relay->clientHandoverChunk(handover.fileIndex, handover.offset, bytes);
    handover.lastSentSeconds = FPlatformTime::Seconds();   // real time: the copy timeout watches this
}

void USessionSubsystem::handleHandoverAck(APlayerController* sender, int32 fileIndex, int32 nextOffset){
    if(role != E_SessionRole::Host || handover.state != E_HandoverPhase::Copying || sender == nullptr || sender != handover.target.Get() || fileIndex != handover.fileIndex){
        return;   // only the chosen player, only the file in flight
    }
    handover.offset = nextOffset;
    if(nextOffset >= handover.manifest.files[fileIndex].bytes){
        handover.fileIndex++;
        handover.offset = 0;
    }
    handover.lastSentSeconds = FPlatformTime::Seconds();
    sendNextHandoverChunk();
}

void USessionSubsystem::handleHandoverDone(APlayerController* sender, bool verified){
    if(role != E_SessionRole::Host || handover.state != E_HandoverPhase::Copying || sender == nullptr || sender != handover.target.Get()){
        return;
    }
    if(!verified){
        failHandover(T_Session_FailReason_HandoverFailed.GetTag());   // the session goes on
        return;
    }
    // The old session ends ONLY after a verified copy. endSession checks that Game Flow is still InGame first:
    // if it is not, the handover fails with Busy and the session goes on. On success resetAll also removes the temp folder.
    const FS_SessionResult ended = endSession(T_Session_EndReason_HostHandover.GetTag());
    if(!ended.success){
        failHandover(ended.failReasonTag);
    }
}

void USessionSubsystem::failHandover(const FGameplayTag& reason){
    resetHandover();
    onHandoverResult.Broadcast(FS_SessionResult::fail(reason));
}

void USessionSubsystem::resetHandover(){
    FTSTicker::GetCoreTicker().RemoveTicker(handover.confirmTimer);
    FTSTicker::GetCoreTicker().RemoveTicker(handover.watchTimer);
    if(!handover.tempFolder.IsEmpty()){
        IFileManager::Get().DeleteDirectory(*handover.tempFolder, false, true);   // delete the temp folder after the transfer, successful or not
    }
    handover = FS_HandoverRun();
}

// ---- target side ----

void USessionSubsystem::handleHandoverRequested(const FString& fromIdentityId, const FString& fromDisplayName){
    if(role != E_SessionRole::Guest){
        return;
    }
    FS_SessionHandoverMessage message;
    message.fromIdentityId = fromIdentityId;
    message.fromDisplayName = fromDisplayName;
    broadcastMessage(GetGameInstance(), T_Session_HandoverRequested.GetTag(), message);   // the HandoverConfirm screen shows
}

FS_SessionResult USessionSubsystem::respondToHandover(bool accept){
    if(role != E_SessionRole::Guest){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    USessionRelayComponent* relay = getLocalRelay();
    if(relay == nullptr){
        return FS_SessionResult::fail(T_Session_FailReason_WrongPhase.GetTag());
    }
    relay->serverRespondHandover(accept);
    return FS_SessionResult::ok();
}

void USessionSubsystem::handleHandoverOffer(const FS_HandoverManifest& manifest){
    USessionRelayComponent* relay = getLocalRelay();
    if(role != E_SessionRole::Guest || relay == nullptr){
        return;
    }
    resetHandoverReceive();
    // A malformed manifest must not write outside the folder. The contract has no "refuse" call, so it answers like a disk that has no room.
    for(const FS_HandoverFileInfo& file : manifest.files){
        if(!isSafeRelativePath(file.relativePath) || file.bytes < 0){
            relay->serverHandoverReady(false);
            return;
        }
    }
    // Free disk for totalBytes plus 20 percent (Verify GetDiskTotalAndFreeSpace in 5.8).
    uint64 totalDisk = 0;
    uint64 freeDisk = 0;
    const FString root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SessionHandover"));
    IFileManager::Get().MakeDirectory(*root, true);
    const uint64 needed = static_cast<uint64>(manifest.totalBytes) + static_cast<uint64>(manifest.totalBytes) / 5;
    if(!FPlatformMisc::GetDiskTotalAndFreeSpace(root, totalDisk, freeDisk) || freeDisk < needed){
        relay->serverHandoverReady(false);
        return;
    }
    handoverReceive.active = true;
    handoverReceive.manifest = manifest;
    handoverReceive.folder = FPaths::Combine(root, FGuid::NewGuid().ToString(EGuidFormats::Digits));
    handoverReceive.fileIndex = 0;
    handoverReceive.expectedOffset = 0;
    IFileManager::Get().MakeDirectory(*handoverReceive.folder, true);
    relay->serverHandoverReady(true);
    if(manifest.files.Num() == 0){
        finishHandoverReceive();
    }
}

void USessionSubsystem::handleHandoverChunk(int32 fileIndex, int32 offset, const TArray<uint8>& bytes){
    USessionRelayComponent* relay = getLocalRelay();
    if(!handoverReceive.active || relay == nullptr || !handoverReceive.manifest.files.IsValidIndex(handoverReceive.fileIndex)){
        return;
    }
    if(fileIndex != handoverReceive.fileIndex || offset != handoverReceive.expectedOffset){
        relay->serverHandoverAck(handoverReceive.fileIndex, handoverReceive.expectedOffset);   // not the next expected offset: ack the expected one again
        return;
    }
    const FS_HandoverFileInfo& info = handoverReceive.manifest.files[fileIndex];
    if(static_cast<int64>(offset) + bytes.Num() > info.bytes){
        relay->serverHandoverDone(false);   // more bytes than the manifest says: the copy is broken
        resetHandoverReceive();
        return;
    }
    if(!appendFileBytes(handoverReceive.folder / info.relativePath, bytes)){
        relay->serverHandoverDone(false);
        resetHandoverReceive();
        return;
    }
    const int32 nextOffset = offset + bytes.Num();
    handoverReceive.expectedOffset = nextOffset;
    if(nextOffset >= info.bytes){
        handoverReceive.fileIndex++;
        handoverReceive.expectedOffset = 0;
    }
    relay->serverHandoverAck(fileIndex, nextOffset);
    if(handoverReceive.fileIndex >= handoverReceive.manifest.files.Num()){
        finishHandoverReceive();
    }
}

/** Step 7 of the sequence: md5 of each file against the manifest, then importHandoverCopy (the Save extension of 18.1). */
void USessionSubsystem::finishHandoverReceive(){
    USessionRelayComponent* relay = getLocalRelay();
    if(!handoverReceive.active || relay == nullptr){
        return;
    }
    for(const FS_HandoverFileInfo& file : handoverReceive.manifest.files){
        const FString path = handoverReceive.folder / file.relativePath;
        const FMD5Hash hash = FMD5Hash::HashFile(*path);
        if(!hash.IsValid() || !LexToString(hash).Equals(file.md5, ESearchCase::IgnoreCase)){
            relay->serverHandoverDone(false);
            resetHandoverReceive();   // the received folder is deleted
            return;
        }
    }
    FString slotName;
    const FS_SaveResult imported = getSave()->importHandoverCopy(handoverReceive.manifest, handoverReceive.folder, slotName);
    if(!imported.success){
        relay->serverHandoverDone(false);
        resetHandoverReceive();
        return;
    }
    // Step 9 of the sequence: the target keeps pendingHandover and raises Session.Ended(HostHandover) like every guest when the host closes the session.
    pendingHandover.slotName = slotName;
    pendingHandover.settings = handoverReceive.manifest.settings;
    pendingHandover.previousPlayerIds = handoverReceive.manifest.previousPlayerIds;
    resetHandoverReceive();
    relay->serverHandoverDone(true);
}

void USessionSubsystem::resetHandoverReceive(){
    if(!handoverReceive.folder.IsEmpty()){
        IFileManager::Get().DeleteDirectory(*handoverReceive.folder, false, true);
    }
    handoverReceive = FS_HandoverReceive();
}

// ============================================================================
// Step 21. Developer tools. Compiled out of Shipping, like the handshake ones.
// ============================================================================

void USessionSubsystem::dumpState() const{
    const double now = FPlatformTime::Seconds();
    UE_LOG(LogAwakenSession, Log, TEXT("Session: phase=%d role=%d room=%s maxPlayers=%d visibility=%d hasPassword=%d reconnecting=%d"),
        static_cast<int32>(phase), static_cast<int32>(role), *roomId, settings.maxPlayers, static_cast<int32>(settings.visibility), settings.hasPassword ? 1 : 0, reconnecting ? 1 : 0);   // never the secrets
    for(const TPair<FString, FS_PlayerSlot>& entry : slots){
        const FS_PlayerSlot& slot = entry.Value;
        const double left = slot.stateUntilRealTime > 0.0 ? FMath::Max(0.0, slot.stateUntilRealTime - now) : 0.0;
        UE_LOG(LogAwakenSession, Log, TEXT("  slot %s name=%s state=%d secondsLeft=%.0f"), *entry.Key, *slot.displayName, static_cast<int32>(slot.state), left);
    }
    UE_LOG(LogAwakenSession, Log, TEXT("  seats in use: %d of %d"), countSeats(FString()), settings.maxPlayers);
    for(const TPair<FString, FString>& entry : admissionSources){
        UE_LOG(LogAwakenSession, Log, TEXT("  admission %s from source %s"), *entry.Key, *entry.Value);
    }
    for(const FString& id : bannedIds){
        UE_LOG(LogAwakenSession, Log, TEXT("  banned %s"), *id);
    }
    for(const TPair<FString, TWeakObjectPtr<APawn>>& entry : keptPawns){
        UE_LOG(LogAwakenSession, Log, TEXT("  kept pawn for %s: %s"), *entry.Key, entry.Value.IsValid() ? *entry.Value->GetName() : TEXT("gone"));
    }
}

#if !UE_BUILD_SHIPPING

void USessionSubsystem::devForceHost(){
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(role != E_SessionRole::None || handshake == nullptr || transport == nullptr){
        return;
    }
    const FS_PlayerIdentity identity = handshake->refreshLocalIdentity();
    settings = FS_SessionSettings();
    settings.maxPlayers = UAwakenSessionSettings::get()->maxPlayers;
    settings.buildNumber = handshake->getLocalBuildInfo().buildNumber;
    settings.contentHash = handshake->getLocalBuildInfo().contentHash;
    settings.hostIdentityId = identity.primaryId;
    secrets = FS_SessionSecrets();
    secrets.inviteSecret = FSessionRules::makeInviteSecret();
    role = E_SessionRole::Host;
    phase = E_SessionPhase::Running;
    TWeakObjectPtr<USessionSubsystem> weakThis(this);
    transport->createRoom(makeRoomInfo(), [weakThis](bool ok, const FString& newRoomId){
        if(USessionSubsystem* self = weakThis.Get()){
            self->roomId = ok ? newRoomId : FString();
        }
    });
    handshake->setSessionMode(E_SessionMode::P2PCoop, true);
    handshake->registerJoinGate(this);
    bindTransport();
    if(UWorld* world = GetWorld()){
        for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
            if(APlayerController* controller = it->Get()){
                handlePlayerLoggedIn(controller);   // the host's own slot (and anyone already connected)
            }
        }
    }
    UE_LOG(LogAwakenSession, Log, TEXT("DevHost: this machine is now a co-op host in phase Running."));
}

void USessionSubsystem::devAddFriend(const FString& peerId){
    if(UNullSessionTransport* nullTransport = Cast<UNullSessionTransport>(transport)){
        nullTransport->addDevFriend(USessionHandshakeSubsystem::normalizePeerId(peerId));
    }
}

static FAutoConsoleCommandWithWorldAndArgs sessionDumpCommand(
    TEXT("Awaken.Session.Dump"), TEXT("Prints the session state. Never prints secrets."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            session->dumpState();
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionDevHostCommand(
    TEXT("Awaken.Session.DevHost"), TEXT("Puts this machine in role Host, phase Running, with the Null transport. For PIE tests without a platform."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            session->devForceHost();
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionDevFriendCommand(
    TEXT("Awaken.Session.DevFriend"), TEXT("Awaken.Session.DevFriend <id>: adds an id to the Null transport's friend set (Locked tests)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            if(args.Num() > 0){
                session->devAddFriend(args[0]);
            }
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionResetLinkCommand(
    TEXT("Awaken.Session.ResetLink"), TEXT("Calls the real resetInviteLink (host). Prints that it was reset, never the secret."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            const FS_SessionResult result = session->resetInviteLink();
            if(result.success){
                UE_LOG(LogAwakenSession, Log, TEXT("ResetLink: the invite link was reset. Older links no longer work."));   // never the secret
            }else{
                UE_LOG(LogAwakenSession, Log, TEXT("ResetLink refused: %s"), *result.failReasonTag.ToString());
            }
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionDevDropCommand(
    TEXT("Awaken.Session.DevDrop"), TEXT("Awaken.Session.DevDrop <id>: kicks a connection without a leave announcement (a lost connection)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        USessionSubsystem* session = USessionSubsystem::get(world);
        if(session == nullptr || args.Num() == 0 || world == nullptr){
            return;
        }
        const FString id = USessionHandshakeSubsystem::normalizePeerId(args[0]);
        for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
            APlayerController* controller = it->Get();
            if(controller != nullptr && !controller->IsLocalController() && controller->PlayerState != nullptr
                && USessionHandshakeSubsystem::normalizePeerId(session->getIdentityOf(controller->PlayerState).primaryId) == id){
                AGameModeBase* gameMode = world->GetAuthGameMode();
                if(gameMode != nullptr && gameMode->GameSession != nullptr){
                    gameMode->GameSession->KickPlayer(controller, FText::FromString(TEXT("DevDrop")));   // no announcement: the leave runs as ConnectionLost
                }
            }
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionDevRemoveCommand(
    TEXT("Awaken.Session.DevRemove"), TEXT("Awaken.Session.DevRemove <id>: calls the real removePlayer."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            if(args.Num() > 0){
                session->removePlayer(args[0]);
            }
        }
    }));

static FAutoConsoleCommandWithWorldAndArgs sessionDevBanCommand(
    TEXT("Awaken.Session.DevBan"), TEXT("Awaken.Session.DevBan <id>: calls the real banPlayer."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
        if(USessionSubsystem* session = USessionSubsystem::get(world)){
            if(args.Num() > 0){
                session->banPlayer(args[0]);
            }
        }
    }));

#endif
