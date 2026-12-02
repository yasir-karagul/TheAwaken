// Private/SpawnFramework/Tests/SpawnFrameworkTests.cpp
// Doc R14 guide section 8.4: tests 1 to 9 (tiers 1 and 2 of Doc B22 3.7). Test 10 is the manual two-player check of 8.5.
// The spec world has no ground or nav mesh, so the placement checks (ground, overlap, nav) are skipped with the test switch; the player
// distance, the loaded-area test and every other rule still run.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/DA_FriendlyNPCRoster.h"
#include "SpawnFramework/DA_SpawnWaveDefinition.h"
#include "SpawnFramework/DA_ZoneGarrison.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/DA_FactionDefinition.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "GameplayTagsManager.h"
#include "StructUtils/InstancedStruct.h"

namespace SpawnSpecHelpers{
    FGameplayTag tag(const TCHAR* name){
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(name), false);
    }

    void registerFactions(UWorld* world){
        UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
        factions->resetForTest();
        auto make = [](const FGameplayTag& factionTag, const FGameplayTag& other, E_FactionRelationship relation){
            UDA_FactionDefinition* faction = NewObject<UDA_FactionDefinition>(GetTransientPackage());
            faction->factionTag = factionTag;
            FS_FactionRelation row;
            row.otherFactionTag = other;
            row.relation = relation;
            faction->relations.Add(row);
            return faction;
        };
        factions->registerFaction(make(T_Faction_Player, tag(TEXT("Faction.Bandit")), E_FactionRelationship::Hostile));
        factions->registerFaction(make(tag(TEXT("Faction.Bandit")), T_Faction_Player, E_FactionRelationship::Hostile));
        factions->registerFaction(make(tag(TEXT("Faction.Survivor")), T_Faction_Player, E_FactionRelationship::Friendly));
    }

    FS_SpawnUnit makeUnit(const TCHAR* factionName, bool activeAtNight = true){
        UDA_NPCProfile* profile = NewObject<UDA_NPCProfile>(GetTransientPackage());
        profile->factionTag = tag(factionName);
        profile->maxHP = 100.0f;
        profile->activeAtNight = activeAtNight;
        FS_SpawnUnit unit;
        unit.actorClass = ABaseAICharacter::StaticClass();
        unit.profile = profile;
        return unit;
    }

    UDifficultyProfile* makeDifficulty(bool enemiesExist, E_NPCRespawnRule rule, int32 sleepCount, float healthMultiplier = 1.0f, float countMultiplier = 1.0f){
        UDifficultyProfile* profile = NewObject<UDifficultyProfile>(GetTransientPackage());
        profile->enemiesExist = enemiesExist;
        profile->friendlyNPCRespawnRule = rule;
        profile->sleepCount = sleepCount;
        profile->enemyHealthMultiplier = healthMultiplier;
        profile->enemyCountMultiplier = countMultiplier;
        profile->guardCount = 2;
        return profile;
    }

    ASpawnPoint* makePoint(UWorld* world, const FVector& location, E_SpawnPointKind kind, FName zoneId, const FGameplayTag& group, const FGameplayTag& source){
        const FTransform transform(location);
        ASpawnPoint* point = world->SpawnActorDeferred<ASpawnPoint>(ASpawnPoint::StaticClass(), transform);
        point->spawnPointId = FGuid::NewGuid();
        point->kind = kind;
        point->zoneId = zoneId;
        point->populationGroupTag = group;
        point->cooldownSeconds = 30.0f;
        if(source.IsValid()){
            point->allowedSourceTags.AddTag(source);
        }
        point->FinishSpawning(transform);   // BeginPlay registers it with the subsystem (the spec world has begun play)
        return point;
    }

    UDA_ZoneGarrison* makeGarrison(FName zoneId, const FS_SpawnUnit& unit, int32 count, int32 firstDay = 0){
        UDA_ZoneGarrison* garrison = NewObject<UDA_ZoneGarrison>(GetTransientPackage());
        garrison->zoneId = zoneId;
        FS_GarrisonStage stage;
        stage.minDaysPassed = firstDay;
        FS_GarrisonEntry entry;
        entry.unit = unit;
        entry.count = count;
        stage.entries.Add(entry);
        garrison->stages.Add(stage);
        return garrison;
    }

    int32 drainQueue(USpawnSubsystem* spawn, int32 maxRuns = 20){
        int32 runs = 0;
        while(spawn->getQueueLength() > 0 && runs < maxRuns){
            spawn->processCreationQueue();
            runs++;
        }
        return runs;
    }
}

using namespace SpawnSpecHelpers;

BEGIN_DEFINE_SPEC(FSpawnSpec, "Awaken.Spawn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UWorld* world = nullptr;
    USpawnSubsystem* spawn = nullptr;
END_DEFINE_SPEC(FSpawnSpec)

void FSpawnSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        world = fixture->world();
        registerFactions(world);
        spawn = USpawnSubsystem::get(world);
        spawn->resetForTest();
        spawn->setPlacementChecksSkippedForTest(true);
        spawn->setDaysPassedOverrideForTest(0);
        spawn->setPlayerLocationsOverrideForTest({});
        spawn->setDifficultyProfileOverrideForTest(makeDifficulty(true, E_NPCRespawnRule::AfterNSleeps, 1));
        UEnemyZoneSubsystem::get(world)->resetForTest();
    });
    AfterEach([this](){
        spawn = nullptr;
        world = nullptr;
        fixture.Reset();
    });

    Describe("Garrison stages and scaling (test 1)", [this](){
        It("picks the stage by day and shift, keeps the last one, and scales by players", [this](){
            UDA_ZoneGarrison* garrison = NewObject<UDA_ZoneGarrison>(GetTransientPackage());
            for(int32 day : {0, 5, 20}){
                FS_GarrisonStage stage;
                stage.minDaysPassed = day;
                stage.entries.AddDefaulted();
                garrison->stages.Add(stage);
            }
            TestTrue(TEXT("day 0: stage 0"), garrison->activeStage(0, 0) == &garrison->stages[0]);
            TestTrue(TEXT("day 5: stage 1"), garrison->activeStage(5, 0) == &garrison->stages[1]);
            TestTrue(TEXT("day 3 with a shift of 3: stage 1"), garrison->activeStage(3, 3) == &garrison->stages[1]);
            TestTrue(TEXT("beyond the last stage it keeps applying (A93)"), garrison->activeStage(400, 0) == &garrison->stages[2]);
            UDA_ZoneGarrison* late = NewObject<UDA_ZoneGarrison>(GetTransientPackage());
            late->stages.AddDefaulted();
            late->stages[0].minDaysPassed = 3;
            TestNull(TEXT("nothing before day 3 (S5-F30)"), late->activeStage(2, 0));
            TestTrue(TEXT("1 player: x1"), FMath::IsNearlyEqual(USpawnSubsystem::multiplierFromTable(nullptr, 1), 1.0f, 0.01f));
            TestTrue(TEXT("2 players: x1.43"), FMath::IsNearlyEqual(USpawnSubsystem::multiplierFromTable(nullptr, 2), 1.43f, 0.01f));
            TestTrue(TEXT("4 players: x2.29"), FMath::IsNearlyEqual(USpawnSubsystem::multiplierFromTable(nullptr, 4), 2.29f, 0.01f));
            TestTrue(TEXT("8 players: x4"), FMath::IsNearlyEqual(USpawnSubsystem::multiplierFromTable(nullptr, 8), 4.0f, 0.01f));
            TestTrue(TEXT("12 players clamp to 8"), FMath::IsNearlyEqual(USpawnSubsystem::multiplierFromTable(nullptr, 12), 4.0f, 0.01f));
        });
    });

    Describe("Validation order and refusals (test 2)", [this](){
        It("refuses in the order of Step 7 and reserves nothing; Friendly and Guard skip the budget", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);   // the created NPCs have no StateTree asset
            const FGameplayTag group = tag(TEXT("Spawn.Group"));
            UDA_SpawnWaveDefinition* wave = NewObject<UDA_SpawnWaveDefinition>(GetTransientPackage());
            wave->populationGroupTag = group;
            wave->scalingMode = E_PopulationScalingMode::Fixed;
            wave->maxAlive = 1;
            spawn->registerWaveForTest(wave);
            ASpawnPoint* point = makePoint(world, FVector(0, 0, 100), E_SpawnPointKind::Ambient, NAME_None, group, T_Spawn_Source_World);
            ASpawnPoint* second = makePoint(world, FVector(500, 0, 100), E_SpawnPointKind::Ambient, NAME_None, group, T_Spawn_Source_World);

            FS_SpawnRequest request;
            request.sourceTag = T_Spawn_Source_World;
            request.populationGroupTag = group;
            request.unit = makeUnit(TEXT("Faction.Bandit"));

            FS_SpawnRequest noClass = request;
            noClass.unit.profile = nullptr;
            TestEqual(TEXT("no profile: InvalidActorClass"), spawn->requestSpawn(noClass).failReason, T_Spawn_FailReason_InvalidActorClass.GetTag());

            spawn->setDifficultyProfileOverrideForTest(makeDifficulty(false, E_NPCRespawnRule::AllAtStart, 1));
            TestEqual(TEXT("a hostile unit on Peaceful: NotAllowedOnDifficulty"), spawn->requestSpawn(request).failReason, T_Spawn_FailReason_NotAllowedOnDifficulty.GetTag());
            TestTrue(TEXT("nothing reserved"), point->isAvailable() && second->isAvailable());
            spawn->setDifficultyProfileOverrideForTest(makeDifficulty(true, E_NPCRespawnRule::AfterNSleeps, 1));

            FS_SpawnRequest two = request;
            two.count = 2;
            TestEqual(TEXT("two into a group of one: PopulationBudgetExceeded"), spawn->requestSpawn(two).failReason, T_Spawn_FailReason_PopulationBudgetExceeded.GetTag());
            TestTrue(TEXT("one is accepted"), spawn->requestSpawn(request).succeeded());
            // The subsystem picks eligible points in spawnPointId order: find the one it took.
            ASpawnPoint* used = point->getState() == E_SpawnPointState::Reserved ? point : second;
            ASpawnPoint* other = used == point ? second : point;
            TestEqual(TEXT("one point is reserved"), used->getState(), E_SpawnPointState::Reserved);
            TestEqual(TEXT("the other is untouched"), other->getState(), E_SpawnPointState::Idle);
            drainQueue(spawn);
            TestEqual(TEXT("the group holds one"), spawn->getActivePopulationCount(group), 1);
            TestEqual(TEXT("its point is occupied"), used->getState(), E_SpawnPointState::Occupied);
            TestEqual(TEXT("the group is full"), spawn->requestSpawn(request).failReason, T_Spawn_FailReason_PopulationBudgetExceeded.GetTag());

            FS_SpawnRequest friendly;
            friendly.sourceTag = T_Spawn_Source_FriendlyNPC;
            friendly.unit = makeUnit(TEXT("Faction.Survivor"));
            friendly.hasTransform = true;
            friendly.transform = FTransform(FVector(800, 0, 100));
            TestTrue(TEXT("FriendlyNPC skips the budget and the cap (S5-F04)"), spawn->requestSpawn(friendly).succeeded());

            wave->maxAlive = 5;
            other->disable();
            used->onTiedActorGone(used->getTiedActor());   // its actor left: OnCooldown
            TestEqual(TEXT("only a cooling point is left: SpawnPointOnCooldown"), spawn->requestSpawn(request).failReason, T_Spawn_FailReason_SpawnPointOnCooldown.GetTag());

            spawn->setPlayerLocationsOverrideForTest({FVector(50, 0, 100)});
            FS_SpawnRequest nearPlayer = friendly;
            nearPlayer.sourceTag = T_Spawn_Source_World;
            nearPlayer.isDevRequest = false;
            nearPlayer.populationGroupTag = group;
            nearPlayer.transform = FTransform(FVector(60, 0, 100));
            TestEqual(TEXT("too near a player: LocationBlocked"), spawn->requestSpawn(nearPlayer).failReason, T_Spawn_FailReason_LocationBlocked.GetTag());
        });
    });

    Describe("Creation queue and lifecycle (test 3)", [this](){
        It("creates over several frames, runs B12's initializeFromSpawn once and multiplies hostile health", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);   // the created NPCs have no StateTree asset
            spawn->setDifficultyProfileOverrideForTest(makeDifficulty(true, E_NPCRespawnRule::AfterNSleeps, 1, 2.0f));
            FS_SpawnRequest request;
            request.sourceTag = T_Spawn_Source_World;
            request.unit = makeUnit(TEXT("Faction.Bandit"));
            request.count = 6;
            request.isDevRequest = true;
            request.hasTransform = true;
            request.transform = FTransform(FVector(0, 0, 100));
            const FS_SpawnResult result = spawn->requestSpawn(request);
            TestEqual(TEXT("six accepted"), result.acceptedCount, 6);
            TestEqual(TEXT("six ids at acceptance"), result.assignedIds.Num(), 6);
            spawn->processCreationQueue();
            TestEqual(TEXT("two per frame: four left"), spawn->getQueueLength(), 4);
            drainQueue(spawn);
            TestEqual(TEXT("six alive"), spawn->countForSource(T_Spawn_Source_World), 6);
            ABaseAICharacter* first = UAINPCLibrary::findByNpcId(world, result.assignedIds[0]);
            TestNotNull(TEXT("the actor carries the id given at acceptance"), first);
            if(first != nullptr){
                TestTrue(TEXT("B12 initialized it"), first->isAIInitialized());
                TestTrue(TEXT("hostile health x2"), FMath::IsNearlyEqual(first->getAppliedHealthMultiplier(), 2.0f));
            }
            TestTrue(TEXT("despawn removes it from the books"), !spawn->despawnActor(first, E_SpawnDespawnReason::Dev).IsValid());
            TestEqual(TEXT("five alive"), spawn->countForSource(T_Spawn_Source_World), 5);
        });
    });

    Describe("Guards (test 4)", [this](){
        It("spawns the zone's own types near the player, never a boss, pending from acceptance, one set only", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);   // the created NPCs have no StateTree asset
            const FName zoneId(TEXT("GuardCamp"));
            UDA_ZoneGarrison* garrison = makeGarrison(zoneId, makeUnit(TEXT("Faction.Bandit")), 3);
            FS_GarrisonEntry boss;
            boss.unit = makeUnit(TEXT("Faction.Bandit"));
            boss.excludeFromGuards = true;
            garrison->stages[0].entries.Add(boss);
            spawn->registerGarrisonForTest(garrison);
            UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
            const FGuid placed = FGuid::NewGuid();
            zones->addZoneForTest(zoneId, {placed});
            zones->onResidentDied(placed);
            TestTrue(TEXT("the zone is clear"), zones->isZoneClear(zoneId));
            TestEqual(TEXT("the guard pool holds the three, not the boss"), spawn->buildGuardPool(zoneId).Num(), 3);

            AInventoryTestPlayerState* player = fixture->makePlayer();
            APawn* pawn = fixture->makeCharacterFor(player);
            pawn->SetActorLocation(FVector(0, 0, 100));
            makePoint(world, FVector(500, 0, 100), E_SpawnPointKind::Guard, zoneId, FGameplayTag(), T_Spawn_Source_Guard);
            makePoint(world, FVector(-500, 0, 100), E_SpawnPointKind::Guard, zoneId, FGameplayTag(), T_Spawn_Source_Guard);
            spawn->setWorldReadyForTest(true);
            const int32 accepted = spawn->requestGuards_Implementation(FGuid::NewGuid(), zoneId, player, 2, pawn->GetActorLocation());
            TestEqual(TEXT("two guards"), accepted, 2);
            TestFalse(TEXT("the zone is not clear from acceptance (S5-F05)"), zones->isZoneClear(zoneId));
            TestEqual(TEXT("a second request at once gives none"), spawn->requestGuards_Implementation(FGuid::NewGuid(), zoneId, player, 2, pawn->GetActorLocation()), 0);
            drainQueue(spawn);
            TestEqual(TEXT("two guard actors"), spawn->countForSource(T_Spawn_Source_Guard), 2);
            int32 onPoints = 0;
            for(const TPair<FGuid, FS_SpawnedResident>& pair : spawn->getManifest()){
                onPoints += (pair.Value.sourceTag == T_Spawn_Source_Guard && !pair.Value.hasFreeTransform) ? 1 : 0;
            }
            TestEqual(TEXT("both on the zone's Guard points"), onPoints, 2);
        });
    });

    Describe("Re-garrison (test 5)", [this](){
        It("is due on its day, waits for players, and a dungeon without a row never refills", [this](){
            const FName zoneId(TEXT("Camp"));
            UDA_ZoneGarrison* garrison = makeGarrison(zoneId, makeUnit(TEXT("Faction.Bandit")), 2);
            garrison->regarrisonDays = 10;
            spawn->registerGarrisonForTest(garrison);
            makePoint(world, FVector(0, 0, 100), E_SpawnPointKind::Resident, zoneId, FGameplayTag(), T_Spawn_Source_EnemyZone);
            UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
            zones->addZoneForTest(zoneId, {});
            spawn->setWorldReadyForTest(true);
            spawn->setDaysPassedOverrideForTest(4);
            spawn->handleZoneCleared(zoneId);
            const FS_RegarrisonTimer* timer = spawn->findTimer(zoneId);
            TestNotNull(TEXT("a timer started"), timer);
            TestEqual(TEXT("due on day 14"), timer != nullptr ? timer->regarrisonDay : 0, static_cast<int64>(14));
            spawn->handleZoneCleared(zoneId);
            TestEqual(TEXT("a second clear does not move it (S5-F08)"), spawn->findTimer(zoneId)->regarrisonDay, static_cast<int64>(14));
            spawn->setDaysPassedOverrideForTest(13);
            spawn->runDueRegarrisons(13);
            TestNotNull(TEXT("not yet on day 13"), spawn->findTimer(zoneId));
            spawn->setDaysPassedOverrideForTest(14);
            spawn->setPlayerLocationsOverrideForTest({FVector(100, 0, 100)});
            spawn->runDueRegarrisons(14);
            TestTrue(TEXT("a player near: waiting"), spawn->findTimer(zoneId) != nullptr && spawn->findTimer(zoneId)->waitingForPlayers);
            spawn->setPlayerLocationsOverrideForTest({});
            spawn->runDueRegarrisons(14);
            TestNull(TEXT("the player left: re-garrisoned"), spawn->findTimer(zoneId));
            TestEqual(TEXT("two residents in the manifest"), spawn->getManifest().Num(), 2);
            TestEqual(TEXT("B12's zone is occupied"), zones->getZoneState(zoneId), E_ZoneState::Occupied);

            UDA_ZoneGarrison* dungeon = makeGarrison(TEXT("Cave"), makeUnit(TEXT("Faction.Bandit")), 1);
            dungeon->dungeonId = TEXT("NoSuchDungeon");
            spawn->registerGarrisonForTest(dungeon);
            spawn->handleZoneCleared(TEXT("Cave"));
            TestNull(TEXT("a dungeon whose row does not allow it never refills"), spawn->findTimer(TEXT("Cave")));
        });
    });

    Describe("Friendly respawn (test 6)", [this](){
        It("returns after the profile's sleeps at its found place, and never on Survival", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);   // the created NPCs have no StateTree asset
            const FGuid npcId = FGuid::NewGuid();
            UDA_FriendlyNPCRoster* roster = NewObject<UDA_FriendlyNPCRoster>(GetTransientPackage());
            FS_FriendlyNPCRosterRow row;
            row.npcId = npcId;
            row.unit = makeUnit(TEXT("Faction.Survivor"));
            row.placedTransform = FTransform(FVector(1000, 0, 100));
            roster->rows.Add(row);
            spawn->setRosterForTest(roster);
            spawn->setWorldReadyForTest(true);
            spawn->setDifficultyProfileOverrideForTest(makeDifficulty(true, E_NPCRespawnRule::AfterNSleeps, 3));   // Hard
            spawn->recordNpcDeath_Implementation(npcId);
            TestEqual(TEXT("three sleeps on Hard"), spawn->getRespawnRecords().Num() > 0 ? spawn->getRespawnRecords()[0].sleepsRemaining : -1, 3);
            spawn->countSleep();
            spawn->countSleep();
            spawn->runDueRespawns();
            TestEqual(TEXT("two sleeps: not yet"), spawn->getFriendlyManifest().Num(), 0);
            spawn->countSleep();
            spawn->runDueRespawns();
            TestEqual(TEXT("the third sleep: due"), spawn->getFriendlyManifest().Num(), 1);
            drainQueue(spawn);
            ABaseAICharacter* npc = UAINPCLibrary::findByNpcId(world, npcId);
            TestNotNull(TEXT("back, with its own npcId"), npc);
            TestEqual(TEXT("the record is gone"), spawn->getRespawnRecords().Num(), 0);
            if(npc != nullptr){
                TestTrue(TEXT("at its placed (undiscovered) place"), FVector::Dist2D(npc->GetActorLocation(), FVector(1000, 0, 100)) < 50.0f);
            }

            spawn->setDifficultyProfileOverrideForTest(makeDifficulty(true, E_NPCRespawnRule::Never, 0));   // Survival
            const FGuid gone = FGuid::NewGuid();
            spawn->recordNpcDeath_Implementation(gone);
            for(int32 sleep = 0; sleep < 5; sleep++){
                spawn->countSleep();
            }
            spawn->runDueRespawns();
            TestTrue(TEXT("Survival: never"), spawn->getRespawnRecords().Num() == 1 && spawn->getRespawnRecords()[0].never);
        });
    });

    Describe("Streaming is not death (test 7)", [this](){
        It("despawns residents with their post and re-creates them when it comes back", [this](){
            AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);   // the created NPCs have no StateTree asset
            const FName zoneId(TEXT("StreamCamp"));
            spawn->registerGarrisonForTest(makeGarrison(zoneId, makeUnit(TEXT("Faction.Bandit")), 1));
            ASpawnPoint* post = makePoint(world, FVector(0, 0, 100), E_SpawnPointKind::Resident, zoneId, FGameplayTag(), T_Spawn_Source_EnemyZone);
            UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
            zones->addZoneForTest(zoneId, {});
            spawn->setWorldReadyForTest(true);
            TestEqual(TEXT("filled"), spawn->fillZone(zoneId, T_Spawn_Source_EnemyZone, false), E_FillResult::Filled);
            drainQueue(spawn);
            TestEqual(TEXT("one resident actor"), spawn->countForSource(T_Spawn_Source_EnemyZone), 1);
            spawn->unregisterSpawnPoint(post, EEndPlayReason::RemovedFromWorld);   // the area streams out
            TestEqual(TEXT("despawned"), spawn->countForSource(T_Spawn_Source_EnemyZone), 0);
            TestEqual(TEXT("still in the manifest"), spawn->getManifest().Num(), 1);
            const FS_ZoneRecord* record = zones->findRecord(zoneId);
            TestTrue(TEXT("B12 still lists it as living"), record != nullptr && record->residentIds.Num() + record->pendingResidents.Num() == 1 && record->deadIds.Num() == 0);
            spawn->registerSpawnPoint(post);   // it streams in
            drainQueue(spawn);
            TestEqual(TEXT("re-created at its post"), spawn->countForSource(T_Spawn_Source_EnemyZone), 1);
        });
    });

    Describe("Save round trip (test 8)", [this](){
        It("restores timers, records and the manifest, and creates nothing before the world is restored", [this](){
            const FName zoneId(TEXT("SaveCamp"));
            spawn->registerGarrisonForTest(makeGarrison(zoneId, makeUnit(TEXT("Faction.Bandit")), 2));
            spawn->setDaysPassedOverrideForTest(4);
            spawn->handleZoneCleared(zoneId);
            spawn->recordNpcDeath_Implementation(FGuid::NewGuid());
            FInstancedStruct snapshot;
            TestTrue(TEXT("written"), IBPI_SaveParticipant::Execute_getSnapshotForSave(spawn, snapshot));
            spawn->resetForTest();
            spawn->setPlacementChecksSkippedForTest(true);
            TestTrue(TEXT("restored"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(spawn, snapshot, 1));
            TestNotNull(TEXT("the timer"), spawn->findTimer(zoneId));
            TestEqual(TEXT("the respawn record"), spawn->getRespawnRecords().Num(), 1);
            spawn->handleDayPassed(20);
            TestEqual(TEXT("nothing acts before GameFlow.WorldRestored"), spawn->getQueueLength(), 0);
            TestNotNull(TEXT("the timer did not run"), spawn->findTimer(zoneId));
        });
    });

    Describe("Data check (test 9)", [this](){
        It("names each defect", [this](){
            UDA_ZoneGarrison* garrison = NewObject<UDA_ZoneGarrison>(GetTransientPackage());
            FS_GarrisonStage late;
            late.minDaysPassed = 5;
            late.entries.AddDefaulted();
            FS_GarrisonStage early;
            early.minDaysPassed = 1;
            garrison->stages = {late, early};
            TArray<FString> errors;
            TArray<FString> warnings;
            garrison->collectProblems(errors, warnings);
            auto has = [&errors](const TCHAR* text){
                return errors.ContainsByPredicate([text](const FString& line){
                    return line.Contains(text);
                });
            };
            TestTrue(TEXT("no zoneId"), has(TEXT("zoneId")));
            TestTrue(TEXT("stages out of order"), has(TEXT("not ordered")));
            TestTrue(TEXT("a stage with no entry"), has(TEXT("no entry")));
            TestTrue(TEXT("a unit with no class or profile"), has(TEXT("no actor class or no profile")));
            UDA_SpawnWaveDefinition* wave = NewObject<UDA_SpawnWaveDefinition>(GetTransientPackage());
            wave->maxAlive = 0;
            errors.Reset();
            wave->collectProblems(errors);
            TestTrue(TEXT("maxAlive below 1"), has(TEXT("maxAlive")));
            TestTrue(TEXT("no group"), has(TEXT("populationGroupTag")));
        });
    });
}

#endif
