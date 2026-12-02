#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ProcessingMathTestHelpers{
    FS_ActiveProcessingJob makeProcessingJob(int64 start, int32 units){
        FS_ActiveProcessingJob job;
        job.recipeId = TEXT("Test");
        job.startTime = start;
        job.remainingInputCount = units;
        return job;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathRunTest, "Awaken.Processing.Math.Run", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathRunTest::RunTest(const FString& Parameters){
    using namespace ProcessingMathTestHelpers;
    // A single unit of 100 s, started at 1000.
    FS_ActiveProcessingJob job = makeProcessingJob(1000, 1);
    FProcessingMath::advance(job, 100, 1050, FProcessingMath::noLimit, 1);
    TestEqual(TEXT("halfway: 50 s done"), job.progressSoFar, static_cast<int64>(50));
    TestEqual(TEXT("halfway: nothing finished"), job.completedUnits, 0);
    const FS_ProcessingAdvanceResult done = FProcessingMath::advance(job, 100, 1100, FProcessingMath::noLimit, 1);
    TestTrue(TEXT("exactly at the end: finished (inclusive)"), done.isFinished && job.completedUnits == 1);
    TestEqual(TEXT("ready at 1100"), job.oldestReadyTime, static_cast<int64>(1100));

    // Repeat mode: 5 units of 100 s, output room 3: three finish, then it idles for room (3.4).
    FS_ActiveProcessingJob furnace = makeProcessingJob(0, 5);
    const FS_ProcessingAdvanceResult full = FProcessingMath::advance(furnace, 100, 10000, FProcessingMath::noLimit, 3);
    TestTrue(TEXT("three units, then OutputFull"), full.completedNow == 3 && full.pausedForOutput && furnace.isPaused);
    TestEqual(TEXT("paused at the third finish"), furnace.pausedAtTime, static_cast<int64>(300));
    TestEqual(TEXT("two left"), furnace.remainingInputCount, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathHeatTest, "Awaken.Processing.Math.Heat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathHeatTest::RunTest(const FString& Parameters){
    using namespace ProcessingMathTestHelpers;
    // 3.5 (A95 UD24): 4 units of 100 s; the fuel ends at 250 during a skip to 1000: two whole units, the third keeps 50 s.
    FS_ActiveProcessingJob job = makeProcessingJob(0, 4);
    const FS_ProcessingAdvanceResult step = FProcessingMath::advance(job, 100, 1000, 250, 10);
    TestTrue(TEXT("only the whole units completed until then"), step.completedNow == 2 && step.pausedForHeat);
    TestEqual(TEXT("paused at the moment the fuel ended"), job.pausedAtTime, static_cast<int64>(250));
    TestEqual(TEXT("the unit in progress keeps the time already cooked"), job.progressSoFar, static_cast<int64>(50));
    TestEqual(TEXT("the rest of the input stays in the job"), job.remainingInputCount, 2);
    FProcessingMath::advance(job, 100, 5000, FProcessingMath::noLimit, 10);
    TestEqual(TEXT("a paused job does not move"), job.completedUnits, 2);
    FProcessingMath::resume(job, 2000, 100);
    TestEqual(TEXT("relit at 2000: the unit finishes 50 s later"), job.finishTime, static_cast<int64>(2050));
    // The heat end of a B01 light record (PD4).
    TestEqual(TEXT("lit with 120 s of fuel at 500"), FProcessingMath::heatEndTime(true, true, 120.0f, 500), static_cast<int64>(620));
    TestEqual(TEXT("out since 700"), FProcessingMath::heatEndTime(false, true, 0.0f, 700), static_cast<int64>(700));
    TestEqual(TEXT("an infinite light"), FProcessingMath::heatEndTime(true, false, 0.0f, 700), FProcessingMath::noLimit);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathGrowthTest, "Awaken.Processing.Math.Growth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathGrowthTest::RunTest(const FString& Parameters){
    // S3-F22: planted on day 10; the rollover into day 11 ends the partial day and never counts.
    TestFalse(TEXT("the partial day"), FProcessingMath::isGrowingDay(11, 10, E_Season::Spring, false));
    TestTrue(TEXT("the first full day"), FProcessingMath::isGrowingDay(12, 10, E_Season::Spring, false));
    TestTrue(TEXT("Summer and Fall count"), FProcessingMath::isGrowingDay(20, 10, E_Season::Summer, false) && FProcessingMath::isGrowingDay(20, 10, E_Season::Fall, false));
    TestFalse(TEXT("Winter does not"), FProcessingMath::isGrowingDay(20, 10, E_Season::Winter, false));
    TestFalse(TEXT("a Snowy day does not"), FProcessingMath::isGrowingDay(20, 10, E_Season::Fall, true));
    // PD11: a fish cooked at hour 0 with 72 h spoilage.
    TestFalse(TEXT("fresh at 71 h"), FProcessingMath::isSpoiledAt(0, 72.0f, 71 * 3600));
    TestTrue(TEXT("spoiled at 72 h"), FProcessingMath::isSpoiledAt(0, 72.0f, 72 * 3600));
    TestFalse(TEXT("an item that cannot spoil"), FProcessingMath::isSpoiledAt(0, 0.0f, 1000000));
    return true;
}

#endif
