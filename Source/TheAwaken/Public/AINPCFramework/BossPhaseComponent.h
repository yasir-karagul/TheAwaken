// Public/AINPCFramework/BossPhaseComponent.h
// PROPOSED (guide, problem 33). Doc B12 3.15, guide Step 20. A boss changes phase on configurable triggers, never a fixed health percentage
// by default. Added at init when the profile names bossPhases.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/04Delegates/D_AINPCFramework.h"
#include "BossPhaseComponent.generated.h"

class UDA_BossPhaseDefinition;

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBossPhaseComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UBossPhaseComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Server.
    void initialize(const UDA_BossPhaseDefinition* definition);
    int32 getCurrentPhase() const{
        return currentPhase;
    }
    int32 getPhaseCount() const;
    // Server: enters the phase (capabilities, commands, subtree, messages, cosmetic event).
    void setPhase(int32 newPhase);

    // ---- triggers (all event driven) ----
    void onOwnerDamaged();                                   // HealthBelowFraction
    void onStructureRemoved(const FGameplayTagContainer& pieceTags);   // StructureDestroyed
    void onAllyLost();                                       // AlliesLost
    // EnvironmentTag and GameplayMessage: the tag that fired (a Time.Phase.* tag, a weather tag, or a channel the designer named).
    void notifyTrigger(const FGameplayTag& tag);
    // The capabilities added by phases entered so far.
    const FGameplayTagContainer& getAddedCapabilities() const{
        return addedCapabilities;
    }
    const FGameplayTagContainer& getExtraCommands() const{
        return extraCommands;
    }

    FD_BossPhaseChanged onPhaseChanged;

private:
    UFUNCTION() void OnRep_currentPhase();
    void evaluateNextPhase();
    void startPhaseTimer();
    void onPhaseTimer();

    UPROPERTY(ReplicatedUsing = OnRep_currentPhase, VisibleInstanceOnly, Category = "Awaken|AI") int32 currentPhase = 0;
    UPROPERTY() TObjectPtr<const UDA_BossPhaseDefinition> definitionRef;
    FGameplayTagContainer addedCapabilities;
    FGameplayTagContainer extraCommands;
    TSet<int32> firedTriggerIndices;   // of the next phase
    int32 alliesLost = 0;
    bool phaseTimerExpired = false;
    FTimerHandle phaseTimer;
};
