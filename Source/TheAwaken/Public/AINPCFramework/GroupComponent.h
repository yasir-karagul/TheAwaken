// Public/AINPCFramework/GroupComponent.h
// Doc B12 3.6, guide Step 13. Optional: added at init when the NPC names a group (placed groupId) or its profile names a group profile.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GroupComponent.generated.h"

class UDA_GroupProfile;

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UGroupComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UGroupComponent();

    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Server: joins the group by id with this role.
    void joinGroup(FName newGroupId, const FGameplayTag& newRoleTag, const UDA_GroupProfile* profile);
    void leaveGroup();
    FName getGroupId() const{
        return groupId;
    }
    const FGameplayTag& getRoleTag() const{
        return roleTag;
    }
    void setRoleTag(const FGameplayTag& newRole){
        roleTag = newRole;
    }
    // A leader issues intent-level commands (3.6). False when this member may not.
    bool issueCommand(const FGameplayTag& commandTag, AActor* targetActor, const FVector& targetLocation);
    bool isLeader() const;

    static UGroupComponent* findOn(const AActor* actor);

private:
    UPROPERTY(EditAnywhere, Category = "Awaken|AI") FName groupId;
    UPROPERTY(EditAnywhere, Category = "Awaken|AI", meta = (Categories = "AI.Role")) FGameplayTag roleTag;
};
