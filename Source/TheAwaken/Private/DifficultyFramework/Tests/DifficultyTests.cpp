// SIM-TEST-003: the first automated tests of the Difficulty framework (Doc B13). Pure: no world, no content.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DifficultyFramework/DifficultyProfile.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/02Tags/T_DifficultyFramework.h"

namespace DifficultyTestHelpers{
    UDifficultyProfile* makeProfile(const FGameplayTag& tag){
        UDifficultyProfile* profile = NewObject<UDifficultyProfile>(GetTransientPackage());
        profile->difficultyTag = tag;
        return profile;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDifficultyProfileSetTest, "Awaken.Difficulty.ProfileSet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDifficultyProfileSetTest::RunTest(const FString& parameters){
    using namespace DifficultyTestHelpers;
    TArray<const UDifficultyProfile*> four = {makeProfile(T_Difficulty_Normal), makeProfile(T_Difficulty_Hard), makeProfile(T_Difficulty_Survival), makeProfile(T_Difficulty_Peaceful)};
    TArray<FString> errors;
    TestTrue(TEXT("one profile per difficulty is a valid set"), UDifficultyProfile::validateProfileSet(four, errors));
    TestEqual(TEXT("no errors"), errors.Num(), 0);

    TArray<const UDifficultyProfile*> missing = {four[0], four[1], four[2]};
    errors.Reset();
    TestFalse(TEXT("a missing difficulty fails"), UDifficultyProfile::validateProfileSet(missing, errors));
    TestEqual(TEXT("one error for the missing one"), errors.Num(), 1);

    TArray<const UDifficultyProfile*> twice = four;
    twice.Add(makeProfile(T_Difficulty_Hard));
    errors.Reset();
    TestFalse(TEXT("two profiles for one difficulty fail"), UDifficultyProfile::validateProfileSet(twice, errors));

    TArray<const UDifficultyProfile*> badTag = four;
    badTag.Add(makeProfile(FGameplayTag()));
    errors.Reset();
    TestFalse(TEXT("a profile with no difficulty tag fails"), UDifficultyProfile::validateProfileSet(badTag, errors));

    errors.Reset();
    TestFalse(TEXT("an empty set fails four times"), UDifficultyProfile::validateProfileSet({}, errors));
    TestEqual(TEXT("four errors"), errors.Num(), 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDifficultyTagsTest, "Awaken.Difficulty.Tags", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDifficultyTagsTest::RunTest(const FString& parameters){
    TestTrue(TEXT("Normal"), UDifficultySubsystem::getTagFor(E_Difficulty::Normal) == T_Difficulty_Normal.GetTag());
    TestTrue(TEXT("Hard"), UDifficultySubsystem::getTagFor(E_Difficulty::Hard) == T_Difficulty_Hard.GetTag());
    TestTrue(TEXT("Survival"), UDifficultySubsystem::getTagFor(E_Difficulty::Survival) == T_Difficulty_Survival.GetTag());
    TestTrue(TEXT("Peaceful"), UDifficultySubsystem::getTagFor(E_Difficulty::Peaceful) == T_Difficulty_Peaceful.GetTag());
    TestFalse(TEXT("names for the log are not empty"), UDifficultySubsystem::toDebugString(E_Difficulty::Peaceful).IsEmpty());
    return true;
}

#endif
