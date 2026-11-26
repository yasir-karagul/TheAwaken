// Public/DialogueFramework/Testing/DialogueTestNpc.h (TEMPORARY, TEST ONLY)
// A cube you can talk to. Stands in for ANPC_Base (Doc R16) until it exists: it implements the Talk side of IBPI_Interactable and IBPI_DialogueNpc.
// DELETE this file and its .cpp when R16 lands. The interaction tag is a placeholder: no Interaction.Talk tag exists yet (question Q8).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "DialogueTestNpc.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class THEAWAKEN_API ADialogueTestNpc : public AActor, public IBPI_Interactable, public IBPI_DialogueNpc{
    GENERATED_BODY()

public:
    ADialogueTestNpc();

    // Set in the level: the tree this NPC speaks. Empty = no Talk (barks only).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    TSoftObjectPtr<UDA_DialogueTree> tree;

    // Set a fixed id in the level (Doc02 19.3, designer-placed). PostActorCreated and PostEditImport give a new one.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    FGuid npcId;

    // Tests: untick to act as a dead NPC.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    bool isAlive = true;

    virtual void PostActorCreated() override;
#if WITH_EDITOR
    virtual void PostEditImport() override;
#endif

    // ---- IBPI_Interactable: ALL nine functions ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_DialogueNpc ----
    virtual FGuid getNpcId_Implementation() const override;
    virtual TSoftObjectPtr<UDA_DialogueTree> getDialogueTree_Implementation() const override;
    virtual bool isNpcAlive_Implementation() const override;
    virtual APlayerState* getTalkingPlayer_Implementation() const override;
    virtual bool tryTakeTalkLock_Implementation(APlayerState* player) override;
    virtual void releaseTalkLock_Implementation(APlayerState* player) override;

    // Tests: kills the NPC the way R16 will (ends the conversation with NPCDied).
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void killForTest();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBoxComponent> box;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> cube;

private:
    // The lock (R11 3.2). Host only: not replicated, never saved.
    TWeakObjectPtr<APlayerState> talkingPlayer;

    // R16 must do the same in BeginPlay: hold the tree loaded (G12).
    UPROPERTY(Transient)
    TObjectPtr<UDA_DialogueTree> loadedTree;
};
