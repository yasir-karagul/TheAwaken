#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "BuildingFramework/BPC_BuildComponent.h"

FGameplayTag UBuildingSubsystem::checkBlueprintSite(const UDA_BlueprintDefinition& blueprint, const FTransform& transform, const FTransform& secondTransform) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    // A trial graph: the finished structure's slot pieces, plus the existing pieces they touch (fixed at their real scores).
    // Phase 1 builds every node and edge, phase 2 scores, phase 3 judges: the slot order never changes the answer.
    FBuildingSupportGraph trial;
    TArray<FGuid> slotIds;
    TArray<FS_BuildingBox> slotBoxes;
    TArray<const UDA_BuildingPieceDefinition*> slotPieces;
    for(const FS_BlueprintStep& step : blueprint.steps){
        for(const FS_BlueprintSlot& slot : step.slots){
            const UDA_BuildingPieceDefinition* piece = getPieceDefinition(slot.pieceDefinitionId);
            if(piece == nullptr){
                return T_Building_FailReason_NotFound;
            }
            const FS_BuildingBox box = makePieceBox(*piece, blueprint.getSlotWorldTransform(slot, transform, secondTransform));
            const FGameplayTag overlap = checkOverlap(box, piece->attachmentMethod == E_AttachmentMethod::Ground, {});
            if(overlap.IsValid()){
                return overlap;
            }
            const FGameplayTag keepOut = checkKeepOut(box);
            if(keepOut.IsValid()){
                return keepOut;
            }
            const FS_GroundContact ground = probeGround(box);
            if(ground.touchesIce && piece->attachmentMethod == E_AttachmentMethod::Ground){
                return T_Building_FailReason_NoValidSupport;
            }
            FS_BuildingSupportNode node;
            node.id = FGuid::NewGuid();
            node.isAnchor = ground.touchesGround;   // a source: rests on terrain (BD35)
            node.providesSupport = piece->providesSupport;
            node.falloff = piece->integrityFalloffPerHop;
            node.collapseThreshold = piece->collapseThreshold;
            trial.addNode(node);

            TArray<FS_BuildingNeighbour> neighbours;
            gatherNeighbours(box, settings->contactTolerance, neighbours);
            for(const FS_BuildingNeighbour& neighbour : neighbours){
                if(!trial.contains(neighbour.id)){
                    FS_BuildingSupportNode existing;
                    existing.id = neighbour.id;
                    existing.providesSupport = neighbour.providesSupport;
                    existing.score = neighbour.score;   // a fixed supporter: its score is what it is now
                    existing.collapseThreshold = -1.0f;
                    trial.addNode(existing);
                }
                if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(neighbour.id, node.id);
                }
            }
            for(int32 other = 0; other < slotIds.Num(); other++){
                if(!FBuildingGeometry::intersects(slotBoxes[other], box, settings->contactTolerance)){
                    continue;
                }
                if(FBuildingGeometry::canSupport(slotBoxes[other], slotPieces[other]->providesSupport, box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(slotIds[other], node.id);
                }
                if(FBuildingGeometry::canSupport(box, piece->providesSupport, slotBoxes[other], slotPieces[other]->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(node.id, slotIds[other]);
                }
            }
            slotIds.Add(node.id);
            slotBoxes.Add(box);
            slotPieces.Add(piece);
        }
    }
    TArray<FGuid> changed;
    for(const FGuid& slotId : slotIds){
        trial.computeOnAttach(slotId, changed);
    }
    for(const FGuid& slotId : slotIds){
        const FS_BuildingSupportNode* node = trial.find(slotId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            return T_Building_FailReason_NoValidSupport;   // "a player cannot pay for a house that falls when it is finished" (S4-F02)
        }
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::requestPlaceBlueprint(APlayerState* player, FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform, const FS_BuildCheckOptions& options){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(blueprintId) : nullptr;
    if(!isServer() || blueprint == nullptr || (blueprint->isLine && !hasSecondTransform)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    flushIntegrity();   // the structure test reads settled scores only
    if(isCollapseInProgress()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_InUse);   // D7 rule 8
    }
    // Doc02 19.6: the host sanitises what the client sent (BD4: yaw only; no scale; no NaN).
    const FTransform siteTransform = sanitiseTransform(transform);
    const FTransform cleanSecond = sanitiseTransform(secondTransform);
    if(transform.ContainsNaN() || secondTransform.ContainsNaN()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, siteTransform.GetLocation(), UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(!options.skipUnlock && !isUnlocked(blueprint->requiredBlueprintTag)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_BlueprintLocked);
    }
    const FGameplayTag structure = checkBlueprintSite(*blueprint, siteTransform, cleanSecond);
    if(structure.IsValid()){
        BUILD_LOG(Log, this, "Blueprint %s refused: %s", *blueprintId.ToString(), *structure.ToString());
        return FS_BuildCommandResult::refusal(structure);
    }
    if(blueprint->isLine){
        // 3.13 steps 4 and 5 for the slider: the distance and a clear span between the tops of the two end slots.
        const UDA_BuildingPieceDefinition* lineDefinition = getPieceDefinition(blueprint->lineDefinitionId);
        const FS_BlueprintSlot* slotA = blueprint->findSlot(blueprint->lineEndSlotA.X, blueprint->lineEndSlotA.Y);
        const FS_BlueprintSlot* slotB = blueprint->findSlot(blueprint->lineEndSlotB.X, blueprint->lineEndSlotB.Y);
        const UDA_BuildingPieceDefinition* pieceA = slotA != nullptr ? getPieceDefinition(slotA->pieceDefinitionId) : nullptr;
        const UDA_BuildingPieceDefinition* pieceB = slotB != nullptr ? getPieceDefinition(slotB->pieceDefinitionId) : nullptr;
        if(lineDefinition == nullptr || pieceA == nullptr || pieceB == nullptr){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
        }
        const FVector pointA = blueprint->getSlotWorldTransform(*slotA, siteTransform, cleanSecond).TransformPosition(FVector(0.0f, 0.0f, pieceA->supportBounds.Max.Z));
        const FVector pointB = blueprint->getSlotWorldTransform(*slotB, siteTransform, cleanSecond).TransformPosition(FVector(0.0f, 0.0f, pieceB->supportBounds.Max.Z));
        const FGameplayTag line = checkLineGeometry(*lineDefinition, pointA, pointB, FGuid(), FGuid(), player != nullptr ? player->GetPawn() : nullptr);
        if(line.IsValid()){
            return FS_BuildCommandResult::refusal(line);
        }
    }
    FS_BlueprintSiteRecord record;
    record.siteId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = blueprintId;
    record.transform = siteTransform;
    record.hasSecondTransform = hasSecondTransform;
    record.secondTransform = cleanSecond;
    record.placementNumber = getCarrier()->takePlacementNumber();
    getCarrier()->sites.Add(record.siteId, record);
    spawnSiteView(record);
    recomputeTotals();
    restoredOrBuilt = true;
    FS_BuildCommandResult result;
    result.id = record.siteId;
    return result;
}

ABlueprintSiteActor* UBuildingSubsystem::spawnSiteView(const FS_BlueprintSiteRecord& record){
    UWorld* world = GetWorld();
    if(world == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return nullptr;
    }
    ABlueprintSiteActor* actor = world->SpawnActorDeferred<ABlueprintSiteActor>(ABlueprintSiteActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->applyRecord(record);
    actor->FinishSpawning(record.transform);
    siteViews.Add(record.siteId, actor);
    return actor;
}

void UBuildingSubsystem::registerSiteView(ABlueprintSiteActor* site){
    if(site != nullptr && !isServer()){
        siteViews.Add(site->getSiteId(), site);
    }
}

void UBuildingSubsystem::unregisterSiteView(ABlueprintSiteActor* site){
    if(site != nullptr && !isServer()){
        siteViews.Remove(site->getSiteId());
    }
}

ABlueprintSiteActor* UBuildingSubsystem::findSiteActor(const FGuid& siteId) const{
    const TWeakObjectPtr<ABlueprintSiteActor>* found = siteViews.Find(siteId);
    return found != nullptr ? found->Get() : nullptr;
}

FS_BuildCommandResult UBuildingSubsystem::depositToBlueprint(APlayerState* player, const FGuid& siteId, FName itemId, const FS_BuildCheckOptions& options){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    FS_BlueprintSiteRecord* record = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = record != nullptr && catalog != nullptr ? catalog->getBlueprint(record->definitionId) : nullptr;
    if(record == nullptr || blueprint == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        // Bagless cannot deposit (amendment); hands may be full (Doc B18 10, S4-F08): the hand check is not part of checkPlayer.
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, true, findSiteActor(siteId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }else if(!options.skipCost){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        if(inventory == nullptr || !inventory->hasBag()){
            return FS_BuildCommandResult::refusal(T_Interaction_FailReason_NotAllowedInState);   // the rule holds when B18 asks too
        }
    }
    const UCarryComponent* carry = UCarryComponent::findFor(player);
    TArray<int32> filled;
    for(const FS_BlueprintFilledSlot& slot : record->filledSlots){
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(slot.stepIndex, slot.slotIndex));
    }
    int32 deposited = 0;
    // True when the open step does need something (that matches itemId): then a refusal means "you lack it", not "not needed".
    bool openStepNeedsIt = false;
    while(record->stepIndex < blueprint->steps.Num()){
        const TArray<FS_BlueprintSlot>& slots = blueprint->steps[record->stepIndex].slots;
        int32 chosen = INDEX_NONE;
        // Two passes: first a slot whose item is in the hands (3.4: hands first), then any slot the bag can pay.
        for(int32 pass = 0; pass < 2 && chosen == INDEX_NONE; pass++){
            for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
                const FS_BlueprintSlot& slot = slots[slotIndex];
                if(filled.Contains(UDA_BlueprintDefinition::makeSlotKey(record->stepIndex, slotIndex))){
                    continue;
                }
                if(!itemId.IsNone() && slot.acceptedItemId != itemId){
                    continue;
                }
                openStepNeedsIt = true;
                const bool inHands = carry != nullptr && carry->getCarriedItemsForCost(slot.acceptedItemId) > 0;
                if(pass == 0 && !inHands){
                    continue;
                }
                if(options.skipCost || countAvailable(player, slot.acceptedItemId) >= slot.quantity){
                    chosen = slotIndex;
                    break;
                }
            }
        }
        if(chosen == INDEX_NONE){
            break;   // nothing the player has fits the open step (3.9: it says what it needs next)
        }
        const FS_BlueprintSlot& slot = slots[chosen];
        if(!options.skipCost){
            consumeMaterials(player, {FS_BuildMaterialCost{slot.acceptedItemId, slot.quantity}});   // hands first, then bag
        }
        FS_BlueprintFilledSlot filledSlot;
        filledSlot.stepIndex = record->stepIndex;
        filledSlot.slotIndex = chosen;
        filledSlot.depositedEntry = makeStackEntry(slot.acceptedItemId, slot.quantity);
        record->filledSlots.Add(filledSlot);
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(record->stepIndex, chosen));
        deposited += slot.quantity;
        if(blueprint->isStepComplete(record->stepIndex, filled)){
            record->stepIndex++;   // the next step opens (3.9)
            FS_BuildBlueprintMessage message;
            message.siteId = siteId;
            message.stepIndex = record->stepIndex;
            broadcast(T_Building_Blueprint_StepAdvanced, message);
            raiseCosmetic(T_Cosmetic_Event_Building_BlueprintStep, record->transform.GetLocation(), player != nullptr ? player->GetPawn() : nullptr);
        }
        if(!UBuildingSettings::get()->depositAllPerPress){
            break;
        }
    }
    if(deposited == 0){
        return FS_BuildCommandResult::refusal(openStepNeedsIt ? T_Building_FailReason_InsufficientMaterials : T_Building_FailReason_ItemNotNeeded);
    }
    if(ABlueprintSiteActor* actor = findSiteActor(siteId)){
        actor->applyRecord(*record);
    }
    recomputeTotals();
    FS_BuildCommandResult result;
    result.id = siteId;
    result.quantity = deposited;
    if(record->stepIndex >= blueprint->steps.Num()){
        completeBlueprint(siteId, player);   // record is invalid after this line
    }
    return result;
}

void UBuildingSubsystem::completeBlueprint(const FGuid& siteId, APlayerState* player){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* found = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = found != nullptr && catalog != nullptr ? catalog->getBlueprint(found->definitionId) : nullptr;
    if(found == nullptr || blueprint == nullptr){
        return;
    }
    flushIntegrity();   // attach passes need settled scores (see requestPlacePiece)
    const FS_BlueprintSiteRecord site = *found;
    TArray<FGuid> newIds;
    TMap<FIntPoint, FGuid> pieceOfSlot;
    for(int32 stepIndex = 0; stepIndex < blueprint->steps.Num(); stepIndex++){
        for(int32 slotIndex = 0; slotIndex < blueprint->steps[stepIndex].slots.Num(); slotIndex++){
            const FS_BlueprintSlot& slot = blueprint->steps[stepIndex].slots[slotIndex];
            const UDA_BuildingPieceDefinition* piece = getPieceDefinition(slot.pieceDefinitionId);
            if(piece == nullptr){
                continue;
            }
            FS_PieceSaveRecord record;
            record.pieceId = FGuid::NewGuid();
            record.definitionId = piece->pieceId;
            record.transform = blueprint->getSlotWorldTransform(slot, site.transform, site.secondTransform);
            record.currentDurability = piece->maxDurability;
            record.owningPlayerId = getCharacterIdOf(player);
            record.placementNumber = carrier->takePlacementNumber();
            record.builtFromBlueprint = true;   // half refund (3.6), saved (S4-F20)
            const FS_GroundContact ground = probeGround(makePieceBox(*piece, record.transform));
            record.isAnchor = ground.touchesGround && piece->attachmentMethod == E_AttachmentMethod::Ground && piece->isAnchorCapable;
            record.restsOnGround = ground.touchesGround;
            record.spentMaterials = {FS_BuildMaterialCost{slot.acceptedItemId, slot.quantity}};
            record.structureId = siteId;   // BD37: the half refund is counted over the whole structure
            registerPieceRecord(record);
            newIds.Add(record.pieceId);
            pieceOfSlot.Add(FIntPoint(stepIndex, slotIndex), record.pieceId);
        }
    }
    TArray<FGuid> changed;
    for(const FGuid& pieceId : newIds){
        graph.computeOnAttach(pieceId, changed);
    }
    for(const FGuid& pieceId : newIds){
        if(const FS_PieceSaveRecord* record = findPieceRecord(pieceId)){
            spawnViewFor(*record);
        }
        const FS_BuildingSupportNode* node = graph.find(pieceId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            pendingCollapses.Add(pieceId, FGuid());   // the world changed since the site was tested: normal rules apply
        }
    }
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }
    if(pendingCollapses.Num() > 0){
        ensureIntegrityTicker();
    }
    onBlueprintCompletedLine(site, *blueprint, pieceOfSlot);   // Section 9: a prebuilt line gets its line record
    carrier->sites.Remove(siteId);
    TWeakObjectPtr<ABlueprintSiteActor> siteActor;
    if(siteViews.RemoveAndCopyValue(siteId, siteActor) && siteActor.IsValid()){
        siteActor->Destroy();
    }
    recomputeTotals();
    FS_BuildBlueprintMessage message;
    message.siteId = siteId;
    message.stepIndex = blueprint->steps.Num();
    broadcast(T_Building_Blueprint_Completed, message);
    raiseCosmetic(T_Cosmetic_Event_Building_PiecePlaced, site.transform.GetLocation(), player != nullptr ? player->GetPawn() : nullptr);
    BUILD_LOG(Log, this, "Blueprint %s completed: %d pieces", *site.definitionId.ToString(), newIds.Num());
}

FS_BuildCommandResult UBuildingSubsystem::cancelBlueprint(APlayerState* player, const FGuid& siteId, const FS_BuildCheckOptions& options){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* found = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    if(found == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    const FS_BlueprintSiteRecord site = *found;
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, site.transform.GetLocation(), UBuildingSettings::get()->useRange, false, findSiteActor(siteId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    TArray<FS_InventoryEntry> entries;
    int32 total = 0;
    for(const FS_BlueprintFilledSlot& filled : site.filledSlots){
        entries.Add(filled.depositedEntry);
        total += filled.depositedEntry.totalQuantity;
    }
    returnItems(player, entries, site.transform.GetLocation());   // every deposited item (designer-confirmed)
    carrier->sites.Remove(siteId);
    TWeakObjectPtr<ABlueprintSiteActor> siteActor;
    if(siteViews.RemoveAndCopyValue(siteId, siteActor) && siteActor.IsValid()){
        siteActor->Destroy();
    }
    recomputeTotals();
    FS_BuildCommandResult result;
    result.id = siteId;
    result.quantity = total;
    return result;
}

FS_BlueprintRequirement UBuildingSubsystem::getBlueprintNextRequirement(const FGuid& siteId) const{
    if(const ABlueprintSiteActor* actor = findSiteActor(siteId)){
        return actor->getNextRequirement();
    }
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* record = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = record != nullptr && catalog != nullptr ? catalog->getBlueprint(record->definitionId) : nullptr;
    if(blueprint == nullptr){
        return FS_BlueprintRequirement();
    }
    TArray<int32> filled;
    for(const FS_BlueprintFilledSlot& slot : record->filledSlots){
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(slot.stepIndex, slot.slotIndex));
    }
    return blueprint->getRequirement(record->stepIndex, filled);
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::getTotalRemainingMaterials() const{
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    return carrier != nullptr ? carrier->getRemainingMaterials() : TArray<FS_BuildMaterialCost>();
}

void UBuildingSubsystem::recomputeTotals(){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(carrier == nullptr || catalog == nullptr){
        return;
    }
    // 3.11: refreshed when a blueprint changes, never every frame.
    TMap<FName, int32> remaining;
    for(const TPair<FGuid, FS_BlueprintSiteRecord>& site : carrier->sites){
        const UDA_BlueprintDefinition* blueprint = catalog->getBlueprint(site.Value.definitionId);
        if(blueprint == nullptr){
            continue;
        }
        for(const FS_BuildMaterialCost& line : blueprint->getTotalMaterials()){
            remaining.FindOrAdd(line.itemId) += line.quantity;
        }
        for(const FS_BlueprintFilledSlot& filled : site.Value.filledSlots){
            remaining.FindOrAdd(filled.depositedEntry.itemId) -= filled.depositedEntry.totalQuantity;
        }
    }
    TArray<FS_BuildMaterialCost> totals;
    for(const TPair<FName, int32>& line : remaining){
        if(line.Value > 0){
            totals.Add(FS_BuildMaterialCost{line.Key, line.Value});
        }
    }
    totals.Sort([](const FS_BuildMaterialCost& first, const FS_BuildMaterialCost& second){
        return first.itemId.LexicalLess(second.itemId);
    });
    carrier->setRemainingMaterials(totals);
}


void UBuildingSubsystem::notifyRefusal(APlayerState* player, const FGameplayTag& reason) const{
    BUILD_LOG(Log, this, "Refused for %s: %s", *GetNameSafe(player), *reason.ToString());
    if(UBPC_BuildComponent* build = UBPC_BuildComponent::findFor(player)){
        build->clientBuildRefused(reason);   // runs locally on a listen-server host, is sent to a client otherwise
    }
}
