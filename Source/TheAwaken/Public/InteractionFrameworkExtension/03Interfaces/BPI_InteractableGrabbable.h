// Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h
// Doc B11 3.3 and Index A100. Furniture. The host simulates the object; a client only sends the target position of what it holds.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_InteractableGrabbable.generated.h"

UINTERFACE(BlueprintType)
class UBPI_InteractableGrabbable : public UInterface{
    GENERATED_BODY()
};

/**
 * Held-input, continuous manipulation. All three functions run on the server only, called by UInteractionComponent.
 * The object must return E_InteractionKind::Grab and E_InteractionLockPolicy::Exclusive and carry a UInteractionLockComponent (B18 3.7).
 */
class THEAWAKEN_API IBPI_InteractableGrabbable{
    GENERATED_BODY()
public:
    // The grab was accepted: all six checks passed and the Exclusive lock is taken. Start following updateGrabPosition.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void beginGrab(AActor* instigator);

    // A target already validated by the host: inside reach of the host's eye and speed limited (Step 9). Move toward it. Never teleport.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void updateGrabPosition(const FVector& newLocation);

    // The grab is over for any reason except Destroyed (the object is gone or collapsing). Stop, settle, write the record, re-check support.
    // The reason is on the message Interaction.GrabEnded, not here.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void endGrab();
};
