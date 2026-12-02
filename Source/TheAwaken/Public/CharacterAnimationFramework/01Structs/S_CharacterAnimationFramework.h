#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/NetSerialization.h"
#include "CharacterAnimationFramework/00Enums/E_CharacterAnimationFramework.h"
#include "S_CharacterAnimationFramework.generated.h"

class UAnimMontage;

// R07 4.3: the vertical route a climbable offers.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ClimbRoute{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FVector bottomPoint = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite) FVector topPoint = FVector::ZeroVector;
    // The direction the climber faces (toward the piece).
    UPROPERTY(BlueprintReadWrite) FVector facing = FVector::ForwardVector;
    UPROPERTY(BlueprintReadWrite) FGameplayTag climbKind;
    // PROPOSED (guide, problem 8): true for a free-climb special surface (needs Progression.Ability.Climbing).
    UPROPERTY(BlueprintReadWrite) bool requiresUnlock = false;

    bool isValid() const{
        return climbKind.IsValid() && !bottomPoint.Equals(topPoint, 1.0f);
    }
};

// Locomotion.StateChanged (local on every machine).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LocomotionStateChanged{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) TObjectPtr<AActor> character = nullptr;
    UPROPERTY(BlueprintReadWrite) E_LocomotionState oldState = E_LocomotionState::Idle;
    UPROPERTY(BlueprintReadWrite) E_LocomotionState newState = E_LocomotionState::Idle;
};

// Character.MeshAssigned (local on every machine).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CharacterMeshAssigned{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) int32 playerId = 0;
    UPROPERTY(BlueprintReadWrite) int32 meshIndex = 0;
};

// R07 3.8: what a landing hands to the fall rule.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FallInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) float fallDistance = 0.0f;
    UPROPERTY(BlueprintReadWrite) float fallSpeed = 0.0f;
};

// PROPOSED (guide, problem 11): replicated once, read by every machine to start the ragdoll.
USTRUCT()
struct THEAWAKEN_API FS_DeathPresentation{
    GENERATED_BODY()

    UPROPERTY() bool isDead = false;
    UPROPERTY() FVector_NetQuantizeNormal impulseDirection = FVector::ZeroVector;
    UPROPERTY() uint8 impulseStrength = 0;
    UPROPERTY() FName hitBone;
};

// Step 5: one tag-driven slowdown. Carry is not a rule: UCarryComponent answers it.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpeedRule{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag tag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float multiplier = 1.0f;
};

// Step 9.6: the camera clamp for Climb and RopeRide (Doc B04 owns the clamp itself).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LookConstraint{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool active = false;
    UPROPERTY(BlueprintReadOnly) float centerYaw = 0.0f;
    UPROPERTY(BlueprintReadOnly) float limitDegrees = 180.0f;
};

// Step 7: the breath counter, replicated to the owner only. The value is derived from it, never replicated per tick.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BreathState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) E_BreathMode mode = E_BreathMode::Full;
    // Server world seconds.
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float startValue = 0.0f;
    UPROPERTY(BlueprintReadOnly) float capacity = 0.0f;
    // Seconds of breath regained per second while Refilling.
    UPROPERTY(BlueprintReadOnly) float refillRate = 1.0f;
};

// Step 15.3: the movement noise of one locomotion state.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_MovementNoise{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_LocomotionState state = E_LocomotionState::Walk;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.05")) float intervalSeconds = 0.5f;
    // Doc B12 problem 10: a multiplier on the tag's radius in B12's noise list. 1 = the listed radius.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0")) float loudness = 1.0f;
    // A Noise.* leaf of Doc B12's list: Noise.Walk, Noise.Crouch, Noise.Sprint (climbing uses Noise.Walk, A117).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Noise")) FGameplayTag noiseTag;
};

// Step 15.1: one context montage request.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ContextMontageRow{
    GENERATED_BODY()

    // The message that starts it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag sourceMessageTag;
    // PROPOSED (guide): for a row fed by Cosmetic.Received, the event tag that must match.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag matchEventTag;
    // PROPOSED (guide): an optional message that stops it (the escape hold stops on Interaction.HoldCancelled).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag stopMessageTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UAnimMontage> montage;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool playOnAllMachines = true;
};
