// Private/InteractionFrameworkExtension/Tests/InteractionExtensionTest.cpp
// Doc B11 guide Step 12. They test the real rules and the tag registration. Anything with two machines stays manual.
#include "Misc/AutomationTest.h"
#include "InteractionFrameworkExtension/InteractionGrabRules.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"

// *Verify* the flag names against 5.8, as in InteractionCoreTest.cpp.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractionExtensionTagsTest, "Awaken.InteractionExtension.Tags", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInteractionExtensionTagsTest::RunTest(const FString& parameters){
    const TArray<FGameplayTag> tags = {
        T_Interaction_Door.GetTag(), T_Interaction_Window.GetTag(), T_Interaction_Fence.GetTag(), T_Interaction_Furniture.GetTag(),
        T_Interaction_Container.GetTag(), T_Interaction_FireSource.GetTag(), T_Interaction_Machine.GetTag(), T_Interaction_Generator.GetTag(),
        T_Interaction_WorldObject.GetTag(), T_Interaction_Throwable.GetTag(), T_Interaction_Placeable.GetTag(), T_Interaction_Escape.GetTag(),
        T_Interaction_Revive.GetTag(), T_Interaction_Climb.GetTag(), T_Interaction_Rope.GetTag(),
        T_Interaction_HoldToActivateCompleted.GetTag(), T_Interaction_ToggleStateChanged.GetTag(), T_Interaction_GrabBegun.GetTag(), T_Interaction_GrabEnded.GetTag()
    };
    for(const FGameplayTag& tag : tags){
        TestTrue(FString::Printf(TEXT("%s is registered"), *tag.ToString()), tag.IsValid());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractionGrabRulesTest, "Awaken.InteractionExtension.GrabRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInteractionGrabRulesTest::RunTest(const FString& parameters){
    const FVector eye(0.0f, 0.0f, 160.0f);
    TestEqual(TEXT("a point inside reach is unchanged"), FInteractionGrabRules::clampToReach(eye, FVector(200.0f, 0.0f, 160.0f), 300.0f), FVector(200.0f, 0.0f, 160.0f));
    TestEqual(TEXT("exactly at reach is allowed (inclusive, Doc02 19.9)"), FInteractionGrabRules::clampToReach(eye, FVector(300.0f, 0.0f, 160.0f), 300.0f), FVector(300.0f, 0.0f, 160.0f));
    const FVector pulled = FInteractionGrabRules::clampToReach(eye, FVector(600.0f, 0.0f, 160.0f), 300.0f);
    TestTrue(TEXT("beyond reach is pulled back onto it"), FMath::IsNearlyEqual(FVector::Dist(eye, pulled), 300.0, 0.01));

    TestEqual(TEXT("a step inside the limit is allowed"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(10.0f, 0.0f, 0.0f), 15.0f), FVector(10.0f, 0.0f, 0.0f));
    TestEqual(TEXT("exactly the limit is allowed"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(15.0f, 0.0f, 0.0f), 15.0f), FVector(15.0f, 0.0f, 0.0f));
    const FVector limited = FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(100.0f, 0.0f, 0.0f), 15.0f);
    TestTrue(TEXT("a longer step is cut to the limit"), FMath::IsNearlyEqual(limited.X, 15.0, 0.01));
    TestTrue(TEXT("no time elapsed means no movement"), FInteractionGrabRules::limitStep(FVector::ZeroVector, FVector(100.0f, 0.0f, 0.0f), 0.0f).IsNearlyZero());
    return true;
}
