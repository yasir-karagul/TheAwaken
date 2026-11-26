#pragma once
#include "CoreMinimal.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"

/** The two restore orders of Doc B06 3.6, as data. */
struct THEAWAKEN_API FGameFlowRestoreOrder{
    /** World restore steps 2 to 12. Step 1 (level and streaming) is the level itself; step 13 (players) is the player table. */
    static const TArray<FS_GameFlowRestoreStep>& world();
    /** Player restore step P5, in order. P1 to P4 and P6 are code, not rows (Step 12). */
    static const TArray<FS_GameFlowRestoreStep>& player();

    /** Pure. Checks a load trace (UGameFlowSubsystem::getLoadTrace) against B22's "B06 Load order": every World step, then WorldRestored, then every
     *  player restore, then LoadCompleted, then CoverGone. problem says what is out of order. Used by Awaken.GameFlow.CheckLoadOrder and the tests. */
    static bool isLoadTraceInOrder(const TArray<FString>& trace, FString& problem);
};
