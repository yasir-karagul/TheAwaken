// Public/InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h
// Doc B11 section 4. None of these are saved. Gameplay Messages are local to the machine that sends them (Doc02 19.2).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionFrameworkExtension/00Enums/E_InteractionFrameworkExtension.h"
#include "S_InteractionFrameworkExtension.generated.h"

// Interaction.ToggleStateChanged. Delivery: local on every machine, raised from replicated state.
// B11 4 names ObjectID and NewState. object is added (PROPOSED) because the message is local, so the pointer is valid on the
// machine that receives it, and Audio, VFX and Animation need the actor to play at its location.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_InteractionToggleMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> object;

    // The stable id of Doc02 19.3 (a Building piece passes its PieceID). Empty when the object has none.
    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    FGuid objectId;

    // true = the active state: open, lit, on, broken.
    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    bool newState = false;
};

// Interaction.GrabBegun and Interaction.GrabEnded. Delivery: server only. endReason is only meaningful for GrabEnded.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_InteractionGrabMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> object;

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<AActor> instigator;

    UPROPERTY(BlueprintReadOnly, Category = "Interaction")
    E_InteractionGrabEndReason endReason = E_InteractionGrabEndReason::Released;
};

// Runtime record of a player's grab (B18 3.7). One grab per player. Host only, never saved, never replicated.
USTRUCT()
struct FS_ActiveGrab{
    GENERATED_BODY()

    TWeakObjectPtr<AActor> target;
    FVector lastOffset = FVector::ZeroVector;   // where the held object was last allowed to be, as an offset from the host's eye (not a world position)
    double lastUpdateTime = 0.0;
};
