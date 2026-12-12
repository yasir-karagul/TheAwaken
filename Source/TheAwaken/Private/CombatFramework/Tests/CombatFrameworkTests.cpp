// Combat guide, Step 6: the tests that need no world (Doc B22 Tier 1: numbers in, numbers out).
// Run in the editor: Automation RunTests Awaken.Combat
//
// Covered here:   the damage arithmetic (zone, block, front arc, weapon arithmetic, minimum rule), the draw (charge, damage, spread), the swing interval,
//                 the blood amount, the hit zone defaults, that every damage type fits one FS_DamageEvent (Doc R03 A100), and that DT_DamageTypes
//                 has one row per damage type in the right group.
// NOT covered:    the damage ORDER itself, the melee sweep, projectiles, the events and the two-process cases. They need a running world:
//                 do them with the dev commands and the checklist of Step 7.
//
// A test whose content is missing skips itself with a warning, it does not fail:
//   Step 2.3: DT_DamageTypes, assigned in Project Settings -> Game -> Awaken Combat
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"

namespace{
    // A hit that comes from the front: the attacker stands in front of a holder who faces +X, the hit runs from the attacker toward the holder.
    FVector hitFromAngle(float degreesFromFront){
        const float radians = FMath::DegreesToRadians(degreesFromFront);
        return -FVector(FMath::Cos(radians), FMath::Sin(radians), 0.0f);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMathTest, "Awaken.Combat.Math", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatMathTest::RunTest(const FString& parameters){
    // Zones (3.13): the multiplier scales the attack.
    TestEqual(TEXT("head hit doubles the damage"), CombatMath::applyZone(10.0f, 2.0f), 20.0f);
    TestEqual(TEXT("arm hit takes a quarter off"), CombatMath::applyZone(10.0f, 0.75f), 7.5f);
    TestEqual(TEXT("a negative amount counts as zero"), CombatMath::applyZone(-5.0f, 2.0f), 0.0f);

    // Block (3.8): the share that gets through.
    TestEqual(TEXT("block 0.75 lets a quarter through"), CombatMath::applyBlock(20.0f, 0.75f), 5.0f);
    TestEqual(TEXT("block 1 negates the hit"), CombatMath::applyBlock(20.0f, 1.0f), 0.0f);
    TestEqual(TEXT("block 0 changes nothing"), CombatMath::applyBlock(20.0f, 0.0f), 20.0f);
    TestEqual(TEXT("block above 1 is clamped, never negative damage"), CombatMath::applyBlock(20.0f, 2.0f), 0.0f);

    // The front arc (3.8): the holder faces +X, half angle 60.
    const FVector forward(1.0f, 0.0f, 0.0f);
    TestTrue(TEXT("an attacker straight ahead is inside the arc"), CombatMath::isInsideFrontArc(forward, hitFromAngle(0.0f), 60.0f));
    TestTrue(TEXT("59 degrees is inside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(59.0f), 60.0f));
    TestFalse(TEXT("61 degrees is outside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(61.0f), 60.0f));
    TestFalse(TEXT("an attacker behind is outside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(180.0f), 60.0f));
    TestFalse(TEXT("an unknown direction is never inside the arc"), CombatMath::isInsideFrontArc(forward, FVector::ZeroVector, 60.0f));

    // The weapon arithmetic (3.7 step 4): Damage minus (armor times (1 minus penetration)).
    TestEqual(TEXT("armor 6, penetration 50 percent: 10 - 3"), CombatMath::applyWeaponArithmetic(10.0f, 6.0f, 0.5f), 7.0f);
    TestEqual(TEXT("full penetration ignores armor"), CombatMath::applyWeaponArithmetic(10.0f, 6.0f, 1.0f), 10.0f);
    TestEqual(TEXT("armor above the damage gives zero, never below"), CombatMath::applyWeaponArithmetic(10.0f, 20.0f, 0.0f), 0.0f);

    // The minimum rule (3.9): does not undo a dodge or a full block.
    TestEqual(TEXT("stacked armor cannot make a hit do nothing"), CombatMath::applyMinimumAttackDamage(10.0f, 0.0f, 1.0f), 1.0f);
    TestEqual(TEXT("a hit already at zero stays zero (full block)"), CombatMath::applyMinimumAttackDamage(0.0f, 0.0f, 1.0f), 0.0f);
    TestEqual(TEXT("a hit above the minimum is unchanged"), CombatMath::applyMinimumAttackDamage(10.0f, 4.0f, 1.0f), 4.0f);

    // The draw (3.4).
    TestEqual(TEXT("half way through the draw"), CombatMath::getChargeFraction(0.5, 1.0f), 0.5f);
    TestEqual(TEXT("past full draw is clamped to 1"), CombatMath::getChargeFraction(2.0, 1.0f), 1.0f);
    TestEqual(TEXT("a negative elapsed time is 0"), CombatMath::getChargeFraction(-1.0, 1.0f), 0.0f);
    TestEqual(TEXT("a zero draw time is a full draw, never a division by zero"), CombatMath::getChargeFraction(0.1, 0.0f), 1.0f);
    TestEqual(TEXT("charge 0 does the minimum share"), CombatMath::getChargedDamage(20.0f, 0.0f, 0.25f), 5.0f);
    TestEqual(TEXT("charge 1 does full damage"), CombatMath::getChargedDamage(20.0f, 1.0f, 0.25f), 20.0f);
    TestEqual(TEXT("charge 0.5 is half way"), CombatMath::getChargedDamage(20.0f, 0.5f, 0.25f), 12.5f);
    TestEqual(TEXT("charge 0 has the widest cone"), CombatMath::getSpreadHalfAngleDegrees(0.0f, 3.0f), 3.0f);
    TestEqual(TEXT("charge 1 is perfectly accurate"), CombatMath::getSpreadHalfAngleDegrees(1.0f, 3.0f), 0.0f);

    // The swing interval (3.2) and the blood amount (3.12).
    TestEqual(TEXT("attack speed 2 halves the interval"), CombatMath::getAttackIntervalSeconds(0.8f, 2.0f), 0.4f);
    TestTrue(TEXT("attack speed 0 is a very slow weapon, not a division by zero"), CombatMath::getAttackIntervalSeconds(0.8f, 0.0f) > 10.0f);
    TestEqual(TEXT("blood is factor times damage"), CombatMath::getBloodAmount(0.1f, 20.0f), 2.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatHitZonesTest, "Awaken.Combat.HitZones", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatHitZonesTest::RunTest(const FString& parameters){
    // The built-in defaults are the confirmed values of 3.13. The shipped DA_HitZoneMultipliers must start from the same numbers.
    const UDA_HitZoneMultipliers* zones = GetDefault<UDA_HitZoneMultipliers>();
    TestEqual(TEXT("Head is 2.0"), zones->getMultiplier(E_HitZone::Head), 2.0f);
    TestEqual(TEXT("Arm is 0.75"), zones->getMultiplier(E_HitZone::Arm), 0.75f);
    TestEqual(TEXT("Torso is 1.0"), zones->getMultiplier(E_HitZone::Torso), 1.0f);
    TestEqual(TEXT("Leg is 1.0"), zones->getMultiplier(E_HitZone::Leg), 1.0f);

    TestTrue(TEXT("head is a Head bone"), zones->getZoneForBone(FName(TEXT("head"))) == E_HitZone::Head);
    TestTrue(TEXT("upperarm_l is an Arm bone"), zones->getZoneForBone(FName(TEXT("upperarm_l"))) == E_HitZone::Arm);
    TestTrue(TEXT("hand_r is an Arm bone (arm and hand)"), zones->getZoneForBone(FName(TEXT("hand_r"))) == E_HitZone::Arm);
    TestTrue(TEXT("calf_r is a Leg bone"), zones->getZoneForBone(FName(TEXT("calf_r"))) == E_HitZone::Leg);
    TestTrue(TEXT("ik_hand_l is an Arm bone"), zones->getZoneForBone(FName(TEXT("ik_hand_l"))) == E_HitZone::Arm);
    TestTrue(TEXT("ik_foot_r is a Leg bone"), zones->getZoneForBone(FName(TEXT("ik_foot_r"))) == E_HitZone::Leg);
    // Without a mesh there is no parent to walk to, so a finger bone with no entry counts as Torso. With a mesh it takes the zone of its hand.
    TestTrue(TEXT("a bone with no entry and no mesh counts as Torso"), zones->getZoneForBone(FName(TEXT("index_01_l"))) == E_HitZone::Torso);
    TestTrue(TEXT("a bone with no entry counts as Torso"), zones->getZoneForBone(FName(TEXT("spine_03"))) == E_HitZone::Torso);
    TestTrue(TEXT("no bone counts as Torso"), zones->getZoneForBone(NAME_None) == E_HitZone::Torso);

#if WITH_EDITOR
    // The data check passes on the defaults.
    FDataValidationContext context;
    TestTrue(TEXT("the default zone table passes its data check"), zones->IsDataValid(context) != EDataValidationResult::Invalid);
    FDataValidationContext tuningContext;
    TestTrue(TEXT("the default tuning passes its data check"), GetDefault<UDA_CombatTuning>()->IsDataValid(tuningContext) != EDataValidationResult::Invalid);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageEventShapeTest, "Awaken.Combat.DamageEventShape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageEventShapeTest::RunTest(const FString& parameters){
    // Doc R03 A100: every damage type can be written as one FS_DamageEvent, so no downstream framework needs a separate path.
    const TArray<FGameplayTag>& tags = CombatTags::getDamageTypeTags();
    TestEqual(TEXT("eleven damage types"), tags.Num(), 11);
    for(const FGameplayTag& tag : tags){
        FS_DamageEvent damageEvent;
        damageEvent.damageTypeTag = tag;
        damageEvent.amountBefore = 7.0f;
        TestTrue(*FString::Printf(TEXT("%s is a registered tag"), *tag.ToString()), tag.IsValid());
        TestTrue(*FString::Printf(TEXT("%s sits under DamageType"), *tag.ToString()), tag.MatchesTag(FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType")))));
        TestEqual(TEXT("the amount survives"), damageEvent.amountBefore, 7.0f);
        TestTrue(TEXT("the tag survives"), damageEvent.damageTypeTag == tag);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageTypeTableTest, "Awaken.Combat.DamageTypeTable", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageTypeTableTest::RunTest(const FString& parameters){
    const UDataTable* table = UCombatLibrary::getDamageTypeTable();
    if(table == nullptr){
        // SIM-COMBAT-002: a missing table turns every attack into environment damage, so the test fails instead of passing with a warning.
        AddError(TEXT("DT_DamageTypes is not set: create it and assign it in Project Settings -> Game -> Awaken Combat (guide Step 2.3)."));
        return false;
    }
    const TArray<FGameplayTag>& tags = CombatTags::getDamageTypeTags();
    for(const FGameplayTag& tag : tags){
        const bool hasRow = UCombatLibrary::hasDamageTypeRow(tag);
        TestTrue(*FString::Printf(TEXT("DT_DamageTypes has a row for %s"), *tag.ToString()), hasRow);
        if(!hasRow){
            continue;
        }
        const E_DamageGroup expected = (tag == T_DamageType_Melee.GetTag() || tag == T_DamageType_Projectile.GetTag() || tag == T_DamageType_Explosion.GetTag())
            ? E_DamageGroup::Attack : E_DamageGroup::BodyAndEnvironment;
        TestTrue(*FString::Printf(TEXT("%s is in the group the spec gives it (3.9)"), *tag.ToString()), UCombatLibrary::getDamageTypeRow(tag).group == expected);
        // An attack always raises Cosmetic.Event.Combat.Hit (R03 7). Only a ticking drain may turn the event off in the table.
        if(expected == E_DamageGroup::Attack){
            TestTrue(*FString::Printf(TEXT("%s raises the Hit event"), *tag.ToString()), UCombatLibrary::getDamageTypeRow(tag).raisesHitEvent);
        }
    }
    // No stray rows: every row name is one of the eleven tags.
    for(const FName& rowName : table->GetRowNames()){
        bool isKnown = false;
        for(const FGameplayTag& tag : tags){
            if(tag.GetTagName() == rowName){
                isKnown = true;
            }
        }
        TestTrue(*FString::Printf(TEXT("row %s is a known damage type"), *rowName.ToString()), isKnown);
    }
    return true;
}

#endif
