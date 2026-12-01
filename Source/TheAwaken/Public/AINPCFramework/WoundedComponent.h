// Public/AINPCFramework/WoundedComponent.h
// Doc B12 3.9, 3.21; guide Step 16. NPC Wounded is its own state model, never the player's Downed.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AINPCFramework/04Delegates/D_AINPCFramework.h"
#include "WoundedComponent.generated.h"

class UDA_NPCProfile;

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UWoundedComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UWoundedComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    void initialize(const UDA_NPCProfile& profile);

    // Server: on every Combat.DamageApplied of the owner and on every heal.
    void evaluateFromHealth();
    // Server, §9.
    void enterWoundedState(E_NPCWoundedState newState);
    // Server: Combat.Death only.
    void setDead();
    E_NPCWoundedState getWoundedState() const{
        return woundedState;
    }
    bool isAtLeast(E_NPCWoundedState state) const{
        return woundedState >= state;
    }

    // ---- recovery (3.9) ----
    // Server, §9: starts the recovery timer when the profile allows it.
    void attemptRecovery();
    void finishRecovery();

    // ---- Essential (3.21) ----
    // Server: damage dealt or taken, or a hostile aware of this NPC within the nearby distance, restarts the hour.
    void noteCombat();
    // Server: the check of Time.HourChanged, Time.SkipEnded and a stream-in.
    void checkEssentialRecovery();
    bool isEssentialRecoveryDue(int64 nowGameTime) const;
    int64 getEssentialFloorSinceGameTime() const{
        return essentialFloorSinceGameTime;
    }
    void setEssentialFloorSinceGameTime(int64 gameTime){
        essentialFloorSinceGameTime = gameTime;
    }

    // ---- carry (problem 24) ----
    bool isCarryable() const;

    FD_WoundedStateChanged onWoundedStateChanged;

private:
    UFUNCTION() void OnRep_woundedState(E_NPCWoundedState previous);
    float getHealthFraction() const;
    bool isAtFloor() const;
    void startEssentialWatch();

    UPROPERTY(ReplicatedUsing = OnRep_woundedState, VisibleInstanceOnly, Category = "Awaken|AI") E_NPCWoundedState woundedState = E_NPCWoundedState::Healthy;
    UPROPERTY() TArray<FS_WoundedThreshold> thresholds;
    UPROPERTY() TObjectPtr<const UDA_NPCProfile> profileRef;
    int64 essentialFloorSinceGameTime = -1;
    double lastDamageSeconds = -1.0;
    double recoveryStartedSeconds = -1.0;
    FTimerHandle recoveryTimer;
};
