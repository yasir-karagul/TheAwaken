#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "DeathBagActor.generated.h"

class UStaticMeshComponent;

// B02 4.3: the loaded view of one bag lying in the world. Not a container: its one interaction is the owner's pick-up
// hold. Everyone sees it; only the owner gets a prompt. Existence, place and owner id replicate; contents never do (Q-S2-05).
UCLASS(Blueprintable)
class THEAWAKEN_API ADeathBagActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()

public:
    ADeathBagActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Host, before FinishSpawning.
    void setup(const FGuid& newBagId, const FGuid& newOwnerCharacterId);

    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getBagId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getOwnerCharacterId() const;
    // CD23: Doc B17 draws the faint owner-only marker when this is true on the local machine.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") bool isOwnedByLocalPlayer() const;
    bool isOwnedBy(const AActor* instigator) const;

    // ---- IBPI_Interactable / IBPI_InteractableHoldToActivate: the owner's pick-up hold ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

public:
    /** FIX-5: the one way a resettle moves the bag (wake first, then move, then sleep again). */
    void wakeAndMove(const FVector& newLocation);
protected:
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere, Category = "Checkpoint") TObjectPtr<UStaticMeshComponent> mesh;
    // FIX-4 (D2): dormant once placed; a resettle wakes it.
    UPROPERTY(VisibleAnywhere, Category = "Checkpoint") TObjectPtr<class UAwakenNetRestComponent> netRest;
    UPROPERTY(Replicated) FGuid bagId;
    UPROPERTY(Replicated) FGuid ownerCharacterId;
};
