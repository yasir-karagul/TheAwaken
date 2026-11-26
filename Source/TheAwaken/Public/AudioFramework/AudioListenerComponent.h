#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "AudioListenerComponent.generated.h"

class APawn;

// What needs the local player's pawn: the shelter value, the danger estimate and the water closeness (Doc R09 2).
// AAwakenPlayerController::BeginPlay creates it with NewObject and RegisterComponent on local controllers only.
// It is also the only object that exists once per local player, so it pushes and pops the mixes that follow the
// player's own state (Sheltered, Underwater, Downed) and owns the one sampler that the zones and the music need (Step 11).
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UAudioListenerComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UAudioListenerComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Query. 0 to 1, after hysteresis and the minimum hold time (Doc R09 3.8).
    UFUNCTION(BlueprintPure, Category = "Audio")
    float getDanger() const{
        return danger;
    }

    // Query. 0 to 1. The local player's own shelter value, owner only (Doc B14 3.7).
    UFUNCTION(BlueprintPure, Category = "Audio")
    float getShelter() const{
        return shelter;
    }

    // Commands. The states that other frameworks will report when they exist (Downed from B02, diving from R07).
    // They are public so the dev commands of Step 15 can drive them today.
    void setMixState(const FGameplayTag& mixTag, bool isActive);

    // The pure part of the estimate, so a tier 1 test can run it with no world.
    static float computeDangerScore(const TArray<FS_DangerSample>& samples, float fullScore, float awareFactor);

    // Command. The dev override of Step 15: the danger value is forced while it is set. An optional, so "not forced" is not a magic number.
    void setForcedDanger(TOptional<float> value);

    // Query. For the debug view.
    bool isDangerForced() const{
        return forcedDanger.IsSet();
    }

    // Query. Where the local player looks from, which is where the audio listener is (GetPlayerViewPoint on the owning APlayerController).
    FVector getViewLocation() const;

private:
    void sample();
    void sampleShelter(APawn* pawn);
    void sampleDanger(APawn* pawn);
    void sampleWater(APawn* pawn);
    void sampleZones(const FVector& location);

    FTimerHandle sampleTimer;
    float danger = 0.0f;
    float shelter = 0.0f;
    bool isDangerActive = false;       // the gate of dangerEnter and dangerExit
    double dangerHoldUntil = 0.0;      // real time
    TOptional<float> forcedDanger;     // Step 15
    TMap<FGameplayTag, FS_SoundHandle> heldMixes;
};
