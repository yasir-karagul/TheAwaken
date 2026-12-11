// Public/AINPCFramework/BaseAICharacter.h
// PROPOSED (guide, problem 2). The pawn every AI-driven character uses: enemy, wildlife and friendly NPC. Doc R16's ANPC_Base derives from it.
// Everything another framework must find from the actor, and everything saved or replicated, lives here or on its components (problem 3).
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AudioFramework/03Interfaces/BPI_AudioDangerSource.h"
#include "CarryEncumbranceFramework/03Interfaces/BPI_CarryableActor.h"
#include "SpawnFramework/03Interfaces/BPI_SpawnLifecycle.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AINPCFramework/04Delegates/D_AINPCFramework.h"
#include "BaseAICharacter.generated.h"

class ABaseAIController;
class UAbilitySystemComponent;
class UAS_CoreVitals;
class UBossPhaseComponent;
class UCarryComponent;
class UCombatComponent;
class UDA_NPCProfile;
class UFactionComponent;
class UGoalComponent;
class UGroupComponent;
class UWeaponSelectionComponent;
class UWoundedComponent;
struct FS_GameFlowEmptyMessage;

UCLASS(Blueprintable)
class THEAWAKEN_API ABaseAICharacter : public ACharacter, public IAbilitySystemInterface, public IBPI_AudioDangerSource, public IBPI_CarryableActor,
                                       public IBPI_SpawnLifecycle{
    GENERATED_BODY()

public:
    ABaseAICharacter(const FObjectInitializer& objectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
#if WITH_EDITOR
    virtual void PostDuplicate(bool bDuplicateForPIE) override;
    virtual void PostEditImport() override;
    virtual void OnConstruction(const FTransform& transform) override;
#endif

    // ---- IBPI_AudioDangerSource (R09 3.8, 3.11a) ----
    virtual E_AudioDangerLevel getDangerLevel_Implementation() const override;
    virtual float getDangerWeight_Implementation() const override;

    // ---- IBPI_CarryableActor (B07, problem 24): the wounded ally ----
    virtual int32 getCarrySlotCost_Implementation() override;
    virtual FName getCarryLabel_Implementation() override;
    virtual void onCarryBegan_Implementation(AActor* carrier) override;
    virtual void onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason) override;

    // ---- IBPI_SpawnLifecycle (Doc R14 §4, the R14 guide's Step 18) ----
    virtual void onPreSpawn_Implementation(const FS_NPCSpawnContext& context, UDA_NPCProfile* newProfile) override;
    virtual void onPostSpawn_Implementation(const FS_NPCSpawnContext& context) override;
    virtual void onPreDespawn_Implementation(E_SpawnDespawnReason reason) override;

    // ---- initialization (Step 4, problem 52) ----
    // R14's pre-spawn call (and Awaken.AI.SpawnTest): set before FinishSpawning of a SpawnActorDeferred.
    void prepareSpawn(UDA_NPCProfile* newProfile, const FS_NPCSpawnContext& context);
    // R14's post-spawn call: forwards to initializeFromProfile.
    void initializeFromSpawn(const FS_NPCSpawnContext& context);
    // Server, once.
    void initializeFromProfile(const FS_NPCSpawnContext& context);
    // R16's ANPC_Base answers false for a story-only NPC when quests are off.
    virtual bool shouldExistInWorld() const{
        return true;
    }
    // Called first by handleDeath (host). Empty here; R16's ANPC_Base ends its conversation with NPCDied (R16 guide problem 10).
    virtual void onDeathConfirmed(AActor* instigator){
    }
    // True when a subclass runs the scene hand-off itself (R16's ANPC_Base): UGoalComponent's listener then steps aside (R16 guide problem 30).
    virtual bool ownsSceneHandOff() const{
        return false;
    }
    // Server: B12's death bookkeeping (Step 4 item 9), from UAIServices' one Combat.Death listener.
    void handleDeath(AActor* instigator);

    // ---- state ----
    UDA_NPCProfile* getProfile() const{
        return profile;
    }
    const FGuid& getNpcId() const{
        return npcId;
    }
    FName getZoneId() const{
        return zoneId;
    }
    bool isAIInitialized() const{
        return isInitialized;
    }
    // D6 / FIX-21: set by the simulation tier. A far AI's footstep notifies play nothing and trace nothing.
    void setFootstepsAllowed(bool allowed){
        footstepsAllowed = allowed;
    }
    bool areFootstepsAllowed() const{
        return footstepsAllowed;
    }

    bool isDeadNow() const{
        return isDead;
    }
    bool isSpawnPendingNow() const{
        return isSpawnPending;
    }
    float getAppliedHealthMultiplier() const{
        return appliedHealthMultiplier;
    }
    void setAppliedHealthMultiplier(float multiplier){
        appliedHealthMultiplier = multiplier;
    }
    bool isHostileToPlayersNow() const;
    bool isFriendlyToPlayersNow() const;

    // Server: mirrors an AI.State.* / AI.Duty.* tag on the ASC as a replicated loose tag (TagOnly, the Carry pattern).
    void setStateTag(const FGameplayTag& tag, bool present);
    // Any machine: the mirrored tag is present (R16 reads AI.State.Suspended and the threat states on clients).
    bool hasStateTag(const FGameplayTag& tag) const;
    // Server: only when the value changes. The host raises onEnemyAwareStateChanged directly (a listen server gets no OnRep).
    void setEnemyAwareState(E_EnemyAwareState newState);
    E_EnemyAwareState getEnemyAwareState() const{
        return enemyAwareState;
    }
    // Step 9 item 2: Fighting while a combat task runs.
    void setFighting(bool fighting);
    // Step 19: hidden outside the activity window (invisibleAtDay / invisibleAtNight).
    void setPhaseHidden(bool hidden);
    bool isPhaseHiddenNow() const{
        return isPhaseHidden;
    }

    // ---- components ----
    UAS_CoreVitals* getCoreVitals() const{
        return coreVitals;
    }
    UCombatComponent* getCombat() const{
        return combat;
    }
    UFactionComponent* getFaction() const{
        return faction;
    }
    UGoalComponent* getGoal() const{
        return goal;
    }
    UWoundedComponent* getWounded() const{
        return wounded;
    }
    UWeaponSelectionComponent* getWeaponSelection() const{
        return weaponSelection;
    }
    UCarryComponent* getCarry() const{
        return carry;
    }
    UGroupComponent* getGroup() const;
    UBossPhaseComponent* getBossPhases() const;
    ABaseAIController* getAIController() const;

    FD_EnemyAwareStateChanged onEnemyAwareStateChanged;

    // ---- level data ----
    // Problem 4: kind 1 (editor-assigned) for placed actors, kind 2 (assigned at creation) for spawned ones. R16's NPCId is this field.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Replicated, Category = "Awaken|AI") FGuid npcId;
    // Placed actors set it in the level; spawned ones get it from R14 before FinishSpawning.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Awaken|AI") TObjectPtr<UDA_NPCProfile> profile;
    // The zone a placed resident belongs to (read by the zone bake, Step 21). None = the zone whose box contains it.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|AI") FName zoneId;
    // PROPOSED (guide, Step 13 item 2): a placed group member's group and role.
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|AI") FName groupId;
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Awaken|AI", meta = (Categories = "AI.Role")) FGameplayTag groupRole;

private:
    UFUNCTION() void OnRep_enemyAwareState();
    UFUNCTION() void OnRep_isPhaseHidden();
    void applyPhaseHidden();
    void waitForWorldRestored();
    void onWorldRestored(FGameplayTag channel, const FS_GameFlowEmptyMessage& message);
    void stopWaitingForWorldRestored();
    void writeFriendlyRecordOnLeave(EEndPlayReason::Type endPlayReason);

    UPROPERTY(ReplicatedUsing = OnRep_enemyAwareState, VisibleInstanceOnly, Category = "Awaken|AI") E_EnemyAwareState enemyAwareState = E_EnemyAwareState::Idle;
    UPROPERTY(ReplicatedUsing = OnRep_isPhaseHidden, VisibleInstanceOnly, Category = "Awaken|AI") bool isPhaseHidden = false;

    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UAbilitySystemComponent> abilitySystem;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UAS_CoreVitals> coreVitals;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UCombatComponent> combat;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UFactionComponent> faction;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UGoalComponent> goal;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UWoundedComponent> wounded;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UWeaponSelectionComponent> weaponSelection;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UCarryComponent> carry;

    float appliedHealthMultiplier = 1.0f;   // server only (Step 22)
    bool isSpawnPending = false;             // server only
    bool isInitialized = false;
    bool isDead = false;
    bool footstepsAllowed = true;   // D6: from the simulation tier
    bool isFighting = false;
    int32 guardPointIndex = INDEX_NONE;
    FGameplayMessageListenerHandle worldRestoredHandle;
};
