#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HarvestCorpseFramework/HarvestMath.h"

namespace HarvestMathTestHelpers{
    FS_HarvestYieldEntry makeYieldEntry(FName itemId, int32 quantity){
        FS_HarvestYieldEntry entry;
        entry.itemId = itemId;
        entry.quantity = quantity;
        return entry;
    }
}

using namespace HarvestMathTestHelpers;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathRoundingTest, "Awaken.Harvest.Math.Rounding", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathRoundingTest::RunTest(const FString& Parameters){
    // A93 UD12, A98: per entry, halves round up, minimum 1.
    TestEqual(TEXT("2 x 1.0"), FHarvestMath::scaleQuantity(2, 1.0f), 2);
    TestEqual(TEXT("2 x 0.5"), FHarvestMath::scaleQuantity(2, 0.5f), 1);
    TestEqual(TEXT("3 x 0.5 = 1.5 rounds up"), FHarvestMath::scaleQuantity(3, 0.5f), 2);
    TestEqual(TEXT("1 x 0.5 = 0.5 rounds up"), FHarvestMath::scaleQuantity(1, 0.5f), 1);
    TestEqual(TEXT("1 x 0.1 never below 1"), FHarvestMath::scaleQuantity(1, 0.1f), 1);
    TestEqual(TEXT("2 x 0.25 = 0.5 rounds up"), FHarvestMath::scaleQuantity(2, 0.25f), 1);
    TestEqual(TEXT("5 x 0.3 = 1.5 rounds up"), FHarvestMath::scaleQuantity(5, 0.3f), 2);
    TestEqual(TEXT("4 x 0.6 = 2.4 rounds down"), FHarvestMath::scaleQuantity(4, 0.6f), 2);
    TestEqual(TEXT("a zero entry stays zero"), FHarvestMath::scaleQuantity(0, 1.0f), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathYieldTest, "Awaken.Harvest.Math.Yield", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathYieldTest::RunTest(const FString& Parameters){
    TArray<FS_HarvestYieldEntry> deer;
    deer.Add(makeYieldEntry(TEXT("RawMeat"), 2));
    deer.Add(makeYieldEntry(TEXT("Hide"), 1));
    TArray<FS_ItemStack> stacks;

    FHarvestMath::buildYield(deer, 1.0f, false, NAME_None, stacks);
    TestEqual(TEXT("tool: two entries"), stacks.Num(), 2);
    TestEqual(TEXT("tool: 2 meat"), stacks.IsValidIndex(0) ? stacks[0].quantity : -1, 2);
    TestEqual(TEXT("tool: 1 hide"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);

    FHarvestMath::buildYield(deer, 0.5f, false, NAME_None, stacks);
    TestEqual(TEXT("bare: 1 meat"), stacks.IsValidIndex(0) ? stacks[0].quantity : -1, 1);
    TestEqual(TEXT("bare: still 1 hide (minimum 1)"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);

    TArray<FS_HarvestYieldEntry> bandit;
    bandit.Add(makeYieldEntry(TEXT("Cloth"), 1));
    FHarvestMath::buildYield(bandit, 0.5f, true, TEXT("Spear"), stacks);
    TestEqual(TEXT("bandit: cloth + weapon"), stacks.Num(), 2);
    TestEqual(TEXT("bandit: the weapon is never multiplied (HD9)"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);
    FHarvestMath::buildYield(bandit, 1.0f, true, NAME_None, stacks);
    TestEqual(TEXT("bandit without a weapon: cloth only"), stacks.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathTreeIdTest, "Awaken.Harvest.Math.TreeId", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathTreeIdTest::RunTest(const FString& Parameters){
    const FGuid first = FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f);
    TestTrue(TEXT("valid"), first.IsValid());
    TestEqual(TEXT("same input, same id"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestEqual(TEXT("type is case-insensitive"), FHarvestMath::makeTreeId(TEXT("pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestEqual(TEXT("10 cm off stays in the cell"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1010.0f, 1990.0f, 55.0f), 50.0f), first);
    TestNotEqual(TEXT("the next cell is another tree"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1050.0f, 2000.0f, 50.0f), 50.0f), first);
    TestNotEqual(TEXT("another type is another tree"), FHarvestMath::makeTreeId(TEXT("Oak"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestTrue(TEXT("negative coordinates work"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(-1000.0f, -2000.0f, -50.0f), 50.0f).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathRegrowthTest, "Awaken.Harvest.Math.Regrowth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathRegrowthTest::RunTest(const FString& Parameters){
    // regrowDays 12, 3 stages: stage 1 at day 4, stage 2 at day 8, standing at day 12.
    TestEqual(TEXT("day 0: stump"), FHarvestMath::stageForCountedDays(0, 12, 3), 0);
    TestEqual(TEXT("day 3: stump"), FHarvestMath::stageForCountedDays(3, 12, 3), 0);
    TestEqual(TEXT("day 4: stage 1"), FHarvestMath::stageForCountedDays(4, 12, 3), 1);
    TestEqual(TEXT("day 8: stage 2"), FHarvestMath::stageForCountedDays(8, 12, 3), 2);
    TestEqual(TEXT("day 11: stage 2"), FHarvestMath::stageForCountedDays(11, 12, 3), 2);
    TestEqual(TEXT("day 12: standing"), FHarvestMath::stageForCountedDays(12, 12, 3), 3);
    TestEqual(TEXT("day 40: standing, clamped"), FHarvestMath::stageForCountedDays(40, 12, 3), 3);
    // regrowDays 10, 3 stages: ceil(10/3) = 4, ceil(20/3) = 7, 10.
    TestEqual(TEXT("10 days: day 3 stump"), FHarvestMath::stageForCountedDays(3, 10, 3), 0);
    TestEqual(TEXT("10 days: day 4 stage 1"), FHarvestMath::stageForCountedDays(4, 10, 3), 1);
    TestEqual(TEXT("10 days: day 7 stage 2"), FHarvestMath::stageForCountedDays(7, 10, 3), 2);

    const int64 day = FHarvestMath::gameSecondsPerDay;
    FS_TreeRecord record;
    record.cutGameTime = 5 * day;
    record.postponedDays = 2;
    TestEqual(TEXT("counted: 5 days elapsed - 2 postponed"), FHarvestMath::countedDays(record, 10 * day), static_cast<int64>(3));
    TestEqual(TEXT("counted never negative"), FHarvestMath::countedDays(record, 4 * day), static_cast<int64>(0));
    // A93 EX6: counted from the absolute cut time, not from day rollovers. Cut one minute before a rollover: 0 days after it.
    FS_TreeRecord lateCut;
    lateCut.cutGameTime = day - 60;
    TestEqual(TEXT("one minute later: 0 days"), FHarvestMath::countedDays(lateCut, day), static_cast<int64>(0));
    TestEqual(TEXT("a full day later: 1 day"), FHarvestMath::countedDays(lateCut, 2 * day - 60), static_cast<int64>(1));

    FRandomStream stream(1234);
    for(int32 index = 0; index < 50; index++){
        const int32 days = FHarvestMath::rollRegrowDays(10, 12, stream);
        TestTrue(TEXT("rolled in [10, 12]"), days >= 10 && days <= 12);
    }
    TestEqual(TEXT("min above max: both bounds become the smaller value"), FHarvestMath::rollRegrowDays(12, 10, stream), 10);
    return true;
}

#endif
