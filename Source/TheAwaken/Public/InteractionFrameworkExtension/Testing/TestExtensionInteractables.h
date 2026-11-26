// Public/InteractionFrameworkExtension/Testing/TestExtensionInteractables.h (TEMPORARY, TEST ONLY)
// Reference implementers of the two Extension interfaces (guide Steps 7 and 10). Reuses ATestInteractableBase from the Core's test file,
// so DELETE this file and its .cpp together with InteractionCoreFramework/Testing/TestInteractables.h/.cpp once Building pieces
// implement the interfaces.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InteractionCoreFramework/Testing/TestInteractables.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableGrabbable.h"
#include "TestExtensionInteractables.generated.h"

class UInteractionLockComponent;

// Press, lock None, replicated two-state object. Set toggleTag to Window and tick isOneWay to test the one-way pattern.
UCLASS(Blueprintable)
class THEAWAKEN_API ATestToggle : public ATestInteractableBase, public IBPI_InteractableToggle{
    GENERATED_BODY()
public:
    ATestToggle();
    // The parameter must be called OutLifetimeProps: the DOREPLIFETIME macros use that exact name (Doc02 20.5).
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Door, Window, FireSource, Machine or Generator.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    FGameplayTag toggleTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    bool isOneWay = false;

    UPROPERTY(ReplicatedUsing = OnRep_isActive, BlueprintReadOnly, Category = "Test")
    bool isActive = false;

    UFUNCTION()
    void OnRep_isActive();

    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void interact_Implementation(AActor* instigator) override;

    virtual bool getCurrentState_Implementation() const override;
    virtual bool requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason) override;

private:
    void applyState(bool newState, AActor* instigator);
};

// Grab, lock Exclusive, moved by the host. The furniture pattern of B11 3.3.
UCLASS(Blueprintable)
class THEAWAKEN_API ATestGrabbable : public ATestInteractableBase, public IBPI_InteractableGrabbable{
    GENERATED_BODY()
public:
    ATestGrabbable();
    virtual void Tick(float deltaSeconds) override;

    // How fast the object chases its target (centimetres per second). Keep it at or above the player's fastest speed, or a running player outpaces the object and the lock watch ends the grab with OutOfRange.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Test")
    float followSpeed = 600.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Test")
    int32 grabEndings = 0;

    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;

    virtual void beginGrab_Implementation(AActor* instigator) override;
    virtual void updateGrabPosition_Implementation(const FVector& newLocation) override;
    virtual void endGrab_Implementation() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInteractionLockComponent> lock;

    FVector targetLocation = FVector::ZeroVector;
    bool isHeld = false;
};
