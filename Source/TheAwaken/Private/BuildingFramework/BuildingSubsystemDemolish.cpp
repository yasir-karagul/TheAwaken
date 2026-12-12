#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "ItemTransportFramework/TransportLog.h"
#include "GameFramework/PlayerState.h"

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeRefund(const TArray<FS_BuildMaterialCost>& spent, bool builtFromBlueprint, float manualPercent, float blueprintFraction){
    TArray<FS_BuildMaterialCost> refund;
    for(const FS_BuildMaterialCost& line : spent){
        const float fraction = builtFromBlueprint ? blueprintFraction : manualPercent / 100.0f;
        const int32 quantity = FMath::FloorToInt(line.quantity * fraction + KINDA_SMALL_NUMBER);   // rounded down per line (S4-F20)
        if(quantity > 0){
            FS_BuildMaterialCost back;
            back.itemId = line.itemId;
            back.quantity = quantity;
            refund.Add(back);
        }
    }
    return refund;
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeStructureRefund(FS_StructureRefundRecord& ledger, const TArray<FS_BuildMaterialCost>& spent, float blueprintFraction){
    auto lineOf = [](TArray<FS_BuildMaterialCost>& lines, FName itemId) -> FS_BuildMaterialCost&{
        for(FS_BuildMaterialCost& line : lines){
            if(line.itemId == itemId){
                return line;
            }
        }
        FS_BuildMaterialCost& added = lines.AddDefaulted_GetRef();
        added.itemId = itemId;
        added.quantity = 0;
        return added;
    };
    TArray<FS_BuildMaterialCost> refund;
    for(const FS_BuildMaterialCost& line : spent){
        FS_BuildMaterialCost& demolished = lineOf(ledger.demolishedSpent, line.itemId);
        FS_BuildMaterialCost& given = lineOf(ledger.refunded, line.itemId);
        demolished.quantity += line.quantity;
        const int32 owed = FMath::FloorToInt(demolished.quantity * blueprintFraction + KINDA_SMALL_NUMBER) - given.quantity;
        if(owed > 0){
            given.quantity += owed;
            refund.Add(FS_BuildMaterialCost{line.itemId, owed});
        }
    }
    return refund;
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeRepairCost(const TArray<FS_BuildMaterialCost>& baseCost, float missingFraction, float costFraction){
    TArray<FS_BuildMaterialCost> cost;
    for(const FS_BuildMaterialCost& line : baseCost){
        FS_BuildMaterialCost needed;
        needed.itemId = line.itemId;
        needed.quantity = FMath::Max(1, FMath::CeilToInt(line.quantity * missingFraction * costFraction - KINDA_SMALL_NUMBER));
        cost.Add(needed);
    }
    return cost;
}

FS_InventoryEntry UBuildingSubsystem::makeStackEntry(FName itemId, int32 quantity){
    FS_InventoryEntry entry;
    entry.itemId = itemId;
    entry.totalQuantity = quantity;
    return entry;
}

void UBuildingSubsystem::returnItems(APlayerState* player, const TArray<FS_InventoryEntry>& entries, const FVector& siteLocation){
    const UInventoryServices* services = UInventoryServices::get(this);
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(this);
    const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
    const bool hasBag = inventory != nullptr && inventory->hasBag();
    const FVector dropLocation = siteLocation + FVector(0.0f, 0.0f, 50.0f);
    for(const FS_InventoryEntry& entry : entries){
        const UDA_ItemDefinition* item = items != nullptr ? items->getDefinition(entry.itemId) : nullptr;
        if(item != nullptr && item->isHeavy()){
            // A heavy item drops loose at the site, one physical item per unit (S4-F07, Doc B07 3.1).
            for(int32 unit = 0; unit < entry.totalQuantity; unit++){
                if(services != nullptr){
                    services->spawnLooseItem(player, makeStackEntry(entry.itemId, 1), dropLocation);
                }
            }
        }else if(hasBag){
            UBFL_Inventory::grantEntryOrDrop(player, entry);   // bag first, the surplus loose at the player's feet (Doc02 19.5)
        }else if(services != nullptr){
            services->spawnLooseItem(player, entry, dropLocation);   // Bagless: everything loose at the site
        }
    }
}

FGameplayTag UBuildingSubsystem::findBlockerOnPiece(const FGuid& pieceId) const{
    if(const ABuildingPieceActor* actor = findPieceActor(pieceId)){
        FGameplayTag useTag;
        if(actor->findUse(useTag)){
            return T_Building_FailReason_InUse;
        }
        if(actor->holdsItems()){
            return T_Building_FailReason_NotEmpty;
        }
        return FGameplayTag();
    }
    // Not loaded: nobody can be using it, but its container still exists as data (BD13).
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryData* contents = registry != nullptr ? registry->findInventory(pieceId) : nullptr;
    return contents != nullptr && !contents->isEmpty() ? T_Building_FailReason_NotEmpty : FGameplayTag();
}

FGameplayTag UBuildingSubsystem::findDemolishBlocker(const FGuid& pieceId) const{
    const FGameplayTag own = findBlockerOnPiece(pieceId);
    if(own.IsValid()){
        return own;
    }
    // S4-F03: also refused if a piece it holds up, directly or through others, would fall and is in use or holds anything.
    // Only the pieces that would really fall count: a wall braced from elsewhere is not "supported through" this one.
    for(const FGuid& wouldFall : graph.predictFallingIfRemoved({pieceId})){
        const FGameplayTag chained = findBlockerOnPiece(wouldFall);
        if(chained.IsValid()){
            return chained;
        }
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::requestDemolishPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = found != nullptr ? getPieceDefinition(found->definitionId) : nullptr;
    if(!isServer() || found == nullptr || definition == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    const FS_PieceSaveRecord record = *found;
    const FVector centre = makePieceBox(*definition, record.transform).center;
    if(!options.skipPlayerChecks){
        // Range and line of sight; the player's state. Bagless is allowed here (S4-F07).
        const FGameplayTag playerReason = checkPlayer(player, centre, UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    flushIntegrity();   // decide on settled scores, never on a half-finished recompute
    if(isCollapseInProgress()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_InUse);   // D7 rule 8
    }
    const FGameplayTag blocker = findDemolishBlocker(pieceId);
    if(blocker.IsValid()){
        BUILD_LOG(Log, this, "Demolish %s refused: %s", *pieceId.ToString(), *blocker.ToString());
        return FS_BuildCommandResult::refusal(blocker);
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildMaterialCost> refund;
    if(record.builtFromBlueprint && record.structureId.IsValid()){
        // BD37: half of the STRUCTURE's materials, rounded down per line: two one-log beams give one log back.
        FS_StructureRefundRecord& ledger = getCarrier()->structures.FindOrAdd(record.structureId);
        ledger.structureId = record.structureId;
        refund = computeStructureRefund(ledger, record.spentMaterials, settings->blueprintRefundFraction);
    }else{
        refund = computeRefund(record.spentMaterials, record.builtFromBlueprint, definition->demolishRefundPercent, settings->blueprintRefundFraction);
    }
    TArray<FS_InventoryEntry> entries;
    int32 total = 0;
    for(const FS_BuildMaterialCost& line : refund){
        entries.Add(makeStackEntry(line.itemId, line.quantity));
        total += line.quantity;
    }
    // The refund is given before the piece goes, so nothing can be lost in between.
    returnItems(player, entries, centre);
    removePiece(pieceId, E_PieceRemovalReason::Demolished, getCharacterIdOf(player));   // a Detach event (3.6)

    FS_BuildCommandResult result;
    result.id = pieceId;
    result.quantity = total;
    BUILD_LOG(Log, this, "Demolished %s (%s), refunded %d unit(s)", *pieceId.ToString(), record.builtFromBlueprint ? TEXT("blueprint: half") : TEXT("manual: everything"), total);
    return result;
}

FS_BuildCommandResult UBuildingSubsystem::requestRepairPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FVector centre = makePieceBox(*definition, record->transform).center;
        const FGameplayTag playerReason = checkPlayer(player, centre, UBuildingSettings::get()->useRange, true, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    const float missing = definition->maxDurability - record->currentDurability;
    if(missing <= KINDA_SMALL_NUMBER){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotDamaged);
    }
    const TArray<FS_BuildMaterialCost>& base = definition->materialCost.Num() > 0 ? definition->materialCost : record->spentMaterials;
    const TArray<FS_BuildMaterialCost> cost = computeRepairCost(base, missing / definition->maxDurability, UBuildingSettings::get()->repairCostFraction);
    if(!options.skipCost){
        if(!hasMaterials(player, cost)){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_InsufficientMaterials);
        }
        consumeMaterials(player, cost);
    }
    record->currentDurability = definition->maxDurability;
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->setDurability(record->currentDurability);
    }
    FS_BuildDurabilityMessage message;
    message.pieceId = pieceId;
    message.newDurability = record->currentDurability;
    message.maxDurability = definition->maxDurability;
    broadcast(T_Building_Piece_DurabilityChanged, message);
    FS_BuildCommandResult result;
    result.id = pieceId;
    return result;
}
