#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "SaveFramework/SavePoint.h"

void UBuildingSubsystem::getSnapshotForSave(FS_BuildingWorldSnapshot& outSnapshot){
    flushIntegrity();
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(carrier == nullptr){
        return;
    }
    const int64 now = getGameTimeNow();
    for(const TPair<FGuid, FS_PieceSaveRecord>& entry : carrier->pieces){
        FS_PieceSaveRecord record = entry.Value;
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
        if(definition != nullptr && definition->emitsLight && definition->requiresFuel){
            // 3.7 S4-F09: isLit, the absolute game time of the save, and the fuel at that time.
            record.currentFuelRemaining = computeFuelRemaining(record.isLit, true, record.currentFuelRemaining, record.savedGameTime, now);
            record.savedGameTime = now;
        }
        outSnapshot.pieces.Add(record);
    }
    outSnapshot.pieces.Sort([](const FS_PieceSaveRecord& first, const FS_PieceSaveRecord& second){
        return first.placementNumber < second.placementNumber;
    });
    carrier->sites.GenerateValueArray(outSnapshot.sites);
    carrier->lines.GenerateValueArray(outSnapshot.lines);
    carrier->structures.GenerateValueArray(outSnapshot.structures);
    outSnapshot.nextPlacementNumber = carrier->nextPlacementNumber;
}

void UBuildingSubsystem::clearAll(){
    onLinesCleared.Broadcast();   // Doc B09 guide TR4: traffic on the lines is discarded, never saved (B09 3.9, A93)
    flushIntegrity();
    drainTakedowns(MAX_int32);   // clearing the world: the queued collapse views go now
    TArray<FGuid> litIds;
    lightTimers.GetKeys(litIds);
    for(const FGuid& id : litIds){
        cancelLightTimer(id);   // every timer, whether its piece has a view or not
    }
    lightTimers.Reset();
    lightOfTimer.Reset();
    TArray<FGuid> ids;
    pieceViews.GetKeys(ids);
    for(const FGuid& id : ids){
        removeView(id);
    }
    for(const TPair<FGuid, TWeakObjectPtr<ABlueprintSiteActor>>& site : siteViews){
        if(site.Value.IsValid()){
            site.Value->Destroy();
        }
    }
    for(const TPair<FGuid, TWeakObjectPtr<ABuildingLineActor>>& line : lineViews){
        if(line.Value.IsValid()){
            line.Value->Destroy();
        }
    }
    siteViews.Reset();
    lineViews.Reset();
    pendingLineStarts.Reset();
    pendingCollapses.Reset();
    graph.reset();
    pieceBoxes.Reset();
    index.Reset();
    indexCellsOf.Reset();
    if(UBuildingRegistryCarrierComponent* carrier = getCarrier()){
        carrier->pieces.Reset();
        carrier->sites.Reset();
        carrier->lines.Reset();
        carrier->structures.Reset();
        carrier->nextPlacementNumber = 1;
    }
}

bool UBuildingSubsystem::restoreFromSnapshot(const FS_BuildingWorldSnapshot& snapshot){
    if(!isServer()){
        return false;
    }
    clearAll();
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(carrier == nullptr || catalog == nullptr){
        return false;
    }
    carrier->nextPlacementNumber = snapshot.nextPlacementNumber;
    for(const FS_StructureRefundRecord& structure : snapshot.structures){
        carrier->structures.Add(structure.structureId, structure);
    }

    // 1. Pieces in placement order (S4-F22). The edges come from contact as each is registered.
    TArray<FS_PieceSaveRecord> pieces = snapshot.pieces;
    pieces.Sort([](const FS_PieceSaveRecord& first, const FS_PieceSaveRecord& second){
        return first.placementNumber < second.placementNumber;
    });
    TSet<FName> unknownLogged;
    int32 restored = 0;
    for(const FS_PieceSaveRecord& record : pieces){
        if(getPieceDefinition(record.definitionId) == nullptr){
            if(!unknownLogged.Contains(record.definitionId)){
                unknownLogged.Add(record.definitionId);
                BUILD_LOG(Warning, this, "Restore: unknown piece definition %s skipped (Doc R13 3.11)", *record.definitionId.ToString());
            }
            continue;
        }
        registerPieceRecord(record);
        restored++;
    }
    // 2. One full pass: the one place a global recompute is right (§13). It never collapses (S4-F05).
    graph.fullPass();
    for(const FS_PieceSaveRecord& record : pieces){
        if(const FS_PieceSaveRecord* registered = findPieceRecord(record.pieceId)){
            spawnViewFor(*registered);
            syncIntegrityToActor(record.pieceId);
        }
    }
    // 3. Sites, with their step and filled slots.
    for(const FS_BlueprintSiteRecord& site : snapshot.sites){
        if(catalog->getBlueprint(site.definitionId) == nullptr){
            BUILD_LOG(Warning, this, "Restore: unknown blueprint %s skipped", *site.definitionId.ToString());
            continue;
        }
        carrier->sites.Add(site.siteId, site);
        spawnSiteView(site);
    }
    // 4. Lines whose two ends exist.
    for(const FS_LineRecord& line : snapshot.lines){
        if(findPieceRecord(line.endPieceIdA) == nullptr || findPieceRecord(line.endPieceIdB) == nullptr){
            BUILD_LOG(Warning, this, "Restore: line %s dropped, an end is missing", *line.lineId.ToString());
            continue;
        }
        registerLine(line);
    }
    // 5. Lights (3.7 S4-F25): a fuel that ended while saved loads extinguished and the message is raised once.
    for(const FS_PieceSaveRecord& record : pieces){
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
        if(definition == nullptr || !definition->emitsLight || !definition->requiresFuel || !record.isLit){
            continue;
        }
        if(getFuelRemaining(record.pieceId) <= KINDA_SMALL_NUMBER){
            extinguishLight(record.pieceId, true);
        }else{
            scheduleExtinguish(record.pieceId);
        }
    }
    recomputeTotals();
    restoredOrBuilt = true;
    BUILD_LOG(Log, this, "Building restored: %d pieces, %d sites, %d lines", restored, carrier->sites.Num(), carrier->lines.Num());
    return true;
}

bool UBuildingSubsystem::isReadyForSave() const{
    return restoredOrBuilt;
}

void UBuildingSubsystem::getSavePointSpots(TArray<TPair<FVector, int64>>& outSpots) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    if(carrier == nullptr){
        return;
    }
    for(const TPair<FGuid, FS_PieceSaveRecord>& entry : carrier->pieces){
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(entry.Value.definitionId);
        const UClass* companion = definition != nullptr ? Cast<UClass>(definition->companionActorClass.ToSoftObjectPath().TryLoad()) : nullptr;
        if(companion != nullptr && companion->IsChildOf(ASavePoint::StaticClass())){
            outSpots.Add(TPair<FVector, int64>(entry.Value.transform.GetLocation(), entry.Value.placementNumber));
        }
    }
}
