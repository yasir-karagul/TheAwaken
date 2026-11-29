#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "BlueprintSiteActor.generated.h"

class UDA_BlueprintDefinition;
class UStaticMeshComponent;

// B01 4.4: a placed prebuilt blueprint. Shows the full preview and the filled slots, accepts deposits through Doc B18's
// Press interaction (tag Interaction.Deposit, allowed while carrying: BD29). Its record in the carrier is the truth.
UCLASS(Blueprintable)
class THEAWAKEN_API ABlueprintSiteActor : public AActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    ABlueprintSiteActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Host, before FinishSpawning, and after every deposit.
    void applyRecord(const FS_BlueprintSiteRecord& record);

    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getSiteId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    const UDA_BlueprintDefinition* findDefinition() const;
    // B01 GetBlueprintNextRequirement, readable on every machine from replicated state (the prompt of 3.9).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BlueprintRequirement getNextRequirement() const;

    // ---- IBPI_Interactable (Doc B18 3.2): Press, no lock ----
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
    void rebuildMeshes();

    UFUNCTION()
    void OnRep_stepIndex();
    UFUNCTION()
    void OnRep_filledSlotKeys();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<USceneComponent> root;
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> previewMesh;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> filledMeshes;

    UPROPERTY(Replicated) FGuid siteId;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) bool hasSecondTransform = false;
    UPROPERTY(Replicated) FTransform secondTransform;
    UPROPERTY(ReplicatedUsing = OnRep_stepIndex) int32 stepIndex = 0;
    UPROPERTY(ReplicatedUsing = OnRep_filledSlotKeys) TArray<int32> filledSlotKeys;
};
