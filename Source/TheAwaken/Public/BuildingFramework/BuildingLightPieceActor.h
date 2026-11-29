#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "BuildingLightPieceActor.generated.h"

class UPointLightComponent;

// B01 3.7: a torch, campfire or lantern. The same class serves Fueled and Infinite lights; the definition decides.
// Press = light / put out (Doc B11 toggle pattern, Doc B18 Press, no lock). Refuel is its own request (serverRefuelLight).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingLightPieceActor : public ABuildingPieceActor, public IBPI_Interactable, public IBPI_InteractableToggle{
    GENERATED_BODY()

public:
    ABuildingLightPieceActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state) override;
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

    // Host, from UBuildingSubsystem.
    void setLightState(bool lit, float fuelAtReference, int64 referenceGameTime);
    // Every machine: the fuel left now (the UI's fuel bar), from replicated values.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") float getFuelRemainingNow() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool getIsLit() const;
    // Blueprint hook: swap the flame effect, play the ignite sound locally.
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onLightChanged(bool lit);

    // ---- IBPI_Interactable ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableToggle (Doc B11): Doc B10 reads getCurrentState as "IsLit" ----
    virtual bool getCurrentState_Implementation() const override;
    virtual bool requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason) override;

protected:
    void applyLightLook();

    UFUNCTION()
    void OnRep_isLit(bool wasLit);

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UPointLightComponent> light;
    UPROPERTY(ReplicatedUsing = OnRep_isLit) bool isLit = false;
    UPROPERTY(Replicated) float fuelAtReference = 0.0f;
    UPROPERTY(Replicated) int64 referenceGameTime = 0;
};
