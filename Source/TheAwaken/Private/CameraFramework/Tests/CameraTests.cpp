// SIM-TEST-003: the first automated test of the Camera framework (Doc B04). Pure: a config made in the test.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CameraFramework/DA_FirstPersonCameraConfig.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CameraFramework/02Tags/T_CameraFramework.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraEyeHeightTest, "Awaken.Camera.EyeHeight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCameraEyeHeightTest::RunTest(const FString& parameters){
    UDA_FirstPersonCameraConfig* config = NewObject<UDA_FirstPersonCameraConfig>(GetTransientPackage());
    config->eyeHeightByStance.Reset();
    config->eyeHeightByStance.Add(T_Camera_Stance_Standing.GetTag(), 165.0f);
    TestTrue(TEXT("a stance's own eye height"), FMath::IsNearlyEqual(UFirstPersonCameraComponent::getEyeHeight(T_Camera_Stance_Standing.GetTag(), config), 165.0f));

    AddExpectedError(TEXT("no eye height for the stance"), EAutomationExpectedErrorFlags::Contains, 1);
    TestTrue(TEXT("an unknown stance falls back to Standing"), FMath::IsNearlyEqual(UFirstPersonCameraComponent::getEyeHeight(FGameplayTag(), config), 165.0f));

    AddExpectedError(TEXT("no camera config"), EAutomationExpectedErrorFlags::Contains, 1);
    TestEqual(TEXT("no config gives 0"), UFirstPersonCameraComponent::getEyeHeight(T_Camera_Stance_Standing.GetTag(), nullptr), 0.0f);
    return true;
}

#endif
