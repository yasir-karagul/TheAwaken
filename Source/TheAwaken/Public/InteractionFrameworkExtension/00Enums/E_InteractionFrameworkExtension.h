// Public/InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h
// Doc B11 3.3. Content grows through tags, not enum values (Doc02 20).
#pragma once

#include "CoreMinimal.h"
#include "E_InteractionFrameworkExtension.generated.h"

// Why a grab ended. Mirrors the hold reasons of Doc B18 3.8 where they apply. Never saved.
// Destroyed means the target is destroyed or collapsing (Doc B01 3.6): the component does NOT call endGrab on it.
// It is not the FailReason tag Interaction.FailReason.InUse, which refuses a request on an object another player holds.
UENUM(BlueprintType)
enum class E_InteractionGrabEndReason : uint8{
    Released UMETA(DisplayName = "Released"),
    OutOfRange UMETA(DisplayName = "Out Of Range"),
    NoLineOfSight UMETA(DisplayName = "No Line Of Sight"),
    Downed UMETA(DisplayName = "Downed"),
    Destroyed UMETA(DisplayName = "Destroyed"),
    Scene UMETA(DisplayName = "Scene"),
    Disconnected UMETA(DisplayName = "Disconnected")
};
