#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ProcessingStationPieceActor.generated.h"

class UProcessingComponent;

// PD12: a Building piece that is a processing station and a Doc B18 interactable (Interaction.Machine, Doc B11).
// One press collects or harvests when something is ready, otherwise inserts what the hands or the held item offer.
// Blueprint children set the station data on the component (Station.DryingRack, SoilPlot, Sawmill ...).
UCLASS(Blueprintable)
class THEAWAKEN_API AProcessingStationPieceActor : public ABuildingPieceActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    AProcessingStationPieceActor();

    UProcessingComponent* getProcessing() const;

    // ---- IBPI_Interactable (Doc B18 3.2: all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Processing") TObjectPtr<UProcessingComponent> processing;
};
