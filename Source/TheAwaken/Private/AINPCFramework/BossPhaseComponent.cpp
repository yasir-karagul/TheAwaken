// Private/AINPCFramework/BossPhaseComponent.cpp
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_BossPhaseDefinition.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UBossPhaseComponent::UBossPhaseComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UBossPhaseComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UBossPhaseComponent, currentPhase);   // COND_None: the boss health bar's phase markers
}

void UBossPhaseComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(phaseTimer);
    }
    Super::EndPlay(endPlayReason);
}

void UBossPhaseComponent::initialize(const UDA_BossPhaseDefinition* definition){
    definitionRef = definition;
    currentPhase = 0;
    firedTriggerIndices.Reset();
    alliesLost = 0;
    if(definition != nullptr && definition->phases.Num() > 0){
        addedCapabilities.AppendTags(definition->phases[0].addedCapabilities);
        extraCommands.AppendTags(definition->phases[0].extraCommands);
    }
    startPhaseTimer();
}

int32 UBossPhaseComponent::getPhaseCount() const{
    return definitionRef != nullptr ? definitionRef->phases.Num() : 0;
}

void UBossPhaseComponent::setPhase(int32 newPhase){
    ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
    if(owner == nullptr || !owner->HasAuthority() || definitionRef == nullptr || !definitionRef->phases.IsValidIndex(newPhase) || newPhase == currentPhase){
        return;
    }
    currentPhase = newPhase;
    firedTriggerIndices.Reset();
    alliesLost = 0;
    const FS_BossPhase& phase = definitionRef->phases[newPhase];
    addedCapabilities.AppendTags(phase.addedCapabilities);
    extraCommands.AppendTags(phase.extraCommands);
    ABaseAIController* controller = owner->getAIController();
    if(controller != nullptr && phase.combatSubtree.IsValid()){
        controller->linkSubtree(T_AI_Combat_Current, phase.combatSubtree);   // re-entered on AI.Phase.Changed, as for duties
    }
    FS_AIPhaseMessage message;
    message.boss = owner;
    message.newPhase = newPhase;
    AIMessages::raise(this, T_AI_Phase_Changed, message);
    if(controller != nullptr){
        controller->sendEvent(T_AI_Phase_Changed, FConstStructView::Make(message));
    }
    // Problem 32: VFX and Audio play the phase change on every machine.
    if(UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_AI_PhaseChanged;
        event.location = owner->GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(owner);
        event.magnitude = static_cast<float>(newPhase);
        cosmetic->raiseCosmeticEvent(event);
    }
    onPhaseChanged.Broadcast(currentPhase);   // the host gets no OnRep
    startPhaseTimer();
    AI_LOG(Log, this, "boss %s entered phase %d", *owner->getNpcId().ToString(), newPhase);
}

void UBossPhaseComponent::OnRep_currentPhase(){
    onPhaseChanged.Broadcast(currentPhase);
}

// ---------- triggers ----------

void UBossPhaseComponent::startPhaseTimer(){
    UWorld* world = GetWorld();
    phaseTimerExpired = false;
    if(world == nullptr || definitionRef == nullptr || !definitionRef->phases.IsValidIndex(currentPhase + 1)){
        return;
    }
    world->GetTimerManager().ClearTimer(phaseTimer);
    for(const FS_BossPhaseTriggerRow& trigger : definitionRef->phases[currentPhase + 1].triggers){
        if(trigger.kind == E_BossPhaseTrigger::SecondsInPhase && trigger.value > 0.0f){
            world->GetTimerManager().SetTimer(phaseTimer, this, &UBossPhaseComponent::onPhaseTimer, trigger.value, false);
            break;
        }
    }
}

void UBossPhaseComponent::onPhaseTimer(){
    phaseTimerExpired = true;
    evaluateNextPhase();
}

void UBossPhaseComponent::onOwnerDamaged(){
    evaluateNextPhase();
}

void UBossPhaseComponent::onStructureRemoved(const FGameplayTagContainer& pieceTags){
    if(definitionRef == nullptr || !definitionRef->phases.IsValidIndex(currentPhase + 1)){
        return;
    }
    const TArray<FS_BossPhaseTriggerRow>& triggers = definitionRef->phases[currentPhase + 1].triggers;
    for(int32 index = 0; index < triggers.Num(); index++){
        if(triggers[index].kind == E_BossPhaseTrigger::StructureDestroyed && (!triggers[index].tag.IsValid() || pieceTags.HasTag(triggers[index].tag))){
            firedTriggerIndices.Add(index);
        }
    }
    evaluateNextPhase();
}

void UBossPhaseComponent::onAllyLost(){
    alliesLost++;
    evaluateNextPhase();
}

void UBossPhaseComponent::notifyTrigger(const FGameplayTag& tag){
    if(definitionRef == nullptr || !definitionRef->phases.IsValidIndex(currentPhase + 1) || !tag.IsValid()){
        return;
    }
    const TArray<FS_BossPhaseTriggerRow>& triggers = definitionRef->phases[currentPhase + 1].triggers;
    for(int32 index = 0; index < triggers.Num(); index++){
        const bool isTagKind = triggers[index].kind == E_BossPhaseTrigger::EnvironmentTag || triggers[index].kind == E_BossPhaseTrigger::GameplayMessage;
        if(isTagKind && tag.MatchesTag(triggers[index].tag)){
            firedTriggerIndices.Add(index);
        }
    }
    evaluateNextPhase();
}

void UBossPhaseComponent::evaluateNextPhase(){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority() || definitionRef == nullptr || !definitionRef->phases.IsValidIndex(currentPhase + 1)){
        return;
    }
    const FS_BossPhase& next = definitionRef->phases[currentPhase + 1];
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(const_cast<AActor*>(owner));
    const float healthFraction = (vitals != nullptr && vitals->getMaxHP() > 0.0f) ? vitals->getCurrentHP() / vitals->getMaxHP() : 1.0f;
    int32 fired = 0;
    for(int32 index = 0; index < next.triggers.Num(); index++){
        const FS_BossPhaseTriggerRow& trigger = next.triggers[index];
        bool isMet = firedTriggerIndices.Contains(index);
        switch(trigger.kind){
            case E_BossPhaseTrigger::HealthBelowFraction:
                isMet = healthFraction <= trigger.value;   // inclusive (Doc02 19.9)
                break;
            case E_BossPhaseTrigger::SecondsInPhase:
                isMet = phaseTimerExpired;
                break;
            case E_BossPhaseTrigger::AlliesLost:
                isMet = alliesLost >= FMath::Max(1, FMath::RoundToInt(trigger.value));
                break;
            default:
                break;
        }
        fired += isMet ? 1 : 0;
    }
    const bool shouldEnter = next.requireAllTriggers ? (fired == next.triggers.Num() && fired > 0) : fired > 0;
    if(shouldEnter){
        setPhase(currentPhase + 1);
    }
}
