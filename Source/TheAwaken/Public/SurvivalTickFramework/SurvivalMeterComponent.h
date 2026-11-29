// Public/SurvivalTickFramework/SurvivalMeterComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "Misc/Optional.h"
#include "TimerManager.h"
#include "CosmeticEventsEnvironmentPresentationFramework/00Enums/E_CosmeticEventsEnvironmentPresentationFramework.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "SurvivalMeterComponent.generated.h"

class APlayerState;
class UAbilitySystemComponent;
class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;
class UShelterComponent;
struct FS_TimeSkipAnnouncedMessage;
struct FS_BloodSplashedMessage;
struct FS_WaterEnteredMessage;
struct FS_WaterExitedMessage;

// Doc B03 4.1. ONE generic component for all meters, on the PlayerState next to the Ability System Component (Doc B03 section 2).
// It owns the four meters, the illness sources and the blood amount. Nothing here runs in Tick: one repeating server timer drives
// the meters (Doc02 5), and everything else is an event.
//   Server: ModifyMeter, RegisterIllnessSource, AddBlood and the timer. Owner client: reads the replicated state (COND_OwnerOnly).
// The three queries IsHungryOrThirsty, HasBlood and IsIll replace the TEMPORARY stub that Doc R08 used (Doc B03 3.8).
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USurvivalMeterComponent : public UActorComponent{
    GENERATED_BODY()
public:
    USurvivalMeterComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Commands, server only ----

    // Eating, drinking, medicine (Doc R01). A positive delta fills Hunger, Thirst and Fatigue and raises Illness; a negative one does the reverse.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void modifyMeter(E_SurvivalMeterType meterType, float delta, FGameplayTag sourceTag);

    // Dev commands and respawn. Sets the value without any rule of the meter.
    void setMeterValue(E_SurvivalMeterType meterType, float value, FGameplayTag sourceTag);

    // 3.4. durationHours <= 0 means no duration (the Cold source follows the world). The same source never stacks with itself:
    // registering it again replaces its rate and resets its time left (Index A100).
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void registerIllnessSource(FGameplayTag sourceTag, float ratePerGameHour, float durationHours);

    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void unregisterIllnessSource(FGameplayTag sourceTag);

    // 3.4, PROPOSED. The one-shot Illness bump of freezing water (Doc B14 3.5). The amount is data.
    void applyImmersion(FGameplayTag sourceTag);

    // 3.7. Called when Combat.BloodSplashed arrives. The amount is held between 0 and the maximum of the tuning asset.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void addBlood(float amount, FGameplayTag sourceTag);

    void setBloodAmount(float amount);

    // 3.2a. Hunger and Thirst after a sleep.
    void applySleepCost();

    // 3.3. Fatigue back to Rested, then the wake regeneration of Doc R08 S9.
    void onSuccessfulSleep();

    // Doc B02 3.2 handoff. Hunger and Thirst are raised to at least this percent of their maximum (never lowered, S2-F16) and the blood is removed. Illness and Fatigue stay.
    void applyRespawnState(float hungerThirstPercent);

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    FS_SurvivalMeterState getMeterState(E_SurvivalMeterType meterType) const;

    const TArray<FS_SurvivalMeterState>& getMeterStates() const{
        return meters;
    }

    // 3.8. Used by Doc R08 for the health regeneration limit.
    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool isHungryOrThirsty() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool isIll() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool hasBlood() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    float getBloodAmount() const;

    // ---- Save (Doc R13). Called by USurvivalSaveParticipant. ----
    bool getSnapshotForSave(FS_SurvivalSaveRecord& record) const;
    bool restoreFromSnapshot(const FS_SurvivalSaveRecord& record);

    // One line with everything. For the log and for Awaken.Survival.Dump.
    FString describe() const;

#if !UE_BUILD_SHIPPING
    // Dev only (Awaken.Survival.Step): runs the meters for this many in-game hours at once.
    void devAdvanceGameHours(float gameHours);
#endif

private:
    // ---- set-up and the timer ----
    void initializeMeters();
    void startStepTimer();
    void stopStepTimer();
    void onStep();

    // ---- the work of one step ----
    void advance(float gameHours, bool tickSourceTimers);
    void advanceBlood(float gameHours);
    void tickIllnessSources(float gameHours);
    void refreshColdSource();
    void evaluateTier(int32 meterIndex);
    void setTier(int32 meterIndex, int32 newTier);
    void applyTierEffect(E_SurvivalMeterType meterType, int32 tier);
    void removeTierEffect(E_SurvivalMeterType meterType);
    void payHpDrain(int32 meterIndex, float gameHours);
    void setBlood(float newAmount, const FGameplayTag& sourceTag);
    void rollBloodIllness();
    void upsertIllnessSource(const FGameplayTag& sourceTag, float ratePerGameHour, bool hasDuration, float durationHours, bool quiet);
    void syncIllnessSourceTags();
    float getBloodWashRate() const;
    void reevaluateRegen() const;

    // ---- listeners (SurvivalMeterComponentInputs.cpp) ----
    void registerListeners();
    void unregisterListeners();
    void onTimeSkipAnnounced(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message);
    void onBloodSplashed(FGameplayTag channel, const FS_BloodSplashedMessage& message);
    void onWaterEntered(FGameplayTag channel, const FS_WaterEnteredMessage& message);
    void onWaterExited(FGameplayTag channel, const FS_WaterExitedMessage& message);

    // ---- replication ----
    UFUNCTION()
    void OnRep_meters(const TArray<FS_SurvivalMeterState>& oldMeters);

    UFUNCTION()
    void OnRep_bloodAmount(float oldAmount);

    // ---- helpers ----
    bool isServer() const;
    bool isOwnerLocal() const;
    bool isFrozen() const;
    bool isMeterActive(E_SurvivalMeterType meterType) const;
    APlayerState* getOwnerState() const;
    UAbilitySystemComponent* getAbilitySystem() const;
    UShelterComponent* findShelter() const;
    UGameplayMessageSubsystem* getMessages() const;
    const UDA_SurvivalMeterDefinition* getDefinition(E_SurvivalMeterType meterType) const;
    const UDA_SurvivalTuning* getTuning() const;
    int32 findMeterIndex(E_SurvivalMeterType meterType) const;
    FString logTag() const;
    void raiseTierChanged(E_SurvivalMeterType meterType, int32 oldTier, int32 newTier) const;
    void raiseBloodChanged() const;

    // Replicated to the owning client only (section 10). The server writes it; the client only reads it.
    UPROPERTY(ReplicatedUsing = OnRep_meters)
    TArray<FS_SurvivalMeterState> meters;

    UPROPERTY(ReplicatedUsing = OnRep_bloodAmount)
    float bloodAmount = 0.0f;

    // Server only.
    TArray<FS_IllnessSource> illnessSources;
    TMap<E_SurvivalMeterType, FActiveGameplayEffectHandle> tierEffectHandles;
    TMap<E_SurvivalMeterType, float> hpDrainRemainder;
    TOptional<E_WaterKind> currentWaterKind;
    bool bloodWasAboveThreshold = false;
    float lastStepSeconds = 0.0f;
    FTimerHandle stepTimer;
    TArray<FGameplayMessageListenerHandle> listenerHandles;
};
