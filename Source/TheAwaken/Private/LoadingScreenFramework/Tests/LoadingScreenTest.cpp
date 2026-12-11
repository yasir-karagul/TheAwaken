#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "HAL/PlatformProcess.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "UObject/StrongObjectPtr.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"

namespace{

    /** Sets fade 0 and no screen table, so a test never waits and the minimum show time is 0. Restores everything it touched when it goes out of scope. */
    struct FS_LoadingTestSettingsGuard{
        UAwakenLoadingSettings* settings = GetMutableDefault<UAwakenLoadingSettings>();
        float savedFade = settings->fadeSeconds;
        TSoftObjectPtr<UDataTable> savedTable = settings->screenTable;
        TArray<FS_LoadingReasonRule> savedRules = settings->reasonRules;

        FS_LoadingTestSettingsGuard(){
            settings->fadeSeconds = 0.0f;
            settings->screenTable = nullptr;
        }

        ~FS_LoadingTestSettingsGuard(){
            settings->fadeSeconds = savedFade;
            settings->screenTable = savedTable;
            settings->reasonRules = savedRules;
        }
    };

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingRulesTest, "Awaken.Loading.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingRulesTest::RunTest(const FString& parameters){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();

    const FS_LoadingReasonRule* menuToWorld = settings->findRule(T_Loading_Reason_MenuToWorld);
    if(!TestNotNull(TEXT("MenuToWorld has a rule"), menuToWorld)){
        return false;
    }
    TestEqual(TEXT("MenuToWorld waits for six gates"), menuToWorld->requiredGates.Num(), 6);
    TestTrue(TEXT("MenuToWorld waits for shaders (D10)"), menuToWorld->requiredGates.HasTagExact(T_Loading_Gate_ShadersReady));
    TestTrue(TEXT("MenuToWorld waits for the ground"), menuToWorld->requiredGates.HasTagExact(T_Loading_Gate_GroundReady));

    const FS_LoadingReasonRule* join = settings->findRule(T_Loading_Reason_JoinSession);
    if(!TestNotNull(TEXT("JoinSession has a rule"), join)){
        return false;
    }
    TestFalse(TEXT("a guest does not wait for SaveRestored"), join->requiredGates.HasTagExact(T_Loading_Gate_SaveRestored));
    TestTrue(TEXT("a guest waits for the world state"), join->requiredGates.HasTagExact(T_Loading_Gate_WorldStateReceived));
    TestTrue(TEXT("a guest waits for a sleep skip to end"), join->requiredGates.HasTagExact(T_Loading_Gate_SleepSkipDone));
    TestEqual(TEXT("a join may wait 90 seconds"), join->timeoutSeconds, 90.0f);

    const FS_LoadingReasonRule* subLevel = settings->findRule(T_Loading_Reason_SubLevelEntry);
    if(TestNotNull(TEXT("SubLevelEntry has a rule"), subLevel)){
        TestFalse(TEXT("dungeon entry has no cover"), subLevel->showsCover);
    }
    TestNull(TEXT("an unknown reason has no rule"), settings->findRule(FGameplayTag()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingGatesLiftTest, "Awaken.Loading.GatesLift", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingGatesLiftTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    // D10: ShadersReady is the sixth gate. It normally opens itself (precache done, or the time limit); here it is opened by hand, last.
    const FGameplayTag gates[] = {T_Loading_Gate_MapLoaded, T_Loading_Gate_SaveRestored, T_Loading_Gate_PawnReady, T_Loading_Gate_CharacterRestored, T_Loading_Gate_GroundReady, T_Loading_Gate_ShadersReady};
    for(const FGameplayTag& gate : gates){
        TestTrue(TEXT("the cover stays up before the last gate"), loading->isLoading());
        loading->openGate(gate);
    }
    TestTrue(TEXT("the last gate starts the lift"), loading->getState().phase == E_LoadingPhase::Lifting);

    FTSTicker::GetCoreTicker().Tick(1.0f);   // *Verify* that Tick is public in 5.8; otherwise run this as a latent command
    TestFalse(TEXT("the cover is gone after the fade"), loading->isLoading());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingTimeoutTest, "Awaken.Loading.Timeout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingTimeoutTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    AddExpectedError(TEXT("failureWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    // A rule that waits for one gate and gives up after 0.05 seconds. Settings added by the test are removed again by the guard.
    FS_LoadingReasonRule shortRule;
    shortRule.reasonTag = T_Loading_Reason_MenuToWorld;
    shortRule.showsCover = true;
    shortRule.timeoutSeconds = 0.05f;
    shortRule.requiredGates.AddTag(T_Loading_Gate_MapLoaded);
    guard.settings->reasonRules.Add(shortRule);

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    FPlatformProcess::Sleep(0.1f);               // real time: the timeout counts real seconds
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestTrue(TEXT("a gate that stays closed past the timeout fails the load"), loading->getState().phase == E_LoadingPhase::Failed);

    loading->chooseFailureAction(E_LoadingFailChoice::TryAgain);
    TestTrue(TEXT("Try Again shows the cover again"), loading->getState().phase == E_LoadingPhase::Showing);
    TestEqual(TEXT("Try Again closes every gate"), loading->getState().openGates.Num(), 0);
    TestTrue(TEXT("Try Again keeps the same reason"), loading->getState().reason == FGameplayTag(T_Loading_Reason_MenuToWorld));

    loading->failLoading(loading->getState().reason, T_Loading_FailReason_GateTimeout);
    loading->chooseFailureAction(E_LoadingFailChoice::ReturnToMainMenu);
    TestTrue(TEXT("Return To Main Menu shows the cover again"), loading->getState().phase == E_LoadingPhase::Showing);
    TestEqual(TEXT("Return To Main Menu waits for one gate only"), loading->getState().requiredGates.Num(), 1);
    TestTrue(TEXT("Return To Main Menu waits only for the menu map"), loading->getState().requiredGates.HasTagExact(T_Loading_Gate_MapLoaded));

    loading->openGate(T_Loading_Gate_MapLoaded);   // finish cleanly, so no ticker is left running
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestFalse(TEXT("the cover is gone at the end"), loading->isLoading());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLoadingCoverKeptTest, "Awaken.Loading.CoverKept", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLoadingCoverKeptTest::RunTest(const FString& parameters){
    AddExpectedError(TEXT("coverWidgetClass is not set"), EAutomationExpectedErrorFlags::Contains, 0);
    FS_LoadingTestSettingsGuard guard;

    TStrongObjectPtr<UGameInstance> gameInstance(NewObject<UGameInstance>(GEngine));
    gameInstance->InitializeStandalone();
    ULoadingScreenSubsystem* loading = gameInstance->GetSubsystem<ULoadingScreenSubsystem>();
    if(!TestNotNull(TEXT("the subsystem exists"), loading)){
        return false;
    }

    loading->openGate(T_Loading_Gate_PawnReady);
    TestFalse(TEXT("openGate with no cover is ignored"), loading->isGateOpen(T_Loading_Gate_PawnReady));
    loading->showLoading(T_Loading_Reason_SubLevelEntry);
    TestFalse(TEXT("dungeon entry never puts a cover up"), loading->isLoading());

    loading->showLoading(T_Loading_Reason_MenuToWorld);
    loading->openGate(T_Loading_Gate_MapLoaded);
    loading->showLoading(T_Loading_Reason_ReloadSave);
    TestTrue(TEXT("a second showLoading keeps the cover"), loading->isLoading());
    TestTrue(TEXT("a second showLoading changes the reason"), loading->getState().reason == FGameplayTag(T_Loading_Reason_ReloadSave));
    TestTrue(TEXT("open gates stay open"), loading->isGateOpen(T_Loading_Gate_MapLoaded));

    const FGameplayTag rest[] = {T_Loading_Gate_SaveRestored, T_Loading_Gate_PawnReady, T_Loading_Gate_CharacterRestored, T_Loading_Gate_GroundReady, T_Loading_Gate_ShadersReady};
    for(const FGameplayTag& gate : rest){
        loading->openGate(gate);   // finish cleanly, so no ticker is left running
    }
    FTSTicker::GetCoreTicker().Tick(1.0f);
    TestFalse(TEXT("the cover is gone at the end"), loading->isLoading());
    return true;
}
#endif
