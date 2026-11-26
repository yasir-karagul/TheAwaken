#include "Misc/AutomationTest.h"
#include "SessionLobbyFramework/SessionRules.h"
#include "SessionLobbyFramework/AwakenSessionSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionRulesTest, "Awaken.SessionLobby.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionRulesTest::RunTest(const FString& parameters){
    FS_SessionSecrets secrets;
    secrets.passwordSalt = FSessionRules::makeSalt();
    secrets.passwordHash = FSessionRules::hashPassword(secrets.hashVersion, secrets.passwordSalt, TEXT("blue fox"));
    TestTrue(TEXT("the right password passes"), FSessionRules::verifyPassword(secrets, TEXT("blue fox")));
    TestFalse(TEXT("a wrong password fails"), FSessionRules::verifyPassword(secrets, TEXT("blue fo")));
    TestFalse(TEXT("the hash is not the password"), secrets.passwordHash.Contains(TEXT("blue")));
    FS_SessionSecrets none;
    TestTrue(TEXT("no password means everyone passes"), FSessionRules::verifyPassword(none, TEXT("anything")));

    TestFalse(TEXT("an empty secret never matches"), FSessionRules::secretsMatch(FString(), FString()));
    TestTrue(TEXT("equal secrets match"), FSessionRules::secretsMatch(TEXT("abc"), TEXT("abc")));

    FString roomId;
    FString secret;
    const FString link = FSessionRules::buildInviteLink(TEXT("room-1"), TEXT("s_3"));
    TestTrue(TEXT("a built link parses"), FSessionRules::parseInviteLink(link, roomId, secret) && roomId == TEXT("room-1") && secret == TEXT("s_3"));
    TestFalse(TEXT("a link with no secret is refused"), FSessionRules::parseInviteLink(TEXT("awaken://join/room-1"), roomId, secret));
    TestFalse(TEXT("a link with a bad character is refused"), FSessionRules::parseInviteLink(TEXT("awaken://join/ro om/s"), roomId, secret));
    TestFalse(TEXT("another scheme is refused"), FSessionRules::parseInviteLink(TEXT("http://join/a/b"), roomId, secret));

    FString clean;
    TestTrue(TEXT("chat is trimmed"), FSessionRules::sanitizeChat(TEXT("  hi there "), 20, clean) && clean == TEXT("hi there"));
    TestFalse(TEXT("empty chat is refused"), FSessionRules::sanitizeChat(TEXT("   "), 20, clean));
    TestFalse(TEXT("too long chat is refused"), FSessionRules::sanitizeChat(TEXT("abcdef"), 5, clean));

    TestEqual(TEXT("a duplicate name gets a suffix"), FSessionRules::makeDisplayLabel(TEXT("Sam"), TEXT("abcdef12"), true), FString(TEXT("Sam #ef12")));
    TestEqual(TEXT("a unique name stays"), FSessionRules::makeDisplayLabel(TEXT("Sam"), TEXT("abcdef12"), false), FString(TEXT("Sam")));
    TestTrue(TEXT("seat 8 of 8 is full"), !FSessionRules::hasFreeSeat(8, 8) && FSessionRules::hasFreeSeat(7, 8));

    TestFalse(TEXT("a removed player's pawn goes, even Downed"), FSessionRules::shouldKeepPawn(E_LeaveCause::Removed, true, true));
    TestFalse(TEXT("a banned player's pawn goes"), FSessionRules::shouldKeepPawn(E_LeaveCause::Banned, true, false));
    TestFalse(TEXT("a failed restore leaves no pawn"), FSessionRules::shouldKeepPawn(E_LeaveCause::RestoreFailed, false, false));
    TestFalse(TEXT("no hold, no kept pawn"), FSessionRules::shouldKeepPawn(E_LeaveCause::ConnectionLost, false, false));
    TestTrue(TEXT("a Downed leaver by choice stays"), FSessionRules::shouldKeepPawn(E_LeaveCause::LeftByChoice, true, true));
    TestFalse(TEXT("a healthy leaver by choice goes"), FSessionRules::shouldKeepPawn(E_LeaveCause::LeftByChoice, true, false));
    TestTrue(TEXT("a lost connection stays"), FSessionRules::shouldKeepPawn(E_LeaveCause::ConnectionLost, true, false));

    FString problem;
    TestTrue(TEXT("the shipped settings pass the data check"), UAwakenSessionSettings::get()->isValid(problem));
    return true;
}

#endif
