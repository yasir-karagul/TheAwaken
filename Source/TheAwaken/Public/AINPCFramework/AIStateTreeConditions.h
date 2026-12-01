// Public/AINPCFramework/AIStateTreeConditions.h
// Doc B12 §14, guide Step 11. Context values read by B12's conditions: capabilities, wounded state, threat response, order, activity window.
#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AIStateTreeConditions.generated.h"

class ABaseAICharacter;

USTRUCT()
struct THEAWAKEN_API FS_AIConditionHasCapabilityInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "AI.Capability")) FGameplayTag capability;
};

// The profile (or an entered boss phase) has an AI.Capability.* tag.
USTRUCT(meta = (DisplayName = "Awaken: Has Capability", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AIConditionHasCapability : public FStateTreeConditionCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AIConditionHasCapabilityInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual bool TestCondition(FStateTreeExecutionContext& context) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AIConditionWoundedAtLeastInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    // Leave on Healthy to use the profile's incapacitatedState.
    UPROPERTY(EditAnywhere, Category = "Parameter") E_NPCWoundedState state = E_NPCWoundedState::Healthy;
};

USTRUCT(meta = (DisplayName = "Awaken: Wounded At Least", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AIConditionWoundedAtLeast : public FStateTreeConditionCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AIConditionWoundedAtLeastInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual bool TestCondition(FStateTreeExecutionContext& context) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AIConditionResponseIsInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Input") E_ThreatResponse response = E_ThreatResponse::Ignore;   // bound to Evaluate Threat's output
    UPROPERTY(EditAnywhere, Category = "Parameter") E_ThreatResponse expected = E_ThreatResponse::Ignore;
};

USTRUCT(meta = (DisplayName = "Awaken: Response Is", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AIConditionResponseIs : public FStateTreeConditionCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AIConditionResponseIsInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual bool TestCondition(FStateTreeExecutionContext& context) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AIConditionHasOrderInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Categories = "AI.Duty")) FGameplayTag dutyTag;
};

// The current order or duty matches a tag.
USTRUCT(meta = (DisplayName = "Awaken: Has Order", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AIConditionHasOrder : public FStateTreeConditionCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AIConditionHasOrderInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual bool TestCondition(FStateTreeExecutionContext& context) const override;
};

USTRUCT()
struct THEAWAKEN_API FS_AIConditionInActivityWindowInstanceData{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
};

// The Time phase allows the NPC to be active (3.14).
USTRUCT(meta = (DisplayName = "Awaken: In Activity Window", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AIConditionInActivityWindow : public FStateTreeConditionCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AIConditionInActivityWindowInstanceData;
    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual bool TestCondition(FStateTreeExecutionContext& context) const override;
};
