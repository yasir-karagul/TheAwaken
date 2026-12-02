#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"

void UProcessingSubsystem::advanceStation(const FGuid& stationId, int64 time){
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    if(record == nullptr){
        return;
    }
    // A piece removed without a Collapsed/Destroyed message (a dev removal) leaves no orphan: drop and forget (PD16).
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(record->isBuildingPiece && building != nullptr && building->findPieceRecord(stationId) == nullptr){
        const FS_ProcessingStationRecord lost = *record;
        stations.Remove(stationId);
        cancelStationTimer(stationId);
        dropStationItems(lost, lost.location);
        PROCESSING_LOG(Log, this, "Station %s no longer exists: its items dropped", *stationId.ToString());
        return;
    }
    const UDA_ProcessingRecipe* recipe = getRecipe(record->job.recipeId);
    if(recipe == nullptr || recipe->isGrowthType){
        afterChange(stationId);   // a crop counts days (PR9); its view, uses and day timer stay current
        return;
    }
    const bool wasPaused = record->job.isPaused;
    // Repeat mode idles when outputCapacity units wait (3.4); a single-shot job holds its one unit (PD8).
    const int32 capacity = recipe->repeatWhileInputAvailable ? record->outputCapacity : 1;
    const FS_ProcessingAdvanceResult step = FProcessingMath::advance(record->job, recipe->durationSeconds, time, getHeatEndTime(*record), capacity);
    if(step.completedNow > 0 && recipe->convertsContainerContents){
        convertContainerContents(record->job, *recipe);
    }
    const FName recipeId = recipe->recipeId;
    const bool isPausedNow = record->job.isPaused;
    const FGameplayTag reason = record->job.pauseReasonTag;
    if(step.completedNow > 0){
        PROCESSING_LOG(Log, this, "%s at %s: %d unit(s) finished, %d left", *recipeId.ToString(), *stationId.ToString(), step.completedNow, record->job.remainingInputCount);
    }
    afterChange(stationId);
    // Messages last: a listener may change the registry.
    if(step.completedNow > 0){
        raiseJobMessage(T_Processing_JobReady, stationId, recipeId, FGameplayTag());
    }
    if(!wasPaused && isPausedNow){
        PROCESSING_LOG(Log, this, "%s at %s paused: %s", *recipeId.ToString(), *stationId.ToString(), *reason.ToString());
        raiseJobMessage(T_Processing_JobInterrupted, stationId, recipeId, reason);   // UI only; no notice to the player (S3-F11)
    }
}

void UProcessingSubsystem::convertContainerContents(const FS_ActiveProcessingJob& job, const UDA_ProcessingRecipe& recipe) const{
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    UInventoryData* contents = registry != nullptr ? registry->findInventory(job.inputEntry.state.containedInventoryId) : nullptr;
    if(contents == nullptr){
        PROCESSING_LOG(Warning, this, "Boil %s: the container's content is missing; nothing to convert", *recipe.recipeId.ToString());
        return;
    }
    const int32 quantity = contents->getTotalQuantity(recipe.inputItemId);
    if(quantity <= 0){
        return;
    }
    // A96 (question 138): the WHOLE content turns clean at once. Forced: the container held this much already, one kind at a time (R01).
    contents->removeStack(recipe.inputItemId, quantity);
    contents->addStackForced(recipe.outputItemId, quantity, 0);
}

void UProcessingSubsystem::onLightMessage(FGameplayTag channel, const FS_BuildLightMessage& message){
    if(!isServer()){
        return;   // a client raises the same message locally from replication; only the host changes jobs
    }
    FS_ProcessingStationRecord* record = stations.Find(message.pieceId);
    if(record == nullptr || !record->requiresLitHost || !record->job.hasJob()){
        return;
    }
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(message.pieceId) : nullptr;
    if(piece == nullptr){
        return;
    }
    if(channel.MatchesTagExact(T_Building_Light_Extinguished)){
        // 3.3: pauses at the moment it went out, keeping its progress (A106). The heat end read from the record is that moment.
        advanceStation(message.pieceId, FMath::Max(piece->savedGameTime, record->job.startTime));
        return;
    }
    // Lit again: "resumes automatically once the requirement is satisfied again" (3.3). No message (A106 S3-F11).
    if(record->job.isPaused && record->job.pauseReasonTag == T_Processing_Reason_HeatLost){
        const UDA_ProcessingRecipe* recipe = getRecipe(record->job.recipeId);
        FProcessingMath::resume(record->job, piece->savedGameTime, recipe != nullptr ? recipe->durationSeconds : 0);
        PROCESSING_LOG(Log, this, "%s at %s resumed: the fire is lit again", *record->job.recipeId.ToString(), *message.pieceId.ToString());
        afterChange(message.pieceId);
    }
}
