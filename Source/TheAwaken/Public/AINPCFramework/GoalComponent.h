// Public/AINPCFramework/GoalComponent.h
// Doc B12 3.10, 3.11, 3.4, 3.14; guide Steps 10, 12, 13 (fear) and 19. Server logic on the pawn.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "GoalComponent.generated.h"

class ABaseAICharacter;
class ABaseAIController;
class APlayerState;
class UDA_DutyDefinition;
class UDA_NPCProfile;
struct FS_CinematicSceneMessage;
struct FS_TimePhaseChangedMessage;

// PROPOSED (guide, Step 13 item 1): fear, a separate axis from health, aggression and morale (3.4). Owned by UGoalComponent.
UCLASS()
class THEAWAKEN_API UFearState : public UObject{
    GENERATED_BODY()

public:
    void initialize(const UDA_NPCProfile* newProfile);
    // A source was felt now (a faction seen, a damage type, AI.Fear.*). Ignored for a fearless profile or a source the profile does not list.
    void addSource(const FGameplayTag& sourceTag, float nowSeconds);
    // A direct increase (a panic outcome of the group, 3.7).
    void addFear(float amount, float nowSeconds);
    // The fear value now: every active source's weight, decayed linearly over fearSourceSeconds.
    float getFearValue(float nowSeconds) const;
    // A strong enough fear reaction wins over the table response (3.4, 3.11). The warning's faction counts as a source too.
    E_ThreatResponse applyReaction(E_ThreatResponse response, const FS_ThreatWarning& warning, float nowSeconds) const;
    // The strongest active reaction and its source (debug).
    E_FearReaction getStrongestReaction(float nowSeconds, FGameplayTag& outSource) const;

private:
    static int32 reactionStrength(E_FearReaction reaction);

    UPROPERTY() TObjectPtr<const UDA_NPCProfile> profile;
    TMap<FGameplayTag, float> sourceFeltAt;   // source -> world seconds it was last felt
    float extraFear = 0.0f;
    float extraFearAt = 0.0f;
};

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UGoalComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UGoalComponent();

    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Server, once, from ABaseAICharacter::initializeFromProfile. dutyTag empty = the profile's defaultDuty.
    void initialize(const UDA_NPCProfile& profile, const FGameplayTag& dutyTag);

    // ---- duties (3.10, Step 10) ----
    // Server. Links the duty's subtree into AI.Duty.Current and re-enters the Duty state. Empty tag = accepted; else the refusal reason.
    FGameplayTag setDuty(const FGameplayTag& dutyTag);
    const FGameplayTag& getCurrentDuty() const{
        return currentDuty;
    }
    const UDA_DutyDefinition* findDutyDefinition(const FGameplayTag& dutyTag) const;
    // Duty progress a duty subtree resumes from "where appropriate" (3.10).
    int32 dutyProgressIndex = 0;
    FVector dutySpot = FVector::ZeroVector;

    // ---- interruptions (3.10) ----
    void pushInterruption(const FGameplayTag& stateTag);
    void popInterruption(const FGameplayTag& stateTag);
    const TArray<FGameplayTag>& getInterruptions() const{
        return interruptions;
    }

    // ---- orders (3.5, Doc02 19.6, problem 20) ----
    // Host-validated. Empty tag = accepted; else the refusal reason (nothing changes).
    FGameplayTag requestOrder(APlayerState* orderingPlayer, FGameplayTag dutyTag);
    void clearOrder(bool revertToStandby);
    const FGameplayTag& getOrderTag() const{
        return orderTag;
    }
    APlayerState* getOrderingPlayer() const;
    const FString& getOrderingPlayerIdentity() const{
        return orderingPlayerIdentity;
    }
    const FVector& getBasePost() const{
        return basePost;
    }
    void setBasePost(const FVector& location){
        basePost = location;
    }
    // Step 23: restore the order of a friendly NPC from its record. The player is found by identity; one that is not connected = "has left".
    void restoreOrder(const FGameplayTag& savedOrder, const FString& savedIdentity, const FGameplayTag& savedDuty);
    // Problem 50 (public for tests and the dev command): the Follow check of one interval.
    void checkFollow();

    // ---- scene hand-off (problem 35) ----
    void suspendForScene();
    void resumeAfterScene();
    int32 getSceneControlCount() const{
        return sceneControlCount;
    }

    // ---- threat evaluation (3.11, §9, Step 12) ----
    E_ThreatResponse evaluateThreatResponse(const FS_ThreatWarning& warning) const;
    FGameplayTag getSituationTag() const;
    // Builds a warning from this NPC's own memory of its target (3.3) and sends it to its group and nearby friendly NPCs.
    int32 broadcastThreatWarning();
    // Delivers one warning: the receiver runs its own evaluation (a warning is information, not a command).
    void receiveThreatWarning(const FS_ThreatWarning& warning);
    E_ThreatResponse getLastResponse() const{
        return lastResponse;
    }
    UFearState* getFearState() const{
        return fear;
    }

    // ---- activity window (3.14, Step 19) ----
    bool isInActivityWindow() const;
    void applyTimePhase(bool isDay);

private:
    ABaseAICharacter* getCharacter() const;
    ABaseAIController* getAIController() const;
    void startFollowWatch();
    void stopFollowWatch();
    void registerSceneListeners();
    void unregisterListeners();
    void onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void onTimePhaseChanged(FGameplayTag channel, const FS_TimePhaseChangedMessage& message);

    UPROPERTY(VisibleInstanceOnly, Category = "Awaken|AI") FGameplayTag currentDuty;
    UPROPERTY(VisibleInstanceOnly, Category = "Awaken|AI") FGameplayTag orderTag;
    UPROPERTY() TWeakObjectPtr<APlayerState> orderingPlayerRef;
    UPROPERTY(VisibleInstanceOnly, Category = "Awaken|AI") FString orderingPlayerIdentity;
    UPROPERTY(VisibleInstanceOnly, Category = "Awaken|AI") FVector basePost = FVector::ZeroVector;
    UPROPERTY() TArray<FGameplayTag> interruptions;
    UPROPERTY() TObjectPtr<UFearState> fear;
    UPROPERTY() TObjectPtr<const UDA_NPCProfile> profileRef;

    int32 sceneControlCount = 0;
    FGameplayTag dutyBeforeScene;
    FGameplayTag sceneTagHeld;
    TWeakObjectPtr<APlayerState> scenePlayerHeld;
    bool isDayNow = true;
    mutable E_ThreatResponse lastResponse = E_ThreatResponse::Ignore;
    FTimerHandle followTimer;
    FGameplayMessageListenerHandle sceneStartedHandle;
    FGameplayMessageListenerHandle sceneEndedHandle;
    FGameplayMessageListenerHandle phaseHandle;
};
