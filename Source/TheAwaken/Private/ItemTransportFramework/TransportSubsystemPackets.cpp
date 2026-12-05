#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

FGameplayTag UTransportSubsystem::checkSendPacket(const FS_TransportLineShape& shape, const APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options, FS_TransportSendPlan& outPlan) const{
    outPlan = FS_TransportSendPlan();
    // 0. The player (Doc02 19.6): able to act and near the start end.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(sender != nullptr ? sender->GetPawn() : nullptr, shape.pointOf(fromEnd), UTransportSettings::get()->sendRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 1. Storage at the start (3.2 A103: a line with no storage at its start sends only what a player carries).
    const UInventoryData* start = findEndStorage(shape, fromEnd);
    if(start == nullptr){
        return T_Inventory_FailReason_NotFound;
    }
    // 2. Direction (3.6).
    const E_LineEnd destination = FTransportMath::otherEnd(fromEnd);
    if(!FTransportMath::canLeaveFrom(fromEnd, shape.bothWays, shape.lowerEnd)){
        return T_Transport_FailReason_WrongWay;
    }
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(shape.lineId, nullptr, onLine, rideOnLine);
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;   // TD10: the busy-line reason (A99), S4-F14
    }
    // 3. The caps (3.10, TD6).
    const FGameplayTag cap = checkCap(shape, onLine.Num());
    if(cap.IsValid()){
        return cap;
    }
    // 4. What goes: up to capacity (TD5), and only what fits at a storage far end now (TD7).
    const UInventoryData* target = findEndStorage(shape, destination);
    int32 left = shape.definition->capacity;
    bool hadAnything = false;
    TMap<FName, int32> planned;
    for(const FS_InventoryEntry& entry : start->getEntries()){
        if(left <= 0){
            break;
        }
        const int32 available = entry.totalQuantity - entry.reservedQuantity;   // units staged for a craft stay (R01 3.6)
        if(available <= 0){
            continue;
        }
        hadAnything = true;
        int32 take = FMath::Min(available, left);
        if(target != nullptr){
            const int32 alreadyGoing = planned.FindRef(entry.itemId) + countInTransitTo(shape.lineId, destination, entry.itemId);
            FS_ItemStack probe;
            probe.itemId = entry.itemId;
            probe.quantity = alreadyGoing + take;
            take = FMath::Clamp(target->canFit(probe) - alreadyGoing, 0, take);
        }
        if(take <= 0){
            continue;
        }
        FS_InventoryEntry piece = entry;
        piece.totalQuantity = take;
        piece.reservedQuantity = 0;
        outPlan.take.Add(piece);
        outPlan.units += take;
        planned.FindOrAdd(entry.itemId) += take;
        left -= take;
    }
    if(outPlan.take.Num() == 0){
        return hadAnything ? T_Transport_FailReason_DestinationFull : T_Inventory_FailReason_NotFound;
    }
    return FGameplayTag();
}

FS_TransportResult UTransportSubsystem::requestSendPacket(const FGuid& lineId, APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options){
    if(!isServer()){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_TransportSendPlan plan;
    const FGameplayTag reason = checkSendPacket(shape, sender, fromEnd, options, plan);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Send on %s from %s refused: %s", *lineId.ToString(), *UEnum::GetValueAsString(fromEnd), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    // Apply last (Doc02 §6). Every unit taken out of the start storage goes into the packet, nothing in between.
    UInventoryData* start = findEndStorage(shape, fromEnd);
    TArray<FS_InventoryEntry> cargo;
    int32 units = 0;
    for(const FS_InventoryEntry& piece : plan.take){
        const FS_InventoryResult removed = piece.instanceId.IsValid() ? start->removeInstance(piece.instanceId) : start->removeStack(piece.itemId, piece.totalQuantity);
        if(!removed.succeeded()){
            TRANSPORT_LOG(Warning, this, "Could not take %s x%d from the start storage (%s): it stays there", *piece.itemId.ToString(), piece.totalQuantity, *removed.failReason.ToString());
            continue;
        }
        cargo.Add(piece);
        units += piece.totalQuantity;
    }
    if(cargo.Num() == 0){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    const float fromFraction = FTransportMath::endFraction(fromEnd);
    const float toFraction = FTransportMath::endFraction(FTransportMath::otherEnd(fromEnd));
    const FS_TransportPacket packet = beginPacket(runtime, shape, cargo, fromFraction, toFraction, sender != nullptr ? sender->GetPawn() : nullptr);
    FS_TransportResult result;
    result.id = packet.packetId;
    result.quantity = units;
    return result;
}

FS_TransportPacket UTransportSubsystem::beginPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const TArray<FS_InventoryEntry>& cargo, float fromFraction, float toFraction, const AActor* instigator){
    FS_TransportPacket packet;
    packet.packetId = FGuid::NewGuid();
    packet.lineId = shape.lineId;
    packet.itemStack.itemId = cargo.Num() > 0 ? cargo[0].itemId : NAME_None;
    packet.itemStack.quantity = 0;
    for(const FS_InventoryEntry& entry : cargo){
        packet.itemStack.quantity += entry.totalQuantity;
    }
    packet.startTime = now();
    packet.duration = FTransportMath::travelDuration(shape.fullDuration, fromFraction, toFraction);   // A100: the share that is left
    packet.fromFraction = fromFraction;
    packet.toFraction = toFraction;
    runtime.packets.Add(packet);
    runtime.cargo.Add(packet.packetId, cargo);
    afterChange(runtime, shape);

    const FVector from = FTransportMath::pointAt(shape.pointA, shape.pointB, fromFraction);
    TRANSPORT_LOG(Log, this, "Packet %s on %s: %s x%d, %.1f s", *packet.packetId.ToString(), *shape.lineId.ToString(), *packet.itemStack.itemId.ToString(), packet.itemStack.quantity, packet.duration);
    broadcastPacket(T_Transport_PacketSent, packet, E_PacketEndReason::Arrived, from);
    raiseCosmetic(T_Cosmetic_Event_Building_PacketSent, from, instigator);   // A89 (Doc B21 A.4)
    return packet;
}

void UTransportSubsystem::deliverPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const FGuid& packetId){
    const int32 index = runtime.packets.IndexOfByPredicate([&packetId](const FS_TransportPacket& packet){
        return packet.packetId == packetId;
    });
    if(index == INDEX_NONE){
        return;
    }
    const FS_TransportPacket packet = runtime.packets[index];
    const FGuid lineId = runtime.lineId;
    TArray<FS_InventoryEntry> cargo;
    runtime.cargo.RemoveAndCopyValue(packetId, cargo);
    runtime.packets.RemoveAt(index);
    // From here on `runtime` is not used: adding to an inventory and spawning a loose item run listeners that may start
    // a send on another line and reallocate the runtime map. It is looked up again below.

    // 3.10: the far end's contents come from its container record, so this works while that area is unloaded.
    const E_LineEnd destination = packet.getDestination();
    UInventoryData* target = findEndStorage(shape, destination);
    const FVector landing = getLandingSpot(shape, destination, findLineActor(shape.lineId));
    bool anyLoose = false;
    for(const FS_InventoryEntry& entry : cargo){
        int32 stored = 0;
        if(target != nullptr){
            if(entry.instanceId.IsValid()){
                stored = target->addInstance(entry).succeeded() ? entry.totalQuantity : 0;
            }else{
                const FS_InventoryResult added = target->addStack(entry.itemId, entry.totalQuantity, entry.spoilAtTime);
                stored = added.succeeded() ? added.quantity : 0;
            }
        }
        if(stored < entry.totalQuantity){
            // 3.8: no storage at that end; or 3.10 (ST-06): the storage filled up while the packet travelled.
            FS_InventoryEntry rest = entry;
            rest.totalQuantity = entry.totalQuantity - stored;
            spawnLoose(rest, landing);
            anyLoose = true;
        }
    }
    if(FS_TransportLineRuntime* again = runtimes.Find(lineId)){
        afterChange(*again, shape);
    }
    TRANSPORT_LOG(Log, this, "Packet %s arrived at end %s%s", *packetId.ToString(), *UEnum::GetValueAsString(destination), anyLoose ? TEXT(" (some or all loose at the landing spot)") : TEXT(""));
    broadcastPacket(T_Transport_PacketArrived, packet, anyLoose ? E_PacketEndReason::LandedLoose : E_PacketEndReason::Arrived, anyLoose ? landing : shape.pointOf(destination));
}

FGameplayTag UTransportSubsystem::checkSendCarried(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* sender, float fraction, const FS_TransportCheckOptions& options) const{
    // 0. Only what is in the hands; the bag never counts (3.2 S4-F13, 3.11).
    const UCarryComponent* carry = UCarryComponent::findOn(sender);
    if(carry == nullptr || !carry->isCarryActive()){
        return T_Inventory_FailReason_NotFound;
    }
    const UTransportSettings* settings = UTransportSettings::get();
    // 1. The player (Doc02 19.6).
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(sender, FTransportMath::pointAt(shape.pointA, shape.pointB, fraction), settings->boardRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 2. The active slot only (S4-F32), and never a carried corpse (XQ-S4-03, Doc B08 3.2).
    const int32 slot = carry->getActiveSlotIndex();
    if(slot == INDEX_NONE || carry->isActorCarry(slot)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    // 3. Where it goes (3.11, A98 143b): the lower end of a one-way line; the closer end of a two-way line (TD13).
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, settings->endZoneLength);
    const float remaining = FMath::Abs(FTransportMath::endFraction(destination) - fraction) * shape.length;
    if(remaining < settings->minTravelDistance){
        // One-way: the player stands at the lower end and the item would have to go up (3.6 PROPOSED wrong-way message).
        return shape.bothWays ? T_Interaction_FailReason_NotAllowedInState : T_Transport_FailReason_WrongWay;
    }
    // 4. One direction at a time on a two-way line (S4-F14).
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;
    }
    // 5. Caps.
    const FGameplayTag cap = checkCap(shape, onLine.Num());
    if(cap.IsValid()){
        return cap;
    }
    // 6. A storage far end that cannot take it refuses up front: the item stays in the hands (3.11, 3.8). Host only.
    if(isServer()){
        const FName itemId = carry->getCarrySlots()[slot].itemId;
        if(const UInventoryData* target = findEndStorage(shape, destination)){
            const int32 alreadyGoing = countInTransitTo(shape.lineId, destination, itemId);
            FS_ItemStack probe;
            probe.itemId = itemId;
            probe.quantity = alreadyGoing + 1;
            if(target->canFit(probe) - alreadyGoing < 1){
                return T_Transport_FailReason_DestinationFull;
            }
        }
    }
    return FGameplayTag();
}

FS_TransportResult UTransportSubsystem::requestSendCarried(const FGuid& lineId, APawn* sender, const FVector& boardingPoint, const FS_TransportCheckOptions& options){
    if(!isServer()){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    const float fraction = FTransportMath::projectFraction(shape.pointA, shape.pointB, boardingPoint);
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(lineId, nullptr, onLine, rideOnLine);
    const FGameplayTag reason = checkSendCarried(shape, onLine, rideOnLine, sender, fraction, options);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Send carried on %s by %s refused: %s", *lineId.ToString(), *GetNameSafe(sender), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    UCarryComponent* carry = UCarryComponent::findOn(sender);
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, UTransportSettings::get()->endZoneLength);
    // B07 C6: Sent hands the entry to the caller. From here Transport owns it, and it is never lost.
    const FS_CarryEndResult ended = carry->endCarry(carry->getActiveSlotIndex(), E_EndCarryReason::Sent);
    if(ended.failReason.IsValid() || ended.entry.itemId.IsNone()){
        return FS_TransportResult::refusal(ended.failReason.IsValid() ? ended.failReason : T_Inventory_FailReason_NotFound);
    }
    // No second fit check: a carried thing is always one unit (B07 C4: "no slot ever holds a quantity"), so step 6 of
    // checkSendCarried was already the whole check, and the carry is ended only once the send is certain.
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    const FS_TransportPacket packet = beginPacket(runtime, shape, TArray<FS_InventoryEntry>{ended.entry}, fraction, FTransportMath::endFraction(destination), sender);
    FS_TransportResult result;
    result.id = packet.packetId;
    result.quantity = ended.entry.totalQuantity;
    return result;
}
