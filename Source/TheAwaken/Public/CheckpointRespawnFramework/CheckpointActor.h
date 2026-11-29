#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "CheckpointActor.generated.h"

class UDA_CheckpointVibeDefinition;
class UStaticMeshComponent;

// B02 4.2: designer-placed, static, no run-time state (checkpoints never switch off, seventh amendment).
// The record (3.6) is what the respawn uses; the actor is its loaded view and, in Section 7, the escape target.
UCLASS(Blueprintable)
class THEAWAKEN_API ACheckpointActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()

public:
    // ---- Doc B02 4.5: Interaction.Escape for the player Restrained HERE (CD13) ----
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

private:
    bool isRestrainedHere(const AActor* instigator) const;

public:

public:
    ACheckpointActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
#if WITH_EDITOR
    // A placed or duplicated checkpoint gets a fresh id (Doc02 19.3 kind 1: editor-assigned, never empty).
    virtual void PostActorCreated() override;
    virtual void PostEditImport() override;
#endif

    // The record of this actor (3.6, CD6).
    FS_CheckpointRecord makeRecord() const;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FGuid checkpointId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    // None = the main world; otherwise a dungeonId of DT_DungeonDefinition (dungeons hold Enemy checkpoints only).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FName dungeonId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") TSoftObjectPtr<UDA_CheckpointVibeDefinition> vibe;
    // A main-world Enemy checkpoint: the zone whose record says whether the base is clear (Doc B12 3.19).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FName zoneId;
    // 4.1 FindGameStartCheckpoint: the last rung of every ladder (3.4). Not a checkpoint of either type for the search.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") bool isGameStartCheckpoint = false;
    // 3.4 tie-break: the earliest placed wins. Filled by Awaken.Checkpoint.BuildList in placement order; editable.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") int32 placementOrder = 0;

protected:
    // A small post the player faces while Restrained; Doc B18 focuses it for the escape (CD13).
    UPROPERTY(VisibleAnywhere, Category = "Checkpoint") TObjectPtr<UStaticMeshComponent> escapeTarget;
};
