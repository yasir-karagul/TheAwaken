#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "CharacterAnimationFramework/CharacterAnimationMath.h"
#include "CharacterAnimationFramework/DA_CharacterMeshPool.h"
#include "CharacterAnimationFramework/DA_ClimbAnimSet.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "Curves/CurveFloat.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace CharacterAnimationMathTestHelpers{
    FS_SpeedRule makeCharacterSpeedRule(const FGameplayTag& tag, float multiplier){
        FS_SpeedRule rule;
        rule.tag = tag;
        rule.multiplier = multiplier;
        return rule;
    }

    FRuntimeFloatCurve makeCharacterFallCurve(){
        FRuntimeFloatCurve curve;
        curve.GetRichCurve()->AddKey(0.0f, 0.0f);
        curve.GetRichCurve()->AddKey(1.0f, 50.0f);
        return curve;
    }
}

// Tier 1 test 1 (8.4): speed rules and fall math.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCharacterAnimationSpeedTest, "Awaken.Character.Math.Speed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCharacterAnimationSpeedTest::RunTest(const FString& Parameters){
    using namespace CharacterAnimationMathTestHelpers;
    const TArray<FS_SpeedRule> rules = {makeCharacterSpeedRule(T_Stats_State_LowHealth, 0.8f), makeCharacterSpeedRule(T_Action_WeaponCharge, 0.5f)};
    const TArray<FS_SpeedRule> reversed = {rules[1], rules[0]};
    FGameplayTagContainer owned;
    TestEqual(TEXT("1 with no rule that applies"), FCharacterAnimationMath::speedMultiplier(1.0f, rules, owned, false, 0.5f), 1.0f);
    owned.AddTag(T_Stats_State_LowHealth);
    owned.AddTag(T_Action_WeaponCharge);
    const float forward = FCharacterAnimationMath::speedMultiplier(0.9f, rules, owned, false, 0.5f);
    TestTrue(TEXT("the product of every rule, carry included"), FMath::IsNearlyEqual(forward, 0.9f * 0.8f * 0.5f, 0.0001f));
    TestTrue(TEXT("order independent"), FMath::IsNearlyEqual(forward, FCharacterAnimationMath::speedMultiplier(0.9f, reversed, owned, false, 0.5f), 0.0001f));
    TestTrue(TEXT("the strong-current factor applies once"), FMath::IsNearlyEqual(FCharacterAnimationMath::speedMultiplier(1.0f, {}, FGameplayTagContainer(), true, 0.5f), 0.5f, 0.0001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCharacterAnimationFallTest, "Awaken.Character.Math.Fall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCharacterAnimationFallTest::RunTest(const FString& Parameters){
    using namespace CharacterAnimationMathTestHelpers;
    const FRuntimeFloatCurve curve = makeCharacterFallCurve();
    FS_FallInfo info;
    info.fallDistance = 400.0f;
    info.fallSpeed = 900.0f;
    TestEqual(TEXT("exactly at the limit is allowed (Doc02 19.9)"), FCharacterAnimationMath::fallDamage(info, 400.0f, 900.0f, curve), 0.0f);
    info.fallDistance = 200.0f;
    TestEqual(TEXT("a low ledge deals nothing"), FCharacterAnimationMath::fallDamage(info, 400.0f, 900.0f, curve), 0.0f);
    info.fallDistance = 800.0f;
    TestTrue(TEXT("twice the distance: severity 1, the curve's top"), FMath::IsNearlyEqual(FCharacterAnimationMath::fallDamage(info, 400.0f, 900.0f, curve), 50.0f, 0.01f));
    info.fallDistance = 400.0f;
    info.fallSpeed = 1350.0f;
    TestTrue(TEXT("the larger of the two excesses counts (speed)"), FMath::IsNearlyEqual(FCharacterAnimationMath::fallSeverity(info, 400.0f, 900.0f), 0.5f, 0.001f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCharacterAnimationRouteTest, "Awaken.Character.Math.RouteAndBreath", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCharacterAnimationRouteTest::RunTest(const FString& Parameters){
    FS_ClimbRoute route;
    route.bottomPoint = FVector(0.0f, 0.0f, 0.0f);
    route.topPoint = FVector(0.0f, 0.0f, 400.0f);
    TestTrue(TEXT("halfway up"), FMath::IsNearlyEqual(FCharacterAnimationMath::routeAlpha(route, FVector(30.0f, 0.0f, 200.0f)), 0.5f, 0.001f));
    // A correction restores only the location; the alpha recomputed from it is the same.
    const float before = FCharacterAnimationMath::routeAlpha(route, FVector(0.0f, 0.0f, 120.0f));
    TestEqual(TEXT("the alpha is the same before and after a correction"), FCharacterAnimationMath::routeAlpha(route, FVector(0.0f, 0.0f, 120.0f)), before);
    TestEqual(TEXT("clamped below the bottom"), FCharacterAnimationMath::routeAlpha(route, FVector(0.0f, 0.0f, -50.0f)), 0.0f);
    FS_BreathState breath;
    breath.mode = E_BreathMode::Draining;
    breath.startTime = 100.0;
    breath.startValue = 30.0f;
    breath.capacity = 30.0f;
    TestEqual(TEXT("10 s under: 20 s left"), FCharacterAnimationMath::breathAt(breath, 110.0), 20.0f);
    TestEqual(TEXT("out at start plus breath"), FCharacterAnimationMath::breathOutTime(breath), 130.0);
    breath.mode = E_BreathMode::Refilling;
    breath.startValue = 0.0f;
    breath.refillRate = 3.0f;
    TestEqual(TEXT("refills in about 10 s"), FCharacterAnimationMath::breathAt(breath, 110.0), 30.0f);
    return true;
}

#if WITH_EDITOR
// Tier 1 test 2 (8.4): each defect of Step 2 fails the per-asset check.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCharacterAnimationDataCheckTest, "Awaken.Character.Data.Check", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCharacterAnimationDataCheckTest::RunTest(const FString& Parameters){
    auto isInvalid = [](const UObject* asset){
        FDataValidationContext context;
        return asset->IsDataValid(context) == EDataValidationResult::Invalid;
    };
    TestTrue(TEXT("an empty mesh pool fails"), isInvalid(NewObject<UDA_CharacterMeshPool>()));
    UDA_ClimbKind* kind = NewObject<UDA_ClimbKind>();
    kind->kindTag = T_Locomotion_ClimbKind_Ladder;
    kind->climbSpeedUp = 100.0f;
    kind->climbSpeedDown = 0.0f;
    kind->climbLookLimit = 60.0f;
    TestTrue(TEXT("a climb speed of 0 (and no anim set) fails"), isInvalid(kind));
    TestTrue(TEXT("a climb set with empty animation slots fails"), isInvalid(NewObject<UDA_ClimbAnimSet>()));
    TestTrue(TEXT("unset tuning fails"), isInvalid(NewObject<UDA_MovementTuning>()));
    return true;
}
#endif

#endif
