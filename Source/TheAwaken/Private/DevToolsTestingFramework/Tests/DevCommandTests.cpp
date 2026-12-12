// K62 and SIM-TEST-003: the first automated tests of the Dev Tools framework (Doc B22 guide 3.8, 7.3).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DevToolsTestingFramework/AwakenDevCommands.h"
#include "DevToolsTestingFramework/AwakenDevSubsystem.h"
#include "Engine/DataTable.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevCommandRouterTest, "Awaken.Dev.Router", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDevCommandRouterTest::RunTest(const FString& parameters){
    E_DevCommandScope scope = E_DevCommandScope::Host;
    TestTrue(TEXT("Awaken.Net.Emulate is registered"), FAwakenDevCommands::findScope(TEXT("Awaken.Net.Emulate"), scope));
    TestTrue(TEXT("and runs on this machine only (Local)"), scope == E_DevCommandScope::Local);
    TestTrue(TEXT("Awaken.Dev.Ping is registered"), FAwakenDevCommands::findScope(TEXT("Awaken.Dev.Ping"), scope));
    TestTrue(TEXT("and is a Host command"), scope == E_DevCommandScope::Host);
    TestFalse(TEXT("an unknown name is not a command"), FAwakenDevCommands::findScope(TEXT("Awaken.Nope.Nothing"), scope));
    TestFalse(TEXT("no sender may run nothing on the host"), FAwakenDevCommands::isSenderAllowed(nullptr));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevNetEmulateArgumentsTest, "Awaken.Dev.NetEmulateArguments", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDevNetEmulateArgumentsTest::RunTest(const FString& parameters){
    FName name;
    FS_DevNetProfile values;
    FString problem;
    TestTrue(TEXT("Off"), UAwakenDevSubsystem::parseNetArguments({TEXT("off")}, nullptr, name, values, problem));
    TestEqual(TEXT("Off is named Off"), name, FName(TEXT("Off")));
    TestTrue(TEXT("Off has no lag"), values.lagMs == 0 && values.lossPercent == 0);

    TestTrue(TEXT("key=value pairs"), UAwakenDevSubsystem::parseNetArguments({TEXT("lag=120"), TEXT("loss=5"), TEXT("variance=30")}, nullptr, name, values, problem));
    TestTrue(TEXT("read as Custom"), name == FName(TEXT("Custom")) && values.lagMs == 120 && values.lossPercent == 5 && values.lagVarianceMs == 30);
    TestTrue(TEXT("a percent above 100 is capped"), UAwakenDevSubsystem::parseNetArguments({TEXT("loss=250")}, nullptr, name, values, problem) && values.lossPercent == 100);
    TestFalse(TEXT("an unknown key is refused"), UAwakenDevSubsystem::parseNetArguments({TEXT("speed=3")}, nullptr, name, values, problem));
    TestFalse(TEXT("a word that is not a number is refused"), UAwakenDevSubsystem::parseNetArguments({TEXT("lag=lots")}, nullptr, name, values, problem));
    TestFalse(TEXT("no argument is refused"), UAwakenDevSubsystem::parseNetArguments({}, nullptr, name, values, problem));
    TestFalse(TEXT("a profile name with no table is refused"), UAwakenDevSubsystem::parseNetArguments({TEXT("Bad")}, nullptr, name, values, problem));

    UDataTable* table = NewObject<UDataTable>(GetTransientPackage());
    table->RowStruct = FS_DevNetProfile::StaticStruct();
    FS_DevNetProfile bad;
    bad.lagMs = 250;
    bad.lossPercent = 10;
    table->AddRow(TEXT("Bad"), bad);
    TestTrue(TEXT("a row of DT_DevNetProfiles"), UAwakenDevSubsystem::parseNetArguments({TEXT("Bad")}, table, name, values, problem));
    TestTrue(TEXT("with its values"), name == FName(TEXT("Bad")) && values.lagMs == 250 && values.lossPercent == 10);
    TestFalse(TEXT("a row that is not there is refused"), UAwakenDevSubsystem::parseNetArguments({TEXT("Typical")}, table, name, values, problem));
    return true;
}

#endif
