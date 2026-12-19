// Public/GameFrameworkClassTable/AwakenPlayerState.h
#pragma once
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "TimeFramework/03Interfaces/BPI_SleepEligibility.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
#include "AwakenPlayerState.generated.h"

class UAbilitySystemComponent;
class UAS_CoreVitals;
class USurvivalMeterComponent;
class UEquipmentComponent;
class UPlayerInventoryComponent;
class UInventoryRequestComponent;
class UContainerViewComponent;
class UGameFlowPositionSaveParticipant;
class UPlayerIdentityComponent;
class UCinematicSaveParticipant;
class UDA_CharacterMeshPool;
class USurvivalSaveParticipant;
class UVitalsSaveParticipant;
class UGameplayAbility;
class UVitalsRegenComponent;
class UDA_AbilityLoadout;
class UDA_ActionDefinition;
class UDA_CoreVitalsDefinition;
class UPlayerLifeComponent;
class UPlayerMapPositionComponent;

UCLASS()
class THEAWAKEN_API AAwakenPlayerState : public APlayerState, public IAbilitySystemInterface, public IBPI_SavePlayerSubject, public IBPI_SleepEligibility, public IBPI_OpeningSceneState{
    GENERATED_BODY()
public:
    AAwakenPlayerState();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION()
    void OnRep_cosmeticMeshIndex();
    // Doc R07 guide Step 4: the host picks a random mesh when the player joins. Players may share one; never saved.
    void assignRandomMesh(const UDA_CharacterMeshPool* pool);
    // Dev command Awaken.Character.SetMesh. Host.
    bool setCosmeticMeshIndex(int32 index, const UDA_CharacterMeshPool* pool);

    UPROPERTY(ReplicatedUsing=OnRep_cosmeticMeshIndex)
    int32 cosmeticMeshIndex = 0;

    UPlayerIdentityComponent* getIdentityComponent() const{
        return playerIdentity;
    }

    // ---- Stats framework (Doc R08) and Ability & Action framework (Doc R04) ----
    UPROPERTY(EditDefaultsOnly, Category="Awaken|Stats")
    TObjectPtr<UDA_CoreVitalsDefinition> coreVitalsDefinition;

    UPROPERTY(EditDefaultsOnly, Category="Awaken|Ability")
    TObjectPtr<UDA_AbilityLoadout> abilityLoadout;

    // Index R04-R08-IG31: Dodge and Block are not in the player's loadout. Awaken.Action.Grant looks here after the player's loadout.
    // Point it at your enemy loadout, or at one that lists Dodge and Block.
    UPROPERTY(EditDefaultsOnly, Category="Awaken|Ability")
    TObjectPtr<UDA_AbilityLoadout> devGrantLoadout;

    // A3 step 4. Grants the loadout once, so a respawned pawn does not grant twice. Server only.
    void grantLoadoutOnce();
    // A5 step 1. Called on the host for every Progression.UnlockGranted message (BeginPlay registers the listener). Server only.
    void onUnlockGranted(const FGameplayTag& unlockTag);
    // Dev command helper: grants one action from the loadout (including unlock-gated ones) or from devGrantLoadout.
    bool grantAction(const FGameplayTag& actionTag);
    const UDA_ActionDefinition* findDefinitionByTag(const FGameplayTag& actionTag) const;

    // Doc B02 (CD1): forward to the life component, so every reader keeps working.
    E_PlayerLifeState getLifeState() const;
    void setLifeState(E_PlayerLifeState newState);

    // Doc B02 (CD1): the life state lives here; getLifeState / setLifeState forward to it.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPlayerLifeComponent> life;

    // Doc B02 CP4.2: the side effects of a life-state change that belong to the Class Table's PlayerState.
    UFUNCTION()
    void handleLifeStateChanged(E_PlayerLifeState previousState, E_PlayerLifeState newState);

    // ---- IBPI_SavePlayerSubject (Save guide, Step 5): what Save reads to key and name a Character file. ----
    virtual FString getPlayerIdentity_Implementation() const override;
    virtual void getLinkedPlayerIds_Implementation(TArray<FString>& linkedIds) const override;
    virtual FGuid getCharacterId_Implementation() const override;
    virtual FGuid getHeldBagId_Implementation() const override;
    virtual void setCharacterId_Implementation(FGuid newCharacterId) override;

    // ---- IBPI_SleepEligibility (Time guide, 11.1): the one adapter through which Doc R12 judges a player. ----
    virtual E_SleepCountState getSleepCountState_Implementation() override;
    virtual bool canRegisterToSleep_Implementation() override;
    virtual bool hasAwareHostileNearby_Implementation() override;
    virtual bool hasAwareHostileNear_Implementation(FVector location) override;

    // ---- IBPI_OpeningSceneState (Cinematic guide, Step 9d, Doc R17 section 6): read by the Cinematic framework and its save participant. ----
    virtual bool getOpeningSceneDone_Implementation() const override;
    virtual void setOpeningSceneDone_Implementation(bool done) override;

private:
    void bindGatingEvents();
    void onBlockingTagChanged(const FGameplayTag tag, int32 count);
    void onIncapacitatedChanged(const FGameplayTag tag, int32 count);
    void onCurrentStaminaChanged(const FOnAttributeChangeData& data);
    void onAbilityFailed(const UGameplayAbility* ability, const FGameplayTagContainer& reason);

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UAbilitySystemComponent> abilitySystem;

    UPROPERTY()
    TObjectPtr<UAS_CoreVitals> coreVitals;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UVitalsRegenComponent> vitalsRegen;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalMeterComponent> survivalMeters;

    // Doc B03 section 11, Doc R13 3.3: the Character-scope participant that saves the survival meters, the illness sources and the blood.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalSaveParticipant> survivalSave;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UVitalsSaveParticipant> vitalsSave;   // K9

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UEquipmentComponent> equipment;

    // Doc R01 (guide S4, S12 handoff to B19): the bag, hotbar and hold slots; the request door; the open-container view.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPlayerInventoryComponent> inventory;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInventoryRequestComponent> inventoryRequests;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UContainerViewComponent> containerView;

    // Doc R17 section 6, Doc R13 3.10: saves openingSceneDone in the Character file.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCinematicSaveParticipant> cinematicSave;

    // Doc B06: the Character-scope participant that saves where the player stands. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UGameFlowPositionSaveParticipant> positionSave;

    // Doc B05 step 7: the platform identity (primary id) is written once by the handshake. It is the key of the Character save, not saved itself.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPlayerIdentityComponent> playerIdentity;

    // Step 7.13: where this player stands, replicated to everyone, for the minimap of the other players. Map hint only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPlayerMapPositionComponent> mapPosition;

    // Doc R13 3.10: a new unique id per character. Save writes it through setCharacterId (beginCharacterRestore) and stores it in the Character file header.
    UPROPERTY(Replicated)
    FGuid characterId;

    // Doc R01 sets this when a bag is held; invalid means Bagless. Server only, not replicated.
    UPROPERTY()
    FGuid heldBagId;

    // Doc R17 section 6. Host only, not replicated. Saved by UCinematicSaveParticipant. A missing flag reads as false, so the opening scene plays.
    UPROPERTY()
    bool openingSceneDone = false;

    bool abilitiesGranted = false;
    // The host-side listener of Progression.UnlockGranted. Registered in BeginPlay on the authority, released in EndPlay.
    FGameplayMessageListenerHandle progressionListener;
    FGameplayTagContainer cancelOnBlockTags;
    FGameplayTagContainer cancelOnIncapacitatedTags;
};