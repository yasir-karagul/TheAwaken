// SIM-TEST-003: the first automated tests of the Stats framework (Doc R08); K16: the real armor sink.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsArmorSink.h"
#include "StatsFramework/StatsLibrary.h"
#include "CombatFramework/CombatTestDummy.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStatsStaminaMultiplierTest, "Awaken.Stats.StaminaMultiplierClamp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStatsStaminaMultiplierTest::RunTest(const FString& parameters){
    TestTrue(TEXT("a normal multiplier is kept"), FMath::IsNearlyEqual(UAS_CoreVitals::clampStaminaMultiplier(1.0f), 1.0f));
    TestTrue(TEXT("a negative multiplier is not kept"), UAS_CoreVitals::clampStaminaMultiplier(-1.0f) >= 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStatsArmorAggregateTest, "Awaken.Stats.ArmorAggregate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FStatsArmorAggregateTest::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    ACombatTestDummy* dummy = fixture.world()->SpawnActor<ACombatTestDummy>();
    if(!TestNotNull(TEXT("a dummy with an ability system"), dummy)){
        return false;
    }
    // K16: the path the real sink uses writes the AggregatedArmor attribute on the host.
    UStatsLibrary::applyArmorAggregate(dummy, 12.0f);
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(dummy);
    TestTrue(TEXT("AggregatedArmor holds the worn total"), vitals != nullptr && FMath::IsNearlyEqual(vitals->getAggregatedArmor(), 12.0f));
    UStatsArmorSink* sink = NewObject<UStatsArmorSink>();
    sink->applyArmorAggregate_Implementation(nullptr, 5.0f);   // no player: nothing happens, no crash
    TestTrue(TEXT("a call with no player changes nothing"), vitals != nullptr && FMath::IsNearlyEqual(vitals->getAggregatedArmor(), 12.0f));
    return true;
}

#endif
