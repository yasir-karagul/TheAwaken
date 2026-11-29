// Difficulty Framework (Doc B13): enums.
// Public because other frameworks include them (Doc02 20.3).
#pragma once

#include "CoreMinimal.h"
#include "E_DifficultyFramework.generated.h"

// The four difficulties. Normal, Hard and Survival can be switched between while playing.
// Peaceful is locked in both directions (Doc B13 3.5).
UENUM(BlueprintType)
enum class E_Difficulty : uint8{
    Normal,
    Hard,
    Survival,
    Peaceful
};

// How a dead friendly NPC comes back (Doc B13 3.2).
// AfterNSleeps uses the profile's sleepCount; Never means it stays dead;
// AllAtStart means every friendly NPC is present when the world starts (Peaceful).
UENUM(BlueprintType)
enum class E_NPCRespawnRule : uint8{
    AfterNSleeps,
    Never,
    AllAtStart
};
