#include "BuildingFramework/BuildingSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "BuildingFramework/BuildingDebrisActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CraftingFramework/UCraftingStationComponent.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

void UBuildingSubsystem::removePiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag){
    if(!isServer() || findPieceRecord(pieceId) == nullptr){
        return;
    }
    finishPendingRecompute();          // read the last cut's results before the graph starts a new one
    takeDownPiece(pieceId, reason, removedByPlayerId, reasonTag);
    recomputeCause = removedByPlayerId;
    graph.removeNodeAndBeginRecompute(pieceId);   // 3.3 On Detach/Destroy
    if(tickIntegrity(0.0f)){
        ensureIntegrityTicker();       // the rest continues next frame (A95: the work per frame has a limit)
    }
}

void UBuildingSubsystem::damagePiece(const FGuid& pieceId, float amount, const FGameplayTag& sourceTag){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || amount <= 0.0f){
        return;
    }
    record->currentDurability = FMath::Max(0.0f, record->currentDurability - amount);
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->setDurability(record->currentDurability);
    }
    FS_BuildDurabilityMessage message;
    message.pieceId = pieceId;
    message.newDurability = record->currentDurability;
    message.maxDurability = definition->maxDurability;
    broadcast(T_Building_Piece_DurabilityChanged, message);
    BUILD_LOG(Log, this, "Piece %s took %.1f (%s): %.1f / %.1f", *pieceId.ToString(), amount, *sourceTag.ToString(), record->currentDurability, definition->maxDurability);
    if(record->currentDurability <= 0.0f){
        removePiece(pieceId, E_PieceRemovalReason::Destroyed, FGuid(), sourceTag);
    }
}

bool UBuildingSubsystem::isIntegrityBusy() const{
    return graph.isRecomputing() || pendingCollapses.Num() > 0;
}

void UBuildingSubsystem::flushIntegrity(){
    // D7 rule 8: settle the RECORDS (recompute and cascade) now; the queued views keep draining 16 per frame and are never forced through.
    drainViewsInTick = false;
    while(tickIntegrity(0.0f)){
        if(!isIntegrityBusy()){
            break;   // only the view queue is left
        }
    }
    drainViewsInTick = true;
    if(integrityTicker.IsValid() && takedownQueue.Num() == 0){
        FTSTicker::GetCoreTicker().RemoveTicker(integrityTicker);
        integrityTicker.Reset();
    }else if(takedownQueue.Num() > 0){
        ensureIntegrityTicker();
    }
}

void UBuildingSubsystem::finishPendingRecompute(){
    if(graph.isRecomputing()){
        graph.stepRecompute(MAX_int32);
        harvestRecompute();
    }
}

void UBuildingSubsystem::harvestRecompute(){
    for(const FGuid& changedId : graph.getChangedScores()){
        syncIntegrityToActor(changedId);   // Stable / Strained follow the new score
    }
    for(const FGuid& fallenId : graph.getFallingNodes()){
        if(!pendingCollapses.Contains(fallenId)){
            pendingCollapses.Add(fallenId, recomputeCause);   // the cause of THIS recompute, not of a later cut
        }
    }
}

void UBuildingSubsystem::ensureIntegrityTicker(){
    if(!integrityTicker.IsValid()){
        integrityTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBuildingSubsystem::tickIntegrityFromTicker), 0.0f);
    }
}

bool UBuildingSubsystem::tickIntegrityFromTicker(float deltaTime){
    const bool moreToDo = tickIntegrity(deltaTime);
    if(!moreToDo){
        integrityTicker.Reset();   // returning false removes the ticker: only then is the handle stale
    }
    return moreToDo;
}

bool UBuildingSubsystem::tickIntegrity(float deltaTime){
    // D7: the views of earlier collapses, takedownsPerFrame at a time (16: 200 pieces take 13 frames).
    if(drainViewsInTick && takedownQueue.Num() > 0){
        drainTakedowns(UBuildingSettings::get()->takedownsPerFrame);
    }
    if(graph.isRecomputing()){
        if(!graph.stepRecompute(UBuildingSettings::get()->recomputeNodesPerFrame)){
            return true;   // next frame
        }
        harvestRecompute();
    }
    if(pendingCollapses.Num() > 0){
        // 10.2: collapse is resolved after the full pass, in one batch; the batch then gets one more recompute (the cascade).
        const TMap<FGuid, FGuid> batch = MoveTemp(pendingCollapses);
        pendingCollapses.Reset();
        TArray<FGuid> batchIds;
        for(const TPair<FGuid, FGuid>& fallen : batch){
            // D7 rule 2: the records of the whole batch go now, so the support graph and the building truth are never half-collapsed;
            // the views follow over the next frames, cascade level by cascade level (queue order).
            FQueuedTakedown takedown;
            if(takeDownRecord(fallen.Key, E_PieceRemovalReason::Collapsed, fallen.Value, FGameplayTag(), takedown)){
                takedownQueue.Add(MoveTemp(takedown));
            }
            batchIds.Add(fallen.Key);
            recomputeCause = fallen.Value;   // the cascade inherits the batch's cause
        }
        graph.removeNodesAndBeginRecompute(batchIds);
        return true;
    }
    return takedownQueue.Num() > 0;   // done when the view queue is empty too
}

bool UBuildingSubsystem::drainTakedowns(int32 maxCount){
    const int32 count = FMath::Min(FMath::Max(1, maxCount), takedownQueue.Num());
    for(int32 queueIndex = 0; queueIndex < count; queueIndex++){
        finishTakedown(takedownQueue[queueIndex]);
    }
    takedownQueue.RemoveAt(0, count, EAllowShrinking::No);
    if(count > 0){
        BUILD_LOG(Verbose, this, "Collapse: %d piece view(s) taken down, %d left", count, takedownQueue.Num());
    }
    return takedownQueue.Num() > 0;
}

void UBuildingSubsystem::takeDownPiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag){
    // One piece (demolish, destroyed, removed): the record and the view in the same call, as before.
    FQueuedTakedown takedown;
    if(takeDownRecord(pieceId, reason, removedByPlayerId, reasonTag, takedown)){
        finishTakedown(takedown);
    }
}

bool UBuildingSubsystem::takeDownRecord(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag, FQueuedTakedown& outTakedown){
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    if(found == nullptr){
        return false;
    }
    outTakedown.record = *found;
    outTakedown.reason = reason;
    outTakedown.removedByPlayerId = removedByPlayerId;
    outTakedown.reasonTag = reasonTag;
    removeLinesAttachedTo(pieceId);   // 3.13: a line whose end goes away is removed (Section 9)
    cancelLightTimer(pieceId);        // Section 10
    unregisterPieceRecord(pieceId);
    return true;
}

void UBuildingSubsystem::finishTakedown(const FQueuedTakedown& takedown){
    const FS_PieceSaveRecord& record = takedown.record;
    const FGuid& pieceId = record.pieceId;
    const E_PieceRemovalReason reason = takedown.reason;
    const FGuid& removedByPlayerId = takedown.removedByPlayerId;
    const FGameplayTag& reasonTag = takedown.reasonTag;
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    const FVector location = record.transform.GetLocation();
    const bool choseIt = reason == E_PieceRemovalReason::Demolished;

    if(!choseIt){
        // 3.6 S4-F24: close what uses it. A station's session returns its staged items (Doc R02 3.8).
        if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
            if(UCraftingStationComponent* station = UCraftingStationComponent::findOn(actor)){
                station->forceRelease(E_CraftingCloseReason::StationLost);
            }
        }
        dropContents(record);   // 3.6 A92: whatever it held drops loose at its position, no refund
    }
    if(reason == E_PieceRemovalReason::Collapsed && definition != nullptr){
        applyDebrisDamage(record, *definition);   // 3.12, BD32: only a collapse hurts people below (host only; debris on guests is visual)
        if(definition->collapseOutcome == E_CollapseOutcome::Recover){
            recoverMaterials(record, *definition);   // D7: a Destroyed piece is always Break, so only Collapsed reaches this
        }
    }
    // Destroying the actor runs the EndPlay of B18's lock, R01's container and R13's Save Point companion: they release themselves.
    removeView(pieceId);

    if(!choseIt && reason != E_PieceRemovalReason::Removed && definition != nullptr){
        // D7 rule 3: no replicated debris actor. The cosmetic event below carries the piece id, the impulse and the yaw, and every machine
        // (this host included) spawns its own debris in onCosmeticReceived.
        FS_BuildPieceMessage message;
        message.pieceId = pieceId;
        message.definitionId = record.definitionId;
        message.owningPlayerId = record.owningPlayerId;
        message.removedByPlayerId = reason == E_PieceRemovalReason::Collapsed ? removedByPlayerId : FGuid();
        message.reasonTag = reasonTag;
        message.location = location;
        broadcast(reason == E_PieceRemovalReason::Destroyed ? T_Building_Piece_Destroyed : T_Building_Piece_Collapsed, message);
        UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
        if(cosmetics != nullptr){
            const float strength = UBuildingSettings::get()->collapseImpulse;
            FS_CosmeticEvent event;
            event.eventTag = T_Cosmetic_Event_Building_PieceCollapsed;
            event.location = location;
            event.instigator = UCosmeticEventSubsystem::makeInstigatorId(nullptr);
            event.magnitude = 1.0f;
            event.detailId = record.definitionId;
            event.detailVector = FVector(FMath::FRandRange(-strength, strength), FMath::FRandRange(-strength, strength), FMath::FRandRange(0.0f, strength * 0.5f));
            event.detailYaw = record.transform.Rotator().Yaw;
            cosmetics->raiseCosmeticEvent(event);
        }
    }
    BUILD_LOG(Log, this, "Piece %s (%s) removed: %s", *pieceId.ToString(), *record.definitionId.ToString(), *UEnum::GetValueAsString(reason));
}

void UBuildingSubsystem::dropContents(const FS_PieceSaveRecord& record){
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryServices* services = UInventoryServices::get(this);
    UInventoryData* contents = registry != nullptr ? registry->findInventory(record.pieceId) : nullptr;   // found even while unloaded (BD13)
    if(contents == nullptr || services == nullptr){
        return;
    }
    const TArray<FS_InventoryEntry> entries = contents->getEntries();
    const FVector location = record.transform.GetLocation() + FVector(0.0f, 0.0f, 50.0f);
    for(const FS_InventoryEntry& entry : entries){
        services->spawnLooseItem(nullptr, entry, location);   // under the lifetime of Doc02 19.7; nobody instigated it
    }
    registry->destroyInventory(record.pieceId);
}

void UBuildingSubsystem::applyDebrisDamage(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    UWorld* world = GetWorld();
    const float damage = definition.getDebrisDamage();
    if(world == nullptr || damage <= 0.0f){
        return;
    }
    // BD20: the piece's box extended downward by debrisDamageDepth. The shape is data (A94: "not decided and data").
    const float depth = UBuildingSettings::get()->debrisDamageDepth;
    FS_BuildingBox area = makePieceBox(definition, record.transform);
    area.center.Z -= depth * 0.5f;
    area.extent.Z += depth * 0.5f;
    FCollisionObjectQueryParams pawns;
    pawns.AddObjectTypesToQuery(ECC_Pawn);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, area.center, area.getRotation(), pawns, FCollisionShape::MakeBox(area.extent), FCollisionQueryParams(SCENE_QUERY_STAT(BuildingDebris), false));
    TSet<AActor*> hit;
    for(const FOverlapResult& overlap : overlaps){
        AActor* victim = overlap.GetActor();
        if(victim == nullptr || hit.Contains(victim)){
            continue;
        }
        hit.Add(victim);
        FS_DamageEvent event;
        event.victim = victim;
        event.amount = damage;
        event.amountBefore = damage;
        event.damageTypeTag = T_DamageType_Debris;   // behaves like Fall: ignores armor, clothes, Block and Dodge (A94)
        event.hitLocation = victim->GetActorLocation();
        UCombatLibrary::applyDamage(victim, event);   // a normal hit through the damage order of Doc R03 3.7
    }
}

void UBuildingSubsystem::recoverMaterials(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    const UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr){
        return;
    }
    // D7: the materials, never the piece. Never more than a demolish refund: the demolish refund is computed the same way (a blueprint
    // structure through its ledger, so a structure never gives back more than its fraction in total), then scaled by the recover percent.
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildMaterialCost> refund;
    if(record.builtFromBlueprint && record.structureId.IsValid()){
        FS_StructureRefundRecord& ledger = getCarrier()->structures.FindOrAdd(record.structureId);
        ledger.structureId = record.structureId;
        refund = computeStructureRefund(ledger, record.spentMaterials, settings->blueprintRefundFraction);
    }else{
        refund = computeRefund(record.spentMaterials, record.builtFromBlueprint, definition.demolishRefundPercent, settings->blueprintRefundFraction);
    }
    const float share = FMath::Clamp(definition.collapseRecoverPercent / 100.0f, 0.0f, 1.0f);
    const FVector centre = record.transform.GetLocation() + FVector(0.0f, 0.0f, 50.0f);
    int32 line = 0;
    for(const FS_BuildMaterialCost& cost : refund){
        const int32 quantity = FMath::FloorToInt(cost.quantity * share + KINDA_SMALL_NUMBER);
        if(quantity <= 0){
            continue;
        }
        // One loose item per material line, with a count, on spread points (they share the 16-per-frame takedown step).
        const FVector offset = FRotator(0.0f, line * 70.0f, 0.0f).Vector() * 40.0f;
        services->spawnLooseItem(nullptr, makeStackEntry(cost.itemId, quantity), centre + offset);
        line++;
    }
}

void UBuildingSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    if(event.eventTag != T_Cosmetic_Event_Building_PieceCollapsed || event.detailId.IsNone()){
        return;
    }
    UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_DedicatedServer){
        return;   // nobody looks at debris on a dedicated server
    }
    // D7 rule 6: a machine spawns no debris for a piece far from its local player (the piece still goes).
    const float maxDistance = UBuildingSettings::get()->debrisMaxDistanceCm;
    if(maxDistance > 0.0f){
        const APlayerController* controller = world->GetFirstPlayerController();
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        if(pawn != nullptr && FVector::DistSquared(pawn->GetActorLocation(), FVector(event.location)) > FMath::Square(maxDistance)){
            return;
        }
    }
    FS_PieceSaveRecord record;
    record.definitionId = event.detailId;
    record.transform = FTransform(FRotator(0.0f, event.detailYaw, 0.0f), FVector(event.location));
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(event.detailId);
    if(definition == nullptr){
        return;
    }
    if(!isAreaLoaded(record.transform.GetLocation())){
        return;   // Doc02 19.7: debris exists only where the area is loaded
    }
    ABuildingDebrisActor* debris = world->SpawnActorDeferred<ABuildingDebrisActor>(ABuildingDebrisActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(debris != nullptr){
        debris->setup(record.definitionId, FVector(event.detailVector));
        debris->FinishSpawning(record.transform);
    }
}

void UBuildingSubsystem::spawnDebris(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    UWorld* world = GetWorld();
    if(world == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return;   // Doc02 19.7: debris exists only where the area is loaded
    }
    ABuildingDebrisActor* debris = world->SpawnActorDeferred<ABuildingDebrisActor>(ABuildingDebrisActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(debris == nullptr){
        return;
    }
    const float strength = UBuildingSettings::get()->collapseImpulse;
    const FVector impulse(FMath::FRandRange(-strength, strength), FMath::FRandRange(-strength, strength), FMath::FRandRange(0.0f, strength * 0.5f));
    debris->setup(record.definitionId, impulse);   // "a small randomized impulse" (10.3)
    debris->FinishSpawning(record.transform);
}


FS_BuildValidationResult UBuildingSubsystem::movePiece(APlayerState* player, const FGuid& pieceId, const FTransform& newTransform, const FS_BuildCheckOptions& options){
    FS_BuildValidationResult result;
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = found != nullptr ? getPieceDefinition(found->definitionId) : nullptr;
    if(found == nullptr || definition == nullptr){
        result.failReasonTag = T_Building_FailReason_NotFound;
        return result;
    }
    flushIntegrity();
    // Check the new spot like a placement, without the piece itself (out of the index for the check) and without a cost.
    const FS_BuildingBox oldBox = pieceBoxes.FindRef(pieceId);
    removeFromIndex(pieceId);
    FS_BuildPlacementRequest request;
    request.definitionId = found->definitionId;
    request.proposedTransform = newTransform;
    FS_BuildCheckOptions moveOptions = options;
    moveOptions.skipCost = true;
    moveOptions.skipUnlock = true;
    result = validatePlacement(player, request, moveOptions);
    if(!result.isValid){
        addToIndex(pieceId, oldBox);   // nothing changed
        return result;
    }
    // Detach at the old place (3.3), finished at once, then attach at the new one.
    removeLinesAttachedTo(pieceId);   // a moved end breaks its line
    graph.removeNodeAndBeginRecompute(pieceId);
    graph.stepRecompute(MAX_int32);
    const TArray<FGuid> lostSupport = graph.getFallingNodes();
    const TArray<FGuid> changedByDetach = graph.getChangedScores();
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    record->transform = result.resolvedTransform;
    record->parentPieceId = result.resolvedParentPieceId;
    record->isAnchor = result.isAnchor;
    record->restsOnGround = result.restsOnGround;
    addToIndex(pieceId, makePieceBox(*definition, record->transform));
    graph.addNode(makeNode(*record, *definition));
    connectEdges(pieceId);
    TArray<FGuid> changed;
    graph.computeOnAttach(pieceId, changed);
    for(const FGuid& changedId : changedByDetach){
        syncIntegrityToActor(changedId);
    }
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }
    // What the piece held at its old place and is not held again now falls by the normal rules.
    for(const FGuid& fallenId : lostSupport){
        const FS_BuildingSupportNode* node = graph.find(fallenId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            pendingCollapses.Add(fallenId, getCharacterIdOf(player));
        }
    }
    // SIM-BUILD-001 / OPT-BLD-005: a piece is dormant and replicates neither movement nor its transform, so moving the actor moved it on the
    // host only. The view is respawned instead, as a restore does: every machine gets the new place, and attachedParentPieceId comes from the
    // updated record. The companion (a Save Point) and the station id are made again by spawnViewFor; a station session on the old view ends
    // when that view is destroyed.
    spawnViewFor(*record);
    if(pendingCollapses.Num() > 0 && tickIntegrity(0.0f)){
        ensureIntegrityTicker();
    }
    return result;
}
