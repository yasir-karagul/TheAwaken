// K18 (PROBLEMS_AND_ACTIONS row 32): Combat's real throw-impact sink. A thrown item hurts what it hits; a thrown weapon loses one use.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CombatFramework/CombatServices.h"
#include "CombatFramework/CombatTestDummy.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatThrowImpactTest, "Awaken.Combat.ThrowImpact", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatThrowImpactTest::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    UCombatServices* combat = UCombatServices::get(fixture.world());
    if(!TestNotNull(TEXT("Combat services"), combat)){
        return false;
    }
    UDA_ItemDefinition* stone = fixture.addHeavy(TEXT("ThrowStone"), 1, 15.0f);
    UDA_ItemDefinition* knife = fixture.addInstanced(TEXT("ThrowKnife"), 5, 2.0f);
    knife->weaponType = E_WeaponType::Thrown;
    knife->damage = 25.0f;
    knife->durabilityLossPerUse = 1.0f;

    ACombatTestDummy* target = fixture.world()->SpawnActorDeferred<ACombatTestDummy>(ACombatTestDummy::StaticClass(), FTransform(FVector(400.0f, 0.0f, 100.0f)));
    target->maxHP = 1000.0f;
    target->FinishSpawning(FTransform(FVector(400.0f, 0.0f, 100.0f)));
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(target);
    if(!TestNotNull(TEXT("the target has vitals"), vitals)){
        return false;
    }

    FS_InventoryEntry stoneEntry;
    stoneEntry.itemId = stone->itemId;
    stoneEntry.totalQuantity = 1;
    const float before = vitals->getCurrentHP();
    TestTrue(TEXT("a thrown stone lands"), combat->applyThrowImpact_Implementation(target, nullptr, stoneEntry, 15.0f, target->GetActorLocation()));
    TestTrue(TEXT("and hurt the target (no longer a stub)"), vitals->getCurrentHP() < before);

    FS_InventoryEntry knifeEntry;
    knifeEntry.itemId = knife->itemId;
    knifeEntry.totalQuantity = 1;
    knifeEntry.instanceId = FGuid::NewGuid();
    knifeEntry.state.durability = 2.0f;
    TestTrue(TEXT("a thrown knife with uses left lands"), combat->applyThrowImpact_Implementation(target, nullptr, knifeEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("and lost one use"), FMath::IsNearlyEqual(knifeEntry.state.durability, 1.0f));
    TestFalse(TEXT("its last use breaks it: it does not land"), combat->applyThrowImpact_Implementation(target, nullptr, knifeEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("a missing target lands without a hit"), combat->applyThrowImpact_Implementation(nullptr, nullptr, stoneEntry, 15.0f, FVector::ZeroVector));

    // R03 v1.4 (OI-14): a bomb explodes where it lands, hurts the target through the blast, and is spent.
    UDA_ItemDefinition* bomb = fixture.addHeavy(TEXT("ThrowBomb"), 1, 5.0f);
    bomb->explosionRadius = 300.0f;
    bomb->explosionDamage = 40.0f;
    FS_InventoryEntry bombEntry;
    bombEntry.itemId = bomb->itemId;
    bombEntry.totalQuantity = 1;
    const float beforeBlast = vitals->getCurrentHP();
    TestFalse(TEXT("a bomb is spent: it does not land as a loose item"), combat->applyThrowImpact_Implementation(target, nullptr, bombEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("and its blast hurt the target"), vitals->getCurrentHP() < beforeBlast);
    return true;
}

#endif
