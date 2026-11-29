#include "BuildingFramework/BuildingSubsystem.h"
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
    while(tickIntegrity(0.0f)){
    }
    if(integrityTicker.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(integrityTicker);
        integrityTicker.Reset();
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
            takeDownPiece(fallen.Key, E_PieceRemovalReason::Collapsed, fallen.Value);
            batchIds.Add(fallen.Key);
            recomputeCause = fallen.Value;   // the cascade inherits the batch's cause
        }
        graph.removeNodesAndBeginRecompute(batchIds);
        return true;
    }
    return false;   // done
}

void UBuildingSubsystem::takeDownPiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag){
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    if(found == nullptr){
        return;
    }
    const FS_PieceSaveRecord record = *found;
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
        applyDebrisDamage(record, *definition);   // 3.12, BD32: only a collapse hurts people below
    }
    removeLinesAttachedTo(pieceId);   // 3.13: a line whose end goes away is removed (Section 9)
    cancelLightTimer(pieceId);        // Section 10
    unregisterPieceRecord(pieceId);
    // Destroying the actor runs the EndPlay of B18's lock, R01's container and R13's Save Point companion: they release themselves.
    removeView(pieceId);

    if(!choseIt && reason != E_PieceRemovalReason::Removed && definition != nullptr){
        spawnDebris(record, *definition);
        FS_BuildPieceMessage message;
        message.pieceId = pieceId;
        message.definitionId = record.definitionId;
        message.owningPlayerId = record.owningPlayerId;
        message.removedByPlayerId = reason == E_PieceRemovalReason::Collapsed ? removedByPlayerId : FGuid();
        message.reasonTag = reasonTag;
        message.location = location;
        broadcast(reason == E_PieceRemovalReason::Destroyed ? T_Building_Piece_Destroyed : T_Building_Piece_Collapsed, message);
        raiseCosmetic(T_Cosmetic_Event_Building_PieceCollapsed, location, nullptr);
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
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->SetActorTransform(record->transform);   // the companion (a Save Point) is attached and follows
    }
    if(pendingCollapses.Num() > 0 && tickIntegrity(0.0f)){
        ensureIntegrityTicker();
    }
    return result;
}
