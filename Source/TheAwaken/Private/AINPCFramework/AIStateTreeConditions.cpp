// Private/AINPCFramework/AIStateTreeConditions.cpp
#include "AINPCFramework/AIStateTreeConditions.h"
#include "AINPCFramework/AIStateTreeTasks.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "StateTreeExecutionContext.h"

bool FS_AIConditionHasCapability::TestCondition(FStateTreeExecutionContext& context) const{
    const FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    const UDA_NPCProfile* profile = character != nullptr ? character->getProfile() : nullptr;
    if(profile == nullptr){
        return false;
    }
    const UBossPhaseComponent* boss = character->getBossPhases();
    return profile->hasCapability(data.capability) || (boss != nullptr && boss->getAddedCapabilities().HasTagExact(data.capability));
}

bool FS_AIConditionWoundedAtLeast::TestCondition(FStateTreeExecutionContext& context) const{
    const FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    const UWoundedComponent* wounded = character != nullptr ? character->getWounded() : nullptr;
    if(wounded == nullptr){
        return false;
    }
    const E_NPCWoundedState state = (data.state == E_NPCWoundedState::Healthy && character->getProfile() != nullptr) ? character->getProfile()->incapacitatedState : data.state;
    return wounded->isAtLeast(state);
}

bool FS_AIConditionResponseIs::TestCondition(FStateTreeExecutionContext& context) const{
    const FInstanceDataType& data = context.GetInstanceData(*this);
    return data.response == data.expected;
}

bool FS_AIConditionHasOrder::TestCondition(FStateTreeExecutionContext& context) const{
    const FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    const UGoalComponent* goal = character != nullptr ? character->getGoal() : nullptr;
    return goal != nullptr && data.dutyTag.IsValid() && (goal->getOrderTag() == data.dutyTag || goal->getCurrentDuty() == data.dutyTag);
}

bool FS_AIConditionInActivityWindow::TestCondition(FStateTreeExecutionContext& context) const{
    const FInstanceDataType& data = context.GetInstanceData(*this);
    const ABaseAICharacter* character = AIStateTree::resolveCharacter(context, data.character);
    const UGoalComponent* goal = character != nullptr ? character->getGoal() : nullptr;
    return goal == nullptr || goal->isInActivityWindow();
}
