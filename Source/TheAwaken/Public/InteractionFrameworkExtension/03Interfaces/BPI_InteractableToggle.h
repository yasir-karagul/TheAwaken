// Public/InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h
// Doc B11 3.2. Door, Window, FireSource, Machine, Generator. A one-way object (Window) is a toggle whose request succeeds once.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "BPI_InteractableToggle.generated.h"

UINTERFACE(BlueprintType)
class UBPI_InteractableToggle : public UInterface{
    GENERATED_BODY()
};

/**
 * Two-state objects. The Core never calls this interface: the object's own interact() calls requestToggle (Press kind, lock None).
 * Other systems call getCurrentState (Processing reads a lit fire, Weather reads warmth).
 */
class THEAWAKEN_API IBPI_InteractableToggle{
    GENERATED_BODY()
public:
    // Query. true = the active state: open, lit, on, broken. Reads replicated state, so it is valid on every machine.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool getCurrentState() const;

    // Command, server only. Flips the state and returns true. A refusal returns false with a reason tag in failReason (Doc02 6, never a bare
    // false): a one-way object that already changed, a fire with no fuel. State is applied last, after every check.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool requestToggle(AActor* instigator, FGameplayTag& failReason);
};
