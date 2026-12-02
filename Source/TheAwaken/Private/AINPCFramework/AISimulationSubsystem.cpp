// Private/AINPCFramework/AISimulationSubsystem.cpp
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/PerceptionComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "DifficultyFramework/02Tags/T_DifficultyFramework.h"
#include "StatsFramework/StatsLibrary.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

bool UAISimulationSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(outer);
}

UAISimulationSubsystem* UAISimulationSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UAISimulationSubsystem>() : nullptr;
}

void UAISimulationSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    registerListeners(inWorld);
    inWorld.GetTimerManager().SetTimer(tierTimer, this, &UAISimulationSubsystem::updateTiers, UAINPCSettings::get()->tierUpdateIntervalSeconds, true);
}

void UAISimulationSubsystem::Deinitialize(){
    unregisterListeners();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(tierTimer);
    }
    tiers.Reset();
    Super::Deinitialize();
}

void UAISimulationSubsystem::registerListeners(UWorld& world){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(&world);
    if(router == nullptr){
        return;
    }
    skipStartedHandle = router->RegisterListener<FS_TimeSkipStartedMessage>(T_Time_SkipStarted, [this](FGameplayTag, const FS_TimeSkipStartedMessage&){
        beginSleepFreeze();
    });
    skipEndedHandle = router->RegisterListener<FS_TimeSkipEndedMessage>(T_Time_SkipEnded, [this](FGameplayTag, const FS_TimeSkipEndedMessage&){
        endSleepFreeze();
        for(ABaseAICharacter* character : getRegistered()){
            if(character->getWounded() != nullptr){
                character->getWounded()->checkEssentialRecovery();   // the hour counts across sleep skips (S5-F27)
            }
        }
    });
    hourHandle = router->RegisterListener<FS_TimeHourChangedMessage>(T_Time_HourChanged, [this](FGameplayTag, const FS_TimeHourChangedMessage&){
        for(ABaseAICharacter* character : getRegistered()){
            if(character->getWounded() != nullptr){
                character->getWounded()->checkEssentialRecovery();
            }
        }
    });
    phaseHandle = router->RegisterListener<FS_TimePhaseChangedMessage>(T_Time_PhaseChanged, [this](FGameplayTag, const FS_TimePhaseChangedMessage& message){
        // A boss's EnvironmentTag trigger may name a Time.Phase.* tag.
        const FGameplayTag phaseTags[] = {T_Time_Phase_Dawn.GetTag(), T_Time_Phase_Day.GetTag(), T_Time_Phase_Dusk.GetTag(), T_Time_Phase_Night.GetTag()};
        const FGameplayTag phaseTag = phaseTags[FMath::Clamp(static_cast<int32>(message.newPhase), 0, 3)];
        for(ABaseAICharacter* character : getRegistered()){
            if(UBossPhaseComponent* boss = character->getBossPhases()){
                boss->notifyTrigger(phaseTag);
            }
        }
    });
    difficultyHandle = router->RegisterListener<FS_DifficultyChanged>(T_Difficulty_Changed, [this](FGameplayTag, const FS_DifficultyChanged&){
        rescaleEnemiesForDifficulty();
    });
    auto onPiece = [this](FGameplayTag channel, const FS_BuildPieceMessage& message){
        replanNear(message.location, nullptr);
        if(channel != T_Building_Piece_Placed){
            FGameplayTagContainer pieceTags;
            const FGameplayTag definitionTag = FGameplayTag::RequestGameplayTag(FName(*FString::Printf(TEXT("Building.Piece.%s"), *message.definitionId.ToString())), false);
            if(definitionTag.IsValid()){
                pieceTags.AddTag(definitionTag);
            }
            for(ABaseAICharacter* character : getRegistered()){
                if(UBossPhaseComponent* boss = character->getBossPhases()){
                    boss->onStructureRemoved(pieceTags);
                }
            }
        }
    };
    piecePlacedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Placed, onPiece);
    pieceCollapsedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Collapsed, onPiece);
    pieceDestroyedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Destroyed, onPiece);   // the demolition broadcast (problem 38)
}

void UAISimulationSubsystem::unregisterListeners(){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(this);
    for(FGameplayMessageListenerHandle* handle : {&skipStartedHandle, &skipEndedHandle, &hourHandle, &phaseHandle, &difficultyHandle, &piecePlacedHandle, &pieceCollapsedHandle, &pieceDestroyedHandle}){
        if(router != nullptr && handle->IsValid()){
            router->UnregisterListener(*handle);
        }
        *handle = FGameplayMessageListenerHandle();
    }
}

// ---------- registration ----------

void UAISimulationSubsystem::registerAI(ABaseAICharacter* character){
    if(character == nullptr || tiers.Contains(character)){
        return;
    }
    tiers.Add(character, E_SimulationTier::Near);
    if(sleepFreezeActive && character->isHostileToPlayersNow()){
        if(ABaseAIController* controller = character->getAIController()){
            controller->addHold(T_AI_State_Frozen_SleepSkip);
        }
    }
}

void UAISimulationSubsystem::unregisterAI(ABaseAICharacter* character){
    tiers.Remove(character);
}

TArray<ABaseAICharacter*> UAISimulationSubsystem::getRegistered() const{
    TArray<ABaseAICharacter*> result;
    for(const TPair<TWeakObjectPtr<ABaseAICharacter>, E_SimulationTier>& pair : tiers){
        if(ABaseAICharacter* character = pair.Key.Get()){
            result.Add(character);
        }
    }
    return result;
}

E_SimulationTier UAISimulationSubsystem::getTier(const ABaseAICharacter* character) const{
    const E_SimulationTier* found = tiers.Find(const_cast<ABaseAICharacter*>(character));
    return found != nullptr ? *found : E_SimulationTier::Dormant;
}

// ---------- tiers (3.13) ----------

TArray<FVector> UAISimulationSubsystem::getPlayerLocations() const{
    if(hasPlayerLocationsOverride){
        return playerLocationsOverride;
    }
    TArray<FVector> result;
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(gameState == nullptr){
        return result;
    }
    for(const TObjectPtr<APlayerState>& player : gameState->PlayerArray){
        const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
        if(pawn != nullptr){
            result.Add(pawn->GetActorLocation());
        }
    }
    return result;
}

float UAISimulationSubsystem::distanceToNearestPlayer(const FVector& location, const TArray<FVector>& players) const{
    float best = TNumericLimits<float>::Max();
    for(const FVector& player : players){
        best = FMath::Min(best, static_cast<float>(FVector::Dist(location, player)));
    }
    return best;
}

void UAISimulationSubsystem::updateTiers(){
    const TArray<FVector> players = getPlayerLocations();
    const UAINPCSettings* settings = UAINPCSettings::get();
    for(auto iterator = tiers.CreateIterator(); iterator; ++iterator){
        ABaseAICharacter* character = iterator->Key.Get();
        if(character == nullptr){
            iterator.RemoveCurrent();
            continue;
        }
        const bool isHostile = character->isHostileToPlayersNow();
        const E_SimulationTier tier = settings->pickTier(distanceToNearestPlayer(character->GetActorLocation(), players), isHostile);
        if(tier != iterator->Value){
            const E_SimulationTier previous = iterator->Value;
            iterator->Value = tier;
            applyTier(*character, tier);
            onSimulationTierChanged.Broadcast(tier);
            if(tier == E_SimulationTier::Dormant || previous == E_SimulationTier::Dormant){
                AI_LOG(Log, this, "AI %s tier %s -> %s", *character->getNpcId().ToString(), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(tier));
            }else{
                AI_LOG(Verbose, this, "AI %s tier %s", *character->getNpcId().ToString(), *UEnum::GetValueAsString(tier));
            }
        }
        if(isHostile){
            applyUnattendedRule(*character);
        }
    }
}

void UAISimulationSubsystem::applyTier(ABaseAICharacter& character, E_SimulationTier tier){
    const FS_TierSettings& settings = UAINPCSettings::get()->getTierSettings(tier, character.isHostileToPlayersNow());
    ABaseAIController* controller = character.getAIController();
    if(controller != nullptr){
        if(UPerceptionComponent* perception = controller->getAwakenPerception()){
            perception->setPerceptionEnabled(settings.perceptionEnabled);
        }
        if(!settings.perceptionEnabled && controller->getMemory() != nullptr){
            controller->getMemory()->clearAwareness();   // a tier that does not perceive leaves the awareness registry (3.22)
        }
        controller->setTreeTickInterval(settings.stateTreeTickInterval);
        if(controller->getMemory() != nullptr){
            controller->getMemory()->setUpdateInterval(FMath::Max(UAINPCSettings::get()->memoryUpdateIntervalSeconds, settings.stateTreeTickInterval));
        }
        if(!settings.movementAllowed){
            controller->StopMovement();
        }
    }
    character.SetNetUpdateFrequency(FMath::Max(1.0f, settings.netUpdateFrequency));
}

// ---------- the unattended-base rule (3.13) ----------

bool UAISimulationSubsystem::isBaseAttendedAt(const FVector& location) const{
    const float attendedSquared = FMath::Square(UAINPCSettings::get()->baseAttendedDistanceCm);
    for(const FVector& player : getPlayerLocations()){
        if(FVector::DistSquared(player, location) <= attendedSquared){
            return true;   // inclusive
        }
    }
    return false;
}

bool UAISimulationSubsystem::isBaseTarget(const AActor* target, FVector& outBaseLocation) const{
    if(target == nullptr){
        return false;
    }
    if(UAINPCLibrary::isPlayerBasePiece(target)){
        outBaseLocation = target->GetActorLocation();
        return true;
    }
    // A friendly NPC whose basePost lies within baseAttendedDistanceCm of a PlayerBase piece.
    const ABaseAICharacter* npc = Cast<ABaseAICharacter>(target);
    const UGoalComponent* goal = npc != nullptr ? npc->getGoal() : nullptr;
    UWorld* world = GetWorld();
    if(goal == nullptr || world == nullptr || !npc->isFriendlyToPlayersNow()){
        return false;
    }
    TArray<FOverlapResult> overlaps;
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    world->OverlapMultiByObjectType(overlaps, goal->getBasePost(), FQuat::Identity, objects, FCollisionShape::MakeSphere(UAINPCSettings::get()->baseAttendedDistanceCm));
    for(const FOverlapResult& overlap : overlaps){
        if(UAINPCLibrary::isPlayerBasePiece(overlap.GetActor())){
            outBaseLocation = goal->getBasePost();
            return true;
        }
    }
    return false;
}

bool UAISimulationSubsystem::mayTarget(const ABaseAICharacter* hostile, const AActor* target) const{
    if(hostile == nullptr || !hostile->isHostileToPlayersNow()){
        return true;
    }
    FVector baseLocation;
    return !isBaseTarget(target, baseLocation) || isBaseAttendedAt(baseLocation);
}

void UAISimulationSubsystem::applyUnattendedRule(ABaseAICharacter& character){
    ABaseAIController* controller = character.getAIController();
    const AActor* target = controller != nullptr && controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
    if(controller == nullptr){
        return;
    }
    FVector baseLocation;
    const bool shouldFreeze = target != nullptr && isBaseTarget(target, baseLocation) && !isBaseAttendedAt(baseLocation);
    // A state checked each update, not an event: a hostile that wanders into an empty base is caught too.
    if(shouldFreeze && !controller->hasHold(T_AI_State_Frozen_Unattended)){
        controller->addHold(T_AI_State_Frozen_Unattended);
    }else if(!shouldFreeze && controller->hasHold(T_AI_State_Frozen_Unattended)){
        controller->removeHold(T_AI_State_Frozen_Unattended);
    }
}

// ---------- the sleep freeze (A87 item 26, D10) ----------

void UAISimulationSubsystem::beginSleepFreeze(){
    sleepFreezeActive = true;
    for(ABaseAICharacter* character : getRegistered()){
        if(character->isHostileToPlayersNow()){   // friendly NPCs are not frozen
            if(ABaseAIController* controller = character->getAIController()){
                controller->addHold(T_AI_State_Frozen_SleepSkip);
            }
        }
    }
}

void UAISimulationSubsystem::endSleepFreeze(){
    sleepFreezeActive = false;
    for(ABaseAICharacter* character : getRegistered()){
        if(ABaseAIController* controller = character->getAIController()){
            controller->removeHold(T_AI_State_Frozen_SleepSkip);
        }
    }
}

// ---------- difficulty (3.20, Step 22) ----------

void UAISimulationSubsystem::rescaleEnemiesForDifficulty(){
    const float multiplier = UDifficultySubsystem::getEnemyHealthMultiplier(this);
    for(ABaseAICharacter* character : getRegistered()){
        if(character->isDeadNow() || !character->isHostileToPlayersNow()){
            continue;   // a friendly NPC's health never changes with difficulty
        }
        const float applied = FMath::Max(KINDA_SMALL_NUMBER, character->getAppliedHealthMultiplier());
        const float ratio = multiplier / applied;
        if(FMath::IsNearlyEqual(ratio, 1.0f)){
            continue;
        }
        UStatsLibrary::rescaleNpcHealth(character, ratio);   // R08 edit: only Stats writes health; the percentage is kept
        character->setAppliedHealthMultiplier(multiplier);
        AI_LOG(Log, this, "AI %s health rescaled x%.2f (difficulty)", *character->getNpcId().ToString(), ratio);
    }
}

// ---------- navigation (Step 17) ----------

void UAISimulationSubsystem::replanNear(const FVector& location, const AActor* removedPiece){
    const float radiusSquared = FMath::Square(UAINPCSettings::get()->replanRadiusCm);
    for(ABaseAICharacter* character : getRegistered()){
        if(FVector::DistSquared(character->GetActorLocation(), location) > radiusSquared){
            continue;
        }
        if(ABaseAIController* controller = character->getAIController()){
            controller->replanPath();
        }
    }
}
