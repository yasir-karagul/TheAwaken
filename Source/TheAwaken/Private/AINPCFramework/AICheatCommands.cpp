// Private/AINPCFramework/AICheatCommands.cpp
// Doc B12 guide section 8.1 (Doc B22 3.2, 3.4). Each command runs through the owner's public functions, writes one line to LogAwakenAI,
// never saves. The file-named outer namespace keeps the helpers apart from other cheat files in a unity build. Not in Shipping.
#if !UE_BUILD_SHIPPING
#include "AINPCFramework/AIMemoryComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/AISimulationSubsystem.h"
#include "AINPCFramework/AwarenessRegistry.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/DA_EnemyZoneList.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/EnemyZoneActor.h"
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/AssetManager.h"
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

namespace AICheatCommands{
namespace{
    const TCHAR* boolText(bool value){
        return value ? TEXT("yes") : TEXT("no");
    }

    bool requireHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            UE_LOG(LogAwakenAI, Warning, TEXT("%s is host-only (Doc B22 3.2)"), command);
            return false;
        }
        return true;
    }

    // player=<index> anywhere in the arguments; default 0.
    int32 parsePlayerIndex(const TArray<FString>& args){
        for(const FString& arg : args){
            if(arg.StartsWith(TEXT("player="))){
                return FCString::Atoi(*arg.RightChop(7));
            }
        }
        return 0;
    }

    APlayerState* playerStateOf(UWorld* world, int32 index){
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return gameState != nullptr && gameState->PlayerArray.IsValidIndex(index) ? gameState->PlayerArray[index].Get() : nullptr;
    }

    // An npcId, or "nearest" for the AI character nearest player 0.
    ABaseAICharacter* findNpc(UWorld* world, const FString& arg){
        if(world == nullptr){
            return nullptr;
        }
        if(!arg.Equals(TEXT("nearest"), ESearchCase::IgnoreCase)){
            FGuid id;
            return FGuid::Parse(arg, id) ? UAINPCLibrary::findByNpcId(world, id) : nullptr;
        }
        const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
        const FVector from = pawn != nullptr ? pawn->GetActorLocation() : FVector::ZeroVector;
        ABaseAICharacter* best = nullptr;
        float bestDistance = TNumericLimits<float>::Max();
        for(TActorIterator<ABaseAICharacter> iterator(world); iterator; ++iterator){
            const float distance = FVector::Dist(from, iterator->GetActorLocation());
            if(distance < bestDistance){
                best = *iterator;
                bestDistance = distance;
            }
        }
        return best;
    }

    FGameplayTag parseTag(const FString& text){
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(*text), false);
    }

    UDA_NPCProfile* findProfile(const FString& name){
        UAssetManager* manager = UAssetManager::GetIfInitialized();
        if(manager == nullptr){
            return nullptr;
        }
        const FSoftObjectPath path = manager->GetPrimaryAssetPath(FPrimaryAssetId(FPrimaryAssetType(TEXT("NPCProfile")), FName(*name)));
        return Cast<UDA_NPCProfile>(path.TryLoad());
    }

    // ---- Awaken.AI.KillZone ----
    void killZone(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.KillZone")) || args.Num() < 1){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.KillZone <zoneId>"));
            return;
        }
        UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
        const FName zoneId(*args[0]);
        const FS_ZoneRecord* record = zones != nullptr ? zones->findRecord(zoneId) : nullptr;
        if(record == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("KillZone: no zone %s"), *args[0]);
            return;
        }
        int32 killed = 0;
        for(const FGuid& id : record->residentIds.Array()){
            ABaseAICharacter* resident = zones->findLoadedResident(id);
            if(resident != nullptr && resident->getCombat() != nullptr){
                resident->getCombat()->confirmDeath(resident, nullptr, T_DamageType_Melee.GetTag());   // the real death path runs
                killed++;
            }
        }
        zones->markUnloadedResidentsDead(zoneId);
        AI_LOG(Log, world, "KillZone %s: %d loaded killed, state now %s", *args[0], killed, *UEnum::GetValueAsString(zones->getZoneState(zoneId)));
    }

    // ---- Awaken.AI.Freeze ----
    void freeze(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.Freeze"))){
            return;
        }
        UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(world);
        if(simulation == nullptr){
            return;
        }
        int32 count = 0;
        bool frozen = false;
        for(ABaseAICharacter* character : simulation->getRegistered()){
            ABaseAIController* controller = character->getAIController();
            if(controller == nullptr){
                continue;
            }
            if(controller->hasHold(T_AI_State_Frozen_Dev)){
                controller->removeHold(T_AI_State_Frozen_Dev);
            }else{
                controller->addHold(T_AI_State_Frozen_Dev);
                frozen = true;
            }
            count++;
        }
        AI_LOG(Log, world, "Freeze: %d AI %s", count, frozen ? TEXT("frozen") : TEXT("released"));
    }

    // ---- Awaken.AI.SpawnTest (TEMPORARY until R14's Awaken.AI.Spawn) ----
    void spawnTest(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.SpawnTest")) || args.Num() < 1){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.SpawnTest <profileAssetName> [count]"));
            return;
        }
        UDA_NPCProfile* profile = findProfile(args[0]);
        const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
        if(profile == nullptr || pawn == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("SpawnTest: no NPC profile %s, or no player"), *args[0]);
            return;
        }
        UClass* spawnClass = StaticLoadClass(ABaseAICharacter::StaticClass(), nullptr, TEXT("/Game/Awaken/AI/BP_AI_Test.BP_AI_Test_C"), nullptr, LOAD_Quiet | LOAD_NoWarn);
        if(spawnClass == nullptr){
            spawnClass = ABaseAICharacter::StaticClass();
        }
        const int32 count = args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*args[1]), 1, 20) : 1;
        for(int32 index = 0; index < count; index++){
            const FVector location = pawn->GetActorLocation() + pawn->GetActorForwardVector() * (500.0f + 150.0f * index) + FVector(0.0f, 0.0f, 50.0f);
            const FTransform transform(pawn->GetActorRotation() + FRotator(0.0f, 180.0f, 0.0f), location);
            ABaseAICharacter* character = world->SpawnActorDeferred<ABaseAICharacter>(spawnClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
            if(character == nullptr){
                continue;
            }
            FS_NPCSpawnContext context;
            context.npcId = FGuid::NewGuid();
            character->prepareSpawn(profile, context);
            character->FinishSpawning(transform);
            character->initializeFromSpawn(context);
            AI_LOG(Log, world, "SpawnTest: %s (%s) id %s", *character->GetName(), *profile->GetName(), *character->getNpcId().ToString());
        }
    }

    // ---- Awaken.AI.State ----
    void state(const TArray<FString>& args, UWorld* world){
        ABaseAICharacter* npc = findNpc(world, args.Num() > 0 ? args[0] : TEXT("nearest"));
        if(npc == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("State: no AI character"));
            return;
        }
        const UWoundedComponent* wounded = npc->getWounded();
        const UWeaponSelectionComponent* weapons = npc->getWeaponSelection();
        const UBossPhaseComponent* boss = npc->getBossPhases();
        AI_LOG(Log, world, "State %s: profile %s, aware %s, wounded %s, weapon %s, boss phase %d, hidden %s", *npc->getNpcId().ToString(),
            *GetNameSafe(npc->getProfile()), *UEnum::GetValueAsString(npc->getEnemyAwareState()),
            wounded != nullptr ? *UEnum::GetValueAsString(wounded->getWoundedState()) : TEXT("-"),
            weapons != nullptr ? *weapons->getSelectedWeaponItemId().ToString() : TEXT("-"), boss != nullptr ? boss->getCurrentPhase() : -1, boolText(npc->isPhaseHiddenNow()));
        if(!npc->HasAuthority()){
            return;   // a client reads only what it has: the replicated fields
        }
        const UGoalComponent* goal = npc->getGoal();
        const ABaseAIController* controller = npc->getAIController();
        const UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(world);
        FString holds;
        if(controller != nullptr){
            for(const FGameplayTag& reason : controller->getHoldReasons()){
                holds += reason.ToString() + TEXT(" ");
            }
        }
        const AActor* target = controller != nullptr && controller->getMemory() != nullptr ? controller->getMemory()->getAcquiredTarget() : nullptr;
        AI_LOG(Log, world, "State %s (host): faction %s, duty %s, order %s, tier %s, target %s, holds [%s], behavior started %s", *npc->getNpcId().ToString(),
            *UAINPCLibrary::getFactionOf(npc).ToString(), goal != nullptr ? *goal->getCurrentDuty().ToString() : TEXT("-"),
            goal != nullptr ? *goal->getOrderTag().ToString() : TEXT("-"), simulation != nullptr ? *UEnum::GetValueAsString(simulation->getTier(npc)) : TEXT("-"),
            *GetNameSafe(target), *holds, boolText(controller != nullptr && controller->isBehaviorStarted()));
    }

    // ---- Awaken.AI.Memory ----
    void memory(const TArray<FString>& args, UWorld* world){
        ABaseAICharacter* npc = findNpc(world, args.Num() > 0 ? args[0] : TEXT("nearest"));
        const ABaseAIController* controller = npc != nullptr ? npc->getAIController() : nullptr;
        const UAIMemoryComponent* memoryComponent = controller != nullptr ? controller->getMemory() : nullptr;
        if(!requireHost(world, TEXT("Awaken.AI.Memory")) || memoryComponent == nullptr){
            return;
        }
        AI_LOG(Log, world, "Memory %s: %d record(s), target %s", *npc->getNpcId().ToString(), memoryComponent->getRecords().Num(), *GetNameSafe(memoryComponent->getAcquiredTarget()));
        for(const FS_PerceptionRecord& record : memoryComponent->getRecords()){
            AI_LOG(Log, world, "  %s %s by %s at %s: confidence %.2f, age %.1f s", record.recordTypeTag.IsValid() ? *record.recordTypeTag.ToString() : TEXT("(other)"),
                *GetNameSafe(record.subject.Get()), *record.senseTag.ToString(), *record.location.ToCompactString(), memoryComponent->getCurrentConfidence(record),
                world->GetTimeSeconds() - record.timestamp);
        }
    }

    // ---- Awaken.AI.Detected ----
    void detected(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.Detected"))){
            return;
        }
        const APlayerState* player = playerStateOf(world, parsePlayerIndex(args));
        const UAwarenessRegistry* registry = UAwarenessRegistry::get(world);
        if(player == nullptr || registry == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("Detected: no such player"));
            return;
        }
        AI_LOG(Log, world, "Detected %s: detected %s, hunted %s, nearest aware hostile %.1f cm (nearby distance %.0f)", *player->GetPlayerName(),
            boolText(registry->isPlayerDetected(player, FVector::ZeroVector, false)), boolText(registry->isPlayerHunted(player)),
            registry->getNearestAwareHostileDistance(player), UAINPCSettings::get()->nearbyDistanceCm);
    }

    // ---- Awaken.AI.Noise ----
    void noise(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.Noise")) || args.Num() < 1){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.Noise <Noise.Tag> [loudness] [player=<i>]"));
            return;
        }
        const APlayerState* player = playerStateOf(world, parsePlayerIndex(args));
        APawn* pawn = player != nullptr ? player->GetPawn() : UGameplayStatics::GetPlayerPawn(world, 0);
        const UCombatServices* services = UCombatServices::get(world);
        if(pawn == nullptr || services == nullptr){
            return;
        }
        const float loudness = args.Num() > 1 && !args[1].StartsWith(TEXT("player=")) ? FCString::Atof(*args[1]) : 1.0f;
        services->reportNoise(pawn->GetActorLocation(), loudness, parseTag(args[0]), pawn);   // the real seam
        AI_LOG(Log, world, "Noise %s x%.2f at %s", *args[0], loudness, *pawn->GetActorLocation().ToCompactString());
    }

    // ---- Awaken.AI.Order ----
    void order(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.Order")) || args.Num() < 2){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.Order <npc|nearest> <AI.Duty.Tag> [player=<i>]"));
            return;
        }
        ABaseAICharacter* npc = findNpc(world, args[0]);
        APlayerState* player = playerStateOf(world, parsePlayerIndex(args));
        if(npc == nullptr || npc->getGoal() == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("Order: no AI character"));
            return;
        }
        const FGameplayTag refusal = npc->getGoal()->requestOrder(player, parseTag(args[1]));
        AI_LOG(Log, world, "Order %s %s: %s", *npc->getNpcId().ToString(), *args[1], refusal.IsValid() ? *refusal.ToString() : TEXT("OK"));
    }

    // ---- Awaken.AI.SetWeaponPriority ----
    void setWeaponPriority(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.SetWeaponPriority")) || args.Num() < 2){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.SetWeaponPriority <npc|nearest> itemId,itemId,... [player=<i>]"));
            return;
        }
        ABaseAICharacter* npc = findNpc(world, args[0]);
        if(npc == nullptr || npc->getWeaponSelection() == nullptr){
            return;
        }
        FS_WeaponPriorityList list;
        TArray<FString> ids;
        args[1].ParseIntoArray(ids, TEXT(","));
        for(const FString& id : ids){
            list.orderedItemIds.Add(FName(*id));
        }
        const FGameplayTag refusal = npc->getWeaponSelection()->requestWeaponPriority(playerStateOf(world, parsePlayerIndex(args)), list);
        AI_LOG(Log, world, "SetWeaponPriority %s: %s, selected %s", *npc->getNpcId().ToString(), refusal.IsValid() ? *refusal.ToString() : TEXT("OK"),
            *npc->getWeaponSelection()->getSelectedWeaponItemId().ToString());
    }

    // ---- Awaken.AI.Wound ----
    void wound(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.AI.Wound")) || args.Num() < 2){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.Wound <npc|nearest> <Injured|Wounded|Critical|Downed>"));
            return;
        }
        ABaseAICharacter* npc = findNpc(world, args[0]);
        const UDA_NPCProfile* profile = npc != nullptr ? npc->getProfile() : nullptr;
        const UAS_CoreVitals* vitals = npc != nullptr ? UStatsLibrary::getVitals(npc) : nullptr;
        if(profile == nullptr || vitals == nullptr){
            return;
        }
        const int64 value = StaticEnum<E_NPCWoundedState>()->GetValueByNameString(args[1]);
        const FS_WoundedThreshold* threshold = profile->woundedThresholds.FindByPredicate([value](const FS_WoundedThreshold& row){
            return static_cast<int64>(row.state) == value;
        });
        if(threshold == nullptr){
            UE_LOG(LogAwakenAI, Warning, TEXT("Wound: the profile has no %s threshold"), *args[1]);
            return;
        }
        // Through Stats, so the wounded path runs from the health change.
        UStatsLibrary::modifyHP(npc, vitals->getMaxHP() * threshold->atOrBelowHealthFraction - vitals->getCurrentHP(), T_DamageType_Melee.GetTag(), nullptr);
        npc->getWounded()->evaluateFromHealth();
        AI_LOG(Log, world, "Wound %s: now %s", *npc->getNpcId().ToString(), *UEnum::GetValueAsString(npc->getWounded()->getWoundedState()));
    }

    // ---- Awaken.AI.Faction ----
    void faction(const TArray<FString>& args, UWorld* world){
        const UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
        if(factions == nullptr || args.Num() < 2){
            UE_LOG(LogAwakenAI, Display, TEXT("Awaken.AI.Faction <Faction.A> <Faction.B>"));
            return;
        }
        const FGameplayTag first = parseTag(args[0]);
        const FGameplayTag second = parseTag(args[1]);
        AI_LOG(Log, world, "Faction %s -> %s: %s; %s -> %s: %s", *args[0], *args[1], *UEnum::GetValueAsString(factions->getRelation(first, second)),
            *args[1], *args[0], *UEnum::GetValueAsString(factions->getRelation(second, first)));
    }

    // ---- Awaken.AI.Tiers ----
    void tiersCommand(const TArray<FString>& args, UWorld* world){
        UAISimulationSubsystem* simulation = UAISimulationSubsystem::get(world);
        if(!requireHost(world, TEXT("Awaken.AI.Tiers")) || simulation == nullptr){
            return;
        }
        simulation->updateTiers();
        const APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
        for(const ABaseAICharacter* character : simulation->getRegistered()){
            AI_LOG(Log, world, "Tier %s: %s, %.0f cm from player 0", *character->getNpcId().ToString(), *UEnum::GetValueAsString(simulation->getTier(character)),
                pawn != nullptr ? FVector::Dist(pawn->GetActorLocation(), character->GetActorLocation()) : -1.0f);
        }
    }

    // ---- Awaken.AI.Zone ----
    void zone(const TArray<FString>& args, UWorld* world){
        const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(world);
        if(!requireHost(world, TEXT("Awaken.AI.Zone")) || zones == nullptr){
            return;
        }
        const TArray<FName> ids = args.Num() > 0 ? TArray<FName>{FName(*args[0])} : zones->getZoneIds();
        for(const FName& zoneId : ids){
            const FS_ZoneRecord* record = zones->findRecord(zoneId);
            if(record == nullptr){
                UE_LOG(LogAwakenAI, Warning, TEXT("Zone: no zone %s"), *zoneId.ToString());
                continue;
            }
            AI_LOG(Log, world, "Zone %s: %s, residents %d, pending %d, dead %d, retired %d, lost %d", *zoneId.ToString(), *UEnum::GetValueAsString(record->state),
                record->residentIds.Num(), record->pendingResidents.Num(), record->deadIds.Num(), record->retiredPlacedIds.Num(), record->lostIds.Num());
        }
    }

    // ---- Awaken.AI.Validate ----
    void validate(const TArray<FString>& args, UWorld* world){
        TArray<FString> errors;
        TArray<FString> warnings;
        const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(world);
        const UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
        if(factions != nullptr){
            factions->collectProblems(errors);
        }
        int32 profiles = 0;
        if(UAssetManager* manager = UAssetManager::GetIfInitialized()){
            TArray<FPrimaryAssetId> ids;
            manager->GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("NPCProfile")), ids);
            for(const FPrimaryAssetId& id : ids){
                if(const UDA_NPCProfile* profile = Cast<UDA_NPCProfile>(manager->GetPrimaryAssetPath(id).TryLoad())){
                    profile->collectProblems(catalog, factions, errors, warnings);
                    profiles++;
                }
            }
        }
        // Noise rows (problem 10): every Noise.* leaf B12 owns, plus R03's Noise.Firearm, needs a radius.
        for(const FGameplayTag& tag : {T_Noise_Walk.GetTag(), T_Noise_Crouch.GetTag(), T_Noise_Sprint.GetTag(), T_Noise_Fight.GetTag(), T_Noise_Build.GetTag(),
                                       T_Noise_Break.GetTag(), T_Noise_ItemDropped.GetTag(), T_Noise_Firearm.GetTag()}){
            if(UAINPCSettings::get()->findNoiseRadius(tag) <= 0.0f){
                errors.Add(FString::Printf(TEXT("UAINPCSettings.noiseList has no row for %s"), *tag.ToString()));
            }
        }
        // The zone lists, and the duplicate npcIds of the loaded map.
        for(const TSoftObjectPtr<UDA_EnemyZoneList>& soft : UAINPCSettings::get()->zoneLists){
            if(const UDA_EnemyZoneList* list = soft.LoadSynchronous()){
                list->collectProblems(errors);
            }
        }
        TMap<FGuid, FString> ids;
        for(TActorIterator<ABaseAICharacter> iterator(world); iterator; ++iterator){
            const FGuid id = iterator->getNpcId();
            if(!id.IsValid()){
                errors.Add(FString::Printf(TEXT("%s has no npcId"), *iterator->GetName()));
            }else if(const FString* other = ids.Find(id)){
                errors.Add(FString::Printf(TEXT("%s and %s share npcId %s"), **other, *iterator->GetName(), *id.ToString()));
            }else{
                ids.Add(id, iterator->GetName());
            }
        }
        for(const FString& line : errors){
            UE_LOG(LogAwakenAI, Error, TEXT("Awaken.AI.Validate: %s"), *line);
        }
        for(const FString& line : warnings){
            UE_LOG(LogAwakenAI, Warning, TEXT("Awaken.AI.Validate: %s"), *line);
        }
        AI_LOG(Log, world, "Awaken.AI.Validate: %d profile(s), %d faction(s), %d error(s), %d warning(s)", profiles, factions != nullptr ? factions->getFactionCount() : 0, errors.Num(), warnings.Num());
    }

#if WITH_EDITOR
    // ---- Awaken.AI.BuildZoneList (editor) ----
    struct FBakedResident{
        FGuid id;
        FName zoneId;
        FVector location = FVector::ZeroVector;
        FGameplayTag factionTag;
        FString name;
    };

    void collectZoneActors(UWorld* world, TArray<FS_EnemyZoneListRow>& zonesOut, TArray<FBakedResident>& residentsOut){
        auto visit = [&](AActor* actor){
            if(const AEnemyZoneActor* zoneActor = Cast<AEnemyZoneActor>(actor)){
                FS_EnemyZoneListRow row;
                row.zoneId = zoneActor->zoneId;
                row.boxTransform = zoneActor->getBox()->GetComponentTransform();
                row.boxExtent = zoneActor->getBox()->GetUnscaledBoxExtent();
                zonesOut.Add(row);
            }else if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor)){
                FBakedResident resident;
                resident.id = character->getNpcId();
                resident.zoneId = character->getZoneId();
                resident.location = character->GetActorLocation();
                resident.factionTag = character->getProfile() != nullptr ? character->getProfile()->factionTag : FGameplayTag();
                resident.name = character->GetName();
                residentsOut.Add(resident);
            }
        };
        if(UWorldPartition* partition = world->GetWorldPartition()){
            // Every placed actor, loaded or not (problem 29): unlike B02's BuildList, which sees only loaded actors.
            FWorldPartitionHelpers::FForEachActorWithLoadingParams params;
            params.ActorClasses = {AEnemyZoneActor::StaticClass(), ABaseAICharacter::StaticClass()};
            FWorldPartitionHelpers::ForEachActorWithLoading(partition, [&visit](const FWorldPartitionActorDescInstance* descriptor){
                if(AActor* actor = descriptor != nullptr ? descriptor->GetActor() : nullptr){
                    visit(actor);
                }
                return true;
            }, params);
            return;
        }
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            visit(*iterator);
        }
    }

    void buildZoneList(const TArray<FString>& args, UWorld* world){
        if(world == nullptr || world->IsGameWorld()){
            UE_LOG(LogAwakenAI, Warning, TEXT("Awaken.AI.BuildZoneList runs in the editor world only (not in PIE or a game)"));
            return;
        }
        TArray<FS_EnemyZoneListRow> zones;
        TArray<FBakedResident> residents;
        collectZoneActors(world, zones, residents);
        int32 problems = 0;
        for(const FBakedResident& resident : residents){
            int32 owner = INDEX_NONE;
            for(int32 index = 0; index < zones.Num(); index++){
                if(!resident.zoneId.IsNone()){
                    if(zones[index].zoneId == resident.zoneId){
                        owner = index;
                    }
                    continue;
                }
                const FVector local = zones[index].boxTransform.InverseTransformPosition(resident.location);
                const FVector& extent = zones[index].boxExtent;
                if(FMath::Abs(local.X) <= extent.X && FMath::Abs(local.Y) <= extent.Y && FMath::Abs(local.Z) <= extent.Z){
                    if(owner != INDEX_NONE){
                        UE_LOG(LogAwakenAI, Error, TEXT("BuildZoneList: %s is inside zones %s and %s and names neither"), *resident.name, *zones[owner].zoneId.ToString(), *zones[index].zoneId.ToString());
                        problems++;
                    }
                    owner = index;
                }
            }
            if(owner != INDEX_NONE && resident.id.IsValid()){
                zones[owner].placedResidentIds.Add(resident.id);
                zones[owner].residentFactions.Add(resident.id, resident.factionTag);
            }
        }
        const FString mapName = world->GetOutermost()->GetName();
        const FString assetName = FString::Printf(TEXT("ZL_%s"), *FPackageName::GetShortName(mapName));
        const FString packageName = UAINPCSettings::get()->zoneListFolder / assetName;
        UPackage* package = CreatePackage(*packageName);
        UDA_EnemyZoneList* list = FindObject<UDA_EnemyZoneList>(package, *assetName);
        if(list == nullptr){
            list = NewObject<UDA_EnemyZoneList>(package, *assetName, RF_Public | RF_Standalone);
            FAssetRegistryModule::AssetCreated(list);
        }
        list->mapName = FName(*mapName);
        list->zones = zones;
        list->MarkPackageDirty();
        FSavePackageArgs saveArgs;
        saveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        const FString fileName = FPackageName::LongPackageNameToFilename(packageName, FPackageName::GetAssetPackageExtension());
        const bool saved = UPackage::SavePackage(package, list, *fileName, saveArgs);
        // Reference it from the settings so the zone subsystem finds it.
        UAINPCSettings* settings = GetMutableDefault<UAINPCSettings>();
        const TSoftObjectPtr<UDA_EnemyZoneList> soft(list);
        if(!settings->zoneLists.Contains(soft)){
            settings->zoneLists.Add(soft);
            settings->TryUpdateDefaultConfigFile();
        }
        TArray<FString> listErrors;
        list->collectProblems(listErrors);
        for(const FString& line : listErrors){
            UE_LOG(LogAwakenAI, Error, TEXT("BuildZoneList: %s"), *line);
        }
        AI_LOG(Log, world, "BuildZoneList: %d zone(s), %d placed AI, %s %s (%d problem(s))", zones.Num(), residents.Num(), saved ? TEXT("saved") : TEXT("NOT saved"),
            *packageName, problems + listErrors.Num());
    }
#endif

    FAutoConsoleCommandWithWorldAndArgs cmdKillZone(TEXT("Awaken.AI.KillZone"), TEXT("Awaken.AI.KillZone <zoneId>. Host. Kills every loaded resident through Combat and marks unloaded ones dead."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&killZone));
    FAutoConsoleCommandWithWorldAndArgs cmdFreeze(TEXT("Awaken.AI.Freeze"), TEXT("Awaken.AI.Freeze. Host. Toggles the hold reason AI.State.Frozen.Dev on every AI."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&freeze));
    FAutoConsoleCommandWithWorldAndArgs cmdSpawnTest(TEXT("Awaken.AI.SpawnTest"), TEXT("Awaken.AI.SpawnTest <profileAssetName> [count]. Host. TEMPORARY until R14's Awaken.AI.Spawn."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&spawnTest));
    FAutoConsoleCommandWithWorldAndArgs cmdState(TEXT("Awaken.AI.State"), TEXT("Awaken.AI.State [npcId|nearest]. Prints what this machine has about the AI character."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&state));
    FAutoConsoleCommandWithWorldAndArgs cmdMemory(TEXT("Awaken.AI.Memory"), TEXT("Awaken.AI.Memory [npcId|nearest]. Host. Prints every memory record with its current confidence and age."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&memory));
    FAutoConsoleCommandWithWorldAndArgs cmdDetected(TEXT("Awaken.AI.Detected"), TEXT("Awaken.AI.Detected [player=<i>]. Host. isPlayerDetected, isPlayerHunted and the nearest aware hostile."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&detected));
    FAutoConsoleCommandWithWorldAndArgs cmdNoise(TEXT("Awaken.AI.Noise"), TEXT("Awaken.AI.Noise <Noise.Tag> [loudness] [player=<i>]. Host. Reports a noise at the player through the real seam."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&noise));
    FAutoConsoleCommandWithWorldAndArgs cmdOrder(TEXT("Awaken.AI.Order"), TEXT("Awaken.AI.Order <npcId|nearest> <AI.Duty.Tag> [player=<i>]. Host. Runs requestOrder."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&order));
    FAutoConsoleCommandWithWorldAndArgs cmdWeapons(TEXT("Awaken.AI.SetWeaponPriority"), TEXT("Awaken.AI.SetWeaponPriority <npcId|nearest> itemId,itemId,... [player=<i>]. Host."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&setWeaponPriority));
    FAutoConsoleCommandWithWorldAndArgs cmdWound(TEXT("Awaken.AI.Wound"), TEXT("Awaken.AI.Wound <npcId|nearest> <state>. Host. Sets health to the profile's threshold through Stats."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&wound));
    FAutoConsoleCommandWithWorldAndArgs cmdFaction(TEXT("Awaken.AI.Faction"), TEXT("Awaken.AI.Faction <Faction.A> <Faction.B>. Prints the relation from both sides."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&faction));
    FAutoConsoleCommandWithWorldAndArgs cmdTiers(TEXT("Awaken.AI.Tiers"), TEXT("Awaken.AI.Tiers. Host. Prints the tier of every registered AI."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&tiersCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdZone(TEXT("Awaken.AI.Zone"), TEXT("Awaken.AI.Zone [zoneId]. Host. Prints the zone record(s): state, residents, pending, dead, lost."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&zone));
    FAutoConsoleCommandWithWorldAndArgs cmdValidate(TEXT("Awaken.AI.Validate"), TEXT("Awaken.AI.Validate. Runs the B12 data check (profiles, factions, noise rows, zone lists, npcIds)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&validate));
#if WITH_EDITOR
    FAutoConsoleCommandWithWorldAndArgs cmdBuildZoneList(TEXT("Awaken.AI.BuildZoneList"), TEXT("Awaken.AI.BuildZoneList. Editor. Bakes UDA_EnemyZoneList for the open map (every placed actor)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&buildZoneList));
#endif
}
}
#endif
