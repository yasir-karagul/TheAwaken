#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "SessionLobbyFramework/NullSessionTransport.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionNullTransportTest, "Awaken.SessionLobby.NullTransport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionNullTransportTest::RunTest(const FString& parameters){
    TStrongObjectPtr<UNullSessionTransport> host(NewObject<UNullSessionTransport>(GetTransientPackage()));
    TStrongObjectPtr<UNullSessionTransport> guest(NewObject<UNullSessionTransport>(GetTransientPackage()));

    FString roomId;
    FS_RoomInfo info;
    info.maxPlayers = 8;
    host->createRoom(info, [&roomId](bool ok, const FString& newRoomId){
        roomId = ok ? newRoomId : FString();
    });
    TestFalse(TEXT("the room got an id"), roomId.IsEmpty());

    int32 claims = 0;
    FString claimedId;
    FString sourceKeySeen;
    host->onClaimReceived.AddLambda([&](const FString& sourceKey, const FS_JoinClaim& claim){
        claims++;
        claimedId = claim.peerId;
        sourceKeySeen = sourceKey;
    });
    int32 verdicts = 0;
    bool verdictAllowed = false;
    guest->onVerdictReceived.AddLambda([&](const FS_JoinVerdictPacket& verdict){
        verdicts++;
        verdictAllowed = verdict.allowed;
    });

    bool joined = false;
    guest->joinRoom(roomId, [&joined](bool ok, const FGameplayTag& failReason){
        joined = ok;
    });
    TestTrue(TEXT("the guest joined the room"), joined);

    FS_JoinClaim claim;
    claim.peerId = TEXT("peer-a");
    guest->sendClaim(claim);
    TestEqual(TEXT("the host saw one claim"), claims, 1);
    TestEqual(TEXT("with the same peerId"), claimedId, FString(TEXT("peer-a")));
    TestFalse(TEXT("and a source key"), sourceKeySeen.IsEmpty());

    FS_JoinVerdictPacket verdict;
    verdict.peerId = TEXT("peer-a");
    verdict.allowed = true;
    host->sendVerdict(sourceKeySeen, verdict);   // to the connection that claimed (G16)
    TestEqual(TEXT("the guest saw one verdict"), verdicts, 1);
    TestTrue(TEXT("and it was the allowed one"), verdictAllowed);

    host->sendVerdict(TEXT("nobody"), verdict);
    TestEqual(TEXT("a verdict for an unknown source reaches nobody"), verdicts, 1);

    TArray<FS_RoomInfo> rooms;
    guest->findRooms([&rooms](const TArray<FS_RoomInfo>& found){
        rooms = found;
    });
    TestEqual(TEXT("a Hidden room is not listed"), rooms.Num(), 0);   // the default visibility of FS_RoomInfo is Hidden

    host->closeRoom(FGameplayTag());
    return true;
}

#endif
