#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace{
    FS_BuildValidationResult refuseLine(const FGameplayTag& reason){
        FS_BuildValidationResult result;
        result.failReasonTag = reason;
        return result;
    }
}

FGuid UBuildingSubsystem::findEndPieceAt(const FVector& point) const{
    const float tolerance = UBuildingSettings::get()->contactTolerance;
    FS_BuildingBox probe;
    probe.center = point;
    probe.extent = FVector(tolerance + 5.0f);
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(probe, tolerance, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(neighbour.providesSupport){
            return neighbour.id;   // a supported log, a post: something a rope can be fixed to
        }
    }
    return FGuid();
}

FGameplayTag UBuildingSubsystem::checkLineGeometry(const UDA_BuildingPieceDefinition& definition, const FVector& pointA, const FVector& pointB, const FGuid& endA, const FGuid& endB, const AActor* ignoreActor) const{
    if(FVector::Dist(pointA, pointB) > definition.maxLineDistance){
        return T_Building_FailReason_TooFar;
    }
    UWorld* world = GetWorld();
    if(world == nullptr){
        return FGameplayTag();
    }
    const float radius = UBuildingSettings::get()->lineSweepRadius;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingLineSweep), false);
    if(ignoreActor != nullptr){
        params.AddIgnoredActor(ignoreActor);   // the player who fixes the rope stands at its end
    }
    for(const FGuid& end : {endA, endB}){
        if(const ABuildingPieceActor* actor = findPieceActor(end)){
            params.AddIgnoredActor(actor);   // "apart from the two end structures themselves"
        }
    }
    // Start and stop a little inside the span, so the sweep does not begin inside the end posts' surfaces.
    const FVector direction = (pointB - pointA).GetSafeNormal();
    const FVector start = pointA + direction * radius * 2.0f;
    const FVector stop = pointB - direction * radius * 2.0f;
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    FHitResult hit;
    if(world->SweepSingleByObjectType(hit, start, stop, FQuat::Identity, objects, FCollisionShape::MakeSphere(radius), params)){
        return T_Building_FailReason_LineBlocked;   // anything in the way makes the preview red (Doc B09 3.5)
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::fixLineStart(APlayerState* player, FName definitionId, const FVector& point, const FS_BuildCheckOptions& options){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(definitionId);
    if(!isServer() || definition == nullptr || !definition->isTwoPoint() || player == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, point, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(!options.skipUnlock && !isUnlocked(definition->requiredBlueprintTag)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_BlueprintLocked);
    }
    const FGuid endPiece = findEndPieceAt(point);
    if(!endPiece.IsValid()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NoValidSupport);
    }
    FS_PendingLineStart start;
    start.definitionId = definitionId;
    start.point = point;
    start.endPieceId = endPiece;
    pendingLineStarts.Add(player, start);   // nothing is spent: cost is deducted only on a full pass
    FS_BuildCommandResult result;
    result.id = endPiece;
    return result;
}

void UBuildingSubsystem::cancelLineStart(APlayerState* player){
    if(player != nullptr && pendingLineStarts.Remove(player) > 0){
        BUILD_LOG(Log, this, "Line start of %s discarded (3.13 S4-F33)", *GetNameSafe(player));
    }
    // Starts of players who are gone (the PlayerState of a disconnected client) are dropped too.
    for(auto iterator = pendingLineStarts.CreateIterator(); iterator; ++iterator){
        if(!iterator->Key.IsValid()){
            iterator.RemoveCurrent();
            BUILD_LOG(Log, this, "Line start of a player who left discarded (3.13 S4-F33)");
        }
    }
}

FS_BuildValidationResult UBuildingSubsystem::validateLinePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options, const UDA_BuildingPieceDefinition& definition) const{
    if(!request.hasSecondTransform){
        return refuseLine(T_Building_FailReason_NotFound);
    }
    const FVector pointA = request.proposedTransform.GetLocation();
    const FVector pointB = request.secondTransform.GetLocation();
    if(request.proposedTransform.ContainsNaN() || request.secondTransform.ContainsNaN()){
        return refuseLine(T_Building_FailReason_NotFound);
    }
    // 0. Player checks (A103 S4-F23), and the held first point on the host. A client's preview has no held point.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, pointB, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return refuseLine(playerReason);
        }
        if(isServer()){
            const FS_PendingLineStart* start = pendingLineStarts.Find(player);
            if(start == nullptr || start->definitionId != definition.pieceId || FVector::Dist(start->point, pointA) > UBuildingSettings::get()->lineStartTolerance){
                return refuseLine(T_Building_FailReason_NotFound);
            }
        }
    }
    // 1. Unlocked. 2. Cost (a manual rope; a prebuilt line is a blueprint site instead).
    if(!options.skipUnlock && !isUnlocked(definition.requiredBlueprintTag)){
        return refuseLine(T_Building_FailReason_BlueprintLocked);
    }
    if(!options.skipCost && !hasMaterials(player, definition.materialCost)){
        return refuseLine(T_Building_FailReason_InsufficientMaterials);
    }
    // 3. Each end valid: it touches a placed piece; two different pieces.
    const FGuid endA = findEndPieceAt(pointA);
    const FGuid endB = findEndPieceAt(pointB);
    if(!endA.IsValid() || !endB.IsValid() || endA == endB){
        return refuseLine(T_Building_FailReason_NoValidSupport);
    }
    // 4. Distance. 5. A clear line.
    const FGameplayTag geometry = checkLineGeometry(definition, pointA, pointB, endA, endB, player != nullptr ? player->GetPawn() : nullptr);
    if(geometry.IsValid()){
        return refuseLine(geometry);
    }
    FS_BuildValidationResult result;
    result.isValid = true;
    result.resolvedTransform = request.proposedTransform;
    result.lineEndPieceIdA = endA;
    result.lineEndPieceIdB = endB;
    return result;
}

FS_BuildValidationResult UBuildingSubsystem::placeLine(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildValidationResult& validation, const FS_BuildCheckOptions& options, FGuid& outLineId){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(!options.skipCost){
        consumeMaterials(player, definition->materialCost);   // 6. last
    }
    FS_LineRecord record;
    record.lineId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = request.definitionId;
    record.endPieceIdA = validation.lineEndPieceIdA;
    record.endPieceIdB = validation.lineEndPieceIdB;
    record.pointA = request.proposedTransform.GetLocation();
    record.pointB = request.secondTransform.GetLocation();
    record.placementNumber = getCarrier()->takePlacementNumber();
    registerLine(record);
    pendingLineStarts.Remove(player);
    outLineId = record.lineId;

    FS_BuildPieceMessage message;
    message.pieceId = record.lineId;
    message.definitionId = record.definitionId;
    message.owningPlayerId = getCharacterIdOf(player);
    message.location = (record.pointA + record.pointB) * 0.5f;
    broadcast(T_Building_Piece_Placed, message);
    raiseCosmetic(T_Cosmetic_Event_Building_LinkPlaced, message.location, player != nullptr ? player->GetPawn() : nullptr);
    return validation;
}

void UBuildingSubsystem::registerLine(const FS_LineRecord& record){
    getCarrier()->lines.Add(record.lineId, record);
    spawnLineView(record);
}

ABuildingLineActor* UBuildingSubsystem::spawnLineView(const FS_LineRecord& record){
    UWorld* world = GetWorld();
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    if(world == nullptr || definition == nullptr || !isAreaLoaded(record.pointA)){
        return nullptr;
    }
    UClass* actorClass = definition->lineActorClass.LoadSynchronous();
    if(actorClass == nullptr){
        actorClass = ABuildingLineActor::StaticClass();   // Doc B09 points lineActorClass at its own subclass
    }
    const FTransform transform((record.pointA + record.pointB) * 0.5f);
    ABuildingLineActor* actor = world->SpawnActorDeferred<ABuildingLineActor>(actorClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->applyRecord(record);
    actor->FinishSpawning(transform);
    lineViews.Add(record.lineId, actor);
    return actor;
}

const FS_LineRecord* UBuildingSubsystem::findLineRecord(const FGuid& lineId) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->lines.Find(lineId) : nullptr;
}

void UBuildingSubsystem::removeLine(const FGuid& lineId, E_LineRemovalCause cause){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const FS_LineRecord* found = carrier != nullptr ? carrier->lines.Find(lineId) : nullptr;
    if(found == nullptr){
        return;
    }
    const FS_LineRecord record = *found;   // a copy: listeners read it while the map changes
    onLineRemoved.Broadcast(record, cause);   // Doc B09: the rider falls, packets drop at the break point
    carrier->lines.Remove(lineId);   // no refund of its own (S4-F16)
    TWeakObjectPtr<ABuildingLineActor> actor;
    if(lineViews.RemoveAndCopyValue(lineId, actor) && actor.IsValid()){
        actor->Destroy();
    }
    BUILD_LOG(Log, this, "Line %s removed (%s)", *lineId.ToString(), *UEnum::GetValueAsString(cause));
}

ABuildingLineActor* UBuildingSubsystem::findLineActor(const FGuid& lineId) const{
    const TWeakObjectPtr<ABuildingLineActor>* found = lineViews.Find(lineId);
    return found != nullptr ? found->Get() : nullptr;
}

void UBuildingSubsystem::removeLinesAttachedTo(const FGuid& pieceId){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(carrier == nullptr){
        return;
    }
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_LineRecord>& line : carrier->lines){
        if(line.Value.endPieceIdA == pieceId || line.Value.endPieceIdB == pieceId){
            doomed.Add(line.Key);
        }
    }
    for(const FGuid& lineId : doomed){
        removeLine(lineId, E_LineRemovalCause::EndRemoved);   // 3.13: a line whose end goes away is removed
    }
    // A held first point on that piece is discarded too (S4-F33).
    for(auto iterator = pendingLineStarts.CreateIterator(); iterator; ++iterator){
        if(iterator->Value.endPieceId == pieceId){
            iterator.RemoveCurrent();
        }
    }
}

void UBuildingSubsystem::onBlueprintCompletedLine(const FS_BlueprintSiteRecord& site, const UDA_BlueprintDefinition& blueprint, const TMap<FIntPoint, FGuid>& pieceOfSlot){
    if(!blueprint.isLine){
        return;
    }
    const FGuid* endA = pieceOfSlot.Find(blueprint.lineEndSlotA);
    const FGuid* endB = pieceOfSlot.Find(blueprint.lineEndSlotB);
    const FS_PieceSaveRecord* recordA = endA != nullptr ? findPieceRecord(*endA) : nullptr;
    const FS_PieceSaveRecord* recordB = endB != nullptr ? findPieceRecord(*endB) : nullptr;
    const UDA_BuildingPieceDefinition* pieceA = recordA != nullptr ? getPieceDefinition(recordA->definitionId) : nullptr;
    const UDA_BuildingPieceDefinition* pieceB = recordB != nullptr ? getPieceDefinition(recordB->definitionId) : nullptr;
    if(pieceA == nullptr || pieceB == nullptr){
        return;
    }
    FS_LineRecord record;
    record.lineId = FGuid::NewGuid();
    record.definitionId = blueprint.lineDefinitionId;
    record.endPieceIdA = *endA;
    record.endPieceIdB = *endB;
    // The line runs between the tops of the two end pieces.
    record.pointA = recordA->transform.TransformPosition(FVector(0.0f, 0.0f, pieceA->supportBounds.Max.Z));
    record.pointB = recordB->transform.TransformPosition(FVector(0.0f, 0.0f, pieceB->supportBounds.Max.Z));
    record.placementNumber = getCarrier()->takePlacementNumber();
    registerLine(record);
}
