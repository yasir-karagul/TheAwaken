#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/InventoryTime.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"

void UProcessingSubsystem::onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message){
    if(!isServer()){
        return;
    }
    const FS_ProcessingStationRecord* found = stations.Find(message.pieceId);
    if(found == nullptr){
        return;
    }
    const FS_ProcessingStationRecord lost = *found;   // a copy: the record goes now
    stations.Remove(message.pieceId);
    cancelStationTimer(message.pieceId);
    dropStationItems(lost, message.location.IsNearlyZero() ? lost.location : message.location);
    PROCESSING_LOG(Log, this, "Station %s lost (%s): its job was cancelled and its items dropped", *message.pieceId.ToString(), *channel.ToString());
    raiseJobMessage(T_Processing_JobInterrupted, message.pieceId, lost.job.recipeId, T_Processing_Reason_StationLost);
}

void UProcessingSubsystem::dropStationItems(const FS_ProcessingStationRecord& record, const FVector& location) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    const UDA_ProcessingRecipe* recipe = getRecipe(record.job.recipeId);
    if(services == nullptr || recipe == nullptr){
        return;
    }
    const FS_ActiveProcessingJob& job = record.job;
    const FVector dropAt = location + FVector(0.0f, 0.0f, 50.0f);
    // Loose items: never saved, under the lifetime of Doc02 19.7; nobody instigated them.
    if(recipe->convertsContainerContents){
        services->spawnLooseItem(nullptr, job.inputEntry, dropAt);   // the pot, with whatever it holds now
        return;
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    // A heavy item is one physical item per unit (Doc B07 3.1, S4-F07), as B01's own drops are; anything else is one stack.
    auto spawnUnits = [services, catalog, &dropAt](FS_InventoryEntry entry, int32 quantity){
        const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(entry.itemId) : nullptr;
        const bool isInstance = entry.instanceId.IsValid();
        const bool onePerUnit = isInstance || (definition != nullptr && definition->isHeavy());
        entry.totalQuantity = onePerUnit ? 1 : quantity;
        const int32 count = isInstance ? 1 : (onePerUnit ? quantity : 1);
        for(int32 index = 0; index < count; index++){
            services->spawnLooseItem(nullptr, entry, dropAt);
        }
    };
    if(job.remainingInputCount > 0){
        spawnUnits(job.inputEntry, job.remainingInputCount);   // the ingredients not finished, the unit in progress included
    }
    if(job.completedUnits > 0){
        const UDA_ItemDefinition* output = catalog != nullptr ? catalog->getDefinition(recipe->outputItemId) : nullptr;
        FS_InventoryEntry products;
        products.itemId = recipe->outputItemId;
        // The spoil clock of a finished product started when it finished (R01 3.2a).
        products.spoilAtTime = (output != nullptr && output->canSpoil) ? job.oldestReadyTime + InventoryTime::hoursToGameSeconds(output->spoilTimeHours) : 0;
        spawnUnits(products, job.completedUnits * recipe->outputQuantity);
    }
}
