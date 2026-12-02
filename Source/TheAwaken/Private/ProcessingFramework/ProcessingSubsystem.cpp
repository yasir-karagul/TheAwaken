#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- lifecycle

UProcessingSubsystem* UProcessingSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UProcessingSubsystem>() : nullptr;
}

bool UProcessingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UProcessingSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // Building first: the heat gate reads its records, the listeners hear its messages.
    Collection.InitializeDependency<UBuildingSubsystem>();
    loadAllRecipes();
    ensureListeners();
    PROCESSING_LOG(Log, this, "Processing framework started (%d recipe(s))", recipes.Num());
}

void UProcessingSubsystem::OnWorldBeginPlay(UWorld& InWorld){
    Super::OnWorldBeginPlay(InWorld);
    ensureListeners();
    USaveSubsystem* save = InWorld.GetGameInstance() != nullptr ? InWorld.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr && isServer()){
        save->registerParticipant(this);   // Doc R13 3.4: Processing jobs are World state
    }
}

void UProcessingSubsystem::Deinitialize(){
    const UWorld* world = GetWorld();
    USaveSubsystem* save = (world != nullptr && world->GetGameInstance() != nullptr) ? world->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr){
        save->unregisterParticipant(this);
    }
    litHandle.Unregister();
    extinguishedHandle.Unregister();
    collapsedHandle.Unregister();
    destroyedHandle.Unregister();
    TArray<FGuid> ids;
    stationTimers.GetKeys(ids);
    for(const FGuid& id : ids){
        cancelStationTimer(id);
    }
    stations.Reset();
    loadedStations.Reset();
    Super::Deinitialize();
}

bool UProcessingSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

void UProcessingSubsystem::ensureListeners(){
    UWorld* world = GetWorld();
    if(litHandle.IsValid() || world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    // 3.3: the heat gate (B01 3.7 messages). PD16: a station lost by collapse or damage.
    litHandle = router.RegisterListener(T_Building_Light_Lit.GetTag(), this, &UProcessingSubsystem::onLightMessage);
    extinguishedHandle = router.RegisterListener(T_Building_Light_Extinguished.GetTag(), this, &UProcessingSubsystem::onLightMessage);
    collapsedHandle = router.RegisterListener(T_Building_Piece_Collapsed.GetTag(), this, &UProcessingSubsystem::onPieceLost);
    destroyedHandle = router.RegisterListener(T_Building_Piece_Destroyed.GetTag(), this, &UProcessingSubsystem::onPieceLost);
}

// ---------------------------------------------------------------- recipes

void UProcessingSubsystem::loadAllRecipes(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_ProcessingRecipe::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerRecipe(Cast<UDA_ProcessingRecipe>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UProcessingSubsystem::registerRecipe(UDA_ProcessingRecipe* recipe){
    if(recipe == nullptr || recipe->recipeId.IsNone()){
        PROCESSING_LOG(Error, this, "A processing recipe without recipeId was not registered (%s)", *GetNameSafe(recipe));
        return;
    }
    if(recipes.Contains(recipe->recipeId)){
        PROCESSING_LOG(Error, this, "Duplicate processing recipe %s: %s was not registered", *recipe->recipeId.ToString(), *recipe->GetName());
        return;
    }
    recipes.Add(recipe->recipeId, recipe);
    recipesByInput.Add(recipe->inputItemId, recipe->recipeId);
}

void UProcessingSubsystem::resetRecipesForTest(){
    recipes.Reset();
    recipesByInput.Reset();
}

const UDA_ProcessingRecipe* UProcessingSubsystem::getRecipe(FName recipeId) const{
    const TObjectPtr<UDA_ProcessingRecipe>* found = recipes.Find(recipeId);
    return found != nullptr ? found->Get() : nullptr;
}

const UDA_ProcessingRecipe* UProcessingSubsystem::findRecipe(FName processedItemId, const FGameplayTagContainer& stationTags, bool isContainerInput) const{
    TArray<FName> candidates;
    recipesByInput.MultiFind(processedItemId, candidates);
    for(const FName& recipeId : candidates){
        const UDA_ProcessingRecipe* recipe = getRecipe(recipeId);
        if(recipe != nullptr && recipe->convertsContainerContents == isContainerInput && stationTags.HasTag(recipe->requiredStationTag)){
            return recipe;   // 3.1: "inserting a compatible input looks up the matching recipe"
        }
    }
    return nullptr;
}

void UProcessingSubsystem::validateRecipes(TArray<FString>& outErrors) const{
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    if(catalog == nullptr){
        outErrors.Add(TEXT("Processing: no item catalog, nothing can be checked"));
        return;
    }
    TSet<FString> pairs;
    for(const TPair<FName, TObjectPtr<UDA_ProcessingRecipe>>& pair : recipes){
        const UDA_ProcessingRecipe* recipe = pair.Value;
        if(recipe == nullptr){
            continue;
        }
        if(catalog->getDefinition(recipe->inputItemId) == nullptr || catalog->getDefinition(recipe->outputItemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("recipe %s names an item that does not exist (Doc02 19.8)"), *pair.Key.ToString()));
        }
        // Two recipes for the same input at the same station kind would make the lookup ambiguous.
        const FString key = FString::Printf(TEXT("%s|%s|%d"), *recipe->inputItemId.ToString(), *recipe->requiredStationTag.ToString(), recipe->convertsContainerContents ? 1 : 0);
        if(pairs.Contains(key)){
            outErrors.Add(FString::Printf(TEXT("recipe %s: another recipe already takes %s at %s"), *pair.Key.ToString(), *recipe->inputItemId.ToString(), *recipe->requiredStationTag.ToString()));
        }
        pairs.Add(key);
    }
    // PD3: a loaded heat station must be a B01 light piece, or it is never heated.
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    for(const TPair<FGuid, TWeakObjectPtr<UProcessingComponent>>& loaded : loadedStations){
        const UProcessingComponent* station = loaded.Value.Get();
        if(station == nullptr || !station->requiresLitHost){
            continue;
        }
        const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(loaded.Key) : nullptr;
        const UDA_BuildingPieceDefinition* definition = piece != nullptr ? building->getPieceDefinition(piece->definitionId) : nullptr;
        if(definition == nullptr || !definition->emitsLight){
            outErrors.Add(FString::Printf(TEXT("station %s requiresLitHost but is not a B01 light piece: it is never heated (PD3)"), *GetNameSafe(station->GetOwner())));
        }
    }
    // R01 §3: an item that must be processed names a recipe that exists and takes it.
    for(const TPair<FName, TObjectPtr<UDA_ItemDefinition>>& item : catalog->getAllDefinitions()){
        if(item.Value == nullptr || !item.Value->requiresProcessing){
            continue;
        }
        const UDA_ProcessingRecipe* linked = getRecipe(item.Value->linkedProcessingRecipe);
        if(linked == nullptr || linked->inputItemId != item.Key){
            outErrors.Add(FString::Printf(TEXT("item %s requiresProcessing but linkedProcessingRecipe '%s' does not take it"), *item.Key.ToString(), *item.Value->linkedProcessingRecipe.ToString()));
        }
    }
}

// ---------------------------------------------------------------- stations

void UProcessingSubsystem::onStationLoaded(UProcessingComponent* station){
    if(station == nullptr || !station->getStationId().IsValid()){
        return;
    }
    const FGuid stationId = station->getStationId();
    loadedStations.Add(stationId, station);
    if(FS_ProcessingStationRecord* record = stations.Find(stationId)){
        updateUses(*record, record->job.hasJob());   // a station that streams in or is restored: in use again (A92)
        syncView(*record);
    }else{
        station->setJobView(FS_ProcessingJobView());
    }
}

void UProcessingSubsystem::onStationUnloaded(UProcessingComponent* station){
    if(station != nullptr){
        loadedStations.Remove(station->getStationId());   // the record stays: an unloaded station keeps working (3.5)
    }
}

FS_ProcessingStationRecord& UProcessingSubsystem::findOrAddStation(const UProcessingComponent& station){
    const FGuid stationId = station.getStationId();
    FS_ProcessingStationRecord& record = stations.FindOrAdd(stationId);
    // PD3: the loaded component is the source of the station's data; the record keeps it for when it is unloaded.
    record.stationId = stationId;
    record.stationTags = station.stationTags;
    record.requiresLitHost = station.requiresLitHost;
    record.outputCapacity = FMath::Max(1, station.outputCapacity);
    record.isBuildingPiece = Cast<ABuildingPieceActor>(station.GetOwner()) != nullptr;
    if(const AActor* owner = station.GetOwner()){
        record.location = owner->GetActorLocation();
    }
    return record;
}

const FS_ProcessingStationRecord* UProcessingSubsystem::findStation(const FGuid& stationId) const{
    return stations.Find(stationId);
}

UProcessingComponent* UProcessingSubsystem::findLoadedStation(const FGuid& stationId) const{
    const TWeakObjectPtr<UProcessingComponent>* found = loadedStations.Find(stationId);
    return found != nullptr ? found->Get() : nullptr;
}

int32 UProcessingSubsystem::getActiveJobCount() const{
    return stations.Num();
}

FGameplayTag UProcessingSubsystem::stateOf(const FS_ActiveProcessingJob& job){
    if(!job.hasJob()){
        return FGameplayTag();
    }
    if(job.remainingInputCount <= 0){
        return T_Processing_State_Ready;
    }
    return job.isPaused ? T_Processing_State_Paused : T_Processing_State_InProgress;
}

FS_ProcessingJobView UProcessingSubsystem::makeView(const FS_ProcessingStationRecord& record) const{
    const FS_ActiveProcessingJob& job = record.job;
    const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
    FS_ProcessingJobView view;
    view.recipeId = job.recipeId;
    view.stateTag = stateOf(job);
    view.pauseReasonTag = job.pauseReasonTag;
    view.startTime = job.startTime;
    view.finishTime = job.finishTime;
    view.progressSoFar = job.progressSoFar;
    view.durationSeconds = recipe != nullptr ? recipe->durationSeconds : 0;
    view.completedUnits = job.completedUnits;
    view.remainingInputCount = job.remainingInputCount;
    view.growingDaysLeft = job.growingDaysLeft;
    return view;
}

FS_ProcessingProgress UProcessingSubsystem::makeProgress(const FS_ProcessingJobView& view, int64 atTime) const{
    FS_ProcessingProgress progress;
    progress.stateTag = view.stateTag;
    progress.completedUnits = view.completedUnits;
    progress.remainingInputCount = view.remainingInputCount;
    progress.growingDaysLeft = view.growingDaysLeft;
    const UDA_ProcessingRecipe* recipe = getRecipe(view.recipeId);
    if(recipe == nullptr){
        return progress;
    }
    if(recipe->isGrowthType){
        progress.fraction = view.stateTag == T_Processing_State_Ready ? 1.0f : 1.0f - static_cast<float>(view.growingDaysLeft) / static_cast<float>(FMath::Max(1, recipe->growthDays));
        return progress;
    }
    if(view.durationSeconds > 0 && view.remainingInputCount > 0){
        const bool isRunning = view.stateTag == T_Processing_State_InProgress;
        const int64 done = FMath::Min<int64>(view.durationSeconds, view.progressSoFar + (isRunning ? FMath::Max<int64>(0, atTime - view.startTime) : 0));
        progress.fraction = static_cast<float>(done) / static_cast<float>(view.durationSeconds);
        progress.secondsLeft = view.durationSeconds - done;
    }else if(view.stateTag == T_Processing_State_Ready){
        progress.fraction = 1.0f;
    }
    return progress;
}

FS_ProcessingProgress UProcessingSubsystem::getJobProgress(const FGuid& stationId) const{
    const FS_ProcessingStationRecord* record = findStation(stationId);
    return record != nullptr ? makeProgress(makeView(*record), now()) : FS_ProcessingProgress();
}

// ---------------------------------------------------------------- the heat gate (PD4)

int64 UProcessingSubsystem::getHeatEndTimeFor(const FGuid& stationId, bool requiresLitHost) const{
    if(!requiresLitHost){
        return FProcessingMath::noLimit;
    }
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(stationId) : nullptr;
    const UDA_BuildingPieceDefinition* definition = piece != nullptr ? building->getPieceDefinition(piece->definitionId) : nullptr;
    if(definition == nullptr || !definition->emitsLight){
        return 0;   // a heat station whose piece is no light (or no piece at all, PD2 kind 1): never heated. Awaken.Processing.Validate flags it
    }
    // B01 3.7: the fuel is stored with a timestamp. Read from the RECORD, so an unloaded campfire still gates (3.5).
    return FProcessingMath::heatEndTime(piece->isLit, definition->requiresFuel, piece->currentFuelRemaining, piece->savedGameTime);
}

int64 UProcessingSubsystem::getHeatEndTime(const FS_ProcessingStationRecord& record) const{
    return getHeatEndTimeFor(record.stationId, record.requiresLitHost);
}

// ---------------------------------------------------------------- the clock (PD6)

int64 UProcessingSubsystem::now() const{
    if(const UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        return building->getGameTimeNow();   // R12's GameTime, or B01's testGameTime in tests
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? time->getGameTime() : 0;
}

int64 UProcessingSubsystem::currentDay() const{
    if(testDay.IsSet()){
        return testDay.GetValue();
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? time->getDaysPassed() : 0;
}

void UProcessingSubsystem::processDueAt(int64 time){
    TArray<FGuid> ids;
    stations.GetKeys(ids);
    for(const FGuid& id : ids){
        advanceStation(id, time);
    }
}

void UProcessingSubsystem::scheduleStation(const FS_ProcessingStationRecord& record){
    cancelStationTimer(record.stationId);
    const FS_ActiveProcessingJob& job = record.job;
    const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
    if(!job.hasJob() || job.isPaused || job.remainingInputCount <= 0 || recipe == nullptr || recipe->isGrowthType){
        return;   // nothing runs: no timer (§2, 3.5)
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(time == nullptr){
        return;   // automation worlds without R12: the test calls processDueAt
    }
    // The next event: the unit's finish, or the heat's end if that comes first (3.5, Doc02 19.4).
    const int64 next = FMath::Min(job.finishTime, getHeatEndTime(record));
    const FS_TimerHandle handle = time->scheduleAt(next, FD_TimeDue::CreateUObject(this, &UProcessingSubsystem::onStationDue));
    stationTimers.Add(record.stationId, handle);
    stationOfTimer.Add(handle.id, record.stationId);
}

void UProcessingSubsystem::cancelStationTimer(const FGuid& stationId){
    FS_TimerHandle handle;
    if(stationTimers.RemoveAndCopyValue(stationId, handle)){
        stationOfTimer.Remove(handle.id);
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(handle);
        }
    }
}

void UProcessingSubsystem::onStationDue(const FS_TimerHandle& handle, int64 gameTime){
    FGuid stationId;
    if(!stationOfTimer.RemoveAndCopyValue(handle.id, stationId)){
        return;
    }
    stationTimers.Remove(stationId);
    advanceStation(stationId, gameTime);   // the timer's own time: exact during a sleep skip (R12 3.6)
}

void UProcessingSubsystem::scheduleDayStart(){
    if(hasDayTimer){
        return;
    }
    bool hasGrowingCrop = false;
    for(const TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        const UDA_ProcessingRecipe* recipe = getRecipe(pair.Value.job.recipeId);
        if(recipe != nullptr && recipe->isGrowthType && pair.Value.job.remainingInputCount > 0){
            hasGrowingCrop = true;
            break;
        }
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!hasGrowingCrop || time == nullptr){
        return;
    }
    // One shared timer for every crop: the next 05:00 rollover (3.5, A106 S3-F22).
    dayTimer = time->scheduleAtDayStart(time->getDaysPassed() + 1, FD_TimeDue::CreateUObject(this, &UProcessingSubsystem::onDayStartDue));
    hasDayTimer = true;
}

// ---------------------------------------------------------------- after every change

void UProcessingSubsystem::afterChange(const FGuid& stationId){
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    if(record == nullptr){
        cancelStationTimer(stationId);
        return;
    }
    // A copy: setJobView raises a Blueprint event that may call back into this subsystem and change the map.
    const FS_ProcessingStationRecord current = *record;
    const bool hasJob = current.job.hasJob();
    updateUses(current, hasJob);
    syncView(current);
    scheduleStation(current);
    if(!hasJob){
        stations.Remove(stationId);   // an idle station costs nothing (§2)
        cancelStationTimer(stationId);
    }
    scheduleDayStart();
}

void UProcessingSubsystem::updateUses(const FS_ProcessingStationRecord& record, bool hasJob) const{
    const UProcessingComponent* station = findLoadedStation(record.stationId);
    ABuildingPieceActor* piece = station != nullptr ? Cast<ABuildingPieceActor>(station->GetOwner()) : nullptr;
    if(piece == nullptr){
        return;   // not a Building piece, or not loaded: nobody can demolish it by hand now
    }
    // A92: hand demolition is refused while a job runs (InUse) or while the station holds anything (NotEmpty), Doc B01 BD12.
    const bool isRunning = hasJob && !record.job.isPaused && record.job.remainingInputCount > 0;
    piece->unregisterUse(T_Processing_State_InProgress, piece);
    if(isRunning){
        piece->registerUse(T_Processing_State_InProgress, piece);
    }
    piece->setHolding(T_Processing_State_Ready, hasJob);
}

void UProcessingSubsystem::syncView(const FS_ProcessingStationRecord& record) const{
    if(UProcessingComponent* station = findLoadedStation(record.stationId)){
        station->setJobView(record.job.hasJob() ? makeView(record) : FS_ProcessingJobView());
    }
}

void UProcessingSubsystem::raiseJobMessage(const FGameplayTag& channel, const FGuid& stationId, FName recipeId, const FGameplayTag& reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_ProcessingJobMessage message;
    message.recipeId = recipeId;
    message.stationId = stationId;
    message.reasonTag = reason;
    if(const UProcessingComponent* station = findLoadedStation(stationId)){
        message.hostActor = station->GetOwner();
    }
    // The host's own copy; clients raise the same message from the replicated view (PD17).
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------- save (Doc R13)

FName UProcessingSubsystem::getSaveKey_Implementation() const{
    return TEXT("Processing.World");   // never rename after release (Doc02 19.3)
}

E_SaveScope UProcessingSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UProcessingSubsystem::getSnapshotVersion_Implementation() const{
    return currentSnapshotVersion;
}

APlayerState* UProcessingSubsystem::getSaveOwner_Implementation() const{
    return nullptr;   // World scope
}

bool UProcessingSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    // Query (Doc02 §4): the records as they are. Their timestamps carry the state; nothing is advanced here.
    FS_ProcessingWorldSnapshot data;
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    for(const TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        FS_ProcessingStationRecord& saved = data.stations.Add_GetRef(pair.Value);
        // PD10: a pot in a job is under no R01 World root, so its content travels in this record.
        const FGuid& containedId = saved.job.inputEntry.state.containedInventoryId;
        const UInventoryData* contents = (registry != nullptr && containedId.IsValid()) ? registry->findInventory(containedId) : nullptr;
        saved.job.containerContents = contents != nullptr ? contents->getEntries() : TArray<FS_InventoryEntry>();
    }
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool UProcessingSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_ProcessingWorldSnapshot* data = snapshot.GetPtr<FS_ProcessingWorldSnapshot>();
    if(data == nullptr){
        return false;
    }
    TArray<FGuid> ids;
    stationTimers.GetKeys(ids);
    for(const FGuid& id : ids){
        cancelStationTimer(id);
    }
    if(hasDayTimer){
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(dayTimer);
        }
        hasDayTimer = false;
    }
    stations.Reset();
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    for(const FS_ProcessingStationRecord& record : data->stations){
        if(record.job.hasJob() && record.stationId.IsValid()){
            if(getRecipe(record.job.recipeId) == nullptr){
                PROCESSING_LOG(Warning, this, "Restore: station %s had a job of the unknown recipe %s; skipped (R13 3.11)", *record.stationId.ToString(), *record.job.recipeId.ToString());
                continue;
            }
            stations.Add(record.stationId, record);
            // PD10: rebuild the content of a pot in a job (R01 did not save it). Forced: it held exactly this before.
            UInventoryData* contents = (registry != nullptr && record.job.inputEntry.state.containedInventoryId.IsValid()) ? registry->getContainedInventory(record.job.inputEntry, true) : nullptr;
            if(contents != nullptr && contents->isEmpty()){
                for(const FS_InventoryEntry& entry : record.job.containerContents){
                    if(entry.instanceId.IsValid()){
                        contents->addInstanceForced(entry);
                    }else{
                        contents->addStackForced(entry.itemId, entry.totalQuantity, entry.spoilAtTime);
                    }
                }
            }
        }
    }
    // PD18: the heat gate reads Building's records, which may restore after this participant. Catch up on the next tick.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimerForNextTick(this, &UProcessingSubsystem::catchUpAll);
    }
    PROCESSING_LOG(Log, this, "Restored %d station job(s)", stations.Num());
    return true;
}

bool UProcessingSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // no step exists yet: a file of another version is refused
}

bool UProcessingSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}

void UProcessingSubsystem::catchUpAll(){
    TArray<FGuid> ids;
    stations.GetKeys(ids);
    const int64 time = now();
    for(const FGuid& id : ids){
        advanceStation(id, time);   // a timed job: anything that finished in between; a crop: only its view, uses and timers
    }
}
