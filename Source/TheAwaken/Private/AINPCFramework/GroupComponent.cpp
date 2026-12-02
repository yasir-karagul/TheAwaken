// Private/AINPCFramework/GroupComponent.cpp
#include "AINPCFramework/GroupComponent.h"
#include "AINPCFramework/AIGroupSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/BossPhaseComponent.h"
#include "AINPCFramework/DA_GroupProfile.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "GameFramework/Pawn.h"

UGroupComponent::UGroupComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

UGroupComponent* UGroupComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UGroupComponent>() : nullptr;
}

void UGroupComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    leaveGroup();
    Super::EndPlay(endPlayReason);
}

void UGroupComponent::joinGroup(FName newGroupId, const FGameplayTag& newRoleTag, const UDA_GroupProfile* profile){
    if(newGroupId.IsNone()){
        return;
    }
    if(!groupId.IsNone() && groupId != newGroupId){
        leaveGroup();
    }
    groupId = newGroupId;
    roleTag = newRoleTag;
    if(UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this)){
        groups->join(groupId, Cast<APawn>(GetOwner()), profile, roleTag == T_AI_Role_Leader);
    }
}

void UGroupComponent::leaveGroup(){
    if(groupId.IsNone()){
        return;
    }
    if(UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this)){
        groups->leave(groupId, Cast<APawn>(GetOwner()));
    }
    groupId = NAME_None;
}

bool UGroupComponent::isLeader() const{
    const ABaseAICharacter* character = Cast<ABaseAICharacter>(GetOwner());
    const UDA_NPCProfile* profile = character != nullptr ? character->getProfile() : nullptr;
    const UBossPhaseComponent* boss = character != nullptr ? character->getBossPhases() : nullptr;
    const bool canIssue = (profile != nullptr && profile->hasCapability(T_AI_Capability_CanIssueCommands))
        || (boss != nullptr && boss->getAddedCapabilities().HasTagExact(T_AI_Capability_CanIssueCommands));
    return roleTag == T_AI_Role_Leader && canIssue;
}

bool UGroupComponent::issueCommand(const FGameplayTag& commandTag, AActor* targetActor, const FVector& targetLocation){
    if(!isLeader()){
        return false;
    }
    UAIGroupSubsystem* groups = UAIGroupSubsystem::get(this);
    return groups != nullptr && groups->issueCommand(groupId, Cast<APawn>(GetOwner()), commandTag, targetActor, targetLocation) > 0;
}
