// Private/AINPCFramework/WoundedComponent.cpp
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIGroupSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UWoundedComponent::UWoundedComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UWoundedComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UWoundedComponent, woundedState);   // COND_None: animation and friendly UI
}

void UWoundedComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(recoveryTimer);
    }
    Super::EndPlay(endPlayReason);
}

void UWoundedComponent::initialize(const UDA_NPCProfile& profile){
    profileRef = &profile;
    thresholds = profile.woundedThresholds;   // least severe first (data check, Step 3)
}

float UWoundedComponent::getHealthFraction() const{
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(GetOwner());
    if(vitals == nullptr || vitals->getMaxHP() <= 0.0f){
        return 1.0f;
    }
    return FMath::Clamp(vitals->getCurrentHP() / vitals->getMaxHP(), 0.0f, 1.0f);
}

bool UWoundedComponent::isAtFloor() const{
    // Stats stops an Essential NPC's health at the floor (UAS_CoreVitals::isFloorProtected reads the Difficulty health floor).
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(GetOwner());
    const float floorValue = UDifficultySubsystem::getHealthFloor(GetOwner());
    return vitals != nullptr && profileRef != nullptr && profileRef->essential && vitals->getCurrentHP() <= floorValue + KINDA_SMALL_NUMBER;
}

void UWoundedComponent::evaluateFromHealth(){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority() || woundedState == E_NPCWoundedState::Dead){
        return;
    }
    const float fraction = getHealthFraction();
    E_NPCWoundedState next = E_NPCWoundedState::Healthy;
    for(const FS_WoundedThreshold& threshold : thresholds){
        if(fraction <= threshold.atOrBelowHealthFraction){   // inclusive (Doc02 19.9)
            next = threshold.state;
        }
    }
    if(next != woundedState){
        enterWoundedState(next);
    }
    if(isAtFloor() && essentialFloorSinceGameTime < 0){
        startEssentialWatch();
    }
}

void UWoundedComponent::enterWoundedState(E_NPCWoundedState newState){
    ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
    if(owner == nullptr || !owner->HasAuthority() || newState == woundedState){
        return;
    }
    const E_NPCWoundedState previous = woundedState;
    woundedState = newState;
    owner->setStateTag(T_AI_State_Wounded, newState != E_NPCWoundedState::Healthy && newState != E_NPCWoundedState::Dead);
    FS_AIWoundedMessage message;
    message.npc = owner;
    message.newState = newState;
    AIMessages::raise(this, T_AI_Wounded, message);
    if(newState > previous && newState != E_NPCWoundedState::Dead){
        if(UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this)){
            groups->onMemberWounded(owner);   // AI.Ally.Wounded with the groupId
        }
        if(UGoalComponent* goal = owner->getGoal()){
            if(goal->getFearState() != nullptr){
                goal->getFearState()->addSource(T_AI_Fear_Wounded, GetWorld()->GetTimeSeconds());
            }
        }
        // 3.9 pain: Scream and Call For Help raise presentation; Call For Help also warns the group.
        if(profileRef != nullptr && (profileRef->painBehavior == E_PainBehavior::Scream || profileRef->painBehavior == E_PainBehavior::CallForHelp)){
            if(UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this)){
                FS_CosmeticEvent event;
                event.eventTag = T_Cosmetic_Event_AI_Pain;
                event.location = owner->GetActorLocation();
                event.instigator = UCosmeticEventSubsystem::makeInstigatorId(owner);
                event.magnitude = static_cast<float>(static_cast<uint8>(newState));
                cosmetic->raiseCosmeticEvent(event);
            }
            if(profileRef->painBehavior == E_PainBehavior::CallForHelp && owner->getGoal() != nullptr){
                owner->getGoal()->broadcastThreatWarning();
            }
        }
    }
    if(ABaseAIController* controller = owner->getAIController()){
        controller->sendEvent(T_AI_Event_WoundedChanged);
    }
    onWoundedStateChanged.Broadcast(previous, woundedState);   // the host gets no OnRep
    AI_LOG(Log, this, "AI %s wounded state %s -> %s", *owner->getNpcId().ToString(), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(newState));
    if(profileRef != nullptr && newState >= profileRef->incapacitatedState && newState != E_NPCWoundedState::Dead){
        attemptRecovery();
    }
}

void UWoundedComponent::OnRep_woundedState(E_NPCWoundedState previous){
    onWoundedStateChanged.Broadcast(previous, woundedState);
}

void UWoundedComponent::setDead(){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority() || woundedState == E_NPCWoundedState::Dead){
        return;
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(recoveryTimer);
    }
    enterWoundedState(E_NPCWoundedState::Dead);
}

bool UWoundedComponent::isCarryable() const{
    return profileRef != nullptr && woundedState >= profileRef->incapacitatedState && woundedState != E_NPCWoundedState::Dead;
}

// ---------- recovery (3.9) ----------

void UWoundedComponent::attemptRecovery(){
    UWorld* world = GetWorld();
    if(world == nullptr || profileRef == nullptr || profileRef->recoveryDelaySeconds <= 0.0f || !profileRef->hasCapability(T_AI_Capability_CanRecover)){
        return;
    }
    if(world->GetTimerManager().IsTimerActive(recoveryTimer)){
        return;
    }
    recoveryStartedSeconds = world->GetTimeSeconds();
    // A short real-time timer is right here (Doc02 19.4: short gameplay timers use real time).
    world->GetTimerManager().SetTimer(recoveryTimer, this, &UWoundedComponent::finishRecovery, profileRef->recoveryDelaySeconds, false);
}

void UWoundedComponent::finishRecovery(){
    ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
    if(owner == nullptr || profileRef == nullptr || woundedState == E_NPCWoundedState::Dead){
        return;
    }
    if(lastDamageSeconds > recoveryStartedSeconds){
        recoveryStartedSeconds = -1.0;
        attemptRecovery();   // hit meanwhile: start again
        return;
    }
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(owner);
    if(vitals != nullptr){
        const float targetHP = vitals->getMaxHP() * profileRef->recoveryHealthFraction;
        const float delta = targetHP - vitals->getCurrentHP();
        if(delta > 0.0f){
            UStatsLibrary::modifyHP(owner, delta, T_Stats_Source_Regeneration, owner);   // the Stats framework writes health, not B12
        }
    }
    evaluateFromHealth();
    FS_AIWoundedMessage message;
    message.npc = owner;
    message.newState = woundedState;
    AIMessages::raise(this, T_AI_Recovered, message);
    AI_LOG(Log, this, "AI %s recovered to %s", *owner->getNpcId().ToString(), *UEnum::GetValueAsString(woundedState));
}

// ---------- Essential (3.21, A95, A100, S5-F27) ----------

void UWoundedComponent::noteCombat(){
    if(UWorld* world = GetWorld()){
        lastDamageSeconds = world->GetTimeSeconds();
    }
    if(essentialFloorSinceGameTime >= 0){
        if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
            essentialFloorSinceGameTime = time->getGameTime();   // the hour must be free of combat throughout
        }
    }
}

void UWoundedComponent::startEssentialWatch(){
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    essentialFloorSinceGameTime = time != nullptr ? time->getGameTime() : 0;
    AI_LOG(Log, this, "Essential %s at the floor: recovery after %.0f game seconds without combat", *GetNameSafe(GetOwner()), UAINPCSettings::get()->essentialRecoveryGameSeconds);
}

bool UWoundedComponent::isEssentialRecoveryDue(int64 nowGameTime) const{
    return essentialFloorSinceGameTime >= 0
        && nowGameTime - essentialFloorSinceGameTime >= static_cast<int64>(UAINPCSettings::get()->essentialRecoveryGameSeconds);
}

void UWoundedComponent::checkEssentialRecovery(){
    ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(owner == nullptr || time == nullptr || !owner->HasAuthority() || essentialFloorSinceGameTime < 0 || woundedState == E_NPCWoundedState::Dead){
        return;
    }
    if(UAINPCLibrary::isActorThreatened(owner)){
        noteCombat();   // a hostile aware of it within the nearby distance
        return;
    }
    if(!isEssentialRecoveryDue(time->getGameTime())){
        return;
    }
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(owner);
    if(vitals != nullptr && vitals->getMaxHP() > vitals->getCurrentHP()){
        UStatsLibrary::modifyHP(owner, vitals->getMaxHP() - vitals->getCurrentHP(), T_Stats_Source_Regeneration, owner);   // to full, through Stats
    }
    essentialFloorSinceGameTime = -1;
    evaluateFromHealth();
    FS_AIWoundedMessage message;
    message.npc = owner;
    message.newState = woundedState;
    AIMessages::raise(this, T_AI_Recovered, message);
    AI_LOG(Log, this, "Essential %s recovered to full after one in-game hour without combat", *owner->getNpcId().ToString());
}
