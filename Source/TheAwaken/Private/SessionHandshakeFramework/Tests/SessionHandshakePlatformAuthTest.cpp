#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "HAL/PlatformTime.h"
#include "SessionHandshakeFramework/PlatformAuthRules.h"
#include "SessionHandshakeFramework/EosAuthProvider.h"
#include "SessionHandshakeFramework/SteamAuthProvider.h"

// K11: the rules the Steam and Epic providers apply after the EOS backend verified a guest's ID token.

namespace{
    const TCHAR* const PeerPuid = TEXT("0002aabbccddeeff00112233445566aa");

    FS_VerifiedPlatformToken makeSteamToken(){
        FS_VerifiedPlatformToken verified;
        verified.ok = true;
        verified.productUserId = TEXT("0002AABBCCDDEEFF00112233445566AA");   // the backend's case is not the connection's
        verified.accountInfoPresent = true;
        verified.store = E_StoreKind::Steam;
        verified.accountId = TEXT("76561197960287930");
        verified.clientId = TEXT("xyzclient");
        verified.deploymentId = TEXT("deploy1");
        return verified;
    }

    FS_PeerAuthToken makeSteamClaim(){
        FS_PeerAuthToken claim;
        claim.token = TEXT("eos:a.b.c");
        claim.store = E_StoreKind::Steam;
        claim.storeAccountId = TEXT("76561197960287930");
        return claim;
    }

    FS_PlatformAuthPolicy makePolicy(){
        FS_PlatformAuthPolicy policy;
        policy.allowedStores = {E_StoreKind::Steam, E_StoreKind::Epic};
        return policy;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakePlatformAuthAcceptTest, "Awaken.SessionHandshake.PlatformAuth.Accept", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakePlatformAuthAcceptTest::RunTest(const FString& parameters){
    FString reason;
    const FS_OwnershipResult steam = FPlatformAuthRules::checkVerifiedToken(makeSteamToken(), PeerPuid, makeSteamClaim(), makePolicy(), reason);
    TestTrue(TEXT("a valid Steam token for the peer is accepted"), steam.verified);
    TestEqual(TEXT("the identity is the verified EOS id, lower case"), steam.accountId, FString(PeerPuid));
    TestTrue(TEXT("the store comes from the token"), steam.store == E_StoreKind::Steam);
    TestTrue(TEXT("no reason on success"), reason.IsEmpty());

    FS_VerifiedPlatformToken epicToken = makeSteamToken();
    epicToken.store = E_StoreKind::Epic;
    epicToken.accountId = TEXT("e1f2a3b4c5d6e7f8a9b0c1d2e3f4a5b6");
    FS_PeerAuthToken epicClaim = makeSteamClaim();
    epicClaim.store = E_StoreKind::Epic;
    epicClaim.storeAccountId = TEXT("E1F2A3B4C5D6E7F8A9B0C1D2E3F4A5B6");
    TestTrue(TEXT("an Epic guest is accepted the same way (crossplay)"), FPlatformAuthRules::checkVerifiedToken(epicToken, PeerPuid, epicClaim, makePolicy(), reason).verified);

    FS_PlatformAuthPolicy strict = makePolicy();
    strict.allowedClientIds = {TEXT("XYZCLIENT")};
    strict.expectedDeploymentId = TEXT("deploy1");
    TestTrue(TEXT("the client and deployment checks pass for the right ones"), FPlatformAuthRules::checkVerifiedToken(makeSteamToken(), PeerPuid, makeSteamClaim(), strict, reason).verified);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakePlatformAuthRefuseTest, "Awaken.SessionHandshake.PlatformAuth.Refuse", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakePlatformAuthRefuseTest::RunTest(const FString& parameters){
    FString reason;
    auto refuses = [this, &reason](const TCHAR* what, const FS_VerifiedPlatformToken& verified, const FString& peerId, const FS_PeerAuthToken& claim, const FS_PlatformAuthPolicy& policy){
        reason.Reset();
        const FS_OwnershipResult result = FPlatformAuthRules::checkVerifiedToken(verified, peerId, claim, policy, reason);
        TestFalse(what, result.verified);
        TestTrue(FString(what) + TEXT(": the id is empty"), result.accountId.IsEmpty());
        TestFalse(FString(what) + TEXT(": a reason is given"), reason.IsEmpty());
    };

    FS_VerifiedPlatformToken notOk = makeSteamToken();
    notOk.ok = false;
    refuses(TEXT("a token the backend did not verify"), notOk, PeerPuid, makeSteamClaim(), makePolicy());

    refuses(TEXT("a valid token of another player"), makeSteamToken(), TEXT("0002ffffffffffffffffffffffffffff"), makeSteamClaim(), makePolicy());
    refuses(TEXT("an empty peer id"), makeSteamToken(), FString(), makeSteamClaim(), makePolicy());

    FS_VerifiedPlatformToken device = makeSteamToken();
    device.accountInfoPresent = false;
    refuses(TEXT("a Device ID login"), device, PeerPuid, makeSteamClaim(), makePolicy());

    FS_VerifiedPlatformToken otherProvider = makeSteamToken();
    otherProvider.store = E_StoreKind::None;
    refuses(TEXT("another identity provider"), otherProvider, PeerPuid, makeSteamClaim(), makePolicy());

    FS_PlatformAuthPolicy epicOnly = makePolicy();
    epicOnly.allowedStores = {E_StoreKind::Epic};
    refuses(TEXT("a store the host does not allow"), makeSteamToken(), PeerPuid, makeSteamClaim(), epicOnly);
    refuses(TEXT("an empty store list"), makeSteamToken(), PeerPuid, makeSteamClaim(), FS_PlatformAuthPolicy());

    FS_PeerAuthToken wrongStore = makeSteamClaim();
    wrongStore.store = E_StoreKind::Epic;
    refuses(TEXT("a claim for another store than the token"), makeSteamToken(), PeerPuid, wrongStore, makePolicy());

    FS_PeerAuthToken wrongAccount = makeSteamClaim();
    wrongAccount.storeAccountId = TEXT("76561197960287931");
    refuses(TEXT("a claim for another Steam account than the token"), makeSteamToken(), PeerPuid, wrongAccount, makePolicy());

    FS_VerifiedPlatformToken noAccount = makeSteamToken();
    noAccount.accountId.Reset();
    refuses(TEXT("a token with no store account id"), noAccount, PeerPuid, makeSteamClaim(), makePolicy());

    FS_PlatformAuthPolicy otherClient = makePolicy();
    otherClient.allowedClientIds = {TEXT("anotherclient")};
    refuses(TEXT("a token issued for another EOS client"), makeSteamToken(), PeerPuid, makeSteamClaim(), otherClient);

    FS_PlatformAuthPolicy otherDeployment = makePolicy();
    otherDeployment.expectedDeploymentId = TEXT("deploy2");
    refuses(TEXT("a token of another deployment"), makeSteamToken(), PeerPuid, makeSteamClaim(), otherDeployment);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakePlatformAuthTokenTest, "Awaken.SessionHandshake.PlatformAuth.TokenFormat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakePlatformAuthTokenTest::RunTest(const FString& parameters){
    FS_PackedAuthToken token;
    TestTrue(TEXT("no EOS token packs to nothing"), FPlatformAuthRules::packToken(token).IsEmpty());

    token.eosIdToken = TEXT("header.payload.signature");
    FS_PackedAuthToken read;
    TestTrue(TEXT("an EOS-only token reads back"), FPlatformAuthRules::unpackToken(FPlatformAuthRules::packToken(token), read));
    TestEqual(TEXT("the EOS part survives"), read.eosIdToken, token.eosIdToken);
    TestTrue(TEXT("no Steam part"), read.steamTicketHex.IsEmpty());

    token.steamTicketHex = TEXT("0A1B2C");
    TestTrue(TEXT("a Steam token reads back"), FPlatformAuthRules::unpackToken(FPlatformAuthRules::packToken(token), read));
    TestEqual(TEXT("the Steam part survives"), read.steamTicketHex, token.steamTicketHex);

    TestFalse(TEXT("empty text"), FPlatformAuthRules::unpackToken(FString(), read));
    TestFalse(TEXT("no prefix"), FPlatformAuthRules::unpackToken(TEXT("a.b.c"), read));
    TestFalse(TEXT("an empty EOS part"), FPlatformAuthRules::unpackToken(TEXT("eos:"), read));
    TestFalse(TEXT("a second part that is not Steam"), FPlatformAuthRules::unpackToken(TEXT("eos:a.b.c|xbox:00"), read));
    TestFalse(TEXT("too many parts"), FPlatformAuthRules::unpackToken(TEXT("eos:a|steam:00|steam:11"), read));
    TestFalse(TEXT("the old Null provider token"), FPlatformAuthRules::unpackToken(TEXT("null-token"), read));

    TArray<uint8> bytes;
    TestTrue(TEXT("hex reads"), FPlatformAuthRules::hexToBytes(TEXT("0a1B2c"), bytes));
    TestEqual(TEXT("three bytes"), bytes.Num(), 3);
    TestEqual(TEXT("and back, upper case"), FPlatformAuthRules::bytesToHex(bytes), FString(TEXT("0A1B2C")));
    TestFalse(TEXT("odd length"), FPlatformAuthRules::hexToBytes(TEXT("abc"), bytes));
    TestFalse(TEXT("not hex"), FPlatformAuthRules::hexToBytes(TEXT("zz"), bytes));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandshakePlatformAuthOfflineProviderTest, "Awaken.SessionHandshake.PlatformAuth.FailsClosedWithoutPlatform", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandshakePlatformAuthOfflineProviderTest::RunTest(const FString& parameters){
    // In the editor no EOS platform is signed in, so both real providers must refuse every guest and report a signed-out local player.
    // Without the EOSShared plugin the stub logs an Error for every check, and an Error log fails an automation test. It is expected here.
    // -1: allowed, not required. With the plugin (AWAKEN_WITH_EOS) the message never comes.
    AddExpectedError(TEXT("no EOS SDK"), EAutomationExpectedErrorFlags::Contains, -1);
    for(UClass* providerClass : {UEosAuthProvider::StaticClass(), USteamAuthProvider::StaticClass()}){
        UPlatformAuthProvider* provider = NewObject<UPlatformAuthProvider>(GetTransientPackage(), providerClass);
        const FString name = providerClass->GetName();
        TestTrue(name + TEXT(": no local EOS id while signed out"), provider->getLocalAccountId().IsEmpty());

        bool tokenAnswered = false;
        FString token;
        provider->requestLocalAuthToken([&tokenAnswered, &token](const FString& authToken){ tokenAnswered = true; token = authToken; });
        TestTrue(name + TEXT(": the token request answers at once"), tokenAnswered);
        TestTrue(name + TEXT(": with no token"), token.IsEmpty());

        // With an EOS platform running (the editor may create one) the backend answers later, so the answer lands in shared state and a
        // latent command waits for it. Never capture locals by reference here: the callback can outlive this function.
        struct FAnswer{ bool answered = false; bool verified = true; };
        TSharedRef<FAnswer> answer = MakeShared<FAnswer>();
        TStrongObjectPtr<UPlatformAuthProvider> keepAlive(provider);
        FS_PeerAuthToken claim;
        claim.token = TEXT("eos:a.b.c");   // not a real JWT: the backend must refuse it
        claim.store = provider->getStoreKind();
        claim.storeAccountId = TEXT("76561197960287930");
        provider->verifyPeerOwnership(PeerPuid, claim, [answer](const FS_OwnershipResult& result){
            answer->answered = true;
            answer->verified = result.verified;
        });
        const double deadline = FPlatformTime::Seconds() + 15.0;
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, answer, keepAlive, name, deadline](){
            if(!answer->answered && FPlatformTime::Seconds() < deadline){
                return false;   // keep waiting
            }
            TestTrue(name + TEXT(": the check answers"), answer->answered);
            TestFalse(name + TEXT(": and refuses"), answer->verified);
            keepAlive->releasePeer(PeerPuid);   // safe with nothing open
            return true;
        }));
    }
    return true;
}
