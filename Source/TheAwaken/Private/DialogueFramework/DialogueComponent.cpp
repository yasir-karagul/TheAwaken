// Private/DialogueFramework/DialogueComponent.cpp
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueRules.h"
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/DialogueSettings.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CarryEncumbranceFramework/UBFL_Carry.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "Engine/World.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

DEFINE_LOG_CATEGORY(LogAwakenDialogue);

UDialogueComponent::UDialogueComponent(){
    SetIsReplicatedByDefault(true);   // RPCs need it. No replicated properties (R11 6).
    PrimaryComponentTick.bCanEverTick = false;   // Doc02 5: nothing here polls. Two timers run only while a conversation is open.
}

// ---------------------------------------------------------------------------------------------------------------------
// Wiring
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::BeginPlay(){
    Super::BeginPlay();
    // The host (every controller) and the owning machine listen. R11 3.6 SessionEnded: GameFlow.LoadStarted clears the local state.
    if(GetOwner() != nullptr && (GetOwner()->HasAuthority() || isLocalOwner())){
        loadStartedHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_GameFlow_LoadStarted.GetTag(), this, &UDialogueComponent::onLoadStarted);
    }
}

void UDialogueComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    // The world may be going away: release what we hold, but raise nothing (no messages, no RPCs) while it is torn down.
    if(isSessionOpen){
        endConversation(E_DialogueEndReason::SessionEnded, false);
    }
    loadStartedHandle.Unregister();
    Super::EndPlay(endPlayReason);
}

UDialogueComponent* UDialogueComponent::findForPlayer(const AActor* pawnOrController){
    if(pawnOrController == nullptr){
        return nullptr;
    }
    const AController* controller = Cast<AController>(pawnOrController);
    if(controller == nullptr){
        const APawn* pawn = Cast<APawn>(pawnOrController);
        controller = pawn != nullptr ? pawn->GetController() : nullptr;
    }
    return controller != nullptr ? controller->FindComponentByClass<UDialogueComponent>() : nullptr;
}

UDialogueComponent* UDialogueComponent::findForPlayerState(const APlayerState* playerState){
    // Host side: the PlayerState's owner is the controller. GetPlayerController() is what the rest of the project uses (Cinematic, Stats).
    const AController* controller = playerState != nullptr ? playerState->GetPlayerController() : nullptr;
    return controller != nullptr ? controller->FindComponentByClass<UDialogueComponent>() : nullptr;
}

APlayerState* UDialogueComponent::getPlayerState() const{
    const AController* controller = Cast<AController>(GetOwner());
    return controller != nullptr ? controller->PlayerState : nullptr;
}

UAbilitySystemComponent* UDialogueComponent::getAbilitySystem() const{
    // The ASC lives on the PlayerState for players (Doc02 18, D5).
    return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(getPlayerState());
}

bool UDialogueComponent::isLocalOwner() const{
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    return controller != nullptr && controller->IsLocalController();
}

// The host is the player whose controller is local on the machine that has authority. Offline, the player is the host (R11 3.1).
bool UDialogueComponent::isHostPlayer() const{
    return GetOwner() != nullptr && GetOwner()->HasAuthority() && isLocalOwner();
}

const FS_DialogueNode* UDialogueComponent::findCurrentNode() const{
    return (isSessionOpen && activeTree != nullptr) ? activeTree->findNode(currentNodeId) : nullptr;
}

FGameplayTag UDialogueComponent::endReasonTag(E_DialogueEndReason reason){
    // One switch, tested for completeness (Step 15, test Awaken.Dialogue.EndReasonTags).
    switch(reason){
        case E_DialogueEndReason::Completed:
            return T_Dialogue_EndReason_Completed.GetTag();
        case E_DialogueEndReason::ClosedByPlayer:
            return T_Dialogue_EndReason_ClosedByPlayer.GetTag();
        case E_DialogueEndReason::Idle:
            return T_Dialogue_EndReason_Idle.GetTag();
        case E_DialogueEndReason::PlayerLeft:
            return T_Dialogue_EndReason_PlayerLeft.GetTag();
        case E_DialogueEndReason::NPCDied:
            return T_Dialogue_EndReason_NPCDied.GetTag();
        case E_DialogueEndReason::FailedStep:
            return T_Dialogue_EndReason_FailedStep.GetTag();
        case E_DialogueEndReason::SessionEnded:
            return T_Dialogue_EndReason_SessionEnded.GetTag();
        case E_DialogueEndReason::TimedOut:
            return T_Dialogue_EndReason_TimedOut.GetTag();
        case E_DialogueEndReason::SceneTookNPC:
            return T_Dialogue_EndReason_SceneTookNPC.GetTag();
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------------------------------------------------

bool UDialogueComponent::isTalking() const{
    return isSessionOpen || localPresentation.isOpen;
}

FS_DialoguePresentation UDialogueComponent::getPresentation() const{
    return localPresentation;
}

bool UDialogueComponent::isPlayerTalking(const APlayerState* playerState){
    const UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(playerState);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active);
}

bool UDialogueComponent::isNpcBusy(const AActor* npc){
    if(npc == nullptr || !npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        return false;
    }
    return IBPI_DialogueNpc::Execute_getTalkingPlayer(npc) != nullptr;
}

// R11 3.3a. The checks run in the fixed order of FDialogueRules::validateStart; a check that is never reached is never evaluated.
bool UDialogueComponent::canStartDialogue(const AActor* npc, FGameplayTag& outReason) const{
    const bool isHost = GetOwner() != nullptr && GetOwner()->HasAuthority();
    const APlayerState* playerState = getPlayerState();
    const UDialogueSettings* settings = UDialogueSettings::get();
    const bool isNpc = npc != nullptr && npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass());
    UDA_DialogueTree* tree = nullptr;

    FDialogueStartProbe probe;
    probe.hasTreeAndAlive = [&](){
        if(!isNpc){
            return false;
        }
        const TSoftObjectPtr<UDA_DialogueTree> softTree = IBPI_DialogueNpc::Execute_getDialogueTree(npc);
        if(softTree.IsNull()){
            return false;   // no tree, no Talk (R16 3.3)
        }
        // G12. The host loads it (R16 keeps it loaded). A guest never loads it for a prompt check: it holds no reference, so the
        // asset would be loaded again on every check. It uses the tree only when it is already loaded.
        tree = isHost ? softTree.LoadSynchronous() : softTree.Get();
        if(isHost && tree == nullptr){
            return false;
        }
        return IBPI_DialogueNpc::Execute_isNpcAlive(npc);
    };
    probe.whoAllows = [&](){
        if(tree == nullptr){
            return true;   // a guest with the tree not loaded: the host decides HostOnly when the request arrives (Q14)
        }
        return FDialogueRules::whoAllows(tree->whoCanTalk, isHostPlayer());
    };
    probe.lockFree = [&](){
        if(!isHost){
            return true;   // the lock is host state; a client cannot see it. The host refuses with Busy.
        }
        const APlayerState* holder = IBPI_DialogueNpc::Execute_getTalkingPlayer(npc);
        return holder == nullptr || holder == playerState;
    };
    probe.playerStateAllows = [&](){
        if(playerState == nullptr){
            return false;
        }
        const AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(playerState);
        if(awakenState != nullptr && awakenState->getLifeState() != E_PlayerLifeState::Healthy){
            return false;   // Downed, Restrained, Arriving or Dead
        }
        if(isTalking()){
            return false;   // one conversation per player (3.2)
        }
        const UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this);
        if(cinematic != nullptr && cinematic->isPlayerInScene(playerState)){
            return false;   // the host record of the player's scene (R17 3.4)
        }
        return true;
    };
    probe.notHunted = [&](){
        return !isHost || !FDialogueSeams::isPlayerHunted(playerState);   // STAND-IN for B12 IsPlayerHunted
    };
    probe.cooldownPassed = [&](){
        if(!isHost || GetWorld() == nullptr){
            return true;
        }
        return FDialogueRules::isCooldownOver(GetWorld()->GetRealTimeSeconds(), lastEndRealSeconds, settings->cooldownSeconds);
    };
    probe.handsFree = [&](){
        const AController* controller = Cast<AController>(GetOwner());
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        return pawn == nullptr || !UBFL_Carry::isCarryActive(pawn);   // B07 IsCarryActive
    };
    return FDialogueRules::validateStart(probe, outReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Host: start
// ---------------------------------------------------------------------------------------------------------------------

FS_DialogueResult UDialogueComponent::startDialogue(AActor* npc){
    FS_DialogueResult result;
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        UE_LOG(LogAwakenDialogue, Warning, TEXT("startDialogue refused: only the host starts a conversation"));
        return result;
    }

    // 1. Validate everything first (Doc02 6). Nothing is changed before this passes.
    FGameplayTag reason;
    if(!canStartDialogue(npc, reason)){
        result.failReason = reason;
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("startDialogue(%s) refused: %s"), *GetNameSafe(npc), *reason.ToString());
        return result;
    }
    UDA_DialogueTree* tree = IBPI_DialogueNpc::Execute_getDialogueTree(npc).LoadSynchronous();
    APlayerState* playerState = getPlayerState();
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(tree == nullptr || tree->findNode(tree->entryNodeId) == nullptr || abilitySystem == nullptr || playerState == nullptr){
        // A content mistake (no entry node) or a player with no Ability System: no protection is possible, so no conversation starts.
        UE_LOG(LogAwakenDialogue, Error, TEXT("startDialogue(%s) refused: the tree has no entry node or the player has no Ability System"), *GetNameSafe(npc));
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        return result;
    }

    // 2. The lock first: it is the step that can lose a race between two players (R11 3.2, Q-09). All of this runs in one host frame.
    if(!IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, playerState)){
        result.failReason = T_Interaction_FailReason_Busy;
        return result;
    }

    // 3. Open the session. The replicated loose tag holds the player still, protects them and gates Talk (R11 3.5, R04-R08-IG23). VERIFY the call name.
    // UE 5.8 has no (Add|Remove)ReplicatedLooseGameplayTag (same pattern as Cinematic setProtection and the low-health tag): the loose tag is the
    // host's state, the minimal replication tag carries it to the other machines (the PlayerState ASC is in Mixed mode).
    abilitySystem->AddLooseGameplayTag(T_Dialogue_State_Active);
    abilitySystem->AddMinimalReplicationGameplayTag(T_Dialogue_State_Active);
    isSessionOpen = true;
    activeNpc = npc;
    npc->OnEndPlay.AddUniqueDynamic(this, &UDialogueComponent::onNpcEndPlay);   // F4: the NPC leaving the world ends the conversation
    activeTree = tree;
    activeNpcId = IBPI_DialogueNpc::Execute_getNpcId(npc);
    currentNodeId = NAME_None;

    // 4. The two timers (R11 3.5). World time, so the single-player pause freezes them (G4).
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(maxTimer, this, &UDialogueComponent::onMaxElapsed, UDialogueSettings::get()->maxConversationSeconds, false);
    }
    armIdleTimer();
    UE_LOG(LogAwakenDialogue, Log, TEXT("conversation started: %s with %s (tree %s)"), *playerState->GetPlayerName(), *GetNameSafe(npc), *tree->treeId.ToString());

    // 5. Show the entry node. If it ends the conversation at once (an end node), the end has already been raised.
    reachNode(tree->entryNodeId);
    result.success = true;
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// Host: steps
// ---------------------------------------------------------------------------------------------------------------------

// R11 3.3 steps 3 and 5. A node is checked BEFORE anything is granted, so a failed step grants nothing (3.6 FailedStep).
bool UDialogueComponent::reachNode(FName nodeId){
    const FS_DialogueNode* node = activeTree != nullptr ? activeTree->findNode(nodeId) : nullptr;
    if(node == nullptr){
        UE_LOG(LogAwakenDialogue, Error, TEXT("tree '%s': node '%s' does not exist. The conversation ends (FailedStep), nothing is granted."),
            activeTree != nullptr ? *activeTree->treeId.ToString() : TEXT("?"), *nodeId.ToString());
        endConversation(E_DialogueEndReason::FailedStep, true);
        return false;
    }
    currentNodeId = nodeId;

    // Grant once, on the host, before the node is shown (3.7). The set is for grants only (3.8, G3): only a node that carries an
    // unlock tag is recorded, and not when the grant was refused.
    bool shouldMarkSeen = true;
    grantForNode(*node, shouldMarkSeen);
    if(shouldMarkSeen && node->onReachedUnlockTag.IsValid()){
        if(UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(this)){
            seen->markSeen(activeNpcId, nodeId);
        }
    }

    // An end node has nothing to show: reaching it ends the conversation (3.4).
    if(FDialogueRules::isEndNode(*node)){
        endConversation(E_DialogueEndReason::Completed, true);
        return true;
    }

    const FS_DialoguePresentation presentation = FDialogueRules::buildPresentation(activeTree->treeId, activeNpcId, *node);
    if(node->voiceLineTag.IsValid()){
        FDialogueSeams::raiseNpcVoiceEvent(this, activeNpc.Get(), node->voiceLineTag, Cast<AController>(GetOwner()));   // STAND-IN, dormant until voice ships
    }
    if(!isLocalOwner()){
        raiseNodeReached(activeNpcId, nodeId);   // a remote talker: the host hears it here (G9). A local talker raises it in clientShowNode.
    }
    clientShowNode(presentation);            // the talking player's machine only
    armIdleTimer();                          // a new node means the player is active
    return true;
}

// R11 3.7. A seen node grants nothing again (3.8). A refused grant does nothing, is logged, and the conversation goes on (S6-F01).
void UDialogueComponent::grantForNode(const FS_DialogueNode& node, bool& outMarkSeen){
    outMarkSeen = true;
    if(!node.onReachedUnlockTag.IsValid()){
        return;
    }
    const UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(this);
    if(seen != nullptr && seen->hasSeen(activeNpcId, node.nodeId)){
        return;
    }
    // Belt and braces for the validator error: a story tag comes only from a HostOnly tree (3.7).
    if(node.onReachedUnlockTag.MatchesTag(T_Progression_Story.GetTag()) && activeTree->whoCanTalk != E_DialogueWho::HostOnly){
        UE_LOG(LogAwakenDialogue, Error, TEXT("node '%s' grants a Story tag from a tree that is not HostOnly: not granted"), *node.nodeId.ToString());
        outMarkSeen = false;
        return;
    }
    UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    if(progression == nullptr){
        UE_LOG(LogAwakenDialogue, Warning, TEXT("node '%s': no Progression component, nothing granted"), *node.nodeId.ToString());
        outMarkSeen = false;
        return;
    }
    const FS_ProgressionResult grant = progression->grantUnlock(node.onReachedUnlockTag);
    if(grant.success){
        UE_LOG(LogAwakenDialogue, Log, TEXT("node '%s' granted '%s'"), *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString());
        return;
    }
    if(grant.failReason == T_Progression_FailReason_AlreadyUnlocked.GetTag()){
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("node '%s': '%s' was already unlocked"), *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString());
        return;
    }
    UE_LOG(LogAwakenDialogue, Warning, TEXT("node '%s': grant of '%s' refused (%s). The conversation goes on; the node is not marked seen."),
        *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString(), *grant.failReason.ToString());
    outMarkSeen = false;
}

FS_DialogueResult UDialogueComponent::applyStep(E_DialogueStepKind kind, FName next){
    FS_DialogueResult result;
    if(kind == E_DialogueStepKind::ShowNode){
        reachNode(next);
        result.success = true;
    }else if(kind == E_DialogueStepKind::End){
        endConversation(E_DialogueEndReason::Completed, true);
        result.success = true;
    }else{
        // Not a valid move from this node: refused, nothing changes (R11 6, G11). Verbose: the id came from a client, so a
        // modified client must not be able to flood the log.
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("a move that is not valid from node '%s' was refused"), *currentNodeId.ToString());
    }
    return result;
}

FS_DialogueResult UDialogueComponent::advanceDialogue(){
    if(endIfNpcGone()){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    const FS_DialogueNode* node = findCurrentNode();
    if(node == nullptr){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    FName next;
    const E_DialogueStepKind kind = FDialogueRules::resolveAdvance(*node, next);
    return applyStep(kind, next);
}

FS_DialogueResult UDialogueComponent::selectResponse(FName responseId){
    if(endIfNpcGone()){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    const FS_DialogueNode* node = findCurrentNode();
    if(node == nullptr){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    FName next;
    const E_DialogueStepKind kind = FDialogueRules::resolveChoice(*node, responseId, next);
    return applyStep(kind, next);
}

void UDialogueComponent::closeDialogue(E_DialogueEndReason reason){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    endConversation(reason, true);
}

// F4. R16 should call endConversationOfNpc BEFORE the NPC dies or despawns, which also unbinds this. If this runs, R16 skipped that:
// the Warning below is how you find it. The player is released either way.
void UDialogueComponent::onNpcEndPlay(AActor* actor, EEndPlayReason::Type reason){
    if(!isSessionOpen || actor != activeNpc.Get()){
        return;
    }
    // Destroyed or removed from the world: the NPC is gone. A level transition, the end of PIE or a quit: the load already ends
    // conversations, so SessionEnded says so. (The end causes are a closed list, R11 3.6, so a despawn reuses NPCDied.)
    const bool isGone = reason == EEndPlayReason::Destroyed || reason == EEndPlayReason::RemovedFromWorld;
    UE_LOG(LogAwakenDialogue, Warning, TEXT("the NPC %s left the world with the conversation open (end play reason %d)"),
        *GetNameSafe(actor), static_cast<int32>(reason));
    endConversation(isGone ? E_DialogueEndReason::NPCDied : E_DialogueEndReason::SessionEnded, true);
}

bool UDialogueComponent::endIfNpcGone(){
    if(isSessionOpen && !activeNpc.IsValid()){
        UE_LOG(LogAwakenDialogue, Warning, TEXT("the NPC is gone and the conversation was still open: ending it"));
        endConversation(E_DialogueEndReason::NPCDied, true);
        return true;
    }
    return false;
}

void UDialogueComponent::endConversationOfNpc(AActor* npc, E_DialogueEndReason reason){
    if(npc == nullptr || !npc->HasAuthority() || !npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        return;
    }
    UDialogueComponent* component = findForPlayerState(IBPI_DialogueNpc::Execute_getTalkingPlayer(npc));
    if(component != nullptr && component->activeNpc.Get() == npc){
        component->closeDialogue(reason);
    }
}

// R11 3.6: in every case the host releases the NPC lock, clears Dialogue.State.Active, raises Dialogue.Completed with the reason,
// and the client closes the screen. Safe to call twice.
void UDialogueComponent::endConversation(E_DialogueEndReason reason, bool shouldNotify){
    if(!isSessionOpen){
        return;
    }
    isSessionOpen = false;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(idleTimer);
        world->GetTimerManager().ClearTimer(maxTimer);
        lastEndRealSeconds = world->GetRealTimeSeconds();   // the cooldown starts for EVERY end cause (Q-01)
    }
    AActor* npc = activeNpc.Get();
    APlayerState* playerState = getPlayerState();
    if(npc != nullptr){
        npc->OnEndPlay.RemoveDynamic(this, &UDialogueComponent::onNpcEndPlay);
    }
    if(npc != nullptr && npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        IBPI_DialogueNpc::Execute_releaseTalkLock(npc, playerState);
    }
    if(UAbilitySystemComponent* abilitySystem = getAbilitySystem()){
        abilitySystem->RemoveLooseGameplayTag(T_Dialogue_State_Active);   // ends the protection and the movement lock
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Dialogue_State_Active);
    }
    const FGuid npcId = activeNpcId;
    const FGameplayTag reasonTag = endReasonTag(reason);
    activeNpc.Reset();
    activeTree = nullptr;
    activeNpcId.Invalidate();
    currentNodeId = NAME_None;
    UE_LOG(LogAwakenDialogue, Log, TEXT("conversation ended: %s"), *reasonTag.ToString());

    if(shouldNotify){
        if(GetOwner() != nullptr && !isLocalOwner()){
            raiseCompleted(npcId, reasonTag);   // a remote talker: the host hears it here (G9)
        }
        clientEnded(reasonTag, npcId);
    }
}

void UDialogueComponent::armIdleTimer(){
    UWorld* world = GetWorld();
    if(world == nullptr || !isSessionOpen){
        return;
    }
    // Setting a timer on a live handle restarts it.
    world->GetTimerManager().SetTimer(idleTimer, this, &UDialogueComponent::onIdleElapsed, UDialogueSettings::get()->idleSeconds, false);
}

void UDialogueComponent::onIdleElapsed(){
    endConversation(E_DialogueEndReason::Idle, true);
}

void UDialogueComponent::onMaxElapsed(){
    endConversation(E_DialogueEndReason::TimedOut, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// Requests from the owning machine (Doc02 19.6: the host validates everything a client sends)
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::requestAdvance(){
    serverRequestAdvance();
}

void UDialogueComponent::requestChoose(FName responseId){
    serverRequestChoose(responseId);
}

void UDialogueComponent::requestClose(){
    serverRequestClose();
}

void UDialogueComponent::serverRequestAdvance_Implementation(){
    advanceDialogue();
}

void UDialogueComponent::serverRequestChoose_Implementation(FName responseId){
    selectResponse(responseId);
}

void UDialogueComponent::serverRequestClose_Implementation(){
    closeDialogue(E_DialogueEndReason::ClosedByPlayer);
}

// ---------------------------------------------------------------------------------------------------------------------
// The owning machine
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::clientShowNode_Implementation(const FS_DialoguePresentation& presentation){
    localPresentation = presentation;   // stored BEFORE the message, so a screen that opens on the message can read it
    raiseNodeReached(presentation.npcId, presentation.nodeId);
}

void UDialogueComponent::clientEnded_Implementation(FGameplayTag endReason, FGuid npcId){
    localPresentation = FS_DialoguePresentation();
    raiseCompleted(npcId, endReason);   // the UI closes the screen and returns the input mode
}

void UDialogueComponent::clearLocalState(){
    if(!localPresentation.isOpen){
        return;
    }
    const FGuid npcId = localPresentation.npcId;
    localPresentation = FS_DialoguePresentation();
    raiseCompleted(npcId, T_Dialogue_EndReason_SessionEnded.GetTag());
}

void UDialogueComponent::onLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority() && isSessionOpen){
        endConversation(E_DialogueEndReason::SessionEnded, true);
    }
    clearLocalState();
}

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

// Plain broadcast on the machine that calls it. G9 decides WHO calls: reachNode calls it only for a remote talker (the host hears it there),
// and clientShowNode always calls it on the talker's own machine. For the host's own player the second call runs on the host machine too,
// so every machine hears exactly one message per event.
void UDialogueComponent::raiseNodeReached(const FGuid& npcId, FName nodeId) const{
    if(!UGameplayMessageSubsystem::HasInstance(this)){
        return;   // the game instance is going away
    }
    FS_DialogueNodeReachedMessage message;
    message.player = getPlayerState();
    message.npcId = npcId;
    message.nodeId = nodeId;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Dialogue_NodeReached.GetTag(), message);
}

void UDialogueComponent::raiseCompleted(const FGuid& npcId, const FGameplayTag& reasonTag) const{
    if(!UGameplayMessageSubsystem::HasInstance(this)){
        return;   // the game instance is going away
    }
    FS_DialogueCompletedMessage message;
    message.player = getPlayerState();
    message.npcId = npcId;
    message.endReason = reasonTag;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Dialogue_Completed.GetTag(), message);
}
