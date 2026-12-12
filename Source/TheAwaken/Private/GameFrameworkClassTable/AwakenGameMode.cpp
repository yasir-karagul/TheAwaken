// Private/GameFrameworkClassTable/AwakenGameMode.cpp
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "GameFrameworkClassTable/AwakenPlayerController.h"
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "DialogueFramework/DialogueComponent.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CarryEncumbranceFramework/UBFL_Carry.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "CraftingFramework/UBFL_Crafting.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionLobbyFramework/SessionRelayComponent.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/OnlineReplStructs.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
#include "SessionHandshakeFramework/NullPlatformAuthProvider.h"

// TEMPORARY dev stand-in for Doc B20 (Session Lobby), which would normally run the handshake before the engine connection opens.
// It applies only while the handshake uses the Null provider (editor and development builds), so a Shipping build never compiles it.
// Off by default (SIM-HAND-001, decided 2026-12-10): with it on, guests skip B20's ban, seat and "not accepting" checks. Set it to 1 for quick
// everyday co-op testing. The dev identity is stable per machine (built from the net id), so rejoin and per-player Character files work.
static TAutoConsoleVariable<int32> cvarHandshakeDevAdmitAll(
    TEXT("Awaken.Handshake.DevAdmitAll"), 0,
    TEXT("Non-shipping, Null provider only: 1 admits every remote peer with a stable dev identity, skipping Doc B20's checks. Default 0."));

static bool devAdmitsEveryone(const USessionHandshakeSubsystem* handshake){
    return cvarHandshakeDevAdmitAll.GetValueOnGameThread() != 0
        && handshake != nullptr
        && Cast<UNullPlatformAuthProvider>(handshake->getProvider()) != nullptr;
}
#endif

AAwakenGameMode::AAwakenGameMode(){
    GameStateClass = AAwakenGameState::StaticClass();
    PlayerStateClass = AAwakenPlayerState::StaticClass();
    PlayerControllerClass = AAwakenPlayerController::StaticClass();
    DefaultPawnClass = AAwakenCharacter::StaticClass();
}

USessionHandshakeSubsystem* AAwakenGameMode::getHandshake() const{
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USessionHandshakeSubsystem>() : nullptr;
}

USessionSubsystem* AAwakenGameMode::getSession() const{
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
}

UGameFlowSubsystem* AAwakenGameMode::getGameFlow() const{
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
}

void AAwakenGameMode::PreLogin(const FString& options, const FString& address, const FUniqueNetIdRepl& uniqueId, FString& errorMessage){
    Super::PreLogin(options, address, uniqueId, errorMessage);
    if(!errorMessage.IsEmpty()){
        return;
    }
    // PreLogin only ever sees a REMOTE connection, so it needs a live admission in every mode. A missing subsystem fails closed (Doc B05 3.2).
    USessionHandshakeSubsystem* handshake = getHandshake();
#if !UE_BUILD_SHIPPING
    if(devAdmitsEveryone(handshake)){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("Handshake dev door: a remote peer is admitted without a check (Awaken.Handshake.DevAdmitAll)."));
        return;
    }
#endif
    const FString peerId = USessionHandshakeSubsystem::peerIdFromUniqueNetId(uniqueId);
    // Doc B20 Step 10: the host's own checks first. The world must be ready, the peer not banned, a seat free. The tag travels as the refusal text.
    if(const USessionSubsystem* session = getSession()){
        const FGameplayTag refusal = session->evaluateEngineDoor(peerId);
        if(refusal.IsValid()){
            errorMessage = refusal.ToString();
            return;
        }
    }
    if(handshake == nullptr || !handshake->hasLiveAdmission(peerId)){
        errorMessage = T_Session_JoinFailReason_OwnershipUnverified.GetTag().ToString();
    }
}

void AAwakenGameMode::PostLogin(APlayerController* newPlayer){
    if(newPlayer == nullptr || newPlayer->PlayerState == nullptr){
        Super::PostLogin(newPlayer);
        return;
    }

    // The identity is written BEFORE Super::PostLogin. The engine's PostLogin starts the player (HandleStartingNewPlayer), and Doc B06's
    // restore must find the identity already on the PlayerState.
    USessionHandshakeSubsystem* handshake = getHandshake();
    if(newPlayer->IsLocalController()){
        if(handshake != nullptr){
            handshake->applyLocalPlayer(newPlayer->PlayerState);   // the host's own player, or the offline player
        }
    }else{
        // A remote controller with no valid admission is never let in, in any mode.
        const FString peerId = USessionHandshakeSubsystem::peerIdFromUniqueNetId(newPlayer->PlayerState->GetUniqueId());
        FS_JoinValidationResult admitted;
        bool admittedOk = handshake != nullptr
            && handshake->tryConsumeAdmission(peerId, admitted)
            && handshake->applyJoinResultToPlayerState(newPlayer->PlayerState, admitted);
#if !UE_BUILD_SHIPPING
        if(!admittedOk && devAdmitsEveryone(handshake)){
            // The dev identity is made from the net id (the Null subsystem's id is stable per machine), so a returning player is matched to
            // their held state and Character file. A PIE client with no net id falls back to the engine's player id (new on every join).
            FS_JoinValidationResult devResult;
            devResult.allowed = true;
            devResult.identity.primaryId = !peerId.IsEmpty() ? FString::Printf(TEXT("dev-%s"), *peerId)
                : FString::Printf(TEXT("dev-%d"), newPlayer->PlayerState->GetPlayerId());
            devResult.identity.kind = E_PlayerIdKind::LocalFallback;
            devResult.platformDisplayName = newPlayer->PlayerState->GetPlayerName();
            admittedOk = handshake->applyJoinResultToPlayerState(newPlayer->PlayerState, devResult);
        }
#endif
        if(!admittedOk){
            // The admission ran out between PreLogin and here, or the write was refused (a different id on a reused PlayerState).
            if(handshake != nullptr){
                handshake->releasePeer(peerId);
            }
            GameSession->KickPlayer(newPlayer, FText::FromString(T_Session_JoinFailReason_OwnershipUnverified.GetTag().ToString()));
            return;
        }
    }

    // Doc B20 Step 10: the session records the player (and sends a second connection of the same identity away) BEFORE B06's restore starts,
    // so the held state of the old connection exists when this player's restore looks for it.
    if(USessionSubsystem* session = getSession()){
        session->handlePlayerLoggedIn(newPlayer);
    }
    // Doc R07 guide Step 4: the mesh is picked before Super::PostLogin, which spawns the pawn (PossessedBy must see the index).
    if(AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(newPlayer->PlayerState)){
        awakenState->assignRandomMesh(UCharacterAnimationSettings::get()->loadMeshPool());
    }
    Super::PostLogin(newPlayer);
    // From here Doc B06 runs P1 to P6. P1 is done: the identity is on the PlayerState.
}

void AAwakenGameMode::ChangeName(AController* controller, const FString& newName, bool nameChange){
    if(nameChange){
        return;   // a player asked for a new name (SetName, ServerChangeName): refused (Doc B05 3.4). The handshake writes the name with SetPlayerName, which does not pass here
    }
    Super::ChangeName(controller, newName, nameChange);   // the engine's automatic first name still goes through; the handshake overwrites it
}

void AAwakenGameMode::Logout(AController* exiting){
    // Doc B20 Step 13: when the session owns this leave, its pipeline has already raised Session.PlayerLeft, and runLeaveCleanups ran from that listener.
    // handleLeaving returns false for the host's own player and for anyone the session never admitted: those use the stand-in cleanups of before B20.
    USessionSubsystem* session = getSession();
    APlayerController* controller = Cast<APlayerController>(exiting);
    const bool handled = session != nullptr && controller != nullptr && session->handleLeaving(controller);
    if(!handled){
        runStandInCleanups(exiting);
    }
    Super::Logout(exiting);
}

// What Logout did before B20 (Doc R12 11.4 sleep wait, Doc R17 3.2 b cinematic record, Doc B18 A89 interaction hold). Kept unchanged for the leaves the session does not own.
void AAwakenGameMode::runStandInCleanups(AController* exiting){
    // Doc R11 3.6 (PlayerLeft): the leaving player's conversation ends at once and the NPC is free again. Nothing is granted for steps not reached.
    // Before the Interaction block: the conversation must end while the pawn and the PlayerState still exist. Safe to run twice.
    if(UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(exiting)){
        dialogue->closeDialogue(E_DialogueEndReason::PlayerLeft);
    }
    if(exiting != nullptr && exiting->PlayerState != nullptr){
        // Doc B09 3.11 (127e): the same, for a leave the session does not own.
        if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
            transport->handlePlayerLeft(exiting->PlayerState);
        }
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelSleepWait(exiting->PlayerState);
        }
        if(UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this)){
            cinematic->handlePlayerLeft(exiting->PlayerState);
        }
    }
    if(exiting != nullptr){
        if(const APawn* pawn = exiting->GetPawn()){
            if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
                interaction->onPlayerLeft();
            }
        }
    }
}

// Doc B20 Step 13: the full list, run while the pawn is still the player's. Every call is safe for a player that is not registered, and safe to run twice.
void AAwakenGameMode::onSessionPlayerLeft(FGameplayTag channel, const FS_SessionPlayerMessage& message){
    if(APlayerState* player = message.playerState.Get()){
        runLeaveCleanups(player);
    }
}

void AAwakenGameMode::runLeaveCleanups(APlayerState* player){
    if(player == nullptr){
        return;
    }
    // Doc R11 3.6 (PlayerLeft): this is the Session.PlayerLeft listener the Dialogue guide (Step 16, Doc B20) waited for. The conversation ends
    // while the pawn and the PlayerState still exist. Safe to run twice (the stand-in in runStandInCleanups calls it too).
    if(UDialogueComponent* dialogue = UDialogueComponent::findForPlayerState(player)){
        dialogue->closeDialogue(E_DialogueEndReason::PlayerLeft);
    }
    // Doc B09 3.11 (127e): a rider whose connection drops is placed at the end the ride heads to, while the pawn exists.
    if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
        transport->handlePlayerLeft(player);
    }
    // Doc R07 9.5: a climber whose connection drops is placed at the bottom of the route (Disconnected).
    if(const ACharacter* character = Cast<ACharacter>(player->GetPawn())){
        if(UAwakenMovementComponent* movement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement())){
            movement->handleOwnerLeft();
        }
    }
    if(const APawn* pawn = player->GetPawn()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->onPlayerLeft();
        }
    }
    UBFL_Crafting::handlePlayerLeft(player);
    UBFL_Carry::handlePlayerLeft(player);
    UBFL_Inventory::handlePlayerLeft(player);
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        time->cancelSleepWait(player);
    }
    if(UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this)){
        cinematic->handlePlayerLeft(player);
    }
}

void AAwakenGameMode::BeginPlay(){
    Super::BeginPlay();
    // Doc R17 9c: the host hears every Cinematic.SceneStarted raised on this machine (a guest's from openRecord, its own player's from playLocalScene).
    cinematicStartedHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_Cinematic_SceneStarted.GetTag(), this, &AAwakenGameMode::onCinematicSceneStarted);
    // Doc B20 Step 13: the host's cleanups of every framework run from Session.PlayerLeft.
    sessionLeftHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_Session_PlayerLeft.GetTag(), this, &AAwakenGameMode::onSessionPlayerLeft);
}

void AAwakenGameMode::EndPlay(const EEndPlayReason::Type endPlayReason){
    cinematicStartedHandle.Unregister();
    sessionLeftHandle.Unregister();   // the handle's own Unregister, like the PlayerState listener: safe while the world is torn down
    Super::EndPlay(endPlayReason);
}

// Doc R17 decision 22 (designer ruling A): a player in a scene counts as awake (R12), so a player who was already registered for the group sleep leaves the wait.
// The listener picks its target from the message and does not filter on the local player (decision 4).
void AAwakenGameMode::onCinematicSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(message.player == nullptr){
        return;
    }
    // cancelSleepWait does nothing for a player who is not waiting.
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        time->cancelSleepWait(message.player);
        UE_LOG(LogAwakenCinematic, Log, TEXT("scene started: %s asked to leave the sleep wait"), *message.player->GetPlayerName());
    }
}

// Doc B06 3.6. Super::StartPlay has run, so every actor in the level, the GameState and its components included, has begun play
// and every World participant is registered with Save. Only now can the World restore run (Save: a record with no registered participant fails).
void AAwakenGameMode::StartPlay(){
    Super::StartPlay();
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("StartPlay: no UGameFlowSubsystem. Players are released with no restore."));
        onWorldRestoreFinished();
        return;
    }
    gameFlow->onGameLevelReady(this);   // runs the World restore (or the new-world setup), then calls onWorldRestoreFinished
}

void AAwakenGameMode::HandleStartingNewPlayer_Implementation(APlayerController* newPlayer){
    if(!worldRestored){
        pendingPlayers.AddUnique(newPlayer);
        return;
    }
    beginPlayerRestore(newPlayer);
}

void AAwakenGameMode::onWorldRestoreFinished(){
    // Review B06-B21-2: raised on the host from INSIDE this function, before the held players are released. The environment manager (Doc B21)
    // snaps to the restored time, weather and water state with no blend.
    if(UGameFlowSubsystem* gameFlow = getGameFlow()){
        gameFlow->raiseWorldRestored();
    }
    worldRestored = true;
    // Moved out first: a failing restore may travel away while we iterate.
    const TArray<TWeakObjectPtr<APlayerController>> held = MoveTemp(pendingPlayers);
    pendingPlayers.Reset();
    const UGameFlowSubsystem* gameFlow = getGameFlow();
    for(const TWeakObjectPtr<APlayerController>& weakPlayer : held){
        if(gameFlow != nullptr && gameFlow->isLoadAborted()){
            break;   // the local player's load already failed and the game is leaving this level: restoring the guests would be wasted work
        }
        if(weakPlayer.IsValid()){
            beginPlayerRestore(weakPlayer.Get());
        }
    }
}

void AAwakenGameMode::beginPlayerRestore(APlayerController* player){
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr){
        RestartPlayer(player);   // no Game Flow: a plain engine start, as before B06
        // Doc B15 3.4: the same recheck as after P6 below, kept so this fallback behaves as the project did before B06.
        AAreaTriggerVolume::recheckPlayer(this, player->GetPawn());
        return;
    }
    // Doc B06 3.6 P1 to P6. P3 spawns with RestartPlayerAtTransform, never with the default start.
    const FS_GameFlowResult result = gameFlow->restorePlayer(this, player);
    if(result.success){
        // K34 (Doc B02 CP9.6, B20): a player back inside the hold gets the life state they left in, or their kept pawn's outcome.
        if(USessionSubsystem* session = getSession()){
            session->applyHeldLifeState(player);
        }
        // Doc B15 3.4: a player placed inside a volume gets no reliable overlap event. Step P6 has run (GroundReady, the cover lifts) and the unlock set
        // is restored, so prerequisites are judged on the restored set. This is the place Doc B15 3.4 names for the call.
        AAreaTriggerVolume::recheckPlayer(this, player->GetPawn());
        // Doc B20 Step 12 (G6): the guest's cover waits for PawnReady and CharacterRestored. B06 opens them only for the local controller, so the host says "your restore is finished".
        if(!player->IsLocalController()){
            if(USessionRelayComponent* relay = player->FindComponentByClass<USessionRelayComponent>()){
                relay->clientPlayerRestoreFinished();
            }
        }
        return;
    }
    if(player->IsLocalController()){
        gameFlow->failLoad(result.failReasonTag, true);   // decision D4: the host's own player cannot restore, so the load is abandoned
        return;
    }
    // A remote guest who cannot be restored does not join. The host's world is fine. The session runs the leave (cause RestoreFailed: no hold, the
    // character data stays as Save has it) and closes the connection with the failure tag as the kick text, which the join-failed screen shows.
    if(USessionSubsystem* session = getSession()){
        session->kickPlayer(player, E_LeaveCause::RestoreFailed, result.failReasonTag);
        return;
    }
    GameSession->KickPlayer(player, FText::FromString(result.failReasonTag.ToString()));
}