#pragma once

#include "CoreMinimal.h"
#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/CharacterMovementReplication.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "CharacterAnimationFramework/00Enums/E_CharacterAnimationFramework.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "CharacterAnimationFramework/04Delegates/D_CharacterAnimationFramework.h"
#include "AwakenMovementComponent.generated.h"

class UAbilitySystemComponent;
class UCarryComponent;
class UCombatComponent;
class UDA_ClimbKind;
class UDA_MovementTuning;
class UWaterRegistrySubsystem;
struct FS_BuildPieceMessage;
struct FS_DamageEvent;
struct FS_HPDepletedMessage;

// ---- Step 6: the climb request rides inside the owner's move (verified against the 5.8 headers) ----

struct FAwakenNetworkMoveData : public FCharacterNetworkMoveData{
    E_ClimbRequest climbRequest = E_ClimbRequest::None;
    TWeakObjectPtr<AActor> climbTarget;

    virtual void ClientFillNetworkMoveData(const FSavedMove_Character& clientMove, ENetworkMoveType moveType) override;
    virtual bool Serialize(UCharacterMovementComponent& movement, FArchive& archive, UPackageMap* packageMap, ENetworkMoveType moveType) override;
};

struct FAwakenNetworkMoveDataContainer : public FCharacterNetworkMoveDataContainer{
    FAwakenNetworkMoveDataContainer();

    FAwakenNetworkMoveData moves[3];
};

class FAwakenSavedMove : public FSavedMove_Character{
public:
    E_ClimbRequest climbRequest = E_ClimbRequest::None;
    TWeakObjectPtr<AActor> climbTarget;
    // Step 6 fallback ("Done when"): the owner's Action.Sprint at the time of the move, sent as FLAG_Custom_0.
    bool savedSprint = false;
    // Squeeze at the start of the move, so a replay starts from the same capsule height.
    bool savedSqueezing = false;

    virtual void Clear() override;
    virtual void SetMoveFor(ACharacter* character, float deltaTime, const FVector& newAccel, FNetworkPredictionData_Client_Character& clientData) override;
    virtual void PrepMoveFor(ACharacter* character) override;
    // A move that carries a request is never merged away, nor two moves with a different sprint or squeeze.
    virtual bool CanCombineWith(const FSavedMovePtr& newMove, ACharacter* character, float maxDelta) const override;
    virtual uint8 GetCompressedFlags() const override;
};

class FAwakenPredictionData : public FNetworkPredictionData_Client_Character{
public:
    explicit FAwakenPredictionData(const UCharacterMovementComponent& movement);

    virtual FSavedMovePtr AllocateNewMove() override;
};

// R07 4.1 (problem 22: moved here from GameFrameworkClassTable; the class path /Script/TheAwaken.AwakenMovementComponent is unchanged).
// One place for speed, the locomotion state and every custom mode (Climb, Squeeze, RopeRide, Dodge). Swim is the engine's swimming mode,
// driven by the water registry; Dive is a state inside it.
UCLASS()
class THEAWAKEN_API UAwakenMovementComponent : public UCharacterMovementComponent{
    GENERATED_BODY()

public:
    UAwakenMovementComponent();

    friend class FAwakenSavedMove;

    // ---- engine overrides ----
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual float GetMaxSpeed() const override;
    virtual float GetMaxAcceleration() const override;
    virtual bool CanAttemptJump() const override;
    virtual bool IsInWater() const override;
    virtual float ImmersionDepth() const override;
    virtual void UpdateCharacterStateBeforeMovement(float deltaSeconds) override;
    virtual void OnMovementUpdated(float deltaSeconds, const FVector& oldLocation, const FVector& oldVelocity) override;
    virtual void OnMovementModeChanged(EMovementMode previousMovementMode, uint8 previousCustomMode) override;
    virtual void PhysCustom(float deltaTime, int32 iterations) override;
    virtual void PhysicsRotation(float deltaTime) override;
    virtual void ProcessLanded(const FHitResult& hit, float remainingTime, int32 iterations) override;
    virtual void CalcVelocity(float deltaTime, float friction, bool isFluid, float brakingDeceleration) override;
    virtual void MoveAutonomous(float clientTimeStamp, float deltaTime, uint8 compressedFlags, const FVector& newAccel) override;
    virtual void UpdateFromCompressedFlags(uint8 flags) override;
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

    // ---- Step 5: speed, tags, state ----
    // Character: called at the end of its bindAbilitySystem (a player), or from BeginPlay (an NPC with its own component).
    void bindAbilitySystem(UAbilitySystemComponent* newAbilitySystem);
    // The one place every speed multiplier is collected (3.5).
    float getSpeedMultiplier() const;
    // Query. The owner and the host: the state of the last move. A simulated proxy: the replicated value (problem 34).
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") E_LocomotionState getLocomotionState() const;
    FD_LocomotionStateChanged onStateChanged;

    // ---- Step 7: water ----
    // Host. AAwakenWaterBody calls it for a swimmer when the ice turns solid (replaces the body's own lift, gap G8).
    void applyIceLift(const FVector& targetLocation);
    void beginSwim();
    void endSwim();
    bool isDivingNow() const{
        return MovementMode == MOVE_Swimming && isDiving;
    }
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") bool getIsStrugglingInCurrent() const{
        return isStrugglingInCurrent;
    }
    FVector getLastFlow() const{
        return lastFlow;
    }

    // ---- Step 8: falling ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") bool isDropAhead(float distance, float depth) const;
    float computeFallDamage(const FS_FallInfo& info) const;

    // ---- Step 9: climbing ----
    // Query: an empty tag when the climb may start, otherwise an Interaction.FailReason tag (9.2). First failure wins.
    FGameplayTag canBeginClimb(AActor* target) const;
    // The owner: writes the request into the next move (Step 6). On the host for its own pawn, the same.
    void requestBeginClimb(AActor* target);
    void requestReleaseClimb();
    // Host: the Interaction.Climb press of a climbable arrived (B18 runs interact on the host). The host's own pawn writes the request
    // into its next move; a remote player's owner is told to (clientRequestClimb); a pawn with no player begins at once.
    static void handleClimbPress(AActor* climbable, AActor* instigator);
    // Shared by the climbables: Interaction.Climb's canInteract (every machine).
    static bool canClimbFor(AActor* climbable, AActor* instigator, FGameplayTag& failReason);
    // Host: the press of a climbable arrived (B18 runs on the host). The owner is told to put the request into its own move.
    UFUNCTION(Client, Reliable)
    void clientRequestClimb(AActor* target);
    // Host: a refused request reaches the owner with its reason (Step 6 item 7).
    UFUNCTION(Client, Reliable)
    void clientClimbRefused(FGameplayTag reason);
    void endClimb(E_ClimbEndReason reason);
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") bool isClimbing() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") float getClimbAlpha() const;
    FGameplayTag getClimbKind() const{
        return climbKind;
    }
    AActor* getClimbTarget() const{
        return climbTarget.Get();
    }
    // Host: the player left (GameMode leave cleanups): a climber is placed at the bottom (Disconnected).
    void handleOwnerLeft();

    // ---- Step 10: Squeeze, RopeRide (through Doc B09's IBPI_RideMovement), Dodge ----
    bool isSqueezing() const;
    // Every machine that shows the rider (B09 begin).
    void beginRopeRide(float travelYaw);
    // The host and the owner, every frame of the ride (B09 update): the point the ride is at now.
    void setRopeRideTarget(const FVector& location, float travelYaw);
    // Every machine that shows the rider (B09 end). falls: from where the rider is; otherwise placed at placeAt.
    void endRopeRide(bool falls, const FVector& placeAt);
    bool isRopeRiding() const;
    // Host only. The one entry point of the dash (problem 14): direction, then last input, then facing.
    void beginDodge(const FVector& direction, float dashDistance, float durationSeconds);

    // ---- Step 11: look ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") float getLookYawOffset() const;
    // Doc B04 owns the clamp; this says what to clamp to (Climb, RopeRide).
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") FS_LookConstraint getLookConstraint() const;

    // ---- Step 9.6: save ----
    // Query: the bottom of the route while climbing, the lower end while riding, otherwise the actor location.
    FVector getSaveLocation() const;

    // ---- Tests and dev commands ----
    const UDA_MovementTuning* getTuning() const;
    void setTuningForTest(UDA_MovementTuning* newTuning);
    // Runs the climb begin directly (what the move would do), so a world with no network move can test it.
    FGameplayTag beginClimbNow(AActor* target);

protected:
    // ---- state ----
    void setLocomotionState(E_LocomotionState newState);
    void onLocomotionStateApplied(E_LocomotionState oldState, E_LocomotionState newState);
    E_LocomotionState computeLocomotionState() const;
    static E_LocomotionState stateOfCustomMode(E_CustomMoveMode mode);
    static FGameplayTag mirrorTagFor(E_LocomotionState state);
    void syncMirrorTag(E_LocomotionState oldState, E_LocomotionState newState);
    bool hasTag(const FGameplayTag& tag) const;
    bool isInputLocked() const;
    // Sprint for this move. The host, for a remote player: the owner's flag, honoured while the host's own Action.Sprint is present or
    // for sprintFlagGraceSeconds after the flag rose (the tag arrives a round trip late). A replay: the flag of the saved move. Otherwise the tag.
    bool isSprintActive() const;
    void onWatchedTagChanged(const FGameplayTag tag, int32 newCount);
    void unbindAbilitySystem();
    UFUNCTION()
    void OnRep_locomotionState(E_LocomotionState oldState);

    // ---- custom modes ----
    void consumeClimbRequest();
    void physClimb(float deltaTime);
    void physRopeRide(float deltaTime);
    void physDodge(float deltaTime);
    void endDodge();
    FVector pointOnRoute(const FS_ClimbRoute& route, float alpha) const;
    void placeOnLanding(AActor* target, bool atTop);
    void beginFall(const FVector& from);
    bool isBodyLocked() const;
    void updateBodyYaw(float controlYaw, float deltaTime);
    void applyYaw(float targetYaw, float deltaTime, float degreesPerSecond);

    // ---- water and squeeze ----
    void updateWaterState();
    void updateSqueezeState();
    bool traceNarrowGap() const;
    bool hasRoomToStand() const;
    bool doesCapsuleFitAt(const FVector& feet, float unscaledHalfHeight) const;
    void beginSqueeze();
    void endSqueeze();
    // The engine's crouch height while squeezing, the normal one otherwise.
    void applySqueezeHeight(bool isSqueezed);
    FVector getFeetLocation() const;
    FVector getEyeLocation() const;
    UFUNCTION()
    void onCapsuleBeginOverlap(UPrimitiveComponent* overlapped, AActor* otherActor, UPrimitiveComponent* otherComponent, int32 bodyIndex, bool isFromSweep, const FHitResult& sweep);
    UFUNCTION()
    void onCapsuleEndOverlap(UPrimitiveComponent* overlapped, AActor* otherActor, UPrimitiveComponent* otherComponent, int32 bodyIndex);

    // ---- falling ----
    void onLanded(const FS_FallInfo& info);

    // ---- host listeners (what ends a climb, Step 9.5) ----
    void ensureListeners();
    void onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damage);
    void onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message);
    void onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message);

    // ---- noise (Step 15.3) ----
    void restartNoiseTimer();
    void reportMovementNoise() const;

    // ---- data and neighbours ----
    UPROPERTY(Transient) TObjectPtr<UDA_MovementTuning> tuning;
    UPROPERTY(Transient) TObjectPtr<UCarryComponent> carry;
    UPROPERTY(Transient) TObjectPtr<UCombatComponent> combat;
    TWeakObjectPtr<UAbilitySystemComponent> abilitySystem;
    TMap<FGameplayTag, FDelegateHandle> tagEventHandles;
    TWeakObjectPtr<UWaterRegistrySubsystem> waterRegistry;
    // FIX-9: entries in UMessageFanOutSubsystem keyed by this character (damage) and by the climbed piece's id (collapse), not
    // one world-wide listener per character.
    FAwakenFanOutHandle damageHandle;
    FAwakenFanOutHandle depletedHandle;
    FAwakenFanOutHandle collapsedHandle;
    FAwakenFanOutHandle destroyedHandle;
    void listenForClimbedPiece(const AActor* target);
    void stopListeningForClimbedPiece();

    // ---- replicated (section 5) ----
    UPROPERTY(ReplicatedUsing = OnRep_locomotionState) E_LocomotionState locomotionState = E_LocomotionState::Idle;
    UPROPERTY(Replicated) FGameplayTag climbKind;
    UPROPERTY(Replicated) uint8 climbAlphaByte = 0;
    // R07 3.15 (problem 6: the approved bStrugglingInCurrent renamed). Not a locomotion state.
    UPROPERTY(Replicated) bool isStrugglingInCurrent = false;
    UPROPERTY(Replicated) uint8 lookYawOffsetByte = 0;

    // ---- the owner and the host only ----
    E_ClimbRequest pendingClimbRequest = E_ClimbRequest::None;
    TWeakObjectPtr<AActor> pendingClimbTarget;
    TWeakObjectPtr<AActor> climbTarget;
    UPROPERTY(Transient) TObjectPtr<UDA_ClimbKind> climbKindAsset;
    float climbAlpha = 0.0f;
    int32 overlappingWaterCount = 0;
    bool isInWaterNow = false;
    bool isDiving = false;
    FVector lastFlow = FVector::ZeroVector;
    // Squeeze runs inside Walking on the engine's crouch (the engine owns the capsule, its prediction and the stand-up check).
    bool squeezing = false;
    float defaultCrouchedHalfHeight = 0.0f;
    // The sprint flag of the move being run (host: from the owner; replay: from the saved move), and when it last rose (host clock).
    bool moveSprintFlag = false;
    double sprintFlagRoseAt = 0.0;
    // True while the owner replays its unacknowledged moves after a correction.
    bool isReplayingMoves = false;
    bool hasRideTarget = false;
    FVector rideTargetLocation = FVector::ZeroVector;
    float rideYaw = 0.0f;
    FVector dodgeDirection = FVector::ZeroVector;
    float dodgeDistance = 0.0f;
    float dodgeDuration = 0.0f;
    double dodgeStartTime = 0.0;
    float fallApexZ = 0.0f;
    float lastFallVelocityZ = 0.0f;
    float lookYawOffset = 0.0f;
    bool turningInPlace = false;
    bool wasInputLocked = false;
    FTimerHandle noiseTimer;
    mutable float cachedSpeedMultiplier = 1.0f;
    mutable bool speedCacheDirty = true;

    FAwakenNetworkMoveDataContainer moveDataContainer;
};
