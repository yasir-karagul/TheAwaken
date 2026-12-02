#pragma once

#include "CoreMinimal.h"
#include "E_CharacterAnimationFramework.generated.h"

// R07 §5 (Step 1). The entry names are a contract with the Camera's stanceByLocomotionState and its data check: never rename one.
UENUM(BlueprintType)
enum class E_LocomotionState : uint8{
    Idle,
    Walk,
    Sprint,
    Crouch,
    Jump,
    Dodge,
    Climb,
    Swim,
    Dive,
    Squeeze,
    RopeRide
};

// R07 3.17: the seven ways a climb ends. The first reason wins.
UENUM(BlueprintType)
enum class E_ClimbEndReason : uint8{
    ReachedTop,
    ReachedBottom,
    Jumped,
    Hit,
    PieceLost,
    HealthZero,
    Disconnected
};

// PROPOSED (guide): the byte stored in MOVE_Custom.
UENUM(BlueprintType)
enum class E_CustomMoveMode : uint8{
    None,
    Climb,
    Squeeze,
    RopeRide,
    Dodge
};

// Step 6: a climb request that rides inside the owner's move.
UENUM(BlueprintType)
enum class E_ClimbRequest : uint8{
    None,
    Begin,
    Release
};

// Step 7 (PROPOSED guide, problem 12): the breath counter.
UENUM(BlueprintType)
enum class E_BreathMode : uint8{
    Full,
    Draining,
    Refilling
};
