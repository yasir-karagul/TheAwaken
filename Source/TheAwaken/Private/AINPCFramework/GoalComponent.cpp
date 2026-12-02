// Private/AINPCFramework/GoalComponent.cpp
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/AIGroupSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_DutyDefinition.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ===========================================================================================================================
// UFearState (3.4, Step 13 item 1)
// ===========================================================================================================================

void UFearState::initialize(const UDA_NPCProfile* newProfile){
    profile = newProfile;
    sourceFeltAt.Reset();
    extraFear = 0.0f;
}

void UFearState::addSource(const FGameplayTag& sourceTag, float nowSeconds){
    if(profile == nullptr || profile->fearless || !sourceTag.IsValid() || profile->findFearSource(sourceTag) == nullptr){
        return;   // a fearless profile ignores every source; an unlisted source is not feared
    }
    sourceFeltAt.Add(sourceTag, nowSeconds);
}

void UFearState::addFear(float amount, float nowSeconds){
    if(profile != nullptr && profile->fearless){
        return;
    }
    // What is left of an earlier increase, plus this one, counted from now.
    const float window = FMath::Max(0.01f, UAINPCSettings::get()->fearSourceSeconds);
    const float age = nowSeconds - extraFearAt;
    const float remaining = (extraFear > 0.0f && age <= window) ? extraFear * (1.0f - age / window) : 0.0f;
    extraFear = remaining + amount;
    extraFearAt = nowSeconds;
}

float UFearState::getFearValue(float nowSeconds) const{
    if(profile == nullptr || profile->fearless){
        return 0.0f;
    }
    const float window = FMath::Max(0.01f, UAINPCSettings::get()->fearSourceSeconds);
    float value = 0.0f;
    for(const TPair<FGameplayTag, float>& pair : sourceFeltAt){
        const float age = nowSeconds - pair.Value;
        const FS_FearEntry* entry = profile->findFearSource(pair.Key);
        if(entry != nullptr && age <= window){
            value += entry->weight * (1.0f - age / window);   // decays on the memory timer's clock, never ticks
        }
    }
    const float extraAge = nowSeconds - extraFearAt;
    if(extraFear > 0.0f && extraAge <= window){
        value += extraFear * (1.0f - extraAge / window);
    }
    return value;
}

int32 UFearState::reactionStrength(E_FearReaction reaction){
    switch(reaction){
        case E_FearReaction::Freeze:
            return 6;
        case E_FearReaction::Flee:
            return 5;
        case E_FearReaction::Hide:
            return 4;
        case E_FearReaction::Avoid:
            return 3;
        case E_FearReaction::RefuseToEngage:
            return 2;
        case E_FearReaction::WarnAllies:
        case E_FearReaction::BecomeCautious:
            return 1;
        default:
            return 0;
    }
}

E_FearReaction UFearState::getStrongestReaction(float nowSeconds, FGameplayTag& outSource) const{
    E_FearReaction best = E_FearReaction::Ignore;
    if(profile == nullptr || profile->fearless){
        return best;
    }
    const float window = FMath::Max(0.01f, UAINPCSettings::get()->fearSourceSeconds);
    for(const TPair<FGameplayTag, float>& pair : sourceFeltAt){
        const FS_FearEntry* entry = profile->findFearSource(pair.Key);
        if(entry != nullptr && nowSeconds - pair.Value <= window && reactionStrength(entry->reaction) > reactionStrength(best)){
            best = entry->reaction;
            outSource = pair.Key;
        }
    }
    return best;
}

E_ThreatResponse UFearState::applyReaction(E_ThreatResponse response, const FS_ThreatWarning& warning, float nowSeconds) const{
    if(profile == nullptr || profile->fearless){
        return response;
    }
    FGameplayTag source;
    E_FearReaction reaction = getStrongestReaction(nowSeconds, source);
    // The warning names the threat's faction when the sender saw it: that faction is a fear source too.
    if(const FS_FearEntry* entry = profile->findFearSource(warning.knownFactionTag)){
        if(reactionStrength(entry->reaction) > reactionStrength(reaction)){
            reaction = entry->reaction;
        }
    }
    // A strong enough fear reaction wins (3.4, 3.11): Freeze, Flee, Hide, Avoid, RefuseToEngage.
    switch(reaction){
        case E_FearReaction::Freeze:
            return E_ThreatResponse::Freeze;
        case E_FearReaction::Flee:
        case E_FearReaction::Avoid:
            return E_ThreatResponse::Flee;
        case E_FearReaction::Hide:
            return E_ThreatResponse::Hide;
        case E_FearReaction::RefuseToEngage:
            return (response == E_ThreatResponse::Attack || response == E_ThreatResponse::Defend) ? E_ThreatResponse::Warn : response;
        case E_FearReaction::WarnAllies:
            return response == E_ThreatResponse::Ignore ? E_ThreatResponse::Warn : response;
        default:
            return response;
    }
}

// ===========================================================================================================================
// UGoalComponent
// ===========================================================================================================================

UGoalComponent::UGoalComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

ABaseAICharacter* UGoalComponent::getCharacter() const{
    return Cast<ABaseAICharacter>(GetOwner());
}

ABaseAIController* UGoalComponent::getAIController() const{
    const ABaseAICharacter* character = getCharacter();
    return character != nullptr ? character->getAIController() : nullptr;
}

void UGoalComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    stopFollowWatch();
    unregisterListeners();
    Super::EndPlay(endPlayReason);
}

void UGoalComponent::initialize(const UDA_NPCProfile& profile, const FGameplayTag& dutyTag){
    profileRef = &profile;
    fear = NewObject<UFearState>(this);
    fear->initialize(&profile);
    const FGameplayTag startDuty = dutyTag.IsValid() ? dutyTag : profile.defaultDuty;
    if(startDuty.IsValid()){
        const FGameplayTag refusal = setDuty(startDuty);
        if(refusal.IsValid()){
            AI_LOG(Warning, this, "%s: start duty %s refused (%s)", *GetNameSafe(GetOwner()), *startDuty.ToString(), *refusal.ToString());
        }
    }
    registerSceneListeners();
    // Step 19: the current phase at init.
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        const E_DayNightPhase phase = time->getCurrentPhase();
        applyTimePhase(phase == E_DayNightPhase::Dawn || phase == E_DayNightPhase::Day);
    }
}

// ---------- duties (3.10, problem 34) ----------

const UDA_DutyDefinition* UGoalComponent::findDutyDefinition(const FGameplayTag& dutyTag) const{
    if(profileRef == nullptr || !dutyTag.IsValid()){
        return nullptr;
    }
    for(const TSoftObjectPtr<UDA_DutyDefinition>& soft : profileRef->duties){
        const UDA_DutyDefinition* duty = soft.LoadSynchronous();
        if(duty != nullptr && duty->dutyTag == dutyTag){
            return duty;
        }
    }
    return nullptr;
}

FGameplayTag UGoalComponent::setDuty(const FGameplayTag& dutyTag){
    ABaseAICharacter* character = getCharacter();
    if(character == nullptr || !character->HasAuthority()){
        return T_AI_FailReason_NotServer.GetTag();
    }
    const UDA_DutyDefinition* duty = findDutyDefinition(dutyTag);
    if(duty == nullptr){
        return T_AI_FailReason_UnknownDuty.GetTag();
    }
    const FGameplayTag previous = currentDuty;
    currentDuty = dutyTag;
    dutyProgressIndex = 0;
    if(ABaseAIController* controller = getAIController()){
        controller->linkSubtree(T_AI_Duty_Current, duty->subtree);
        controller->sendEvent(T_AI_Event_OrderChanged);   // the root tree leaves and re-enters the Duty state
    }
    if(previous.IsValid() && previous != dutyTag){
        character->setStateTag(previous, false);
    }
    character->setStateTag(dutyTag, true);   // mirrored for animation and UI
    FS_AIDutyMessage message;
    message.npc = character;
    message.newDutyTag = dutyTag;
    AIMessages::raise(this, T_AI_Duty_Changed, message);
    AI_LOG(Log, this, "AI %s duty %s", *character->getNpcId().ToString(), *dutyTag.ToString());
    return FGameplayTag();
}

// ---------- interruptions ----------

void UGoalComponent::pushInterruption(const FGameplayTag& stateTag){
    interruptions.Add(stateTag);
    if(ABaseAICharacter* character = getCharacter()){
        character->setStateTag(stateTag, true);
    }
}

void UGoalComponent::popInterruption(const FGameplayTag& stateTag){
    const int32 index = interruptions.FindLast(stateTag);
    if(index == INDEX_NONE){
        return;
    }
    interruptions.RemoveAt(index);
    if(!interruptions.Contains(stateTag)){
        if(ABaseAICharacter* character = getCharacter()){
            character->setStateTag(stateTag, false);
        }
    }
}

// ---------- orders (3.5, Doc02 19.6) ----------

FGameplayTag UGoalComponent::requestOrder(APlayerState* orderingPlayer, FGameplayTag dutyTag){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_AI_FailReason_NotServer.GetTag();
    }
    UAIServices* services = UAIServices::get(this);
    if(services == nullptr || !IBPI_CombatFaction::Execute_isFriendlyNpc(services, const_cast<AActor*>(owner))){
        AI_LOG(Log, this, "order %s refused for %s: %s", *dutyTag.ToString(), *GetNameSafe(owner), *T_AI_FailReason_NotFriendly.GetTag().ToString());
        return T_AI_FailReason_NotFriendly.GetTag();
    }
    if(sceneControlCount > 0){
        return T_Interaction_FailReason_Busy.GetTag();   // held by a scene: one owner at a time (R16 3.4)
    }
    const UInventoryServices* inventoryServices = UInventoryServices::get(this);
    if(orderingPlayer == nullptr || (inventoryServices != nullptr && inventoryServices->isIncapacitated(orderingPlayer))){
        return T_Interaction_FailReason_NotAllowedInState.GetTag();
    }
    if(findDutyDefinition(dutyTag) == nullptr){
        AI_LOG(Log, this, "order %s refused for %s: %s", *dutyTag.ToString(), *GetNameSafe(owner), *T_AI_FailReason_UnknownDuty.GetTag().ToString());
        return T_AI_FailReason_UnknownDuty.GetTag();
    }
    // Any player may order any NPC; the last order wins (3.5).
    orderTag = dutyTag;
    orderingPlayerRef = orderingPlayer;
    orderingPlayerIdentity = UAINPCLibrary::getPlayerIdentity(orderingPlayer);   // B19 PlayerIdentity, the saved form
    setDuty(dutyTag);
    if(dutyTag == T_AI_Duty_FollowPlayer){
        startFollowWatch();
    }else{
        stopFollowWatch();
    }
    AI_LOG(Log, this, "order %s accepted for %s from %s", *dutyTag.ToString(), *GetNameSafe(owner), *orderingPlayerIdentity);
    return FGameplayTag();
}

void UGoalComponent::clearOrder(bool revertToStandby){
    orderTag = FGameplayTag();
    orderingPlayerRef = nullptr;
    orderingPlayerIdentity.Reset();
    stopFollowWatch();
    if(revertToStandby){
        if(setDuty(T_AI_Duty_Standby).IsValid() && profileRef != nullptr && profileRef->defaultDuty.IsValid()){
            setDuty(profileRef->defaultDuty);   // a profile with no Standby duty goes back to its default duty
        }
    }
}

APlayerState* UGoalComponent::getOrderingPlayer() const{
    return orderingPlayerRef.Get();
}

void UGoalComponent::restoreOrder(const FGameplayTag& savedOrder, const FString& savedIdentity, const FGameplayTag& savedDuty){
    if(savedDuty.IsValid()){
        setDuty(savedDuty);
    }
    if(!savedOrder.IsValid()){
        return;
    }
    orderTag = savedOrder;
    orderingPlayerIdentity = savedIdentity;
    orderingPlayerRef = UAINPCLibrary::findPlayerByIdentity(this, savedIdentity);
    if(savedOrder == T_AI_Duty_FollowPlayer){
        if(orderingPlayerRef == nullptr){
            AI_LOG(Log, this, "%s: ordering player %s not connected after the load: Standby (S5-F17)", *GetNameSafe(GetOwner()), *savedIdentity);
            clearOrder(true);
            return;
        }
        startFollowWatch();
    }
}

void UGoalComponent::startFollowWatch(){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    world->GetTimerManager().SetTimer(followTimer, this, &UGoalComponent::checkFollow, UAINPCSettings::get()->followCheckIntervalSeconds, true);
}

void UGoalComponent::stopFollowWatch(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(followTimer);
    }
}

void UGoalComponent::checkFollow(){
    if(orderTag != T_AI_Duty_FollowPlayer){
        stopFollowWatch();
        return;
    }
    APlayerState* player = orderingPlayerRef.Get();
    const UInventoryServices* inventoryServices = UInventoryServices::get(this);
    const bool isGone = player == nullptr || player->IsActorBeingDestroyed();
    const bool isDown = !isGone && inventoryServices != nullptr && inventoryServices->isIncapacitated(player);
    if(isGone || isDown){
        // 3.5, S5-F17: Downed, dead or left: back to Standby at the base.
        AI_LOG(Log, this, "%s: ordering player %s, back to Standby", *GetNameSafe(GetOwner()), isGone ? TEXT("left") : TEXT("is down"));
        clearOrder(true);
    }
}

// ---------- the scene hand-off (problem 35) ----------

void UGoalComponent::suspendForScene(){
    sceneControlCount++;
    if(sceneControlCount > 1){
        return;   // counted requests: only the first one stores the duty (R16 3.2, R17 3.4)
    }
    dutyBeforeScene = currentDuty;
    if(ABaseAIController* controller = getAIController()){
        controller->addHold(T_AI_State_Frozen_Scene);   // the one hold set: pauses the tree and stops movement (Step 18)
    }
    if(ABaseAICharacter* character = getCharacter()){
        character->setStateTag(T_AI_State_Suspended, true);
    }
}

void UGoalComponent::resumeAfterScene(){
    if(sceneControlCount <= 0){
        return;
    }
    sceneControlCount--;
    if(sceneControlCount > 0){
        return;
    }
    if(ABaseAICharacter* character = getCharacter()){
        character->setStateTag(T_AI_State_Suspended, false);
    }
    if(ABaseAIController* controller = getAIController()){
        controller->removeHold(T_AI_State_Frozen_Scene);
    }
    if(dutyBeforeScene.IsValid() && dutyBeforeScene != currentDuty){
        setDuty(dutyBeforeScene);   // the stored duty, not a default (R16 3.6)
    }
}

void UGoalComponent::registerSceneListeners(){
    const AActor* owner = GetOwner();
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    if(owner == nullptr || !owner->HasAuthority() || router == nullptr){
        return;
    }
    // For AI characters that are not an R16 ANPC_Base (enemies can carry a scene's Actor Tag at an enemy base, R17 3.3). ANPC_Base runs the
    // friendly hand-off itself (ownsSceneHandOff), so these handlers return early for it and the hand-off is never done twice (R16 guide problem 30).
    sceneStartedHandle = router->RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneStarted, this, &UGoalComponent::onSceneStarted);
    sceneEndedHandle = router->RegisterListener<FS_CinematicSceneMessage>(T_Cinematic_SceneEnded, this, &UGoalComponent::onSceneEnded);
    phaseHandle = router->RegisterListener<FS_TimePhaseChangedMessage>(T_Time_PhaseChanged, this, &UGoalComponent::onTimePhaseChanged);
}

void UGoalComponent::unregisterListeners(){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    for(FGameplayMessageListenerHandle* handle : {&sceneStartedHandle, &sceneEndedHandle, &phaseHandle}){
        if(router != nullptr && handle->IsValid()){
            router->UnregisterListener(*handle);
        }
        *handle = FGameplayMessageListenerHandle();
    }
}

void UGoalComponent::onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    const AActor* owner = GetOwner();
    const ABaseAICharacter* character = getCharacter();
    if(owner == nullptr || !owner->HasAuthority() || sceneTagHeld.IsValid() || (character != nullptr && character->ownsSceneHandOff())){
        return;
    }
    const bool isListed = message.actors.ContainsByPredicate([owner](const TObjectPtr<AActor>& actor){
        return actor.Get() == owner;
    });
    if(isListed){
        sceneTagHeld = message.sceneTag;
        scenePlayerHeld = message.player;
        suspendForScene();
    }
}

void UGoalComponent::onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    // Matched by the recorded sceneTag and player, never by the actors list (it may be empty on SceneEnded).
    if(!sceneTagHeld.IsValid() || message.sceneTag != sceneTagHeld || message.player != scenePlayerHeld.Get()){
        return;
    }
    sceneTagHeld = FGameplayTag();
    scenePlayerHeld = nullptr;
    resumeAfterScene();
}

// ---------- the threat response (3.11, Step 12) ----------

FGameplayTag UGoalComponent::getSituationTag() const{
    if(orderTag == T_AI_Duty_FollowPlayer){
        return T_AI_Situation_FollowingPlayer;
    }
    const ABaseAICharacter* character = getCharacter();
    if(character != nullptr){
        const float insideSquared = FMath::Square(UAINPCSettings::get()->insideBaseRadiusCm);
        if(FVector::DistSquared(character->GetActorLocation(), basePost) <= insideSquared){
            return T_AI_Situation_InsideBase;   // never "flee toward base" when already there
        }
    }
    if(currentDuty == T_AI_Duty_Standby || currentDuty == T_AI_Duty_GuardBase){
        return T_AI_Situation_OnStandby;
    }
    return T_AI_Situation_AwayOnDuty;
}

E_ThreatResponse UGoalComponent::evaluateThreatResponse(const FS_ThreatWarning& warning) const{
    const ABaseAICharacter* self = getCharacter();
    const UDA_NPCProfile* profile = self != nullptr ? self->getProfile() : nullptr;
    if(profile == nullptr){
        return E_ThreatResponse::Ignore;
    }
    const FGameplayTag situation = getSituationTag();
    E_ThreatResponse response = UAINPCSettings::get()->findDefaultResponse(situation);
    if(const FS_ThreatResponseRow* row = profile->findResponseOverride(situation)){
        response = row->response;   // the creature's own data
    }
    if(!profile->fearless && fear != nullptr){
        response = fear->applyReaction(response, warning, GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f);
    }
    lastResponse = response;
    AI_LOG(Log, this, "AI %s threat response %s (%s)", *self->getNpcId().ToString(), *UEnum::GetValueAsString(response), *situation.ToString());
    return response;
}

int32 UGoalComponent::broadcastThreatWarning(){
    ABaseAICharacter* self = getCharacter();
    const ABaseAIController* controller = getAIController();
    const UAIMemoryComponent* memory = controller != nullptr ? controller->getMemory() : nullptr;
    if(self == nullptr || memory == nullptr || !self->HasAuthority()){
        return 0;
    }
    // The warning carries only what the sender's memory holds (3.3).
    AActor* target = memory->getAcquiredTarget();
    const FS_PerceptionRecord* record = target != nullptr ? memory->findRecord(target, T_AI_Memory_Enemy) : nullptr;
    if(record == nullptr){
        for(const FS_PerceptionRecord& candidate : memory->getRecords()){
            if(candidate.recordTypeTag == T_AI_Memory_Enemy || candidate.recordTypeTag == T_AI_Memory_Noise){
                record = &candidate;
                break;
            }
        }
    }
    if(record == nullptr){
        return 0;
    }
    FS_ThreatWarning warning;
    warning.location = record->location;
    warning.direction = (record->location - self->GetActorLocation()).GetSafeNormal();
    warning.confidence = memory->getCurrentConfidence(*record);
    warning.detectionType = record->senseTag;
    warning.sender = self;
    if(record->senseTag == T_Perception_Sense_Vision && record->subject.IsValid()){
        warning.knownFactionTag = UAINPCLibrary::getFactionOf(record->subject.Get());   // only if it saw the threat
        int32 seenHostiles = 0;
        for(const FS_PerceptionRecord& other : memory->getRecords()){
            seenHostiles += (other.senseTag == T_Perception_Sense_Vision && other.recordTypeTag == T_AI_Memory_Enemy && other.subject.IsValid()) ? 1 : 0;
        }
        warning.approximateSize = seenHostiles > 1 ? seenHostiles : 0;   // only if it saw more than one
    }
    // Receivers: the same group, plus friendly NPCs within the warning radius.
    TSet<ABaseAICharacter*> receivers;
    if(const UGroupComponent* group = UGroupComponent::findOn(self)){
        if(const UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this)){
            for(APawn* member : groups->getMembers(group->getGroupId())){
                if(ABaseAICharacter* npc = Cast<ABaseAICharacter>(member)){
                    receivers.Add(npc);
                }
            }
        }
    }
    const float radius = (self->getProfile() != nullptr && self->getProfile()->warningRadiusCm > 0.0f) ? self->getProfile()->warningRadiusCm : UAINPCSettings::get()->warningRadiusCm;
    if(const UAIServices* services = UAIServices::get(this)){
        for(ABaseAICharacter* other : services->getLoadedAI()){
            if(other != self && FVector::DistSquared(other->GetActorLocation(), self->GetActorLocation()) <= FMath::Square(radius)
                && UAINPCLibrary::isFriendlyRelation(UAINPCLibrary::getRelation(other, self))){
                receivers.Add(other);
            }
        }
    }
    receivers.Remove(self);
    int32 delivered = 0;
    for(ABaseAICharacter* receiver : receivers){
        if(receiver != nullptr && !receiver->isDeadNow() && receiver->getGoal() != nullptr){
            receiver->getGoal()->receiveThreatWarning(warning);
            delivered++;
        }
    }
    // 3.11 row 1: the player is warned through presentation (A89). The warning itself never reaches a client (§11).
    if(UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_AI_ThreatWarned;
        event.location = self->GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(self);
        event.magnitude = warning.confidence;
        cosmetic->raiseCosmeticEvent(event);
    }
    AI_LOG(Log, this, "AI %s warning sent to %d NPC(s)", *self->getNpcId().ToString(), delivered);
    return delivered;
}

void UGoalComponent::receiveThreatWarning(const FS_ThreatWarning& warning){
    evaluateThreatResponse(warning);   // a warning is information, not a command
    if(ABaseAIController* controller = getAIController()){
        controller->sendEvent(T_AI_Event_ThreatWarning, FConstStructView::Make(warning));
    }
}

// ---------- the activity window (3.14, Step 19) ----------

bool UGoalComponent::isInActivityWindow() const{
    if(profileRef == nullptr){
        return true;
    }
    return isDayNow ? profileRef->activeAtDay : profileRef->activeAtNight;
}

void UGoalComponent::applyTimePhase(bool isDay){
    isDayNow = isDay;
    ABaseAICharacter* character = getCharacter();
    if(character == nullptr || profileRef == nullptr || !character->HasAuthority()){
        return;
    }
    // R14 §11 RESOLVED: phase-inactive creatures are hidden by B12.
    character->setPhaseHidden(isDay ? profileRef->invisibleAtDay : profileRef->invisibleAtNight);
    if(ABaseAIController* controller = getAIController()){
        controller->sendEvent(T_AI_Event_TimePhase);
    }
}

void UGoalComponent::onTimePhaseChanged(FGameplayTag channel, const FS_TimePhaseChangedMessage& message){
    // PROPOSED: Dawn and Day are day, Dusk and Night are night (a different split is this one line).
    applyTimePhase(message.newPhase == E_DayNightPhase::Dawn || message.newPhase == E_DayNightPhase::Day);
}
