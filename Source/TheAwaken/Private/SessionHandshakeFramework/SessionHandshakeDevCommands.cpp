// Session Handshake Framework (Doc B05): dev commands for the manual test cases of guide step 14.
// Compiled only when the build is not Shipping (Doc B22 3.1). Run them in the editor console while a PIE session runs (the ` key).
// Every line they print starts with [HS] in the log category LogAwakenHandshake.
#include "CoreMinimal.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/SessionHandshakeDevTools.h"

// The two test classes are declared for every build (UnrealHeaderTool reads the header), so their methods are defined for every build.
FGameplayTag UDevJoinGate::evaluateJoin_Implementation(const FS_PlayerIdentity& identity) const{
    callCount++;
    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] The test join gate was asked about %s (call %d)."), *identity.primaryId, callCount);
    return refuse ? T_Session_JoinFailReason_Banned.GetTag() : FGameplayTag();
}

E_ReturningLookup UDevCharacterLookup::lookupCharacter_Implementation(const TArray<FString>& lookupIds) const{
    callCount++;
    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] The test character lookup was asked (call %d, %d ids)."), callCount, lookupIds.Num());
    return answer;
}

#if !UE_BUILD_SHIPPING

#include "SessionHandshakeFramework/NullPlatformAuthProvider.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "SessionHandshakeFramework/PlayerIdentityComponent.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

// Named so that a unity build never merges these helpers with another file's anonymous namespace.
namespace SessionHandshakeDevCommands{
namespace{

    const double startSeconds = FPlatformTime::Seconds();

    double now(){
        return FPlatformTime::Seconds() - startSeconds;
    }

    USessionHandshakeSubsystem* findHandshake(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<USessionHandshakeSubsystem>() : nullptr;
    }

    UNullPlatformAuthProvider* findNull(USessionHandshakeSubsystem* handshake){
        UNullPlatformAuthProvider* provider = handshake != nullptr ? Cast<UNullPlatformAuthProvider>(handshake->getProvider()) : nullptr;
        if(provider == nullptr){
            UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] The platform provider is not the Null provider. This command needs it."));
        }
        return provider;
    }

    FString arg(const TArray<FString>& args, int32 index){
        return args.IsValidIndex(index) ? args[index] : FString();
    }

    bool isTrue(const FString& text){
        return text.Equals(TEXT("true"), ESearchCase::IgnoreCase) || text.Equals(TEXT("on"), ESearchCase::IgnoreCase) || text == TEXT("1");
    }

    const TCHAR* netModeName(ENetMode netMode){
        switch(netMode){
            case NM_Standalone: return TEXT("STANDALONE (not connected to a host)");
            case NM_DedicatedServer: return TEXT("DEDICATED SERVER");
            case NM_ListenServer: return TEXT("HOST (listen server)");
            case NM_Client: return TEXT("CLIENT (connected)");
            default: return TEXT("UNKNOWN");
        }
    }

    const TCHAR* modeName(E_SessionMode mode){
        switch(mode){
            case E_SessionMode::Offline: return TEXT("Offline");
            case E_SessionMode::P2PCoop: return TEXT("P2PCoop");
            default: return TEXT("DedicatedServer");
        }
    }

    const TCHAR* kindName(E_PlayerIdKind kind){
        switch(kind){
            case E_PlayerIdKind::PlatformAccount: return TEXT("PlatformAccount");
            case E_PlayerIdKind::CachedPlatformAccount: return TEXT("CachedPlatformAccount");
            default: return TEXT("LocalFallback");
        }
    }

    const TCHAR* lookupName(E_ReturningLookup lookup){
        switch(lookup){
            case E_ReturningLookup::NewPlayer: return TEXT("NewPlayer");
            case E_ReturningLookup::ReturningPlayer: return TEXT("ReturningPlayer");
            default: return TEXT("NotChecked");
        }
    }

    // The test objects live until the command that removes them. Rooted so garbage collection never takes them mid-test.
    TWeakObjectPtr<UDevJoinGate> devGate;
    TWeakObjectPtr<UDevCharacterLookup> devLookup;
    TArray<FGameplayMessageListenerHandle> listenerHandles;

    void logIdentity(const FS_PlayerIdentity& identity){
        UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Local identity: primary=%s kind=%s linked=[%s]"), *identity.primaryId, kindName(identity.kind), *FString::Join(identity.linkedIds, TEXT(", ")));
    }

    void addCommand(const TCHAR* name, const TCHAR* help, TFunction<void(const TArray<FString>&, UWorld*)> function){
        // Never freed: a console command lives as long as the editor.
        new FAutoConsoleCommandWithWorldAndArgs(name, help, FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(function));
    }

    void registerAll(){

        addCommand(TEXT("Awaken.Handshake.Status"), TEXT("Awaken.Handshake.Status: mode, identity, build info and the Null provider counters."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] No handshake subsystem."));
                    return;
                }
                const FS_PeerBuildInfo build = handshake->getLocalBuildInfo();
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f mode=%s checkingPeers=%d build=%d hash=%s"), now(), modeName(handshake->getSessionMode()), handshake->isCheckingPeers() ? 1 : 0, build.buildNumber, *build.contentHash);
                logIdentity(handshake->getLocalIdentity());
                if(const UNullPlatformAuthProvider* provider = Cast<UNullPlatformAuthProvider>(handshake->getProvider())){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Null provider: verifies=%d neverAnswers=%d nameNeverAnswers=%d override='%s' account='%s' platformCalls=%d releaseCalls=%d"),
                        provider->verifiesOwnership ? 1 : 0, provider->neverAnswers ? 1 : 0, provider->nameNeverAnswers ? 1 : 0,
                        *provider->accountIdOverride, *provider->localAccountId, provider->platformCallCount, provider->releaseCount);
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Test gate: %s (calls %d). Test lookup: %s (calls %d)."),
                    devGate.IsValid() ? (devGate->refuse ? TEXT("refusing") : TEXT("passing")) : TEXT("none"), devGate.IsValid() ? devGate->callCount : 0,
                    devLookup.IsValid() ? lookupName(devLookup->answer) : TEXT("none"), devLookup.IsValid() ? devLookup->callCount : 0);
            });

        addCommand(TEXT("Awaken.Handshake.Mode"), TEXT("Awaken.Handshake.Mode <offline|host|guest>: offline = Play Offline, host = Host Co-op, guest = a connected guest."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                const FString mode = arg(args, 0);
                if(handshake == nullptr || mode.IsEmpty()){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Mode <offline|host|guest>"));
                    return;
                }
                if(mode.Equals(TEXT("offline"), ESearchCase::IgnoreCase)){
                    handshake->setSessionMode(E_SessionMode::Offline, false);
                }else if(mode.Equals(TEXT("host"), ESearchCase::IgnoreCase)){
                    handshake->setSessionMode(E_SessionMode::P2PCoop, true);
                }else if(mode.Equals(TEXT("guest"), ESearchCase::IgnoreCase)){
                    handshake->setSessionMode(E_SessionMode::P2PCoop, false);
                }else{
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Unknown mode %s."), *mode);
                    return;
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Mode is now %s, checkingPeers=%d."), modeName(handshake->getSessionMode()), handshake->isCheckingPeers() ? 1 : 0);
            });

        addCommand(TEXT("Awaken.Handshake.Null"), TEXT("Awaken.Handshake.Null <verifies|neverAnswers|nameNeverAnswers|override|account|reset> [value]: steer the Null provider."),
            [](const TArray<FString>& args, UWorld* world){
                UNullPlatformAuthProvider* provider = findNull(findHandshake(world));
                if(provider == nullptr){
                    return;
                }
                const FString what = arg(args, 0);
                const FString value = arg(args, 1);
                if(what.Equals(TEXT("verifies"), ESearchCase::IgnoreCase)){
                    provider->verifiesOwnership = isTrue(value);
                }else if(what.Equals(TEXT("neverAnswers"), ESearchCase::IgnoreCase)){
                    provider->neverAnswers = isTrue(value);
                }else if(what.Equals(TEXT("nameNeverAnswers"), ESearchCase::IgnoreCase)){
                    provider->nameNeverAnswers = isTrue(value);
                }else if(what.Equals(TEXT("override"), ESearchCase::IgnoreCase)){
                    provider->accountIdOverride = value;   // empty clears it
                }else if(what.Equals(TEXT("account"), ESearchCase::IgnoreCase)){
                    provider->localAccountId = value;      // empty means signed out
                }else if(what.Equals(TEXT("reset"), ESearchCase::IgnoreCase)){
                    provider->verifiesOwnership = true;
                    provider->neverAnswers = false;
                    provider->nameNeverAnswers = false;
                    provider->accountIdOverride.Reset();
                    provider->localAccountId.Reset();
                    provider->platformCallCount = 0;
                    provider->releaseCount = 0;
                }else{
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Null <verifies|neverAnswers|nameNeverAnswers|override|account|reset> [value]"));
                    return;
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Null provider: verifies=%d neverAnswers=%d nameNeverAnswers=%d override='%s' account='%s'"),
                    provider->verifiesOwnership ? 1 : 0, provider->neverAnswers ? 1 : 0, provider->nameNeverAnswers ? 1 : 0, *provider->accountIdOverride, *provider->localAccountId);
            });

        addCommand(TEXT("Awaken.Handshake.Join"), TEXT("Awaken.Handshake.Join <peerId> [good|badbuild|badhash|nohash|hash=<text>]: submit a claim and run the join pipeline for a fake guest. Mode must be host."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                const FString peerId = arg(args, 0);
                if(handshake == nullptr || peerId.IsEmpty()){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Join <peerId> [good|badbuild|badhash|nohash]"));
                    return;
                }
                FS_PeerBuildInfo build = handshake->getLocalBuildInfo();
                const FString variant = arg(args, 1);
                if(variant.Equals(TEXT("badbuild"), ESearchCase::IgnoreCase)){
                    build.buildNumber += 1;
                }else if(variant.Equals(TEXT("badhash"), ESearchCase::IgnoreCase)){
                    build.contentHash += TEXT("-x");
                }else if(variant.Equals(TEXT("nohash"), ESearchCase::IgnoreCase)){
                    build.contentHash.Reset();
                }else if(variant.StartsWith(TEXT("hash="), ESearchCase::IgnoreCase)){
                    build.contentHash = variant.Mid(5);   // a guest that reports exactly this hash (case 11)
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f join requested for '%s' (%s). Watch for Accepted or Rejected."), now(), *peerId, variant.IsEmpty() ? TEXT("good") : *variant);
                handshake->submitPeerAuthToken(peerId, TEXT("null-token"), E_StoreKind::None, FString());
                handshake->requestJoinSession(peerId, build);
            });

        addCommand(TEXT("Awaken.Handshake.Admission"), TEXT("Awaken.Handshake.Admission <peerId>: does this peer hold a live admission right now?"),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr || arg(args, 0).IsEmpty()){
                    return;
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f hasLiveAdmission('%s') = %d"), now(), *arg(args, 0), handshake->hasLiveAdmission(arg(args, 0)) ? 1 : 0);
            });

        addCommand(TEXT("Awaken.Handshake.Consume"), TEXT("Awaken.Handshake.Consume <peerId>: take the admission (what PostLogin does). A second call must fail."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr || arg(args, 0).IsEmpty()){
                    return;
                }
                FS_JoinValidationResult admitted;
                const bool taken = handshake->tryConsumeAdmission(arg(args, 0), admitted);
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f tryConsumeAdmission('%s') = %d, identity=%s, name=%s, lookup=%s"), now(), *arg(args, 0), taken ? 1 : 0,
                    *admitted.identity.primaryId, *admitted.platformDisplayName, lookupName(admitted.returningLookup));
            });

        addCommand(TEXT("Awaken.Handshake.Release"), TEXT("Awaken.Handshake.Release <peerId>: what B20 calls when a peer leaves or its window ends."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr || arg(args, 0).IsEmpty()){
                    return;
                }
                handshake->releasePeer(arg(args, 0));
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f releasePeer('%s') done. hasLiveAdmission = %d"), now(), *arg(args, 0), handshake->hasLiveAdmission(arg(args, 0)) ? 1 : 0);
            });

        addCommand(TEXT("Awaken.Handshake.Mod"), TEXT("Awaken.Handshake.Mod <name> <hash>: add a content hash contribution on this machine (case 11)."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr || arg(args, 0).IsEmpty() || arg(args, 1).IsEmpty()){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Mod <name> <hash>"));
                    return;
                }
                handshake->addContentHashContribution(FName(*arg(args, 0)), arg(args, 1));
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Local content hash is now %s"), *handshake->getLocalBuildInfo().contentHash);
            });

        addCommand(TEXT("Awaken.Handshake.Gate"), TEXT("Awaken.Handshake.Gate <ban|pass|off>: register a counting join gate that refuses (Banned) or passes, or unregister it."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                const FString mode = arg(args, 0);
                if(handshake == nullptr || mode.IsEmpty()){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Gate <ban|pass|off>"));
                    return;
                }
                if(mode.Equals(TEXT("off"), ESearchCase::IgnoreCase)){
                    if(devGate.IsValid()){
                        handshake->unregisterJoinGate(devGate.Get());
                        devGate->RemoveFromRoot();
                        devGate.Reset();
                    }
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Test gate unregistered."));
                    return;
                }
                if(!devGate.IsValid()){
                    devGate = NewObject<UDevJoinGate>(GetTransientPackage());
                    devGate->AddToRoot();
                }
                devGate->refuse = mode.Equals(TEXT("ban"), ESearchCase::IgnoreCase);
                devGate->callCount = 0;
                handshake->registerJoinGate(devGate.Get());
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Test gate registered: %s."), devGate->refuse ? TEXT("refusing with Banned") : TEXT("passing"));
            });

        addCommand(TEXT("Awaken.Handshake.Lookup"), TEXT("Awaken.Handshake.Lookup <new|returning|off>: register a counting character lookup (replaces Save's for this run), or remove it."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                const FString mode = arg(args, 0);
                if(handshake == nullptr || mode.IsEmpty()){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] Usage: Awaken.Handshake.Lookup <new|returning|off>"));
                    return;
                }
                if(mode.Equals(TEXT("off"), ESearchCase::IgnoreCase)){
                    if(devLookup.IsValid()){
                        devLookup->RemoveFromRoot();
                        devLookup.Reset();
                    }
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Test lookup dropped. It stays registered until another lookup replaces it, so restart PIE to get Save's back."));
                    return;
                }
                if(!devLookup.IsValid()){
                    devLookup = NewObject<UDevCharacterLookup>(GetTransientPackage());
                    devLookup->AddToRoot();
                    devLookup->callCount = 0;
                }
                devLookup->answer = mode.Equals(TEXT("returning"), ESearchCase::IgnoreCase) ? E_ReturningLookup::ReturningPlayer : E_ReturningLookup::NewPlayer;
                handshake->registerCharacterLookup(devLookup.Get());
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Test lookup registered, answers %s."), lookupName(devLookup->answer));
            });

        addCommand(TEXT("Awaken.Handshake.Identity"), TEXT("Awaken.Handshake.Identity [refresh]: print the local identity, or ask the platform again first (cases 14, 15)."),
            [](const TArray<FString>& args, UWorld* world){
                USessionHandshakeSubsystem* handshake = findHandshake(world);
                if(handshake == nullptr){
                    return;
                }
                if(arg(args, 0).Equals(TEXT("refresh"), ESearchCase::IgnoreCase)){
                    logIdentity(handshake->refreshLocalIdentity());
                }else{
                    logIdentity(handshake->getLocalIdentity());
                }
            });

        addCommand(TEXT("Awaken.Handshake.Players"), TEXT("Awaken.Handshake.Players: every PlayerState this machine knows, with its name and its replicated identity (cases 16 to 20). Run it in each Play window."),
            [](const TArray<FString>& args, UWorld* world){
                const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
                if(gameState == nullptr){
                    UE_LOG(LogAwakenHandshake, Warning, TEXT("[HS] No game state in this world."));
                    return;
                }
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f This window is the %s and knows %d player(s)."), now(), netModeName(world->GetNetMode()), gameState->PlayerArray.Num());
                for(const APlayerState* playerState : gameState->PlayerArray){
                    const UPlayerIdentityComponent* component = playerState != nullptr ? playerState->FindComponentByClass<UPlayerIdentityComponent>() : nullptr;
                    if(component == nullptr || !component->hasIdentity()){
                        UE_LOG(LogAwakenHandshake, Log, TEXT("[HS]   %s: name='%s' NO identity yet"), *GetNameSafe(playerState), playerState != nullptr ? *playerState->GetPlayerName() : TEXT(""));
                        continue;
                    }
                    const FS_PlayerIdentity identity = component->getIdentity();
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS]   %s: name='%s' id='%s' kind=%s"), *GetNameSafe(playerState), *playerState->GetPlayerName(), *identity.primaryId, kindName(identity.kind));
                }
            });

        addCommand(TEXT("Awaken.Handshake.Listen"), TEXT("Awaken.Handshake.Listen <on|off>: print every Session.PeerJoinAccepted, Session.PeerJoinRejected and Session.PlayerIdentity.Replicated message."),
            [](const TArray<FString>& args, UWorld* world){
                UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
                UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
                if(messages == nullptr){
                    return;
                }
                for(FGameplayMessageListenerHandle& handle : listenerHandles){
                    handle.Unregister();
                }
                listenerHandles.Reset();
                if(!isTrue(arg(args, 0))){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Listeners removed."));
                    return;
                }
                TFunction<void(FGameplayTag, const FS_PeerJoinAcceptedMessage&)> onAccepted = [](FGameplayTag channel, const FS_PeerJoinAcceptedMessage& message){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f ACCEPTED peer='%s' name='%s'"), now(), *message.peerId, *message.platformDisplayName);
                };
                listenerHandles.Add(messages->RegisterListener<FS_PeerJoinAcceptedMessage>(T_Session_PeerJoinAccepted, MoveTemp(onAccepted)));

                TFunction<void(FGameplayTag, const FS_PeerJoinRejectedMessage&)> onRejected = [](FGameplayTag channel, const FS_PeerJoinRejectedMessage& message){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f REJECTED peer='%s' reason=%s localToRejectedPeer=%d"), now(), *message.peerId, *message.failReasonTag.ToString(), message.localToRejectedPeer ? 1 : 0);
                };
                listenerHandles.Add(messages->RegisterListener<FS_PeerJoinRejectedMessage>(T_Session_PeerJoinRejected, MoveTemp(onRejected)));

                TFunction<void(FGameplayTag, const FS_PlayerIdentityReplicatedMessage&)> onIdentity = [](FGameplayTag channel, const FS_PlayerIdentityReplicatedMessage& message){
                    UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] t=%.2f IDENTITY REPLICATED playerState=%s id='%s' kind=%s"), now(), *GetNameSafe(message.playerState.Get()), *message.primaryId, kindName(message.kind));
                };
                listenerHandles.Add(messages->RegisterListener<FS_PlayerIdentityReplicatedMessage>(T_Session_PlayerIdentity_Replicated, MoveTemp(onIdentity)));
                UE_LOG(LogAwakenHandshake, Log, TEXT("[HS] Listening to the three handshake messages."));
            });
    }

    // Registers every command once, when the module loads.
    struct FRegisterOnLoad{
        FRegisterOnLoad(){
            registerAll();
        }
    };
    FRegisterOnLoad registerOnLoad;

}
}

#endif
