#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CraftingFramework/UBFL_Crafting.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "AbilityActionFramework/TimedEffectLibrary.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "SaveFramework/SavePoint.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"

void UCheckpointSubsystem::registerCombatListeners(){
    UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_Client || !UGameplayMessageSubsystem::HasInstance(world)){
        return;   // death detection runs on the server only (§11)
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(world);
    hpDepletedHandle = messages.RegisterListener(T_Combat_HPDepleted, this, &UCheckpointSubsystem::onHPDepleted);
    deathHandle = messages.RegisterListener(T_Combat_Death, this, &UCheckpointSubsystem::onCombatDeath);   // Section 6
}

void UCheckpointSubsystem::unregisterCombatListeners(){
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(world);
    messages.UnregisterListener(hpDepletedHandle);
    messages.UnregisterListener(deathHandle);
}

bool UCheckpointSubsystem::shouldUseDowned(const APlayerState* player) const{
    if(testForceCoopWithOthers.IsSet()){
        return testForceCoopWithOthers.GetValue();
    }
    const UGameInstance* gameInstance = GetWorld() != nullptr ? GetWorld()->GetGameInstance() : nullptr;
    const USessionSubsystem* session = gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    // CD3: single-player is a game played offline. A hosted session is co-op even with one player (S2-F05).
    if(session == nullptr || !session->isCoopSession()){
        return false;
    }
    // CD4: a lone connected player (nobody else connected, nobody away inside the hold) skips Downed.
    const AGameStateBase* gameState = GetWorld()->GetGameState();
    if(gameState != nullptr){
        for(const APlayerState* other : gameState->PlayerArray){
            if(other != nullptr && other != player){
                return true;
            }
        }
    }
    for(const FS_PlayerSlot& slot : session->getConnectedPlayers()){
        if(slot.state == E_SlotState::Away){
            return true;
        }
    }
    return false;
}

void UCheckpointSubsystem::onHPDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message){
    APawn* pawn = Cast<APawn>(message.victim);
    if(pawn == nullptr || !UCombatLibrary::isPlayerActor(pawn) || !UDifficultySubsystem::canPlayerDie(this)){
        return;   // NPCs die in R03; on Peaceful a player never reaches here (sixth amendment)
    }
    APlayerState* player = pawn->GetPlayerState();
    if(UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy){
        return;   // immune states: R03 refused the hit already; this is a guard against a periodic effect
    }
    UDownedComponent* downed = UDownedComponent::findOn(pawn);
    if(downed != nullptr && shouldUseDowned(player)){
        downed->enterDownedState(message.instigator, message.damageTypeTag);   // 3.5
        return;
    }
    // Single-player, or a lone connected player: straight to death (3.5 DESIGN DECISION, S2-F05). Classified now as well.
    if(downed != nullptr){
        FName dungeonId;
        const E_CheckpointType checkpointType = classifyDeath(pawn, message.instigator, pawn->GetActorLocation(), dungeonId);
        downed->setClassification(checkpointType, dungeonId);
    }
    if(UCarryComponent* carry = UCarryComponent::findOn(pawn)){
        carry->interruptCarry(T_Carry_InterruptCause_Death);
    }
    UBFL_Crafting::closeSession(pawn, E_CraftingCloseReason::Died);
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    UCombatLibrary::confirmDeath(pawn, message.instigator, message.damageTypeTag);
}

namespace{
    template<typename MessageType>
    void broadcastOnHost(UWorld* world, const FGameplayTag& channel, const MessageType& message){
        if(world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
            UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
        }
    }
}

bool UCheckpointSubsystem::isSinglePlayerSession() const{
    if(testForceSinglePlayer.IsSet()){
        return testForceSinglePlayer.GetValue();
    }
    const UGameInstance* gameInstance = GetWorld() != nullptr ? GetWorld()->GetGameInstance() : nullptr;
    const USessionSubsystem* session = gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    return session == nullptr || !session->isCoopSession();   // CD3: offline = single-player
}

void UCheckpointSubsystem::onCombatDeath(FGameplayTag channel, const FS_DeathMessage& message){
    APawn* pawn = Cast<APawn>(message.victim);
    if(pawn != nullptr && UCombatLibrary::isPlayerActor(pawn)){
        onCharacterDeath(pawn, message.instigator);
    }
}

void UCheckpointSubsystem::onCharacterDeath(APawn* deadPawn, AActor* killingInstigator){
    APlayerState* player = deadPawn != nullptr ? deadPawn->GetPlayerState() : nullptr;
    if(player == nullptr){
        return;
    }
    // 10.1 step 1: a single-player death reloads the last save in full. Nothing else here runs.
    if(isSinglePlayerSession()){
        const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
        if(UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr){
            CHECKPOINT_LOG(Log, this, "Single-player death of %s: reloading the current slot", *GetNameSafe(player));
            gameFlow->requestReloadCurrentSlot();
        }
        return;
    }
    // 10.1 steps 2 to 4.
    FS_DeathResolutionResult result;
    result.deathLocation = deadPawn->GetActorLocation();
    // The classification made at the lethal moment wins (3.5 EVENT FLOW); a pawn without one is classified now.
    const UDownedComponent* downed = UDownedComponent::findOn(deadPawn);
    if(downed == nullptr || !downed->getClassification(result.checkpointType, result.dungeonId)){
        result.checkpointType = classifyDeath(deadPawn, killingInstigator, result.deathLocation, result.dungeonId);
    }
    const FS_CheckpointRecord* target = findNearestCheckpoint(result.deathLocation, result.checkpointType, result.dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = true;
    CHECKPOINT_LOG(Log, this, "Death of %s: %s death in %s, checkpoint %s", *GetNameSafe(player), *UEnum::GetValueAsString(result.checkpointType),
        result.dungeonId.IsNone() ? TEXT("the main world") : *result.dungeonId.ToString(), target != nullptr ? *target->checkpointId.ToString() : TEXT("none (the ladder)"));
    resolveRespawn(player, result);
}

void UCheckpointSubsystem::forceRespawn(APlayerState* player, E_CheckpointType checkpointType, FName dungeonId){
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    FS_DeathResolutionResult result;
    result.deathLocation = pawn->GetActorLocation();
    result.checkpointType = checkpointType;
    result.dungeonId = dungeonId;
    const FS_CheckpointRecord* target = findNearestCheckpoint(result.deathLocation, checkpointType, dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = true;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    resolveRespawn(player, result);
}

void UCheckpointSubsystem::resolveRespawn(APlayerState* player, const FS_DeathResolutionResult& result){
    // 10.2: the bag move comes BEFORE the teleport, so an item is never in both places nor in neither.
    tryDetachBag(player, result, 0);
}

void UCheckpointSubsystem::tryDetachBag(TWeakObjectPtr<APlayerState> playerPointer, FS_DeathResolutionResult result, int32 attempt){
    APlayerState* player = playerPointer.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    if(attempt > 0){
        pendingBagRetries.Remove(playerPointer);
        if(abandonedBagRetries.Remove(playerPointer) > 0){
            return;   // the character was replaced in between (Start Again)
        }
    }
    if(!UBFL_InventoryBag::hasBag(player)){
        // 10.2: dying Bagless destroys what the hold slots held (designer-confirmed, S2-F30), and the player respawns Bagless.
        const int32 destroyed = UBFL_InventoryBag::discardBaglessItems(player);
        CHECKPOINT_LOG(Log, this, "%s died Bagless: %d held item(s) destroyed", *GetNameSafe(player), destroyed);
        result.spawnDeathBag = false;
        startArrival(player, result);
        return;
    }
    // 3.6 / R13 3.11: the bag lies at the death spot if it is usable, else beside the nearest Save Point, else at the game start.
    const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(world, true, result.deathLocation, getGameStartTransform().GetLocation());
    const FVector bagSpot = UDeathBagSubsystem::snapToGround(world, spot.location);   // on the ground, not at capsule height
    const FS_BagDetachResult detached = UBFL_InventoryBag::detachBag(player, bagSpot);
    if(detached.failReason.IsValid()){
        // S2-F04: only a server fault can fail this atomic step. R01 already deleted what step 1 created. Retry on later steps.
        if(attempt < UDA_CheckpointRules::get()->bagDetachRetryLimit){
            FTimerDelegate retry = FTimerDelegate::CreateUObject(this, &UCheckpointSubsystem::tryDetachBag, playerPointer, result, attempt + 1);
            pendingBagRetries.Add(playerPointer);
            world->GetTimerManager().SetTimerForNextTick(retry);
            return;
        }
        CHECKPOINT_LOG(Error, this, "%s: the bag could not be detached (%s) after %d tries: the player respawns with the bag kept", *GetNameSafe(player), *detached.failReason.ToString(), attempt + 1);
        result.spawnDeathBag = false;
        startArrival(player, result);
        return;
    }
    FS_DeathBagSpawnedMessage message;
    message.bagId = detached.bagId;
    message.ownerCharacterId = UPlayerInventoryComponent::findFor(player) != nullptr ? UPlayerInventoryComponent::findFor(player)->getCharacterId() : FGuid();
    message.location = bagSpot;
    broadcastOnHost(world, T_Checkpoint_DeathBagSpawned, message);   // A89: server, then the owner
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->clientDeathBagSpawned(message.bagId, message.ownerCharacterId, message.location);
    }
    startArrival(player, result);
}

void UCheckpointSubsystem::startArrival(APlayerState* player, const FS_DeathResolutionResult& result){
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    FS_ArrivalRun& run = arrivals.Add(player);
    run.player = player;
    run.result = result;
    const FS_CheckpointRecord* intended = findRecord(result.targetCheckpointId);
    run.intendedLocation = intended != nullptr ? intended->transform.GetLocation() : result.deathLocation;
    // 3.4: no checkpoint of the type (cannot happen once the data check passes) starts the ladder at the Save Point rung.
    run.rung = result.targetCheckpointId.IsValid() ? E_ArrivalRung::Checkpoint : E_ArrivalRung::SavePoint;
    while(run.rung != E_ArrivalRung::Released && !prepareRung(run)){
        run.rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run.rung) + 1);
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Arriving);   // frozen, immune, no input but pause and chat (3.6)
    }
    if(run.rung == E_ArrivalRung::Released){
        finishArrival(run);
        return;
    }
    placePlayer(run);
    const TWeakObjectPtr<APlayerState> playerPointer = player;
    world->GetTimerManager().SetTimer(run.timer, FTimerDelegate::CreateUObject(this, &UCheckpointSubsystem::tickArrival, playerPointer),
        UDA_CheckpointRules::get()->arrivalCheckInterval, true);
}

bool UCheckpointSubsystem::prepareRung(FS_ArrivalRun& run){
    UWorld* world = GetWorld();
    run.isUnderwater = false;
    switch(run.rung){
        case E_ArrivalRung::Checkpoint:{
            const FS_CheckpointRecord* record = findRecord(run.result.targetCheckpointId);
            if(record == nullptr){
                return false;
            }
            const UDA_CheckpointVibeDefinition* vibe = record->vibe.LoadSynchronous();
            FTransform spot = vibe != nullptr ? vibe->spawnOffset * record->transform : record->transform;
            run.isUnderwater = vibe != nullptr && vibe->isUnderwater;
            if(run.result.checkpointType == E_CheckpointType::Enemy){
                // CD12: every player tied at (or arriving at) this checkpoint gets the next spot of a ring around the escape
                // post, facing it; simultaneous deaths count too (S2-F18).
                const int32 index = countTiedOrArrivingAt(record->checkpointId, run.player.Get());
                const float angle = (index % 6) * 60.0f;
                const float radius = UDA_CheckpointRules::get()->restrainSpacing * (1 + index / 6);
                spot.AddToTranslation(FRotator(0.0f, angle, 0.0f).Vector() * radius);
                run.facing = (record->transform.GetLocation() - spot.GetLocation()).GetSafeNormal2D().Rotation();
            }else{
                run.facing = spot.Rotator();
            }
            run.destination = spot.GetLocation();
            return true;   // whether the spot is usable is decided by the wait (tickArrival), every tick
        }
        case E_ArrivalRung::SavePoint:{
            // The nearest Save Point in a straight line (ties to the earliest placed), then a usable spot around it (R13 3.11).
            TArray<FS_GameFlowSpotCandidate> candidates;
            for(TActorIterator<ASavePoint> iterator(world); iterator; ++iterator){
                FS_GameFlowSpotCandidate candidate;
                candidate.location = iterator->GetActorLocation();
                candidate.placementOrder = iterator->placementOrder;
                candidates.Add(candidate);
            }
            // A98: measured from the intended respawn point, not from the death.
            const int32 nearest = FGameFlowSafeSpot::pickNearest(candidates, run.intendedLocation);
            if(nearest == INDEX_NONE){
                return false;
            }
            run.facing = FRotator::ZeroRotator;
            return FGameFlowSafeSpot::findUsableAround(world, candidates[nearest].location, run.destination);
        }
        case E_ArrivalRung::GameStart:{
            const FTransform gameStart = getGameStartTransform();
            run.facing = gameStart.Rotator();
            FVector grounded;
            if(FGameFlowSafeSpot::isUsable(world, gameStart.GetLocation(), grounded)){
                run.destination = grounded;
                return true;
            }
            run.destination = gameStart.GetLocation();   // not streamed in yet: the wait decides
            return true;
        }
        case E_ArrivalRung::Released:{
            return true;
        }
    }
    return false;
}

void UCheckpointSubsystem::placePlayer(FS_ArrivalRun& run){
    APlayerState* player = run.player.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    run.rungStartSeconds = world->GetRealTimeSeconds();
    run.result.respawnLocation = run.destination;
    run.result.arrivalRung = run.rung;
    AController* controller = player->GetOwningController();
    AGameModeBase* gameMode = world->GetAuthGameMode();
    // The capsule centre above the spot (the spot is a ground point); tickArrival snaps to the real ground when it is ready.
    const UAwakenGameFlowSettings* spotSettings = UAwakenGameFlowSettings::get();
    const FVector standing = run.destination + FVector(0.0f, 0.0f, spotSettings->spotCapsuleHalfHeight + spotSettings->spotClearance);
    if(!run.hasSpawnedPawn && controller != nullptr && gameMode != nullptr){
        // CD8: a new pawn. The old body stays a moment as the corpse (Doc R07's ragdoll), then goes.
        if(APawn* oldPawn = controller->GetPawn()){
            controller->UnPossess();
            oldPawn->SetLifeSpan(FMath::Max(0.1f, UDA_CheckpointRules::get()->deadBodyLingerSeconds));
        }
        gameMode->RestartPlayerAtTransform(controller, FTransform(run.facing, standing));
        run.hasSpawnedPawn = true;
    }else if(APawn* pawn = player->GetPawn()){
        pawn->TeleportTo(standing, run.facing, false, true);   // a later rung, a test, or a pawn without controller
        if(AController* pawnController = pawn->GetController()){
            pawnController->SetControlRotation(run.facing);
        }
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->applyMovementLock();   // the new pawn starts frozen too
    }
}

void UCheckpointSubsystem::tickArrival(TWeakObjectPtr<APlayerState> playerPointer){
    FS_ArrivalRun* run = arrivals.Find(playerPointer);
    UWorld* world = GetWorld();
    if(run == nullptr || world == nullptr){
        return;
    }
    if(!playerPointer.IsValid()){
        world->GetTimerManager().ClearTimer(run->timer);
        arrivals.Remove(playerPointer);   // left during the arrival: B20 owns what happens next
        return;
    }
    // CD9: the area is ready when the spot is usable (ground streamed in, nothing overlapping). An underwater checkpoint is
    // exempt from the water rule only: it waits for the seabed and a free capsule the same way (CD11).
    FVector grounded = run->destination;
    const bool ready = run->isUnderwater ? isUnderwaterSpotReady(run->destination) : FGameFlowSafeSpot::isUsable(world, run->destination, grounded);
    if(ready){
        world->GetTimerManager().ClearTimer(run->timer);
        if(!run->isUnderwater){
            if(APawn* pawn = playerPointer->GetPawn()){
                pawn->TeleportTo(grounded, run->facing, false, true);   // standing on the real ground, not in it (B06 answers the capsule centre)
            }
        }
        finishArrival(*run);
        return;
    }
    if(world->GetRealTimeSeconds() - run->rungStartSeconds < UDA_CheckpointRules::get()->arrivalWaitSeconds){
        return;
    }
    // 3.6: the wait has an exit. The next rung, each with the same test and the same limit.
    CHECKPOINT_LOG(Warning, this, "%s: rung %s not ready after %.0f s, moving on", *GetNameSafe(playerPointer.Get()), *UEnum::GetValueAsString(run->rung), UDA_CheckpointRules::get()->arrivalWaitSeconds);
    run->rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run->rung) + 1);
    while(run->rung != E_ArrivalRung::Released && !prepareRung(*run)){
        run->rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run->rung) + 1);
    }
    if(run->rung == E_ArrivalRung::Released){
        world->GetTimerManager().ClearTimer(run->timer);
        finishArrival(*run);
        return;
    }
    placePlayer(*run);
}

void UCheckpointSubsystem::applyRespawnState(APlayerState* player) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    // 3.2 (A95 UD36, S2-F16): minimums. Raised if lower, never lowered.
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        const float minimumHP = vitals->getMaxHP() * rules->respawnHealthPercent / 100.0f;
        if(vitals->getCurrentHP() < minimumHP){
            UStatsLibrary::modifyHP(pawn, minimumHP - vitals->getCurrentHP(), T_Checkpoint_Source_Respawn, nullptr);
        }
        UStatsLibrary::setStamina(pawn, vitals->getMaxStamina());   // full (R04-R08-IG14)
    }
    // Hunger and thirst at least RespawnMeterPercent, blood removed; Illness and Fatigue unchanged (A96). Needs the B03 patch of CP6.3.
    USurvivalMeterComponent* meters = player->FindComponentByClass<USurvivalMeterComponent>();
    if(meters == nullptr){
        meters = pawn->FindComponentByClass<USurvivalMeterComponent>();
    }
    if(meters != nullptr){
        meters->applyRespawnState(rules->respawnMeterPercent);
    }
    UTimedEffectLibrary::clearTimedEffects(pawn);   // keeps the tier debuffs B03 re-derives (R04-R08-IG24)
    if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
        combat->resetLifeState();   // the next death can be confirmed
    }
}

int32 UCheckpointSubsystem::countTiedOrArrivingAt(const FGuid& checkpointId, const APlayerState* exclude) const{
    int32 count = 0;
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    if(gameState != nullptr){
        for(const APlayerState* other : gameState->PlayerArray){
            const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(other);
            if(other != exclude && life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained && life->getRestrainedCheckpointId() == checkpointId){
                count++;
            }
        }
    }
    for(const TPair<TWeakObjectPtr<APlayerState>, FS_ArrivalRun>& entry : arrivals){
        if(entry.Key.Get() != exclude && entry.Value.rung == E_ArrivalRung::Checkpoint && entry.Value.result.targetCheckpointId == checkpointId
            && entry.Value.result.checkpointType == E_CheckpointType::Enemy){
            count++;   // a simultaneous death already holds a ring spot
        }
    }
    return count;
}

bool UCheckpointSubsystem::isUnderwaterSpotReady(const FVector& location) const{
    UWorld* world = GetWorld();
    if(world == nullptr){
        return false;
    }
    // The seabed: static ground below the spot (water bodies have no collision unless frozen).
    FHitResult hit;
    const FCollisionQueryParams params(SCENE_QUERY_STAT(CheckpointSeabed), false);
    if(!world->LineTraceSingleByChannel(hit, location + FVector(0.0f, 0.0f, 50.0f), location - FVector(0.0f, 0.0f, 5000.0f), ECC_WorldStatic, params)){
        return false;   // not streamed in yet
    }
    // And nothing solid (a building piece) where the player will float.
    return !world->OverlapAnyTestByChannel(location, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(34.0f, 88.0f), params);
}

bool UCheckpointSubsystem::isArriving(const APlayerState* player) const{
    return arrivals.Contains(const_cast<APlayerState*>(player));
}

void UCheckpointSubsystem::finishArrival(FS_ArrivalRun& run){
    APlayerState* player = run.player.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    FS_DeathResolutionResult result = run.result;
    result.arrivalRung = run.rung;
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    applyRespawnState(player);

    if(run.rung == E_ArrivalRung::Released){
        // 3.6: released free, immune for a short data time, and an error logged. No guards.
        CHECKPOINT_LOG(Error, this, "%s: no rung of the arrival ladder became ready: released free", *GetNameSafe(player));
        if(life != nullptr){
            life->setLifeState(E_PlayerLifeState::Healthy);
            life->grantTemporaryImmunity(rules->releaseImmuneSeconds);
        }
    }else if(run.rung == E_ArrivalRung::Checkpoint){
        const FS_CheckpointRecord* record = findRecord(result.targetCheckpointId);
        const UDA_CheckpointVibeDefinition* vibe = record != nullptr ? record->vibe.LoadSynchronous() : nullptr;
        // The vibe: a Doc R17 scene with source Cinematic.Source.Checkpoint, and the message for camera, animation, audio.
        if(vibe != nullptr){
            if(vibe->sceneTag.IsValid()){
                if(UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this)){
                    cinematic->playScene(vibe->sceneTag, player, T_Cinematic_Source_Checkpoint);
                }
            }
            FS_VibeSequenceMessage vibeMessage;
            vibeMessage.player = player;
            vibeMessage.vibeTag = vibe->vibeTag;
            broadcastOnHost(world, T_Checkpoint_VibeSequenceStarted, vibeMessage);
            if(life != nullptr){
                life->clientVibeSequenceStarted(vibe->vibeTag);
            }
        }
        if(record != nullptr && result.checkpointType == E_CheckpointType::Enemy){
            // 4.1 / 3.6 step 3: guards while the player is still frozen and immune. Never in a dungeon, never underwater,
            // only when the zone record says the base is clear. The count is GuardCount alone (S2-F29).
            const bool isUnderwater = vibe != nullptr && vibe->isUnderwater;
            UObject* guards = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_CheckpointGuardService::StaticClass()) : nullptr;
            if(guards != nullptr && record->dungeonId.IsNone() && !isUnderwater && IBPI_CheckpointGuardService::Execute_isZoneClear(guards, record->zoneId)){
                const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
                const UDifficultyProfile* profile = difficulty != nullptr ? difficulty->getProfile() : nullptr;
                const int32 count = profile != nullptr ? profile->guardCount : 0;
                const int32 spawned = count > 0 ? IBPI_CheckpointGuardService::Execute_requestGuards(guards, record->checkpointId, record->zoneId, player, count, run.destination) : 0;
                CHECKPOINT_LOG(Log, this, "Guards at %s: %d requested, %d spawned", *record->checkpointId.ToString(), count, spawned);   // 0 spawned is valid (S2-F25)
            }
            if(life != nullptr){
                life->setLifeState(E_PlayerLifeState::Restrained, nullptr, record->checkpointId);   // 4.5; escape hold of Section 7
            }
        }else if(life != nullptr){
            life->setLifeState(E_PlayerLifeState::Healthy);   // a Friendly checkpoint: Arriving, then free (S2-F11)
        }
    }else if(life != nullptr){
        life->setLifeState(E_PlayerLifeState::Healthy);   // a Save Point or the game start: free, no guards, no escape (S2-F10)
    }

    FS_RespawnResolvedMessage message;
    message.player = player;
    message.result = result;
    broadcastOnHost(world, T_Checkpoint_RespawnResolved, message);
    if(life != nullptr){
        life->clientRespawnResolved(result);
    }
    CHECKPOINT_LOG(Log, this, "%s respawned at rung %s", *GetNameSafe(player), *UEnum::GetValueAsString(result.arrivalRung));
    arrivals.Remove(run.player);   // `run` is invalid after this line
}

FS_HeldLifeState UCheckpointSubsystem::captureHeldLifeState(const APlayerState* player) const{
    FS_HeldLifeState held;
    const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(life == nullptr || pawn == nullptr){
        return held;
    }
    held.lifeState = life->getLifeState();
    held.restrainedCheckpointId = life->getRestrainedCheckpointId();
    held.location = pawn->GetActorLocation();
    if(const UDownedComponent* downed = UDownedComponent::findOn(pawn)){
        held.bleedOutEndServerSeconds = downed->getBleedOutEndServerSeconds();
        held.lethalDamageType = downed->getLethalDamageType();
        held.hasClassification = downed->getClassification(held.checkpointType, held.dungeonId);
    }
    // A player who leaves while Dead or Arriving: the respawn under way is restarted on the return (never Healthy at 0 HP).
    if(const FS_ArrivalRun* run = arrivals.Find(const_cast<APlayerState*>(player))){
        held.hasPendingRespawn = true;
        held.pendingRespawn = run->result;
        held.pendingRespawn.spawnDeathBag = false;   // the bag was already handled before the arrival started
    }
    return held;
}

void UCheckpointSubsystem::restoreHeldLifeState(APlayerState* player, const FS_HeldLifeState& held){
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    if(pawn == nullptr || life == nullptr){
        return;
    }
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    const double now = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
    if(held.lifeState == E_PlayerLifeState::Downed){
        UDownedComponent* downed = UDownedComponent::findOn(pawn);
        const double remaining = held.bleedOutEndServerSeconds - now;   // it kept running while away (3.5)
        if(downed != nullptr && remaining > 0.0){
            downed->enterDownedState(nullptr, held.lethalDamageType, static_cast<float>(remaining));
            if(held.hasClassification){
                downed->setClassification(held.checkpointType, held.dungeonId);   // the lethal-moment classification wins
            }
        }else{
            // The bleed-out ended in between (normally the kept pawn already reported it through resolveReturnedPlayer).
            FS_PendingAwayDeath outcome;
            outcome.deathLocation = held.location;
            outcome.checkpointType = held.checkpointType;
            outcome.dungeonId = held.dungeonId;
            resolveReturnedPlayer(player, outcome);
        }
    }else if((held.lifeState == E_PlayerLifeState::Dead || held.lifeState == E_PlayerLifeState::Arriving) && held.hasPendingRespawn){
        startArrival(player, held.pendingRespawn);   // the respawn goes on from the start of the ladder
    }else if(held.lifeState == E_PlayerLifeState::Dead || held.lifeState == E_PlayerLifeState::Arriving){
        applyRespawnState(player);   // nothing to restart: at least never Healthy at 0 HP
        life->setLifeState(E_PlayerLifeState::Healthy);
    }else if(held.lifeState == E_PlayerLifeState::Restrained && findRecord(held.restrainedCheckpointId) != nullptr){
        // "Leaving does not free them": back at the same place, still tied, with the same guards (zone residents, B12).
        pawn->TeleportTo(held.location, pawn->GetActorRotation(), false, true);
        life->setLifeState(E_PlayerLifeState::Restrained, nullptr, held.restrainedCheckpointId);
    }
}

void UCheckpointSubsystem::resolveReturnedPlayer(APlayerState* player, const FS_PendingAwayDeath& outcome){
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    if(outcome.wasRevived){
        if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
            const float target = vitals->getMaxHP() * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f;
            UStatsLibrary::modifyHP(pawn, target - vitals->getCurrentHP(), T_Checkpoint_Source_Revive, nullptr);
        }
        UTimedEffectLibrary::clearTimedEffects(pawn);   // as reviveFromDowned (S2-F33)
        if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
            combat->resetLifeState();
        }
        if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
            life->setLifeState(E_PlayerLifeState::Healthy);
        }
        return;
    }
    // S2-F07: the death resolved while away; DetachBag runs now on the restored (held) inventory, the bag lies at the death spot.
    FS_DeathResolutionResult result;
    result.deathLocation = outcome.deathLocation;
    result.checkpointType = outcome.checkpointType;
    result.dungeonId = outcome.dungeonId;
    const FS_CheckpointRecord* target = findNearestCheckpoint(outcome.deathLocation, outcome.checkpointType, outcome.dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = !outcome.bagDetached;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    if(outcome.bagDetached){
        startArrival(player, result);   // the bag already lies at the death spot (S2-F07): only the arrival
    }else{
        resolveRespawn(player, result);   // B20 could not detach the held bag: it is detached now, at the stored spot
    }
}

float UCheckpointSubsystem::getHealthForCapture(const APlayerState* player, float currentHP, float maxHP) const{
    if(UPlayerLifeComponent::getLifeStateOf(player) == E_PlayerLifeState::Downed){
        return FMath::Max(currentHP, maxHP * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f);
    }
    return currentHP;
}

void UCheckpointSubsystem::resetForNewCharacter(APlayerState* player){
    if(player == nullptr){
        return;
    }
    if(FS_ArrivalRun* run = arrivals.Find(player)){
        if(UWorld* world = GetWorld()){
            world->GetTimerManager().ClearTimer(run->timer);
        }
        arrivals.Remove(player);
    }
    if(pendingBagRetries.Remove(player) > 0){
        abandonedBagRetries.Add(player);   // a pending tryDetachBag of the old character stops at its next step
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Healthy);   // the immunity timer of a release is harmless: it only removes its own count
    }
    if(UDownedComponent* downed = UDownedComponent::findOn(player->GetPawn())){
        downed->DestroyComponent();   // the old body is removed anyway; this stops its bleed-out at once
    }
}
