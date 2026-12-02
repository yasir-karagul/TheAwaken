#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CharacterAnimationFramework/00Enums/E_CharacterAnimationFramework.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h"
#include "AwakenAnimInstance.generated.h"

class UAnimMontage;
class UAwakenMovementComponent;
class UCombatComponent;
class UDA_ClimbAnimSet;
class UDA_ContextMontageMapping;
class UDA_WeaponAnimSet;
struct FS_CosmeticEvent;
struct FS_InteractionHoldMessage;

// R07 4.2 / Step 12: one AnimInstance turns replicated state into poses. It knows nothing about cost, cooldown, blocking or damage.
// The C++ base; the animation graph is a Blueprint child (ABP_AwakenCharacter, content).
UCLASS()
class THEAWAKEN_API UAwakenAnimInstance : public UAnimInstance{
    GENERATED_BODY()

public:
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float deltaSeconds) override;
    virtual void NativeUninitializeAnimation() override;

    // Step 15.2: the bag animation and other local montages. Never started for a remote copy, never replicated.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Character") void playLocalMontage(UAnimMontage* montage);
    // Step 12 item 7: the generic cue notify asks for an ability cue (Dodge, Block, WeaponCharge, Reload).
    void playAbilityCue(const FGameplayTag& cueTag, bool isActive);

protected:
    // ---- continuous values, read in the update (Step 12 item 1) ----
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float groundSpeed = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float moveDirection = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float lookYawOffset = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float yawRate = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float climbAlpha = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float climbPlayRate = 1.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float chargeFraction = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") bool isStruggling = false;
    // ---- cached state (delegates, messages, OnRep) ----
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") E_LocomotionState locomotionState = E_LocomotionState::Idle;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") E_WeaponType weaponType = E_WeaponType::Melee;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") bool isCarrying = false;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") TObjectPtr<UDA_ClimbAnimSet> climbSet;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") TObjectPtr<UDA_WeaponAnimSet> weaponSet;

    void handleStateChanged(E_LocomotionState oldState, E_LocomotionState newState);
    UFUNCTION()
    void onHeldItemChanged();
    UFUNCTION()
    void onAttackStarted(E_WeaponType attackWeaponType);
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event);
    void onHoldMessage(FGameplayTag channel, const FS_InteractionHoldMessage& message);
    void refreshWeaponSet();
    void refreshClimbSet();
    float computeClimbPlayRate() const;
    void playMontage(UAnimMontage* montage);
    void subscribeContextMontages();

    TWeakObjectPtr<UAwakenMovementComponent> movement;
    TWeakObjectPtr<UCombatComponent> combat;
    FDelegateHandle stateHandle;
    TArray<FGameplayMessageListenerHandle> listenerHandles;
    UPROPERTY(Transient) TObjectPtr<UDA_ContextMontageMapping> contextMapping;
    // The climb set is kept after a climb ends until the dismount has started (Step 12 item 6).
    bool isWaitingForMount = false;
    float lastBodyYaw = 0.0f;
};
