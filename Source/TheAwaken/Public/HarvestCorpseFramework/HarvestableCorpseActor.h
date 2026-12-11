#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "CarryEncumbranceFramework/03Interfaces/BPI_CarryableActor.h"
#include "CarryEncumbranceFramework/01Structs/S_CarryEncumbranceFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "HarvestableCorpseActor.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UInteractionLockComponent;
class UDA_HarvestProfile;
class UHeldItemComponent;
class APlayerState;

// B08 §4.1. The body of a dead enemy or animal. Human, animal and monster corpses all use this class; only the profile differs (3.3).
// Spawned by UHarvestSubsystem when Combat.Death names a victim with a UHarvestSourceComponent (HD2, HD3).
UCLASS(Blueprintable)
class THEAWAKEN_API AHarvestableCorpseActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate, public IBPI_CarryableActor{
    GENERATED_BODY()

public:
    AHarvestableCorpseActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- Set-up (host, between SpawnActorDeferred and FinishSpawning; HV6.2) ----
    void initializeCorpse(const UDA_HarvestProfile* chosenProfile, const FGameplayTag& resolvedArchetypeTag, USkeletalMesh* victimMeshAsset,
                          FName victimWeaponItemId, const FVector& victimVelocity);

    // ---- Queries (any machine) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") E_CorpseState getCorpseState() const{
        return corpseState;
    }
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") FGameplayTag getArchetypeTag() const{
        return archetypeTag;
    }
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") bool isSettled() const{
        return hasSettled;
    }
    // The profile, resolved from the tag on every machine (HD6). Null only for broken content.
    const UDA_HarvestProfile* getProfile() const;
    // Host: the seconds left of the lifetime (paused or running). -1 on a client.
    float getDespawnRemainingSeconds() const;
    bool isDespawnPaused() const{
        return despawnPaused;
    }
    // Host: the player whose harvest hold runs now, or null.
    AActor* getHarvester() const{
        return harvester.Get();
    }
    FName getCarriedWeaponItemId() const{
        return carriedWeaponItemId;
    }

    // ---- B08 §4.1 commands (host) ----
    // BeginHarvestInteraction: B18 starts the hold; its Interaction.HoldStarted reaches us through UHarvestSubsystem (HD1, HD8).
    void beginHarvestInteraction(AActor* instigator);
    // B18's Interaction.HoldCancelled, forwarded the same way: no yield, the lifetime runs again (A106 S3-F18).
    void endHarvestInteraction(AActor* instigator);
    // CompleteHarvest: grants every yield through grantOrDrop and destroys the corpse (3.2). Returns what it gave.
    FS_HarvestCompletedMessage completeHarvest(AActor* instigator);
    // BeginCarryCorpse: delegates into B07's beginCarryActor (3.2). The instigator is the carrying Character.
    FS_CarryBeginResult beginCarryCorpse(AActor* instigator);

    // ---- IBPI_Interactable (Doc B18 3.2; all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableHoldToActivate (Doc B11 3.4) ----
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

    // ---- IBPI_CarryableActor (Doc B07 C10) ----
    virtual int32 getCarrySlotCost_Implementation() override;
    virtual FName getCarryLabel_Implementation() override;
    virtual void onCarryBegan_Implementation(AActor* carrier) override;
    virtual void onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason) override;

    // ---- Tests only (HV13.4): the automation world has no held item to read. ----
    void setToolKindOverrideForTest(E_HarvestToolKind toolKind){
        hasToolKindOverride = true;
        toolKindOverride = toolKind;
    }

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<USkeletalMeshComponent> body;
    // HD11: B18's lock makes the harvest Exclusive (first request wins).
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UInteractionLockComponent> interactionLock;
    // FIX-4 (D2): dormant once the ragdoll has settled (or a low rate in the LowRate fallback).
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<class UAwakenNetRestComponent> netRest;

    // ---- Replicated (HV5 design rules) ----
    UPROPERTY(ReplicatedUsing = OnRep_meshAsset) TObjectPtr<USkeletalMesh> meshAsset;
    UPROPERTY(Replicated) FGameplayTag archetypeTag;
    UPROPERTY(ReplicatedUsing = OnRep_corpseState) E_CorpseState corpseState = E_CorpseState::Lying;
    UPROPERTY(ReplicatedUsing = OnRep_hasSettled) bool hasSettled = false;
    // Server world seconds at the spawn (HD12: Harvest.CorpseSpawned only for a fresh corpse).
    UPROPERTY(Replicated) double spawnServerSeconds = 0.0;

    UFUNCTION() void OnRep_meshAsset();
    UFUNCTION() void OnRep_corpseState();
    UFUNCTION() void OnRep_hasSettled();

private:
    // ---- HarvestableCorpseActor.cpp (Section 5) ----
    void applyMeshAsset();
    // Physics and collision for the current state, on every machine (HD5).
    void applyPhysicsForState();
    void setCorpseState(E_CorpseState newState);
    void startSettleChecks();
    void checkSettled();
    void startDespawnTimer(float seconds);
    void pauseDespawn();
    void resumeDespawn();
    void onDespawnDue();
    void raiseSpawnedLocally() const;
    static APlayerState* getPlayerStateOf(const AActor* actor);

    // ---- HarvestableCorpseHarvest.cpp (Section 7) ----
    E_HarvestToolKind readToolKind(const AActor* instigator, FS_HeldItem& outHeldState) const;
    bool isHeldItemUnchanged(const AActor* instigator) const;
    void clearHarvestHold();
    UFUNCTION() void onHarvesterHeldItemChanged();
    void announceCompleted(AActor* instigator, const FS_HarvestCompletedMessage& message) const;

    // ---- Host state (never replicated, never saved) ----
    UPROPERTY(Transient) TObjectPtr<const UDA_HarvestProfile> profile;
    FName carriedWeaponItemId;
    FVector inheritedVelocity = FVector::ZeroVector;
    FTimerHandle despawnTimer;
    FTimerHandle settleTimer;
    float despawnRemainingSeconds = 0.0f;
    bool despawnPaused = false;
    TWeakObjectPtr<AActor> harvester;
    TWeakObjectPtr<UHeldItemComponent> watchedHeldItem;
    FS_HeldItem toolSnapshot;
    E_HarvestToolKind snapshotToolKind = E_HarvestToolKind::BareHanded;
    bool hasToolKindOverride = false;
    E_HarvestToolKind toolKindOverride = E_HarvestToolKind::BareHanded;
};
