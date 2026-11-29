#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimationFramework/00Enums/E_CharacterAnimationFramework.h"

// Native, not dynamic: the AnimInstance binds it with AddUObject (problem 39).
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_LocomotionStateChanged, E_LocomotionState, E_LocomotionState);
