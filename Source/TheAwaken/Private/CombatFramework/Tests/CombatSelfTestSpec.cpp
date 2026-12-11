// SIM-COMBAT-002: the damage-order checks of Awaken.Combat.SelfTest as an automation test, so a run of Awaken.Combat. executes them.
// It runs in R01's fixture world (a private game world). D1 needs a player pawn and is reported as skipped here; the console command
// in a PIE session still covers it. With today's content the checks that need DT_DamageTypes fail, as Awaken.Combat.DamageTypeTable does.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CombatFramework/CombatSelfTest.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatSelfTestDamageOrder, "Awaken.Combat.SelfTest.DamageOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatSelfTestDamageOrder::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    const FS_CombatSelfTestResult result = CombatSelfTest::run(fixture.world());
    for(const FString& failure : result.failures){
        AddError(FString::Printf(TEXT("Damage order check failed: %s"), *failure));
    }
    for(const FString& skip : result.skipped){
        AddInfo(FString::Printf(TEXT("Skipped in the fixture world: %s"), *skip));
    }
    AddInfo(FString::Printf(TEXT("%d passed, %d failed"), result.passed, result.failed));
    TestTrue(TEXT("at least one damage-order check ran"), result.passed + result.failed > 0);
    return result.failed == 0;
}

#endif
