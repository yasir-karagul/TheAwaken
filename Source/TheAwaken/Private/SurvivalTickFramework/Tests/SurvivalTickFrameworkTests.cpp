// Survival Tick guide, closing section: tests 1 to 6 (tier 1: no world, no game instance). Tests 7 to 10 need a world and are run by hand with the commands.
// Run: Automation RunTests Awaken.Survival
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "GameplayEffect.h"
#include "StructUtils/InstancedStruct.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/SurvivalMathLibrary.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"

namespace{
    FS_IllnessSource makeSurvivalSource(const TCHAR* name, float rate){
        FS_IllnessSource source;
        source.sourceTag = FGameplayTag::RequestGameplayTag(FName(name), false);
        source.ratePerGameHour = rate;
        return source;
    }
}

// ---- Test 1: tier maths (the thresholds of both directions) ------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalTierMathTest, "Awaken.Survival.TierMath", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalTierMathTest::RunTest(const FString& parameters){
    // Hunger: a low value is bad. Tier i begins when value <= threshold. Entry 0 is ignored.
    const TArray<float> hunger = {100.0f, 75.0f, 40.0f, 10.0f};
    TestEqual(TEXT("full is tier 0"), USurvivalMathLibrary::computeTier(100.0f, hunger, false), 0);
    TestEqual(TEXT("76 is still tier 0"), USurvivalMathLibrary::computeTier(76.0f, hunger, false), 0);
    TestEqual(TEXT("75 is tier 1 (the threshold itself counts)"), USurvivalMathLibrary::computeTier(75.0f, hunger, false), 1);
    TestEqual(TEXT("40 is tier 2"), USurvivalMathLibrary::computeTier(40.0f, hunger, false), 2);
    TestEqual(TEXT("10 is tier 3"), USurvivalMathLibrary::computeTier(10.0f, hunger, false), 3);
    TestEqual(TEXT("empty is tier 3"), USurvivalMathLibrary::computeTier(0.0f, hunger, false), 3);

    // Illness: a high value is bad. Tier i begins when value >= threshold.
    const TArray<float> illness = {0.0f, 15.0f, 35.0f, 60.0f, 85.0f};
    TestEqual(TEXT("healthy is tier 0"), USurvivalMathLibrary::computeTier(0.0f, illness, true), 0);
    TestEqual(TEXT("14.9 is tier 0"), USurvivalMathLibrary::computeTier(14.9f, illness, true), 0);
    TestEqual(TEXT("60 is tier 3"), USurvivalMathLibrary::computeTier(60.0f, illness, true), 3);
    TestEqual(TEXT("100 is tier 4"), USurvivalMathLibrary::computeTier(100.0f, illness, true), 4);

    // The data check refuses thresholds that do not get worse.
    TestTrue(TEXT("hunger thresholds are ordered"), USurvivalMathLibrary::areThresholdsOrdered(hunger, false));
    TestTrue(TEXT("illness thresholds are ordered"), USurvivalMathLibrary::areThresholdsOrdered(illness, true));
    TestFalse(TEXT("a tier that begins at a better value than the tier before it is refused"), USurvivalMathLibrary::areThresholdsOrdered({100.0f, 40.0f, 75.0f, 10.0f}, false));

    // One step of the baseline change stays between 0 and the maximum.
    TestEqual(TEXT("the meter does not go below 0"), USurvivalMathLibrary::stepValue(10.0f, -4.0f, 5.0f, 100.0f), 0.0f);
    TestEqual(TEXT("the meter does not go above the maximum"), USurvivalMathLibrary::stepValue(95.0f, 4.0f, 5.0f, 100.0f), 100.0f);
    TestEqual(TEXT("a normal step"), USurvivalMathLibrary::stepValue(50.0f, -4.0f, 2.5f, 100.0f), 40.0f);
    // 5 real seconds of a 1200 second day are 0.1 in-game hours. Without a clock (0) nothing moves.
    TestEqual(TEXT("seconds to game hours"), USurvivalMathLibrary::secondsToGameHours(5.0f, 1200.0f), 0.1f, 0.00001f);
    TestEqual(TEXT("no clock, no time"), USurvivalMathLibrary::secondsToGameHours(5.0f, 0.0f), 0.0f);
    return true;
}

// ---- Test 2: the sleep cost (the worked examples of 3.2a) --------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalSleepCostTest, "Awaken.Survival.SleepCost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalSleepCostTest::RunTest(const FString& parameters){
    auto cost = [](float value){
        return USurvivalMathLibrary::applySleepCost(value, 100.0f, 0.5f, 0.5f, 0.3f);
    };
    TestEqual(TEXT("100 -> 50"), cost(100.0f), 50.0f);
    TestEqual(TEXT("60 -> 30 (at least half keeps half)"), cost(60.0f), 30.0f);
    TestEqual(TEXT("49 -> 15 (below half keeps 30 percent, 14.7 rounds up)"), cost(49.0f), 15.0f);
    TestEqual(TEXT("40 -> 12"), cost(40.0f), 12.0f);
    TestEqual(TEXT("33 -> 10 (9.9 rounds up)"), cost(33.0f), 10.0f);
    TestEqual(TEXT("0 stays 0"), cost(0.0f), 0.0f);
    // Exactly half a point rounds up (Index A96, question 142).
    TestEqual(TEXT("35 -> 11 (10.5)"), cost(35.0f), 11.0f);
    TestEqual(TEXT("25 -> 8 (7.5)"), cost(25.0f), 8.0f);
    // The value is rounded to the shown whole point FIRST, then tested against half of the maximum.
    TestEqual(TEXT("49.6 shows as 50, which is at least half, so 25"), cost(49.6f), 25.0f);
    TestEqual(TEXT("49.4 shows as 49, which is below half, so 15"), cost(49.4f), 15.0f);
    TestEqual(TEXT("0.4 shows as 0 and stays 0"), cost(0.4f), 0.0f);
    return true;
}

// ---- Test 3: the Illness rate (sources add, the same source never stacks, the sum is capped) ---------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalIllnessRateTest, "Awaken.Survival.IllnessRate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalIllnessRateTest::RunTest(const FString& parameters){
    // The sources are real tags, so the Survival Tick module must have registered them. Names that are unknown give an invalid tag
    // and then every source counts as the same one: check that first.
    const FS_IllnessSource water = makeSurvivalSource(TEXT("Survival.IllnessSource.UntreatedWater"), 4.0f);
    const FS_IllnessSource food = makeSurvivalSource(TEXT("Survival.IllnessSource.SpoiledFood"), 5.0f);
    const FS_IllnessSource cold = makeSurvivalSource(TEXT("Survival.IllnessSource.Cold"), 3.0f);
    if(!TestTrue(TEXT("the source tags exist"), water.sourceTag.IsValid() && food.sourceTag.IsValid() && cold.sourceTag.IsValid())){
        return false;
    }
    TestEqual(TEXT("no source, no rate"), USurvivalMathLibrary::sumIllnessRate({}, 10.0f), 0.0f);
    TestEqual(TEXT("one source"), USurvivalMathLibrary::sumIllnessRate({water}, 10.0f), 4.0f);
    TestEqual(TEXT("different sources add"), USurvivalMathLibrary::sumIllnessRate({water, food}, 10.0f), 9.0f);
    TestEqual(TEXT("the same source never stacks with itself"), USurvivalMathLibrary::sumIllnessRate({water, water, food}, 10.0f), 9.0f);
    TestEqual(TEXT("the sum is capped"), USurvivalMathLibrary::sumIllnessRate({water, food, cold}, 10.0f), 10.0f);
    TestEqual(TEXT("a cap below zero means no cap"), USurvivalMathLibrary::sumIllnessRate({water, food, cold}, -1.0f), 12.0f);
    return true;
}

// ---- Test 4: blood washing and the data check of a meter definition ----------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalDataTest, "Awaken.Survival.DataAndBlood", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalDataTest::RunTest(const FString& parameters){
    TestEqual(TEXT("washing 0.25 h at 60 per hour removes 15"), USurvivalMathLibrary::washBlood(30.0f, 60.0f, 0.25f), 15.0f);
    TestEqual(TEXT("blood never goes below 0"), USurvivalMathLibrary::washBlood(10.0f, 60.0f, 1.0f), 0.0f);

    UDA_SurvivalMeterDefinition* definition = NewObject<UDA_SurvivalMeterDefinition>(GetTransientPackage());
    definition->tierThresholds = {100.0f, 75.0f, 40.0f, 10.0f};
    definition->tierEffects.SetNum(4);
    definition->worseWhenHigher = false;
    FString problem;
    TestTrue(TEXT("a well-formed definition passes"), definition->isDefinitionValid(problem));

    definition->tierEffects.SetNum(3);
    TestFalse(TEXT("tier arrays that are not parallel fail"), definition->isDefinitionValid(problem));
    definition->tierEffects.SetNum(4);

    definition->tierEffects[0] = UGameplayEffect::StaticClass();
    TestFalse(TEXT("an effect on tier 0 fails"), definition->isDefinitionValid(problem));
    definition->tierEffects[0] = nullptr;

    definition->tierThresholds = {100.0f, 40.0f, 75.0f, 10.0f};
    TestFalse(TEXT("thresholds that do not get worse fail"), definition->isDefinitionValid(problem));
    definition->tierThresholds = {100.0f, 75.0f, 40.0f, 10.0f};

    definition->hpDrainPerGameHourByTier = {0.0f, 0.0f, 5.0f};
    TestFalse(TEXT("a health drain array of the wrong length fails"), definition->isDefinitionValid(problem));
    definition->hpDrainPerGameHourByTier = {0.0f, 0.0f, 0.0f, 5.0f};
    TestTrue(TEXT("a health drain array of the right length passes"), definition->isDefinitionValid(problem));
    TestEqual(TEXT("the first tier that costs health"), definition->getFirstDrainTier(), 3);
    return true;
}

// ---- Test 5: the save record survives the trip through an instanced struct ---------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalSaveRecordTest, "Awaken.Survival.SaveRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalSaveRecordTest::RunTest(const FString& parameters){
    FS_SurvivalSaveRecord record;
    FS_SurvivalMeterSaveRecord hunger;
    hunger.meterType = E_SurvivalMeterType::Hunger;
    hunger.currentValue = 42.5f;
    FS_SurvivalMeterSaveRecord illness;
    illness.meterType = E_SurvivalMeterType::Illness;
    illness.currentValue = 61.0f;
    FS_IllnessSourceSaveRecord source;
    source.sourceTag = FName(TEXT("Survival.IllnessSource.SpoiledFood"));
    source.timeLeftHours = 3.5f;
    illness.activeSources.Add(source);
    record.meters = {hunger, illness};
    record.bloodAmount = 18.0f;

    const FInstancedStruct snapshot = FInstancedStruct::Make(record);
    const FS_SurvivalSaveRecord* back = snapshot.GetPtr<FS_SurvivalSaveRecord>();
    if(!TestNotNull(TEXT("the struct comes back"), back)){
        return false;
    }
    TestEqual(TEXT("version"), back->version, 1);
    TestEqual(TEXT("two meters"), back->meters.Num(), 2);
    TestEqual(TEXT("hunger value"), back->meters[0].currentValue, 42.5f);
    TestEqual(TEXT("illness value"), back->meters[1].currentValue, 61.0f);
    TestEqual(TEXT("one illness source"), back->meters[1].activeSources.Num(), 1);
    TestEqual(TEXT("its tag name"), back->meters[1].activeSources[0].sourceTag, FName(TEXT("Survival.IllnessSource.SpoiledFood")));
    TestEqual(TEXT("its time left"), back->meters[1].activeSources[0].timeLeftHours, 3.5f);
    TestEqual(TEXT("blood amount"), back->bloodAmount, 18.0f);
    return true;
}

// ---- Test 6: the floor under the stamina multipliers (Step 11.6) -------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalStaminaFloorTest, "Awaken.Survival.StaminaMultiplierFloor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalStaminaFloorTest::RunTest(const FString& parameters){
    const float minimum = UAS_CoreVitals::minStaminaMultiplier;
    TestEqual(TEXT("a normal multiplier is unchanged"), UAS_CoreVitals::clampStaminaMultiplier(0.35f), 0.35f);
    TestEqual(TEXT("a boost is unchanged"), UAS_CoreVitals::clampStaminaMultiplier(1.6f), 1.6f);
    TestEqual(TEXT("zero is raised to the floor"), UAS_CoreVitals::clampStaminaMultiplier(0.0f), minimum);
    TestEqual(TEXT("a negative sum is raised to the floor"), UAS_CoreVitals::clampStaminaMultiplier(-0.4f), minimum);
    TestTrue(TEXT("the floor is above zero, so regeneration can never turn into a drain"), minimum > 0.0f);
    // The worst case of the placeholder tier effects (Hunger -0.25, Thirst -0.25, Illness -0.15 on regeneration) is above the floor,
    // so with the placeholders the floor never changes a result.
    TestTrue(TEXT("the placeholder worst case is above the floor"), 1.0f - 0.25f - 0.25f - 0.15f > minimum);
    return true;
}

#endif
