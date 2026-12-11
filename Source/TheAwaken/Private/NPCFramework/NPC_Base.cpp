// Private/NPCFramework/NPC_Base.cpp
// Doc R16 guide Steps 3-9. Host: the lock, the scene records, the conversation end. Every machine: talkingPawn, barks, facing.
#include "NPCFramework/NPC_Base.h"
#include "NPCFramework/NPCAmbientVoiceComponent.h"
#include "NPCFramework/NPCLog.h"
#include "NPCFramework/UNPCSettings.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace NPCBaseInternal{
    TOptional<bool> questsEnabledOverride;
}

ANPC_Base::ANPC_Base(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer){
    ambientVoice = CreateDefaultSubobject<UNPCAmbientVoiceComponent>(TEXT("AmbientVoice"));
}

// ---------------------------------------------------------------------------------------------------------------------------
// Life (Steps 3 and 7)
// ---------------------------------------------------------------------------------------------------------------------------

void ANPC_Base::BeginPlay(){
    Super::BeginPlay();   // B12's initialization rules, including the wait for GameFlow.WorldRestored
    if(IsActorBeingDestroyed()){
        return;   // B12 removed it inside Super (a story-only NPC on Peaceful, a dead placed copy)
    }
    if(HasAuthority()){
        loadedTree = dialogueTree.LoadSynchronous();   // R11 G12: the host keeps the tree loaded
        registerSceneListeners();
    }
}

void ANPC_Base::EndPlay(const EEndPlayReason::Type endPlayReason){
    // Before Super: R11 listens to OnEndPlay, which AActor::EndPlay broadcasts, and would log its F4 warning otherwise.
    if(HasAuthority() && (endPlayReason == EEndPlayReason::Destroyed || endPlayReason == EEndPlayReason::RemovedFromWorld)){
        endConversationBeforeLeaving(E_DialogueEndReason::NPCDied);   // R11 3.6: a despawn reuses NPCDied
    }
    clearTalkLock();
    unregisterSceneListeners();
    if(ambientVoice != nullptr){
        ambientVoice->stopBarks();
    }
    Super::EndPlay(endPlayReason);
}

void ANPC_Base::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ANPC_Base, talkingPawn, COND_None);
}

bool ANPC_Base::shouldExistInWorld() const{
    if(isRemovedAsStoryOnly(this, dialogueTree.LoadSynchronous())){
        NPC_LOG(Log, this, "story-only NPC %s removed: quests are off (R11 3.1, S6-F20)", *npcId.ToString());
        return false;
    }
    return Super::shouldExistInWorld();
}

void ANPC_Base::onDeathConfirmed(AActor* instigator){
    endConversationBeforeLeaving(E_DialogueEndReason::NPCDied);   // first: the player is released at once (problem 10)
    clearTalkLock();
    sceneControls.Reset();   // dropped without resuming: the NPC is dead and B12 stops its goal
    if(ambientVoice != nullptr){
        ambientVoice->stopBarks();
    }
    Super::onDeathConfirmed(instigator);
}

void ANPC_Base::endConversationBeforeLeaving(E_DialogueEndReason reason){
    if(talkingPlayer.IsValid()){
        NPC_LOG(Log, this, "conversation with %s ended by R16: %s", *npcId.ToString(), *UEnum::GetValueAsString(reason));
    }
    UDialogueComponent::endConversationOfNpc(this, reason);   // a no-op when nobody talks
}

bool ANPC_Base::isAliveNow() const{
    if(isDeadForBarks()){
        return false;
    }
    const UAS_CoreVitals* vitals = getCoreVitals();
    return vitals != nullptr && vitals->getCurrentHP() > 0.0f;
}

bool ANPC_Base::isDeadForBarks() const{
    const UWoundedComponent* woundedState = getWounded();
    return isDeadNow() || (woundedState != nullptr && woundedState->getWoundedState() == E_NPCWoundedState::Dead);
}

// ---------------------------------------------------------------------------------------------------------------------------
// The Peaceful story rule (problem 13)
// ---------------------------------------------------------------------------------------------------------------------------

void ANPC_Base::setQuestsEnabledOverrideForTest(TOptional<bool> value){
    NPCBaseInternal::questsEnabledOverride = value;
}

bool ANPC_Base::areQuestsEnabled(const UObject* worldContext){
    if(NPCBaseInternal::questsEnabledOverride.IsSet()){
        return NPCBaseInternal::questsEnabledOverride.GetValue();
    }
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(worldContext);
    if(difficulty == nullptr){
        return true;
    }
    const UDifficultyProfile* rules = difficulty->getProfile();
    // With Mohamed's profile assets missing, Peaceful is the one difficulty whose quests are off (B13 3.1).
    return rules != nullptr ? rules->questsEnabled : difficulty->getDifficulty() != E_Difficulty::Peaceful;
}

bool ANPC_Base::isRemovedAsStoryOnly(const UObject* worldContext, const UDA_DialogueTree* tree){
    return tree != nullptr && tree->whoCanTalk == E_DialogueWho::HostOnly && !areQuestsEnabled(worldContext);
}

bool ANPC_Base::shouldClassExist(const UObject* worldContext, const UClass* actorClass){
    const ANPC_Base* defaults = actorClass != nullptr ? Cast<ANPC_Base>(actorClass->GetDefaultObject()) : nullptr;
    return defaults == nullptr || !isRemovedAsStoryOnly(worldContext, defaults->dialogueTree.LoadSynchronous());
}

// ---------------------------------------------------------------------------------------------------------------------------
// IBPI_Interactable (Step 4)
// ---------------------------------------------------------------------------------------------------------------------------

FGameplayTag ANPC_Base::getInteractionTag_Implementation() const{
    return T_Interaction_Talk;   // B11's tag (problem 6)
}

E_InteractionKind ANPC_Base::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

// Runs on the client for the prompt and on the host for the request (B18 check 6). The host's answer is the one that counts.
bool ANPC_Base::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const bool isHeld = HasAuthority() ? isHeldByScene() : hasStateTag(T_AI_State_Suspended);   // a client reads B12's tag (problem 32)
    const bool isTalkingToOther = !HasAuthority() && talkingPawn != nullptr && talkingPawn != instigator;
    if(isHeld || isTalkingToOther){
        failReason = T_Interaction_FailReason_Busy;   // one owner at a time (R16 3.4, A108 D6)
        if(HasAuthority()){
            NPC_LOG(Verbose, this, "Talk to %s refused: Busy (held by a scene)", *npcId.ToString());
        }
        return false;
    }
    const UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return dialogue->canStartDialogue(this, failReason);   // R11 3.3a: tree and alive, who, lock, state, hunted, cooldown, hands
}

FS_InteractionPrompt ANPC_Base::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = UNPCSettings::get()->talkPromptVerbKey;   // text keys (R10 3.3, problem 22)
    prompt.objectName = displayNameKey;
    return prompt;
}

void ANPC_Base::interact_Implementation(AActor* instigator){
    if(UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator)){
        dialogue->startDialogue(this);   // host: B18 has run its checks
    }
}

E_InteractionLockPolicy ANPC_Base::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // the dialogue lock is its own: B18's lock must not double it
}

bool ANPC_Base::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;   // talking makes no AI noise
}

int32 ANPC_Base::getInteractionPriority_Implementation() const{
    return 0;
}

bool ANPC_Base::isInteractableBy_Implementation(AActor* instigator) const{
    return !dialogueTree.IsNull() && isAliveNow();   // no tree, no Talk option (3.4)
}

// ---------------------------------------------------------------------------------------------------------------------------
// IBPI_DialogueNpc and the talk lock (Step 5)
// ---------------------------------------------------------------------------------------------------------------------------

FGuid ANPC_Base::getNpcId_Implementation() const{
    return npcId;   // B12's field is R16's NPCId (problem 3)
}

TSoftObjectPtr<UDA_DialogueTree> ANPC_Base::getDialogueTree_Implementation() const{
    return dialogueTree;
}

bool ANPC_Base::isNpcAlive_Implementation() const{
    return isAliveNow();
}

APlayerState* ANPC_Base::getTalkingPlayer_Implementation() const{
    return HasAuthority() ? talkingPlayer.Get() : nullptr;   // R11: a client gets nullptr
}

bool ANPC_Base::tryTakeTalkLock_Implementation(APlayerState* player){
    if(!HasAuthority() || player == nullptr || isHeldByScene()){
        return false;   // a scripted start cannot take an NPC that a scene holds (problem 7)
    }
    if(talkingPlayer.IsValid() && talkingPlayer.Get() != player){
        return false;   // Busy (R11 3.2). A holder whose PlayerState is gone counts as free (problem 26).
    }
    talkingPlayer = player;
    setTalkingPawn(player->GetPawn());
    NPC_LOG(Log, this, "talk lock taken on %s by %s", *npcId.ToString(), *player->GetPlayerName());
    return true;
}

void ANPC_Base::releaseTalkLock_Implementation(APlayerState* player){
    if(talkingPlayer.Get() != player){
        return;
    }
    clearTalkLock();
    NPC_LOG(Log, this, "talk lock released on %s", *npcId.ToString());
}

void ANPC_Base::clearTalkLock(){
    talkingPlayer.Reset();
    if(HasAuthority()){
        setTalkingPawn(nullptr);
    }
}

void ANPC_Base::setTalkingPawn(APawn* pawn){
    if(talkingPawn == pawn){
        return;
    }
    talkingPawn = pawn;
    OnRep_talkingPawn();   // a listen server gets no OnRep
}

void ANPC_Base::OnRep_talkingPawn(){
    // Barks read talkingPawn at their next attempt and the AnimInstance reads getLookTarget each update: nothing else to push.
    NPC_LOG(Verbose, this, "%s talks to %s", *GetName(), *GetNameSafe(talkingPawn));
}

AActor* ANPC_Base::getLookTarget_Implementation() const{
    return UNPCSettings::get()->faceTalker ? talkingPawn.Get() : nullptr;   // presentation only (Step 9)
}

// ---------------------------------------------------------------------------------------------------------------------------
// The scene hand-off (Step 6)
// ---------------------------------------------------------------------------------------------------------------------------

void ANPC_Base::registerSceneListeners(){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    if(router == nullptr || sceneStartedHandle.IsValid()){
        return;
    }
    sceneStartedHandle = router->RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneStarted, this, &ANPC_Base::onSceneStarted);
    sceneEndedHandle = router->RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneEnded, this, &ANPC_Base::onSceneEnded);
}

void ANPC_Base::unregisterSceneListeners(){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    for(FGameplayMessageListenerHandle* handle : {&sceneStartedHandle, &sceneEndedHandle}){
        if(router != nullptr && handle->IsValid()){
            router->UnregisterListener(*handle);
        }
        *handle = FGameplayMessageListenerHandle();
    }
}

void ANPC_Base::onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    const bool isListed = message.actors.ContainsByPredicate([this](const TObjectPtr<AActor>& actor){
        return actor.Get() == this;
    });
    if(HasAuthority() && isListed){
        takeByScene(message.sceneTag, message.player);
    }
}

void ANPC_Base::onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(HasAuthority()){
        releaseByScene(message.sceneTag, message.player);   // by sceneTag and player: the actor list may be empty on SceneEnded
    }
}

bool ANPC_Base::takeByScene(const FGameplayTag& sceneTag, APlayerState* player){
    if(!HasAuthority() || isDeadNow()){
        return false;
    }
    const bool alreadyHeld = sceneControls.ContainsByPredicate([&](const FS_SceneControlRecord& record){
        return record.sceneTag == sceneTag && record.player.Get() == player;
    });
    if(alreadyHeld){
        return false;
    }
    endConversationBeforeLeaving(E_DialogueEndReason::SceneTookNPC);   // problem 9: a scene ends an open conversation
    FS_SceneControlRecord record;
    record.sceneTag = sceneTag;
    record.player = player;
    sceneControls.Add(record);
    if(UGoalComponent* goalComponent = getGoal()){
        goalComponent->suspendForScene();   // B12 counts; the first call stores the duty
    }
    NPC_LOG(Log, this, "NPC %s taken by scene %s (%d held)", *npcId.ToString(), *sceneTag.ToString(), sceneControls.Num());
    return true;
}

bool ANPC_Base::releaseByScene(const FGameplayTag& sceneTag, const APlayerState* player){
    const int32 index = sceneControls.IndexOfByPredicate([&](const FS_SceneControlRecord& record){
        return record.sceneTag == sceneTag && record.player.Get() == player;
    });
    if(!HasAuthority() || index == INDEX_NONE){
        return false;   // a scene that did not hold this NPC
    }
    sceneControls.RemoveAt(index);
    if(UGoalComponent* goalComponent = getGoal()){
        goalComponent->resumeAfterScene();   // the last one gives the same duty back (R16 3.6)
    }
    NPC_LOG(Log, this, "NPC %s released by scene %s (%d held)", *npcId.ToString(), *sceneTag.ToString(), sceneControls.Num());
    return true;
}
