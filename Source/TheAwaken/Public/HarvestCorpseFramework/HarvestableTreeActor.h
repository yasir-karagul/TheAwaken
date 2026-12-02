#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "HarvestableTreeActor.generated.h"

class UStaticMeshComponent;
class UInteractionLockComponent;
class UDA_TreeType;

// B08 3.5, 3.6. A designer-placed tree (HD16). Standing: it takes felling hits. A stump: it can lose its root (hold) and regrows.
UCLASS(Blueprintable)
class THEAWAKEN_API AHarvestableTreeActor : public AActor, public IBPI_HarvestHittable, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()

public:
    AHarvestableTreeActor();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- Queries (any machine) ----
    const FGuid& getTreeId() const{
        return treeId;
    }
    const UDA_TreeType* getTreeType() const{
        return treeType;
    }
    E_TreeState getTreeState() const{
        return shownState;
    }
    int32 getStage() const{
        return shownStage;
    }
    float getChopDamageTaken() const{
        return chopDamageTaken;
    }
    // HD21: the box a regrowing tree needs, built from the type, the base point and the yaw. Also used while unloaded.
    static FBox makeRegrowthBox(const UDA_TreeType& type, const FVector& location, float yaw);

    // ---- Any machine: show a state (called by the registry on the host, by the carrier's OnRep on clients) ----
    void applyTreeState(E_TreeState state, int32 stage);

    // ---- Host ----
    // HD17, HD18: the tree comes down. chopper may be null (a dev command).
    void fell(AActor* chopper, const FVector& pushDirection);

    // ---- IBPI_HarvestHittable (HD17) ----
    virtual bool receiveHarvestHit_Implementation(const FS_DamageEvent& damageEvent) override;

    // ---- IBPI_Interactable: the root-removal hold (HD19; all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableHoldToActivate ----
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UStaticMeshComponent> treeMesh;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UInteractionLockComponent> interactionLock;
    // Set per placed tree in the level (or on a Blueprint child per species).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Awaken|Harvest") TObjectPtr<UDA_TreeType> treeType;
    // Kind 3 id (HD16), computed in OnConstruction from the type and the position. Shown, never typed.
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") FGuid treeId;

private:
    void computeTreeId();
    bool holdsRemovalTool(const AActor* instigator) const;

    E_TreeState shownState = E_TreeState::Standing;
    int32 shownStage = 0;
    float chopDamageTaken = 0.0f;   // host, transient (HD17)
};
