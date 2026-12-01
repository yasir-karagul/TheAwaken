// Private/AINPCFramework/PerceptionComponent.cpp
#include "AINPCFramework/PerceptionComponent.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/SenseModules.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "AIController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"

UPerceptionComponent::UPerceptionComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // event driven (Doc02 §5)
}

APawn* UPerceptionComponent::getControlledPawn() const{
    const AController* controller = Cast<AController>(GetOwner());
    return controller != nullptr ? controller->GetPawn() : nullptr;
}

UAIMemoryComponent* UPerceptionComponent::getMemory() const{
    return GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UAIMemoryComponent>() : nullptr;
}

void UPerceptionComponent::configureFromProfile(const UDA_NPCProfile& profile, UAIPerceptionComponent& enginePerception){
    profileRef = &profile;
    engine = &enginePerception;
    modules.Reset();
    for(const USenseModule* module : profile.senses){
        if(module == nullptr){
            continue;
        }
        module->configure(enginePerception);
        modules.Add(module);
    }
    enginePerception.RequestStimuliListenerUpdate();
    enginePerception.OnTargetPerceptionUpdated.AddUniqueDynamic(this, &UPerceptionComponent::onTargetPerceptionUpdated);
    AI_LOG(Verbose, this, "%s: %d sense module(s) configured", *GetNameSafe(getControlledPawn()), modules.Num());
}

const USenseModule* UPerceptionComponent::findModuleFor(const FAISenseID& senseId) const{
    for(const USenseModule* module : modules){
        const TSubclassOf<UAISense> senseClass = module != nullptr ? module->getSenseClass() : nullptr;
        if(senseClass != nullptr && UAISense::GetSenseID(senseClass) == senseId){
            return module;
        }
    }
    return nullptr;
}

bool UPerceptionComponent::isCurrentlySeen(const AActor* subject) const{
    if(engine == nullptr || subject == nullptr){
        return false;
    }
    const FActorPerceptionInfo* info = engine->GetActorInfo(*subject);
    if(info == nullptr){
        return false;
    }
    const FAISenseID sightId = UAISense::GetSenseID<UAISense_Sight>();
    for(const FAIStimulus& stimulus : info->LastSensedStimuli){
        if(stimulus.Type == sightId && stimulus.WasSuccessfullySensed() && !stimulus.IsExpired()){
            return true;
        }
    }
    return false;
}

void UPerceptionComponent::setPerceptionEnabled(bool enabled){
    if(perceptionEnabled == enabled){
        return;
    }
    perceptionEnabled = enabled;
    if(engine == nullptr){
        return;
    }
    for(const USenseModule* module : modules){
        const TSubclassOf<UAISense> senseClass = module != nullptr ? module->getSenseClass() : nullptr;
        if(senseClass != nullptr){
            engine->SetSenseEnabled(senseClass, enabled);   // engine name
        }
    }
}

void UPerceptionComponent::onTargetPerceptionUpdated(AActor* source, FAIStimulus stimulus){
    if(!perceptionEnabled || !stimulus.WasSuccessfullySensed()){
        return;   // a lost stimulus refreshes nothing: the record decays from its last refresh
    }
    handleStimulus(source, stimulus);
}

void UPerceptionComponent::handleStimulus(AActor* source, const FAIStimulus& stimulus){
    APawn* self = getControlledPawn();
    if(source == nullptr || self == nullptr || source == self || profileRef == nullptr){
        return;
    }
    // Stage 1 drops: the NPC itself and actors of the same group.
    const UGroupComponent* myGroup = UGroupComponent::findOn(self);
    const UGroupComponent* theirGroup = UGroupComponent::findOn(source);
    if(myGroup != nullptr && theirGroup != nullptr && !myGroup->getGroupId().IsNone() && myGroup->getGroupId() == theirGroup->getGroupId()){
        return;
    }
    const USenseModule* module = findModuleFor(stimulus.Type);
    if(module == nullptr){
        return;
    }
    FS_PerceptionRecord record = module->toRecord(stimulus, source);
    // Stage 2: the faction relation.
    const E_FactionRelationship relation = UAINPCLibrary::getRelation(self, source);
    const bool isHostile = UAINPCLibrary::isHostileRelation(relation);
    const bool isHearing = module->IsA<UHearingSense>();
    if(isHearing){
        // Step 6 item 6: confidence falls with distance over the heard range.
        const float range = FMath::Max(1.0f, module->getRangeCm());
        const float distance = FVector::Dist(self->GetActorLocation(), stimulus.StimulusLocation);
        record.confidence = FMath::Clamp(1.0f - distance / range, 0.1f, 1.0f);
        if(UAINPCLibrary::isFriendlyRelation(relation)){
            record.importance = 0.1f;   // an NPC does not flee from its own camp's axe: low importance, never a threat
            record.subject = nullptr;
        }else if(profileRef->hasVision() && !isCurrentlySeen(source)){
            record.subject = nullptr;   // B12 hides the instigator from the decision until another sense confirms it
        }else if(isHostile){
            record.recordTypeTag = T_AI_Memory_Enemy;   // a hear-but-not-see creature locates its subject by sound (3.2)
        }
    }else{
        // Sight: Dusk and Night lower the confidence (PROPOSED lighting factor).
        const UVisionSense* vision = Cast<UVisionSense>(module);
        const UTimeSubsystem* time = UTimeSubsystem::get(this);
        if(vision != nullptr && time != nullptr){
            const E_DayNightPhase phase = time->getCurrentPhase();
            if(phase == E_DayNightPhase::Dusk || phase == E_DayNightPhase::Night){
                record.confidence *= vision->lightingFactor;
            }
        }
        record.recordTypeTag = isHostile ? T_AI_Memory_Enemy.GetTag() : FGameplayTag();
    }
    record.decayRate = profileRef->getMemoryDecay(record.recordTypeTag);
    record.importance *= profileRef->getMemoryImportance(record.recordTypeTag);
    // A seen faction is a fear source (3.4).
    if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(self)){
        if(UGoalComponent* goal = character->getGoal()){
            if(goal->getFearState() != nullptr && record.subject.IsValid()){
                goal->getFearState()->addSource(UAINPCLibrary::getFactionOf(source), GetWorld()->GetTimeSeconds());
            }
        }
    }
    UAIMemoryComponent* memory = getMemory();
    if(memory == nullptr){
        return;
    }
    const bool isFirstRecord = record.subject.IsValid() && !memory->hasRecordOf(source);
    memory->writeRecord(record, relation);   // Step 7 decides target acquired / lost from here
    if(isFirstRecord){
        FS_AIPerceptionMessage message;
        message.npc = self;
        message.target = source;
        message.senseTag = record.senseTag;
        AIMessages::raise(this, T_AI_Perception_Detected, message);
    }
}
