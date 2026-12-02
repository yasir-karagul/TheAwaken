// Public/NPCFramework/NPCAmbientVoiceComponent.h
// Doc R16 3.5 and the R16 guide Step 8 item 2. On every ANPC_Base, on every machine, never replicated: each machine decides its own barks (§5).
// One timer, never a tick (Doc02 §5). Dialogue lines and combat reactions call Audio directly and are never gated here (3.5).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "NPCAmbientVoiceComponent.generated.h"

class ANPC_Base;
class UDA_NPCProfile;

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UNPCAmbientVoiceComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UNPCAmbientVoiceComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // One attempt now, through every check (the timer, Awaken.NPC.Bark and BarkStorm). Returns the first refusal, or an empty tag.
    FGameplayTag attemptBark();

    // Step 8 item 3.1. False with NotEligibleToSpeak when any rule fails.
    bool isEligible(const ANPC_Base& npc, const UDA_NPCProfile& profile, FGameplayTag& failReason) const;

    // Stops for good (the NPC died or left, Step 8 item 6).
    void stopBarks();

    float getSecondsUntilNextAttempt() const;
    const FGameplayTag& getLastResult() const{
        return lastResult;
    }
    int32 getBarkCount() const{
        return barkCount;
    }
    bool isRunning() const{
        return !isStopped;
    }

protected:
    // §4: called only by the component itself.
    FGameplayTag requestAmbientVoice(const FGameplayTag& voiceLineTag);

private:
    void scheduleNext(float seconds);
    void onTimer();

    FTimerHandle timer;
    FGameplayTag lastResult;
    int32 barkCount = 0;
    bool isStopped = false;
};
