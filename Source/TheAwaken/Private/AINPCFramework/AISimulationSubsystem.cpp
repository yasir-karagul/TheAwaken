// Private/AINPCFramework/AISimulationSubsystem.cpp
#include "AINPCFramework/AISimulationSubsystem.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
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
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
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

void UAISimulationSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // FIX-10: the tier comes from the one relevance owner. This subsystem applies the AI row when it changes.
    relevance = Cast<URelevanceSubsystem>(collection.InitializeDependency(URelevanceSubsystem::StaticClass()));
    if(URelevanceSubsystem* owner = relevance.Get()){
        relevanceHandle = owner->onTierChanged.AddUObject(this, &UAISimulationSubsystem::onRelevanceTierChanged);
    }
}

void UAISimulationSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    registerListeners(inWorld);
    // FIX-10: the tier pass is URelevanceSubsystem's timer; this one runs only the unattended-base rule.
    inWorld.GetTimerManager().SetTimer(tierTimer, this, &UAISimulationSubsystem::updateUnattendedRules, UAINPCSettings::get()->tierUpdateIntervalSeconds, true);
}

void UAISimulationSubsystem::Deinitialize(){
    unregisterListeners();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(tierTimer);
    }
    if(URelevanceSubsystem* owner = relevance.Get()){
        owner->onTierChanged.Remove(relevanceHandle);
        for(const TPair<TWeakObjectPtr<ABaseAICharacter>, E_SimulationTier>& pair : tiers){
            owner->unregisterActor(pair.Key.Get());
        }
    }
    relevanceHandle.Reset();
    relevance.Reset();
    tiers.Reset();
    Super::Deinitialize();
}

void UAISimulationSubsystem::registerListeners(UWorld& world){
    UGameplayMessageSubsystem* router = AIMessages::findRouter(&world);
    if(router == nullptr){
        return;
    }
    listenerRouter = router;
    // Every lambda holds a weak pointer, never a raw this: a listener that outlives this subsystem does nothing (SIM-AI-001).
    const TWeakObjectPtr<UAISimulationSubsystem> weakThis(this);
    skipStartedHandle = router->RegisterListener<FS_TimeSkipStartedMessage>(T_Time_SkipStarted, [weakThis](FGameplayTag, const FS_TimeSkipStartedMessage&){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        self->beginSleepFreeze();
    });
    skipEndedHandle = router->RegisterListener<FS_TimeSkipEndedMessage>(T_Time_SkipEnded, [weakThis](FGameplayTag, const FS_TimeSkipEndedMessage&){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        self->endSleepFreeze();
        for(ABaseAICharacter* character : self->getRegistered()){
            if(character->getWounded() != nullptr){
                character->getWounded()->checkEssentialRecovery();   // the hour counts across sleep skips (S5-F27)
            }
        }
    });
    hourHandle = router->RegisterListener<FS_TimeHourChangedMessage>(T_Time_HourChanged, [weakThis](FGameplayTag, const FS_TimeHourChangedMessage&){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        for(ABaseAICharacter* character : self->getRegistered()){
            if(character->getWounded() != nullptr){
                character->getWounded()->checkEssentialRecovery();
            }
        }
    });
    phaseHandle = router->RegisterListener<FS_TimePhaseChangedMessage>(T_Time_PhaseChanged, [weakThis](FGameplayTag, const FS_TimePhaseChangedMessage& message){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        // A boss's EnvironmentTag trigger may name a Time.Phase.* tag.
        const FGameplayTag phaseTags[] = {T_Time_Phase_Dawn.GetTag(), T_Time_Phase_Day.GetTag(), T_Time_Phase_Dusk.GetTag(), T_Time_Phase_Night.GetTag()};
        const FGameplayTag phaseTag = phaseTags[FMath::Clamp(static_cast<int32>(message.newPhase), 0, 3)];
        for(ABaseAICharacter* character : self->getRegistered()){
            if(UBossPhaseComponent* boss = character->getBossPhases()){
                boss->notifyTrigger(phaseTag);
            }
        }
    });
    difficultyHandle = router->RegisterListener<FS_DifficultyChanged>(T_Difficulty_Changed, [weakThis](FGameplayTag, const FS_DifficultyChanged&){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        self->rescaleEnemiesForDifficulty();
    });
    auto onPiece = [weakThis](FGameplayTag channel, const FS_BuildPieceMessage& message){
        UAISimulationSubsystem* self = weakThis.Get();
        if(self == nullptr){
            return;
        }
        self->queuePieceChange(channel, message);   // FIX-8 (OPT-AI-004): handled once per frame in flushPieceChanges
    };
    piecePlacedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Placed, onPiece);
    pieceCollapsedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Collapsed, onPiece);
    pieceDestroyedHandle = router->RegisterListener<FS_BuildPieceMessage>(T_Building_Piece_Destroyed, onPiece);   // the demolition broadcast (problem 38)
}

void UAISimulationSubsystem::unregisterListeners(){
    UGameplayMessageSubsystem* router = listenerRouter.Get();   // not the world lookup: it is null while the world tears down
    for(FGameplayMessageListenerHandle* handle : {&skipStartedHandle, &skipEndedHandle, &hourHandle, &phaseHandle, &difficultyHandle, &piecePlacedHandle, &pieceCollapsedHandle, &pieceDestroyedHandle}){
        if(router != nullptr && handle->IsValid()){
            router->UnregisterListener(*handle);
        }
        *handle = FGameplayMessageListenerHandle();
    }
    listenerRouter.Reset();
}

// ---------- registration ----------

void UAISimulationSubsystem::registerAI(ABaseAICharacter* character){
    if(character == nullptr || tiers.Contains(character)){
        return;
    }
    // FIX-3 (OPT-AI-001): the tier is chosen and APPLIED at registration. Before, an AI created near a player stayed at the engine's 100 Hz
    // (and every-frame ticks) until it changed tier once, because the settings were only applied on a change.
    // FIX-10: URelevanceSubsystem picks it (the same UAINPCSettings rows); the AI row is applied here.
    URelevanceSubsystem* owner = relevance.Get();
    const E_SimulationTier tier = owner != nullptr ? owner->registerActor(character, E_RelevanceKind::AI) : E_SimulationTier::Near;
    tiers.Add(character, tier);
    applyTier(*character, tier);
    if(sleepFreezeActive && character->isHostileToPlayersNow()){
        if(ABaseAIController* controller = character->getAIController()){
            controller->addHold(T_AI_State_Frozen_SleepSkip);
        }
    }
}

void UAISimulationSubsystem::unregisterAI(ABaseAICharacter* character){
    tiers.Remove(character);
    if(URelevanceSubsystem* owner = relevance.Get()){
        owner->unregisterActor(character);   // a dead or streamed-out AI leaves the relevance table too (SIM-AI-003: no tier wakes it again)
    }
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

void UAISimulationSubsystem::setPlayerLocationsOverrideForTest(const TArray<FVector>& locations){
    playerLocationsOverride = locations;
    hasPlayerLocationsOverride = true;
    if(URelevanceSubsystem* owner = relevance.Get()){
        owner->setPlayerLocationsOverrideForTest(locations);
    }
}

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

void UAISimulationSubsystem::updateTiers(){
    if(URelevanceSubsystem* owner = relevance.Get()){
        owner->updateTiers();   // raises onTierChanged for every AI whose tier changed (onRelevanceTierChanged applies it)
    }
    updateUnattendedRules();
}

void UAISimulationSubsystem::updateUnattendedRules(){
    for(auto iterator = tiers.CreateIterator(); iterator; ++iterator){
        ABaseAICharacter* character = iterator->Key.Get();
        if(character == nullptr){
            iterator.RemoveCurrent();
            continue;
        }
        if(character->isHostileToPlayersNow()){
            applyUnattendedRule(*character);
        }
    }
}

void UAISimulationSubsystem::onRelevanceTierChanged(AActor* actor, E_SimulationTier previous, E_SimulationTier tier){
    ABaseAICharacter* character = Cast<ABaseAICharacter>(actor);
    E_SimulationTier* applied = character != nullptr ? tiers.Find(character) : nullptr;
    if(applied == nullptr || *applied == tier){
        return;
    }
    *applied = tier;
    applyTier(*character, tier);
    onSimulationTierChanged.Broadcast(tier);
    if(tier == E_SimulationTier::Dormant || previous == E_SimulationTier::Dormant){
        AI_LOG(Log, this, "AI %s tier %s -> %s", *character->getNpcId().ToString(), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(tier));
    }else{
        AI_LOG(Verbose, this, "AI %s tier %s", *character->getNpcId().ToString(), *UEnum::GetValueAsString(tier));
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
        controller->SetActorTickInterval(settings.actorTickInterval);   // D6
    }
    character.SetNetUpdateFrequency(FMath::Max(1.0f, settings.netUpdateFrequency));
    character.SetMinNetUpdateFrequency(FMath::Min(2.0f, FMath::Max(1.0f, settings.netUpdateFrequency)));   // FIX-3: never above the rate
    // D6 (FIX-10, OPT-AI-005): a far or dormant AI no longer keeps every tick. Movement and pose are throttled or off per tier.
    character.SetActorTickInterval(settings.actorTickInterval);
    if(UCharacterMovementComponent* movement = character.GetCharacterMovement()){
        movement->SetComponentTickEnabled(settings.movementTickEnabled);
        movement->SetComponentTickInterval(settings.movementTickInterval);
    }
    URelevanceSubsystem::applyPoseRow(character.GetMesh(), settings);   // the same pose columns every character uses
    // Footsteps (FIX-21): the footstep gate reads the row through URelevanceSubsystem::areFootstepsAllowed, nothing to set here.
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
    // FIX-8 (OPT-AI-003): Building's records answer this, not a 50 m physics overlap of every primitive (a raid ran one per attacker per
    // frame over the whole base). The answer is cached per post for baseTargetCacheSeconds and cleared when a piece changes.
    const FVector post = goal->getBasePost();
    const FIntVector key(FMath::RoundToInt(post.X / 100.0), FMath::RoundToInt(post.Y / 100.0), FMath::RoundToInt(post.Z / 100.0));
    const double now = world->GetTimeSeconds();
    const UAINPCSettings* settings = UAINPCSettings::get();
    bool isBase = false;
    const FBaseTargetCacheEntry* cached = baseTargetCache.Find(key);
    if(cached != nullptr && now - cached->time <= settings->baseTargetCacheSeconds){
        isBase = cached->isBase;
    }else{
        const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
        isBase = building != nullptr && building->hasPlayerBasePieceWithin(post, settings->baseAttendedDistanceCm);
        FBaseTargetCacheEntry& entry = baseTargetCache.FindOrAdd(key);
        entry.time = now;
        entry.isBase = isBase;
    }
    if(isBase){
        outBaseLocation = post;
    }
    return isBase;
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

void UAISimulationSubsystem::queuePieceChange(FGameplayTag channel, const FS_BuildPieceMessage& message){
    FPendingPieceChange change;
    change.location = message.location;
    change.isRemoval = channel != T_Building_Piece_Placed;
    if(change.isRemoval){
        change.definitionTag = FGameplayTag::RequestGameplayTag(FName(*FString::Printf(TEXT("Building.Piece.%s"), *message.definitionId.ToString())), false);
    }
    pendingPieceChanges.Add(change);
    baseTargetCache.Reset();   // OPT-AI-003: a base gained or lost a piece
    if(!pieceFlushQueued){
        if(UWorld* world = GetWorld()){
            pieceFlushQueued = true;
            world->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this](){
                flushPieceChanges();
            }));
        }
    }
}

void UAISimulationSubsystem::flushPieceChanges(){
    pieceFlushQueued = false;
    if(pendingPieceChanges.IsEmpty()){
        return;
    }
    const TArray<FPendingPieceChange> changes = MoveTemp(pendingPieceChanges);
    pendingPieceChanges.Reset();
    // FIX-8 (OPT-AI-004): one re-plan per AI per frame, however many pieces fell near it (a 100-piece collapse beside 20 attackers used to ask
    // for up to 2,000 path queries in one frame). Dead NPCs are not registered (SIM-AI-003), so they ask for nothing.
    const float radiusSquared = FMath::Square(UAINPCSettings::get()->replanRadiusCm);
    FGameplayTagContainer removedTags;
    for(const FPendingPieceChange& change : changes){
        if(change.isRemoval && change.definitionTag.IsValid()){
            removedTags.AddTag(change.definitionTag);
        }
    }
    const bool anyRemoval = changes.ContainsByPredicate([](const FPendingPieceChange& change){
        return change.isRemoval;
    });
    for(ABaseAICharacter* character : getRegistered()){
        const FVector here = character->GetActorLocation();
        const bool isNear = changes.ContainsByPredicate([&here, radiusSquared](const FPendingPieceChange& change){
            return FVector::DistSquared(here, change.location) <= radiusSquared;
        });
        if(isNear){
            if(ABaseAIController* controller = character->getAIController()){
                controller->replanPath();
            }
        }
        if(anyRemoval){
            if(UBossPhaseComponent* boss = character->getBossPhases()){
                boss->onStructureRemoved(removedTags);   // once per frame with every removed piece kind of that frame
            }
        }
    }
}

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
