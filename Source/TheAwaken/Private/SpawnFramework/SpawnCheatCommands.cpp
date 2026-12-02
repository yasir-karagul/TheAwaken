// Private/SpawnFramework/SpawnCheatCommands.cpp
// Doc R14 guide section 8.1 (Doc B22 3.2, 3.4). Each command runs through the subsystem's public functions, writes one line to LogAwakenSpawn,
// never saves, and runs on the host. File-named outer namespace (the unity-build rule). Not in Shipping.
#if !UE_BUILD_SHIPPING
#include "SpawnFramework/SpawnSubsystem.h"
#include "SpawnFramework/SpawnPoint.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/USpawnSettings.h"
#include "SpawnFramework/DA_FriendlyNPCRoster.h"
#include "SpawnFramework/DA_SpawnPointIndex.h"
#include "SpawnFramework/DA_SpawnWaveDefinition.h"
#include "SpawnFramework/DA_ZoneGarrison.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_EnemyZoneList.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionHelpers.h"
#include "WorldPartition/WorldPartitionActorDescInstance.h"
#endif

namespace SpawnCheatCommands{
namespace{
    USpawnSubsystem* requireHost(UWorld* world, const TCHAR* command){
        USpawnSubsystem* spawn = USpawnSubsystem::get(world);
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world) || spawn == nullptr){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("%s is host-only and needs a game world (Doc B22 3.2)"), command);
            return nullptr;
        }
        return spawn;
    }

    int32 parsePlayerIndex(const TArray<FString>& args){
        for(const FString& arg : args){
            if(arg.StartsWith(TEXT("player="))){
                return FCString::Atoi(*arg.RightChop(7));
            }
        }
        return 0;
    }

    FGameplayTag parseTag(const FString& text){
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(*text), false);
    }

    // ---- Awaken.AI.Spawn typeId [count] (B22, owner R14) ----
    void aiSpawn(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.AI.Spawn"));
        if(spawn == nullptr || args.Num() < 1){
            UE_LOG(LogAwakenSpawn, Display, TEXT("Awaken.AI.Spawn <NPCProfile asset name> [count]"));
            return;
        }
        UAssetManager* manager = UAssetManager::GetIfInitialized();
        UDA_NPCProfile* profile = manager != nullptr ? Cast<UDA_NPCProfile>(manager->GetPrimaryAssetPath(FPrimaryAssetId(FPrimaryAssetType(TEXT("NPCProfile")), FName(*args[0]))).TryLoad()) : nullptr;
        const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
        if(profile == nullptr || pawn == nullptr){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.AI.Spawn: no NPC profile %s, or no player"), *args[0]);
            return;
        }
        // The class: the profile's spawnClass, else USpawnSettings::defaultAIClass (problem 39).
        FS_SpawnUnit unit;
        unit.profile = profile;
        unit.actorClass = !profile->spawnClass.IsNull() ? profile->spawnClass : USpawnSettings::get()->defaultAIClass;
        const int32 count = args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*args[1]), 1, 20) : 1;
        for(int32 index = 0; index < count; index++){
            FS_SpawnRequest request;
            request.sourceTag = T_Spawn_Source_World;
            request.unit = unit;
            request.count = 1;
            request.isDevRequest = true;   // no scaling, budget or cap, never trimmed; difficulty and CanSpawnAt still run
            request.hasTransform = true;
            request.transform = FTransform(pawn->GetActorRotation() + FRotator(0.0f, 180.0f, 0.0f),
                pawn->GetActorLocation() + pawn->GetActorForwardVector() * (500.0f + 150.0f * index) + FVector(0.0f, 0.0f, 50.0f));
            const FS_SpawnResult result = spawn->requestSpawn(request);
            SPAWN_LOG(Log, world, "Awaken.AI.Spawn %s: %s", *args[0], result.succeeded() ? *FString::Printf(TEXT("accepted %s"), *result.assignedIds[0].ToString())
                : *FString::Printf(TEXT("refused %s (%s)"), *result.failReason.ToString(), *result.ruleTag.ToString()));
        }
    }

    // ---- Awaken.AI.Regarrison zoneId (B22, owner R14) ----
    void regarrison(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.AI.Regarrison"));
        if(spawn == nullptr || args.Num() < 1){
            UE_LOG(LogAwakenSpawn, Display, TEXT("Awaken.AI.Regarrison <zoneId>"));
            return;
        }
        const bool filled = spawn->forceRegarrison(FName(*args[0]));
        SPAWN_LOG(Log, world, "Awaken.AI.Regarrison %s: %s", *args[0], filled ? TEXT("filled") : TEXT("not filled (no garrison, nothing yet, or CanSpawnAt)"));
    }

    // ---- Awaken.Spawn.Guards [player=<i>] ----
    void guards(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.Guards"));
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        const int32 playerIndex = parsePlayerIndex(args);
        APlayerState* player = gameState != nullptr && gameState->PlayerArray.IsValidIndex(playerIndex) ? gameState->PlayerArray[playerIndex].Get() : nullptr;
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        if(spawn == nullptr || player == nullptr || player->GetPawn() == nullptr || checkpoints == nullptr){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.Spawn.Guards: no such player, or no checkpoint subsystem"));
            return;
        }
        const FVector location = player->GetPawn()->GetActorLocation();
        const FS_CheckpointRecord* record = checkpoints->findNearestCheckpoint(location, E_CheckpointType::Enemy, NAME_None);
        if(record == nullptr){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.Spawn.Guards: no Enemy checkpoint in the main world"));
            return;
        }
        const UDifficultyProfile* difficulty = spawn->getDifficultyProfile();
        const int32 count = difficulty != nullptr ? FMath::Max(1, difficulty->guardCount) : 2;
        const int32 accepted = spawn->requestGuards_Implementation(record->checkpointId, record->zoneId, player, count, location);
        SPAWN_LOG(Log, world, "Awaken.Spawn.Guards zone %s: %d of %d", *record->zoneId.ToString(), accepted, count);
    }

    // ---- Awaken.Spawn.Dump ----
    void dump(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.Dump"));
        if(spawn == nullptr){
            return;
        }
        SPAWN_LOG(Log, world, "Spawn: world ready %s, day %lld, players %d (x%.2f), ambient %d / cap %d, queue %d", spawn->isWorldReady() ? TEXT("yes") : TEXT("no"),
            spawn->getDaysPassed(), spawn->getPlayerCount(), spawn->getPlayerCountMultiplier(), spawn->getAmbientTotal(), spawn->getScaledCap(), spawn->getQueueLength());
        for(const ASpawnPoint* point : spawn->getRegisteredPoints()){
            SPAWN_LOG(Log, world, "  point %s %s %s zone %s group %s", *point->spawnPointId.ToString(), *UEnum::GetValueAsString(point->kind),
                *UEnum::GetValueAsString(point->getState()), *point->zoneId.ToString(), *point->populationGroupTag.ToString());
        }
        for(const FGameplayTag& source : {T_Spawn_Source_World.GetTag(), T_Spawn_Source_EnemyZone.GetTag(), T_Spawn_Source_Dungeon.GetTag(), T_Spawn_Source_Guard.GetTag(), T_Spawn_Source_FriendlyNPC.GetTag()}){
            SPAWN_LOG(Log, world, "  %s: %d alive", *source.ToString(), spawn->countForSource(source));
        }
        for(const UDA_SpawnWaveDefinition* wave : spawn->getWaves()){
            SPAWN_LOG(Log, world, "  group %s: %d / %d", *wave->populationGroupTag.ToString(), spawn->getActivePopulationCount(wave->populationGroupTag), spawn->getScaledBudget(*wave));
        }
        for(const FS_RegarrisonTimer& timer : spawn->getTimers()){
            SPAWN_LOG(Log, world, "  timer %s: cleared day %lld, due day %lld, waiting %d, failed %d", *timer.zoneId.ToString(), timer.dayCleared, timer.regarrisonDay,
                timer.waitingForPlayers, timer.failedPlacement);
        }
        for(const FS_NPCRespawnRecord& record : spawn->getRespawnRecords()){
            SPAWN_LOG(Log, world, "  respawn %s: %s", *record.npcId.ToString(), record.never ? TEXT("never") : *FString::Printf(TEXT("%d sleep(s) left"), record.sleepsRemaining));
        }
        for(const TPair<FGuid, FS_SpawnedResident>& pair : spawn->getManifest()){
            SPAWN_LOG(Log, world, "  resident %s zone %s %s post %s %s", *pair.Key.ToString(), *pair.Value.zoneId.ToString(), *pair.Value.sourceTag.ToString(),
                *pair.Value.spawnPointId.ToString(), pair.Value.actor.IsValid() ? TEXT("loaded") : TEXT("record only"));
        }
        for(const TPair<FGuid, FS_SpawnedFriendly>& pair : spawn->getFriendlyManifest()){
            SPAWN_LOG(Log, world, "  friendly %s at %s %s", *pair.Key.ToString(), *pair.Value.targetTransform.GetLocation().ToCompactString(),
                pair.Value.actor.IsValid() ? TEXT("loaded") : TEXT("waiting"));
        }
    }

    // ---- Awaken.Spawn.Point id Disabled|Reset ----
    void point(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.Point"));
        FGuid id;
        ASpawnPoint* found = (spawn != nullptr && args.Num() >= 2 && FGuid::Parse(args[0], id)) ? spawn->findSpawnPoint(id) : nullptr;
        if(found == nullptr){
            UE_LOG(LogAwakenSpawn, Display, TEXT("Awaken.Spawn.Point <spawnPointId> <Disabled|Reset>"));
            return;
        }
        if(args[1].Equals(TEXT("Disabled"), ESearchCase::IgnoreCase)){
            found->disable();
        }else{
            found->resetSpawner();
        }
        SPAWN_LOG(Log, world, "Awaken.Spawn.Point %s: %s", *args[0], *UEnum::GetValueAsString(found->getState()));
    }

    // ---- Awaken.Spawn.DespawnSource sourceTag ----
    void despawnSource(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.DespawnSource"));
        if(spawn == nullptr || args.Num() < 1){
            UE_LOG(LogAwakenSpawn, Display, TEXT("Awaken.Spawn.DespawnSource <Spawn.Source.*>"));
            return;
        }
        spawn->despawnAllForSource(parseTag(args[0]));
    }

    // ---- Awaken.Spawn.KillNpc npcId ----
    void killNpc(const TArray<FString>& args, UWorld* world){
        USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.KillNpc"));
        FGuid id;
        ABaseAICharacter* npc = (spawn != nullptr && args.Num() >= 1 && FGuid::Parse(args[0], id)) ? UAINPCLibrary::findByNpcId(world, id) : nullptr;
        if(npc == nullptr || npc->getCombat() == nullptr){
            UE_LOG(LogAwakenSpawn, Display, TEXT("Awaken.Spawn.KillNpc <npcId>: no loaded AI character with that id"));
            return;
        }
        npc->getCombat()->confirmDeath(npc, nullptr, T_DamageType_Melee.GetTag());   // B12's death path and recordNpcDeath run
        SPAWN_LOG(Log, world, "Awaken.Spawn.KillNpc %s", *args[0]);
    }

    // ---- Awaken.Spawn.CountSleep ----
    void countSleep(const TArray<FString>& args, UWorld* world){
        if(USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.CountSleep"))){
            spawn->countSleep();
            spawn->runDueRespawns();
        }
    }

    // ---- Awaken.Spawn.Players n ----
    void players(const TArray<FString>& args, UWorld* world){
        if(USpawnSubsystem* spawn = requireHost(world, TEXT("Awaken.Spawn.Players"))){
            spawn->setPlayerCountOverride(args.Num() > 0 ? FCString::Atoi(*args[0]) : 0);
            SPAWN_LOG(Log, world, "Awaken.Spawn.Players: %d player(s), multiplier %.2f, cap %d", spawn->getPlayerCount(), spawn->getPlayerCountMultiplier(), spawn->getScaledCap());
        }
    }

    // ---- Awaken.Spawn.Validate ----
    void validate(const TArray<FString>& args, UWorld* world){
        TArray<FString> errors;
        TArray<FString> warnings;
        USpawnSubsystem* spawn = USpawnSubsystem::get(world);
        if(spawn == nullptr){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.Spawn.Validate needs a game world"));
            return;
        }
        // The B12 zone ids that exist.
        TSet<FName> zoneIds;
        for(const TSoftObjectPtr<UDA_EnemyZoneList>& soft : UAINPCSettings::get()->zoneLists){
            if(const UDA_EnemyZoneList* list = soft.LoadSynchronous()){
                for(const FS_EnemyZoneListRow& row : list->zones){
                    zoneIds.Add(row.zoneId);
                }
            }
        }
        const UDA_SpawnPointIndex* index = spawn->getPointIndex();
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        TSet<FName> garrisonZones;
        for(const UDA_ZoneGarrison* garrison : spawn->getGarrisons()){
            garrison->collectProblems(errors, warnings);
            if(garrisonZones.Contains(garrison->zoneId)){
                errors.Add(FString::Printf(TEXT("two garrisons for zone %s"), *garrison->zoneId.ToString()));
            }
            garrisonZones.Add(garrison->zoneId);
            if(zoneIds.Num() > 0 && !zoneIds.Contains(garrison->zoneId)){
                errors.Add(FString::Printf(TEXT("%s: zone %s is in no B12 enemy zone list"), *garrison->GetName(), *garrison->zoneId.ToString()));
            }
            const bool hasPost = index != nullptr && index->rows.ContainsByPredicate([garrison](const FS_SpawnPointIndexRow& row){
                return row.zoneId == garrison->zoneId && row.kind == E_SpawnPointKind::Resident;
            });
            if(!hasPost){
                errors.Add(FString::Printf(TEXT("%s: zone %s has no Resident spawn point in the baked index"), *garrison->GetName(), *garrison->zoneId.ToString()));
            }
            if(!garrison->dungeonId.IsNone() && (checkpoints == nullptr || checkpoints->findDungeonRow(garrison->dungeonId) == nullptr)){
                errors.Add(FString::Printf(TEXT("%s: dungeonId %s has no DT_DungeonDefinition row"), *garrison->GetName(), *garrison->dungeonId.ToString()));
            }
        }
        if(checkpoints != nullptr){
            for(const FS_CheckpointRecord& record : checkpoints->getRecords()){
                const bool hasGuardPoint = index != nullptr && index->rows.ContainsByPredicate([&record](const FS_SpawnPointIndexRow& row){
                    return row.zoneId == record.zoneId && row.kind == E_SpawnPointKind::Guard;
                });
                if(record.checkpointType == E_CheckpointType::Enemy && record.dungeonId.IsNone() && !record.zoneId.IsNone() && !hasGuardPoint){
                    errors.Add(FString::Printf(TEXT("zone %s has an Enemy checkpoint and no Guard point"), *record.zoneId.ToString()));
                }
            }
        }
        TSet<FGameplayTag> groups;
        for(const UDA_SpawnWaveDefinition* wave : spawn->getWaves()){
            wave->collectProblems(errors);
            if(groups.Contains(wave->populationGroupTag)){
                errors.Add(FString::Printf(TEXT("two waves for group %s"), *wave->populationGroupTag.ToString()));
            }
            groups.Add(wave->populationGroupTag);
            for(const FS_SpawnWaveEntry& entry : wave->entries){
                if(entry.sourceTagOverride == T_Spawn_Source_FriendlyNPC && spawn->isUnitHostile(entry.unit)){
                    errors.Add(FString::Printf(TEXT("%s: a hostile unit with sourceTagOverride FriendlyNPC"), *wave->GetName()));
                }
            }
        }
        if(const UDataTable* table = USpawnSettings::get()->playerCountScaling.LoadSynchronous()){
            for(int32 players = 1; players <= 8; players++){
                bool found = false;
                for(const TPair<FName, uint8*>& row : table->GetRowMap()){
                    const FS_PlayerCountScalingRow* scaling = reinterpret_cast<const FS_PlayerCountScalingRow*>(row.Value);
                    if(scaling != nullptr && scaling->playerCount == players){
                        found = true;
                        if(scaling->multiplier < 1.0f){
                            errors.Add(FString::Printf(TEXT("DT_PlayerCountScaling: the multiplier for %d player(s) is below 1"), players));
                        }
                    }
                }
                if(!found){
                    errors.Add(FString::Printf(TEXT("DT_PlayerCountScaling has no row for %d player(s)"), players));
                }
            }
        }else{
            warnings.Add(TEXT("USpawnSettings.playerCountScaling is not set: the straight 1-to-4 line is used"));
        }
        if(const UDA_FriendlyNPCRoster* npcRoster = spawn->getRoster()){
            TSet<FGuid> ids;
            TSet<FGameplayTag> discoveries;
            for(const FS_FriendlyNPCRosterRow& row : npcRoster->rows){
                if(!row.npcId.IsValid() || ids.Contains(row.npcId)){
                    errors.Add(FString::Printf(TEXT("%s: an npcId is empty or used twice"), *npcRoster->GetName()));
                }
                ids.Add(row.npcId);
                if(spawn->isUnitHostile(row.unit)){
                    errors.Add(FString::Printf(TEXT("%s: %s has a hostile profile"), *npcRoster->GetName(), *row.npcId.ToString()));
                }
                if(row.discoveryTag.IsValid() && discoveries.Contains(row.discoveryTag)){
                    errors.Add(FString::Printf(TEXT("%s: discoveryTag %s is used twice"), *npcRoster->GetName(), *row.discoveryTag.ToString()));
                }
                discoveries.Add(row.discoveryTag);
            }
        }
        for(const FString& line : errors){
            UE_LOG(LogAwakenSpawn, Error, TEXT("Awaken.Spawn.Validate: %s"), *line);
        }
        for(const FString& line : warnings){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.Spawn.Validate: %s"), *line);
        }
        SPAWN_LOG(Log, world, "Awaken.Spawn.Validate: %d garrison(s), %d wave(s), %d error(s), %d warning(s)", spawn->getGarrisons().Num(), spawn->getWaves().Num(), errors.Num(), warnings.Num());
    }

#if WITH_EDITOR
    // ---- Awaken.Spawn.BuildNPCRoster (editor): the roster and the spawn point index, every placed actor loaded or not ----
    template<typename AssetClass>
    AssetClass* createOrLoad(const FString& folder, const FString& assetName){
        const FString packageName = folder / assetName;
        UPackage* package = CreatePackage(*packageName);
        AssetClass* asset = FindObject<AssetClass>(package, *assetName);
        if(asset == nullptr){
            asset = NewObject<AssetClass>(package, *assetName, RF_Public | RF_Standalone);
            FAssetRegistryModule::AssetCreated(asset);
        }
        return asset;
    }

    bool saveAsset(UObject* asset){
        UPackage* package = asset->GetOutermost();
        package->MarkPackageDirty();
        FSavePackageArgs saveArgs;
        saveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        const FString fileName = FPackageName::LongPackageNameToFilename(package->GetName(), FPackageName::GetAssetPackageExtension());
        return UPackage::SavePackage(package, asset, *fileName, saveArgs);
    }

    void buildRoster(const TArray<FString>& args, UWorld* world){
        if(world == nullptr || world->IsGameWorld()){
            UE_LOG(LogAwakenSpawn, Warning, TEXT("Awaken.Spawn.BuildNPCRoster runs in the editor world only"));
            return;
        }
        TArray<FS_FriendlyNPCRosterRow> rosterRows;
        TArray<FS_SpawnPointIndexRow> pointRows;
        auto visit = [&](AActor* actor){
            if(const ASpawnPoint* point = Cast<ASpawnPoint>(actor)){
                FS_SpawnPointIndexRow row;
                row.spawnPointId = point->spawnPointId;
                row.zoneId = point->zoneId;
                row.kind = point->kind;
                row.allowedSourceTags = point->allowedSourceTags;
                row.populationGroupTag = point->populationGroupTag;
                row.transform = point->GetActorTransform();
                row.guardPointIndex = point->guardPointIndex;
                pointRows.Add(row);
            }else if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor)){
                const UDA_NPCProfile* profile = character->getProfile();
                if(profile != nullptr && UAINPCLibrary::isFriendlyFaction(world, profile->factionTag)){
                    FS_FriendlyNPCRosterRow row;
                    row.npcId = character->getNpcId();
                    row.unit.actorClass = character->GetClass();
                    row.unit.profile = const_cast<UDA_NPCProfile*>(profile);
                    row.placedTransform = character->GetActorTransform();
                    rosterRows.Add(row);
                }
            }
        };
        if(UWorldPartition* partition = world->GetWorldPartition()){
            FWorldPartitionHelpers::FForEachActorWithLoadingParams params;
            params.ActorClasses = {ASpawnPoint::StaticClass(), ABaseAICharacter::StaticClass()};
            FWorldPartitionHelpers::ForEachActorWithLoading(partition, [&visit](const FWorldPartitionActorDescInstance* descriptor){
                if(AActor* actor = descriptor != nullptr ? descriptor->GetActor() : nullptr){
                    visit(actor);
                }
                return true;
            }, params);
        }else{
            for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
                visit(*iterator);
            }
        }
        // Each zone's guardPointIndex values in spawnPointId order (stable).
        pointRows.Sort([](const FS_SpawnPointIndexRow& first, const FS_SpawnPointIndexRow& second){
            return first.spawnPointId < second.spawnPointId;
        });
        TMap<FName, int32> nextGuardIndex;
        for(FS_SpawnPointIndexRow& row : pointRows){
            if(row.kind == E_SpawnPointKind::Guard){
                row.guardPointIndex = nextGuardIndex.FindOrAdd(row.zoneId)++;
            }
        }
        const FString mapName = world->GetOutermost()->GetName();
        const FString shortName = FPackageName::GetShortName(mapName);
        const FString folder = USpawnSettings::get()->bakeFolder;
        UDA_FriendlyNPCRoster* rosterAsset = createOrLoad<UDA_FriendlyNPCRoster>(folder, FString::Printf(TEXT("ROS_%s"), *shortName));
        // Keep the discoveryTag a designer already set for an npcId found again.
        for(FS_FriendlyNPCRosterRow& row : rosterRows){
            if(const FS_FriendlyNPCRosterRow* previous = rosterAsset->findRow(row.npcId)){
                row.discoveryTag = previous->discoveryTag;
            }
        }
        rosterAsset->mapName = FName(*mapName);
        rosterAsset->rows = rosterRows;
        UDA_SpawnPointIndex* indexAsset = createOrLoad<UDA_SpawnPointIndex>(folder, FString::Printf(TEXT("SPI_%s"), *shortName));
        indexAsset->mapName = FName(*mapName);
        indexAsset->rows = pointRows;
        const bool saved = saveAsset(rosterAsset) && saveAsset(indexAsset);
        USpawnSettings* settings = GetMutableDefault<USpawnSettings>();
        const TSoftObjectPtr<UDA_FriendlyNPCRoster> rosterRef(rosterAsset);
        const TSoftObjectPtr<UDA_SpawnPointIndex> indexRef(indexAsset);
        bool changed = false;
        if(!settings->friendlyRosters.Contains(rosterRef)){
            settings->friendlyRosters.Add(rosterRef);
            changed = true;
        }
        if(!settings->spawnPointIndexes.Contains(indexRef)){
            settings->spawnPointIndexes.Add(indexRef);
            changed = true;
        }
        if(changed){
            settings->TryUpdateDefaultConfigFile();
        }
        SPAWN_LOG(Log, world, "BuildNPCRoster: %d friendly NPC(s), %d spawn point(s), %s", rosterRows.Num(), pointRows.Num(), saved ? TEXT("saved") : TEXT("NOT saved"));
    }
#endif

    FAutoConsoleCommandWithWorldAndArgs cmdAISpawn(TEXT("Awaken.AI.Spawn"), TEXT("Awaken.AI.Spawn <NPCProfile asset name> [count]. Host. A dev spawn in front of player 0 through requestSpawn."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&aiSpawn));
    FAutoConsoleCommandWithWorldAndArgs cmdRegarrison(TEXT("Awaken.AI.Regarrison"), TEXT("Awaken.AI.Regarrison <zoneId>. Host. The zone's re-garrison is due now, without the player wait."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&regarrison));
    FAutoConsoleCommandWithWorldAndArgs cmdGuards(TEXT("Awaken.Spawn.Guards"), TEXT("Awaken.Spawn.Guards [player=<i>]. Host. Guards at the player's nearest Enemy checkpoint, as if B02 asked."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&guards));
    FAutoConsoleCommandWithWorldAndArgs cmdDump(TEXT("Awaken.Spawn.Dump"), TEXT("Awaken.Spawn.Dump. Host. Points, books, budgets, timers, records and the manifest."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&dump));
    FAutoConsoleCommandWithWorldAndArgs cmdPoint(TEXT("Awaken.Spawn.Point"), TEXT("Awaken.Spawn.Point <spawnPointId> <Disabled|Reset>. Host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&point));
    FAutoConsoleCommandWithWorldAndArgs cmdDespawn(TEXT("Awaken.Spawn.DespawnSource"), TEXT("Awaken.Spawn.DespawnSource <Spawn.Source.*>. Host. despawnAllForSource."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&despawnSource));
    FAutoConsoleCommandWithWorldAndArgs cmdKill(TEXT("Awaken.Spawn.KillNpc"), TEXT("Awaken.Spawn.KillNpc <npcId>. Host. Kills an NPC through Combat."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&killNpc));
    FAutoConsoleCommandWithWorldAndArgs cmdSleep(TEXT("Awaken.Spawn.CountSleep"), TEXT("Awaken.Spawn.CountSleep. Host. Counts one sleep as a group skip does."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&countSleep));
    FAutoConsoleCommandWithWorldAndArgs cmdPlayers(TEXT("Awaken.Spawn.Players"), TEXT("Awaken.Spawn.Players <n>. Host. Overrides the player count of the curve (0 clears)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&players));
    FAutoConsoleCommandWithWorldAndArgs cmdValidate(TEXT("Awaken.Spawn.Validate"), TEXT("Awaken.Spawn.Validate. The R14 data check."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&validate));
#if WITH_EDITOR
    FAutoConsoleCommandWithWorldAndArgs cmdBuildRoster(TEXT("Awaken.Spawn.BuildNPCRoster"), TEXT("Awaken.Spawn.BuildNPCRoster. Editor. Bakes the friendly roster and the spawn point index."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&buildRoster));
#endif
}
}
#endif
