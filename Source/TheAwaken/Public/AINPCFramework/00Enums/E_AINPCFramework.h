// Public/AINPCFramework/00Enums/E_AINPCFramework.h
// Doc B12 §5 and the guide's Step 2. Fixed, small lists that drive branching (Doc02 §3).
#pragma once

#include "CoreMinimal.h"
#include "E_AINPCFramework.generated.h"

// §5. Per-profile thresholds move an NPC through these (3.9). Dead is set only by Combat.Death.
UENUM(BlueprintType)
enum class E_NPCWoundedState : uint8{
    Healthy,
    Injured,
    Wounded,
    Critical,
    Downed,
    Dead
};

// §5, 3.5. A missing faction pair reads Neutral.
UENUM(BlueprintType)
enum class E_FactionRelationship : uint8{
    Friendly,
    Allied,
    Neutral,
    Suspicious,
    Hostile,
    AtWar
};

// §5, 3.13.
UENUM(BlueprintType)
enum class E_SimulationTier : uint8{
    Near,
    Medium,
    Far,
    Dormant
};

// §5, 3.8.
UENUM(BlueprintType)
enum class E_GroupMoraleProfile : uint8{
    Cowardly,
    Normal,
    Brave,
    Fanatical,
    LeaderDependent
};

// 3.11a (name approved for the field: enemyAwareState). Cosmetic, not saved.
UENUM(BlueprintType)
enum class E_EnemyAwareState : uint8{
    Idle,
    Aware,
    Fighting
};

// PROPOSED (guide): 3.19 "starts Unoccupied and becomes Cleared only after it has had residents and all of them have died".
UENUM(BlueprintType)
enum class E_ZoneState : uint8{
    Unoccupied,
    Occupied,
    Cleared
};

// PROPOSED (guide): the reactions of 3.4.
UENUM(BlueprintType)
enum class E_FearReaction : uint8{
    Ignore,
    BecomeCautious,
    Avoid,
    RefuseToEngage,
    Hide,
    Flee,
    WarnAllies,
    Freeze
};

// PROPOSED (guide): the pain behaviors of 3.9, a separate axis from the wounded state.
UENUM(BlueprintType)
enum class E_PainBehavior : uint8{
    StaySilent,
    Scream,
    Crawl,
    CallForHelp,
    FightThroughIt,
    Flee
};

// PROPOSED (guide): the trigger kinds of 3.15. "Never a fixed health percentage by default."
UENUM(BlueprintType)
enum class E_BossPhaseTrigger : uint8{
    HealthBelowFraction,
    SecondsInPhase,
    EnvironmentTag,
    StructureDestroyed,
    AlliesLost,
    GameplayMessage
};

// PROPOSED (guide): the outcome of the threat evaluation of 3.11 (Step 12). The defaults are a data table, never code.
UENUM(BlueprintType)
enum class E_ThreatResponse : uint8{
    Ignore,
    Warn,
    Flee,
    Hide,
    Defend,
    Attack,
    Freeze
};

// PROPOSED (guide, Step 13 item 4): the leader-death outcomes of 3.7, picked from the group profile's weighted list.
UENUM(BlueprintType)
enum class E_LeaderDeathOutcome : uint8{
    Continue,
    Retreat,
    Panic,
    Promote,
    Split,
    Independent
};
