#pragma once

#include "CoreMinimal.h"
#include "E_CinematicFramework.generated.h"

// Why a host record closed (Doc R17 3.2, items a to d, plus a stop from other host code, a failed playback and a missing start confirmation).
// Only ClientReport and TimeLimit set OpeningSceneDone (Doc R17 section 6). The player's machine also uses this enum to say why it ended locally.
UENUM(BlueprintType)
enum class E_CinematicEndCause : uint8{
    ClientReport,
    PlayerLeft,
    WorldCleared,
    TimeLimit,
    HostStopped,
    PlaybackFailed,   // the player's machine could not play the scene (decision 18)
    StartTimeout      // no "playing" confirmation arrived in time (decision 21)
};
