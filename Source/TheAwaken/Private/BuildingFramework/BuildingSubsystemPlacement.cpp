#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "BuildingFramework/03Interfaces/BPI_BuildKeepOut.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/AwakenWaterBody.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CraftingFramework/03Interfaces/BPI_ProgressionQuery.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/ALooseItemActor.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "LandscapeProxy.h"

namespace{
    FS_BuildValidationResult refuse(const FGameplayTag& reason){
        FS_BuildValidationResult result;
        result.isValid = false;
        result.failReasonTag = reason;
        return result;
    }

    FCollisionObjectQueryParams blockingObjects(){
        FCollisionObjectQueryParams objects;
        objects.AddObjectTypesToQuery(ECC_WorldStatic);
        objects.AddObjectTypesToQuery(ECC_WorldDynamic);
        objects.AddObjectTypesToQuery(ECC_Pawn);
        objects.AddObjectTypesToQuery(ECC_PhysicsBody);
        return objects;
    }
}

bool UBuildingSubsystem::isGroundActor(const AActor* actor, const UPrimitiveComponent* component){
    // 3.2 "terrain or rock" (BD36): landscape, or anything the level designer tagged as ground. A prop, a tree, a Save Point,
    // a piece, a site, water or a pawn is never ground, so an Anchor can never stand on something that may later go away.
    const FName groundTag = UBuildingSettings::get()->groundTag;
    if(component != nullptr && component->ComponentHasTag(groundTag)){
        return true;
    }
    if(actor == nullptr){
        return false;
    }
    return actor->IsA<ALandscapeProxy>() || actor->ActorHasTag(groundTag);
}

FTransform UBuildingSubsystem::sanitiseTransform(const FTransform& transform){
    FTransform clean = transform;
    clean.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(transform.Rotator().Yaw)));
    clean.SetScale3D(FVector::OneVector);
    return clean;
}

// ---------------------------------------------------------------- step 0

FGameplayTag UBuildingSubsystem::checkPlayer(APlayerState* player, const FVector& target, float range, bool requiresBag, const AActor* targetActor) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(player == nullptr || pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(services != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained (Doc02 19.6)
    }
    if(requiresBag){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        if(inventory == nullptr || !inventory->hasBag()){
            return T_Interaction_FailReason_NotAllowedInState;   // a Bagless player cannot build or deposit (Doc R01 3.8)
        }
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    // The host's eye (Doc B04 3.1: pawn position plus a stance eye height), never a camera.
    const FVector eye = pawn->GetPawnViewLocation();
    const float distance = FVector::Dist(eye, target);
    if(distance > range + settings->rangeSlack){
        return T_Interaction_FailReason_OutOfRange;   // inclusive (Doc02 19.9)
    }
    UWorld* world = GetWorld();
    if(world != nullptr && distance > settings->lineOfSightAllowance){
        FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingLineOfSight), false, pawn);
        if(targetActor != nullptr){
            params.AddIgnoredActor(targetActor);
        }
        FHitResult hit;
        if(world->LineTraceSingleByChannel(hit, eye, target, ECC_Visibility, params) && hit.Distance < distance - settings->lineOfSightAllowance){
            return T_Interaction_FailReason_NoLineOfSight;
        }
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------- steps 1 and 2

bool UBuildingSubsystem::isUnlocked(const FGameplayTag& blueprintTag) const{
    if(!blueprintTag.IsValid()){
        return true;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    UObject* progression = services != nullptr ? services->getSeam(UBPI_ProgressionQuery::StaticClass()) : nullptr;
    // Nobody to ask means locked: a gated piece never slips through because a framework is missing (as R02).
    return progression != nullptr && IBPI_ProgressionQuery::Execute_isUnlocked(progression, blueprintTag);
}

int32 UBuildingSubsystem::countAvailable(APlayerState* player, FName itemId) const{
    if(player == nullptr){
        return 0;
    }
    int32 total = 0;
    if(const UCarryComponent* carry = UCarryComponent::findFor(player)){
        total += carry->getCarriedItemsForCost(itemId);   // hands first (3.4)
    }
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* item = items != nullptr ? items->getDefinition(itemId) : nullptr;
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    if(item != nullptr && !item->isHeavy() && inventory != nullptr && inventory->hasBag()){
        total += inventory->getAvailableQuantity(itemId);   // a heavy item never enters the bag (S4-F01)
    }
    return total;
}

bool UBuildingSubsystem::hasMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost) const{
    for(const FS_BuildMaterialCost& line : cost){
        if(countAvailable(player, line.itemId) < line.quantity){
            return false;
        }
    }
    return true;
}

void UBuildingSubsystem::consumeMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost){
    UCarryComponent* carry = UCarryComponent::findFor(player);
    UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    for(const FS_BuildMaterialCost& line : cost){
        int32 remaining = line.quantity;
        if(carry != nullptr){
            remaining -= carry->consumeCarriedForCost(line.itemId, remaining);   // ends each carried unit with Placed (Doc B07)
        }
        if(remaining > 0 && bag != nullptr){
            const FS_InventoryResult removed = bag->removeStack(line.itemId, remaining);
            if(removed.succeeded()){
                remaining = 0;
            }
        }
        if(remaining > 0){
            // §16 defensive fallback: hasMaterials passed in this frame, so this is an implementation error. Nothing is lost:
            // the piece is still placed (the units already taken cannot be put back into the hands), and the error is logged.
            BUILD_LOG(Error, this, "consumeMaterials: %d x %s could not be taken after the check passed", remaining, *line.itemId.ToString());
        }
    }
}

// ---------------------------------------------------------------- step 3

FGameplayTag UBuildingSubsystem::checkOverlap(const FS_BuildingBox& box, bool mayTouchStaticGround, const TArray<const AActor*>& ignoreActors) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    const FS_BuildingBox inner = box.shrunkBy(settings->overlapTolerance);

    // Pieces from the index (the host's records include unloaded areas, 3.14).
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(inner, 0.0f, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(FBuildingGeometry::intersects(inner, neighbour.box.shrunkBy(settings->overlapTolerance), 0.0f)){
            return T_Building_FailReason_Overlapping;
        }
    }
    // Blueprint sites occupy their finished structure's space.
    if(const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        for(const TPair<FGuid, FS_BlueprintSiteRecord>& site : carrier->sites){
            const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(site.Value.definitionId) : nullptr;
            if(blueprint != nullptr && blueprint->siteBounds.IsValid
                && FBuildingGeometry::intersects(inner, FBuildingGeometry::makeBox(site.Value.transform, blueprint->siteBounds), 0.0f)){
                return T_Building_FailReason_Overlapping;
            }
        }
    }
    if(!isServer()){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        for(const TPair<FGuid, TWeakObjectPtr<ABlueprintSiteActor>>& site : siteViews){
            const UDA_BlueprintDefinition* blueprint = site.Value.IsValid() ? site.Value->findDefinition() : nullptr;
            if(blueprint != nullptr && blueprint->siteBounds.IsValid
                && FBuildingGeometry::intersects(inner, FBuildingGeometry::makeBox(site.Value->GetActorTransform(), blueprint->siteBounds), 0.0f)){
                return T_Building_FailReason_Overlapping;
            }
        }
    }
    // The world: pawns, movable objects, and static geometry for pieces that may not sink into it (BD31).
    UWorld* world = GetWorld();
    if(world == nullptr){
        return FGameplayTag();
    }
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingOverlap), false);
    for(const AActor* ignored : ignoreActors){
        params.AddIgnoredActor(ignored);
    }
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, inner.center, inner.getRotation(), blockingObjects(), FCollisionShape::MakeBox(inner.extent), params);
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(actor != nullptr && (actor->IsA<ABuildingPieceActor>() || actor->IsA<ABlueprintSiteActor>() || actor->IsA<AAwakenWaterBody>() || actor->IsA<ALooseItemActor>())){
            continue;   // pieces and sites were checked above; water is the support test's business; loose items get pushed aside
        }
        if(isGroundActor(actor, overlap.GetComponent()) && mayTouchStaticGround){
            continue;   // BD31: a foundation may sink into the terrain (never into a prop)
        }
        return T_Building_FailReason_Overlapping;
    }
    return FGameplayTag();
}

FGameplayTag UBuildingSubsystem::checkKeepOut(const FS_BuildingBox& box) const{
    for(const TWeakObjectPtr<UObject>& source : keepOutSources){
        if(source.IsValid() && source->Implements<UBPI_BuildKeepOut>()
            && IBPI_BuildKeepOut::Execute_isBoxKeptOut(source.Get(), box.center, box.extent, box.yawDegrees)){
            return T_Building_FailReason_KeepOut;
        }
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------- step 4

FS_GroundContact UBuildingSubsystem::probeGround(const FS_BuildingBox& box) const{
    FS_GroundContact contact;
    UWorld* world = GetWorld();
    if(world == nullptr){
        return contact;
    }
    const FS_BuildingBox probe = box.expandedBy(UBuildingSettings::get()->contactTolerance);
    FCollisionObjectQueryParams staticOnly;
    staticOnly.AddObjectTypesToQuery(ECC_WorldStatic);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, probe.center, probe.getRotation(), staticOnly, FCollisionShape::MakeBox(probe.extent), FCollisionQueryParams(SCENE_QUERY_STAT(BuildingGround), false));
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(const AAwakenWaterBody* water = Cast<AAwakenWaterBody>(actor)){
            contact.touchesIce = contact.touchesIce || water->isIceSolidNow();
            continue;
        }
        if(isGroundActor(actor, overlap.GetComponent())){
            contact.touchesGround = true;
        }
    }
    return contact;
}

FGameplayTag UBuildingSubsystem::checkSupport(const FS_BuildingBox& box, const UDA_BuildingPieceDefinition& definition, FS_BuildValidationResult& inOutResult) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    const FS_GroundContact ground = probeGround(box);
    if(ground.touchesIce && definition.attachmentMethod == E_AttachmentMethod::Ground){
        return T_Building_FailReason_NoValidSupport;   // an Anchor is never placed on ice (A93 UD17, A106 S3-F16)
    }
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(box, settings->contactTolerance, neighbours);
    float bestScore = 0.0f;
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, box, definition.canHangBelow, settings->supportVerticalTolerance)){
            inOutResult.supporterIds.Add(neighbour.id);
            const float throughNeighbour = neighbour.score - definition.integrityFalloffPerHop;
            if(throughNeighbour > bestScore || !inOutResult.resolvedParentPieceId.IsValid()){
                bestScore = FMath::Max(bestScore, throughNeighbour);
                inOutResult.resolvedParentPieceId = neighbour.id;
            }
        }
        if(FBuildingGeometry::canSupport(box, definition.providesSupport, neighbour.box, neighbour.canHangBelow, settings->supportVerticalTolerance)){
            inOutResult.supportedIds.Add(neighbour.id);
        }
    }
    // 3.1: rest on the ground or touch a piece that holds it. Mid-air (or only touching a ladder) is red.
    if(!ground.touchesGround && inOutResult.supporterIds.Num() == 0){
        return T_Building_FailReason_NoValidSupport;
    }
    // 3.2: an Anchor is a Ground piece on terrain. 3.12 (designer): any piece resting on terrain never falls for lack of support (BD35).
    inOutResult.isAnchor = ground.touchesGround && definition.attachmentMethod == E_AttachmentMethod::Ground && definition.isAnchorCapable;
    inOutResult.restsOnGround = ground.touchesGround;
    if(inOutResult.restsOnGround){
        inOutResult.resolvedParentPieceId.Invalidate();
    }
    inOutResult.predictedIntegrity = inOutResult.restsOnGround ? FBuildingSupportGraph::anchorScore : FMath::Max(0.0f, bestScore);
    // BD7: never sell a piece that falls the moment it is placed.
    if(!inOutResult.restsOnGround && inOutResult.predictedIntegrity <= definition.collapseThreshold){
        return T_Building_FailReason_NoValidSupport;
    }
    return FGameplayTag();
}

FGameplayTag UBuildingSubsystem::checkClimbSpace(const UDA_BuildingPieceDefinition& definition, const FTransform& transform) const{
    if(!definition.isClimbable()){
        return FGameplayTag();
    }
    // A box in front of the climbing side (+X of the mesh), centred on the middle of the route (3.15).
    const FVector middle = (definition.bottomAnchor + definition.topAnchor) * 0.5f;
    const FVector localCentre(definition.supportBounds.Max.X + definition.climbSpace.X * 0.5f, middle.Y, middle.Z);
    FS_BuildingBox space;
    space.center = transform.TransformPosition(localCentre);
    space.extent = definition.climbSpace * 0.5f;
    space.yawDegrees = transform.Rotator().Yaw;
    const FGameplayTag overlap = checkOverlap(space, false, {});
    return overlap.IsValid() ? T_Building_FailReason_NoClimbSpace : FGameplayTag();
}

// ---------------------------------------------------------------- the whole check and the command

FS_BuildValidationResult UBuildingSubsystem::validatePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options) const{
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(definition == nullptr){
        return refuse(T_Building_FailReason_NotFound);
    }
    if(definition->isTwoPoint()){
        return validateLinePlacement(player, request, options, *definition);   // Section 9
    }
    // Doc02 19.6 / BD4: yaw only, no scale (a client must not build a giant piece), no NaN. Straightened, never trusted.
    if(request.proposedTransform.ContainsNaN()){
        return refuse(T_Building_FailReason_NotFound);
    }
    if(!options.skipUnlock && !definition->manuallyBuildable){
        return refuse(T_Building_FailReason_NotFound);   // a blueprint-slot piece is never placed by hand
    }
    const FTransform transform = sanitiseTransform(request.proposedTransform);
    const FS_BuildingBox box = makePieceBox(*definition, transform);

    // 0. Player checks.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, box.center, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return refuse(playerReason);
        }
    }
    // 1. Unlocked.
    if(!options.skipUnlock && !isUnlocked(definition->requiredBlueprintTag)){
        return refuse(T_Building_FailReason_BlueprintLocked);
    }
    // 2. Materials (checked, not taken).
    if(!options.skipCost && !hasMaterials(player, definition->materialCost)){
        return refuse(T_Building_FailReason_InsufficientMaterials);
    }
    // 3. Overlap and keep-out.
    TArray<const AActor*> ignore;
    if(player != nullptr && player->GetPawn() != nullptr && options.skipPlayerChecks){
        ignore.Add(player->GetPawn());   // a dev command may build where the player stands
    }
    const FGameplayTag overlap = checkOverlap(box, definition->attachmentMethod == E_AttachmentMethod::Ground, ignore);
    if(overlap.IsValid()){
        return refuse(overlap);
    }
    const FGameplayTag keepOut = checkKeepOut(box);
    if(keepOut.IsValid()){
        return refuse(keepOut);
    }
    // 4. Support and climb space.
    FS_BuildValidationResult result;
    result.resolvedTransform = transform;
    const FGameplayTag support = checkSupport(box, *definition, result);
    if(support.IsValid()){
        return refuse(support);
    }
    if(definition->isClimbable() && definition->canHangBelow){
        // 3.15: a climbing rope needs something at its TOP: a piece it hangs from, or rock it is fixed to.
        const UBuildingSettings* settings = UBuildingSettings::get();
        bool topHeld = false;
        for(const FGuid& supporterId : result.supporterIds){
            const FS_BuildingBox* supporterBox = pieceBoxes.Find(supporterId);
            if(supporterBox != nullptr && supporterBox->getMinZ() >= box.getMaxZ() - settings->supportVerticalTolerance){
                topHeld = true;
                break;
            }
        }
        if(!topHeld){
            FS_BuildingBox top = box;
            top.extent.Z = settings->contactTolerance;
            top.center.Z = box.getMaxZ();
            topHeld = probeGround(top).touchesGround;
        }
        if(!topHeld){
            return refuse(T_Building_FailReason_NoValidSupport);
        }
    }
    const FGameplayTag climb = checkClimbSpace(*definition, transform);
    if(climb.IsValid()){
        return refuse(climb);
    }
    result.isValid = true;
    return result;
}

FS_BuildValidationResult UBuildingSubsystem::canPlaceAt(APlayerState* player, const FS_BuildPlacementRequest& request) const{
    return validatePlacement(player, request, FS_BuildCheckOptions());
}

FS_BuildValidationResult UBuildingSubsystem::requestPlacePiece(APlayerState* player, const FS_BuildPlacementRequest& request, FGuid& outPieceId, const FS_BuildCheckOptions& options){
    outPieceId.Invalidate();
    if(!isServer()){
        return refuse(T_Building_FailReason_NotFound);   // never trust a client (§12); the RPC brings the request here
    }
    // A recompute still spread over frames has zeroed its region: finish it first, or the checks and the attach pass
    // would read those zeros (and the pieces the new one props up would collapse when it ends).
    flushIntegrity();
    if(isCollapseInProgress()){
        return refuse(T_Building_FailReason_InUse);   // D7 rule 8: a collapse is still being taken down; the client can retry
    }
    // The host re-runs every check (10.1: never trusts the client's preview).
    FS_BuildValidationResult result = validatePlacement(player, request, options);
    if(!result.isValid){
        BUILD_LOG(Log, this, "Place %s refused: %s", *request.definitionId.ToString(), *result.failReasonTag.ToString());
        return result;
    }
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(definition->isTwoPoint()){
        return placeLine(player, request, result, options, outPieceId);   // Section 9
    }

    // 5. Deduct last (no partial application, Doc02 §6).
    if(!options.skipCost){
        consumeMaterials(player, definition->materialCost);
    }
    FS_PieceSaveRecord record;
    record.pieceId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = definition->pieceId;
    record.transform = result.resolvedTransform;
    record.parentPieceId = result.resolvedParentPieceId;
    record.currentDurability = definition->maxDurability;
    record.owningPlayerId = getCharacterIdOf(player);
    record.placementNumber = getCarrier()->takePlacementNumber();
    record.builtFromBlueprint = false;
    record.isAnchor = result.isAnchor;
    record.restsOnGround = result.restsOnGround;
    record.spentMaterials = options.skipCost ? TArray<FS_BuildMaterialCost>() : definition->materialCost;   // BD9: what was really paid
    registerPieceRecord(record);

    TArray<FGuid> changed;
    graph.computeOnAttach(record.pieceId, changed);   // 3.3 On Attach
    spawnViewFor(record);
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }

    FS_BuildPieceMessage message;
    message.pieceId = record.pieceId;
    message.definitionId = record.definitionId;
    message.owningPlayerId = record.owningPlayerId;
    message.location = record.transform.GetLocation();
    broadcast(T_Building_Piece_Placed, message);   // server only for the logic (A89); clients raise it from the actor (BD27)
    raiseCosmetic(T_Cosmetic_Event_Building_PiecePlaced, message.location, player != nullptr ? player->GetPawn() : nullptr);
    BUILD_LOG(Log, this, "Placed %s %s (score %.1f, anchor %s)", *record.definitionId.ToString(), *record.pieceId.ToString(), getIntegrityScore(record.pieceId), record.isAnchor ? TEXT("yes") : TEXT("no"));
    outPieceId = record.pieceId;
    return result;
}
