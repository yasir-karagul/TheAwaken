// Private/AINPCFramework/AIGroupSubsystem.cpp
#include "AINPCFramework/AIGroupSubsystem.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BaseAIController.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/DA_GroupProfile.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

bool UAIGroupSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(outer);
}

UAIGroupSubsystem* UAIGroupSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UAIGroupSubsystem>() : nullptr;
}

void UAIGroupSubsystem::prune(FS_GroupState& group){
    group.memberRefs.RemoveAll([](const TWeakObjectPtr<APawn>& member){
        return !member.IsValid();
    });
}

void UAIGroupSubsystem::join(FName groupId, APawn* member, const UDA_GroupProfile* profile, bool asLeader){
    if(groupId.IsNone() || member == nullptr){
        return;
    }
    FS_GroupState& group = groups.FindOrAdd(groupId);
    group.groupId = groupId;
    group.memberRefs.AddUnique(member);
    if(asLeader || !group.leaderRef.IsValid()){
        if(asLeader){
            group.leaderRef = member;
        }
    }
    if(profile != nullptr && !profiles.Contains(groupId)){
        profiles.Add(groupId, profile);
    }
}

void UAIGroupSubsystem::leave(FName groupId, APawn* member){
    FS_GroupState* group = groups.Find(groupId);
    if(group == nullptr){
        return;
    }
    group->memberRefs.Remove(member);
    if(group->leaderRef.Get() == member){
        group->leaderRef = nullptr;
    }
    prune(*group);
    if(group->memberRefs.Num() == 0){
        groups.Remove(groupId);
        profiles.Remove(groupId);
    }
}

const FS_GroupState* UAIGroupSubsystem::findGroup(FName groupId) const{
    return groups.Find(groupId);
}

const UDA_GroupProfile* UAIGroupSubsystem::findProfile(FName groupId) const{
    const TObjectPtr<const UDA_GroupProfile>* found = profiles.Find(groupId);
    return found != nullptr ? found->Get() : nullptr;
}

TArray<APawn*> UAIGroupSubsystem::getMembers(FName groupId) const{
    TArray<APawn*> result;
    if(const FS_GroupState* group = groups.Find(groupId)){
        for(const TWeakObjectPtr<APawn>& member : group->memberRefs){
            if(member.IsValid()){
                result.Add(member.Get());
            }
        }
    }
    return result;
}

void UAIGroupSubsystem::sendToMembers(FName groupId, const FGameplayTag& eventTag, const FS_AICommandMessage& payload){
    for(APawn* member : getMembers(groupId)){
        const ABaseAICharacter* character = Cast<ABaseAICharacter>(member);
        ABaseAIController* controller = character != nullptr ? character->getAIController() : nullptr;
        if(controller != nullptr){
            FS_AICommandMessage personal = payload;
            personal.npc = member;
            controller->sendEvent(eventTag, FConstStructView::Make(personal));
        }
    }
}

int32 UAIGroupSubsystem::issueCommand(FName groupId, APawn* leader, const FGameplayTag& commandTag, AActor* targetActor, const FVector& targetLocation){
    FS_GroupState* group = groups.Find(groupId);
    if(group == nullptr || !commandTag.IsValid()){
        return 0;
    }
    // A command outside the group profile (and the boss's extra commands) is refused.
    const UDA_GroupProfile* profile = findProfile(groupId);
    const ABaseAICharacter* leaderCharacter = Cast<ABaseAICharacter>(leader);
    const UBossPhaseComponent* boss = leaderCharacter != nullptr ? leaderCharacter->getBossPhases() : nullptr;
    const bool allowed = (profile == nullptr || profile->allowedCommands.IsEmpty() || profile->allowedCommands.HasTagExact(commandTag))
        || (boss != nullptr && boss->getExtraCommands().HasTagExact(commandTag));
    if(!allowed){
        AI_LOG(Log, this, "group %s: command %s not allowed by its profile", *groupId.ToString(), *commandTag.ToString());
        return 0;
    }
    prune(*group);
    int32 delivered = 0;
    for(APawn* member : getMembers(groupId)){
        if(member == leader){
            continue;
        }
        FS_AICommandMessage message;
        message.npc = member;
        message.commandTag = commandTag;
        message.targetActor = targetActor;
        message.targetLocation = targetLocation;
        AIMessages::raise(this, T_AI_Command_Received, message);   // each member decides how to execute it (3.6)
        const ABaseAICharacter* character = Cast<ABaseAICharacter>(member);
        if(ABaseAIController* controller = character != nullptr ? character->getAIController() : nullptr){
            controller->sendEvent(T_AI_Event_GroupCommand, FConstStructView::Make(message));
        }
        delivered++;
    }
    if(commandTag == T_AI_Command_Retreat){
        FS_AICommandMessage retreat;
        retreat.npc = leader;
        retreat.commandTag = commandTag;
        AIMessages::raise(this, T_AI_Retreat, retreat);
    }
    AI_LOG(Log, this, "group %s: %s issued %s to %d member(s)", *groupId.ToString(), *GetNameSafe(leader), *commandTag.ToString(), delivered);
    return delivered;
}

// ---------- events ----------

void UAIGroupSubsystem::onMemberDied(APawn* member){
    const UGroupComponent* component = UGroupComponent::findOn(member);
    const FName groupId = component != nullptr ? component->getGroupId() : NAME_None;
    FS_GroupState* group = groupId.IsNone() ? nullptr : groups.Find(groupId);
    if(group == nullptr){
        return;
    }
    const bool wasLeader = group->leaderRef.Get() == member;
    group->memberRefs.Remove(member);
    prune(*group);
    FS_AINpcMessage message;
    message.npc = member;
    message.groupId = groupId;
    AIMessages::raise(this, wasLeader ? T_AI_Leader_Died : T_AI_Ally_Died, message);
    // The boss of this group counts the loss (AlliesLost, 3.15).
    for(APawn* other : getMembers(groupId)){
        if(const ABaseAICharacter* character = Cast<ABaseAICharacter>(other)){
            if(UBossPhaseComponent* boss = character->getBossPhases()){
                boss->onAllyLost();
            }
            if(wasLeader && character->getGoal() != nullptr && character->getGoal()->getFearState() != nullptr){
                character->getGoal()->getFearState()->addSource(T_AI_Leader_Died, GetWorld()->GetTimeSeconds());
            }
        }
    }
    const UDA_GroupProfile* profile = findProfile(groupId);
    if(profile != nullptr){
        applyMoraleDelta(groupId, wasLeader ? profile->leaderDeathMoraleDelta : profile->casualtyMoraleDelta);
    }
    if(wasLeader){
        group = groups.Find(groupId);
        if(group != nullptr){
            group->leaderRef = nullptr;
            reevaluateOnLeaderDeath(groupId);
        }
    }
}

void UAIGroupSubsystem::onMemberWounded(APawn* member){
    const UGroupComponent* component = UGroupComponent::findOn(member);
    const FName groupId = component != nullptr ? component->getGroupId() : NAME_None;
    if(groupId.IsNone() || !groups.Contains(groupId)){
        return;
    }
    FS_AINpcMessage message;
    message.npc = member;
    message.groupId = groupId;
    AIMessages::raise(this, T_AI_Ally_Wounded, message);
    if(const UDA_GroupProfile* profile = findProfile(groupId)){
        applyMoraleDelta(groupId, profile->woundedMemberMoraleDelta);
    }
}

void UAIGroupSubsystem::onOutcome(FName groupId, bool won){
    if(const UDA_GroupProfile* profile = findProfile(groupId)){
        applyMoraleDelta(groupId, won ? profile->wonMoraleDelta : profile->lostMoraleDelta);
    }
}

void UAIGroupSubsystem::onOutnumbered(FName groupId){
    if(const UDA_GroupProfile* profile = findProfile(groupId)){
        applyMoraleDelta(groupId, profile->outnumberedMoraleDelta);
    }
}

void UAIGroupSubsystem::applyMoraleDelta(FName groupId, float delta){
    FS_GroupState* group = groups.Find(groupId);
    const UDA_GroupProfile* profile = findProfile(groupId);
    if(group == nullptr || delta == 0.0f){
        return;
    }
    // 3.8: a LeaderDependent group's morale only changes once the leader is dead; Fanatical never falls.
    if(profile != nullptr){
        if(profile->moraleProfile == E_GroupMoraleProfile::LeaderDependent && group->leaderRef.IsValid()){
            return;
        }
        if(profile->moraleProfile == E_GroupMoraleProfile::Fanatical && delta < 0.0f){
            return;
        }
    }
    const float previous = group->moraleValue;
    group->moraleValue = FMath::Clamp(group->moraleValue + delta, 0.0f, 1.0f);
    if(FMath::IsNearlyEqual(previous, group->moraleValue)){
        return;
    }
    FS_AIMoraleMessage message;
    message.groupId = groupId;
    message.newMoraleValue = group->moraleValue;
    AIMessages::raise(this, T_AI_Group_MoraleChanged, message);
    FS_AICommandMessage event;
    sendToMembers(groupId, T_AI_Group_MoraleChanged, event);
    applyMoraleConsequences(groupId, previous);
}

void UAIGroupSubsystem::applyMoraleConsequences(FName groupId, float previousMorale){
    const FS_GroupState* group = groups.Find(groupId);
    const UDA_GroupProfile* profile = findProfile(groupId);
    if(group == nullptr || profile == nullptr){
        return;
    }
    const float morale = group->moraleValue;
    // What a morale value does is data (thresholds in the group profile), crossed downward only.
    if(profile->retreatAtOrBelowMorale >= 0.0f && morale <= profile->retreatAtOrBelowMorale && previousMorale > profile->retreatAtOrBelowMorale){
        AI_LOG(Log, this, "group %s: morale %.2f crossed the retreat threshold", *groupId.ToString(), morale);
        issueCommand(groupId, group->leaderRef.Get(), T_AI_Command_Retreat, nullptr, FVector::ZeroVector);
    }
    if(profile->panicAtOrBelowMorale >= 0.0f && morale <= profile->panicAtOrBelowMorale && previousMorale > profile->panicAtOrBelowMorale){
        AI_LOG(Log, this, "group %s: morale %.2f crossed the panic threshold", *groupId.ToString(), morale);
        for(APawn* member : getMembers(groupId)){
            const ABaseAICharacter* character = Cast<ABaseAICharacter>(member);
            if(character != nullptr && character->getGoal() != nullptr && character->getGoal()->getFearState() != nullptr){
                character->getGoal()->getFearState()->addFear(profile->panicFearIncrease, GetWorld()->GetTimeSeconds());
            }
        }
    }
}

E_LeaderDeathOutcome UAIGroupSubsystem::reevaluateOnLeaderDeath(FName groupId){
    FS_GroupState* group = groups.Find(groupId);
    const UDA_GroupProfile* profile = findProfile(groupId);
    if(group == nullptr){
        return E_LeaderDeathOutcome::Continue;
    }
    E_LeaderDeathOutcome outcome = E_LeaderDeathOutcome::Continue;
    if(hasForcedOutcome){
        outcome = forcedOutcome;
        hasForcedOutcome = false;
    }else if(profile != nullptr && profile->leaderDeathOutcomes.Num() > 0){
        // Weighted by the profile, then by the current morale and the remaining members (3.7): low morale and few members favour
        // Retreat and Panic; high morale and many members favour Continue and Promote.
        const float morale = group->moraleValue;
        const float membersFactor = FMath::Clamp(static_cast<float>(group->memberRefs.Num()) / 4.0f, 0.25f, 1.0f);
        TArray<float> weights;
        float total = 0.0f;
        for(const FS_LeaderDeathOutcomeRow& row : profile->leaderDeathOutcomes){
            float weight = FMath::Max(0.0f, row.weight);
            if(row.outcome == E_LeaderDeathOutcome::Retreat || row.outcome == E_LeaderDeathOutcome::Panic){
                weight *= (1.0f - morale) + (1.0f - membersFactor) + 0.1f;
            }else if(row.outcome == E_LeaderDeathOutcome::Continue || row.outcome == E_LeaderDeathOutcome::Promote){
                weight *= morale + membersFactor + 0.1f;
            }
            weights.Add(weight);
            total += weight;
        }
        if(total > 0.0f){
            float roll = randomStream.FRandRange(0.0f, total);
            for(int32 index = 0; index < weights.Num(); index++){
                roll -= weights[index];
                if(roll <= 0.0f){
                    outcome = profile->leaderDeathOutcomes[index].outcome;
                    break;
                }
            }
        }
    }
    const TArray<APawn*> members = getMembers(groupId);
    switch(outcome){
        case E_LeaderDeathOutcome::Retreat:
            issueCommand(groupId, nullptr, T_AI_Command_Retreat, nullptr, FVector::ZeroVector);
            break;
        case E_LeaderDeathOutcome::Panic:
            for(APawn* member : members){
                const ABaseAICharacter* character = Cast<ABaseAICharacter>(member);
                if(character != nullptr && character->getGoal() != nullptr && character->getGoal()->getFearState() != nullptr){
                    character->getGoal()->getFearState()->addFear(profile != nullptr ? profile->panicFearIncrease : 1.0f, GetWorld()->GetTimeSeconds());
                }
            }
            break;
        case E_LeaderDeathOutcome::Promote:{
            // The member with CanLead and the highest health becomes leader.
            APawn* best = nullptr;
            float bestHP = -1.0f;
            for(APawn* member : members){
                const ABaseAICharacter* character = Cast<ABaseAICharacter>(member);
                const UDA_NPCProfile* memberProfile = character != nullptr ? character->getProfile() : nullptr;
                const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(member);
                if(memberProfile != nullptr && memberProfile->hasCapability(T_AI_Capability_CanLead) && vitals != nullptr && vitals->getCurrentHP() > bestHP){
                    best = member;
                    bestHP = vitals->getCurrentHP();
                }
            }
            if(best != nullptr){
                group->leaderRef = best;
                if(UGroupComponent* component = UGroupComponent::findOn(best)){
                    component->setRoleTag(T_AI_Role_Leader);
                }
            }
            break;
        }
        case E_LeaderDeathOutcome::Split:{
            // Members go to two new group ids by position (left or right of the group's centre).
            FVector centre = FVector::ZeroVector;
            for(APawn* member : members){
                centre += member->GetActorLocation();
            }
            centre /= FMath::Max(1, members.Num());
            const FName first(*FString::Printf(TEXT("%s_SplitA%d"), *groupId.ToString(), splitCounter));
            const FName second(*FString::Printf(TEXT("%s_SplitB%d"), *groupId.ToString(), splitCounter));
            splitCounter++;
            for(APawn* member : members){
                if(UGroupComponent* component = UGroupComponent::findOn(member)){
                    component->joinGroup(member->GetActorLocation().Y < centre.Y ? first : second, component->getRoleTag(), profile);
                }
            }
            break;
        }
        case E_LeaderDeathOutcome::Independent:
            for(APawn* member : members){
                if(UGroupComponent* component = UGroupComponent::findOn(member)){
                    component->leaveGroup();
                }
            }
            break;
        default:
            break;
    }
    AI_LOG(Log, this, "group %s: leader died, outcome %s", *groupId.ToString(), *UEnum::GetValueAsString(outcome));
    return outcome;
}
