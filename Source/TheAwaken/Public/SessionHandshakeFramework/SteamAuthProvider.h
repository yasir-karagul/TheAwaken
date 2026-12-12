#pragma once
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/EosAuthProvider.h"
#include "SteamAuthProvider.generated.h"

struct FSteamAuthState;

/** K11. The provider of the Steam build. Players sign in to EOS Connect with their Steam account (OnlineSubsystemEOS with Steam as the
 *  login platform), so the identity is the EOS Product User Id here too and Steam and Epic players can share a session.
 *  Guest: sends its EOS Connect ID token plus a Steam auth session ticket.
 *  Host: verifies the ID token like UEosAuthProvider. When the host itself runs on Steam and the guest is a Steam player, it also runs
 *  ISteamUser::BeginAuthSession on the ticket for the Steam id the token was issued to, waits for ValidateAuthTicketResponse_t and checks
 *  UserHasLicenseForApp. The auth session is ended in releasePeer (EndAuthSession).
 *  Steam calls need the SteamShared plugin (Win64) and a running Steam client; without them the EOS part still runs. */
UCLASS()
class THEAWAKEN_API USteamAuthProvider : public UEosAuthProvider{
    GENERATED_BODY()

public:
    virtual E_StoreKind getStoreKind() const override;
    virtual FString getLocalStoreAccountId() const override;
    virtual void requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone) override;
    virtual void verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone) override;
    virtual void releasePeer(const FString& peerId) override;
    virtual void BeginDestroy() override;

    /** True when Steam is compiled in, its DLLs are loaded and the Steam API is signed in on this machine. */
    static bool isSteamRunning();

private:
    /** The Steam SDK state (listeners, open tickets and auth sessions). Defined in the .cpp so this header needs no Steam headers. */
    TSharedPtr<FSteamAuthState> steamState;

    FSteamAuthState& getSteamState();
};
