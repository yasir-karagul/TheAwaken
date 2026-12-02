#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "StructUtils/InstancedStruct.h"
#include "TimerManager.h"

// ---------- Tree actors (any machine) ----------

void UHarvestSubsystem::registerTreeActor(AHarvestableTreeActor* tree){
    if(tree == nullptr || !tree->getTreeId().IsValid()){
        return;
    }
    treeActors.Add(tree->getTreeId(), tree);
    E_TreeState state = E_TreeState::Standing;
    int32 stage = 0;
    getTreeView(tree->getTreeId(), state, stage);
    tree->applyTreeState(state, stage);   // 3.6: "the area streams in: each tree is shown from its record"
}

void UHarvestSubsystem::unregisterTreeActor(AHarvestableTreeActor* tree){
    if(tree != nullptr){
        treeActors.Remove(tree->getTreeId());   // 3.6: "the tree actors go with the area. The records stay"
    }
}

void UHarvestSubsystem::getTreeView(const FGuid& treeId, E_TreeState& outState, int32& outStage) const{
    outState = E_TreeState::Standing;
    outStage = 0;
    if(isServer()){
        if(const FS_TreeRecord* record = treeRecords.Find(treeId)){
            outState = record->state;
            outStage = record->stage;
        }
        return;
    }
    const AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    const UCutTreesCarrierComponent* carrier = gameState != nullptr ? gameState->getCutTrees() : nullptr;
    if(carrier == nullptr){
        return;
    }
    for(const FS_CutTreeView& view : carrier->getCutTrees()){
        if(view.treeId == treeId){
            outState = view.state;
            outStage = view.stage;
            return;
        }
    }
}

void UHarvestSubsystem::applyToActor(const FGuid& treeId){
    const TWeakObjectPtr<AHarvestableTreeActor>* found = treeActors.Find(treeId);
    AHarvestableTreeActor* tree = found != nullptr ? found->Get() : nullptr;
    if(tree == nullptr){
        return;   // its area is not loaded: the record is enough (3.6)
    }
    E_TreeState state = E_TreeState::Standing;
    int32 stage = 0;
    getTreeView(treeId, state, stage);
    tree->applyTreeState(state, stage);
}

void UHarvestSubsystem::applyCutTreeViews(const TArray<FS_CutTreeView>& views, const TArray<FS_CutTreeView>& previous){
    // Every id that is in either list may have changed: re-apply it and raise Harvest.Tree.Changed for a real change (HD12).
    TMap<FGuid, FS_CutTreeView> before;
    for(const FS_CutTreeView& view : previous){
        before.Add(view.treeId, view);
    }
    TSet<FGuid> seen;
    UWorld* world = GetWorld();
    const bool canRaise = world != nullptr && UGameplayMessageSubsystem::HasInstance(world);
    const auto raise = [world, canRaise](const FGuid& treeId, E_TreeState state, int32 stage){
        if(!canRaise){
            return;
        }
        FS_HarvestTreeChangedMessage message;
        message.treeId = treeId;
        message.state = state;
        message.stage = stage;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Tree_Changed, message);
    };
    for(const FS_CutTreeView& view : views){
        seen.Add(view.treeId);
        const FS_CutTreeView* old = before.Find(view.treeId);
        if(old == nullptr || old->state != view.state || old->stage != view.stage){
            applyToActor(view.treeId);
            raise(view.treeId, view.state, view.stage);
        }
    }
    for(const FS_CutTreeView& view : previous){
        if(!seen.Contains(view.treeId)){
            applyToActor(view.treeId);   // gone from the list: standing again
            raise(view.treeId, E_TreeState::Standing, 0);
        }
    }
}

// ---------- Records (host) ----------

FS_TreeRecord& UHarvestSubsystem::addCutRecord(const FGuid& treeId, FName treeTypeId, const FVector& location, float yaw, int64 cutGameTime, int64 cutDay){
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_TreeType* type = services != nullptr ? services->findTreeType(treeTypeId) : nullptr;
    FS_TreeRecord record;
    record.treeId = treeId;
    record.treeTypeId = treeTypeId;
    record.location = location;
    record.yaw = yaw;
    record.state = E_TreeState::Stump;
    record.stage = 0;
    record.cutGameTime = cutGameTime;
    record.cutDay = cutDay;
    record.lastEvaluatedDay = cutDay;
    // A106 S3-F20: rolled once, now.
    record.regrowDays = type != nullptr ? FHarvestMath::rollRegrowDays(type->regrowMinDays, type->regrowMaxDays, regrowStream) : 11;
    return treeRecords.Add(treeId, record);
}

bool UHarvestSubsystem::getClockNow(int64& outDay, int64& outGameTime) const{
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(time == nullptr || !time->isClockReady()){
        outDay = 0;
        outGameTime = 0;
        return false;
    }
    outDay = time->getDaysPassed();
    outGameTime = time->getGameTime();
    return true;
}

bool UHarvestSubsystem::recordTreeCut(const AHarvestableTreeActor& tree){
    if(!isServer() || tree.getTreeType() == nullptr){
        return false;
    }
    int64 day = 0;
    int64 gameTime = 0;
    if(!getClockNow(day, gameTime)){
        HARVEST_LOG(Warning, this, "tree %s not cut: R12's clock is not ready yet", *tree.GetName());
        return false;
    }
    const FS_TreeRecord& record = addCutRecord(tree.getTreeId(), tree.getTreeType()->treeTypeId, tree.GetActorLocation(), tree.GetActorRotation().Yaw, gameTime, day);
    HARVEST_LOG(Log, this, "tree %s cut on day %lld at game time %lld: regrows in %d days", *record.treeId.ToString(), day, gameTime, record.regrowDays);
    pushCutTrees();
    scheduleNextDay();
    return true;
}

bool UHarvestSubsystem::removeRoot(const AHarvestableTreeActor& tree, AActor* instigator){
    return removeRootById(tree.getTreeId(), instigator);
}

bool UHarvestSubsystem::removeRootById(const FGuid& treeId, AActor* instigator){
    FS_TreeRecord* record = isServer() ? treeRecords.Find(treeId) : nullptr;
    if(record == nullptr || record->state != E_TreeState::Stump){
        return false;
    }
    record->state = E_TreeState::RootRemoved;   // 3.5: "the tree does not come back"
    record->stage = 0;
    HARVEST_LOG(Log, this, "root of tree %s removed by %s: it never regrows", *record->treeId.ToString(), *GetNameSafe(instigator));
    pushCutTrees();
    scheduleNextDay();   // may stop the day timer
    return true;
}

bool UHarvestSubsystem::hasWaitingTree() const{
    for(const TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        if(pair.Value.isWaitingToRegrow()){
            return true;
        }
    }
    return false;
}

// ---------- Regrowth (HD20, HD21, HD24) ----------

bool UHarvestSubsystem::evaluateRecordForDay(FS_TreeRecord& record, int64 day, int64 evaluationGameTime){
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_TreeType* type = services != nullptr ? services->findTreeType(record.treeTypeId) : nullptr;
    if(type == nullptr || !record.isWaitingToRegrow()){
        return false;
    }
    const int32 stageCount = type->getStageCount();
    const int32 target = FHarvestMath::stageForCountedDays(FHarvestMath::countedDays(record, evaluationGameTime), record.regrowDays, stageCount);
    if(target <= record.stage){
        return false;
    }
    const FBox box = AHarvestableTreeActor::makeRegrowthBox(*type, record.location, record.yaw);
    FString blocker;
    UObject* spotQuery = services->getRegrowthSpotQuery();
    if(spotQuery != nullptr && IBPI_TreeRegrowthSpotQuery::Execute_isRegrowthSpotBlocked(spotQuery, this, box, blocker)){
        record.postponedDays += 1;   // 3.5: postponed, retried each day; pieces are never destroyed
        HARVEST_LOG(Log, this, "tree %s: regrowth postponed on day %lld (%s on the spot)", *record.treeId.ToString(), day, *blocker);
        return true;
    }
    record.stage = target;
    if(UObject* lineSink = services->getRegrowthLineSink()){
        const int32 removed = IBPI_TreeRegrowthLineSink::Execute_destroyLinesTouchingBox(lineSink, this, box);   // 3.5, Doc B09 3.5
        if(removed > 0){
            HARVEST_LOG(Log, this, "tree %s: its growth removed %d rope line(s)", *record.treeId.ToString(), removed);
        }
    }
    if(record.stage >= stageCount){
        record.state = E_TreeState::Standing;   // the record is removed by the caller
    }
    HARVEST_LOG(Log, this, "tree %s: stage %d of %d on day %lld", *record.treeId.ToString(), record.stage, stageCount, day);
    return true;
}

void UHarvestSubsystem::evaluateTreesUpTo(int64 day, int64 evaluationGameTime){
    if(!isServer()){
        return;
    }
    bool changed = false;
    TArray<FGuid> grownBack;
    for(TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        FS_TreeRecord& record = pair.Value;
        // HD24: each day not seen yet is one chance, in order. R12's days are a fixed 86400 game seconds apart.
        for(int64 next = record.lastEvaluatedDay + 1; next <= day && record.isWaitingToRegrow(); next++){
            const int64 timeOfThatDay = evaluationGameTime - (day - next) * FHarvestMath::gameSecondsPerDay;
            changed |= evaluateRecordForDay(record, next, timeOfThatDay);
            record.lastEvaluatedDay = next;
        }
        if(record.state == E_TreeState::Standing){
            grownBack.Add(pair.Key);
        }
    }
    for(const FGuid& treeId : grownBack){
        treeRecords.Remove(treeId);   // a standing tree has no record (3.6)
        HARVEST_LOG(Log, this, "tree %s stands again", *treeId.ToString());
    }
    if(changed || grownBack.Num() > 0){
        pushCutTrees();
    }
}

void UHarvestSubsystem::scheduleNextDay(){
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!isServer() || time == nullptr){
        return;
    }
    if(!hasWaitingTree()){
        time->cancelTimer(dayTimer);
        scheduledDay = -1;
        return;
    }
    if(!time->isClockReady()){
        // R12 has not restored or created its clock yet: try again next tick (the PD18 pattern of the B10 guide). A world whose clock
        // never starts (a map with no game mode) gives up after a few seconds instead of waking every tick forever.
        if(clockWaitTicks++ > 600){
            HARVEST_LOG(Warning, this, "R12 clock never became ready: tree regrowth is not scheduled in this world");
            return;
        }
        if(UWorld* world = GetWorld()){
            world->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UHarvestSubsystem::scheduleNextDay));
        }
        return;
    }
    clockWaitTicks = 0;
    const int64 nextDay = time->getDaysPassed() + 1;
    if(scheduledDay == nextDay){
        return;
    }
    time->cancelTimer(dayTimer);
    scheduledDay = nextDay;
    dayTimer = time->scheduleAtDayStart(nextDay, FD_TimeDue::CreateUObject(this, &UHarvestSubsystem::onDayDue));
}

void UHarvestSubsystem::onDayDue(const FS_TimerHandle& handle, int64 dueGameTime){
    const int64 day = scheduledDay;
    scheduledDay = -1;
    // R12 hands us the timer's own due time even during a skip (FD_TimeDue): the start of the day that began, not "now".
    evaluateTreesUpTo(day, dueGameTime);
    scheduleNextDay();
}

// ---------- The carrier (HD22) ----------

void UHarvestSubsystem::pushCutTrees(){
    TArray<FS_CutTreeView> views;
    views.Reserve(treeRecords.Num());
    for(const TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        FS_CutTreeView view;
        view.treeId = pair.Key;
        view.state = pair.Value.state;
        view.stage = pair.Value.stage;
        views.Add(view);
    }
    AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    UCutTreesCarrierComponent* carrier = gameState != nullptr ? gameState->getCutTrees() : nullptr;
    const TArray<FS_CutTreeView> previous = carrier != nullptr ? carrier->getCutTrees() : TArray<FS_CutTreeView>();
    if(carrier != nullptr){
        carrier->setCutTrees(views);
    }
    // The host shows the change itself (an OnRep does not run on the machine that sets the value).
    if(carrier != nullptr){
        applyCutTreeViews(views, previous);
    }else{
        for(const TPair<FGuid, TWeakObjectPtr<AHarvestableTreeActor>>& pair : treeActors){
            applyToActor(pair.Key);   // no GameState (an automation world): apply straight from the records
        }
    }
}

// ---------- Save (Doc R13; HD23) ----------

void UHarvestSubsystem::registerWithSave(UWorld& world){
    USaveSubsystem* save = world.GetGameInstance() != nullptr ? world.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr){
        save->registerParticipant(this);
    }
}

FName UHarvestSubsystem::getSaveKey_Implementation() const{
    return TEXT("Harvest.Trees");   // never rename after release (Doc02 19.3)
}

E_SaveScope UHarvestSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UHarvestSubsystem::getSnapshotVersion_Implementation() const{
    return 1;
}

APlayerState* UHarvestSubsystem::getSaveOwner_Implementation() const{
    return nullptr;
}

bool UHarvestSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    FS_HarvestTreesSaveSnapshot data;
    treeRecords.GenerateValueArray(data.trees);
    snapshot = FInstancedStruct::Make(data);   // an empty list is a valid record: "no tree is cut"
    return true;
}

bool UHarvestSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_HarvestTreesSaveSnapshot* data = snapshot.GetPtr<FS_HarvestTreesSaveSnapshot>();
    if(data == nullptr){
        return false;
    }
    const UHarvestServices* services = UHarvestServices::get(this);
    treeRecords.Reset();
    for(const FS_TreeRecord& record : data->trees){
        if(services != nullptr && services->findTreeType(record.treeTypeId) == nullptr){
            HARVEST_LOG(Warning, this, "save: unknown tree type %s for tree %s, skipped (Doc R13 3.11)", *record.treeTypeId.ToString(), *record.treeId.ToString());
            continue;
        }
        treeRecords.Add(record.treeId, record);
    }
    HARVEST_LOG(Log, this, "restored %d cut-tree records", treeRecords.Num());
    // A93 EX6: nothing is advanced by the load itself. The carrier and the loaded actors show the records; the next day timer is set
    // once R12's clock is ready (scheduleNextDay retries next tick).
    pushCutTrees();
    scheduledDay = -1;
    scheduleNextDay();
    return true;
}

bool UHarvestSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // version 1 is the first: no step exists yet
}

bool UHarvestSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}
