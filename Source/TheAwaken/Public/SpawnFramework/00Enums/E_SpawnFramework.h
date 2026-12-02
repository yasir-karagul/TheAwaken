// Public/SpawnFramework/00Enums/E_SpawnFramework.h
// Doc R14 §5 and the guide's Step 2.
#pragma once

#include "CoreMinimal.h"
#include "E_SpawnFramework.generated.h"

// §7: the spawn point state machine.
UENUM(BlueprintType)
enum class E_SpawnPointState : uint8{
    Idle,
    Reserved,
    Occupied,
    OnCooldown,
    Disabled
};

// §5, extended by Resident (PROPOSED, guide Step 2): a garrison post with a zoneId.
UENUM(BlueprintType)
enum class E_SpawnPointKind : uint8{
    Ambient,
    Guard,
    Resident
};

// §5, 3.8: how a group's budget follows the player count.
UENUM(BlueprintType)
enum class E_PopulationScalingMode : uint8{
    Fixed,
    PerPlayerCount
};

// PROPOSED (guide): why R14 removed an actor. Streamed is never a death.
UENUM(BlueprintType)
enum class E_SpawnDespawnReason : uint8{
    Requested,
    SourceCleared,
    Streamed,
    DistanceTrim,
    CapTrim,
    Dev
};

// PROPOSED (guide, Step 10): the outcome of fillZone. NothingYet is not a success: the caller keeps its timer.
UENUM(BlueprintType)
enum class E_FillResult : uint8{
    Filled,
    NothingYet,
    Refused
};

// Internal, for the log: how far a creation got.
UENUM(BlueprintType)
enum class E_SpawnRequestStage : uint8{
    Validated,
    Queued,
    Created,
    Failed
};

// PROPOSED (guide): which record a queued creation belongs to, so a failure goes back to its owner's retry rule (Steps 10 to 14).
UENUM(BlueprintType)
enum class E_SpawnCreationOwner : uint8{
    Plain,
    Ambient,
    Resident,
    Friendly
};
