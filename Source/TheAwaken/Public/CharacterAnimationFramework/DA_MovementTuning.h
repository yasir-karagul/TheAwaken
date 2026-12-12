#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "GameplayTagContainer.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "DA_MovementTuning.generated.h"

// PROPOSED (guide): every movement number of R07 (Doc00 2.7). No numeric default is meaningful: the data check rejects an unset value.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_MovementTuning : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(TEXT("MovementTuning"), GetFName());
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    const FS_MovementNoise* findNoise(E_LocomotionState state) const{
        return movementNoises.FindByPredicate([state](const FS_MovementNoise& row){
            return row.state == state;
        });
    }

    // ---- prediction (Step 6) ----
    // PROPOSED: how long the host honours the owner's sprint flag before its own Action.Sprint arrives (the tag is a round trip late).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Prediction", meta = (ClampMin = "0")) float sprintFlagGraceSeconds = 0.0f;

    // ---- speeds (3.5, 3.6), cm/s ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0")) float walkSpeed = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0")) float sprintSpeed = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0")) float crouchSpeed = 0.0f;
    // Below this ground speed the character counts as standing.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0")) float movingSpeedThreshold = 0.0f;
    // The tag-driven slowdowns only (Survival tiers, low health, aim). Carry is UCarryComponent's (problem 7).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Speed") TArray<FS_SpeedRule> speedRules;

    // ---- look and turn (3.14). TurnInPlaceAngle and RopeRideLookLimit are approved names (A99) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "180")) float turnInPlaceAngle = 0.0f;
    // Degrees per second.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0")) float turnInPlaceRate = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0")) float turnInPlaceDoneAngle = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0")) float movingTurnRate = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "180")) float ropeRideLookLimit = 0.0f;

    // ---- water (3.15) ----
    // The strength and its threshold are Weather's (Doc B14 getRiverStrength and getStrongCurrentThreshold, replicated). At or above the
    // threshold the swimmer is also slowed by this factor and struggles (A100).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0", ClampMax = "1")) float strongCurrentSpeedFactor = 0.0f;
    // How much of the flow is added to the swimmer's velocity.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Water", meta = (ClampMin = "0")) float currentPushScale = 0.0f;

    // ---- falling (3.8) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0")) float safeFallDistance = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fall", meta = (ClampMin = "0")) float safeFallSpeed = 0.0f;
    // Damage by severity: 0 at the safe limit, 1 when the distance or the speed is twice the limit (PROPOSED severity rule).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fall") FRuntimeFloatCurve fallDamageBySeverity;

    // ---- climbing (3.17, problem 16) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb", meta = (Categories = "DamageType")) FGameplayTagContainer climbEndingDamageTypes;
    // PROPOSED: the farthest the capsule may be from the route for a climb to begin. The request rides in the move, past B18's range check,
    // so the host checks it again here (cm).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb", meta = (ClampMin = "0")) float climbReachDistance = 0.0f;

    // ---- squeeze (3.6). The spec gives no numbers ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Squeeze", meta = (ClampMin = "1")) float squeezeCapsuleHalfHeight = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Squeeze", meta = (ClampMin = "0")) float squeezeSpeed = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Squeeze", meta = (ClampMin = "1")) float squeezeTraceDistance = 0.0f;

    // ---- noise (Step 15.3) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") TArray<FS_MovementNoise> movementNoises;

    // ---- breath (A85, A112). Starting data: 30, 120 and 10 seconds ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breath", meta = (ClampMin = "0")) float baseBreathSeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breath", meta = (ClampMin = "0")) float extendedBreathSeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breath", meta = (ClampMin = "0")) float breathRefillSeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breath", meta = (ClampMin = "0")) float drowningDamageAmount = 0.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breath", meta = (ClampMin = "0.1")) float drowningIntervalSeconds = 0.0f;

    // ---- death (3.11) and visuals (Step 14) ----
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death", meta = (ClampMin = "0")) float deathImpulseScale = 0.0f;
    // FIX-15 (OPT-ANI-008): a player ragdoll's bodies are put to sleep this long after death (0 = never forced). The pose stops at once.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death", meta = (ClampMin = "0", Units = "s")) float ragdollSleepAfterSeconds = 5.0f;
    // PROPOSED (guide): the body socket the held item is drawn at.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Visuals") FName handSocketName;
};
