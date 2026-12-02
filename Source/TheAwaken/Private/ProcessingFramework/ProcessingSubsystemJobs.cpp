#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace ProcessingJobsHelpers{
    // A heat station is heated now. Host: B01's record (works unloaded). Client: the toggle state of the loaded fire (B11).
    bool isStationHeatedNow(const UProcessingSubsystem& processing, const UProcessingComponent& station, bool isServer){
        if(isServer){
            return processing.getHeatEndTimeFor(station.getStationId(), true) > processing.now();
        }
        const AActor* owner = station.GetOwner();
        return owner != nullptr && owner->Implements<UBPI_InteractableToggle>() && IBPI_InteractableToggle::Execute_getCurrentState(owner);
    }
}

FGameplayTag UProcessingSubsystem::checkPlayerNear(const APawn* pawn, const UProcessingComponent* station) const{
    if(pawn == nullptr || station == nullptr || station->GetOwner() == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    const APlayerState* player = pawn->GetPlayerState();
    if(services != nullptr && player != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, a scene (Doc02 19.6)
    }
    const UProcessingSettings* settings = UProcessingSettings::get();
    // TEMPORARY eye, the same as Doc B18's host checks (Doc B04 3.1's stance eye height replaces it in both places).
    if(FVector::Dist(pawn->GetPawnViewLocation(), station->GetOwner()->GetActorLocation()) > settings->useRange + settings->rangeSlack){
        return T_Interaction_FailReason_OutOfRange;   // inclusive
    }
    return FGameplayTag();
}

FGameplayTag UProcessingSubsystem::checkInsert(const UProcessingComponent* station, const FS_InventoryEntry& input, const UDA_ProcessingRecipe*& outRecipe, int32& outUnits) const{
    outRecipe = nullptr;
    outUnits = 0;
    if(station == nullptr || !station->getStationId().IsValid() || input.itemId.IsNone() || input.totalQuantity < 1){
        return T_Inventory_FailReason_InvalidRequest;
    }
    const bool server = isServer();
    // 2. Which item is processed: the item itself, or what a Portable Container holds (3.6 boiling, PD10).
    FName processedItemId = input.itemId;
    const bool isContainer = input.state.containedInventoryId.IsValid();
    if(isContainer){
        const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
        const UInventoryData* contents = registry != nullptr ? registry->findInventory(input.state.containedInventoryId) : nullptr;
        if(contents == nullptr || contents->isEmpty()){
            // A client has no registry (R01): the host checks the content.
            return server ? T_Processing_FailReason_NoRecipe.GetTag() : FGameplayTag();
        }
        processedItemId = contents->getEntries()[0].itemId;   // R01: a container holds one kind at a time
    }
    const UDA_ProcessingRecipe* recipe = findRecipe(processedItemId, station->stationTags, isContainer);
    if(recipe == nullptr){
        return T_Processing_FailReason_NoRecipe;
    }
    // 3. Mid-job (round 4): only the same repeat recipe tops up. The view mirrors the record on the host.
    const FS_ProcessingJobView view = station->getJobView();
    const bool hasJob = !view.recipeId.IsNone();
    if(hasJob && (view.recipeId != recipe->recipeId || !recipe->repeatWhileInputAvailable)){
        return T_Interaction_FailReason_InUse;
    }
    // 4. How many units go in.
    if(recipe->repeatWhileInputAvailable && !input.instanceId.IsValid()){
        const int32 room = station->inputCapacity - (hasJob ? view.remainingInputCount : 0);
        outUnits = FMath::Min(input.totalQuantity, room);
        if(outUnits < 1){
            return T_Inventory_FailReason_ContainerFull;
        }
    }else{
        outUnits = 1;   // a single-shot job: one fish, one seed, one pot
    }
    // 5. A heat station must be heated to START (3.3: afterwards it only pauses). PD13.
    if(station->requiresLitHost && !hasJob && !ProcessingJobsHelpers::isStationHeatedNow(*this, *station, server)){
        return T_Processing_FailReason_RequirementNotMet;
    }
    outRecipe = recipe;
    return FGameplayTag();
}

FS_ProcessingResult UProcessingSubsystem::beginJob(UProcessingComponent* station, const FS_InventoryEntry& input){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, input, recipe, units);
    if(reason.IsValid()){
        return FS_ProcessingResult::refusal(reason);
    }
    if(units < input.totalQuantity){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_ContainerFull);   // the whole entry or nothing
    }
    startOrTopUp(station, *recipe, input, units);
    FS_ProcessingResult result;
    result.quantity = units;
    return result;
}

FS_ProcessingResult UProcessingSubsystem::insertFromBag(APlayerState* player, UProcessingComponent* station, const FS_ItemRef& ref, int32 quantity, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(player == nullptr || station == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_InvalidRequest);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(player->GetPawn(), station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    // 1. What the bag holds of it, read without taking anything yet.
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    if(bag == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NoBag);
    }
    const FS_InventoryEntry* found = ref.instanceId.IsValid() ? bag->findInstance(ref.instanceId) : bag->findStack(ref.itemId);
    if(found == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_InventoryEntry probe = *found;
    const int32 available = found->totalQuantity - found->reservedQuantity;   // units staged for a craft stay (R01 3.6)
    probe.totalQuantity = quantity < 1 ? available : FMath::Min(quantity, available);
    if(probe.totalQuantity < 1){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_ReservedQuantity);
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, probe, recipe, units);
    if(reason.IsValid()){
        PROCESSING_LOG(Log, this, "Insert %s into %s refused: %s", *ref.itemId.ToString(), *station->getStationId().ToString(), *reason.ToString());
        return FS_ProcessingResult::refusal(reason);
    }
    // 6. Apply last.
    FS_InventoryEntry taken;
    if(found->state.containedInventoryId.IsValid()){
        // PD10: R01's takeOutOfBag refuses a container that is not empty (R01 3.4a: "empty it first"). A pot of water goes on
        // the fire WITH its content, so the instance is removed directly; removeInstance still refuses a staged one (R01 3.6).
        taken = *found;   // copied before the entry is removed
        const FS_InventoryResult removed = bag->removeInstance(ref.instanceId);
        if(!removed.succeeded()){
            return FS_ProcessingResult::refusal(removed.failReason);
        }
    }else{
        const FS_InventoryResult took = UBFL_Inventory::takeOutOfBag(player, ref, units, taken);
        if(!took.succeeded()){
            return FS_ProcessingResult::refusal(took.failReason);
        }
    }
    startOrTopUp(station, *recipe, taken, units);
    FS_ProcessingResult result;
    result.quantity = units;
    return result;
}

FS_ProcessingResult UProcessingSubsystem::insertCarried(APawn* pawn, UProcessingComponent* station, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(pawn, station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry == nullptr || !carry->isCarryActive()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotFound);
    }
    const int32 slot = carry->getActiveSlotIndex();
    if(slot == INDEX_NONE || carry->isActorCarry(slot)){
        return FS_ProcessingResult::refusal(T_Interaction_FailReason_NotAllowedInState);   // a carried corpse is no item (Doc B08)
    }
    FS_InventoryEntry probe;
    probe.itemId = carry->getCarrySlots()[slot].itemId;
    probe.totalQuantity = 1;   // a carried thing is one unit (Doc B07 C4)
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, probe, recipe, units);
    if(reason.IsValid()){
        return FS_ProcessingResult::refusal(reason);
    }
    // Doc B07 C6: Placed hands the entry to the caller; from here Processing owns it.
    const FS_CarryEndResult ended = carry->endCarry(slot, E_EndCarryReason::Placed);
    if(!ended.succeeded()){
        return FS_ProcessingResult::refusal(ended.failReason);
    }
    startOrTopUp(station, *recipe, ended.entry, 1);
    FS_ProcessingResult result;
    result.quantity = 1;
    return result;
}

void UProcessingSubsystem::startOrTopUp(UProcessingComponent* station, const UDA_ProcessingRecipe& recipe, const FS_InventoryEntry& entry, int32 units){
    ensureListeners();
    const FGuid stationId = station->getStationId();
    const int64 time = now();
    // A running job is brought up to now first, so a top-up never rewrites its past (3.5).
    advanceStation(stationId, time);
    FS_ProcessingStationRecord& record = findOrAddStation(*station);
    FS_ActiveProcessingJob& job = record.job;
    const bool isNew = !job.hasJob();
    if(isNew){
        job = FS_ActiveProcessingJob();
        job.recipeId = recipe.recipeId;
        job.inputItemId = recipe.inputItemId;
        job.inputEntry = entry;
        job.inputEntry.totalQuantity = units;
        job.inputEntry.reservedQuantity = 0;
        job.remainingInputCount = units;
        job.startTime = time;
        if(recipe.isGrowthType){
            // 3.2 planting; PD14: counted from the next full day (the partial day does not count, S3-F22).
            job.growingDaysLeft = recipe.growthDays;
            job.plantedDay = currentDay();
            job.finishTime = time + static_cast<int64>(recipe.growthDays + 1) * UProcessingSettings::get()->gameSecondsPerDay;   // an estimate
        }else{
            job.finishTime = time + recipe.durationSeconds;
        }
    }else{
        // 3.4: feeding a running repeat job (same recipe; checkInsert made sure). A finished one starts again now.
        if(job.remainingInputCount <= 0){
            job.progressSoFar = 0;
            FProcessingMath::resume(job, time, recipe.durationSeconds);
        }
        job.remainingInputCount += units;
        job.inputEntry.totalQuantity += units;
    }
    PROCESSING_LOG(Log, this, "%s %s x%d at %s (%d left)", isNew ? TEXT("Started") : TEXT("Fed"), *recipe.recipeId.ToString(), units, *stationId.ToString(), job.remainingInputCount);
    afterChange(stationId);
    if(isNew){
        raiseJobMessage(T_Processing_JobStarted, stationId, recipe.recipeId, FGameplayTag());
    }
}

FS_ProcessingResult UProcessingSubsystem::collectJob(APlayerState* player, UProcessingComponent* station, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(player == nullptr || station == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_InvalidRequest);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(player->GetPawn(), station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    const FGuid stationId = station->getStationId();
    const int64 time = now();
    advanceStation(stationId, time);   // 3.5: the state is computed when something looks at it
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    const UDA_ProcessingRecipe* recipe = record != nullptr ? getRecipe(record->job.recipeId) : nullptr;
    if(record == nullptr || recipe == nullptr || record->job.completedUnits < 1){
        return FS_ProcessingResult::refusal(T_Processing_FailReason_NothingToCollect);   // PD15: a second request finds nothing
    }
    // Take it out of the job FIRST (nothing is ever granted twice), then grant: grantOrDrop runs inventory listeners.
    const FS_ActiveProcessingJob collected = record->job;
    record->job.completedUnits = 0;
    record->job.oldestReadyTime = 0;
    if(record->job.remainingInputCount <= 0){
        record->job = FS_ActiveProcessingJob();   // single-shot or a finished repeat job: the slot is clear (§4.1)
    }else if(record->job.isPaused && record->job.pauseReasonTag == T_Processing_Reason_OutputFull){
        FProcessingMath::resume(record->job, time, recipe->durationSeconds);   // 3.4: room again, it continues
    }
    afterChange(stationId);

    int32 granted = 0;
    if(recipe->convertsContainerContents){
        // 3.6: the pot comes back; its whole content was turned clean when the time ended.
        UBFL_Inventory::grantEntryOrDrop(player, collected.inputEntry);
        granted = 1;
    }else{
        FName outputItemId = recipe->outputItemId;
        const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
        const UDA_ItemDefinition* output = catalog != nullptr ? catalog->getDefinition(outputItemId) : nullptr;
        if(output != nullptr && output->canSpoil && !output->spoiledItemId.IsNone() && FProcessingMath::isSpoiledAt(collected.oldestReadyTime, output->spoilTimeHours, time)){
            outputItemId = output->spoiledItemId;   // 3.5: past its time at collection, the output is the spoiled item
        }
        FS_ItemStack stack;
        stack.itemId = outputItemId;
        stack.quantity = collected.completedUnits * recipe->outputQuantity;
        // R01 3.2a, 3.7 (PD11): the spoil clock starts at the job's finish time, not at collection.
        UBFL_Inventory::grantOrDrop(player, stack, collected.oldestReadyTime);
        granted = stack.quantity;
    }
    PROCESSING_LOG(Log, this, "%s collected %d from %s", *GetNameSafe(player), granted, *stationId.ToString());
    FS_ProcessingResult result;
    result.quantity = granted;
    return result;
}

FGameplayTag UProcessingSubsystem::checkStationPress(const UProcessingComponent* station, const APawn* pawn) const{
    if(station == nullptr || pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    // Something is ready: the press collects or harvests (3.2).
    if(station->getJobView().completedUnits > 0){
        return FGameplayTag();
    }
    // Otherwise it inserts: the hands first (a log), then the held item (PD9).
    FS_InventoryEntry probe;
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        const int32 slot = carry->getActiveSlotIndex();
        if(slot == INDEX_NONE || carry->isActorCarry(slot)){
            return T_Interaction_FailReason_NotAllowedInState;
        }
        probe.itemId = carry->getCarrySlots()[slot].itemId;
        probe.totalQuantity = 1;
    }else{
        const UHeldItemComponent* held = UHeldItemComponent::findFor(pawn->GetPlayerState());
        const FS_HeldItem heldState = held != nullptr ? held->getHeldState() : FS_HeldItem();
        if(heldState.itemId.IsNone()){
            return T_Processing_FailReason_NoRecipe;   // nothing to put in
        }
        probe.itemId = heldState.itemId;
        probe.instanceId = heldState.instanceId;
        probe.totalQuantity = 1;
        // The host knows the bag: a held Portable Container brings its content id (the boil).
        const UPlayerInventoryComponent* inventory = isServer() ? UPlayerInventoryComponent::findFor(pawn->GetPlayerState()) : nullptr;
        const UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        if(const FS_InventoryEntry* found = (bag != nullptr && heldState.instanceId.IsValid()) ? bag->findInstance(heldState.instanceId) : nullptr){
            probe = *found;
        }
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    return checkInsert(station, probe, recipe, units);
}

FS_ProcessingResult UProcessingSubsystem::handleStationPress(UProcessingComponent* station, APawn* pawn){
    if(!isServer() || station == nullptr || pawn == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    // Doc B18 already checked range, line of sight and state for the press.
    FS_ProcessingCheckOptions options;
    options.skipPlayerChecks = true;
    APlayerState* player = pawn->GetPlayerState();
    advanceStation(station->getStationId(), now());
    if(station->getJobView().completedUnits > 0){
        return collectJob(player, station, options);
    }
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return insertCarried(pawn, station, options);
    }
    const UHeldItemComponent* held = UHeldItemComponent::findFor(player);
    const FS_HeldItem heldState = held != nullptr ? held->getHeldState() : FS_HeldItem();
    if(heldState.itemId.IsNone()){
        return FS_ProcessingResult::refusal(T_Processing_FailReason_NoRecipe);
    }
    FS_ItemRef ref;
    ref.itemId = heldState.itemId;
    ref.instanceId = heldState.instanceId;
    return insertFromBag(player, station, ref, 0, options);   // 0: as much as the recipe takes (PD9)
}
