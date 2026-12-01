// Public/AINPCFramework/BaseAIController.h
// Doc B12 §2, 3.11, §14; guide Steps 4 and 18. The decision owner: engine perception, the StateTree, perception records and memory. Exists
// only on the server (bWantsPlayerState stays false: NPCs have no PlayerState). The hold set is the only code that pauses the tree (problem 57).
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "GameplayTagContainer.h"
#include "StructUtils/StructView.h"
#include "StateTreeReference.h"
#include "BaseAIController.generated.h"

class ABaseAICharacter;
class UAIMemoryComponent;
class UAIPerceptionComponent;
class UPerceptionComponent;
class UStateTreeAIComponent;

UCLASS()
class THEAWAKEN_API ABaseAIController : public AAIController{
    GENERATED_BODY()

public:
    ABaseAIController(const FObjectInitializer& objectInitializer);

    virtual void OnPossess(APawn* inPawn) override;
    virtual void OnUnPossess() override;
    // Engine name (IGenericTeamAgentInterface): answers from the faction system, so EQS and attitude filters agree with B12.
    virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& other) const override;

    // Step 4 item 7: configures the senses, sets the StateTree and starts it. Exactly once (behaviorStarted).
    void startBehavior();
    void stopBehavior(const FString& reason);
    bool isBehaviorStarted() const{
        return behaviorStarted;
    }

    // ---- the hold set (problems 37, 57) ----
    void addHold(const FGameplayTag& reasonTag);
    void removeHold(const FGameplayTag& reasonTag);
    bool hasHold(const FGameplayTag& reasonTag) const{
        return holdReasons.Contains(reasonTag);
    }
    bool isHeld() const{
        return holdReasons.Num() > 0;
    }
    const TSet<FGameplayTag>& getHoldReasons() const{
        return holdReasons;
    }

    // ---- the StateTree (Step 11) ----
    void sendEvent(const FGameplayTag& eventTag, FConstStructView payload = FConstStructView());
    // Problem 34: links a subtree into the linked-asset state with this tag (AI.Duty.Current, AI.Combat.Current).
    void linkSubtree(const FGameplayTag& stateTag, const FStateTreeReference& subtree);
    // Step 18: the tier's tick interval (0 = every frame).
    void setTreeTickInterval(float seconds);
    // Step 17: plan the current move again.
    void replanPath();

    ABaseAICharacter* getAICharacter() const{
        return aiCharacter;
    }
    UStateTreeAIComponent* getStateTreeComponent() const{
        return stateTree;
    }
    UAIPerceptionComponent* getEnginePerception() const{
        return enginePerception;
    }
    UPerceptionComponent* getAwakenPerception() const{
        return awakenPerception;
    }
    UAIMemoryComponent* getMemory() const{
        return memory;
    }

private:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UAIPerceptionComponent> enginePerception;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UStateTreeAIComponent> stateTree;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UPerceptionComponent> awakenPerception;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|AI") TObjectPtr<UAIMemoryComponent> memory;
    UPROPERTY() TObjectPtr<ABaseAICharacter> aiCharacter;

    TSet<FGameplayTag> holdReasons;
    bool behaviorStarted = false;
    bool treeRunning = false;
};
