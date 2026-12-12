#include "SessionHandshakeFramework/SteamAuthProvider.h"
#include "SessionHandshakeFramework/AwakenHandshakeSettings.h"
#include "SessionHandshakeFramework/PlatformAuthRules.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"   // LogAwakenHandshake
#include "EosConnectAuth.h"
#include "Async/Async.h"
#include "Containers/Ticker.h"

// K11. Rules for every body: call back on the game thread, call back exactly once, and return an id the provider verified itself.

#if AWAKEN_WITH_STEAMWORKS
#include "SteamSharedModule.h"
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END

/** Steam SDK state. Steam callbacks run where OnlineSubsystemSteam pumps them (its online thread), so each one hops to the game thread. */
struct FSteamAuthState : public TSharedFromThis<FSteamAuthState>{
    // ---- Guest: the ticket being made for a claim ----
    HAuthTicket pendingTicket = k_HAuthTicketInvalid;
    FS_PackedAuthToken pendingToken;
    TFunction<void(const FString& authToken)> pendingDone;
    FTSTicker::FDelegateHandle pendingFallback;
    TArray<HAuthTicket> issuedTickets;

    // ---- Host: checks in flight and open auth sessions ----
    TMap<uint64, TFunction<void(bool licensed)>> pendingValidations;
    TMap<FString, uint64> openSessions;   // peer id (EOS Product User Id) to Steam id

    CCallbackManual<FSteamAuthState, GetAuthSessionTicketResponse_t> ticketCallback;
    CCallbackManual<FSteamAuthState, ValidateAuthTicketResponse_t> validateCallback;

    void registerCallbacks(){
        ticketCallback.Register(this, &FSteamAuthState::onTicketResponseSteamThread);
        validateCallback.Register(this, &FSteamAuthState::onValidateResponseSteamThread);
    }

    static bool steamDllsLoaded(){
        return FSteamSharedModule::IsAvailable() && FSteamSharedModule::Get().AreSteamDllsLoaded();
    }

    ~FSteamAuthState(){
        FTSTicker::GetCoreTicker().RemoveTicker(pendingFallback);
        if(!steamDllsLoaded()){
            return;   // Steam already went away at shutdown: nothing left to unregister or end
        }
        ticketCallback.Unregister();
        validateCallback.Unregister();
        if(SteamUser() != nullptr){
            for(const HAuthTicket ticket : issuedTickets){
                SteamUser()->CancelAuthTicket(ticket);
            }
            for(const TPair<FString, uint64>& session : openSessions){
                SteamUser()->EndAuthSession(CSteamID(session.Value));
            }
        }
    }

    template<typename WorkType>
    void onGameThread(WorkType&& work){
        TWeakPtr<FSteamAuthState> weakState = AsShared();
        AsyncTask(ENamedThreads::GameThread, [weakState, work = MoveTemp(work)](){
            if(TSharedPtr<FSteamAuthState> state = weakState.Pin()){
                work(*state);
            }
        });
    }

    void finishPendingTicket(){
        FTSTicker::GetCoreTicker().RemoveTicker(pendingFallback);
        pendingFallback.Reset();
        pendingTicket = k_HAuthTicketInvalid;
        TFunction<void(const FString&)> done = MoveTemp(pendingDone);
        pendingDone = nullptr;
        if(done){
            done(FPlatformAuthRules::packToken(pendingToken));
        }
    }

    void onTicketResponseSteamThread(GetAuthSessionTicketResponse_t* response){
        const HAuthTicket ticket = response->m_hAuthTicket;
        const EResult result = response->m_eResult;
        onGameThread([ticket, result](FSteamAuthState& state){
            if(ticket != state.pendingTicket || state.pendingTicket == k_HAuthTicketInvalid){
                return;
            }
            if(result != k_EResultOK){
                UE_LOG(LogAwakenHandshake, Warning, TEXT("Steam could not confirm the auth ticket (EResult %d). It is sent anyway; a Steam host may refuse it."), static_cast<int32>(result));
            }
            state.finishPendingTicket();
        });
    }

    void onValidateResponseSteamThread(ValidateAuthTicketResponse_t* response){
        const uint64 steamId = response->m_SteamID.ConvertToUint64();
        const EAuthSessionResponse answer = response->m_eAuthSessionResponse;
        onGameThread([steamId, answer](FSteamAuthState& state){
            TFunction<void(bool)> done;
            if(!state.pendingValidations.RemoveAndCopyValue(steamId, done)){
                // A later answer for an open session (ticket cancelled, licence lost, VAC). The host keeps the player; B20 owns kicks.
                UE_LOG(LogAwakenHandshake, Verbose, TEXT("Steam auth session change for %llu: %d"), steamId, static_cast<int32>(answer));
                return;
            }
            bool licensed = false;
            if(answer == k_EAuthSessionResponseOK && SteamUser() != nullptr && SteamUtils() != nullptr){
                licensed = SteamUser()->UserHasLicenseForApp(CSteamID(steamId), SteamUtils()->GetAppID()) == k_EUserHasLicenseResultHasLicense;
                if(!licensed){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("Steam user %llu has no licence for this app."), steamId);
                }
            }else{
                UE_LOG(LogAwakenHandshake, Log, TEXT("Steam refused the auth ticket of %llu (EAuthSessionResponse %d)."), steamId, static_cast<int32>(answer));
            }
            done(licensed);
        });
    }
};

bool USteamAuthProvider::isSteamRunning(){
    return FSteamAuthState::steamDllsLoaded()
        && SteamUser() != nullptr && SteamUser()->BLoggedOn() && SteamUtils() != nullptr;
}

FSteamAuthState& USteamAuthProvider::getSteamState(){
    if(!steamState.IsValid()){
        steamState = MakeShared<FSteamAuthState>();
        steamState->registerCallbacks();
    }
    return *steamState;
}

FString USteamAuthProvider::getLocalStoreAccountId() const{
    if(!isSteamRunning()){
        return FString();
    }
    return FString::Printf(TEXT("%llu"), SteamUser()->GetSteamID().ConvertToUint64());   // EOS_Connect_VerifyIdToken reports the Steam id as decimal text
}

void USteamAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    FS_PackedAuthToken token;
    token.eosIdToken = AwakenEosAuth::copyLocalIdToken();
    if(token.eosIdToken.IsEmpty()){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("No EOS ID token: the local player is not signed in to EOS Connect. The host will refuse the join."));
        onDone(FString());
        return;
    }
    if(!isSteamRunning()){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("Steam is not running: the claim carries no Steam ticket. A Steam host will refuse it."));
        onDone(FPlatformAuthRules::packToken(token));
        return;
    }

    FSteamAuthState& state = getSteamState();
    if(state.pendingDone){
        state.finishPendingTicket();   // an earlier claim still waiting: send it now, it is being replaced
    }
    // A new claim means a new join attempt: the tickets of earlier attempts are no longer needed.
    for(const HAuthTicket oldTicket : state.issuedTickets){
        SteamUser()->CancelAuthTicket(oldTicket);
    }
    state.issuedTickets.Reset();

    TArray<uint8> ticketBytes;
    ticketBytes.SetNumZeroed(1024);
    uint32 ticketSize = 0;
    const HAuthTicket ticket = SteamUser()->GetAuthSessionTicket(ticketBytes.GetData(), ticketBytes.Num(), &ticketSize, nullptr);
    if(ticket == k_HAuthTicketInvalid || ticketSize == 0){
        UE_LOG(LogAwakenHandshake, Warning, TEXT("Steam gave no auth ticket. The claim carries none; a Steam host will refuse it."));
        onDone(FPlatformAuthRules::packToken(token));
        return;
    }
    ticketBytes.SetNum(static_cast<int32>(ticketSize));
    token.steamTicketHex = FPlatformAuthRules::bytesToHex(ticketBytes);
    state.issuedTickets.Add(ticket);

    // Steam must register the ticket before the host can check it (GetAuthSessionTicketResponse_t). Wait for that, or send after a short time.
    state.pendingTicket = ticket;
    state.pendingToken = token;
    state.pendingDone = MoveTemp(onDone);
    TWeakPtr<FSteamAuthState> weakState = steamState;
    state.pendingFallback = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([weakState, ticket](float){
        if(TSharedPtr<FSteamAuthState> pinned = weakState.Pin()){
            if(pinned->pendingTicket == ticket){
                pinned->pendingFallback.Reset();   // this one-shot ticker is finished
                pinned->finishPendingTicket();
            }
        }
        return false;
    }), UAwakenHandshakeSettings::get()->steamTicketWaitSeconds);
}

void USteamAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    TWeakObjectPtr<USteamAuthProvider> weakThis(this);
    verifyEosPart(peerId, claim, [weakThis, peerId, claim, onDone = MoveTemp(onDone)](const FS_OwnershipResult& ownership, const FS_PackedAuthToken& token){
        USteamAuthProvider* self = weakThis.Get();
        // The EOS token alone decides when it failed, when the guest is not a Steam player, or when this host cannot ask Steam.
        if(self == nullptr || !ownership.verified || ownership.store != E_StoreKind::Steam || !isSteamRunning()){
            onDone(ownership);
            return;
        }
        if(token.steamTicketHex.IsEmpty()){
            if(UAwakenHandshakeSettings::get()->requireSteamTicketOnSteamHost){
                UE_LOG(LogAwakenHandshake, Log, TEXT("The Steam guest %s sent no Steam ticket. Refused."), *peerId);
                onDone(FS_OwnershipResult());
            }else{
                onDone(ownership);
            }
            return;
        }
        // The Steam id is the one the EOS token was issued to (checkVerifiedToken compared it with the claim), so the ticket is checked
        // against a Steam account EOS already tied to this peer.
        const uint64 steamId = FCString::Strtoui64(*claim.storeAccountId.TrimStartAndEnd(), nullptr, 10);
        const CSteamID steamAccount(steamId);
        TArray<uint8> ticketBytes;
        if(!steamAccount.IsValid() || !steamAccount.BIndividualAccount() || steamAccount == SteamUser()->GetSteamID()
            || !FPlatformAuthRules::hexToBytes(token.steamTicketHex, ticketBytes)){
            UE_LOG(LogAwakenHandshake, Log, TEXT("The Steam ticket or Steam id of %s is malformed. Refused."), *peerId);
            onDone(FS_OwnershipResult());
            return;
        }
        FSteamAuthState& state = self->getSteamState();
        if(const uint64* previous = state.openSessions.Find(peerId)){
            SteamUser()->EndAuthSession(CSteamID(*previous));   // a rejoin: the old session goes first
            state.pendingValidations.Remove(*previous);
            state.openSessions.Remove(peerId);
        }
        const EBeginAuthSessionResult begin = SteamUser()->BeginAuthSession(ticketBytes.GetData(), ticketBytes.Num(), steamAccount);
        if(begin != k_EBeginAuthSessionResultOK){
            UE_LOG(LogAwakenHandshake, Log, TEXT("BeginAuthSession for %s failed (EBeginAuthSessionResult %d). Refused."), *peerId, static_cast<int32>(begin));
            onDone(FS_OwnershipResult());
            return;
        }
        state.openSessions.Add(peerId, steamId);
        state.pendingValidations.Add(steamId, [ownership, onDone](bool licensed){
            onDone(licensed ? ownership : FS_OwnershipResult());   // a refusal ends the session through releasePeer
        });
    });
}

void USteamAuthProvider::releasePeer(const FString& peerId){
    Super::releasePeer(peerId);
    if(!steamState.IsValid()){
        return;
    }
    uint64 steamId = 0;
    if(steamState->openSessions.RemoveAndCopyValue(peerId, steamId)){
        steamState->pendingValidations.Remove(steamId);   // a check still in flight dies quietly
        if(FSteamAuthState::steamDllsLoaded() && SteamUser() != nullptr){
            SteamUser()->EndAuthSession(CSteamID(steamId));   // skipping it leaks the auth session
        }
    }
}

void USteamAuthProvider::BeginDestroy(){
    steamState.Reset();   // cancels open tickets and ends open auth sessions
    Super::BeginDestroy();
}

#else   // no Steamworks in this build (not Win64, or the SteamShared plugin is off): the EOS part alone

struct FSteamAuthState{};

bool USteamAuthProvider::isSteamRunning(){
    return false;
}

FSteamAuthState& USteamAuthProvider::getSteamState(){
    if(!steamState.IsValid()){
        steamState = MakeShared<FSteamAuthState>();
    }
    return *steamState;
}

FString USteamAuthProvider::getLocalStoreAccountId() const{
    return FString();
}

void USteamAuthProvider::requestLocalAuthToken(TFunction<void(const FString& authToken)> onDone){
    FS_PackedAuthToken token;
    token.eosIdToken = AwakenEosAuth::copyLocalIdToken();
    onDone(FPlatformAuthRules::packToken(token));
}

void USteamAuthProvider::verifyPeerOwnership(const FString& peerId, const FS_PeerAuthToken& claim, TFunction<void(const FS_OwnershipResult& ownership)> onDone){
    verifyEosPart(peerId, claim, [onDone = MoveTemp(onDone)](const FS_OwnershipResult& ownership, const FS_PackedAuthToken& token){
        onDone(ownership);
    });
}

void USteamAuthProvider::releasePeer(const FString& peerId){
    Super::releasePeer(peerId);
}

void USteamAuthProvider::BeginDestroy(){
    steamState.Reset();
    Super::BeginDestroy();
}

#endif

E_StoreKind USteamAuthProvider::getStoreKind() const{
    return E_StoreKind::Steam;
}
