#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"

// What one advance did. Plain struct.
struct FS_ProcessingAdvanceResult{
    int32 completedNow = 0;
    bool isFinished = false;        // no input left
    bool pausedForHeat = false;     // 3.3, 3.5
    bool pausedForOutput = false;   // 3.4
};

// Options of a command. Tests and dev commands skip the player checks (range, state), never the rules.
struct FS_ProcessingCheckOptions{
    bool skipPlayerChecks = false;
};

// The pure rules of Doc B10. The subsystem calls these; ProcessingMathTests.cpp calls the same functions.
struct THEAWAKEN_API FProcessingMath{
    static constexpr int64 noLimit = TNumericLimits<int64>::Max();

    // 3.4 / 3.5: runs a timed job from its startTime to `to`, while the heat lasts (heatEndTime; noLimit = no heat needed),
    // finishing whole units of durationSeconds until the input is used up or completedUnits reaches outputCapacity.
    // Stops exactly at the heat's end with the unit in progress keeping its time. Inclusive: a unit that ends exactly at
    // `to` or at the heat's end is finished. Does nothing to a paused job.
    static FS_ProcessingAdvanceResult advance(FS_ActiveProcessingJob& job, int64 durationSeconds, int64 to, int64 heatEndTime, int32 outputCapacity);
    // 3.3: pauses at `at`, keeping progressSoFar.
    static void pause(FS_ActiveProcessingJob& job, int64 at, const FGameplayTag& reason);
    // 3.3: "resumes automatically once the requirement is satisfied again".
    static void resume(FS_ActiveProcessingJob& job, int64 at, int64 durationSeconds);
    // 3.5 (A95, A98, S3-F22): does the rollover that starts day `rolloverDay` count for a crop planted on `plantedDay`?
    static bool isGrowingDay(int64 rolloverDay, int64 plantedDay, E_Season season, bool isSnowy);
    // PD4: when the heat of a B01 light piece ends, from its record. Out: the moment it went out. Infinite: noLimit.
    static int64 heatEndTime(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime);
    // PD11: an output that finished at readyTime has spoiled by `now`.
    static bool isSpoiledAt(int64 readyTime, float spoilTimeHours, int64 now);
};
