#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/01Structs/S_ItemTransportFramework.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "TransportSubsystem.generated.h"

class ACharacter;
class APawn;
class APlayerState;
class ATransportLinkActor;
class UAbilitySystemComponent;
class UDA_TransportLinkDefinition;
class UInventoryData;
struct FS_DamageEvent;
struct FS_HPDepletedMessage;

// One line that has something on it. Host only: never replicated (the line actor mirrors it, 3.3), never saved (3.9).
struct FS_TransportLineRuntime{
    FGuid lineId;
    TArray<FS_TransportPacket> packets;
    // TD4: the real items of each packet, by packetId.
    TMap<FGuid, TArray<FS_InventoryEntry>> cargo;
    FS_TransportRide ride;
    // TD19: the actor registered as the user of the two end pieces while the line is busy.
    TWeakObjectPtr<AActor> useUser;
    bool usesRegistered = false;
    // TD16: the rider's Player.State.Incapacitated watch (Section 9).
    TWeakObjectPtr<UAbilitySystemComponent> riderAbilitySystem;
    FDelegateHandle incapacitatedHandle;

    bool isBusy() const{
        return packets.Num() > 0 || ride.isActive();
    }
};

// B09 §2: the transport subsystem. The logic of every line lives here; Building keeps the line records (TD1).
UCLASS()
class THEAWAKEN_API UTransportSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UTransportSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ---- definitions (TD2). Loaded on every machine. ----
    const UDA_TransportLinkDefinition* getDefinition(FName lineDefinitionId) const;
    void registerDefinition(UDA_TransportLinkDefinition* definition);
    void resetDefinitionsForTest();
    // Awaken.Transport.Validate (TR13): every definition against its B01 piece, and every B01 line piece has one.
    void validateDefinitions(TArray<FString>& outErrors) const;

    // ---- the shape of a line ----
    // Any machine: from the points and the definition id. False for an unknown definition.
    bool makeShape(const FGuid& lineId, FName definitionId, const FVector& pointA, const FVector& pointB, const FGuid& endPieceIdA, const FGuid& endPieceIdB, FS_TransportLineShape& outShape) const;
    // Host: from the B01 line record. False when the line does not exist (any more).
    bool describeLine(const FGuid& lineId, FS_TransportLineShape& outShape) const;

    // ---- §4 queries ----
    // Host. A client reads the line actor (getPackets / getRide) instead.
    FS_TransportLinkState getLinkState(const FGuid& lineId) const;
    // 3.6: derived from what is on the line, never stored (A103).
    static E_LineDirection directionOf(const TArray<FS_TransportPacket>& packets, const FS_TransportRide& ride);
    // Host: the rider map. Client: the replicated Transport.State.Riding tag.
    bool isRiding(const APawn* pawn) const;
    int32 getPacketsInTransitTotal() const;
    // Host, TD8: the storage of that end, or null when the end has none.
    UInventoryData* findEndStorage(const FS_TransportLineShape& shape, E_LineEnd end) const;
    // Any machine, TD9. ignoreActor: the line actor itself.
    FVector getLandingSpot(const FS_TransportLineShape& shape, E_LineEnd end, const AActor* ignoreActor = nullptr) const;
    // Any machine: where a rider stands after being released at that end (the landing spot plus the capsule).
    FVector getRiderPlacement(const FS_TransportLineShape& shape, E_LineEnd end, const ACharacter* rider, const AActor* ignoreActor = nullptr) const;

    // ---- the clock (TD3) ----
    double now() const;
    // Tests: >= 0 freezes the clock there and stops the timer (the test calls processDue). < 0 = the real clock again.
    void setTestNow(double newTestNow);
    // Runs every arrival and every ride end that is due now. The timer calls it.
    void processDue();
    // Dev command and tests: everything on every line arrives now.
    void devFinishAll();

    // ---- seams and views ----
    // The IBPI_RideMovement implementation (TD14), from R01's seam registry. Null only before Section 9 is built.
    UObject* getRideMovement() const;
    // Host: the loaded line actor, or null.
    ATransportLinkActor* findLineActor(const FGuid& lineId) const;

    // ---- Section 7: a packet from storage (3.2, TD25). Host. ----
    FS_TransportResult requestSendPacket(const FGuid& lineId, APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());

    // ---- Section 8: a carried item (3.11). Host. boardingPoint: where the sender's aim meets the line (TD12). ----
    FS_TransportResult requestSendCarried(const FGuid& lineId, APawn* sender, const FVector& boardingPoint, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());

    // ---- Section 9: riding (3.11). Host. ----
    // boardingPoint: where the rider's aim meets the line (TD12).
    FS_TransportResult requestRide(const FGuid& lineId, APawn* rider, const FVector& boardingPoint, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());
    // 127b: jump. Refused NotAllowedInState (and nothing shown) when the pawn is not riding.
    FS_TransportResult releaseRide(APawn* rider);
    // Doc B20 3.8 / 127e: the leaving player's ride ends with Disconnected, at the end it heads to.
    void handlePlayerLeft(APlayerState* player);
    // TD22 (S4-F11, Doc R13 3.3): where a rider's character is written in a save. False when the pawn is not riding.
    bool getSavePositionFor(const APawn* pawn, FVector& outLocation) const;
    // The Interaction.Rope press (3.11, A92): a carrying player sends the carried item, anyone else rides.
    FS_TransportResult handleRopePress(ATransportLinkActor* line, APawn* pawn);
    // The same decision, read-only, for canInteract on every machine. A client checks only what it can see.
    FGameplayTag checkRopePress(const ATransportLinkActor* line, const APawn* pawn) const;

    // ---- Section 10 (TD18). Host. Doc B08 calls it when a tree regrows; only the touching lines go, never their ends. ----
    int32 destroyLinesTouchingBox(const FBox& box);

protected:
    bool isServer() const;
    void loadAllDefinitions();
    FS_TransportLineRuntime& findOrAddRuntime(const FGuid& lineId);
    const FS_TransportLineRuntime* findRuntime(const FGuid& lineId) const;
    // What a check reads about a line's traffic: the runtime on the host, the actor's replicated copy on a client.
    void getTraffic(const FGuid& lineId, const ATransportLinkActor* line, TArray<FS_TransportPacket>& outPackets, FS_TransportRide& outRide) const;

    // ---- shared checks (Doc02 19.6) ----
    FGameplayTag checkPlayerNear(const APawn* pawn, const FVector& point, float range) const;
    FGameplayTag checkCap(const FS_TransportLineShape& shape, int32 packetsOnLine) const;
    // TD7: units of that item already travelling toward that end of that line.
    int32 countInTransitTo(const FGuid& lineId, E_LineEnd end, FName itemId) const;

    // ---- after every change ----
    // Uses on the end pieces (TD19), the mirror on the actor (3.3), the timer.
    void afterChange(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape);
    void updateUses(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape);
    void syncActor(const FS_TransportLineRuntime& runtime) const;
    void scheduleNext();
    void processDueAt(double time);
    // Forgets runtimes with nothing on them (an idle line costs nothing, §2).
    void pruneIdle();

    // ---- filled by later sections (TR5.3 has TEMPORARY bodies) ----
    void deliverPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const FGuid& packetId);   // TR7
    void endRide(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, E_RideEndReason reason);         // TR9

    // ---- helpers ----
    void spawnLoose(const FS_InventoryEntry& entry, const FVector& location) const;
    void broadcastPacket(const FGameplayTag& channel, const FS_TransportPacket& packet, E_PacketEndReason reason, const FVector& location) const;
    void broadcastRide(const FGameplayTag& channel, const FGuid& lineId, const FS_TransportRide& ride, E_RideEndReason reason) const;
    void raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, const AActor* instigator) const;
    static UAbilitySystemComponent* findAbilitySystem(const APawn* pawn);

    // ---- Section 7 ----
    // What one send from storage would take (TD5, TD7). Plain struct.
    struct FS_TransportSendPlan{
        TArray<FS_InventoryEntry> take;
        int32 units = 0;
    };
    FGameplayTag checkSendPacket(const FS_TransportLineShape& shape, const APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options, FS_TransportSendPlan& outPlan) const;
    // Starts a packet with that cargo; the caller has already taken the cargo out of wherever it was.
    FS_TransportPacket beginPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const TArray<FS_InventoryEntry>& cargo, float fromFraction, float toFraction, const AActor* instigator);

    // ---- Section 8 ----
    // Read-only. On a client only what it can see is checked (the host checks everything again).
    FGameplayTag checkSendCarried(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* sender, float fraction, const FS_TransportCheckOptions& options) const;

    // ---- Section 9 ----
    FGameplayTag checkRide(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* rider, float fraction, const FS_TransportCheckOptions& options) const;
    // Finds the pawn's line and ends its ride there. Safe for a pawn that does not ride.
    void endRideOf(const APawn* pawn, E_RideEndReason reason);
    void watchRider(FS_TransportLineRuntime& runtime, APawn* rider);
    void unwatchRider(FS_TransportLineRuntime& runtime, APawn* rider);
    // TD24: Transport.State.Riding on the rider's Ability System Component, replicated (same call as B07's carry tag).
    void setRidingTag(APawn* pawn, bool isRidingNow) const;
    void onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damageEvent);
    void onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message);
    void onRiderIncapacitatedChanged(const FGameplayTag tag, int32 newCount, TWeakObjectPtr<APawn> rider);
    UFUNCTION()
    void onRiderDestroyed(AActor* destroyedActor);
    // TD14 + TD16: registers the default mover (if none) and the two ride-ending listeners, once. Safe to call often.
    // Called from Initialize and again at the start of every ride: the bare automation world creates world subsystems
    // before its game instance has a message router (the project's VFXCosmeticBridge notes the same), so Initialize alone
    // is not enough there.
    void ensureRideListeners();

    FGameplayMessageListenerHandle damageHandle;
    FGameplayMessageListenerHandle depletedHandle;

    // ---- Section 10 ----
    // B01 TR4: raised before the record is removed, so the record is still readable here.
    void onLineRemoved(const FS_LineRecord& record, E_LineRemovalCause cause);
    // B01 TR4.4: a restore is about to clear every record. Everything in transit is discarded (3.9, A93).
    void onLinesCleared();
    // Forgets one line's traffic WITHOUT dropping it (lost, not loose): ends its ride, releases its end pieces.
    void discardRuntime(const FGuid& lineId);
    FDelegateHandle lineRemovedHandle;
    FDelegateHandle linesClearedHandle;

    UPROPERTY() TMap<FName, TObjectPtr<UDA_TransportLinkDefinition>> definitions;
    TMap<FGuid, FS_TransportLineRuntime> runtimes;
    TMap<TWeakObjectPtr<APawn>, FGuid> riderLines;
    FTimerHandle dueTimer;
    double testNow = -1.0;
};
