#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/01Structs/S_ItemTransportFramework.h"
#include "TransportLinkActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

// B09 §4: the loaded view of one line. Building owns the record (TD1); this actor mirrors what is on the line (3.3),
// draws it, and is the Interaction.Rope target (3.11). It never decides anything: UTransportSubsystem does.
UCLASS(Blueprintable)
class THEAWAKEN_API ATransportLinkActor : public ABuildingLineActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    ATransportLinkActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    // Host: the subsystem mirrors the line's traffic here after every change.
    void setTransitState(const TArray<FS_TransportPacket>& newPackets, const FS_TransportRide& newRide);
    const TArray<FS_TransportPacket>& getPackets() const;
    const FS_TransportRide& getRide() const;
    // Any machine: the shape. The host reads the record (with the end piece ids); a client uses the replicated points.
    bool getShape(FS_TransportLineShape& outShape) const;
    // Any machine: the direction of what this machine sees (3.6).
    UFUNCTION(BlueprintPure, Category = "Awaken|Transport") E_LineDirection getVisibleDirection() const;
    // Any machine, TD12: where the pawn's aim meets the line, as a fraction (0 = A, 1 = B).
    float computeBoardingFraction(const APawn* pawn) const;

    // ---- IBPI_Interactable (Doc B18 3.2: all nine are overridden) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // Every machine, after any change of the traffic (Blueprint presentation).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Transport") FD_TransportLineChanged onTransitChanged;

protected:
    UFUNCTION()
    void OnRep_packets(const TArray<FS_TransportPacket>& previousPackets);
    UFUNCTION()
    void OnRep_ride(const FS_TransportRide& previousRide);

    // Ticks only while something is on the line (TD27, §2).
    void refreshTick();
    void updatePacketVisuals(double time);
    void updateRider(double time) const;
    // Client: start / end the RopeRide mode of a rider this machine shows (TD14) and raise the local message (TD20).
    void presentRideStart(const FS_TransportRide& startedRide) const;
    void presentRideEnd(const FS_TransportRide& endedRide, E_RideEndReason reason) const;
    float getTravelYaw(const FS_TransportRide& forRide) const;
    void raiseLocalPacket(const FGameplayTag& channel, const FS_TransportPacket& packet) const;
    void raiseLocalRide(const FGameplayTag& channel, const FS_TransportRide& forRide, E_RideEndReason reason) const;

    UPROPERTY(ReplicatedUsing = OnRep_packets) TArray<FS_TransportPacket> packets;
    UPROPERTY(ReplicatedUsing = OnRep_ride) FS_TransportRide ride;
    // Local on each machine, never replicated: one instance per packet in transit (TD27).
    UPROPERTY(VisibleAnywhere, Category = "Transport") TObjectPtr<UInstancedStaticMeshComponent> packetVisuals;
    UPROPERTY() TObjectPtr<UStaticMesh> fallbackPacketMesh;   // OPT-TRN-002
};
