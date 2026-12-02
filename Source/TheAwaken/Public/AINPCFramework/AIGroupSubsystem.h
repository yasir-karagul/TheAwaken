// Public/AINPCFramework/AIGroupSubsystem.h
// PROPOSED (guide, problem 33). Doc B12 3.6 to 3.8, guide Step 13. Holds FS_GroupState per groupId. Server only (clients have none).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Math/RandomStream.h"
#include "GameplayTagContainer.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "AIGroupSubsystem.generated.h"

class APawn;
class UDA_GroupProfile;

UCLASS()
class THEAWAKEN_API UAIGroupSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;

    static UAIGroupSubsystem* get(const UObject* worldContext);

    void join(FName groupId, APawn* member, const UDA_GroupProfile* profile, bool asLeader);
    void leave(FName groupId, APawn* member);
    const FS_GroupState* findGroup(FName groupId) const;
    const UDA_GroupProfile* findProfile(FName groupId) const;
    TArray<APawn*> getMembers(FName groupId) const;

    // 3.6: the leader's intent-level command. Each member decides how to execute it in its own GroupCommand subtree.
    int32 issueCommand(FName groupId, APawn* leader, const FGameplayTag& commandTag, AActor* targetActor, const FVector& targetLocation);

    // ---- events (Steps 13, 16) ----
    void onMemberDied(APawn* member);
    void onMemberWounded(APawn* member);
    // 3.8 outcomes and perceived strength.
    void onOutcome(FName groupId, bool won);
    void onOutnumbered(FName groupId);
    // §9: reevaluateOnLeaderDeath. Returns the outcome it picked.
    E_LeaderDeathOutcome reevaluateOnLeaderDeath(FName groupId);
    void applyMoraleDelta(FName groupId, float delta);

    // Tests: a fixed seed for the weighted outcome.
    void setSeedForTest(int32 seed){
        randomStream.Initialize(seed);
    }
    // Tests: force the next outcome.
    void forceNextOutcomeForTest(E_LeaderDeathOutcome outcome){
        forcedOutcome = outcome;
        hasForcedOutcome = true;
    }

private:
    void sendToMembers(FName groupId, const FGameplayTag& eventTag, const FS_AICommandMessage& payload);
    void prune(FS_GroupState& group);
    void applyMoraleConsequences(FName groupId, float previousMorale);

    TMap<FName, FS_GroupState> groups;
    UPROPERTY() TMap<FName, TObjectPtr<const UDA_GroupProfile>> profiles;
    FRandomStream randomStream;
    E_LeaderDeathOutcome forcedOutcome = E_LeaderDeathOutcome::Continue;
    bool hasForcedOutcome = false;
    int32 splitCounter = 0;
};
