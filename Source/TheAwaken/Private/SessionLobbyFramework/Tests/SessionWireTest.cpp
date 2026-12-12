#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "SessionLobbyFramework/SessionWire.h"
#include "SessionLobbyFramework/EosSessionTransport.h"
#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"

#if WITH_DEV_AUTOMATION_TESTS

// Step 22. Everything of the EOS transport that runs without EOS: the packet shapes, the room attributes, the visibility rules and
// the run-time choice of transport with its Null fallback. The live part is the two-PC checklist in the Step 22 report.

namespace{
    constexpr int32 eosPacketBytes = 1170;   // EOS_P2P_MAX_PACKET_SIZE in the 5.8 SDK

    /** Splits and puts back together; false when the assembler did not produce exactly one message at the last packet. */
    bool roundTrip(E_SessionWireKind kind, const FString& payload, E_SessionWireKind& kindOut, FString& payloadOut, int32& packetCount){
        const TArray<TArray<uint8>> packets = FSessionWire::splitMessage(kind, 7, payload, eosPacketBytes);
        packetCount = packets.Num();
        FSessionWireAssembler assembler;
        bool completed = false;
        for(int32 index = 0; index < packets.Num(); index++){
            if(packets[index].Num() > eosPacketBytes){
                return false;
            }
            const bool done = assembler.addPacket(TEXT("peer"), packets[index].GetData(), packets[index].Num(), kindOut, payloadOut);
            if(done != (index == packets.Num() - 1)){
                return false;
            }
            completed = done;
        }
        return completed && assembler.getPendingCount() == 0;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionWireClaimTest, "Awaken.SessionLobby.Wire.ClaimAndVerdict", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionWireClaimTest::RunTest(const FString& parameters){
    FS_JoinClaim claim;
    claim.peerId = TEXT("0002a1b2c3d4e5f60718293a4b5c6d7e");
    claim.authToken = FString::ChrN(3000, TEXT('x')) + TEXT("ü-end");   // an ID token is larger than one EOS packet
    claim.store = E_StoreKind::Steam;
    claim.storeAccountId = TEXT("76561190000000001");
    claim.buildInfo.buildNumber = 4321;
    claim.buildInfo.contentHash = TEXT("abc123");
    claim.route = E_JoinRoute::Link;
    claim.inviteSecret = TEXT("secret_1");
    claim.password = TEXT("pa ss");

    E_SessionWireKind kind = E_SessionWireKind::None;
    FString payload;
    int32 packets = 0;
    TestTrue(TEXT("a large claim survives the split"), roundTrip(E_SessionWireKind::Claim, FSessionWire::claimToPayload(claim), kind, payload, packets));
    TestTrue(TEXT("and needs more than one packet"), packets > 1);
    TestEqual(TEXT("the kind is kept"), kind, E_SessionWireKind::Claim);
    FS_JoinClaim parsed;
    TestTrue(TEXT("the claim parses"), FSessionWire::payloadToClaim(payload, parsed));
    TestEqual(TEXT("peerId"), parsed.peerId, claim.peerId);
    TestEqual(TEXT("authToken (with a non-ASCII character)"), parsed.authToken, claim.authToken);
    TestEqual(TEXT("store"), parsed.store, claim.store);
    TestEqual(TEXT("storeAccountId"), parsed.storeAccountId, claim.storeAccountId);
    TestEqual(TEXT("buildNumber"), parsed.buildInfo.buildNumber, claim.buildInfo.buildNumber);
    TestEqual(TEXT("contentHash"), parsed.buildInfo.contentHash, claim.buildInfo.contentHash);
    TestEqual(TEXT("route"), parsed.route, claim.route);
    TestEqual(TEXT("inviteSecret"), parsed.inviteSecret, claim.inviteSecret);
    TestEqual(TEXT("password"), parsed.password, claim.password);

    FS_JoinVerdictPacket verdict;
    verdict.peerId = claim.peerId;
    verdict.allowed = false;
    verdict.failReasonTag = T_Session_JoinFailReason_NotFriend.GetTag();
    verdict.connectAddress = TEXT("EOS:0002a1b2c3d4e5f60718293a4b5c6d7e");
    verdict.settings.visibility = E_SessionVisibility::Locked;
    verdict.settings.maxPlayers = 6;
    verdict.keptUntilText = TEXT("12:30");
    TestTrue(TEXT("a verdict survives the split"), roundTrip(E_SessionWireKind::Verdict, FSessionWire::verdictToPayload(verdict), kind, payload, packets));
    TestEqual(TEXT("a verdict fits one packet"), packets, 1);
    FS_JoinVerdictPacket parsedVerdict;
    TestTrue(TEXT("the verdict parses"), FSessionWire::payloadToVerdict(payload, parsedVerdict));
    TestEqual(TEXT("allowed"), parsedVerdict.allowed, false);
    TestEqual(TEXT("failReasonTag"), parsedVerdict.failReasonTag, verdict.failReasonTag);
    TestEqual(TEXT("connectAddress"), parsedVerdict.connectAddress, verdict.connectAddress);
    TestEqual(TEXT("settings.visibility"), parsedVerdict.settings.visibility, E_SessionVisibility::Locked);
    TestEqual(TEXT("settings.maxPlayers"), parsedVerdict.settings.maxPlayers, 6);
    TestEqual(TEXT("keptUntilText"), parsedVerdict.keptUntilText, verdict.keptUntilText);

    FS_JoinClaim garbage;
    TestFalse(TEXT("a payload that is not JSON is refused"), FSessionWire::payloadToClaim(TEXT("not json"), garbage));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionWireSignalTest, "Awaken.SessionLobby.Wire.StartAndRoomEnded", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionWireSignalTest::RunTest(const FString& parameters){
    E_SessionWireKind kind = E_SessionWireKind::None;
    FString payload;
    int32 packets = 0;
    TestTrue(TEXT("start round trip"), roundTrip(E_SessionWireKind::Start, FSessionWire::startToPayload(TEXT("EOS:abc")), kind, payload, packets));
    FString address;
    TestTrue(TEXT("start parses"), FSessionWire::payloadToStart(payload, address));
    TestEqual(TEXT("the address is kept"), address, FString(TEXT("EOS:abc")));

    TestTrue(TEXT("room ended round trip"), roundTrip(E_SessionWireKind::RoomEnded, FSessionWire::roomEndedToPayload(T_Session_EndReason_Banned.GetTag()), kind, payload, packets));
    FGameplayTag reason;
    TestTrue(TEXT("room ended parses"), FSessionWire::payloadToRoomEnded(payload, reason));
    TestEqual(TEXT("the reason is kept"), reason, T_Session_EndReason_Banned.GetTag());

    TestTrue(TEXT("an unknown tag name still parses"), FSessionWire::payloadToRoomEnded(TEXT("{\"reason\":\"Session.Not.A.Real.Tag\"}"), reason));
    TestFalse(TEXT("but gives no tag"), reason.IsValid());
    TestTrue(TEXT("an empty reason parses"), FSessionWire::payloadToRoomEnded(FSessionWire::roomEndedToPayload(FGameplayTag()), reason));
    TestFalse(TEXT("as no tag"), reason.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionWireAssemblerTest, "Awaken.SessionLobby.Wire.Assembler", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionWireAssemblerTest::RunTest(const FString& parameters){
    const FString longText = FString::ChrN(2500, TEXT('y'));
    const TArray<TArray<uint8>> first = FSessionWire::splitMessage(E_SessionWireKind::Claim, 1, longText, eosPacketBytes);
    const TArray<TArray<uint8>> second = FSessionWire::splitMessage(E_SessionWireKind::Claim, 2, longText, eosPacketBytes);
    TestEqual(TEXT("2500 bytes make three packets"), first.Num(), 3);
    for(const TArray<uint8>& packet : first){
        TestTrue(TEXT("every packet fits EOS_P2P_MAX_PACKET_SIZE"), packet.Num() <= eosPacketBytes);
    }

    E_SessionWireKind kind = E_SessionWireKind::None;
    FString payload;
    FSessionWireAssembler assembler;

    // Two senders at once do not mix.
    TestFalse(TEXT("a: piece 0"), assembler.addPacket(TEXT("a"), first[0].GetData(), first[0].Num(), kind, payload));
    TestFalse(TEXT("b: piece 0"), assembler.addPacket(TEXT("b"), second[0].GetData(), second[0].Num(), kind, payload));
    TestFalse(TEXT("a: piece 1"), assembler.addPacket(TEXT("a"), first[1].GetData(), first[1].Num(), kind, payload));
    TestTrue(TEXT("a: piece 2 completes"), assembler.addPacket(TEXT("a"), first[2].GetData(), first[2].Num(), kind, payload));
    TestEqual(TEXT("a's text is whole"), payload, longText);
    TestEqual(TEXT("b is still waiting"), assembler.getPendingCount(), 1);

    // Out of order: b skips piece 1, so its message is dropped.
    TestFalse(TEXT("b: piece 2 out of order"), assembler.addPacket(TEXT("b"), second[2].GetData(), second[2].Num(), kind, payload));
    TestEqual(TEXT("b's unfinished message is gone"), assembler.getPendingCount(), 0);

    // A bad header is dropped.
    TArray<uint8> bad = first[0];
    bad[0] = 'X';
    TestFalse(TEXT("a wrong magic is dropped"), assembler.addPacket(TEXT("c"), bad.GetData(), bad.Num(), kind, payload));
    bad = first[0];
    bad[2] = FSessionWire::version + 1;
    TestFalse(TEXT("another version is dropped"), assembler.addPacket(TEXT("c"), bad.GetData(), bad.Num(), kind, payload));
    bad = first[0];
    bad[3] = 200;
    TestFalse(TEXT("an unknown kind is dropped"), assembler.addPacket(TEXT("c"), bad.GetData(), bad.Num(), kind, payload));
    const uint8 shortPacket[3] = {'A', 'W', 1};
    TestFalse(TEXT("a packet shorter than the header is dropped"), assembler.addPacket(TEXT("c"), shortPacket, 3, kind, payload));
    TestEqual(TEXT("nothing kept from the bad packets"), assembler.getPendingCount(), 0);

    // Too large to send.
    TestEqual(TEXT("a message over maxMessageBytes is not split"),
        FSessionWire::splitMessage(E_SessionWireKind::Claim, 3, FString::ChrN(FSessionWire::maxMessageBytes + 1, TEXT('z')), eosPacketBytes).Num(), 0);
    TestEqual(TEXT("kind None is never sent"), FSessionWire::splitMessage(E_SessionWireKind::None, 3, TEXT("{}"), eosPacketBytes).Num(), 0);
    TestEqual(TEXT("an empty payload is one packet"), FSessionWire::splitMessage(E_SessionWireKind::Start, 3, FString(), eosPacketBytes).Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionWireRoomTest, "Awaken.SessionLobby.Wire.RoomAndVisibility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionWireRoomTest::RunTest(const FString& parameters){
    // Source keys (G16).
    const FString key = FSessionWire::makeSourceKey(TEXT("0002ABCDEF"));
    TestEqual(TEXT("the source key gives back the lower-case id"), FSessionWire::remoteIdFromSourceKey(key), FString(TEXT("0002abcdef")));
    TestTrue(TEXT("a Null source key gives no id"), FSessionWire::remoteIdFromSourceKey(TEXT("NullSessionTransport_3")).IsEmpty());
    TestTrue(TEXT("another socket gives no id"), FSessionWire::remoteIdFromSourceKey(TEXT("0002abcdef|OtherSocket")).IsEmpty());
    TestTrue(TEXT("a non-hex id gives no id"), FSessionWire::remoteIdFromSourceKey(FString(TEXT("not-hex|")) + FSessionWire::socketName()).IsEmpty());

    // Room attributes.
    FS_RoomInfo info;
    info.roomId = TEXT("lobby-1");
    info.hostDisplayName = TEXT("Host Name");
    info.playerCount = 3;
    info.maxPlayers = 8;
    info.buildNumber = 99;
    info.contentHash = TEXT("hash");
    info.visibility = E_SessionVisibility::Locked;
    info.hasPassword = true;
    TMap<FString, FString> attributes;
    FSessionWire::roomToAttributes(info, attributes);
    TestEqual(TEXT("one attribute per key"), attributes.Num(), FSessionWire::attributeKeys().Num());
    FS_RoomInfo parsed;
    parsed.roomId = TEXT("lobby-1");
    TestTrue(TEXT("the attributes parse"), FSessionWire::attributesToRoom(attributes, parsed));
    TestEqual(TEXT("host name"), parsed.hostDisplayName, info.hostDisplayName);
    TestEqual(TEXT("player count"), parsed.playerCount, 3);
    TestEqual(TEXT("max players"), parsed.maxPlayers, 8);
    TestEqual(TEXT("build"), parsed.buildNumber, 99);
    TestEqual(TEXT("content hash"), parsed.contentHash, info.contentHash);
    TestEqual(TEXT("visibility"), parsed.visibility, E_SessionVisibility::Locked);
    TestTrue(TEXT("password flag"), parsed.hasPassword);
    TestEqual(TEXT("the room id is the lobby's, not an attribute"), parsed.roomId, FString(TEXT("lobby-1")));
    for(const TPair<FString, FString>& attribute : attributes){
        TestFalse(TEXT("no attribute carries a password or secret (acceptance 3)"), attribute.Key.Contains(TEXT("SECRET")) || attribute.Key.Contains(TEXT("SALT")));
    }
    TMap<FString, FString> broken = attributes;
    broken.Remove(TEXT("AWK_BUILD"));
    TestFalse(TEXT("a missing key is not an Awaken room"), FSessionWire::attributesToRoom(broken, parsed));
    broken = attributes;
    broken[TEXT("AWK_VIS")] = TEXT("7");
    TestFalse(TEXT("an unknown visibility is refused"), FSessionWire::attributesToRoom(broken, parsed));
    broken = attributes;
    broken[TEXT("AWK_PLAYERS")] = TEXT("three");
    TestFalse(TEXT("a non-number is refused"), FSessionWire::attributesToRoom(broken, parsed));

    // Visibility (B20 3.2, guide decision 5).
    TSet<FString> friendsOfGuest = {TEXT("0002host")};
    TestTrue(TEXT("Open is listed to anyone"), FSessionWire::isListedFor(E_SessionVisibility::Open, TEXT("0002other"), TSet<FString>()));
    TestTrue(TEXT("Locked is listed to a friend of the host"), FSessionWire::isListedFor(E_SessionVisibility::Locked, TEXT("0002HOST"), friendsOfGuest));
    TestFalse(TEXT("Locked is not listed to anyone else"), FSessionWire::isListedFor(E_SessionVisibility::Locked, TEXT("0002other"), friendsOfGuest));
    TestFalse(TEXT("Locked with an unknown host is not listed"), FSessionWire::isListedFor(E_SessionVisibility::Locked, FString(), friendsOfGuest));
    TestFalse(TEXT("Hidden is never listed"), FSessionWire::isListedFor(E_SessionVisibility::Hidden, TEXT("0002host"), friendsOfGuest));
    TestEqual(TEXT("Open is PUBLICADVERTISED"), FSessionWire::lobbyPermissionFor(E_SessionVisibility::Open), 0);
    TestEqual(TEXT("Locked is PUBLICADVERTISED (filtered by friends)"), FSessionWire::lobbyPermissionFor(E_SessionVisibility::Locked), 0);
    TestEqual(TEXT("Hidden is INVITEONLY"), FSessionWire::lobbyPermissionFor(E_SessionVisibility::Hidden), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionTransportChoiceTest, "Awaken.SessionLobby.Wire.TransportChoice", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionTransportChoiceTest::RunTest(const FString& parameters){
    FString why;
    TestEqual(TEXT("a configured non-EOS class wins"), FSessionWire::chooseTransport(true, false, true, true, why), E_SessionTransportPick::Configured);
    TestEqual(TEXT("EOS when compiled in and running"), FSessionWire::chooseTransport(false, false, true, true, why), E_SessionTransportPick::Eos);
    TestEqual(TEXT("a configured EOS class needs EOS too"), FSessionWire::chooseTransport(true, true, true, true, why), E_SessionTransportPick::Eos);
    TestEqual(TEXT("no platform running: Null"), FSessionWire::chooseTransport(false, false, true, false, why), E_SessionTransportPick::Null);
    TestTrue(TEXT("and the log says why"), why.Contains(TEXT("no EOS platform")));
    TestEqual(TEXT("a configured EOS class without a platform: Null"), FSessionWire::chooseTransport(true, true, true, false, why), E_SessionTransportPick::Null);
    TestEqual(TEXT("no SDK in the build: Null"), FSessionWire::chooseTransport(false, false, false, false, why), E_SessionTransportPick::Null);
    TestTrue(TEXT("and the log names the plugin"), why.Contains(TEXT("EOSShared")));

    // The editor may run an EOS platform, but nobody is signed in to EOS Connect here: not ready, and the EOS transport must fail closed.
    TestFalse(TEXT("EOS is not ready in the test process"), UEosSessionTransport::isEosReady());
    TStrongObjectPtr<UEosSessionTransport> eos(NewObject<UEosSessionTransport>(GetTransientPackage()));
    bool created = true;
    FString roomId = TEXT("unset");
    eos->createRoom(FS_RoomInfo(), [&created, &roomId](bool ok, const FString& newRoomId){
        created = ok;
        roomId = newRoomId;
    });
    TestFalse(TEXT("createRoom fails closed"), created);
    TestTrue(TEXT("with no room id"), roomId.IsEmpty());
    bool joined = true;
    FGameplayTag failReason;
    eos->joinRoom(TEXT("lobby"), [&joined, &failReason](bool ok, const FGameplayTag& reason){
        joined = ok;
        failReason = reason;
    });
    TestFalse(TEXT("joinRoom fails closed"), joined);
    TestEqual(TEXT("with PlatformError"), failReason, T_Session_FailReason_PlatformError.GetTag());
    int32 roomsFound = -1;
    eos->findRooms([&roomsFound](const TArray<FS_RoomInfo>& rooms){
        roomsFound = rooms.Num();
    });
    TestEqual(TEXT("findRooms answers at once with nothing"), roomsFound, 0);
    TestFalse(TEXT("nobody is a friend"), eos->isFriendOfHost(TEXT("0002abc")));
    TArray<FS_PlayerSlot> members;
    eos->getRoomMembers(members);
    TestEqual(TEXT("no room members"), members.Num(), 0);
    eos->sendClaim(FS_JoinClaim());   // must not crash
    eos->leaveRoom();
    return true;
}

#endif
