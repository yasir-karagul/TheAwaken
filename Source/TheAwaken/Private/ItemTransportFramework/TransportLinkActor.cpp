#include "ItemTransportFramework/TransportLinkActor.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"   // FIX-5
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Net/UnrealNetwork.h"

ATransportLinkActor::ATransportLinkActor(){
    // The B01 base does not tick. This one ticks only while something is on the line (refreshTick).
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    packetVisuals = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PacketVisuals"));
    packetVisuals->SetupAttachment(GetRootComponent());
    // The base stretches its root along the line (layoutCable): packets live in world space, untouched by that scale.
    packetVisuals->SetUsingAbsoluteLocation(true);
    packetVisuals->SetUsingAbsoluteRotation(true);
    packetVisuals->SetUsingAbsoluteScale(true);
    packetVisuals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // OPT-TRN-002 (FIX-7): the fallback cube is found once at construction, never with LoadObject inside Tick.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> cubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    fallbackPacketMesh = cubeFinder.Succeeded() ? cubeFinder.Object : nullptr;
}

void ATransportLinkActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATransportLinkActor, packets);
    DOREPLIFETIME(ATransportLinkActor, ride);
}

void ATransportLinkActor::BeginPlay(){
    Super::BeginPlay();
    refreshTick();
}

void ATransportLinkActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // A client whose own character rides this line when the actor goes away (the line was destroyed, or it left
    // relevancy) leaves RopeRide here: the host's ride end may not arrive before the actor is gone. The host ends rides
    // in the subsystem (TR10), never here.
    if(!HasAuthority() && ride.isActive()){
        const ACharacter* character = Cast<ACharacter>(ride.rider);
        if(character != nullptr && character->IsLocallyControlled()){
            presentRideEnd(ride, E_RideEndReason::LineDestroyed);
        }
    }
    Super::EndPlay(EndPlayReason);
}

void ATransportLinkActor::Tick(float DeltaSeconds){
    Super::Tick(DeltaSeconds);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const double time = transport != nullptr ? transport->now() : GetWorld()->GetTimeSeconds();
    updatePacketVisuals(time);
    updateRider(time);
}

// ---------------------------------------------------------------- state

void ATransportLinkActor::setTransitState(const TArray<FS_TransportPacket>& newPackets, const FS_TransportRide& newRide){
    AwakenNet::wakeForWrite(this, true);   // FIX-5 / OPT-TRN-001: lines now sleep; a late start time draws the packet late, so send it now
    packets = newPackets;
    ride = newRide;
    refreshTick();
    onTransitChanged.Broadcast(this);
}

const TArray<FS_TransportPacket>& ATransportLinkActor::getPackets() const{
    return packets;
}

const FS_TransportRide& ATransportLinkActor::getRide() const{
    return ride;
}

bool ATransportLinkActor::getShape(FS_TransportLineShape& outShape) const{
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr){
        return false;
    }
    if(HasAuthority() && transport->describeLine(getLineId(), outShape)){
        return true;
    }
    // A client has no end piece ids (records are host-only, B01 BD1). Every rule a client checks needs only the points.
    return transport->makeShape(getLineId(), getDefinitionId(), getPointA(), getPointB(), FGuid(), FGuid(), outShape);
}

E_LineDirection ATransportLinkActor::getVisibleDirection() const{
    return UTransportSubsystem::directionOf(packets, ride);
}

float ATransportLinkActor::computeBoardingFraction(const APawn* pawn) const{
    if(pawn == nullptr){
        return 0.0f;
    }
    // TD12: the host eye (TEMPORARY, same as Doc B18's checks) along the aim the client already sends with its moves.
    const FVector eye = pawn->GetPawnViewLocation();
    const FVector aim = pawn->GetBaseAimRotation().Vector();
    return FTransportMath::boardingFraction(getPointA(), getPointB(), eye, aim, UTransportSettings::get()->boardRange * 2.0f);
}

void ATransportLinkActor::refreshTick(){
    const bool isBusy = packets.Num() > 0 || ride.isActive();
    SetActorTickEnabled(isBusy);
    if(packets.Num() == 0 && packetVisuals != nullptr && packetVisuals->GetInstanceCount() > 0){
        packetVisuals->ClearInstances();
    }
}

// ---------------------------------------------------------------- drawing (every machine but a dedicated server)

void ATransportLinkActor::updatePacketVisuals(double time){
    if(GetNetMode() == NM_DedicatedServer || packetVisuals == nullptr){
        return;
    }
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const UDA_TransportLinkDefinition* definition = transport != nullptr ? transport->getDefinition(getDefinitionId()) : nullptr;
    if(packetVisuals->GetStaticMesh() == nullptr){
        // The packet mesh is held by the FIX-7 preload, so this returns at once in play; the fallback cube was found at construction.
        UStaticMesh* mesh = definition != nullptr ? definition->packetMesh.LoadSynchronous() : nullptr;
        if(mesh == nullptr){
            mesh = fallbackPacketMesh;
        }
        packetVisuals->SetStaticMesh(mesh);
    }
    if(packetVisuals->GetInstanceCount() != packets.Num()){
        packetVisuals->ClearInstances();
        for(int32 index = 0; index < packets.Num(); index++){
            packetVisuals->AddInstance(FTransform::Identity, true);
        }
    }
    const FVector scale = definition != nullptr ? definition->packetMeshScale : FVector(0.3f);
    const FVector hang(0.0f, 0.0f, UTransportSettings::get()->packetHangDepth);
    const FRotator facing = (getPointB() - getPointA()).Rotation();
    for(int32 index = 0; index < packets.Num(); index++){
        const FS_TransportPacket& packet = packets[index];
        // 3.3: computed from the start time and the duration, never replicated per frame.
        const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
        const FTransform transform(facing, FTransportMath::pointAt(getPointA(), getPointB(), fraction) - hang, scale);
        packetVisuals->UpdateInstanceTransform(index, transform, true, index == packets.Num() - 1, true);
    }
}

void ATransportLinkActor::updateRider(double time) const{
    ACharacter* character = Cast<ACharacter>(ride.rider);
    if(!ride.isActive() || character == nullptr){
        return;
    }
    // TD14: the host and the rider's own machine place the character. Others follow its normal replicated movement.
    if(!HasAuthority() && !character->IsLocallyControlled()){
        return;
    }
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    if(mover == nullptr){
        return;
    }
    const float fraction = FTransportMath::fractionAt(time, ride.startTime, ride.duration, ride.fromFraction, ride.toFraction);
    const FVector location = FTransportMath::pointAt(getPointA(), getPointB(), fraction) - FVector(0.0f, 0.0f, UTransportSettings::get()->riderHangDepth);
    IBPI_RideMovement::Execute_updateRideMovement(mover, character, location, getTravelYaw(ride));
}

float ATransportLinkActor::getTravelYaw(const FS_TransportRide& forRide) const{
    return FTransportMath::travelYaw(getPointA(), getPointB(), forRide.fromFraction, forRide.toFraction, GetActorRotation().Yaw);
}

// ---------------------------------------------------------------- replication notifies (clients)

void ATransportLinkActor::OnRep_packets(const TArray<FS_TransportPacket>& previousPackets){
    // TD20: the host's messages, raised locally from the replicated list (Doc02 19.2). A late joiner hears PacketSent for
    // every packet already on the line, which is what starts the travel sound there.
    for(const FS_TransportPacket& packet : packets){
        const bool isNew = !previousPackets.ContainsByPredicate([&packet](const FS_TransportPacket& old){
            return old.packetId == packet.packetId;
        });
        if(isNew){
            raiseLocalPacket(T_Transport_PacketSent.GetTag(), packet);
        }
    }
    for(const FS_TransportPacket& old : previousPackets){
        const bool isGone = !packets.ContainsByPredicate([&old](const FS_TransportPacket& current){
            return current.packetId == old.packetId;
        });
        if(isGone){
            raiseLocalPacket(T_Transport_PacketArrived.GetTag(), old);
        }
    }
    refreshTick();
    onTransitChanged.Broadcast(this);
}

void ATransportLinkActor::OnRep_ride(const FS_TransportRide& previousRide){
    if(previousRide.isActive() && previousRide.rideId != ride.rideId){
        // The host keeps the reason of the last ended ride even after a new ride starts (TR9.3).
        const E_RideEndReason reason = ride.lastEndedRideId == previousRide.rideId ? ride.lastEndReason : E_RideEndReason::Arrived;
        presentRideEnd(previousRide, reason);
    }
    if(ride.isActive() && ride.rideId != previousRide.rideId){
        presentRideStart(ride);
    }
    refreshTick();
    onTransitChanged.Broadcast(this);
}

void ATransportLinkActor::presentRideStart(const FS_TransportRide& startedRide) const{
    ACharacter* character = Cast<ACharacter>(startedRide.rider);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    if(character != nullptr && mover != nullptr){
        IBPI_RideMovement::Execute_beginRideMovement(mover, character, getTravelYaw(startedRide));
    }
    raiseLocalRide(T_Transport_RideStarted.GetTag(), startedRide, E_RideEndReason::Arrived);
}

void ATransportLinkActor::presentRideEnd(const FS_TransportRide& endedRide, E_RideEndReason reason) const{
    ACharacter* character = Cast<ACharacter>(endedRide.rider);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    FS_TransportLineShape shape;
    if(character != nullptr && mover != nullptr && getShape(shape)){
        const FVector placeAt = transport->getRiderPlacement(shape, endedRide.getDestination(), character, this);
        IBPI_RideMovement::Execute_endRideMovement(mover, character, FTransportMath::rideEndFalls(reason), placeAt);
    }
    raiseLocalRide(T_Transport_RideEnded.GetTag(), endedRide, reason);
}

void ATransportLinkActor::raiseLocalPacket(const FGameplayTag& channel, const FS_TransportPacket& packet) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportPacketMessage message;
    message.lineId = getLineId();
    message.packet = packet;
    const float fraction = channel == T_Transport_PacketSent.GetTag() ? packet.fromFraction : packet.toFraction;
    message.location = FTransportMath::pointAt(getPointA(), getPointB(), fraction);
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

void ATransportLinkActor::raiseLocalRide(const FGameplayTag& channel, const FS_TransportRide& forRide, E_RideEndReason reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportRideMessage message;
    message.lineId = getLineId();
    message.rider = forRide.rider;
    message.startTime = forRide.startTime;
    message.duration = forRide.duration;
    message.reason = reason;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------- IBPI_Interactable (Doc B18 3.2)

FGameplayTag ATransportLinkActor::getInteractionTag_Implementation() const{
    return T_Interaction_Rope;   // approved, A101
}

E_InteractionKind ATransportLinkActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;   // a short press, not a hold (B18, A92)
}

FS_InteractionPrompt ATransportLinkActor::getPrompt_Implementation(AActor* instigator) const{
    // PLACEHOLDER keys: Doc R10 adds the String Table rows. B18 stamps key, isHold, holdProgress and blockedReason.
    FS_InteractionPrompt prompt;
    const UCarryComponent* carry = UCarryComponent::findOn(instigator);
    const bool isCarrying = carry != nullptr && carry->isCarryActive();
    prompt.verbText = isCarrying ? FName(TEXT("Interaction.Rope.Send")) : FName(TEXT("Interaction.Rope.Ride"));
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const UDA_TransportLinkDefinition* definition = transport != nullptr ? transport->getDefinition(getDefinitionId()) : nullptr;
    const bool isSlider = definition != nullptr && definition->presentation == E_TransportPresentation::Slider;
    prompt.objectName = isSlider ? FName(TEXT("Transport.Line.Slider")) : FName(TEXT("Transport.Line.Rope"));
    return prompt;
}

E_InteractionLockPolicy ATransportLinkActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // the one-rider rule is Transport's own check (127d), not a B18 lock
}

bool ATransportLinkActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ATransportLinkActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ATransportLinkActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}

bool ATransportLinkActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only (B18 3.2). The client calls it for the prompt with what it can see; the host calls it again with everything.
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    failReason = transport != nullptr ? transport->checkRopePress(this, Cast<APawn>(instigator)) : T_Interaction_FailReason_NotAllowedInState.GetTag();
    return !failReason.IsValid();
}

void ATransportLinkActor::interact_Implementation(AActor* instigator){
    // Host only (B18). B18's check 6 already ran canInteract; this is the safety net for a change in the same frame.
    APawn* pawn = Cast<APawn>(instigator);
    UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr || pawn == nullptr){
        return;
    }
    const FS_TransportResult result = transport->handleRopePress(this, pawn);
    if(!result.succeeded()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->clientInteractRefused(this, result.failReason);   // the requester's one-line reason (B17 3.8)
        }
    }
}
