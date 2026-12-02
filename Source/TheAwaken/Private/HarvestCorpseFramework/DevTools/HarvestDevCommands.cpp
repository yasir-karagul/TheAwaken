// Doc B22 3.2, 3.4, 3.5. The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
// Not in a Shipping build (the R12 cheat commands use the same guard).
#if !UE_BUILD_SHIPPING
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace HarvestDevCommands{
namespace{
    APawn* firstPawn(UWorld* world){
        return world != nullptr ? UGameplayStatics::GetPlayerPawn(world, 0) : nullptr;
    }

    bool requireHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("%s is host-only (Doc B22 3.2)"), command);
            return false;
        }
        return true;
    }

    template<typename ActorClass, typename Predicate>
    ActorClass* nearest(UWorld* world, const FVector& from, float maxDistance, Predicate accept){
        ActorClass* best = nullptr;
        float bestDistance = maxDistance;
        for(TActorIterator<ActorClass> iterator(world); iterator; ++iterator){
            const float distance = FVector::Dist(from, iterator->GetActorLocation());
            if(distance < bestDistance && accept(**iterator)){
                best = *iterator;
                bestDistance = distance;
            }
        }
        return best;
    }

    void spawnCorpseCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.SpawnCorpse")) || args.Num() < 1){
            UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Harvest.SpawnCorpse <archetypeTag> [weaponItemId]"));
            return;
        }
        const FGameplayTag tag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*args[0]), false);
        const UHarvestServices* services = UHarvestServices::get(world);
        const UDA_HarvestProfile* profile = services != nullptr ? services->findProfile(tag) : nullptr;
        APawn* pawn = firstPawn(world);
        UHarvestSubsystem* harvest = UHarvestSubsystem::get(world);
        if(profile == nullptr || pawn == nullptr || harvest == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("SpawnCorpse: no profile for %s, or no player"), *args[0]);
            return;
        }
        const ACharacter* character = Cast<ACharacter>(pawn);
        USkeletalMesh* mesh = character != nullptr && character->GetMesh() != nullptr ? character->GetMesh()->GetSkeletalMeshAsset() : nullptr;
        const FTransform transform(pawn->GetActorRotation(), pawn->GetActorLocation() + pawn->GetActorForwardVector() * 200.0f + FVector(0.0f, 0.0f, 50.0f));
        const FName weapon = args.Num() > 1 ? FName(*args[1]) : NAME_None;
        AHarvestableCorpseActor* corpse = harvest->spawnCorpse(profile, tag, mesh, transform, weapon, FVector::ZeroVector);
        UE_LOG(LogAwakenHarvest, Display, TEXT("SpawnCorpse: %s (%s)"), *GetNameSafe(corpse), *profile->GetName());
    }

    void completeCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Complete"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableCorpseActor* corpse = pawn != nullptr ? nearest<AHarvestableCorpseActor>(world, pawn->GetActorLocation(), 1000.0f, [](const AHarvestableCorpseActor&){
            return true;
        }) : nullptr;
        if(corpse == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Complete: no corpse within 10 m"));
            return;
        }
        if(args.Num() > 0){
            corpse->setToolKindOverrideForTest(args[0].Equals(TEXT("tool"), ESearchCase::IgnoreCase) ? E_HarvestToolKind::Tool : E_HarvestToolKind::BareHanded);
        }
        const FS_HarvestCompletedMessage result = corpse->completeHarvest(pawn);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Complete: %d stacks, stored %d, dropped %d, carried %d"), result.itemsGranted.Num(), result.quantityStored, result.quantityDropped, result.quantityCarried);
    }

    void carryCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Carry"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableCorpseActor* corpse = pawn != nullptr ? nearest<AHarvestableCorpseActor>(world, pawn->GetActorLocation(), 1000.0f, [](const AHarvestableCorpseActor& candidate){
            return candidate.getCorpseState() != E_CorpseState::Carried;
        }) : nullptr;
        UHarvestRequestComponent* requests = UHarvestRequestComponent::findOn(pawn);
        if(corpse == nullptr || requests == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Carry: no corpse within 10 m, or the pawn has no UHarvestRequestComponent (HV11.3)"));
            return;
        }
        const FGameplayTag reason = requests->handleCarryCorpseRequest(corpse);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Carry: %s"), reason.IsValid() ? *reason.ToString() : TEXT("accepted"));
    }

    void fellCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Fell"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableTreeActor* tree = pawn != nullptr ? nearest<AHarvestableTreeActor>(world, pawn->GetActorLocation(), 3000.0f, [](const AHarvestableTreeActor& candidate){
            return candidate.getTreeState() == E_TreeState::Standing;
        }) : nullptr;
        if(tree == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Fell: no standing tree within 30 m"));
            return;
        }
        tree->fell(pawn, pawn->GetActorForwardVector());
    }

    void removeRootCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.RemoveRoot"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableTreeActor* tree = pawn != nullptr ? nearest<AHarvestableTreeActor>(world, pawn->GetActorLocation(), 3000.0f, [](const AHarvestableTreeActor& candidate){
            return candidate.getTreeState() == E_TreeState::Stump;
        }) : nullptr;
        UHarvestSubsystem* harvest = UHarvestSubsystem::get(world);
        const bool removed = tree != nullptr && harvest != nullptr && harvest->removeRoot(*tree, pawn);
        UE_LOG(LogAwakenHarvest, Display, TEXT("RemoveRoot: %s"), removed ? TEXT("removed") : TEXT("no stump within 30 m"));
    }

    void evaluateTreesCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.EvaluateTrees"))){
            return;
        }
        const UTimeSubsystem* time = UTimeSubsystem::get(world);
        const int64 today = time != nullptr ? time->getDaysPassed() : 0;
        const int64 now = time != nullptr ? time->getGameTime() : 0;
        const int64 day = args.Num() > 0 ? FCString::Atoi64(*args[0]) : today;
        // A day in the future is evaluated as if it had started already (dev only; R12's Awaken.Time.SetDay is the real way).
        const int64 evaluationTime = now + (day - today) * FHarvestMath::gameSecondsPerDay;
        if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(world)){
            harvest->evaluateTreesUpTo(day, evaluationTime);
            UE_LOG(LogAwakenHarvest, Display, TEXT("EvaluateTrees: up to day %lld, %d records left"), day, harvest->getTreeRecords().Num());
        }
    }

    const TCHAR* stateName(E_CorpseState state){
        switch(state){
            case E_CorpseState::Lying:
                return TEXT("Lying");
            case E_CorpseState::Harvesting:
                return TEXT("Harvesting");
            case E_CorpseState::Carried:
                return TEXT("Carried");
        }
        return TEXT("?");
    }

    const TCHAR* treeStateName(E_TreeState state){
        switch(state){
            case E_TreeState::Standing:
                return TEXT("Standing");
            case E_TreeState::Stump:
                return TEXT("Stump");
            case E_TreeState::RootRemoved:
                return TEXT("RootRemoved");
        }
        return TEXT("?");
    }

    void dumpCommand(const TArray<FString>& args, UWorld* world){
        for(TActorIterator<AHarvestableCorpseActor> iterator(world); iterator; ++iterator){
            UE_LOG(LogAwakenHarvest, Display, TEXT("corpse %s: %s, %s, life %.0f s%s, harvester %s, settled %d"), *iterator->GetName(), *iterator->getArchetypeTag().ToString(),
                   stateName(iterator->getCorpseState()), iterator->getDespawnRemainingSeconds(), iterator->isDespawnPaused() ? TEXT(" (paused)") : TEXT(""),
                   *GetNameSafe(iterator->getHarvester()), iterator->isSettled() ? 1 : 0);
        }
        if(const UHarvestSubsystem* harvest = UHarvestSubsystem::get(world)){
            for(const TPair<FGuid, FS_TreeRecord>& pair : harvest->getTreeRecords()){
                const FS_TreeRecord& record = pair.Value;
                UE_LOG(LogAwakenHarvest, Display, TEXT("tree %s (%s): %s stage %d, cut day %lld, regrow %d days, postponed %d, evaluated to day %lld"), *record.treeId.ToString(),
                       *record.treeTypeId.ToString(), treeStateName(record.state), record.stage, record.cutDay, record.regrowDays, record.postponedDays, record.lastEvaluatedDay);
            }
        }
        if(const UHarvestServices* services = UHarvestServices::get(world)){
            if(const UStubTreeRegrowthSpotQuery* spot = Cast<UStubTreeRegrowthSpotQuery>(services->getRegrowthSpotQuery())){
                UE_LOG(LogAwakenHarvest, Display, TEXT("stub spot query: %d calls (owner Doc B01)"), spot->callCount);
            }
            if(const UStubTreeRegrowthLineSink* sink = Cast<UStubTreeRegrowthLineSink>(services->getRegrowthLineSink())){
                UE_LOG(LogAwakenHarvest, Display, TEXT("stub line sink: %d calls (owner Doc B09)"), sink->callCount);
            }
        }
    }

    void validateCommand(const TArray<FString>& args, UWorld* world){
        TArray<FString> errors;
        if(const UHarvestServices* services = UHarvestServices::get(world)){
            services->validateContent(errors);
        }
        TMap<FGuid, FString> seen;
        for(TActorIterator<AHarvestableTreeActor> iterator(world); iterator; ++iterator){
            if(!iterator->getTreeId().IsValid()){
                errors.Add(FString::Printf(TEXT("tree %s has no tree type"), *iterator->GetName()));
                continue;
            }
            if(const FString* other = seen.Find(iterator->getTreeId())){
                errors.Add(FString::Printf(TEXT("trees %s and %s share the id %s: move one at least one grid cell (HD16)"), **other, *iterator->GetName(), *iterator->getTreeId().ToString()));
            }else{
                seen.Add(iterator->getTreeId(), iterator->GetName());
            }
        }
        for(const FString& error : errors){
            UE_LOG(LogAwakenHarvest, Error, TEXT("Validate: %s"), *error);
        }
        UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Harvest.Validate: %d error(s)"), errors.Num());
    }

    // ---- Debug view (Doc B22 3.5) ----
    FTimerHandle debugTimer;
    TWeakObjectPtr<UWorld> debugWorld;

    void drawDebug(){
        UWorld* world = debugWorld.Get();
        if(world == nullptr){
            return;
        }
        for(TActorIterator<AHarvestableCorpseActor> iterator(world); iterator; ++iterator){
            const FString text = FString::Printf(TEXT("%s %s %.0fs%s %s"), *iterator->getArchetypeTag().ToString(), stateName(iterator->getCorpseState()),
                                                 iterator->getDespawnRemainingSeconds(), iterator->isDespawnPaused() ? TEXT("(p)") : TEXT(""), *GetNameSafe(iterator->getHarvester()));
            DrawDebugString(world, iterator->GetActorLocation() + FVector(0.0f, 0.0f, 80.0f), text, nullptr, FColor::Yellow, 0.3f, true);
        }
        for(TActorIterator<AHarvestableTreeActor> iterator(world); iterator; ++iterator){
            if(iterator->getTreeState() != E_TreeState::Standing){
                const FString text = FString::Printf(TEXT("%s stage %d"), treeStateName(iterator->getTreeState()), iterator->getStage());
                DrawDebugString(world, iterator->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), text, nullptr, FColor::Green, 0.3f, true);
            }
        }
    }

    void debugViewCommand(const TArray<FString>& args, UWorld* world){
        if(world == nullptr){
            return;
        }
        FTimerManager& timers = world->GetTimerManager();
        if(debugWorld.Get() == world && timers.IsTimerActive(debugTimer)){
            timers.ClearTimer(debugTimer);
            debugWorld.Reset();
            UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Debug.Harvest off"));
            return;
        }
        debugWorld = world;
        timers.SetTimer(debugTimer, FTimerDelegate::CreateStatic(&drawDebug), 0.25f, true);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Debug.Harvest on"));
    }

    FAutoConsoleCommandWithWorldAndArgs cmdSpawnCorpse(TEXT("Awaken.Harvest.SpawnCorpse"), TEXT("<archetypeTag> [weaponItemId]: a corpse in front of player 0. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&spawnCorpseCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdComplete(TEXT("Awaken.Harvest.Complete"), TEXT("[tool|bare]: complete a harvest of the nearest corpse. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&completeCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdCarry(TEXT("Awaken.Harvest.Carry"), TEXT("player 0 asks to carry the nearest corpse. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&carryCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdFell(TEXT("Awaken.Harvest.Fell"), TEXT("the nearest standing tree falls. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&fellCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdRemoveRoot(TEXT("Awaken.Harvest.RemoveRoot"), TEXT("remove the root of the nearest stump. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&removeRootCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdEvaluate(TEXT("Awaken.Harvest.EvaluateTrees"), TEXT("[day]: evaluate tree regrowth up to a day. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&evaluateTreesCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdDump(TEXT("Awaken.Harvest.Dump"), TEXT("corpses, tree records, stub seams"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&dumpCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdValidate(TEXT("Awaken.Harvest.Validate"), TEXT("the Harvest content check (Doc02 19.8)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&validateCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdDebug(TEXT("Awaken.Debug.Harvest"), TEXT("toggle the Harvest debug view (Doc B22 3.5)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&debugViewCommand));
}
}

#endif
