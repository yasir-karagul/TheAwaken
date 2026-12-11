// Private/AINPCFramework/AIMemoryComponent.cpp
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/PerceptionComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace AIMemoryRules{
    constexpr float subjectlessMergeDistanceCm = 300.0f;   // a second noise this close refreshes the first (PROPOSED)
    constexpr float damageRecordConfidence = 0.4f;         // Step 15 item 7: low confidence
}

UAIMemoryComponent::UAIMemoryComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // a short timer, never per frame (Doc02 §5)
    updateInterval = UAINPCSettings::get()->memoryUpdateIntervalSeconds;
}

void UAIMemoryComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(updateTimer);
    }
    Super::EndPlay(endPlayReason);
}

ABaseAIController* UAIMemoryComponent::getAIController() const{
    return Cast<ABaseAIController>(GetOwner());
}

ABaseAICharacter* UAIMemoryComponent::getCharacter() const{
    const ABaseAIController* controller = getAIController();
    return controller != nullptr ? controller->getAICharacter() : nullptr;
}

// ---------- records ----------

void UAIMemoryComponent::writeRecord(const FS_PerceptionRecord& record, E_FactionRelationship relation){
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    FS_PerceptionRecord* existing = nullptr;
    if(record.subject.IsValid()){
        existing = records.FindByPredicate([&record](const FS_PerceptionRecord& other){
            return other.subject == record.subject && other.recordTypeTag == record.recordTypeTag;
        });
    }else{
        existing = records.FindByPredicate([&record](const FS_PerceptionRecord& other){
            return !other.subject.IsValid() && other.recordTypeTag == record.recordTypeTag
                && FVector::DistSquared(other.location, record.location) <= FMath::Square(AIMemoryRules::subjectlessMergeDistanceCm);
        });
    }
    if(existing != nullptr){
        const bool wasLocatedByDamage = existing->locatedByDamage;
        *existing = record;
        existing->locatedByDamage = wasLocatedByDamage || record.locatedByDamage;
        existing->timestamp = now;
    }else{
        FS_PerceptionRecord added = record;
        added.timestamp = now;
        records.Add(added);
    }
    AI_LOG(Verbose, this, "%s memory: %s %s at %s (%.2f)", *GetNameSafe(getCharacter()), *record.recordTypeTag.ToString(), *GetNameSafe(record.subject.Get()),
        *record.location.ToCompactString(), record.confidence);
    ensureTimer();
    if(UAINPCLibrary::isHostileRelation(relation) && acquiredTarget == nullptr){
        evaluateTarget();   // acquisition does not wait for the timer
    }
}

void UAIMemoryComponent::noteDamagedBy(AActor* instigator){
    const ABaseAICharacter* self = getCharacter();
    if(instigator == nullptr || self == nullptr){
        return;
    }
    const UDA_NPCProfile* profile = self->getProfile();
    FS_PerceptionRecord record;
    record.subject = instigator;
    record.recordTypeTag = T_AI_Memory_Enemy;
    record.location = instigator->GetActorLocation();
    record.confidence = AIMemoryRules::damageRecordConfidence;
    record.locatedByDamage = true;
    record.decayRate = profile != nullptr ? profile->getMemoryDecay(T_AI_Memory_Enemy) : UAINPCSettings::get()->defaultMemoryDecayPerSecond;
    record.importance = profile != nullptr ? profile->getMemoryImportance(T_AI_Memory_Enemy) : 1.0f;
    // Keep a stronger sense record's confidence: only raise the record, never lower it.
    if(const FS_PerceptionRecord* known = findRecord(instigator, T_AI_Memory_Enemy)){
        record.confidence = FMath::Max(record.confidence, getCurrentConfidence(*known));
        record.senseTag = known->senseTag;
    }
    writeRecord(record, UAINPCLibrary::getRelation(self, instigator));
}

bool UAIMemoryComponent::hasRecordOf(const AActor* subject) const{
    return subject != nullptr && records.ContainsByPredicate([subject](const FS_PerceptionRecord& record){
        return record.subject.Get() == subject;
    });
}

const FS_PerceptionRecord* UAIMemoryComponent::findRecord(const AActor* subject, const FGameplayTag& recordTypeTag) const{
    return records.FindByPredicate([subject, &recordTypeTag](const FS_PerceptionRecord& record){
        return record.subject.Get() == subject && record.recordTypeTag == recordTypeTag;
    });
}

float UAIMemoryComponent::getCurrentConfidence(const FS_PerceptionRecord& record) const{
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : record.timestamp;
    return FMath::Max(0.0f, record.confidence - record.decayRate * static_cast<float>(now - record.timestamp));
}

bool UAIMemoryComponent::isFreshEnough(const FS_PerceptionRecord& record) const{
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : record.timestamp;
    return now - record.timestamp <= UAINPCSettings::get()->rememberedDetectionAgeSeconds;   // inclusive (Doc02 19.9)
}

// ---------- the timer ----------

void UAIMemoryComponent::shutDownForDeath(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(updateTimer);
    }
    acquiredTarget.Reset();   // no AI.Target.Lost: a dead NPC does not report what it saw
}

void UAIMemoryComponent::ensureTimer(){
    const ABaseAICharacter* character = getCharacter();
    if(character != nullptr && character->isDeadNow()){
        return;   // SIM-AI-003: a record written after death never restarts the timer
    }
    UWorld* world = GetWorld();
    if(world == nullptr || world->GetTimerManager().IsTimerActive(updateTimer)){
        return;
    }
    world->GetTimerManager().SetTimer(updateTimer, this, &UAIMemoryComponent::updateMemory, FMath::Max(0.05f, updateInterval), true);
}

void UAIMemoryComponent::setUpdateInterval(float seconds){
    updateInterval = FMath::Max(0.05f, seconds);
    UWorld* world = GetWorld();
    if(world != nullptr && world->GetTimerManager().IsTimerActive(updateTimer)){
        world->GetTimerManager().ClearTimer(updateTimer);
        ensureTimer();
    }
}

void UAIMemoryComponent::updateMemory(){
    const ABaseAIController* controller = getAIController();
    const UPerceptionComponent* perception = controller != nullptr ? controller->getAwakenPerception() : nullptr;
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    // A subject still in sight keeps its record fresh: the engine raises an event only when sight changes.
    for(FS_PerceptionRecord& record : records){
        AActor* subject = record.subject.Get();
        if(subject != nullptr && perception != nullptr && perception->isPerceptionEnabled() && perception->isCurrentlySeen(subject)){
            record.timestamp = now;
            record.location = subject->GetActorLocation();
        }
    }
    // Drop records whose confidence reached 0, and records whose subject is gone.
    AActor* target = acquiredTarget.Get();
    records.RemoveAll([this](const FS_PerceptionRecord& record){
        const bool subjectGone = !record.subject.IsValid() && !record.subject.IsExplicitlyNull();
        return subjectGone || getCurrentConfidence(record) <= 0.0f;
    });
    if(target == nullptr && acquiredTarget.IsStale()){
        loseTarget(nullptr);   // destroyed or streamed out
    }
    evaluateTarget();
    refreshRemembered();
    // Essential (3.21): a hostile that keeps an Essential NPC as its target within the nearby distance keeps its hour from counting.
    if(const ABaseAICharacter* targetNpc = Cast<ABaseAICharacter>(acquiredTarget.Get())){
        const ABaseAICharacter* self = getCharacter();
        if(self != nullptr && targetNpc->getWounded() != nullptr && UAINPCLibrary::isHostileRelation(UAINPCLibrary::getRelation(self, targetNpc))
            && FVector::DistSquared(self->GetActorLocation(), targetNpc->GetActorLocation()) <= FMath::Square(UAINPCSettings::get()->nearbyDistanceCm)){
            targetNpc->getWounded()->noteCombat();
        }
    }
    if(records.Num() == 0 && acquiredTarget == nullptr && GetWorld() != nullptr){
        GetWorld()->GetTimerManager().ClearTimer(updateTimer);   // nothing to remember: no timer
    }
}

void UAIMemoryComponent::refreshRemembered(){
    ABaseAICharacter* self = getCharacter();
    UAwarenessRegistry* registry = UAwarenessRegistry::get(this);
    if(self == nullptr || registry == nullptr){
        return;
    }
    TSet<TWeakObjectPtr<AActor>> freshNow;
    for(const FS_PerceptionRecord& record : records){
        AActor* subject = record.subject.Get();
        if(subject != nullptr && record.recordTypeTag == T_AI_Memory_Enemy && UAINPCLibrary::isPlayerPawn(subject) && isFreshEnough(record)){
            freshNow.Add(subject);
        }
    }
    for(const TWeakObjectPtr<AActor>& subject : rememberedReported){
        if(!freshNow.Contains(subject)){
            registry->removeRemembered(self, subject.Get());
        }
    }
    for(const TWeakObjectPtr<AActor>& subject : freshNow){
        registry->addRemembered(self, subject.Get());
    }
    rememberedReported = MoveTemp(freshNow);
}

// ---------- the target (Step 7 items 3 and 4) ----------

bool UAIMemoryComponent::isLocatedForAcquisition(const FS_PerceptionRecord& record) const{
    if(record.locatedByDamage){
        return true;   // an unseen attacker (Step 15 item 7)
    }
    if(record.senseTag == T_Perception_Sense_Vision){
        return true;
    }
    // Hearing locates only for a profile without vision (3.2: a hear-but-not-see creature must be able to fight).
    const ABaseAICharacter* self = getCharacter();
    const UDA_NPCProfile* profile = self != nullptr ? self->getProfile() : nullptr;
    return record.senseTag == T_Perception_Sense_Hearing && profile != nullptr && !profile->hasVision();
}

AActor* UAIMemoryComponent::pickBestThreat() const{
    const ABaseAICharacter* self = getCharacter();
    if(self == nullptr){
        return nullptr;
    }
    const UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(this);
    AActor* best = nullptr;
    float bestScore = 0.0f;
    for(const FS_PerceptionRecord& record : records){
        AActor* subject = record.subject.Get();
        if(subject == nullptr || record.recordTypeTag != T_AI_Memory_Enemy || !isLocatedForAcquisition(record)){
            continue;
        }
        if(!UAINPCLibrary::isHostileRelation(UAINPCLibrary::getRelation(self, subject))){
            continue;   // only Hostile or AtWar (problem 7); Suspicious is watched, not attacked
        }
        const ABaseAICharacter* npcSubject = Cast<ABaseAICharacter>(subject);
        if(npcSubject != nullptr && npcSubject->isDeadNow()){
            continue;
        }
        if(simulation != nullptr && !simulation->mayTarget(self, subject)){
            continue;   // a base target of an unattended base (3.13)
        }
        const float score = record.importance * getCurrentConfidence(record);
        if(score > bestScore){
            best = subject;
            bestScore = score;
        }
    }
    return best;
}

void UAIMemoryComponent::evaluateTarget(){
    const ABaseAICharacter* character = getCharacter();
    if(character != nullptr && character->isDeadNow()){
        return;   // SIM-AI-003
    }
    AActor* current = acquiredTarget.Get();
    if(current != nullptr){
        const FS_PerceptionRecord* record = findRecord(current, T_AI_Memory_Enemy);
        if(record == nullptr || getCurrentConfidence(*record) <= 0.0f || isTargetGivenUp){
            loseTarget(current);
        }
        return;
    }
    if(AActor* best = pickBestThreat()){
        acquireTarget(best);
    }
}

void UAIMemoryComponent::acquireTarget(AActor* target){
    ABaseAICharacter* self = getCharacter();
    if(target == nullptr || self == nullptr || acquiredTarget.Get() == target){
        return;
    }
    acquiredTarget = target;
    isTargetGivenUp = false;
    FS_AIPerceptionMessage message;
    message.npc = self;
    message.target = target;
    if(const FS_PerceptionRecord* record = findRecord(target, T_AI_Memory_Enemy)){
        message.senseTag = record->senseTag;
    }
    AIMessages::raise(this, T_AI_Target_Acquired, message);
    if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
        registry->addAwareness(self, target);
    }
    if(self->getEnemyAwareState() == E_EnemyAwareState::Idle){
        self->setEnemyAwareState(E_EnemyAwareState::Aware);
    }
    if(UWeaponSelectionComponent* weapons = self->getWeaponSelection()){
        weapons->selectWeapon();   // 3.12: the selection runs when the target changes
    }
    if(ABaseAIController* controller = getAIController()){
        controller->sendEvent(T_AI_Target_Acquired, FConstStructView::Make(message));
    }
    ensureTimer();
    AI_LOG(Log, this, "AI %s acquired target %s", *self->getNpcId().ToString(), *GetNameSafe(target));
}

void UAIMemoryComponent::loseTarget(AActor* target){
    ABaseAICharacter* self = getCharacter();
    if(acquiredTarget.IsExplicitlyNull()){
        return;
    }
    acquiredTarget = nullptr;
    isTargetGivenUp = false;
    if(self == nullptr){
        return;
    }
    FS_AIPerceptionMessage message;
    message.npc = self;
    message.target = target;
    AIMessages::raise(this, T_AI_Target_Lost, message);
    if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
        registry->removeAwareness(self);
    }
    if(self->getEnemyAwareState() == E_EnemyAwareState::Aware){
        self->setEnemyAwareState(E_EnemyAwareState::Idle);
    }
    if(ABaseAIController* controller = getAIController()){
        controller->sendEvent(T_AI_Target_Lost, FConstStructView::Make(message));
    }
    AI_LOG(Log, this, "AI %s lost target %s", *self->getNpcId().ToString(), *GetNameSafe(target));
}

void UAIMemoryComponent::forgetSubject(const AActor* subject){
    if(subject == nullptr){
        return;
    }
    records.RemoveAll([subject](const FS_PerceptionRecord& record){
        return record.subject.Get() == subject;
    });
    if(acquiredTarget.Get() == subject){
        loseTarget(const_cast<AActor*>(subject));
    }
}

void UAIMemoryComponent::giveUpTarget(){
    AActor* target = acquiredTarget.Get();
    if(target != nullptr){
        forgetSubject(target);   // re-acquired only when a sense finds it again
    }
}

void UAIMemoryComponent::clearAwareness(){
    if(acquiredTarget.Get() != nullptr){
        loseTarget(acquiredTarget.Get());
    }
    if(UAwarenessRegistry* registry = UAwarenessRegistry::get(this)){
        if(ABaseAICharacter* self = getCharacter()){
            registry->removeNpc(self);
        }
    }
    rememberedReported.Reset();
}
