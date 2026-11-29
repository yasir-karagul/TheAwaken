#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_Climbable.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ClimbablePieceActor.generated.h"

// R07 9.1 (Doc B01 6.2, 3.15): a placed ladder or climbing rope. The route comes from the piece definition's anchors and the placed
// transform, the kind from its climbKind. While someone climbs, the piece is "in use" (B01 BD12), so hand demolition is refused.
// B01's ladder and climbing-rope definitions point pieceActorClass at this class (the B10 station pattern).
UCLASS(Blueprintable)
class THEAWAKEN_API AClimbablePieceActor : public ABuildingPieceActor, public IBPI_Climbable, public IBPI_Interactable{
    GENERATED_BODY()

public:
    AClimbablePieceActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- IBPI_Climbable ----
    virtual FS_ClimbRoute getClimbRoute_Implementation() const override;
    virtual bool isOccupied_Implementation() const override;
    virtual void setOccupant_Implementation(ACharacter* character) override;
    virtual void clearOccupant_Implementation() override;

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
    UPROPERTY(Replicated) TObjectPtr<ACharacter> occupant;
};
