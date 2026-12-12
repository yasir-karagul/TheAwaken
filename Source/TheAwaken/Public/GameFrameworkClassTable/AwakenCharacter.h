// Public/GameFrameworkClassTable/AwakenCharacter.h
#pragma once
#include "AbilitySystemInterface.h"
#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Character.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "AwakenCharacter.generated.h"

class UInputComponent;
class UInputAction;
struct FInputActionValue;
class UHeldItemComponent;
class UCombatComponent;
class UCarryComponent;
class UCraftingComponent;
class UBPC_BuildComponent;
class UInteractionComponent;
class UDownedComponent;
class UShelterComponent;
class UTransportRiderComponent;
class UProcessingRequestComponent;
class UHarvestRequestComponent;
class UFirstPersonCameraComponent;
class UAwakenMovementComponent;
class UBreathComponent;
class UCharacterVisualsComponent;
class USkeletalMeshComponent;
struct FS_DamageEvent;
struct FS_DeathMessage;

UCLASS()
class THEAWAKEN_API AAwakenCharacter : public ACharacter, public IAbilitySystemInterface, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()
public:
    AAwakenCharacter(const FObjectInitializer& objectInitializer);

    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void PossessedBy(AController* newController) override;
    virtual void OnRep_PlayerState() override;
    // Doc B18 guide Step 4 and 9: input binding on the local pawn, and the cleanup when control is lost.
    virtual void SetupPlayerInputComponent(UInputComponent* playerInputComponent) override;
    virtual void UnPossessed() override;
    // Doc B04 steps 4 and 7: the camera rig is attached to the head socket here, and the local-only work
    // (listening, settings, owner head hiding) starts and stops when the controller changes.
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void NotifyControllerChanged() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Doc R07 guide Steps 3, 4, 13 ----
    UAwakenMovementComponent* getAwakenMovement() const;
    // Step 4: applies the PlayerState's cosmetic mesh. Called from PossessedBy, OnRep_PlayerState and the PlayerState's OnRep.
    void refreshCosmeticMesh();
    UCharacterVisualsComponent* getVisuals() const{
        return visuals;
    }
    UBreathComponent* getBreath() const{
        return breath;
    }
    bool getIsRagdolling() const{
        return isRagdolling;
    }

    UShelterComponent* getShelter() const{
        return shelter;
    }

    // ---- Doc B02 3.5: a Downed character offers Interaction.Revive to a living teammate (forwards to `downed`) ----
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
    void bindAbilitySystem();

    // ---- Doc R07 guide Step 13: death presentation ----
    void onCombatDamageApplied(FGameplayTag channel, const FS_DamageEvent& damage);
    void onCombatDeath(FGameplayTag channel, const FS_DeathMessage& death);
    UFUNCTION()
    void OnRep_deathPresentation();
    void startRagdoll();

    // PROPOSED (guide, problem 11): replicated once, every machine ragdolls from it.
    UPROPERTY(ReplicatedUsing = OnRep_deathPresentation)
    FS_DeathPresentation deathPresentation;
    // A sentinel: index 0 must still apply the first time (Step 4).
    int32 appliedMeshIndex = INDEX_NONE;
    // Host only, not replicated: the last damage event while alive (Step 13).
    FVector lastHitDirection = FVector::ZeroVector;
    uint8 lastHitStrength = 0;
    FName lastHitBone;
    bool isRagdolling = false;
    FAwakenFanOutHandle damageAppliedHandle;   // FIX-9: keyed by this character as the victim
    FAwakenFanOutHandle deathHandle;

    // Doc R07 guide Step 3: the outfit follows the body by leader pose.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkeletalMeshComponent> outfitMesh;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCharacterVisualsComponent> visuals;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBreathComponent> breath;
    // The camera is a Blueprint child (BPC_FirstPersonCameraComponent) added in the editor, so the Character holds no pointer to it (Camera guide, Open items row 33).
    UFirstPersonCameraComponent* findCamera() const;

    // ---- TEMPORARY move and look (2026-11-14) so the game can be play-tested. No framework guide covers them yet; the owner
    // (Camera / Game Framework Class Table) replaces these with the real bindings and deletes this block, the two functions and
    // IA_Move / IA_Look in /Game/Awaken/Input. Set in BP_AwakenCharacter. ----
    UPROPERTY(EditDefaultsOnly, Category = "Awaken|Input|TEMPORARY")
    TObjectPtr<UInputAction> tempMoveAction;

    UPROPERTY(EditDefaultsOnly, Category = "Awaken|Input|TEMPORARY")
    TObjectPtr<UInputAction> tempLookAction;

    void tempMove(const FInputActionValue& value);
    void tempLook(const FInputActionValue& value);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHeldItemComponent> heldItem;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCombatComponent> combat;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCarryComponent> carry;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCraftingComponent> crafting;

    // Doc B01 4.3 (was the TEMPORARY UBuildToolComponent). Name kept so Blueprint children keep their subobject.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBPC_BuildComponent> buildTool;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInteractionComponent> interaction;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDownedComponent> downed;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UShelterComponent> shelter;

    // Doc B09 guide TR11.1: jump to let go of a line (127b) and the Send request of a line end's storage (3.2).
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UTransportRiderComponent> transportRider;

    // Doc B10 guide PR13.1: the station screen's insert and collect requests (heat sources, B17).
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProcessingRequestComponent> processingRequests;

    // Doc B08 guide HV11.3: the carry-corpse request and the Harvest.Completed client message.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHarvestRequestComponent> harvestRequests;
};