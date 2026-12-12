#pragma once

#include "CoreMinimal.h"
#include "GameFrameworkClassTable/MessageFanOutSubsystem.h"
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

    // ---- look target (PROPOSED edit by the Doc R16 guide, Step 9): the head and upper-body aim offset toward IBPI_LookTargetSource ----
    // The body keeps following its path; the graph blends an aim offset by lookTargetAlpha. Presentation only.
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float lookTargetYaw = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float lookTargetPitch = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category = "Awaken|Character") float lookTargetAlpha = 0.0f;
    // R07 data on the animation Blueprint's class defaults. PLACEHOLDER (grey-box).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|Character", meta = (ClampMin = "0", ClampMax = "180", Units = "deg")) float lookTargetYawLimitDegrees = 70.0f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|Character", meta = (ClampMin = "0.1")) float lookTargetBlendSpeed = 4.0f;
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
    void updateLookTarget(const APawn* pawn, float deltaSeconds);
    void playMontage(UAnimMontage* montage);
    void subscribeContextMontages();

    TWeakObjectPtr<UAwakenMovementComponent> movement;
    TWeakObjectPtr<UCombatComponent> combat;
    FDelegateHandle stateHandle;
    TArray<FGameplayMessageListenerHandle> listenerHandles;   // the context montage subscriptions
    TArray<FAwakenFanOutHandle> fanOutHandles;               // FIX-9: cosmetic and hold messages, keyed by this pawn
    UPROPERTY(Transient) TObjectPtr<UDA_ContextMontageMapping> contextMapping;
    // The climb set is kept after a climb ends until the dismount has started (Step 12 item 6).
    bool isWaitingForMount = false;
    // OPT-ANI-002 (FIX-11): found once instead of searched every update on every machine.
    TWeakObjectPtr<class UCarryComponent> cachedCarry;
    bool hasLookTargetSource = false;
    FGameplayTag lastClimbKind;   // OPT-ANI-003: the climb set is refreshed only when the kind changes
    float lastBodyYaw = 0.0f;
};
