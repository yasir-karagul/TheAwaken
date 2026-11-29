#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

// ---------------------------------------------------------------- checks

FGameplayTag UTransportSubsystem::checkRide(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* rider, float fraction, const FS_TransportCheckOptions& options) const{
    const UTransportSettings* settings = UTransportSettings::get();
    // 0. A character, not already riding, empty hands (3.11, A92).
    if(Cast<ACharacter>(rider) == nullptr || isRiding(rider)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UCarryComponent* carry = UCarryComponent::findOn(rider);
    if(carry != nullptr && carry->isCarryActive()){
        return T_Interaction_FailReason_HandsFull;
    }
    // 1. Not Downed, Restrained, in a scene or talking (3.11; Dialogue.State.Active, Doc R11); within reach (S4-F31).
    const UAbilitySystemComponent* abilitySystem = findAbilitySystem(rider);
    if(abilitySystem != nullptr && (abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated) || abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active))){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(rider, FTransportMath::pointAt(shape.pointA, shape.pointB, fraction), settings->boardRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 2. One rider at a time (127d); the refusal "someone is already on it" (A99, TD10).
    if(rideOnLine.isActive()){
        return T_Interaction_FailReason_InUse;
    }
    // 3. Where the ride goes (3.11): the lower end of a one-way line from anywhere (A97); the closer end of a two-way one (A109).
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, settings->endZoneLength);
    if(FMath::Abs(FTransportMath::endFraction(destination) - fraction) * shape.length < settings->minTravelDistance){
        return T_Interaction_FailReason_NotAllowedInState;   // TD13: already at the end the ride would go to
    }
    // 4. A rider counts for the lock like a packet; the line is never turned around for a rider (S4-F14).
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;
    }
    return FGameplayTag();
}

FGameplayTag UTransportSubsystem::checkRopePress(const ATransportLinkActor* line, const APawn* pawn) const{
    FS_TransportLineShape shape;
    if(line == nullptr || pawn == nullptr || !line->getShape(shape)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const float fraction = line->computeBoardingFraction(pawn);
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(line->getLineId(), line, onLine, rideOnLine);
    const FS_TransportCheckOptions options;
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return checkSendCarried(shape, onLine, rideOnLine, pawn, fraction, options);   // A92: carrying sends instead of riding
    }
    return checkRide(shape, onLine, rideOnLine, pawn, fraction, options);
}

FS_TransportResult UTransportSubsystem::handleRopePress(ATransportLinkActor* line, APawn* pawn){
    if(!isServer() || line == nullptr || pawn == nullptr){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    const FVector boardingPoint = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return requestSendCarried(line->getLineId(), pawn, boardingPoint);
    }
    return requestRide(line->getLineId(), pawn, boardingPoint);
}

// ---------------------------------------------------------------- start and end

FS_TransportResult UTransportSubsystem::requestRide(const FGuid& lineId, APawn* rider, const FVector& boardingPoint, const FS_TransportCheckOptions& options){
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
    const FGameplayTag reason = checkRide(shape, onLine, rideOnLine, rider, fraction, options);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Ride on %s by %s refused: %s", *lineId.ToString(), *GetNameSafe(rider), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, UTransportSettings::get()->endZoneLength);
    FS_TransportRide started;
    started.rider = rider;
    started.rideId = FGuid::NewGuid();
    started.startTime = now();
    started.fromFraction = fraction;
    started.toFraction = FTransportMath::endFraction(destination);
    started.duration = FTransportMath::travelDuration(shape.fullDuration, started.fromFraction, started.toFraction);   // A100

    // TD16: the ride listeners, once per world (the bare automation world has no message router at Initialize).
    ensureRideListeners();
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    // Keep why the previous ride ended, for a client that gets the end and this start in one update (TR6). The actor
    // keeps it even when the idle runtime was already pruned.
    const ATransportLinkActor* lineActor = findLineActor(lineId);
    const FS_TransportRide& previous = lineActor != nullptr ? lineActor->getRide() : runtime.ride;
    started.lastEndedRideId = previous.lastEndedRideId;
    started.lastEndReason = previous.lastEndReason;
    runtime.ride = started;
    riderLines.Add(rider, lineId);
    watchRider(runtime, rider);   // registering a watch fires nothing
    afterChange(runtime, shape);
    // From here on `runtime` is not used: the tag and the mover may run callbacks that change the runtime map.
    setRidingTag(rider, true);
    // The host's copy of the character enters RopeRide now; every client does it from the replicated ride (TR6).
    if(UObject* mover = getRideMovement()){
        const float yaw = FTransportMath::travelYaw(shape.pointA, shape.pointB, started.fromFraction, started.toFraction, rider->GetActorRotation().Yaw);
        IBPI_RideMovement::Execute_beginRideMovement(mover, Cast<ACharacter>(rider), yaw);
    }
    TRANSPORT_LOG(Log, this, "%s rides %s to end %s from %.0f%% (%.1f s)", *GetNameSafe(rider), *lineId.ToString(), *UEnum::GetValueAsString(destination), fraction * 100.0f, started.duration);
    broadcastRide(T_Transport_RideStarted, lineId, started, E_RideEndReason::Arrived);
    FS_TransportResult result;
    result.id = started.rideId;
    return result;
}

void UTransportSubsystem::endRide(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, E_RideEndReason reason){
    if(!runtime.ride.isActive()){
        return;
    }
    const FS_TransportRide ended = runtime.ride;
    APawn* pawn = ended.rider;
    unwatchRider(runtime, pawn);   // removing a watch fires nothing
    riderLines.Remove(pawn);
    runtime.ride = FS_TransportRide();
    runtime.ride.lastEndedRideId = ended.rideId;   // a client raises Transport.RideEnded with this reason (TR6)
    runtime.ride.lastEndReason = reason;
    afterChange(runtime, shape);
    // From here on `runtime` is not used: the tag, the mover and the message may run callbacks that change the runtime map.
    setRidingTag(pawn, false);
    if(ACharacter* character = Cast<ACharacter>(pawn)){
        if(UObject* mover = getRideMovement()){
            // 3.8, 127e: Arrived and Disconnected stand at the landing spot of the end the ride headed to; the rest fall (TD15).
            const FVector placeAt = getRiderPlacement(shape, ended.getDestination(), character, findLineActor(shape.lineId));
            IBPI_RideMovement::Execute_endRideMovement(mover, character, FTransportMath::rideEndFalls(reason), placeAt);
        }
    }
    TRANSPORT_LOG(Log, this, "Ride of %s on %s ended: %s", *GetNameSafe(pawn), *shape.lineId.ToString(), *UEnum::GetValueAsString(reason));
    broadcastRide(T_Transport_RideEnded, shape.lineId, ended, reason);
}

void UTransportSubsystem::endRideOf(const APawn* pawn, E_RideEndReason reason){
    if(pawn == nullptr){
        return;
    }
    const TWeakObjectPtr<APawn> key(const_cast<APawn*>(pawn));
    const FGuid* found = riderLines.Find(key);
    if(found == nullptr){
        return;
    }
    const FGuid lineId = *found;
    FS_TransportLineRuntime* runtime = runtimes.Find(lineId);
    FS_TransportLineShape shape;
    if(runtime == nullptr || !describeLine(lineId, shape)){
        riderLines.Remove(key);   // stale: the line is gone (TR10 already ended the ride)
        return;
    }
    endRide(*runtime, shape, reason);
    pruneIdle();
}

FS_TransportResult UTransportSubsystem::releaseRide(APawn* rider){
    if(!isServer() || !isRiding(rider)){
        return FS_TransportResult::refusal(T_Interaction_FailReason_NotAllowedInState);
    }
    endRideOf(rider, E_RideEndReason::Jumped);   // 127b: falls from that point (R03 3.8)
    return FS_TransportResult();
}

void UTransportSubsystem::handlePlayerLeft(APlayerState* player){
    // 127e: the host places the rider at the end the ride heads to (B20 3.8), while the pawn still exists.
    endRideOf(player != nullptr ? player->GetPawn() : nullptr, E_RideEndReason::Disconnected);
}

bool UTransportSubsystem::getSavePositionFor(const APawn* pawn, FVector& outLocation) const{
    if(pawn == nullptr){
        return false;
    }
    const FGuid* lineId = riderLines.Find(TWeakObjectPtr<APawn>(const_cast<APawn*>(pawn)));
    const FS_TransportLineRuntime* runtime = lineId != nullptr ? findRuntime(*lineId) : nullptr;
    FS_TransportLineShape shape;
    if(runtime == nullptr || !runtime->ride.isActive() || !describeLine(*lineId, shape)){
        return false;
    }
    // S4-F11: the end the ride heads to, the same place the disconnect rule uses. The ride itself continues.
    outLocation = getRiderPlacement(shape, runtime->ride.getDestination(), Cast<ACharacter>(pawn), findLineActor(*lineId));
    return true;
}

// ---------------------------------------------------------------- the watches (TD16)

void UTransportSubsystem::watchRider(FS_TransportLineRuntime& runtime, APawn* rider){
    if(rider == nullptr){
        return;
    }
    if(UAbilitySystemComponent* abilitySystem = findAbilitySystem(rider)){
        runtime.riderAbilitySystem = abilitySystem;
        runtime.incapacitatedHandle = abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &UTransportSubsystem::onRiderIncapacitatedChanged, TWeakObjectPtr<APawn>(rider));
    }
    rider->OnDestroyed.AddUniqueDynamic(this, &UTransportSubsystem::onRiderDestroyed);
}

void UTransportSubsystem::unwatchRider(FS_TransportLineRuntime& runtime, APawn* rider){
    if(UAbilitySystemComponent* abilitySystem = runtime.riderAbilitySystem.Get()){
        abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved).Remove(runtime.incapacitatedHandle);
    }
    runtime.incapacitatedHandle.Reset();
    runtime.riderAbilitySystem.Reset();
    if(rider != nullptr){
        rider->OnDestroyed.RemoveDynamic(this, &UTransportSubsystem::onRiderDestroyed);
    }
}

void UTransportSubsystem::setRidingTag(APawn* pawn, bool isRidingNow) const{
    if(UAbilitySystemComponent* abilitySystem = findAbilitySystem(pawn)){
        // 5.8 has no AddReplicatedLooseGameplayTag: one call sets the host's count AND replicates the tag (as B07 does).
        abilitySystem->SetLooseGameplayTagCount(T_Transport_State_Riding, isRidingNow ? 1 : 0, EGameplayTagReplicationState::TagOnly);
    }
}

void UTransportSubsystem::onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damageEvent){
    APawn* victim = Cast<APawn>(damageEvent.victim);
    if(!isServer() || victim == nullptr || !riderLines.Contains(victim)){
        return;
    }
    // A94 (question 128): only attack damage, Melee or Projectile. A107 (S5-F33): only when it was really applied.
    const bool isAttack = damageEvent.damageTypeTag.MatchesTagExact(T_DamageType_Melee) || damageEvent.damageTypeTag.MatchesTagExact(T_DamageType_Projectile);
    // A block only reduces damage in R03 (3.7 step 3): a partly blocked hit that still does damage ends the ride; a full block (0) does not.
    if(!isAttack || damageEvent.amount <= 0.0f){
        return;
    }
    // S4-F10: a hit that empties health ends the ride as HealthZero. Combat.HPDepleted comes after this message (R03 step 9).
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(victim);
    const bool isLethal = vitals != nullptr && vitals->getCurrentHP() <= 0.0f;
    endRideOf(victim, isLethal ? E_RideEndReason::HealthZero : E_RideEndReason::Damaged);
}

void UTransportSubsystem::onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message){
    if(isServer()){
        endRideOf(Cast<APawn>(message.victim), E_RideEndReason::HealthZero);   // any source (S4-F10)
    }
}

void UTransportSubsystem::onRiderIncapacitatedChanged(const FGameplayTag tag, int32 newCount, TWeakObjectPtr<APawn> rider){
    if(newCount > 0){
        endRideOf(rider.Get(), E_RideEndReason::HealthZero);   // Downed (B02), Restrained: the ride ends first, then B02 runs
    }
}

void UTransportSubsystem::onRiderDestroyed(AActor* destroyedActor){
    endRideOf(Cast<APawn>(destroyedActor), E_RideEndReason::Disconnected);
}
