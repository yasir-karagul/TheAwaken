// Public/AINPCFramework/AIStateTreeTasks.h
// Doc B12 §14, guide Step 11. The C++ tasks every B12 tree composes. They run on the server only (the StateTree component lives on the
// controller) and act only through GAS, movement, Combat's requestAttack and B07's carry: no task writes health or inventory.
// Every tree uses UStateTreeAIComponentSchema; bind each task's "character" to the schema's Actor context (the controlled ABaseAICharacter).
// When it is not bound, the task falls back to the controller's pawn.
#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AIStateTreeTasks.generated.h"

class ABaseAICharacter;
struct FStateTreeExecutionContext;

namespace AIStateTree{
    // The character bound in instance data, else the pawn of the controller that owns the tree.
    THEAWAKEN_API ABaseAICharacter* resolveCharacter(const FStateTreeExecutionContext& context, ABaseAICharacter* bound);
}

// ---------------------------------------------------------------------------------------------------------------------------
// Duty, posts, following (Step 10)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT()
struct THEAWAKEN_API FS_AITaskCharacterInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
};

// Nothing itself: marks the linked-asset state as the duty, so the duty subtree runs.
USTRUCT(meta = (DisplayName = "Awaken: Run Duty", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskRunDuty : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskCharacterInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskMoveToPostInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float acceptanceRadiusCm = 100.0f;
};

// Walks to the NPC's basePost, then succeeds.
USTRUCT(meta = (DisplayName = "Awaken: Move To Post", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskMoveToPost : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskMoveToPostInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskFollowPlayerInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float followDistanceCm = 300.0f;
};

// Keeps within a follow distance of the ordering player. Fails when there is no ordering player any more.
USTRUCT(meta = (DisplayName = "Awaken: Follow Player", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskFollowPlayer : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskFollowPlayerInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Threat response (Step 12)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT()
struct THEAWAKEN_API FS_AITaskEvaluateThreatInstanceData{
    GENERATED_BODY()

    // Category "Context": bound to the AI schema's Actor context, which is the controlled pawn (an ABaseAICharacter).
    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Input") FS_ThreatWarning warning;   // bound to the event payload
    UPROPERTY(EditAnywhere, Category = "Output") E_ThreatResponse response = E_ThreatResponse::Ignore;
};

// Runs evaluateThreatResponse and writes the chosen response to instance data.
USTRUCT(meta = (DisplayName = "Awaken: Evaluate Threat", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskEvaluateThreat : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskEvaluateThreatInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskFleeInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    // Where the threat is (the warning's location, or the target's). Zero = the acquired target.
    UPROPERTY(EditAnywhere, Category = "Input") FVector threatLocation = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Category = "Parameter") float distanceCm = 2000.0f;
    // Hide sets AI.State.Hiding and stops nearer (cover); Flee sets AI.State.Fleeing.
    UPROPERTY(EditAnywhere, Category = "Parameter") bool hide = false;
    UPROPERTY() FVector destination = FVector::ZeroVector;
};

// Moves away from the threat to safety (or to cover when hide is set).
USTRUCT(meta = (DisplayName = "Awaken: Flee or Hide", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskFlee : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskFleeInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskWarnAlliesInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float warnSeconds = 1.5f;
    UPROPERTY() float elapsed = 0.0f;
};

// Calls broadcastThreatWarning; AI.State.Warning is set while it runs.
USTRUCT(meta = (DisplayName = "Awaken: Warn Allies", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskWarnAllies : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskWarnAlliesInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Combat (Step 15) and the unreachable fallback (Step 17)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT()
struct THEAWAKEN_API FS_AITaskAttackTargetInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    // Optional: an explicit target (a structure). Empty = the memory's acquired target.
    UPROPERTY(EditAnywhere, Category = "Input") TObjectPtr<AActor> target = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float attackRangeCm = 180.0f;
};

// Selects the weapon, closes in, requests attacks through Combat. Sets Fighting while active. Succeeds when the target is gone.
USTRUCT(meta = (DisplayName = "Awaken: Attack Target", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskAttackTarget : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskAttackTargetInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskReachTargetInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float acceptanceRadiusCm = 150.0f;
    UPROPERTY() float unreachableSeconds = 0.0f;
    UPROPERTY() bool reportedLost = false;
    UPROPERTY() TObjectPtr<AActor> breachTarget = nullptr;
    // FIX-8: the last path answer, kept between throttled queries.
    UPROPERTY() float requeryCountdown = 0.0f;
    UPROPERTY() FVector lastQueryTargetLocation = FVector::ZeroVector;
    UPROPERTY() bool lastPathComplete = false;
    UPROPERTY() bool hasPartialEnd = false;
    UPROPERTY() FVector lastPartialEnd = FVector::ZeroVector;
};

// The unreachable fallback order of 3.17 (S5-F20): path, closest reachable point, breach, give up.
USTRUCT(meta = (DisplayName = "Awaken: Reach Target", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskReachTarget : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskReachTargetInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AITaskActivateAbilityInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    // A dodge, a block or a special ability (3.16): Action.Dodge, Action.Block, Ability.Special.*.
    UPROPERTY(EditAnywhere, Category = "Parameter") FGameplayTag abilityTag;
};

// Activates an ability by tag through GAS. AI owns only the trigger (3.16).
USTRUCT(meta = (DisplayName = "Awaken: Activate Ability", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskActivateAbility : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskActivateAbilityInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

// ---------------------------------------------------------------------------------------------------------------------------
// Rescue (Step 16)
// ---------------------------------------------------------------------------------------------------------------------------

USTRUCT()
struct THEAWAKEN_API FS_AITaskRescueAllyInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    // The wounded ally (bound to AI.Ally.Wounded's payload, or a WoundedAlly memory record).
    UPROPERTY(EditAnywhere, Category = "Input") TObjectPtr<ABaseAICharacter> woundedAlly = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter") float pickUpRangeCm = 200.0f;
    UPROPERTY() bool isCarrying = false;
};

// BeginRescue, then BeginCarryAlly to safety (the base post), then put the ally down.
USTRUCT(meta = (DisplayName = "Awaken: Rescue Ally", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskRescueAlly : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskRescueAllyInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& context, const float deltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};

// §9 BeginRescue / BeginCarryAlly, shared by the task and the tests.
namespace AIRescue{
    // Only for a profile with AI.Capability.CanCarryWounded. Empty tag = the carry began.
    THEAWAKEN_API FGameplayTag beginCarryAlly(ABaseAICharacter& rescuer, ABaseAICharacter& woundedAlly);
    // Puts the ally down (B07 Dropped). The rescuer must drop to fight or flee (3.9).
    THEAWAKEN_API void dropAlly(ABaseAICharacter& rescuer);
}
