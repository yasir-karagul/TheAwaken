#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"
#include "BreathComponent.generated.h"

class UAwakenMovementComponent;
class UCombatComponent;
class UDA_MovementTuning;

// PROPOSED (guide, problem 12): the breath counter of a diver (amendments A85, A112). The host owns it; the state replicates to the owner
// only and the owner derives the value (Doc02 8). Runtime state, never saved; real-time timers (Doc02 19.4).
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBreathComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UBreathComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Seconds of breath left, on the host and the owner.
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") float currentBreath() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Character") const FS_BreathState& getBreathState() const{
        return state;
    }
    // The one open point (problem 17): how the game knows the player has the diving tool. A one-function change.
    bool hasBreathExtension() const;

    // Host. Dive started / ended (the movement component's state change calls these).
    void startDive();
    void endDive();
    // Host, dev command and tests: breath left is `seconds` from now (a diver keeps draining from there).
    void setBreathForTest(float seconds);
    void setTuningForTest(UDA_MovementTuning* newTuning);
    // Tests: the drowning tick, without waiting for the timer.
    void drownTickForTest();

protected:
    void handleStateChanged(E_LocomotionState oldState, E_LocomotionState newState);
    void onBreathOut();
    void onDrowningTick();
    void onRefilled();
    void startDraining(float fromValue);
    double now() const;

    UPROPERTY(Replicated) FS_BreathState state;
    UPROPERTY(Transient) TObjectPtr<UDA_MovementTuning> tuning;
    UPROPERTY(Transient) TObjectPtr<UCombatComponent> combat;
    TWeakObjectPtr<UAwakenMovementComponent> movement;
    FDelegateHandle stateHandle;
    FTimerHandle breathOutTimer;
    FTimerHandle drowningTimer;
    FTimerHandle refillTimer;
    mutable bool hasLoggedExtension = false;
};
