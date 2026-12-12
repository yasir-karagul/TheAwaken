// Public/AINPCFramework/AIMemoryComponent.h
// Doc B12 3.3, guide Step 7. An NPC knows only what it perceived, with a confidence that decays. Acquiring and losing a target is one rule in
// one place. On the controller, server only. Decay is computed when read; one short timer per component removes dead records (Doc02 §5).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AIMemoryComponent.generated.h"

class ABaseAICharacter;
class ABaseAIController;

UCLASS(ClassGroup = (Awaken))
class THEAWAKEN_API UAIMemoryComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UAIMemoryComponent();

    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Refreshes the existing record of that subject and type (or the subjectless noise near it) instead of adding a second one.
    void writeRecord(const FS_PerceptionRecord& record, E_FactionRelationship relation);
    // Step 15 item 7: an attacker the NPC did not see becomes a located Enemy record with low confidence.
    void noteDamagedBy(AActor* instigator);
    bool hasRecordOf(const AActor* subject) const;
    const FS_PerceptionRecord* findRecord(const AActor* subject, const FGameplayTag& recordTypeTag) const;
    float getCurrentConfidence(const FS_PerceptionRecord& record) const;
    // S5-F24: a record counts as "detected" while it is at most rememberedDetectionAgeSeconds old (inclusive).
    bool isFreshEnough(const FS_PerceptionRecord& record) const;
    const TArray<FS_PerceptionRecord>& getRecords() const{
        return records;
    }

    // ---- target (Step 7 items 3, 4) ----
    void evaluateTarget();
    AActor* getAcquiredTarget() const{
        return acquiredTarget.Get();
    }
    void acquireTarget(AActor* target);
    void loseTarget(AActor* target);
    // The target died, was destroyed or the unreachable rule gave up on it.
    void forgetSubject(const AActor* subject);
    void giveUpTarget();
    // Tier (Step 18): a tier that does not perceive drops awareness.
    void clearAwareness();
    // SIM-AI-003: on death the memory stops for good: the timer is cleared and no target is picked again, so a corpse never turns Aware.
    void shutDownForDeath();
    // The memory timer interval (the simulation tier sets a longer one for far NPCs).
    void setUpdateInterval(float seconds);
    // One timer step (public for tests): refresh sensed records, drop dead ones, report remembered players, check the target.
    void updateMemory();

private:
    ABaseAIController* getAIController() const;
    ABaseAICharacter* getCharacter() const;
    AActor* pickBestThreat() const;
    bool isLocatedForAcquisition(const FS_PerceptionRecord& record) const;
    void ensureTimer();
    void refreshRemembered();

    UPROPERTY() TArray<FS_PerceptionRecord> records;
    UPROPERTY() TWeakObjectPtr<AActor> acquiredTarget;
    TSet<TWeakObjectPtr<AActor>> rememberedReported;
    float updateInterval = 0.5f;
    bool isTargetGivenUp = false;
    FTimerHandle updateTimer;
};
