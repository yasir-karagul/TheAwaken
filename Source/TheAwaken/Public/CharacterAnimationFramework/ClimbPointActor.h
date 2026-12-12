#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CharacterAnimationFramework/03Interfaces/BPI_Climbable.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ClimbPointActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

// PROPOSED (guide, 9.1): a level-placed climb route (a cliff ladder, a free-climb surface). Two anchors, a kind, requiresUnlock and an
// editor GUID (Doc02 19.3 kind 1). Also the stand-in every climb test uses. The Interaction.Climb target (Doc B18).
UCLASS(Blueprintable)
class THEAWAKEN_API AClimbPointActor : public AActor, public IBPI_Climbable, public IBPI_Interactable{
    GENERATED_BODY()

public:
    AClimbPointActor();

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

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb", meta = (Categories = "Locomotion.ClimbKind")) FGameplayTag climbKind;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") bool requiresUnlock = false;
    // Doc02 19.3 kind 1: a stable editor GUID.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FGuid climbPointId;

protected:
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& transform) override;

    UPROPERTY(VisibleAnywhere, Category = "Climb") TObjectPtr<USceneComponent> bottomAnchor;
    UPROPERTY(VisibleAnywhere, Category = "Climb") TObjectPtr<USceneComponent> topAnchor;
    UPROPERTY(VisibleAnywhere, Category = "Climb") TObjectPtr<UStaticMeshComponent> visual;
    // Replicated so a client's prompt shows InUse (one climber at a time).
    UPROPERTY(Replicated) TObjectPtr<ACharacter> occupant;
};
