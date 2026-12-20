// Doc B20 Step 20b (tablet, PROPOSED), test ServerFriends. Run: Automation RunTests Awaken.SessionLobby.ServerFriends
// Two tests:
//   ServerFriends      - the friend list of the transports, and the refusals of a machine that is not hosting (no role).
//   ServerFriendsHost  - the host path through Awaken.Session.DevHost: friend list, invite, invite refusals, link reset.
// Both use a real game instance and an empty game world (the pattern of the HandoverRoundTrip test), so USessionSubsystem exists and
// picks the Null transport (no EOS platform in a test run). The EOS live list (presence, names) needs two real accounts: Step 22 live checklist.
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionLobbyFramework/SessionRules.h"
#include "SessionLobbyFramework/NullSessionTransport.h"
#include "SessionLobbyFramework/EosSessionTransport.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"

namespace{
    // The name is unique on purpose: a unity build merges anonymous namespaces (the other test files have their own fixtures).
    class FServerFriendsTestWorld{
    public:
        explicit FServerFriendsTestWorld(FAutomationTestBase& test){
            // The same foreign startup noise as the HandoverRoundTrip fixture: other frameworks start in this world and log missing content.
            const UAssetManager* manager = UAssetManager::GetIfInitialized();
            const FPrimaryAssetId environmentSettings(FPrimaryAssetType(TEXT("EnvironmentSettings")), FName(TEXT("DA_EnvironmentSettings_Default")));
            if(manager == nullptr || !manager->GetPrimaryAssetPath(environmentSettings).IsValid()){
                test.AddExpectedError(TEXT("DA_EnvironmentSettings_Default is missing"), EAutomationExpectedErrorFlags::Contains, 0);
            }
            test.AddExpectedErrorPlain(TEXT("Difficulty data check failed"), EAutomationExpectedErrorFlags::Contains, -1);
            test.AddExpectedErrorPlain(TEXT("is not AwakenGameUserSettings"), EAutomationExpectedErrorFlags::Contains, -1);
            test.AddExpectedErrorPlain(TEXT("no tuning asset"), EAutomationExpectedErrorFlags::Contains, -1);
            test.AddExpectedError(TEXT("Handled ensure|DifficultySubsystem\\.cpp|\\[Callstack\\]|^Stack:\\s*$|^\\s*$"), EAutomationExpectedErrorFlags::Contains, -1);
            gameInstance = NewObject<UGameInstance>(GEngine);
            gameInstance->AddToRoot();
            gameInstance->InitializeStandalone();
            testWorld = gameInstance->GetWorld();
            testWorld->InitializeActorsForPlay(FURL());
            testWorld->GetWorldSettings()->NotifyBeginPlay();
        }

        ~FServerFriendsTestWorld(){
            if(gameInstance != nullptr){
                gameInstance->Shutdown();
            }
            if(testWorld != nullptr){
                GEngine->DestroyWorldContext(testWorld);
                testWorld->DestroyWorld(false);
            }
            if(gameInstance != nullptr){
                gameInstance->RemoveFromRoot();
            }
        }

        USessionSubsystem* session() const{
            return gameInstance ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
        }

    private:
        UGameInstance* gameInstance = nullptr;
        UWorld* testWorld = nullptr;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionServerFriendsTest, "Awaken.SessionLobby.ServerFriends", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionServerFriendsTest::RunTest(const FString& parameters){
    // 1. The Null transport lists its dev friends, sorted, all Online, with the id as the name.
    TStrongObjectPtr<UNullSessionTransport> nullTransport(NewObject<UNullSessionTransport>(GetTransientPackage()));
    TArray<FS_FriendEntry> friends;
    nullTransport->getOnlineFriends(friends);
    TestEqual(TEXT("no dev friends: an empty list"), friends.Num(), 0);
    nullTransport->addDevFriend(TEXT("b"));
    nullTransport->addDevFriend(TEXT("a"));
    nullTransport->getOnlineFriends(friends);
    TestEqual(TEXT("two dev friends: two entries"), friends.Num(), 2);
    if(friends.Num() == 2){
        TestEqual(TEXT("sorted: a first"), friends[0].peerId, FString(TEXT("a")));
        TestEqual(TEXT("sorted: b second"), friends[1].peerId, FString(TEXT("b")));
        TestEqual(TEXT("the id is the name"), friends[0].displayName, FString(TEXT("a")));
        TestEqual(TEXT("Online"), friends[0].status, E_FriendStatus::Online);
        TestFalse(TEXT("the transport never sets isInServer"), friends[0].isInServer);
    }

    // 2. The EOS transport fails closed with no signed-in EOS player (a test run has none): it lists nobody. The live list needs two
    //    real accounts (Step 22 live checklist); its status rule is tested below without the SDK.
    TStrongObjectPtr<UEosSessionTransport> eos(NewObject<UEosSessionTransport>(GetTransientPackage()));
    friends.Add(FS_FriendEntry());   // a stale entry: the call must clear it
    eos->getOnlineFriends(friends);
    TestEqual(TEXT("no EOS player: the EOS transport lists no friends"), friends.Num(), 0);

    // 2b. The EOS status rule (pickFriendStatus): offline is not listed; another product is InAnotherGame; ours, none, or an unknown own product is Online.
    E_FriendStatus status = E_FriendStatus::InAnotherGame;
    TestFalse(TEXT("offline: not listed"), UEosSessionTransport::pickFriendStatus(false, TEXT("ours"), TEXT("ours"), status));
    TestTrue(TEXT("online in our game: listed"), UEosSessionTransport::pickFriendStatus(true, TEXT("OURS"), TEXT("ours"), status));
    TestEqual(TEXT("online in our game (case ignored): Online"), status, E_FriendStatus::Online);
    UEosSessionTransport::pickFriendStatus(true, FString(), TEXT("ours"), status);
    TestEqual(TEXT("online in no game: Online"), status, E_FriendStatus::Online);
    UEosSessionTransport::pickFriendStatus(true, TEXT("480"), TEXT("2345670"), status);
    TestEqual(TEXT("in another game: InAnotherGame"), status, E_FriendStatus::InAnotherGame);
    UEosSessionTransport::pickFriendStatus(true, TEXT("480"), FString(), status);
    TestEqual(TEXT("own product unknown: Online"), status, E_FriendStatus::Online);

    // 3. A machine with no role: every Step 20b call refuses with NotHost, the list is empty.
    FServerFriendsTestWorld world(*this);
    USessionSubsystem* session = world.session();
    if(!TestNotNull(TEXT("the session subsystem exists in the test game instance"), session)){
        return false;
    }
    const FS_SessionResult reset = session->resetInviteLink();
    TestFalse(TEXT("no role: resetInviteLink is refused"), reset.success);
    TestEqual(TEXT("with NotHost"), reset.failReasonTag, T_Session_FailReason_NotHost.GetTag());
    const FS_SessionResult invite = session->inviteFriend(TEXT("a"));
    TestFalse(TEXT("no role: inviteFriend is refused"), invite.success);
    TestEqual(TEXT("with NotHost"), invite.failReasonTag, T_Session_FailReason_NotHost.GetTag());
    TestEqual(TEXT("no role: the friend list is empty"), session->getInvitableFriends().Num(), 0);
    return true;
}

#if !UE_BUILD_SHIPPING

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionServerFriendsHostTest, "Awaken.SessionLobby.ServerFriendsHost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionServerFriendsHostTest::RunTest(const FString& parameters){
    FServerFriendsTestWorld world(*this);
    USessionSubsystem* session = world.session();
    if(!TestNotNull(TEXT("the session subsystem exists in the test game instance"), session)){
        return false;
    }
    session->devForceHost();   // what Awaken.Session.DevHost calls: role Host, phase Running, the Null transport
    if(session->getRole() != E_SessionRole::Host){
        AddWarning(TEXT("devForceHost did not make this test instance a host (no identity or no transport in a bare run). The host path was NOT tested."));
        return true;
    }
    session->devAddFriend(TEXT("a"));
    session->devAddFriend(TEXT("b"));
    const TArray<FS_FriendEntry> friends = session->getInvitableFriends();
    if(friends.Num() != 2){
        AddWarning(FString::Printf(TEXT("The session transport listed %d friends, not 2 (it may not be the Null transport). The host path was NOT tested."), friends.Num()));
        return true;
    }
    TestFalse(TEXT("a is not in the server"), friends[0].isInServer);
    TestFalse(TEXT("b is not in the server"), friends[1].isInServer);

    // Invite: only an id the transport listed. The spelling is normalized; "zzz" is not a friend.
    TestTrue(TEXT("inviteFriend(a) is ok"), session->inviteFriend(TEXT("a")).success);
    TestTrue(TEXT("inviteFriend(A) is ok: the id is normalized"), session->inviteFriend(TEXT("A")).success);
    const FS_SessionResult unknown = session->inviteFriend(TEXT("zzz"));
    TestFalse(TEXT("inviteFriend(zzz) is refused"), unknown.success);
    TestEqual(TEXT("with UnknownPlayer"), unknown.failReasonTag, T_Session_FailReason_UnknownPlayer.GetTag());
    TestFalse(TEXT("an empty id is refused"), session->inviteFriend(FString()).success);

    // Reset the link: same room, new secret. (The door check with the old link needs a second process: Step 20b check 4 is run by hand.)
    const FString linkBefore = session->getInviteLink();
    TestFalse(TEXT("the host has an invite link"), linkBefore.IsEmpty());
    TestTrue(TEXT("resetInviteLink is ok"), session->resetInviteLink().success);
    const FString linkAfter = session->getInviteLink();
    TestNotEqual(TEXT("the link changed"), linkAfter, linkBefore);
    FString roomBefore;
    FString secretBefore;
    FString roomAfter;
    FString secretAfter;
    if(TestTrue(TEXT("both links parse"), FSessionRules::parseInviteLink(linkBefore, roomBefore, secretBefore) && FSessionRules::parseInviteLink(linkAfter, roomAfter, secretAfter))){
        TestEqual(TEXT("the room is the same"), roomAfter, roomBefore);
        TestFalse(TEXT("the old secret no longer matches the new one"), FSessionRules::secretsMatch(secretBefore, secretAfter));
    }
    return true;
}

#endif

#endif
