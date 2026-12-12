// Private/AINPCFramework/AIStateTreeTasks.cpp
// No task here writes health or inventory: attacks go through UCombatComponent::requestAttack, abilities through GAS, carries through B07.
#include "AINPCFramework/AIStateTreeTasks.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AbilitySystemComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"

namespace AIStateTreeHelpers{
    ABaseAIController* controllerOf(const ABaseAICharacter* character){
        return character != nullptr ? character->getAIController() : nullptr;
    }

    bool isMoveDone(const ABaseAIController* controller){
        const UPathFollowingComponent* pathFollowing = controller != nullptr ? controller->GetPathFollowingComponent() : nullptr;
        return pathFollowing == nullptr || pathFollowing->GetStatus() == EPathFollowingStatus::Idle;
    }
}


ABaseAICharacter* AIStateTree::resolveCharacter(const FStateTreeExecutionContext& context, ABaseAICharacter* bound){
    if(bound != nullptr){
        return bound;
    }
    UObject* owner = context.GetOwner();
    if(const AAIController* controller = Cast<AAIController>(owner)){
        return Cast<ABaseAICharacter>(controller->GetPawn());
    }
    if(const UActorComponent* component = Cast<UActorComponent>(owner)){
        if(const AAIController* componentOwner = Cast<AAIController>(component->GetOwner())){
            return Cast<ABaseAICharacter>(componentOwner->GetPawn());
        }
    }
    return Cast<ABaseAICharacter>(owner);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Duty, posts, following
// ---------------------------------------------------------------------------------------------------------------------------

EStateTreeRunStatus FS_AITaskRunDuty::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    return EStateTreeRunStatus::Running;   // the duty subtree linked into AI.Duty.Current does the work
}

EStateTreeRunStatus FS_AITaskMoveToPost::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    if(controller == nullptr || character->getGoal() == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    const EPathFollowingRequestResult::Type result = controller->MoveToLocation(character->getGoal()->getBasePost(), data.acceptanceRadiusCm);
    return result == EPathFollowingRequestResult::Failed ? EStateTreeRunStatus::Failed
         : (result == EPathFollowingRequestResult::AlreadyAtGoal ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running);
}

EStateTreeRunStatus FS_AITaskMoveToPost::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character == nullptr || character->getGoal() == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    if(FVector::Dist2D(character->GetActorLocation(), character->getGoal()->getBasePost()) <= data.acceptanceRadiusCm){
        return EStateTreeRunStatus::Succeeded;
    }
    return AIStateTreeHelpers::isMoveDone(AIStateTreeHelpers::controllerOf(character)) ? EStateTreeRunStatus::Failed : EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskFollowPlayer::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    const APlayerState* player = character != nullptr && character->getGoal() != nullptr ? character->getGoal()->getOrderingPlayer() : nullptr;
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(controller == nullptr || pawn == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    if(FVector::Dist(character->GetActorLocation(), pawn->GetActorLocation()) > data.followDistanceCm && AIStateTreeHelpers::isMoveDone(controller)){
        controller->MoveToActor(pawn, data.followDistanceCm * 0.6f);
    }
    return EStateTreeRunStatus::Running;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Threat response
// ---------------------------------------------------------------------------------------------------------------------------

EStateTreeRunStatus FS_AITaskEvaluateThreat::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character == nullptr || character->getGoal() == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    data.response = character->getGoal()->evaluateThreatResponse(data.warning);
    return EStateTreeRunStatus::Succeeded;
}

EStateTreeRunStatus FS_AITaskFlee::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    if(controller == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    FVector threat = data.threatLocation;
    if(threat.IsNearlyZero()){
        const AActor* target = controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
        threat = target != nullptr ? target->GetActorLocation() : character->GetActorLocation() - character->GetActorForwardVector() * 100.0f;
    }
    // Away from the threat; the safety query (EQS) is data in the tree, this is the plain fallback.
    const FVector away = (character->GetActorLocation() - threat).GetSafeNormal2D();
    const float distance = data.hide ? data.distanceCm * 0.5f : data.distanceCm;
    FVector destination = character->GetActorLocation() + away * distance;
    if(const UNavigationSystemV1* navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(character->GetWorld())){
        FNavLocation projected;
        if(navigation->ProjectPointToNavigation(destination, projected, FVector(500.0f, 500.0f, 500.0f))){
            destination = projected.Location;
        }
    }
    data.destination = destination;
    character->setStateTag(data.hide ? T_AI_State_Hiding : T_AI_State_Fleeing, true);
    if(character->getGoal() != nullptr){
        character->getGoal()->pushInterruption(data.hide ? T_AI_State_Hiding : T_AI_State_Fleeing);
    }
    controller->MoveToLocation(destination, 100.0f);
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskFlee::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    if(FVector::Dist2D(character->GetActorLocation(), data.destination) <= 150.0f){
        return EStateTreeRunStatus::Succeeded;
    }
    return AIStateTreeHelpers::isMoveDone(AIStateTreeHelpers::controllerOf(character)) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FS_AITaskFlee::ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character != nullptr && character->getGoal() != nullptr){
        character->getGoal()->popInterruption(data.hide ? T_AI_State_Hiding : T_AI_State_Fleeing);
    }
}

EStateTreeRunStatus FS_AITaskWarnAllies::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character == nullptr || character->getGoal() == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    data.elapsed = 0.0f;
    character->getGoal()->pushInterruption(T_AI_State_Warning);   // AI.State.Warning while the task runs, for animation
    character->getGoal()->broadcastThreatWarning();
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskWarnAllies::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    data.elapsed += deltaTime;
    return data.elapsed >= data.warnSeconds ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Running;
}

void FS_AITaskWarnAllies::ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character != nullptr && character->getGoal() != nullptr){
        character->getGoal()->popInterruption(T_AI_State_Warning);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------
// Combat
// ---------------------------------------------------------------------------------------------------------------------------

namespace AIStateTreeHelpers{
    AActor* currentTarget(const ABaseAICharacter* character, AActor* explicitTarget){
        if(explicitTarget != nullptr){
            return explicitTarget;
        }
        const ABaseAIController* controller = controllerOf(character);
        return controller != nullptr && controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
    }

    // Step 15 item 2: the report is built from the NPC's own eye on the trusted server (Combat's validateAim returns at once for an NPC).
    FGameplayTag requestAttackOn(ABaseAICharacter& character, const AActor& target, const FVector& aimPoint){
        UCombatComponent* combat = character.getCombat();
        if(combat == nullptr){
            return FGameplayTag();
        }
        FVector eye;
        FRotator eyeRotation;
        character.GetActorEyesViewPoint(eye, eyeRotation);
        FS_HitReport report;
        report.aimOrigin = eye;
        report.aimDirection = (aimPoint - eye).GetSafeNormal();
        report.clientTime = character.GetWorld() != nullptr ? character.GetWorld()->GetTimeSeconds() : 0.0;
        return combat->requestAttack(report);
    }
}

EStateTreeRunStatus FS_AITaskAttackTarget::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character == nullptr || AIStateTreeHelpers::currentTarget(character, data.target) == nullptr){
        return EStateTreeRunStatus::Failed;
    }
    if(character->getWeaponSelection() != nullptr){
        character->getWeaponSelection()->selectWeapon();
    }
    character->setFighting(true);   // Step 9: Fighting while a combat task runs
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskAttackTarget::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    AActor* target = AIStateTreeHelpers::currentTarget(character, data.target);
    if(controller == nullptr || target == nullptr || target->IsActorBeingDestroyed()){
        return EStateTreeRunStatus::Succeeded;   // the target is gone
    }
    // The unattended-base rule (3.13): no attack on a base nobody is near.
    if(const UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(character)){
        if(!simulation->mayTarget(character, target)){
            return EStateTreeRunStatus::Failed;
        }
    }
    // A carrying NPC cannot attack (Combat's canAttack refuses CarryActive): it drops to fight (3.9).
    UCarryComponent* carry = character->getCarry();
    if(carry != nullptr && carry->getActiveSlotIndex() != INDEX_NONE){
        AIRescue::dropAlly(*character);
    }
    const float distance = FVector::Dist(character->GetActorLocation(), target->GetActorLocation());
    if(distance > data.attackRangeCm){
        if(AIStateTreeHelpers::isMoveDone(controller)){
            controller->MoveToActor(target, data.attackRangeCm * 0.8f);
        }
        return EStateTreeRunStatus::Running;
    }
    controller->StopMovement();
    controller->SetFocus(target);
    AIStateTreeHelpers::requestAttackOn(*character, *target, target->GetActorLocation());   // a refusal (rate, carry) just waits for the next tick
    return EStateTreeRunStatus::Running;
}

void FS_AITaskAttackTarget::ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character != nullptr){
        character->setFighting(false);
        if(ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character)){
            controller->ClearFocus(EAIFocusPriority::Gameplay);
        }
    }
}

EStateTreeRunStatus FS_AITaskReachTarget::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    data.unreachableSeconds = 0.0f;
    data.reportedLost = false;
    data.breachTarget = nullptr;
    data.requeryCountdown = 0.0f;   // the first tick queries at once
    data.lastPathComplete = false;
    data.hasPartialEnd = false;
    return AIStateTree::resolveCharacter(context, data.character) != nullptr ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FS_AITaskReachTarget::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    AActor* target = AIStateTreeHelpers::currentTarget(character, nullptr);
    UWorld* world = character != nullptr ? character->GetWorld() : nullptr;
    if(controller == nullptr || target == nullptr || world == nullptr){
        return EStateTreeRunStatus::Succeeded;
    }
    if(FVector::Dist(character->GetActorLocation(), target->GetActorLocation()) <= data.acceptanceRadiusCm){
        return EStateTreeRunStatus::Succeeded;
    }
    // FIX-8 (OPT-AI-002): the synchronous path query and the breach trace run at a data interval, or when the target moved far enough,
    // never every frame (B12 3.2). Between queries the last answer is reused. unreachableSeconds still grows on every tick, so the give-up
    // and lost timings do not change.
    const UAINPCSettings* aiSettings = UAINPCSettings::get();
    data.requeryCountdown -= deltaTime;
    const bool shouldQuery = data.requeryCountdown <= 0.0f
        || FVector::DistSquared(target->GetActorLocation(), data.lastQueryTargetLocation) > FMath::Square(aiSettings->pathRequeryDistanceCm);
    if(shouldQuery){
        data.requeryCountdown = aiSettings->pathRequeryIntervalSeconds;
        data.lastQueryTargetLocation = target->GetActorLocation();
        UNavigationPath* path = UNavigationSystemV1::FindPathToLocationSynchronously(world, character->GetActorLocation(), target->GetActorLocation(), character);
        data.lastPathComplete = path != nullptr && path->IsValid() && !path->IsPartial();
        data.hasPartialEnd = !data.lastPathComplete && path != nullptr && path->PathPoints.Num() > 0;
        data.lastPartialEnd = data.hasPartialEnd ? path->PathPoints.Last() : FVector::ZeroVector;
    }
    // 1. A complete path: move.
    if(data.lastPathComplete){
        data.unreachableSeconds = 0.0f;
        if(AIStateTreeHelpers::isMoveDone(controller)){
            controller->MoveToActor(target, data.acceptanceRadiusCm * 0.8f);
        }
        return EStateTreeRunStatus::Running;
    }
    // 2. Partial (or none): the closest reachable point.
    data.unreachableSeconds += deltaTime;
    if(data.hasPartialEnd && AIStateTreeHelpers::isMoveDone(controller)){
        controller->MoveToLocation(data.lastPartialEnd, 50.0f);
    }
    // 3. A ranged attack from there waits for NPC ranged attacks (problem 19).
    // 4. Breach: the nearest player-base piece between the NPC and the target, for a profile with CanBreach. Inside the same throttle.
    const UDA_NPCProfile* profile = character->getProfile();
    if(shouldQuery && profile != nullptr && profile->hasCapability(T_AI_Capability_CanBreach) && AIStateTreeHelpers::isMoveDone(controller)){
        FHitResult hit;
        FCollisionQueryParams params(SCENE_QUERY_STAT(AIBreach), false, character);
        if(world->LineTraceSingleByChannel(hit, character->GetActorLocation(), target->GetActorLocation(), ECC_Visibility, params)
            && UAINPCLibrary::isPlayerBasePiece(hit.GetActor())){
            const UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(character);
            if(simulation == nullptr || simulation->mayTarget(character, hit.GetActor())){
                data.breachTarget = hit.GetActor();
                if(FVector::Dist(character->GetActorLocation(), hit.ImpactPoint) <= 200.0f){
                    AIStateTreeHelpers::requestAttackOn(*character, *hit.GetActor(), hit.ImpactPoint);   // Combat routes it to B01 (3.18)
                }else{
                    controller->MoveToLocation(hit.ImpactPoint, 150.0f);
                }
                data.unreachableSeconds = 0.0f;
                return EStateTreeRunStatus::Running;
            }
        }
    }
    // 6. A zone resident unreachable for long is reported lost.
    if(!data.reportedLost && data.unreachableSeconds >= UAINPCSettings::get()->unreachableResidentLostSeconds && !character->getZoneId().IsNone()){
        if(UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(character)){
            zones->markResidentLost(character->getNpcId());
        }
        data.reportedLost = true;
    }
    // 5. Give up and return to the post.
    if(data.unreachableSeconds >= UAINPCSettings::get()->unreachableGiveUpSeconds){
        if(controller->getMemory() != nullptr){
            controller->getMemory()->giveUpTarget();
        }
        AI_LOG(Log, character, "AI %s gave up an unreachable target", *character->getNpcId().ToString());
        return EStateTreeRunStatus::Failed;
    }
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskActivateAbility::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    UAbilitySystemComponent* asc = character != nullptr ? character->GetAbilitySystemComponent() : nullptr;
    if(asc == nullptr || !data.abilityTag.IsValid()){
        return EStateTreeRunStatus::Failed;
    }
    // A carrying NPC cannot start a dodge or a block: grantNpcLoadout's carry cancel refuses it (R04-R08-IG31).
    return asc->TryActivateAbilitiesByTag(FGameplayTagContainer(data.abilityTag)) ? EStateTreeRunStatus::Succeeded : EStateTreeRunStatus::Failed;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Rescue (3.9)
// ---------------------------------------------------------------------------------------------------------------------------

FGameplayTag AIRescue::beginCarryAlly(ABaseAICharacter& rescuer, ABaseAICharacter& woundedAlly){
    const UDA_NPCProfile* profile = rescuer.getProfile();
    if(profile == nullptr || !profile->hasCapability(T_AI_Capability_CanCarryWounded)){
        return T_AI_FailReason_NotCarried.GetTag();
    }
    UCarryComponent* carry = rescuer.getCarry();
    if(carry == nullptr){
        return T_AI_FailReason_NotCarried.GetTag();
    }
    const FS_CarryBeginResult result = carry->beginCarryActor(&woundedAlly);   // the rescuer inherits the player's carry consequences exactly
    if(result.succeeded()){
        AI_LOG(Log, &rescuer, "AI %s carries wounded ally %s", *rescuer.getNpcId().ToString(), *woundedAlly.getNpcId().ToString());
    }
    return result.failReason;
}

void AIRescue::dropAlly(ABaseAICharacter& rescuer){
    UCarryComponent* carry = rescuer.getCarry();
    if(carry == nullptr){
        return;
    }
    const int32 slot = carry->getActiveSlotIndex();
    if(slot != INDEX_NONE){
        carry->endCarry(slot, E_EndCarryReason::Dropped);
    }
}

EStateTreeRunStatus FS_AITaskRescueAlly::EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    const UDA_NPCProfile* profile = character != nullptr ? character->getProfile() : nullptr;
    if(controller == nullptr || data.woundedAlly == nullptr || profile == nullptr || !profile->hasCapability(T_AI_Capability_CanCarryWounded)){
        return EStateTreeRunStatus::Failed;
    }
    data.isCarrying = false;
    controller->MoveToActor(data.woundedAlly, data.pickUpRangeCm * 0.5f);   // BeginRescue
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FS_AITaskRescueAlly::Tick(FStateTreeExecutionContext& context, const float deltaTime) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    ABaseAIController* controller = AIStateTreeHelpers::controllerOf(character);
    ABaseAICharacter* ally = data.woundedAlly;
    if(controller == nullptr || ally == nullptr || ally->isDeadNow()){
        return EStateTreeRunStatus::Failed;
    }
    if(!data.isCarrying){
        if(FVector::Dist(character->GetActorLocation(), ally->GetActorLocation()) > data.pickUpRangeCm){
            if(AIStateTreeHelpers::isMoveDone(controller)){
                controller->MoveToActor(ally, data.pickUpRangeCm * 0.5f);
            }
            return EStateTreeRunStatus::Running;
        }
        if(AIRescue::beginCarryAlly(*character, *ally).IsValid()){
            return EStateTreeRunStatus::Failed;
        }
        data.isCarrying = true;
        if(character->getGoal() != nullptr){
            controller->MoveToLocation(character->getGoal()->getBasePost(), 150.0f);   // to safety
        }
        return EStateTreeRunStatus::Running;
    }
    if(AIStateTreeHelpers::isMoveDone(controller)){
        AIRescue::dropAlly(*character);
        data.isCarrying = false;
        return EStateTreeRunStatus::Succeeded;
    }
    return EStateTreeRunStatus::Running;
}

void FS_AITaskRescueAlly::ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const{
    FInstanceDataType& data = context.GetInstanceData(*this);
    ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    if(character != nullptr && data.isCarrying){
        AIRescue::dropAlly(*character);   // interrupted (a fight, a flee): put the ally down
        data.isCarrying = false;
    }
}
