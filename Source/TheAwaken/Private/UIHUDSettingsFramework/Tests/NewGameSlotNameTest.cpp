#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UIHUDSettingsFramework/NewGameSetupWidget.h"

// D-131: the slot of a new game is chosen when Start is pressed. Tier 1 test of the pure part (no widget, no world, no disk).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenUINewGameSlotNameTest, "Awaken.UI.NewGameSlotName", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenUINewGameSlotNameTest::RunTest(const FString& Parameters){
    TestEqual(TEXT("no slot yet gives Slot 1"), UNewGameSetupWidget::findFreeSlotName(TArray<FString>()), FString(TEXT("Slot 1")));

    TArray<FString> taken;
    taken.Add(TEXT("Slot 1"));
    TestEqual(TEXT("Slot 1 taken gives Slot 2"), UNewGameSetupWidget::findFreeSlotName(taken), FString(TEXT("Slot 2")));

    taken.Add(TEXT("Slot 3"));
    TestEqual(TEXT("the first gap is used, not the next after the highest"), UNewGameSetupWidget::findFreeSlotName(taken), FString(TEXT("Slot 2")));

    TArray<FString> lowerCase;
    lowerCase.Add(TEXT("slot 1"));
    TestEqual(TEXT("names are compared without regard to case"), UNewGameSetupWidget::findFreeSlotName(lowerCase), FString(TEXT("Slot 2")));

    TArray<FString> others;
    others.Add(TEXT("Handover"));
    others.Add(TEXT("My World"));
    TestEqual(TEXT("folders that are not Slot N do not count"), UNewGameSetupWidget::findFreeSlotName(others), FString(TEXT("Slot 1")));

    TArray<FString> everything;
    for(int32 number = 1; number < 1000; ++number){
        everything.Add(FString::Printf(TEXT("Slot %d"), number));
    }
    TestTrue(TEXT("Slot 1 to Slot 999 all taken gives an empty name"), UNewGameSetupWidget::findFreeSlotName(everything).IsEmpty());

    everything.RemoveAt(500);
    TestEqual(TEXT("one free slot among 999 is found"), UNewGameSetupWidget::findFreeSlotName(everything), FString(TEXT("Slot 501")));
    return true;
}

#endif
