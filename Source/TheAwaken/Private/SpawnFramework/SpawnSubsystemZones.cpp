// Private/SpawnFramework/SpawnSubsystemZones.cpp
// Doc R14 guide Steps 10 to 13: the resident manifest, streaming, the first garrison, re-garrison timers, guards and dungeons.
#include "SpawnFramework/SpawnSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/USpawnSettings.h"
#include "SpawnFramework/DA_ZoneGarrison.h"
#include "SpawnFramework/DA_SpawnPointIndex.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "NavigationSystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

// ===========================================================================================================================
// The manifest and streaming (Step 10)
// ===========================================================================================================================

FGameplayTag USpawnSubsystem::sourceForZone(FName zoneId) const{
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    return (garrison != nullptr && !garrison->dungeonId.IsNone()) ? T_Spawn_Source_Dungeon.GetTag() : T_Spawn_Source_EnemyZone.GetTag();
}

TArray<FS_SpawnedResident> USpawnSubsystem::planResidents(FName zoneId, const FGameplayTag& sourceTag, const FS_GarrisonStage& stage, float countMultiplier) const{
    // Posts from the baked index (an unloaded zone has posts too), plus loaded Resident points the index does not know (an unbaked map).
    struct FPost{
        FGuid spawnPointId;
        FTransform transform;
    };
    TArray<FPost> posts;
    if(const UDA_SpawnPointIndex* index = getPointIndex()){
        for(const FS_SpawnPointIndexRow& row : index->rows){
            if(row.zoneId == zoneId && row.kind == E_SpawnPointKind::Resident){
                posts.Add({row.spawnPointId, row.transform});
            }
        }
    }
    for(const ASpawnPoint* point : getRegisteredPoints()){
        const bool known = posts.ContainsByPredicate([point](const FPost& post){
            return post.spawnPointId == point->spawnPointId;
        });
        if(!known && point->zoneId == zoneId && point->kind == E_SpawnPointKind::Resident){
            posts.Add({point->spawnPointId, point->GetActorTransform()});
        }
    }
    posts.Sort([](const FPost& first, const FPost& second){
        return first.spawnPointId < second.spawnPointId;
    });
    TArray<FS_SpawnedResident> residents;
    if(posts.Num() == 0){
        SPAWN_LOG(Error, this, "zone %s has garrison data but no Resident spawn point (problem 15)", *zoneId.ToString());
        return residents;
    }
    const float ringRadius = USpawnSettings::get()->residentRingRadiusCm;
    int32 postIndex = 0;
    for(const FS_GarrisonEntry& entry : stage.entries){
        const int32 count = scaleCount(entry.count, countMultiplier);   // the only place a garrison count is scaled
        for(int32 copy = 0; copy < count; copy++){
            const FPost& post = posts[postIndex % posts.Num()];
            const int32 round = postIndex / posts.Num();
            FS_SpawnedResident resident;
            resident.zoneId = zoneId;
            resident.sourceTag = sourceTag;
            resident.unit = entry.unit;
            resident.spawnPointId = post.spawnPointId;
            if(round > 0){
                // PROPOSED: the second and later residents of a post stand on a small ring around it; only the first ties to the point.
                resident.hasFreeTransform = true;
                resident.freeTransform = FTransform(post.transform.GetRotation(), post.transform.GetLocation() + slotOffset(round - 1, ringRadius));
            }
            residents.Add(resident);
            postIndex++;
        }
    }
    return residents;
}

bool USpawnSubsystem::getPostTransform(const FS_SpawnedResident& resident, FTransform& outTransform) const{
    if(resident.hasFreeTransform){
        outTransform = resident.freeTransform;
        return true;
    }
    if(const ASpawnPoint* point = findSpawnPoint(resident.spawnPointId)){
        outTransform = point->GetActorTransform();
        return true;
    }
    if(const UDA_SpawnPointIndex* index = getPointIndex()){
        if(const FS_SpawnPointIndexRow* row = index->findRow(resident.spawnPointId)){
            outTransform = row->transform;
            return true;
        }
    }
    return false;
}

void USpawnSubsystem::queueResident(FS_SpawnedResident& resident){
    if(resident.actor.IsValid() || isQueued(resident.npcId) || !isPointRegistered(resident.spawnPointId)){
        return;   // has its actor, already queued, or its post is not loaded (created when the point registers)
    }
    FTransform transform;
    if(!getPostTransform(resident, transform)){
        return;
    }
    FS_PendingCreation pending;
    pending.unit = resident.unit;
    pending.transform = transform;
    pending.owner = E_SpawnCreationOwner::Resident;
    pending.notBeforeTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    // Guards keep their own minimum; a resident re-created at its post on stream-in does not wait for players to leave (its post is fixed).
    pending.minPlayerDistanceCm = resident.sourceTag == T_Spawn_Source_Guard ? USpawnSettings::get()->guardMinDistanceCm : 0.0f;
    pending.context = makeContext(resident.unit, resident.sourceTag, resident.zoneId, resident.npcId, resident.guardPointIndex);
    if(!resident.hasFreeTransform){
        ASpawnPoint* point = findSpawnPoint(resident.spawnPointId);
        if(point != nullptr && point->reserve()){
            pending.spawnPointId = point->spawnPointId;   // only the first resident of a post ties to it (problem 51)
        }
    }
    pushCreation(pending);
}

void USpawnSubsystem::queueManifestCreations(FName zoneId){
    if(!worldReady){
        return;
    }
    for(TPair<FGuid, FS_SpawnedResident>& pair : manifest){
        if(pair.Value.zoneId == zoneId){
            queueResident(pair.Value);
        }
    }
}

void USpawnSubsystem::afterCreated(const FS_PendingCreation& pending, ABaseAICharacter* actor){
    const FGuid& npcId = pending.context.npcId;
    if(pending.owner == E_SpawnCreationOwner::Resident){
        if(FS_SpawnedResident* resident = manifest.Find(npcId)){
            resident->actor = actor;
        }
    }else if(pending.owner == E_SpawnCreationOwner::Friendly){
        if(FS_SpawnedFriendly* friendly = friendlyManifest.Find(npcId)){
            friendly->actor = actor;
        }
        const int32 removed = respawnRecords.RemoveAll([&npcId](const FS_NPCRespawnRecord& record){
            return record.npcId == npcId;   // removed only now: a failed creation keeps the record due (Step 14 item 4.5)
        });
        spawnedFriendlyIds.Add(npcId);
        SPAWN_LOG(Log, this, "friendly NPC %s %s at %s", *npcId.ToString(), removed > 0 ? TEXT("respawned") : TEXT("created"), *actor->GetActorLocation().ToCompactString());
    }
    updateTimers();
}

void USpawnSubsystem::despawnManifestResident(const FGuid& npcId, E_SpawnDespawnReason reason){
    FS_SpawnedResident* resident = manifest.Find(npcId);
    if(resident == nullptr){
        return;
    }
    if(AActor* actor = resident->actor.Get()){
        despawnActor(actor, reason);
    }
    creationQueue.RemoveAll([&npcId](const FS_PendingCreation& pending){
        return pending.context.npcId == npcId;
    });
    manifest.Remove(npcId);
}

void USpawnSubsystem::recreateResidents_Implementation(FName zoneId, const TMap<FGuid, int32>& residentGuardPoints){
    if(!worldReady){
        // B12 calls this at the end of its AI.Zones restore (row 5), before R14's own restore (row 5b): Step 17 does the work.
        SPAWN_LOG(Verbose, this, "recreateResidents %s ignored before the world is restored", *zoneId.ToString());
        return;
    }
    for(const TPair<FGuid, int32>& pair : residentGuardPoints){
        if(FS_SpawnedResident* resident = manifest.Find(pair.Key)){
            queueResident(*resident);
        }else{
            SPAWN_LOG(Warning, this, "recreateResidents: %s of zone %s is not in R14's manifest", *pair.Key.ToString(), *zoneId.ToString());
        }
    }
}

// ===========================================================================================================================
// fillZone and the first garrison (Step 10)
// ===========================================================================================================================

E_FillResult USpawnSubsystem::fillZone(FName zoneId, const FGameplayTag& sourceTag, bool isRegarrison){
    UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    if(!isServer() || zones == nullptr || garrison == nullptr || difficulty == nullptr || !difficulty->enemiesExist){
        return E_FillResult::Refused;   // Peaceful: every garrison unit is hostile (3.7)
    }
    const FS_GarrisonStage* stage = garrison->activeStage(getDaysPassed(), difficulty->lateGameSpawnDayShift);
    if(stage == nullptr){
        return E_FillResult::NothingYet;   // the caller keeps its timer (S5-F30)
    }
    for(const FS_GarrisonEntry& entry : stage->entries){
        if(resolveUnitClass(entry.unit) == nullptr || entry.unit.profile.LoadSynchronous() == nullptr){
            SPAWN_LOG(Warning, this, "zone %s: a garrison entry has no AI class or profile", *zoneId.ToString());
            return E_FillResult::Refused;
        }
    }
    TArray<FS_SpawnedResident> residents = planResidents(zoneId, sourceTag, *stage, difficulty->enemyCountMultiplier);
    if(residents.Num() == 0){
        return E_FillResult::Refused;
    }
    // Validate first (S5-F03): only posts whose point is registered can be checked; the others are record-only.
    for(const FS_SpawnedResident& resident : residents){
        FTransform transform;
        if(!isPointRegistered(resident.spawnPointId) || !getPostTransform(resident, transform)){
            continue;
        }
        float halfHeight = 0.0f;
        float radius = 0.0f;
        getUnitCapsule(resident.unit, halfHeight, radius);
        FGameplayTag failReason;
        if(!canSpawnAt(transform.GetLocation(), halfHeight, radius, USpawnSettings::get()->minPlayerDistanceCm, failReason)){
            SPAWN_LOG(Log, this, "zone %s not filled: %s (CanSpawnAt)", *zoneId.ToString(), *failReason.ToString());
            return E_FillResult::Refused;   // nothing changed; the caller keeps the zone cleared and retries
        }
    }
    if(isRegarrison){
        for(const FGuid& lostId : zones->beginRegarrison(zoneId)){   // B12 empties dead and lost (S5-F09)
            despawnManifestResident(lostId, E_SpawnDespawnReason::SourceCleared);   // problem 47
        }
    }
    TMap<FGuid, int32> pending;
    int32 loaded = 0;
    for(FS_SpawnedResident& resident : residents){
        resident.npcId = FGuid::NewGuid();   // kind 2, at acceptance (S5-F09)
        pending.Add(resident.npcId, INDEX_NONE);
        loaded += isPointRegistered(resident.spawnPointId) ? 1 : 0;
        manifest.Add(resident.npcId, resident);
    }
    zones->addPendingResidents(zoneId, pending);   // the zone is occupied before any actor exists (S5-F05)
    queueManifestCreations(zoneId);                // only residents whose point is registered; the rest at stream-in
    SPAWN_LOG(Log, this, "zone %s %s: %d resident(s), %d created now, %d record only", *zoneId.ToString(), isRegarrison ? TEXT("re-garrisoned") : TEXT("filled"),
        residents.Num(), loaded, residents.Num() - loaded);
    return E_FillResult::Filled;
}

void USpawnSubsystem::fillFirstGarrisons(){
    const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    if(!worldReady || zones == nullptr || difficulty == nullptr || !difficulty->enemiesExist){
        return;   // on Peaceful nothing is filled
    }
    for(const UDA_ZoneGarrison* garrison : getGarrisons()){
        if(zones->getZoneState(garrison->zoneId) != E_ZoneState::Unoccupied){
            continue;
        }
        bool hasManifestResidents = false;
        for(const TPair<FGuid, FS_SpawnedResident>& pair : manifest){
            hasManifestResidents |= pair.Value.zoneId == garrison->zoneId;
        }
        if(hasManifestResidents){
            continue;   // already filled, waiting for B12 to confirm
        }
        fillZone(garrison->zoneId, sourceForZone(garrison->zoneId), false);   // NothingYet is tried again on the next day (S5-F30)
    }
}

// ===========================================================================================================================
// Re-garrison (Steps 11, 13)
// ===========================================================================================================================

bool USpawnSubsystem::canRegarrisonZone(FName zoneId) const{
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    if(garrison == nullptr){
        return false;
    }
    if(garrison->dungeonId.IsNone()){
        return garrison->canRegarrison;
    }
    // A dungeon: its DT_DungeonDefinition row's respawnsEnemies, found by the dungeonId field (B02 4.2).
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
    const FS_DungeonDefinitionRow* row = checkpoints != nullptr ? checkpoints->findDungeonRow(garrison->dungeonId) : nullptr;
    return row != nullptr && row->respawnsEnemies;
}

const FS_RegarrisonTimer* USpawnSubsystem::findTimer(FName zoneId) const{
    return regarrisonTimers.FindByPredicate([zoneId](const FS_RegarrisonTimer& timer){
        return timer.zoneId == zoneId;
    });
}

void USpawnSubsystem::handleZoneCleared(FName zoneId){
    if(isServer()){
        startRegarrison(zoneId);
    }
}

void USpawnSubsystem::startRegarrison(FName zoneId){
    if(findTimer(zoneId) != nullptr){
        return;   // S5-F08: guards never start, restart or reset a timer
    }
    if(!canRegarrisonZone(zoneId)){
        SPAWN_LOG(Log, this, "zone %s cleared: it does not re-garrison", *zoneId.ToString());
        return;   // a cleared dungeon with respawnsEnemies false stays cleared
    }
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    FS_RegarrisonTimer timer;
    timer.zoneId = zoneId;
    timer.dayCleared = getDaysPassed();
    timer.regarrisonDay = timer.dayCleared + garrison->regarrisonDays;
    regarrisonTimers.Add(timer);
    SPAWN_LOG(Log, this, "zone %s cleared on day %lld: re-garrison on day %lld", *zoneId.ToString(), timer.dayCleared, timer.regarrisonDay);
}

void USpawnSubsystem::runDueRegarrisons(int64 dayCount){
    for(FS_RegarrisonTimer& timer : regarrisonTimers){
        if(timer.regarrisonDay <= dayCount){
            runRegarrisonTimer(timer, false);   // due timers, and failedPlacement ones retried each day (S5-F03)
        }
    }
    regarrisonTimers.RemoveAll([](const FS_RegarrisonTimer& timer){
        return timer.zoneId.IsNone();
    });
    updateTimers();
}

bool USpawnSubsystem::forceRegarrison(FName zoneId){
    FS_RegarrisonTimer* timer = regarrisonTimers.FindByPredicate([zoneId](const FS_RegarrisonTimer& candidate){
        return candidate.zoneId == zoneId;
    });
    if(timer == nullptr){
        if(findGarrison(zoneId) == nullptr){
            return false;
        }
        FS_RegarrisonTimer added;
        added.zoneId = zoneId;
        added.dayCleared = getDaysPassed();
        regarrisonTimers.Add(added);
        timer = &regarrisonTimers.Last();
    }
    timer->regarrisonDay = getDaysPassed();
    runRegarrisonTimer(*timer, true);
    const bool filled = timer->zoneId.IsNone();
    regarrisonTimers.RemoveAll([](const FS_RegarrisonTimer& candidate){
        return candidate.zoneId.IsNone();
    });
    return filled;
}

void USpawnSubsystem::runRegarrisonTimer(FS_RegarrisonTimer& timer, bool ignorePlayers){
    bool hasCentre = false;
    const FVector centre = getZoneCentre(timer.zoneId, hasCentre);
    if(!ignorePlayers && hasCentre && isPlayerNear(centre, USpawnSettings::get()->regarrisonClearDistanceCm)){
        if(!timer.waitingForPlayers){
            SPAWN_LOG(Log, this, "re-garrison of %s waits: a player is near (%s)", *timer.zoneId.ToString(), *T_Spawn_Rule_RegarrisonWait.GetTag().ToString());
        }
        timer.waitingForPlayers = true;   // A87: a re-garrison waits until no player is near
        return;
    }
    timer.waitingForPlayers = false;
    const FName zoneId = timer.zoneId;
    const E_FillResult result = fillZone(zoneId, sourceForZone(zoneId), true);   // beginRegarrison only after the fill is valid
    if(result == E_FillResult::Filled){
        timer.zoneId = NAME_None;   // removed by the caller
        return;
    }
    timer.failedPlacement = true;   // keeps the zone cleared; retried on each Time.DayPassed and once when the last nearby player leaves
    SPAWN_LOG(Log, this, "re-garrison of %s not done (%s): retried on the next day", *zoneId.ToString(), *UEnum::GetValueAsString(result));
}

FVector USpawnSubsystem::getZoneCentre(FName zoneId, bool& found) const{
    FVector sum = FVector::ZeroVector;
    int32 count = 0;
    if(const UDA_SpawnPointIndex* index = getPointIndex()){
        for(const FS_SpawnPointIndexRow& row : index->rows){
            if(row.zoneId == zoneId){
                sum += row.transform.GetLocation();
                count++;
            }
        }
    }
    if(count == 0){
        for(const ASpawnPoint* point : getRegisteredPoints()){
            if(point->zoneId == zoneId){
                sum += point->GetActorLocation();
                count++;
            }
        }
    }
    found = count > 0;
    return found ? sum / count : FVector::ZeroVector;
}

bool USpawnSubsystem::isPlayerNear(const FVector& location, float distanceCm) const{
    const float squared = FMath::Square(distanceCm);
    for(const FVector& player : getPlayerLocations()){
        if(FVector::DistSquared(player, location) <= squared){
            return true;
        }
    }
    return false;
}

// ===========================================================================================================================
// Guards (Step 12)
// ===========================================================================================================================

bool USpawnSubsystem::hasPendingGuards(FName zoneId) const{
    const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
    const FS_ZoneRecord* record = zones != nullptr ? zones->findRecord(zoneId) : nullptr;
    if(record == nullptr){
        return false;
    }
    for(const TPair<FGuid, int32>& pending : record->pendingResidents){
        const FS_SpawnedResident* resident = manifest.Find(pending.Key);
        if(resident != nullptr && resident->sourceTag == T_Spawn_Source_Guard){
            return true;   // S5-F05: the first request's guards are already pending
        }
    }
    return false;
}

TArray<FS_SpawnUnit> USpawnSubsystem::buildGuardPool(FName zoneId) const{
    TArray<FS_SpawnUnit> pool;
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    if(garrison == nullptr || garrison->stages.Num() == 0){
        return pool;
    }
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    auto addFrom = [&pool](const FS_GarrisonStage& stage){
        for(const FS_GarrisonEntry& entry : stage.entries){
            if(entry.excludeFromGuards){
                continue;   // never a boss (S2-F18)
            }
            for(int32 copy = 0; copy < FMath::Max(1, entry.count); copy++){
                pool.Add(entry.unit);   // weighted by count; the day rules and count scaling do not apply (S2-F29)
            }
        }
    };
    if(const FS_GarrisonStage* stage = garrison->activeStage(getDaysPassed(), difficulty != nullptr ? difficulty->lateGameSpawnDayShift : 0)){
        addFrom(*stage);
    }
    if(pool.Num() == 0){
        addFrom(garrison->stages[0]);
    }
    return pool;
}

bool USpawnSubsystem::hasLineOfSight(const FVector& from, const APawn& playerPawn) const{
    const UWorld* world = GetWorld();
    if(world == nullptr || skipPlacementChecks){
        return true;
    }
    FVector eye;
    FRotator eyeRotation;
    playerPawn.GetActorEyesViewPoint(eye, eyeRotation);
    FHitResult hit;
    FCollisionQueryParams params(SCENE_QUERY_STAT(SpawnGuardSight), false, &playerPawn);
    const bool blocked = world->LineTraceSingleByChannel(hit, from + FVector(0.0f, 0.0f, 60.0f), eye, ECC_Visibility, params);
    return !blocked;
}

TArray<FS_GuardPlace> USpawnSubsystem::findGuardPlaces(FName zoneId, const FVector& around, const APawn& playerPawn, int32 count, float halfHeight, float radius) const{
    const USpawnSettings* settings = USpawnSettings::get();
    const FVector player = playerPawn.GetActorLocation();
    TArray<FS_GuardPlace> places;
    auto isFarFromOthers = [&places, radius](const FVector& location){
        for(const FS_GuardPlace& place : places){
            if(FVector::DistSquared2D(place.transform.GetLocation(), location) < FMath::Square(radius * 2.5f)){
                return false;
            }
        }
        return true;
    };
    auto passes = [&](const FVector& location, float maxDistance){
        FGameplayTag failReason;
        const float distance = FVector::Dist(location, player);
        return distance <= maxDistance && isFarFromOthers(location) && canSpawnAt(location, halfHeight, radius, settings->guardMinDistanceCm, failReason)
            && hasLineOfSight(location, playerPawn);
    };
    // The zone's Guard points, nearest to the arrival first.
    TArray<ASpawnPoint*> guardPoints;
    for(ASpawnPoint* point : getRegisteredPoints()){
        if(point->zoneId == zoneId && point->kind == E_SpawnPointKind::Guard){
            guardPoints.Add(point);
        }
    }
    guardPoints.Sort([&around](const ASpawnPoint& first, const ASpawnPoint& second){
        return FVector::DistSquared(first.GetActorLocation(), around) < FVector::DistSquared(second.GetActorLocation(), around);
    });
    for(ASpawnPoint* point : guardPoints){
        if(places.Num() >= count){
            return places;
        }
        if(point->isAvailable() && passes(point->GetActorLocation(), settings->guardMaxDistanceCm)){
            FS_GuardPlace place;
            place.transform = point->GetActorTransform();
            place.spawnPointId = point->spawnPointId;
            place.guardPointIndex = point->guardPointIndex;
            place.isOnPoint = true;
            places.Add(place);
        }
    }
    // The nearest Guard point of the zone (loaded or not): a ring guard is tied to it, so it streams and reloads with it (problem 50).
    auto nearestGuardPoint = [&](const FVector& location, FGuid& outId, int32& outIndex){
        float best = TNumericLimits<float>::Max();
        for(const ASpawnPoint* point : guardPoints){
            const float distance = FVector::DistSquared(point->GetActorLocation(), location);
            if(distance < best){
                best = distance;
                outId = point->spawnPointId;
                outIndex = point->guardPointIndex;
            }
        }
        if(const UDA_SpawnPointIndex* index = getPointIndex()){
            for(const FS_SpawnPointIndexRow& row : index->rows){
                const float distance = FVector::DistSquared(row.transform.GetLocation(), location);
                if(row.zoneId == zoneId && row.kind == E_SpawnPointKind::Guard && distance < best){
                    best = distance;
                    outId = row.spawnPointId;
                    outIndex = row.guardPointIndex;
                }
            }
        }
    };
    const UNavigationSystemV1* navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    auto addRing = [&](float ringRadius, float maxDistance){
        for(int32 angleIndex = 0; angleIndex < 8 && places.Num() < count; angleIndex++){
            const double angle = UE_DOUBLE_TWO_PI * angleIndex / 8.0;
            FVector location = around + FVector(FMath::Cos(angle), FMath::Sin(angle), 0.0) * ringRadius;
            FNavLocation projected;
            if(navigation != nullptr && navigation->ProjectPointToNavigation(location, projected, FVector(200.0f, 200.0f, 300.0f))){
                location = projected.Location + FVector(0.0f, 0.0f, halfHeight);
            }
            if(passes(location, maxDistance)){
                FS_GuardPlace place;
                place.transform = FTransform((player - location).GetSafeNormal2D().Rotation(), location);
                nearestGuardPoint(location, place.spawnPointId, place.guardPointIndex);
                places.Add(place);
            }
        }
    };
    if(places.Num() < count){
        addRing(settings->guardRingRadiusCm, settings->guardMaxDistanceCm);   // the fallback ring (S5-F03)
    }
    for(float ringRadius = settings->guardRingRadiusCm * 1.5f; places.Num() < count && ringRadius <= settings->guardRelaxedRadiusCm; ringRadius += settings->guardRingRadiusCm * 0.5f){
        addRing(ringRadius, settings->guardRelaxedRadiusCm);   // the relaxed ring: its only maximum is guardRelaxedRadiusCm
    }
    return places;
}

int32 USpawnSubsystem::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    // B02 already filtered dungeons, underwater checkpoints and a zone that is not clear, and read guardCount: R14 repeats none of it.
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
    if(!isServer() || pawn == nullptr || zones == nullptr || count <= 0 || hasPendingGuards(zoneId)){
        return 0;
    }
    const TArray<FS_SpawnUnit> types = buildGuardPool(zoneId);
    if(types.Num() == 0){
        SPAWN_LOG(Warning, this, "guards for zone %s: no guard-eligible garrison entry", *zoneId.ToString());
        return 0;
    }
    float halfHeight = 0.0f;
    float radius = 0.0f;
    getUnitCapsule(types[0], halfHeight, radius);
    const TArray<FS_GuardPlace> places = findGuardPlaces(zoneId, aroundLocation, *pawn, count, halfHeight, radius);
    TMap<FGuid, int32> pending;
    for(int32 index = 0; index < places.Num(); index++){
        FS_SpawnedResident resident;
        resident.npcId = FGuid::NewGuid();
        resident.zoneId = zoneId;
        resident.sourceTag = T_Spawn_Source_Guard;
        resident.unit = types[index % types.Num()];   // the mix follows the garrison's proportions
        resident.spawnPointId = places[index].spawnPointId;
        resident.guardPointIndex = places[index].guardPointIndex;
        resident.hasFreeTransform = !places[index].isOnPoint;
        resident.freeTransform = places[index].transform;
        pending.Add(resident.npcId, resident.guardPointIndex);
        manifest.Add(resident.npcId, resident);
    }
    if(pending.Num() > 0){
        zones->addPendingResidents(zoneId, pending);   // not clear from acceptance (S5-F05)
        for(TPair<FGuid, int32>& entry : pending){
            FS_SpawnedResident& resident = manifest[entry.Key];
            // A ring guard tied to an unloaded Guard point is still created now: the player is arriving here, so this spot is loaded.
            if(!isPointRegistered(resident.spawnPointId)){
                FS_PendingCreation creation;
                creation.unit = resident.unit;
                creation.transform = resident.freeTransform;
                creation.owner = E_SpawnCreationOwner::Resident;
                creation.minPlayerDistanceCm = USpawnSettings::get()->guardMinDistanceCm;
                creation.notBeforeTime = GetWorld()->GetTimeSeconds();
                creation.context = makeContext(resident.unit, resident.sourceTag, zoneId, resident.npcId, resident.guardPointIndex);
                pushCreation(creation);
            }else{
                queueResident(resident);
            }
        }
    }
    SPAWN_LOG(Log, this, "guards at checkpoint %s, zone %s: %d of %d%s", *checkpointId.ToString(), *zoneId.ToString(), pending.Num(), count,
        pending.Num() == 0 ? TEXT(" (NoEligibleSpawnPoint)") : TEXT(""));
    return pending.Num();   // never retried (A110, S2-F25)
}
