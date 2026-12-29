// Private/CoopTests/CoopTestHarness.cpp
#include "CoopTests/CoopTestHarness.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "Editor.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "FileHelpers.h"
#include "HAL/IConsoleManager.h"

namespace AwakenCoop{
    // ---------------------------------------------------------------- session

    bool FSession::refreshWorlds(){
        host.Reset();
        guests.Reset();
        if(GEngine == nullptr){
            return false;
        }
        TArray<TPair<int32, UWorld*>> clients;
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            if(context.WorldType != EWorldType::PIE || world == nullptr){
                continue;
            }
            const ENetMode mode = world->GetNetMode();
            if(mode == NM_ListenServer || (isStandalone && mode == NM_Standalone)){
                host = world;
            }else if(mode == NM_Client){
                clients.Add(TPair<int32, UWorld*>(context.PIEInstance, world));
            }
        }
        clients.Sort([](const TPair<int32, UWorld*>& left, const TPair<int32, UWorld*>& right){
            return left.Key < right.Key;
        });
        for(const TPair<int32, UWorld*>& client : clients){
            guests.Add(client.Value);
        }
        return host.IsValid() && guests.Num() == guestCount;
    }

    void FSession::fail(FAutomationTestBase* test, const FString& why){
        if(!failed){
            test->AddError(why);
        }
        failed = true;
    }

    // ---------------------------------------------------------------- lookups

    APlayerController* localController(UWorld* world){
        if(world == nullptr){
            return nullptr;
        }
        for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
            APlayerController* controller = it->Get();
            if(controller != nullptr && controller->IsLocalController()){
                return controller;
            }
        }
        return nullptr;
    }

    AAwakenPlayerState* localPlayerState(UWorld* world){
        APlayerController* controller = localController(world);
        return controller != nullptr ? controller->GetPlayerState<AAwakenPlayerState>() : nullptr;
    }

    AAwakenPlayerState* playerStateById(UWorld* world, int32 playerId){
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        if(gameState == nullptr){
            return nullptr;
        }
        for(APlayerState* player : gameState->PlayerArray){
            if(player != nullptr && player->GetPlayerId() == playerId){
                return Cast<AAwakenPlayerState>(player);
            }
        }
        return nullptr;
    }

    APlayerController* hostControllerFor(UWorld* hostWorld, int32 playerId){
        if(hostWorld == nullptr){
            return nullptr;
        }
        for(FConstPlayerControllerIterator it = hostWorld->GetPlayerControllerIterator(); it; ++it){
            APlayerController* controller = it->Get();
            if(controller != nullptr && controller->PlayerState != nullptr && controller->PlayerState->GetPlayerId() == playerId){
                return controller;
            }
        }
        return nullptr;
    }

    APawn* hostPawnOf(const FSession& session, int32 guestIndex){
        UWorld* hostWorld = session.hostWorld();
        if(guestIndex < 0){
            APlayerController* controller = localController(hostWorld);
            return controller != nullptr ? controller->GetPawn() : nullptr;
        }
        const AAwakenPlayerState* guestState = localPlayerState(session.guestWorld(guestIndex));
        APlayerController* controller = guestState != nullptr ? hostControllerFor(hostWorld, guestState->GetPlayerId()) : nullptr;
        return controller != nullptr ? controller->GetPawn() : nullptr;
    }

    namespace{
        int32 countPieWorlds(){
            int32 count = 0;
            if(GEngine != nullptr){
                for(const FWorldContext& context : GEngine->GetWorldContexts()){
                    if(context.WorldType == EWorldType::PIE && context.World() != nullptr){
                        count++;
                    }
                }
            }
            return count;
        }

        bool worldIsReady(UWorld* world, int32 playerCount, bool needsPawns, bool isHost){
            const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
            if(gameState == nullptr || gameState->PlayerArray.Num() != playerCount){
                return false;
            }
            for(APlayerState* player : gameState->PlayerArray){
                if(Cast<AAwakenPlayerState>(player) == nullptr){
                    return false;
                }
            }
            APlayerController* local = localController(world);
            if(local == nullptr || local->PlayerState == nullptr){
                return false;
            }
            if(!needsPawns){
                return true;
            }
            if(isHost){
                for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
                    if(it->Get() == nullptr || it->Get()->GetPawn() == nullptr){
                        return false;
                    }
                }
                return true;
            }
            return local->GetPawn() != nullptr;
        }
    }

    // ---------------------------------------------------------------- latent commands

    bool FStartSession::Update(){
        if(GEditor == nullptr){
            session->fail(test, TEXT("Co-op tests need the editor (GEditor is null)"));
            return true;
        }
        const double now = FPlatformTime::Seconds();
        if(phase == 0){
            // A session left over from an earlier test (or a crash in one) is ended first.
            if(GEditor->IsPlaySessionInProgress() || countPieWorlds() > 0){
                GEditor->RequestEndPlayMap();
                phase = 1;
                phaseStart = now;
                return false;
            }
            phase = 2;
        }
        if(phase == 1){
            if(GEditor->IsPlaySessionInProgress() || countPieWorlds() > 0){
                if(now - phaseStart > 30.0){
                    session->fail(test, TEXT("An earlier PIE session did not end"));
                    return true;
                }
                return false;
            }
            phase = 2;
        }
        if(phase == 2){
            // FEditorFileUtils, not AutomationOpenMap: in the editor that one also queues its own single-player PIE start behind the test.
            const UWorld* editorWorld = GEditor->GetEditorWorldContext().World();
            if(editorWorld == nullptr || editorWorld->GetOutermost()->GetName() != session->mapName){
                if(!FEditorFileUtils::LoadMap(session->mapName)){
                    session->fail(test, FString::Printf(TEXT("Could not open %s in the editor"), *session->mapName));
                    return true;
                }
            }
            ULevelEditorPlaySettings* settings = DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
            settings->SetPlayNetMode(session->isStandalone ? EPlayNetMode::PIE_Standalone : EPlayNetMode::PIE_ListenServer);
            settings->SetPlayNumberOfClients(session->guestCount + 1);   // "Number of Players": the listen server's player counts
            settings->SetRunUnderOneProcess(true);
            settings->bLaunchSeparateServer = false;
            settings->GameGetsMouseControl = false;
            settings->EnablePIEEnterAndExitSounds = false;
            settings->bUseNonRealtimeAudioDevice = true;
            settings->NewWindowWidth = 320;
            settings->NewWindowHeight = 240;
            session->playSettings.Reset(settings);
            // B20: a host accepts joins only in role Host, phase Running (the door answers NotAccepting otherwise, and the refused guests
            // end PIE). There is no lobby in a PIE start, so the host's session goes straight to Running with the Null transport, as the
            // Awaken.Session.DevHost command does, the moment the host's game instance starts (before any guest claim arrives).
            auto makeHost = [](UWorld* world){
                if(world != nullptr && world->WorldType == EWorldType::PIE && world->GetNetMode() == NM_ListenServer){
                    if(USessionSubsystem* sessionSubsystem = USessionSubsystem::get(world)){
                        sessionSubsystem->devForceHost();   // no-op once the machine already has a role
                    }
                }
            };
            const FDelegateHandle startHandle = FWorldDelegates::OnStartGameInstance.AddLambda([makeHost](UGameInstance* gameInstance){
                makeHost(gameInstance != nullptr ? gameInstance->GetWorld() : nullptr);
            });
            const FDelegateHandle actorsHandle = FWorldDelegates::OnWorldInitializedActors.AddLambda([makeHost](const UWorld::FActorsInitializedParams& initialized){
                makeHost(initialized.World);
            });
            // B05: a PIE client has no platform net id, so the Null provider cannot verify it (PreLogin: OwnershipUnverified). The project's
            // own dev door for co-op testing (non-shipping, Null provider only) admits it with a stable dev identity. Restored at the end.
            if(IConsoleVariable* admitAll = IConsoleManager::Get().FindConsoleVariable(TEXT("Awaken.Handshake.DevAdmitAll"))){
                const int32 previous = admitAll->GetInt();
                admitAll->Set(1, ECVF_SetByCode);
                session->cleanups.Add([admitAll, previous](){
                    admitAll->Set(previous, ECVF_SetByCode);
                });
            }
            session->cleanups.Add([startHandle, actorsHandle](){
                FWorldDelegates::OnStartGameInstance.Remove(startHandle);
                FWorldDelegates::OnWorldInitializedActors.Remove(actorsHandle);
            });
            FRequestPlaySessionParams params;
            params.WorldType = EPlaySessionWorldType::PlayInEditor;
            params.SessionDestination = EPlaySessionDestinationType::InProcess;
            params.EditorPlaySettings = settings;
            params.GameModeOverride = session->firstGameMode;
            GEditor->RequestPlaySession(params);
            test->AddInfo(session->isStandalone ? FString::Printf(TEXT("PIE requested: standalone on %s"), *session->mapName)
                : FString::Printf(TEXT("PIE requested: listen server + %d guest(s) on %s"), session->guestCount, *session->mapName));
            return true;
        }
        return true;
    }

    bool FWaitReady::Update(){
        if(session->failed){
            return true;
        }
        const double now = FPlatformTime::Seconds();
        if(startTime < 0.0){
            startTime = now;
        }
        bool isReady = session->refreshWorlds();
        const int32 playerCount = session->guestCount + 1;
        if(session->isStandalone && !session->needsPawns){
            // The Main Menu has no Awaken player: up and with a controller is all there is to wait for.
            isReady = isReady && session->hostWorld()->HasBegunPlay() && localController(session->hostWorld()) != nullptr;
        }else{
            isReady = isReady && worldIsReady(session->hostWorld(), playerCount, session->needsPawns, true);
        }
        for(int32 index = 0; isReady && index < session->guestCount; index++){
            isReady = worldIsReady(session->guestWorld(index), playerCount, session->needsPawns, false);
        }
        if(isReady){
            // Half a second more, so every guest has the first replication of the GameState carriers too.
            if(readySince < 0.0){
                readySince = now;
            }
            if(now - readySince >= 0.5){
                test->AddInfo(FString::Printf(TEXT("Co-op session ready after %.1f s"), now - startTime));
                return true;
            }
            return false;
        }
        readySince = -1.0;
        if(now - startTime > 5.0 && GEditor != nullptr && !GEditor->IsPlaySessionInProgress()){
            session->fail(test, TEXT("PIE ended while the guests were joining (see LogNet / LogAwakenSession for the refusal)"));
            return true;
        }
        if(now - startTime > timeout){
            FString state = FString::Printf(TEXT("host %s"), session->hostWorld() != nullptr ? TEXT("up") : TEXT("missing"));
            for(int32 index = 0; index < session->guests.Num(); index++){
                const AGameStateBase* gameState = session->guestWorld(index) != nullptr ? session->guestWorld(index)->GetGameState() : nullptr;
                state += FString::Printf(TEXT(", guest %d sees %d player(s)"), index, gameState != nullptr ? gameState->PlayerArray.Num() : -1);
            }
            session->fail(test, FString::Printf(TEXT("The co-op session was not ready after %.0f s (%s)"), timeout, *state));
            return true;
        }
        return false;
    }

    bool FStep::Update(){
        if(session->failed){
            return true;
        }
        const double now = FPlatformTime::Seconds();
        if(startTime < 0.0){
            startTime = now;
        }
        if(!session->refreshWorlds()){
            session->fail(test, FString::Printf(TEXT("%s: a PIE world went away"), *label));
            return true;
        }
        if(body(*session)){
            if(!session->failed){
                test->AddInfo(FString::Printf(TEXT("ok: %s (%.2f s)"), *label, now - startTime));
            }
            return true;
        }
        if(now - startTime > timeout){
            session->fail(test, FString::Printf(TEXT("%s: not true after %.1f s"), *label, timeout));
            return true;
        }
        return false;
    }

    bool FHold::Update(){
        if(session->failed){
            return true;
        }
        const double now = FPlatformTime::Seconds();
        if(startTime < 0.0){
            startTime = now;
        }
        if(!session->refreshWorlds()){
            session->fail(test, FString::Printf(TEXT("%s: a PIE world went away"), *label));
            return true;
        }
        if(!holds(*session)){
            session->fail(test, FString::Printf(TEXT("%s: broke after %.2f s"), *label, now - startTime));
            return true;
        }
        if(now - startTime >= seconds){
            test->AddInfo(FString::Printf(TEXT("ok: %s (held %.1f s)"), *label, seconds));
            return true;
        }
        return false;
    }

    bool FEndSession::Update(){
        const double now = FPlatformTime::Seconds();
        if(phase == 0){
            for(TFunction<void()>& cleanup : session->cleanups){
                cleanup();
            }
            session->cleanups.Reset();
            for(const TWeakObjectPtr<AActor>& actor : session->spawned){
                if(actor.IsValid()){
                    actor->Destroy();
                }
            }
            session->spawned.Reset();
            if(GEditor != nullptr && (GEditor->IsPlaySessionInProgress() || countPieWorlds() > 0)){
                GEditor->RequestEndPlayMap();
            }
            phase = 1;
            phaseStart = now;
            return false;
        }
        if(GEditor != nullptr && (GEditor->IsPlaySessionInProgress() || countPieWorlds() > 0)){
            if(now - phaseStart > 30.0){
                test->AddError(TEXT("PIE did not end within 30 s"));
                return true;
            }
            return false;
        }
        return true;
    }

    // ---------------------------------------------------------------- sugar

    void start(FAutomationTestBase* test, const FSessionRef& session){
        ADD_LATENT_AUTOMATION_COMMAND(FStartSession(test, session));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitReady(test, session));
    }

    void step(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<bool(FSession&)>&& body, double timeout){
        ADD_LATENT_AUTOMATION_COMMAND(FStep(test, session, label, MoveTemp(body), timeout));
    }

    void once(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<void(FSession&)>&& body){
        ADD_LATENT_AUTOMATION_COMMAND(FStep(test, session, label, [inner = MoveTemp(body)](FSession& current){
            inner(current);
            return true;
        }, 1.0));
    }

    void hold(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<bool(FSession&)>&& holds, double seconds){
        ADD_LATENT_AUTOMATION_COMMAND(FHold(test, session, label, MoveTemp(holds), seconds));
    }

    void wait(FAutomationTestBase* test, const FSessionRef& session, double seconds){
        hold(test, session, FString::Printf(TEXT("wait %.1f s"), seconds), [](FSession&){
            return true;
        }, seconds);
    }

    void finish(FAutomationTestBase* test, const FSessionRef& session){
        ADD_LATENT_AUTOMATION_COMMAND(FEndSession(test, session));
    }

    void joinLate(FAutomationTestBase* test, const FSessionRef& session){
        once(test, session, TEXT("one more guest asks to join"), [](FSession& current){
            current.guestCount++;
            GEditor->RequestLateJoin();
        });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitReady(test, session));
    }

    // ---------------------------------------------------------------- shared fixtures

    void ensureCosmeticRules(UWorld* hostWorld){
        UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(hostWorld);
        FObjectProperty* tableProperty = FindFProperty<FObjectProperty>(UCosmeticEventSubsystem::StaticClass(), TEXT("ruleTable"));
        if(cosmetic == nullptr || tableProperty == nullptr || tableProperty->GetObjectPropertyValue_InContainer(cosmetic) != nullptr){
            return;
        }
        UDataTable* table = NewObject<UDataTable>(cosmetic);
        table->RowStruct = FS_CosmeticEventRule::StaticStruct();
        FS_CosmeticEventRule rule;
        rule.relevanceRadius = 1000000.0f;
        rule.maxPerSecondPerArea = 10000;
        table->AddRow(FName(TEXT("Default")), rule);
        tableProperty->SetObjectPropertyValue_InContainer(cosmetic, table);
    }

    TSharedRef<TArray<FS_CosmeticEvent>> recordCosmeticEvents(FSession& session, UWorld* world){
        TSharedRef<TArray<FS_CosmeticEvent>> received = MakeShared<TArray<FS_CosmeticEvent>>();
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        UGameplayMessageSubsystem* router = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
        if(router == nullptr){
            return received;
        }
        TWeakPtr<TArray<FS_CosmeticEvent>> weakReceived = received;
        FGameplayMessageListenerHandle handle = router->RegisterListener<FS_CosmeticEvent>(T_Cosmetic_Received.GetTag(),
            [weakReceived](FGameplayTag, const FS_CosmeticEvent& event){
                if(TSharedPtr<TArray<FS_CosmeticEvent>> list = weakReceived.Pin()){
                    list->Add(event);
                }
            });
        session.cleanups.Add([handle]() mutable{
            handle.Unregister();
        });
        return received;
    }

    TSharedRef<TArray<TWeakObjectPtr<AActor>>> recordSpawns(FSession& session, UWorld* world, UClass* filter){
        TSharedRef<TArray<TWeakObjectPtr<AActor>>> spawned = MakeShared<TArray<TWeakObjectPtr<AActor>>>();
        if(world == nullptr){
            return spawned;
        }
        TWeakPtr<TArray<TWeakObjectPtr<AActor>>> weakSpawned = spawned;
        const FDelegateHandle handle = world->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([weakSpawned, filter](AActor* actor){
            if(actor == nullptr || (filter != nullptr && !actor->IsA(filter))){
                return;
            }
            if(TSharedPtr<TArray<TWeakObjectPtr<AActor>>> list = weakSpawned.Pin()){
                list->Add(actor);
            }
        }));
        TWeakObjectPtr<UWorld> weakWorld = world;
        session.cleanups.Add([weakWorld, handle](){
            if(UWorld* current = weakWorld.Get()){
                current->RemoveOnActorSpawnedHandler(handle);
            }
        });
        return spawned;
    }
}

#endif
