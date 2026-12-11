// Private/SpawnFramework/SpawnSubsystem.cpp
// Doc R14 guide Steps 5 to 8 and 16: the registry, the listeners, placement, requestSpawn, the creation queue, budgets and despawning.
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/SpawnMessages.h"
#include "SpawnFramework/USpawnSettings.h"
#include "SpawnFramework/DA_SpawnWaveDefinition.h"
#include "SpawnFramework/DA_ZoneGarrison.h"
#include "SpawnFramework/DA_FriendlyNPCRoster.h"
#include "SpawnFramework/DA_SpawnPointIndex.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "SpawnFramework/03Interfaces/BPI_SpawnLifecycle.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "DifficultyFramework/02Tags/T_DifficultyFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "WorldPartition/WorldPartitionStreamingSource.h"
#include "WorldPartition/WorldPartitionRuntimeCell.h"

// ===========================================================================================================================
// Lifecycle and listeners
// ===========================================================================================================================

bool USpawnSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);   // the base refuses clients
}

USpawnSubsystem* USpawnSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<USpawnSubsystem>() : nullptr;
}

bool USpawnSubsystem::isServer() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetNetMode() != NM_Client;
}

void USpawnSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    if(UInventoryServices* registry = UInventoryServices::get(&inWorld)){
        registry->registerSeam(UBPI_AIPopulationService::StaticClass(), this);   // replaces B12's TEMPORARY stand-in
    }
    if(USaveSubsystem* save = inWorld.GetGameInstance() != nullptr ? inWorld.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
        save->registerParticipant(this);   // Step 17, the UHarvestSubsystem pattern
    }
    bindServerListeners(inWorld);
    recomputePlayerScaling();
    SPAWN_LOG(Log, this, "Spawn framework started (%d garrison(s), %d wave(s))", getGarrisons().Num(), getWaves().Num());
}

void USpawnSubsystem::Deinitialize(){
    unbindServerListeners();
    if(UWorld* world = GetWorld()){
        if(UInventoryServices* registry = UInventoryServices::get(world)){
            registry->unregisterSeam(UBPI_AIPopulationService::StaticClass(), this);   // R01 edit: never leave the world in the registry
        }
        if(USaveSubsystem* save = world->GetGameInstance() != nullptr ? world->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
            save->unregisterParticipant(this);
        }
        world->GetTimerManager().ClearTimer(pendingTimer);
        world->GetTimerManager().ClearTimer(distanceTimer);
    }
    Super::Deinitialize();
}

void USpawnSubsystem::bindServerListeners(UWorld& world){
    UGameplayMessageSubsystem* router = SpawnMessages::findRouter(&world);
    if(router == nullptr || !isServer()){
        return;
    }
    listenerRouter = router;
    // Weak captures only: a listener that outlives this subsystem does nothing (SIM-SPAWN-001).
    const TWeakObjectPtr<USpawnSubsystem> weakThis(this);
    listenerHandles.Add(router->RegisterListener<FS_AIZoneMessage>(T_AI_Zone_Cleared, [weakThis](FGameplayTag, const FS_AIZoneMessage& message){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handleZoneCleared(message.zoneId); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_DeathMessage>(T_Combat_Death, [weakThis](FGameplayTag, const FS_DeathMessage& message){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handleCombatDeath(message.victim); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_TimeDayPassedMessage>(T_Time_DayPassed, [weakThis](FGameplayTag, const FS_TimeDayPassedMessage& message){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handleDayPassed(message.newDayCount); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_TimeSkipAnnouncedMessage>(T_Time_SkipAnnounced, [weakThis](FGameplayTag, const FS_TimeSkipAnnouncedMessage&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handleSkipAnnounced(); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_TimePhaseChangedMessage>(T_Time_PhaseChanged, [weakThis](FGameplayTag, const FS_TimePhaseChangedMessage&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handlePhaseChanged(); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_DifficultyChanged>(T_Difficulty_Changed, [weakThis](FGameplayTag, const FS_DifficultyChanged&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->onDifficultyChanged(); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_ProgressionUnlockMessage>(T_Progression_UnlockGranted, [weakThis](FGameplayTag, const FS_ProgressionUnlockMessage& message){
        if(USpawnSubsystem* self = weakThis.Get()){ self->recordFoundPlace(message.unlockedTag); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_SessionPlayerMessage>(T_Session_PlayerJoined, [weakThis](FGameplayTag, const FS_SessionPlayerMessage&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->recomputePlayerScaling(); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_SessionPlayerMessage>(T_Session_PlayerLeft, [weakThis](FGameplayTag, const FS_SessionPlayerMessage&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->recomputePlayerScaling(); }
    }));
    listenerHandles.Add(router->RegisterListener<FS_GameFlowEmptyMessage>(T_GameFlow_WorldRestored, [weakThis](FGameplayTag, const FS_GameFlowEmptyMessage&){
        if(USpawnSubsystem* self = weakThis.Get()){ self->handleWorldRestored(); }
    }));
}

void USpawnSubsystem::unbindServerListeners(){
    UGameplayMessageSubsystem* router = listenerRouter.Get();   // not the world lookup: it is null while the world tears down
    for(FGameplayMessageListenerHandle& handle : listenerHandles){
        if(router != nullptr && handle.IsValid()){
            router->UnregisterListener(handle);
        }
    }
    listenerHandles.Reset();
    listenerRouter.Reset();
}

// ---------- the world-ready gate (problem 8) ----------

void USpawnSubsystem::handleWorldRestored(){
    if(!isServer() || worldReady){
        return;
    }
    lastHandledDay = getDaysPassed();
    worldReady = true;
    recomputePlayerScaling();
    SPAWN_LOG(Log, this, "world restored: day %lld, %d resident(s), %d friendly record(s)", lastHandledDay, manifest.Num(), respawnRecords.Num());
    runPeacefulStart();               // 1
    createWaitingFriendlies();        // 2 (the low-rate timer retries unloaded ones)
    for(const TPair<FGuid, FS_SpawnedResident>& pair : manifest){   // 3
        queueManifestCreations(pair.Value.zoneId);
    }
    fillFirstGarrisons();             // 4
    fillAllGroups();                  // 5
    updateTimers();
}

void USpawnSubsystem::handleDayPassed(int64 newDayCount){
    if(!isServer() || !worldReady){
        SPAWN_LOG(Verbose, this, "Time.DayPassed %lld ignored before the world is restored", newDayCount);
        return;
    }
    if(newDayCount <= lastHandledDay){
        return;   // a repeat (Time's restore or a client-side calendar echo)
    }
    lastHandledDay = newDayCount;
    slotsClaimedThisRollover = 0;
    runDueRegarrisons(newDayCount);
    runDueRespawns();
    fillFirstGarrisons();
    for(const TPair<FGuid, FS_SpawnedResident>& pair : manifest){
        queueManifestCreations(pair.Value.zoneId);   // a resident whose creation failed retries at the next day
    }
    updateTimers();
}

void USpawnSubsystem::handleSkipAnnounced(){
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!isServer() || !worldReady || time == nullptr || !time->isGroupSleepSkipRunning()){
        return;   // only an executed group sleep counts, once per skip (XQ-S3-11)
    }
    countSleep();
}

void USpawnSubsystem::handlePhaseChanged(){
    if(!isServer() || !worldReady){
        return;
    }
    fillAllGroups();   // also covers the one PhaseChanged after a skip (3.15)
}

// ===========================================================================================================================
// Registry and books (Step 5)
// ===========================================================================================================================

void USpawnSubsystem::registerSpawnPoint(ASpawnPoint* point){
    if(point == nullptr || !point->spawnPointId.IsValid()){
        SPAWN_LOG(Warning, this, "a spawn point has no spawnPointId: not registered");
        return;
    }
    registeredPoints.Add(point->spawnPointId, point);
    point->onStateChanged.AddUObject(this, &USpawnSubsystem::onPointStateChanged);
    SPAWN_LOG(Log, this, "spawn point %s registered (%s, zone %s, group %s)", *point->spawnPointId.ToString(), *UEnum::GetValueAsString(point->kind),
        *point->zoneId.ToString(), *point->populationGroupTag.ToString());
    if(!worldReady){
        return;   // Step 17 does this work at GameFlow.WorldRestored
    }
    if(!point->zoneId.IsNone()){
        queueManifestCreations(point->zoneId);   // the area streamed in: re-create the living residents at their posts (Step 10)
    }
    if(point->kind == E_SpawnPointKind::Ambient && point->populationGroupTag.IsValid()){
        fillGroup(point->populationGroupTag);
    }
}

void USpawnSubsystem::unregisterSpawnPoint(ASpawnPoint* point, EEndPlayReason::Type reason){
    if(point == nullptr){
        return;
    }
    point->onStateChanged.RemoveAll(this);
    registeredPoints.Remove(point->spawnPointId);
    if(reason != EEndPlayReason::RemovedFromWorld){
        return;   // teardown: nothing to despawn
    }
    // The area streamed out: R14's residents tied to it and its ambient actor go too. Streaming never kills anything (3.11).
    TArray<AActor*> toRemove;
    for(const TPair<FGuid, FS_SpawnedResident>& pair : manifest){
        if(pair.Value.spawnPointId == point->spawnPointId && pair.Value.actor.IsValid()){
            toRemove.Add(pair.Value.actor.Get());
        }
    }
    if(point->kind == E_SpawnPointKind::Ambient && point->getTiedActor() != nullptr){
        toRemove.Add(point->getTiedActor());
    }
    for(AActor* actor : toRemove){
        despawnActor(actor, E_SpawnDespawnReason::Streamed);
    }
    if(toRemove.Num() > 0){
        SPAWN_LOG(Log, this, "spawn point %s streamed out: %d actor(s) despawned (not a death)", *point->spawnPointId.ToString(), toRemove.Num());
    }
}

void USpawnSubsystem::onPointStateChanged(ASpawnPoint* point, E_SpawnPointState newState){
    if(worldReady && point != nullptr && newState == E_SpawnPointState::Idle && point->kind == E_SpawnPointKind::Ambient && point->populationGroupTag.IsValid()){
        fillGroup(point->populationGroupTag);   // problem 30: top up when a point becomes Idle
    }
}

ASpawnPoint* USpawnSubsystem::findSpawnPoint(const FGuid& spawnPointId) const{
    const TWeakObjectPtr<ASpawnPoint>* found = registeredPoints.Find(spawnPointId);
    return found != nullptr ? found->Get() : nullptr;
}

bool USpawnSubsystem::isPointRegistered(const FGuid& spawnPointId) const{
    return findSpawnPoint(spawnPointId) != nullptr;
}

bool USpawnSubsystem::isZoneLoaded(FName zoneId) const{
    for(const TPair<FGuid, TWeakObjectPtr<ASpawnPoint>>& pair : registeredPoints){
        if(pair.Value.IsValid() && pair.Value->zoneId == zoneId){
            return true;
        }
    }
    return false;
}

TArray<ASpawnPoint*> USpawnSubsystem::getRegisteredPoints() const{
    TArray<ASpawnPoint*> points;
    for(const TPair<FGuid, TWeakObjectPtr<ASpawnPoint>>& pair : registeredPoints){
        if(ASpawnPoint* point = pair.Value.Get()){
            points.Add(point);
        }
    }
    return points;
}

int32 USpawnSubsystem::getActivePopulationCount(const FGameplayTag& populationGroupTag) const{
    const TSet<TWeakObjectPtr<AActor>>* set = activeByGroup.Find(populationGroupTag);
    int32 count = 0;
    if(set != nullptr){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            count += actor.IsValid() ? 1 : 0;
        }
    }
    return count;
}

int32 USpawnSubsystem::countForSource(const FGameplayTag& sourceTag) const{
    const TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(sourceTag);
    int32 count = 0;
    if(set != nullptr){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            count += actor.IsValid() ? 1 : 0;
        }
    }
    return count;
}

FGameplayTag USpawnSubsystem::getSourceOf(const AActor* actor) const{
    const FGameplayTag* found = sourceOfActor.Find(const_cast<AActor*>(actor));
    return found != nullptr ? *found : FGameplayTag();
}

void USpawnSubsystem::trackActor(AActor* actor, const FGameplayTag& sourceTag, const FGameplayTag& groupTag, ASpawnPoint* point, bool isDev){
    activeBySource.FindOrAdd(sourceTag).Add(actor);
    sourceOfActor.Add(actor, sourceTag);
    if(groupTag.IsValid()){
        activeByGroup.FindOrAdd(groupTag).Add(actor);
        groupOfActor.Add(actor, groupTag);
    }
    if(isDev){
        devActors.Add(actor);
    }
    if(point != nullptr){
        pointOfActor.Add(actor, point->spawnPointId);
        point->tieActor(actor);   // Reserved -> Occupied
    }
    actor->OnEndPlay.AddUniqueDynamic(this, &USpawnSubsystem::onTrackedActorEndPlay);   // every way out lands here
}

void USpawnSubsystem::untrackActor(AActor* actor){
    const TWeakObjectPtr<AActor> key(actor);
    const FGameplayTag* source = sourceOfActor.Find(key);
    if(source == nullptr){
        return;   // already removed (Combat.Death before EndPlay)
    }
    if(TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(*source)){
        set->Remove(key);
    }
    sourceOfActor.Remove(key);
    if(const FGameplayTag* group = groupOfActor.Find(key)){
        const FGameplayTag groupTag = *group;
        if(TSet<TWeakObjectPtr<AActor>>* set = activeByGroup.Find(groupTag)){
            set->Remove(key);
        }
        groupOfActor.Remove(key);
        exhaustedGroups.Remove(groupTag);
        if(worldReady){
            fillGroup(groupTag);   // an ambient actor left the books (problem 30)
        }
    }
    devActors.Remove(key);
    if(const FGuid* pointId = pointOfActor.Find(key)){
        if(ASpawnPoint* point = findSpawnPoint(*pointId)){
            point->onTiedActorGone(actor);   // OnCooldown
        }
        pointOfActor.Remove(key);
    }
    if(actor != nullptr){
        actor->OnEndPlay.RemoveDynamic(this, &USpawnSubsystem::onTrackedActorEndPlay);
    }
}

void USpawnSubsystem::onTrackedActorEndPlay(AActor* actor, EEndPlayReason::Type reason){
    if(reason == EEndPlayReason::LevelTransition || reason == EEndPlayReason::EndPlayInEditor || reason == EEndPlayReason::Quit){
        return;   // teardown: no cooldown, no message, no manifest change (problem 53)
    }
    untrackActor(actor);
}

void USpawnSubsystem::handleCombatDeath(AActor* victim){
    if(victim == nullptr || !isServer()){
        return;
    }
    // Problem 56: a body that lives on until B08's corpse swap no longer counts anywhere, and its point cools down now.
    untrackActor(victim);
    for(auto iterator = manifest.CreateIterator(); iterator; ++iterator){
        if(iterator->Value.actor.Get() == victim){
            SPAWN_LOG(Log, this, "resident %s of zone %s died: removed from the manifest", *iterator->Key.ToString(), *iterator->Value.zoneId.ToString());
            iterator.RemoveCurrent();   // B12 owns the zone record; R14 only prunes its own manifest (problem 5)
            break;
        }
    }
}

// ===========================================================================================================================
// Placement (Step 6)
// ===========================================================================================================================

bool USpawnSubsystem::isAreaLoaded(const FVector& location) const{
    const UWorld* world = GetWorld();
    if(world == nullptr || world->GetWorldPartition() == nullptr){
        return true;   // a world without World Partition (a test map) counts as loaded
    }
    const UWorldPartitionSubsystem* partition = world->GetSubsystem<UWorldPartitionSubsystem>();
    if(partition == nullptr){
        return true;
    }
    FWorldPartitionStreamingQuerySource source(location);
    source.Radius = 100.0f;
    return partition->IsStreamingCompleted(EWorldPartitionRuntimeCellState::Activated, {source}, false);
}

bool USpawnSubsystem::canSpawnAt(const FVector& location, float halfHeight, float radius, float minPlayerDistanceCm, FGameplayTag& failReason) const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        failReason = T_Spawn_FailReason_NotServerAuthoritative.GetTag();
        return false;
    }
    if(!isAreaLoaded(location)){
        failReason = T_Spawn_FailReason_AreaNotLoaded.GetTag();   // wait, not fail (problem 25)
        return false;
    }
    FVector grounded = location;
    if(!skipPlacementChecks){
        if(!FGameFlowSafeSpot::isUsable(world, location, halfHeight, radius, grounded)){   // B06 capsule overload (problem 22)
            failReason = FGameFlowSafeSpot::hasGroundAt(world, location) ? T_Spawn_FailReason_LocationBlocked.GetTag() : T_Spawn_FailReason_NavMeshInvalid.GetTag();
            return false;
        }
        UNavigationSystemV1* navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(const_cast<UWorld*>(world));
        // A world with no nav data at all (a grey-box test map) is not checked; a world with nav data must contain the spot.
        if(navigation != nullptr && navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) != nullptr){
            FNavLocation projected;
            if(!navigation->ProjectPointToNavigation(grounded, projected, FVector(FMath::Max(radius, 50.0f), FMath::Max(radius, 50.0f), halfHeight * 2.0f))){
                failReason = T_Spawn_FailReason_NavMeshInvalid.GetTag();
                return false;
            }
        }
    }
    const float minSquared = FMath::Square(minPlayerDistanceCm);
    for(const FVector& player : getPlayerLocations()){
        if(FVector::DistSquared(player, grounded) < minSquared){
            failReason = T_Spawn_FailReason_LocationBlocked.GetTag();   // exactly at the distance is allowed (Doc02 19.9)
            return false;
        }
    }
    return true;
}

bool USpawnSubsystem::isFoundPlaceUsable(const FVector& location, float halfHeight, float radius) const{
    const UWorld* world = GetWorld();
    FVector grounded;
    if(!skipPlacementChecks && !FGameFlowSafeSpot::isUsable(world, location, halfHeight, radius, grounded)){
        return false;
    }
    if(const UWaterRegistrySubsystem* water = world != nullptr ? world->GetSubsystem<UWaterRegistrySubsystem>() : nullptr){
        if(water->isLocationInWater(location)){
            return false;   // A97
        }
    }
    return true;   // isOverLava: the project has no lava source yet (problem 22)
}

FVector USpawnSubsystem::slotOffset(int32 slotIndex, float spacingCm){
    const int32 ring = slotIndex / 8 + 1;
    const double angle = UE_DOUBLE_PI / 4.0 * (slotIndex % 8);
    return FVector(FMath::Cos(angle), FMath::Sin(angle), 0.0) * (ring * spacingCm);
}

bool USpawnSubsystem::resolveFriendlyPlace(const FTransform& foundTransform, int32 slotIndex, float halfHeight, float radius, FTransform& outTransform, FGameplayTag& failReason) const{
    const FVector found = foundTransform.GetLocation();
    if(!isAreaLoaded(found)){
        failReason = T_Spawn_FailReason_AreaNotLoaded.GetTag();   // the caller keeps its record due
        return false;
    }
    if(isFoundPlaceUsable(found, halfHeight, radius) && canSpawnAt(found, halfHeight, radius, 0.0f, failReason)){
        outTransform = foundTransform;
        return true;
    }
    // The anchor: the nearest Save Point (read from the building records, loaded or not), else the game start (R13 3.11).
    FVector anchor;
    if(!FGameFlowSafeSpot::findNearestSavePoint(GetWorld(), found, anchor)){
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
        anchor = checkpoints != nullptr ? checkpoints->getGameStartTransform().GetLocation() : found;
    }
    if(!isAreaLoaded(anchor)){
        failReason = T_Spawn_FailReason_AreaNotLoaded.GetTag();
        return false;
    }
    const float spacing = USpawnSettings::get()->npcSlotSpacingCm;
    for(int32 slot = slotIndex; slot < slotIndex + 32; slot++){
        const FVector candidate = anchor + slotOffset(slot, spacing);
        FGameplayTag slotReason;
        if(isFoundPlaceUsable(candidate, halfHeight, radius) && canSpawnAt(candidate, halfHeight, radius, 0.0f, slotReason)){
            outTransform = FTransform(foundTransform.GetRotation(), candidate);
            return true;
        }
    }
    failReason = T_Spawn_FailReason_NoEligibleSpawnPoint.GetTag();
    return false;
}

// ===========================================================================================================================
// requestSpawn and the creation queue (Step 7)
// ===========================================================================================================================

int32 USpawnSubsystem::scaleCount(int32 count, float multiplier){
    return FMath::Max(1, FMath::RoundToInt(static_cast<float>(count) * multiplier));   // PROPOSED rounding: nearest, at least 1
}

UClass* USpawnSubsystem::resolveUnitClass(const FS_SpawnUnit& unit){
    UClass* actorClass = unit.actorClass.LoadSynchronous();
    if(actorClass == nullptr){
        actorClass = USpawnSettings::get()->defaultAIClass.LoadSynchronous();
    }
    if(actorClass == nullptr && !unit.actorClass.IsNull()){
        return nullptr;
    }
    if(actorClass == nullptr){
        actorClass = ABaseAICharacter::StaticClass();   // no class anywhere: the plain AI character
    }
    return actorClass->IsChildOf(ABaseAICharacter::StaticClass()) ? actorClass : nullptr;
}

void USpawnSubsystem::getUnitCapsule(const FS_SpawnUnit& unit, float& halfHeight, float& radius){
    halfHeight = 88.0f;
    radius = 34.0f;
    UClass* actorClass = resolveUnitClass(unit);
    const ACharacter* defaults = actorClass != nullptr ? Cast<ACharacter>(actorClass->GetDefaultObject()) : nullptr;
    if(defaults != nullptr && defaults->GetCapsuleComponent() != nullptr){
        halfHeight = defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
        radius = defaults->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
    }
}

bool USpawnSubsystem::isUnitHostile(const FS_SpawnUnit& unit) const{
    const UDA_NPCProfile* profile = unit.profile.LoadSynchronous();
    return profile != nullptr && UAINPCLibrary::isFactionHostileToPlayers(this, profile->factionTag);   // problem 9: one rule for B12 and R14
}

FS_NPCSpawnContext USpawnSubsystem::makeContext(const FS_SpawnUnit& unit, const FGameplayTag& sourceTag, FName zoneId, const FGuid& npcId, int32 guardPointIndex) const{
    FS_NPCSpawnContext context;
    context.sourceTag = sourceTag;
    context.zoneId = zoneId;
    context.npcId = npcId.IsValid() ? npcId : FGuid::NewGuid();   // kind 2, at acceptance (problem 33)
    context.guardPointIndex = guardPointIndex;
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    context.healthMultiplier = (isUnitHostile(unit) && difficulty != nullptr) ? difficulty->enemyHealthMultiplier : 1.0f;   // problem 42
    return context;
}

TArray<ASpawnPoint*> USpawnSubsystem::findEligiblePoints(const FGameplayTag& sourceTag, const FGameplayTag& groupTag, FName zoneId, bool& anyCooling) const{
    TArray<ASpawnPoint*> points;
    anyCooling = false;
    for(ASpawnPoint* point : getRegisteredPoints()){
        if(!point->allowsSource(sourceTag)){
            continue;
        }
        if(groupTag.IsValid() && point->populationGroupTag != groupTag){
            continue;
        }
        if(!zoneId.IsNone() && point->zoneId != zoneId){
            continue;
        }
        if(point->getState() == E_SpawnPointState::OnCooldown){
            anyCooling = true;
        }
        if(point->isAvailable()){
            points.Add(point);
        }
    }
    points.Sort([](const ASpawnPoint& first, const ASpawnPoint& second){
        return first.spawnPointId < second.spawnPointId;   // a fixed order: the same world gives the same choice
    });
    return points;
}

FS_SpawnResult USpawnSubsystem::requestSpawn(const FS_SpawnRequest& request){
    FS_SpawnResult result;
    auto refuse = [&](const FGameplayTag& reason, const FGameplayTag& rule){
        result.failReason = reason;
        result.ruleTag = rule;
        SPAWN_LOG(Log, this, "spawn request %s refused: %s (%s)", *request.sourceTag.ToString(), *reason.ToString(), *rule.ToString());
        return result;
    };
    // 1. Authority.
    if(!isServer()){
        return refuse(T_Spawn_FailReason_NotServerAuthoritative, T_Spawn_Rule_Authority);
    }
    // 2. The units resolve to an AI class and a profile. A wave expands to its entries (minDaysPassed, sourceTagOverride).
    struct FUnitCount{
        FS_SpawnUnit unit;
        int32 count = 0;
        float delaySeconds = 0.0f;
        FGameplayTag sourceTag;
    };
    TArray<FUnitCount> units;
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    const int32 dayShift = difficulty != nullptr ? difficulty->lateGameSpawnDayShift : 0;
    if(request.wave != nullptr){
        for(const FS_SpawnWaveEntry& entry : request.wave->entries){
            const bool hostile = isUnitHostile(entry.unit);
            const int64 firstDay = FMath::Max<int64>(0, static_cast<int64>(entry.minDaysPassed) - (hostile ? dayShift : 0));
            if(firstDay > getDaysPassed()){
                continue;
            }
            units.Add({entry.unit, entry.count, entry.delaySeconds, entry.sourceTagOverride.IsValid() ? entry.sourceTagOverride : request.sourceTag});
        }
    }else{
        units.Add({request.unit, FMath::Max(1, request.count), 0.0f, request.sourceTag});
    }
    if(units.Num() == 0){
        return refuse(T_Spawn_FailReason_InvalidActorClass, T_Spawn_Rule_SpawnPoint);
    }
    for(const FUnitCount& entry : units){
        if(resolveUnitClass(entry.unit) == nullptr || entry.unit.profile.LoadSynchronous() == nullptr){
            return refuse(T_Spawn_FailReason_InvalidActorClass, T_Spawn_Rule_SpawnPoint);
        }
    }
    // 3. Difficulty (3.7): no hostile spawn while enemiesExist is false.
    const bool enemiesExist = difficulty == nullptr || difficulty->enemiesExist;
    for(const FUnitCount& entry : units){
        if(!enemiesExist && isUnitHostile(entry.unit)){
            return refuse(T_Spawn_FailReason_NotAllowedOnDifficulty, T_Spawn_Rule_Difficulty);
        }
    }
    // Count scaling (3.7): hostile World requests and waves, never Guard, FriendlyNPC or dev.
    const float countMultiplier = difficulty != nullptr ? difficulty->enemyCountMultiplier : 1.0f;
    int32 total = 0;
    for(FUnitCount& entry : units){
        const bool scales = !request.isDevRequest && entry.sourceTag == T_Spawn_Source_World && isUnitHostile(entry.unit);
        if(scales){
            entry.count = scaleCount(entry.count, countMultiplier);
        }
        total += entry.count;
    }
    // 4. Budget and cap, ambient requests only (Dungeon, EnemyZone, Guard and FriendlyNPC skip both, S5-F04, problem 46).
    const bool isAmbient = request.sourceTag == T_Spawn_Source_World && !request.isDevRequest;
    if(isAmbient){
        const UDA_SpawnWaveDefinition* wave = request.wave != nullptr ? request.wave.Get() : findWave(request.populationGroupTag);
        if(wave != nullptr && getActivePopulationCount(request.populationGroupTag) + total > getScaledBudget(*wave)){
            if(!exhaustedGroups.Contains(request.populationGroupTag)){
                exhaustedGroups.Add(request.populationGroupTag);
                FS_SpawnBudgetMessage message;
                message.populationGroupTag = request.populationGroupTag;
                message.alive = getActivePopulationCount(request.populationGroupTag);
                message.budget = getScaledBudget(*wave);
                SpawnMessages::raise(this, T_Spawn_BudgetExhausted, message);
            }
            return refuse(T_Spawn_FailReason_PopulationBudgetExceeded, T_Spawn_Rule_Budget);
        }
        if(getAmbientTotal() + total > getScaledCap()){
            return refuse(T_Spawn_FailReason_GlobalCapReached, T_Spawn_Rule_GlobalCap);
        }
    }
    // 5. A place for each actor: the fixed transform, or eligible spawn points.
    TArray<ASpawnPoint*> points;
    if(!request.hasTransform){
        bool anyCooling = false;
        points = findEligiblePoints(request.sourceTag, request.populationGroupTag, request.contextData.zoneId, anyCooling);
        if(points.Num() < total){
            return refuse(anyCooling ? T_Spawn_FailReason_SpawnPointOnCooldown : T_Spawn_FailReason_NoEligibleSpawnPoint, T_Spawn_Rule_SpawnPoint);
        }
    }
    // 6. canSpawnAt for each place (validate first, then change).
    const float minDistance = (request.isDevRequest || request.sourceTag == T_Spawn_Source_FriendlyNPC) ? 0.0f : USpawnSettings::get()->minPlayerDistanceCm;
    int32 placeIndex = 0;
    for(const FUnitCount& entry : units){
        float halfHeight = 0.0f;
        float radius = 0.0f;
        getUnitCapsule(entry.unit, halfHeight, radius);
        for(int32 copy = 0; copy < entry.count; copy++){
            const FVector location = request.hasTransform ? request.transform.GetLocation() : points[placeIndex]->GetActorLocation();
            FGameplayTag failReason;
            if(!canSpawnAt(location, halfHeight, radius, minDistance, failReason)){
                return refuse(failReason, T_Spawn_Rule_CanSpawnAt);
            }
            placeIndex++;
        }
    }
    // Accept: reserve, assign ids, queue.
    const double now = GetWorld()->GetTimeSeconds();
    placeIndex = 0;
    for(const FUnitCount& entry : units){
        for(int32 copy = 0; copy < entry.count; copy++){
            FS_PendingCreation pending;
            pending.unit = entry.unit;
            pending.groupTag = request.populationGroupTag;
            pending.isDev = request.isDevRequest;
            pending.notBeforeTime = now + entry.delaySeconds;
            pending.minPlayerDistanceCm = minDistance;
            pending.owner = isAmbient ? E_SpawnCreationOwner::Ambient : E_SpawnCreationOwner::Plain;
            if(request.hasTransform){
                pending.transform = request.transform;
            }else{
                ASpawnPoint* point = points[placeIndex];
                point->reserve();
                pending.transform = point->GetActorTransform();
                pending.spawnPointId = point->spawnPointId;
            }
            const FGuid wantedId = (total == 1) ? request.contextData.npcId : FGuid();
            pending.context = makeContext(entry.unit, entry.sourceTag, request.contextData.zoneId, wantedId, request.contextData.guardPointIndex);
            if(request.contextData.dutyTag.IsValid()){
                pending.context.dutyTag = request.contextData.dutyTag;
            }
            result.assignedIds.Add(pending.context.npcId);
            pushCreation(pending);
            placeIndex++;
        }
    }
    result.acceptedCount = result.assignedIds.Num();
    SPAWN_LOG(Log, this, "spawn request %s accepted: %d actor(s)%s", *request.sourceTag.ToString(), result.acceptedCount, request.isDevRequest ? TEXT(" (dev)") : TEXT(""));
    return result;
}

void USpawnSubsystem::pushCreation(const FS_PendingCreation& pending){
    creationQueue.Add(pending);
    kickQueue();
}

void USpawnSubsystem::kickQueue(){
    UWorld* world = GetWorld();
    if(world == nullptr || isQueueArmed || creationQueue.Num() == 0){
        return;
    }
    isQueueArmed = true;
    world->GetTimerManager().SetTimerForNextTick(this, &USpawnSubsystem::processCreationQueue);
}

bool USpawnSubsystem::isQueued(const FGuid& npcId) const{
    return creationQueue.ContainsByPredicate([&npcId](const FS_PendingCreation& pending){
        return pending.context.npcId == npcId;
    });
}

void USpawnSubsystem::processCreationQueue(){
    isQueueArmed = false;
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const double now = world->GetTimeSeconds();
    int32 created = 0;
    for(int32 index = 0; index < creationQueue.Num() && created < USpawnSettings::get()->maxCreationsPerFrame;){
        if(creationQueue[index].notBeforeTime > now){
            index++;   // a delayed wave entry
            continue;
        }
        const FS_PendingCreation pending = creationQueue[index];
        creationQueue.RemoveAt(index);
        float halfHeight = 0.0f;
        float radius = 0.0f;
        getUnitCapsule(pending.unit, halfHeight, radius);
        FGameplayTag failReason;
        if(!canSpawnAt(pending.transform.GetLocation(), halfHeight, radius, pending.minPlayerDistanceCm, failReason)){
            handleCreationFailed(pending, failReason);   // AreaNotLoaded: the owner keeps it waiting
            continue;
        }
        UClass* actorClass = resolveUnitClass(pending.unit);
        UDA_NPCProfile* profile = pending.unit.profile.LoadSynchronous();
        ABaseAICharacter* actor = actorClass != nullptr ? world->SpawnActorDeferred<ABaseAICharacter>(actorClass, pending.transform, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding) : nullptr;
        if(actor == nullptr){
            handleCreationFailed(pending, T_Spawn_FailReason_LocationBlocked.GetTag());
            continue;
        }
        IBPI_SpawnLifecycle::Execute_onPreSpawn(actor, pending.context, profile);   // profile, ids, isSpawnPending (B12 Step 4)
        actor->FinishSpawning(pending.transform);
        if(!IsValid(actor)){
            handleCreationFailed(pending, T_Spawn_FailReason_LocationBlocked.GetTag());   // destroyed by the collision handling (problem 55)
            continue;
        }
        IBPI_SpawnLifecycle::Execute_onPostSpawn(actor, pending.context);   // B12 initializeFromSpawn
        if(!IsValid(actor) || actor->IsActorBeingDestroyed()){
            handleCreationFailed(pending, T_Spawn_FailReason_NotAllowedOnDifficulty.GetTag());   // B12 removed it (Peaceful, a retired copy)
            continue;
        }
        trackActor(actor, pending.context.sourceTag, pending.groupTag, findSpawnPoint(pending.spawnPointId), pending.isDev);
        afterCreated(pending, actor);
        FS_SpawnActorMessage message;
        message.actor = actor;
        message.sourceTag = pending.context.sourceTag;
        message.populationGroupTag = pending.groupTag;
        message.npcId = pending.context.npcId;
        SpawnMessages::raise(this, T_Spawn_ActorSpawned, message);
        created++;
    }
    if(created > 0){
        SPAWN_LOG(Log, this, "creation queue: %d created, %d waiting", created, creationQueue.Num());
    }
    kickQueue();
}

void USpawnSubsystem::handleCreationFailed(const FS_PendingCreation& pending, const FGameplayTag& failReason){
    if(ASpawnPoint* point = findSpawnPoint(pending.spawnPointId)){
        point->releaseReservation();   // a Reserved point whose creation failed returns to Idle
    }
    // Residents and friendly NPCs stay in their records with no actor: stream-in, the next day or the low-rate timer retries them.
    const ELogVerbosity::Type verbosity = failReason == T_Spawn_FailReason_AreaNotLoaded ? ELogVerbosity::Verbose : ELogVerbosity::Log;
    if(verbosity == ELogVerbosity::Verbose){
        SPAWN_LOG(Verbose, this, "creation of %s waits: %s", *pending.context.npcId.ToString(), *failReason.ToString());
    }else{
        SPAWN_LOG(Log, this, "creation of %s (%s) failed: %s", *pending.context.npcId.ToString(), *pending.context.sourceTag.ToString(), *failReason.ToString());
    }
}

// ===========================================================================================================================
// Budgets (Step 8)
// ===========================================================================================================================

TArray<FVector> USpawnSubsystem::getPlayerLocations() const{
    if(hasPlayerLocationsOverride){
        return playerLocationsOverride;
    }
    TArray<FVector> locations;
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    if(gameState != nullptr){
        for(const TObjectPtr<APlayerState>& player : gameState->PlayerArray){
            const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
            if(pawn != nullptr){
                locations.Add(pawn->GetActorLocation());
            }
        }
    }
    return locations;
}

int32 USpawnSubsystem::getPlayerCount() const{
    if(playerCountOverride > 0){
        return playerCountOverride;
    }
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return FMath::Max(1, gameState != nullptr ? gameState->PlayerArray.Num() : 1);   // PROPOSED: every connected player counts
}

float USpawnSubsystem::multiplierFromTable(const UDataTable* table, int32 playerCount){
    const int32 clamped = FMath::Clamp(playerCount, 1, 8);
    if(table != nullptr){
        for(const TPair<FName, uint8*>& row : table->GetRowMap()){
            const FS_PlayerCountScalingRow* scaling = reinterpret_cast<const FS_PlayerCountScalingRow*>(row.Value);
            if(scaling != nullptr && scaling->playerCount == clamped){
                return FMath::Max(1.0f, scaling->multiplier);
            }
        }
    }
    return 1.0f + (clamped - 1) * (3.0f / 7.0f);   // 3.8: 1 = x1, 8 = x4, a straight line (the table's own values when it is missing)
}

float USpawnSubsystem::getPlayerCountMultiplier() const{
    return playerMultiplier;
}

void USpawnSubsystem::recomputePlayerScaling(){
    const float previousCap = static_cast<float>(getScaledCap());
    playerMultiplier = multiplierFromTable(USpawnSettings::get()->playerCountScaling.LoadSynchronous(), getPlayerCount());
    if(worldReady && getScaledCap() < previousCap){
        trimToCap();   // a player left
    }
}

void USpawnSubsystem::setPlayerCountOverride(int32 count){
    playerCountOverride = FMath::Max(0, count);
    recomputePlayerScaling();
}

int32 USpawnSubsystem::getScaledBudget(const UDA_SpawnWaveDefinition& wave) const{
    const float scaled = wave.scalingMode == E_PopulationScalingMode::PerPlayerCount ? wave.maxAlive * playerMultiplier : static_cast<float>(wave.maxAlive);
    return FMath::Max(1, FMath::FloorToInt(scaled));
}

int32 USpawnSubsystem::getScaledCap() const{
    return FMath::Max(1, FMath::FloorToInt(USpawnSettings::get()->globalCap * playerMultiplier));   // S5-F25
}

int32 USpawnSubsystem::getAmbientTotal() const{
    int32 total = 0;
    if(const TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(T_Spawn_Source_World)){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            total += (actor.IsValid() && !devActors.Contains(actor)) ? 1 : 0;
        }
    }
    return total;   // only ambient actors count against the cap (3.14, problem 28)
}

// ===========================================================================================================================
// Despawning (Step 16)
// ===========================================================================================================================

FGameplayTag USpawnSubsystem::despawnActor(AActor* actor, E_SpawnDespawnReason reason){
    if(actor == nullptr || !sourceOfActor.Contains(actor)){
        return T_Spawn_FailReason_InvalidActorClass.GetTag();   // only actors in R14's books
    }
    if(actor->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass()) && IBPI_DialogueNpc::Execute_getTalkingPlayer(actor) != nullptr){
        SPAWN_LOG(Log, this, "%s not despawned: in a conversation", *actor->GetName());
        return T_Spawn_FailReason_TalkLocked.GetTag();   // problem 38
    }
    if(actor->GetClass()->ImplementsInterface(UBPI_SpawnLifecycle::StaticClass())){
        IBPI_SpawnLifecycle::Execute_onPreDespawn(actor, reason);
    }
    FS_SpawnActorMessage message;
    message.actor = actor;
    message.sourceTag = getSourceOf(actor);
    message.reason = reason;
    if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor)){
        message.npcId = character->getNpcId();
    }
    SpawnMessages::raise(this, T_Spawn_ActorDespawned, message);
    SPAWN_LOG(Verbose, this, "%s despawned (%s)", *actor->GetName(), *UEnum::GetValueAsString(reason));
    actor->Destroy();   // OnEndPlay updates the books and cools the point down
    return FGameplayTag();
}

int32 USpawnSubsystem::despawnAllForSource(const FGameplayTag& sourceTag){
    TArray<AActor*> actors;
    if(const TSet<TWeakObjectPtr<AActor>>* set = activeBySource.Find(sourceTag)){
        for(const TWeakObjectPtr<AActor>& actor : *set){
            if(actor.IsValid()){
                actors.Add(actor.Get());
            }
        }
    }
    int32 removed = 0;
    for(AActor* actor : actors){
        removed += despawnActor(actor, E_SpawnDespawnReason::SourceCleared).IsValid() ? 0 : 1;
    }
    SPAWN_LOG(Log, this, "despawned %d of %d actor(s) of %s", removed, actors.Num(), *sourceTag.ToString());
    return removed;
}

// ===========================================================================================================================
// Difficulty (Step 15) and data
// ===========================================================================================================================

void USpawnSubsystem::onDifficultyChanged(){
    if(!isServer()){
        return;
    }
    // A53: nothing already spawned changes and no running timer moves; later requests read the new profile. Stuck points reset (Q4).
    int32 reset = 0;
    for(ASpawnPoint* point : getRegisteredPoints()){
        const bool isStuckReservation = point->getState() == E_SpawnPointState::Reserved && !creationQueue.ContainsByPredicate([point](const FS_PendingCreation& pending){
            return pending.spawnPointId == point->spawnPointId;
        });
        if(isStuckReservation || point->getState() == E_SpawnPointState::Disabled){
            point->resetSpawner();
            reset++;
        }
    }
    SPAWN_LOG(Log, this, "difficulty changed: later spawns read the new profile, %d spawn point(s) reset", reset);
}

const UDifficultyProfile* USpawnSubsystem::getDifficultyProfile() const{
    if(difficultyOverride != nullptr){
        return difficultyOverride;
    }
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    const UDifficultyProfile* profile = difficulty != nullptr ? difficulty->getProfile() : nullptr;
    if(profile == nullptr){
        if(!warnedNoDifficulty){
            warnedNoDifficulty = true;
            SPAWN_LOG(Warning, this, "no difficulty profile loaded: Spawn uses the profile class defaults");
        }
        return GetDefault<UDifficultyProfile>();
    }
    return profile;
}

int64 USpawnSubsystem::getDaysPassed() const{
    if(daysPassedOverride >= 0){
        return daysPassedOverride;
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? time->getDaysPassed() : 0;
}

void USpawnSubsystem::ensureDataLoaded() const{
    if(isDataLoaded){
        return;
    }
    isDataLoaded = true;
    if(UAssetManager* manager = UAssetManager::GetIfInitialized()){
        TArray<FPrimaryAssetId> ids;
        manager->GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("ZoneGarrison")), ids);
        for(const FPrimaryAssetId& id : ids){
            if(const UDA_ZoneGarrison* garrison = Cast<UDA_ZoneGarrison>(manager->GetPrimaryAssetPath(id).TryLoad())){
                garrisons.Add(garrison);
            }
        }
        ids.Reset();
        manager->GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("SpawnWaveDefinition")), ids);
        for(const FPrimaryAssetId& id : ids){
            if(const UDA_SpawnWaveDefinition* wave = Cast<UDA_SpawnWaveDefinition>(manager->GetPrimaryAssetPath(id).TryLoad())){
                waves.Add(wave);
            }
        }
    }
    const UWorld* world = GetWorld();
    const FName mapName = world != nullptr ? FName(*UWorld::RemovePIEPrefix(world->GetOutermost()->GetName())) : NAME_None;
    for(const TSoftObjectPtr<UDA_FriendlyNPCRoster>& soft : USpawnSettings::get()->friendlyRosters){
        const UDA_FriendlyNPCRoster* candidate = soft.LoadSynchronous();
        if(candidate != nullptr && candidate->mapName == mapName){
            roster = candidate;
        }
    }
    for(const TSoftObjectPtr<UDA_SpawnPointIndex>& soft : USpawnSettings::get()->spawnPointIndexes){
        const UDA_SpawnPointIndex* candidate = soft.LoadSynchronous();
        if(candidate != nullptr && candidate->mapName == mapName){
            pointIndex = candidate;
        }
    }
}

const UDA_ZoneGarrison* USpawnSubsystem::findGarrison(FName zoneId) const{
    ensureDataLoaded();
    for(const TObjectPtr<const UDA_ZoneGarrison>& garrison : garrisons){
        if(garrison != nullptr && garrison->zoneId == zoneId){
            return garrison;
        }
    }
    return nullptr;
}

const UDA_SpawnWaveDefinition* USpawnSubsystem::findWave(const FGameplayTag& populationGroupTag) const{
    ensureDataLoaded();
    for(const TObjectPtr<const UDA_SpawnWaveDefinition>& wave : waves){
        if(wave != nullptr && wave->populationGroupTag == populationGroupTag){
            return wave;
        }
    }
    return nullptr;
}

TArray<const UDA_ZoneGarrison*> USpawnSubsystem::getGarrisons() const{
    ensureDataLoaded();
    TArray<const UDA_ZoneGarrison*> result;
    for(const TObjectPtr<const UDA_ZoneGarrison>& garrison : garrisons){
        if(garrison != nullptr){
            result.Add(garrison);
        }
    }
    return result;
}

TArray<const UDA_SpawnWaveDefinition*> USpawnSubsystem::getWaves() const{
    ensureDataLoaded();
    TArray<const UDA_SpawnWaveDefinition*> result;
    for(const TObjectPtr<const UDA_SpawnWaveDefinition>& wave : waves){
        if(wave != nullptr){
            result.Add(wave);
        }
    }
    return result;
}

const UDA_FriendlyNPCRoster* USpawnSubsystem::getRoster() const{
    ensureDataLoaded();
    return roster;
}

const UDA_SpawnPointIndex* USpawnSubsystem::getPointIndex() const{
    ensureDataLoaded();
    return pointIndex;
}

// ===========================================================================================================================
// Timers
// ===========================================================================================================================

void USpawnSubsystem::updateTimers(){
    UWorld* world = GetWorld();
    if(world == nullptr || !worldReady){
        return;
    }
    FTimerManager& timers = world->GetTimerManager();
    // The low-rate timer: due friendly NPCs and players near a waiting re-garrison (problems 16, 27).
    bool needsPending = false;
    for(const FS_RegarrisonTimer& timer : regarrisonTimers){
        needsPending |= timer.waitingForPlayers;
    }
    for(const TPair<FGuid, FS_SpawnedFriendly>& pair : friendlyManifest){
        needsPending |= !pair.Value.actor.IsValid();
    }
    for(const FS_NPCRespawnRecord& record : respawnRecords){
        needsPending |= !record.never && record.sleepsRemaining <= 0;
    }
    if(needsPending && !timers.IsTimerActive(pendingTimer)){
        timers.SetTimer(pendingTimer, this, &USpawnSubsystem::onPendingTimer, USpawnSettings::get()->pendingCheckSeconds, true);
    }else if(!needsPending){
        timers.ClearTimer(pendingTimer);
    }
    // The distance timer: ambient actors and R14 friendly NPCs (problem 31).
    const bool needsDistance = countForSource(T_Spawn_Source_World) > 0 || friendlyManifest.Num() > 0;
    if(needsDistance && !timers.IsTimerActive(distanceTimer)){
        timers.SetTimer(distanceTimer, this, &USpawnSubsystem::onDistanceTimer, USpawnSettings::get()->ambientDistanceCheckSeconds, true);
    }else if(!needsDistance){
        timers.ClearTimer(distanceTimer);
    }
}

void USpawnSubsystem::onPendingTimer(){
    for(FS_RegarrisonTimer& timer : regarrisonTimers){
        if(timer.waitingForPlayers){
            runRegarrisonTimer(timer, false);
        }
    }
    regarrisonTimers.RemoveAll([](const FS_RegarrisonTimer& timer){
        return timer.zoneId.IsNone();   // filled timers are cleared by runRegarrisonTimer
    });
    runDueRespawns();
    createWaitingFriendlies();
    updateTimers();
}

void USpawnSubsystem::onDistanceTimer(){
    runDistanceCheck();
    updateTimers();
}

// ===========================================================================================================================
// Tests
// ===========================================================================================================================

void USpawnSubsystem::resetForTest(){
    registeredPoints.Reset();
    activeBySource.Reset();
    activeByGroup.Reset();
    sourceOfActor.Reset();
    groupOfActor.Reset();
    pointOfActor.Reset();
    devActors.Reset();
    exhaustedGroups.Reset();
    creationQueue.Reset();
    regarrisonTimers.Reset();
    respawnRecords.Reset();
    foundPlaces.Reset();
    manifest.Reset();
    friendlyManifest.Reset();
    spawnedFriendlyIds.Reset();
    peacefulStartDone = false;
    worldReady = false;
    lastHandledDay = -1;
    garrisons.Reset();
    waves.Reset();
    roster = nullptr;
    pointIndex = nullptr;
    isDataLoaded = true;   // tests register their own data
    playerMultiplier = 1.0f;
}

void USpawnSubsystem::setDifficultyProfileOverrideForTest(const UDifficultyProfile* profile){
    difficultyOverride = profile;
}

void USpawnSubsystem::registerGarrisonForTest(const UDA_ZoneGarrison* garrison){
    garrisons.Add(garrison);
}

void USpawnSubsystem::registerWaveForTest(const UDA_SpawnWaveDefinition* wave){
    waves.Add(wave);
}

void USpawnSubsystem::setRosterForTest(const UDA_FriendlyNPCRoster* newRoster){
    roster = newRoster;
}

void USpawnSubsystem::setPointIndexForTest(const UDA_SpawnPointIndex* index){
    pointIndex = index;
}
