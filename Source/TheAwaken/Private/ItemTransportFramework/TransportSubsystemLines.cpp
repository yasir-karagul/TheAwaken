#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "GameFramework/Character.h"

void UTransportSubsystem::discardRuntime(const FGuid& lineId){
    FS_TransportLineRuntime* runtime = runtimes.Find(lineId);
    if(runtime == nullptr){
        return;
    }
    FS_TransportLineShape shape;
    if(describeLine(lineId, shape)){
        // The record is still readable (onLinesCleared runs before B01 resets it): the rider falls the normal way.
        if(runtime->ride.isActive()){
            endRide(*runtime, shape, E_RideEndReason::LineDestroyed);
            runtime = runtimes.Find(lineId);   // a RideEnded listener may have changed the map
        }
        if(runtime != nullptr){
            runtime->packets.Reset();   // 3.9: items in transit are lost on a load, never dropped
            runtime->cargo.Reset();
            updateUses(*runtime, shape);
        }
        runtimes.Remove(lineId);
        return;
    }
    // No record any more: release the rider where it is; the end pieces are gone with the record.
    APawn* pawn = runtime->ride.isActive() ? runtime->ride.rider.Get() : nullptr;
    unwatchRider(*runtime, pawn);
    riderLines.Remove(pawn);
    runtimes.Remove(lineId);   // `runtime` is not used after this line
    if(pawn != nullptr){
        setRidingTag(pawn, false);
        ACharacter* character = Cast<ACharacter>(pawn);
        UObject* mover = getRideMovement();
        if(character != nullptr && mover != nullptr){
            IBPI_RideMovement::Execute_endRideMovement(mover, character, true, character->GetActorLocation());
        }
    }
}

void UTransportSubsystem::onLinesCleared(){
    TArray<FGuid> lineIds;
    runtimes.GetKeys(lineIds);
    for(const FGuid& lineId : lineIds){
        discardRuntime(lineId);
    }
    riderLines.Reset();
    scheduleNext();   // nothing left: the timer is cleared
    TRANSPORT_LOG(Log, this, "Building cleared its lines for a load: the traffic of %d line(s) was discarded (3.9, A93)", lineIds.Num());
}

void UTransportSubsystem::onLineRemoved(const FS_LineRecord& record, E_LineRemovalCause cause){
    FS_TransportLineRuntime* runtime = runtimes.Find(record.lineId);
    if(runtime == nullptr){
        return;   // nothing was on it
    }
    FS_TransportLineShape shape;
    if(!makeShape(record.lineId, record.definitionId, record.pointA, record.pointB, record.endPieceIdA, record.endPieceIdB, shape)){
        // An unknown definition: the points and the ends are all this needs.
        shape.lineId = record.lineId;
        shape.pointA = record.pointA;
        shape.pointB = record.pointB;
        shape.endPieceIdA = record.endPieceIdA;
        shape.endPieceIdB = record.endPieceIdB;
        shape.length = FVector::Dist(record.pointA, record.pointB);
    }
    // 3.5 / 3.11: the rider falls from where they are.
    if(runtime->ride.isActive()){
        endRide(*runtime, shape, E_RideEndReason::LineDestroyed);
        runtime = runtimes.Find(record.lineId);   // a RideEnded listener may have changed the map
    }
    // 3.10 (ST-06): every packet drops as loose items at its break point: where it was on the line at this moment.
    if(runtime != nullptr){
        const double time = now();
        const TArray<FS_TransportPacket> dropped = runtime->packets;
        const TMap<FGuid, TArray<FS_InventoryEntry>> cargo = runtime->cargo;
        runtime->packets.Reset();
        runtime->cargo.Reset();
        updateUses(*runtime, shape);   // B01 removes lines before their end piece, so the use is still removable
        for(const FS_TransportPacket& packet : dropped){
            const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
            const FVector breakPoint = FTransportMath::pointAt(record.pointA, record.pointB, fraction) - FVector(0.0f, 0.0f, UTransportSettings::get()->packetHangDepth);
            if(const TArray<FS_InventoryEntry>* entries = cargo.Find(packet.packetId)){
                for(const FS_InventoryEntry& entry : *entries){
                    spawnLoose(entry, breakPoint);   // loose: never saved, Doc02 19.7 lifetime (3.10)
                }
            }
            broadcastPacket(T_Transport_PacketArrived, packet, E_PacketEndReason::DroppedAtBreak, breakPoint);
        }
    }
    runtimes.Remove(record.lineId);
    scheduleNext();
    TRANSPORT_LOG(Log, this, "Line %s removed (%s): its traffic was dropped", *record.lineId.ToString(), *UEnum::GetValueAsString(cause));
}

int32 UTransportSubsystem::destroyLinesTouchingBox(const FBox& box){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UBuildingRegistryCarrierComponent* carrier = building != nullptr ? building->getCarrier() : nullptr;
    if(!isServer() || carrier == nullptr || !box.IsValid){
        return 0;
    }
    // A104 (B09-03): the straight line between the ends, as thick as Building's placement sweep; the sag is visual only.
    const float radius = UBuildingSettings::get()->lineSweepRadius;
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_LineRecord>& line : carrier->lines){
        if(FTransportMath::segmentTouchesBox(line.Value.pointA, line.Value.pointB, radius, box)){
            doomed.Add(line.Key);
        }
    }
    for(const FGuid& lineId : doomed){
        building->removeLine(lineId, E_LineRemovalCause::TreeRegrowth);   // 3.5: only the rope; both end structures stay
    }
    return doomed.Num();
}
