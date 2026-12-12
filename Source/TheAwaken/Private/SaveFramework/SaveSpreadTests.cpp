// FIX-14 (OPT-SAV-001): the save serialization off the capture frame. Run: Automation RunTests Awaken.Save.Spread
//
// Tier 2: a real game instance and an empty game world (the pattern of Awaken.SessionLobby.HandoverRoundTrip), so USaveSubsystem runs as
// the host with the dev fakes of SaveSmokeTest.h. A simple automation test runs inside one frame, so the tests drive the frames themselves
// (stepSerializeForTests is one frame of the ticker, finishWriteForTests waits for the worker and finishes the save).
//
// The set: a World file whose snapshots hold an object reference (serialized on the game thread), the Character file of a connected player
// with plain data (serialized on the worker), and the held state of an away player whose record holds a reference (game thread).
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "CheckpointRespawnFramework/CheckpointServices.h"
#include "SaveFramework/SaveSmokeTest.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/SaveSlotStore.h"
#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"   // FS_HandoverIdentitySet, FS_HandoverManifest
#include "UObject/StrongObjectPtr.h"

namespace AwakenSaveSpreadTests{
    class FSpreadTestWorld{
    public:
        explicit FSpreadTestWorld(FAutomationTestBase& test){
            // The same foreign startup errors as the handover round trip: other frameworks start in this world and miss their content.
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
            if(testWorld->GetGameState() == nullptr){
                testWorld->SpawnActor<AGameStateBase>();   // capture walks GameState->PlayerArray
            }
        }

        ~FSpreadTestWorld(){
            shutDown();
        }

        /** What leaving the game does: the game instance shuts down and USaveSubsystem::Deinitialize runs. */
        void shutDown(){
            if(gameInstance != nullptr){
                gameInstance->Shutdown();
            }
            if(testWorld != nullptr){
                GEngine->DestroyWorldContext(testWorld);
                testWorld->DestroyWorld(false);
                testWorld = nullptr;
            }
            if(gameInstance != nullptr){
                gameInstance->RemoveFromRoot();
                gameInstance = nullptr;
            }
        }

        USaveSubsystem* save() const{
            return gameInstance ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
        }

        UWorld* world() const{
            return testWorld;
        }

        UGameInstance* gameInstanceForTests() const{
            return gameInstance;
        }

    private:
        UGameInstance* gameInstance = nullptr;
        UWorld* testWorld = nullptr;
    };

    /** Puts the Save settings back however the test ends. */
    struct FSettingsGuard{
        bool writeAsync;
        bool serializeOnWorker;
        float budget;
        FSettingsGuard(){
            const UAwakenSaveSettings* settings = UAwakenSaveSettings::get();
            writeAsync = settings->writeAsync;
            serializeOnWorker = settings->serializeOnWorker;
            budget = settings->serializeBudgetMsPerFrame;
        }
        ~FSettingsGuard(){
            set(writeAsync, serializeOnWorker, budget);
        }
        static void set(bool inWriteAsync, bool inSerializeOnWorker, float inBudget){
            UAwakenSaveSettings* settings = GetMutableDefault<UAwakenSaveSettings>();
            settings->writeAsync = inWriteAsync;
            settings->serializeOnWorker = inSerializeOnWorker;
            settings->serializeBudgetMsPerFrame = inBudget;
        }
    };

    /** The fakes of one test: a gate, two players (A connected, B away), and their participants. */
    struct FSpreadScene{
        FString slotName;
        TStrongObjectPtr<USaveSmokeTestGate> gate;
        TStrongObjectPtr<USaveSmokeTestParticipant> worldPlain;
        TStrongObjectPtr<USaveSmokeTestParticipant> worldReference;
        TStrongObjectPtr<USaveSmokeTestParticipant> characterA;
        TStrongObjectPtr<USaveSmokeTestParticipant> characterB;
        ASaveSmokeTestPlayerState* playerA = nullptr;
        ASaveSmokeTestPlayerState* playerB = nullptr;

        bool build(FAutomationTestBase& test, FSpreadTestWorld& fixture, int32 itemCount){
            USaveSubsystem* save = fixture.save();
            UWorld* world = fixture.world();
            if(!test.TestNotNull(TEXT("the Save subsystem exists"), save) || !test.TestNotNull(TEXT("the test world exists"), world)){
                return false;
            }
            slotName = TEXT("AutoSpread_") + FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8);

            // Checkpoint's real gate (Bagless, Downed: Doc R13 3.3) would refuse the fake players, who have no bag. Its rules are not this
            // test's subject, and this game instance is the test's own: the fake gate stands in for it.
            save->unregisterGateSource(fixture.gameInstanceForTests()->GetSubsystem<UCheckpointServices>());
            gate.Reset(NewObject<USaveSmokeTestGate>(GetTransientPackage()));
            save->registerGateSource(gate.Get());

            FActorSpawnParameters spawnParams;
            spawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            playerA = world->SpawnActor<ASaveSmokeTestPlayerState>(spawnParams);
            playerB = world->SpawnActor<ASaveSmokeTestPlayerState>(spawnParams);
            if(!test.TestNotNull(TEXT("player A spawned"), playerA) || !test.TestNotNull(TEXT("player B spawned"), playerB)){
                return false;
            }
            AGameStateBase* gameState = world->GetGameState();
            if(!test.TestNotNull(TEXT("the world has a game state"), gameState)){
                return false;
            }
            for(APlayerState* player : {static_cast<APlayerState*>(playerA), static_cast<APlayerState*>(playerB)}){
                if(!gameState->PlayerArray.Contains(player)){
                    gameState->AddPlayerState(player);
                }
            }
            playerA->identity = TEXT("SpreadA");
            playerA->characterId = FGuid::NewGuid();
            playerB->identity = TEXT("SpreadB");
            playerB->characterId = FGuid::NewGuid();

            // World: a large plain record, and a record with an object reference (the whole World file then goes to the game thread).
            worldPlain.Reset(NewObject<USaveSmokeTestParticipant>(GetTransientPackage()));
            worldPlain->key = TEXT("Automation.Spread.WorldPlain");
            worldPlain->scope = E_SaveScope::World;
            worldPlain->worldData.gameTimeSeconds = 5000000000LL;
            worldPlain->worldData.dayCount = 42;
            worldPlain->worldData.note = TEXT("spread");
            for(int32 index = 0; index < itemCount; ++index){
                worldPlain->worldData.numbers.Add(index * 7);
            }
            worldReference.Reset(NewObject<USaveSmokeTestParticipant>(GetTransientPackage()));
            worldReference->key = TEXT("Automation.Spread.WorldReference");
            worldReference->scope = E_SaveScope::World;
            FS_SmokeReferenceRecord reference;
            reference.object = gate.Get();
            reference.value = 7;
            worldReference->snapshotOverride = FInstancedStruct::Make(reference);

            // Player A: plain data only (the worker serializes it). Player B: a reference (the game thread serializes the held state).
            characterA.Reset(NewObject<USaveSmokeTestParticipant>(GetTransientPackage()));
            characterA->key = TEXT("Automation.Spread.Character");
            characterA->scope = E_SaveScope::Character;
            characterA->ownerPlayer = playerA;
            characterA->characterData.level = 12;
            characterA->characterData.displayName = TEXT("A");
            for(int32 index = 0; index < itemCount; ++index){
                FS_SmokeItem& item = characterA->characterData.items.AddDefaulted_GetRef();
                item.itemId = FName(*FString::Printf(TEXT("Item_%d"), index % 50));
                item.count = index;
            }
            characterB.Reset(NewObject<USaveSmokeTestParticipant>(GetTransientPackage()));
            characterB->key = TEXT("Automation.Spread.Character");
            characterB->scope = E_SaveScope::Character;
            characterB->ownerPlayer = playerB;
            characterB->snapshotOverride = FInstancedStruct::Make(reference);

            save->registerParticipant(worldPlain.Get());
            save->registerParticipant(worldReference.Get());
            save->registerParticipant(characterA.Get());
            save->registerParticipant(characterB.Get());

            if(!test.TestTrue(TEXT("a new world begins in the test slot"), save->beginNewWorld(slotName).success)){
                return false;
            }
            save->markWorldRestored(true);
            save->markPlayerRestored(playerA);
            save->markPlayerRestored(playerB);
            // B drops: their live state is held on the host and written with every save (Doc R13 3.3).
            test.TestTrue(TEXT("player B's state is held"), save->storeHeldCharacter(playerB));
            gameState->RemovePlayerState(playerB);
            test.TestEqual(TEXT("the gate lets player A save"), save->evaluateSaveGate(playerA).ToString(), FString(TEXT("None")));
            test.TestTrue(TEXT("player B is held"), save->lookupCharacter_Implementation({TEXT("SpreadB")}) == E_ReturningLookup::ReturningPlayer);
            return true;
        }

        void cleanUp(USaveSubsystem* save){
            if(save != nullptr){
                for(USaveSmokeTestParticipant* participant : {worldPlain.Get(), worldReference.Get(), characterA.Get(), characterB.Get()}){
                    save->unregisterParticipant(participant);
                }
                save->unregisterGateSource(gate.Get());
                save->unloadSlot();
            }
            if(!slotName.IsEmpty()){
                FSaveSlotStore::deleteSlot(slotName);
            }
        }
    };

    /** Drives one save to its end the way the frames would. Returns the number of game-thread serialization frames it took. */
    int32 runSave(FAutomationTestBase& test, USaveSubsystem* save, APlayerState* requester, double* captureFrameMs = nullptr){
        const double start = FPlatformTime::Seconds();
        const FS_SaveResult requested = save->requestSaveSession(requester);
        if(captureFrameMs != nullptr){
            *captureFrameMs = (FPlatformTime::Seconds() - start) * 1000.0;
        }
        test.TestTrue(FString::Printf(TEXT("the save request is accepted (refusal: %s)"), *requested.failReasonTag.ToString()), requested.success);
        int32 frames = 0;
        while(save->isSerializingOnGameThread() && frames < 1000){
            save->stepSerializeForTests();
            ++frames;
        }
        save->finishWriteForTests();
        test.TestFalse(TEXT("nothing is pending once the save finished"), save->hasPendingSaves());
        return frames;
    }

    /** The payload (the serialized save, without the envelope and its write time) of every file of the slot's Current set. */
    TMap<FString, TArray<uint8>> currentPayloads(const FString& slotName){
        TMap<FString, TArray<uint8>> payloads;
        const FString current = FSaveSlotStore::makePaths(slotName, 0).current;
        TArray<FString> names;
        IFileManager::Get().FindFiles(names, *(current / TEXT("*.sav")), true, false);
        for(const FString& name : names){
            TArray<uint8> file;
            FFileHelper::LoadFileToArray(file, *(current / name));
            FS_SaveFileHeader header;
            int32 offset = 0;
            if(!FSaveFileIO::validateFile(file, header, offset, 1).IsValid()){
                payloads.Add(name, TArray<uint8>(file.GetData() + offset, file.Num() - offset));
            }
        }
        return payloads;
    }

    void expectSamePayloads(FAutomationTestBase& test, const TCHAR* what, const TMap<FString, TArray<uint8>>& expected, const TMap<FString, TArray<uint8>>& actual){
        test.TestEqual(FString::Printf(TEXT("%s: the same files"), what), actual.Num(), expected.Num());
        for(const TPair<FString, TArray<uint8>>& pair : expected){
            const TArray<uint8>* other = actual.Find(pair.Key);
            test.TestTrue(FString::Printf(TEXT("%s: %s is byte for byte the same"), what, *pair.Key), other != nullptr && *other == pair.Value);
        }
    }
}

using namespace AwakenSaveSpreadTests;

// ---- A save spread over frames (and serialized on the worker) writes the same bytes as a one-frame save ------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveSpreadSameBytesTest, "Awaken.Save.SpreadSameBytes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveSpreadSameBytesTest::RunTest(const FString& parameters){
    FSettingsGuard settingsGuard;
    FSpreadTestWorld fixture(*this);
    FSpreadScene scene;
    constexpr int32 itemCount = 20000;
    if(!scene.build(*this, fixture, itemCount)){
        scene.cleanUp(fixture.save());
        return false;
    }
    USaveSubsystem* save = fixture.save();

    // The plain-data check, on the objects the capture builds.
    {
        UAwakenWorldSave* plain = NewObject<UAwakenWorldSave>();
        plain->setSnapshot(TEXT("Plain"), 1, FInstancedStruct::Make(scene.worldPlain->worldData));
        FS_BagRecord& bag = plain->bags.AddDefaulted_GetRef();
        bag.contents = FInstancedStruct::Make(FS_SmokeItem());
        TestTrue(TEXT("plain snapshots and plain bag contents: worker"), FSaveFileIO::holdsOnlyPlainData(plain));
        FS_SmokeReferenceRecord reference;
        bag.contents = FInstancedStruct::Make(reference);
        TestFalse(TEXT("a reference inside a bag's instanced contents: game thread"), FSaveFileIO::holdsOnlyPlainData(plain));
        bag.contents.Reset();
        plain->setSnapshot(TEXT("Reference"), 1, FInstancedStruct::Make(reference));
        TestFalse(TEXT("a reference inside a snapshot: game thread"), FSaveFileIO::holdsOnlyPlainData(plain));
    }

    // 1. The one-frame save: everything serialized on the game thread inside the capture frame (what the game did before FIX-14).
    FSettingsGuard::set(true, false, 0.0f);
    double oneFrameMs = 0.0;
    const int32 oneFrameSteps = runSave(*this, save, scene.playerA, &oneFrameMs);
    TestEqual(TEXT("one-frame save: no serialization frame after the capture"), oneFrameSteps, 0);
    TestEqual(TEXT("one-frame save committed"), save->getWorldSaveCounter(), 1);
    const TMap<FString, TArray<uint8>> oneFrame = currentPayloads(scene.slotName);
    TestEqual(TEXT("World, player A and held player B"), oneFrame.Num(), 3);

    // 2. Spread over frames on the game thread: a budget so small that each frame serializes one file.
    FSettingsGuard::set(true, false, 0.0001f);
    double spreadCaptureMs = 0.0;
    const int32 spreadSteps = runSave(*this, save, scene.playerA, &spreadCaptureMs);
    TestEqual(TEXT("spread save: one file per frame"), spreadSteps, 3);
    TestEqual(TEXT("spread save committed"), save->getWorldSaveCounter(), 2);
    expectSamePayloads(*this, TEXT("spread over frames"), oneFrame, currentPayloads(scene.slotName));

    // 3. The shipping setting: plain files on the worker, the files with references on the game thread.
    FSettingsGuard::set(true, true, 2.0f);
    double workerCaptureMs = 0.0;
    const int32 workerSteps = runSave(*this, save, scene.playerA, &workerCaptureMs);
    TestTrue(TEXT("worker save: the reference files took at least one frame"), workerSteps >= 1);
    TestEqual(TEXT("worker save committed"), save->getWorldSaveCounter(), 3);
    expectSamePayloads(*this, TEXT("serialized on the worker"), oneFrame, currentPayloads(scene.slotName));

    // 4. writeAsync off (fast tests): all inside the call, the same bytes.
    FSettingsGuard::set(false, true, 2.0f);
    TestTrue(TEXT("synchronous save accepted"), save->requestSaveSession(scene.playerA).success);
    TestFalse(TEXT("synchronous save: finished inside the call"), save->hasPendingSaves());
    TestEqual(TEXT("synchronous save committed"), save->getWorldSaveCounter(), 4);
    expectSamePayloads(*this, TEXT("synchronous"), oneFrame, currentPayloads(scene.slotName));

    // 5. Measure: only plain data (the reference participant now hands a plain record, B's held state is dropped). The capture frame then
    //    reads and copies only. Unregistering it would not do: its last record would be carried forward, reference and all.
    scene.worldReference->snapshotOverride.Reset();
    save->discardHeldCharacter(TEXT("SpreadB"));
    FSettingsGuard::set(true, false, 0.0f);
    double plainOneFrameMs = 0.0;
    runSave(*this, save, scene.playerA, &plainOneFrameMs);
    FSettingsGuard::set(true, true, 2.0f);
    double plainWorkerMs = 0.0;
    const double before = FPlatformTime::Seconds();
    const FS_SaveResult requested = save->requestSaveSession(scene.playerA);
    plainWorkerMs = (FPlatformTime::Seconds() - before) * 1000.0;
    TestTrue(TEXT("plain-data save accepted"), requested.success);
    TestFalse(TEXT("plain data: nothing is serialized on the game thread"), save->isSerializingOnGameThread());
    save->finishWriteForTests();
    TestEqual(TEXT("plain-data saves committed"), save->getWorldSaveCounter(), 6);
    AddInfo(FString::Printf(TEXT("FIX-14 measure (%d records in the World file, %d in the Character file): capture frame %.2f ms when it also serializes, %.2f ms when the worker serializes."),
        itemCount, itemCount, plainOneFrameMs, plainWorkerMs));
    AddInfo(FString::Printf(TEXT("FIX-14 with reference files: one-frame %.2f ms; spread: capture frame %.2f ms + %d frames; worker setting: capture frame %.2f ms + %d frame(s)."),
        oneFrameMs, spreadCaptureMs, spreadSteps, workerCaptureMs, workerSteps));

    scene.cleanUp(save);
    return true;
}

// ---- Cancel, a second request, a level change and leaving the game, all in the middle of the serialization frames ---------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveSpreadCancelTest, "Awaken.Save.SpreadCancelMidCapture", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveSpreadCancelTest::RunTest(const FString& parameters){
    FSettingsGuard settingsGuard;
    FSpreadTestWorld fixture(*this);
    FSpreadScene scene;
    if(!scene.build(*this, fixture, 200)){
        scene.cleanUp(fixture.save());
        return false;
    }
    USaveSubsystem* save = fixture.save();
    FSettingsGuard::set(true, false, 0.0001f);   // every file on the game thread, one per frame

    // ---- 1. cancelPendingRequests in frame 1..n: the waiting request is dropped, the running save finishes (Doc R13 3.11) ----
    TestTrue(TEXT("save 1 accepted"), save->requestSaveSession(scene.playerA).success);
    TestTrue(TEXT("save 1 is serializing over frames"), save->isSerializingOnGameThread());
    TestTrue(TEXT("hasPendingSaves while serializing"), save->hasPendingSaves());
    save->stepSerializeForTests();
    TestTrue(TEXT("still serializing after one frame"), save->isSerializingOnGameThread());
    TestTrue(TEXT("a second request waits behind it"), save->requestSaveSession(scene.playerA).success);
    TestFalse(TEXT("no slot change while serializing"), save->canChangeSlot());
    const FS_SaveResult refusedLoad = save->loadSlot(scene.slotName);
    TestTrue(TEXT("loadSlot refuses with SaveInProgress"), !refusedLoad.success && refusedLoad.failReasonTag == T_Save_FailReason_SaveInProgress);
    FString exportFolder;
    FS_HandoverManifest manifest;
    const FS_SaveResult refusedExport = save->exportHandoverCopy(FS_HandoverIdentitySet(), exportFolder, manifest);
    TestTrue(TEXT("the handover export refuses with SaveInProgress"), !refusedExport.success && refusedExport.failReasonTag == T_Save_FailReason_SaveInProgress);
    FS_SaveManifest untouched;
    TestTrue(TEXT("nothing is on disk while serializing"), FSaveSlotStore::readManifest(FSaveSlotStore::makePaths(scene.slotName, 0).current, untouched).IsValid());

    save->cancelPendingRequests();
    int32 frames = 0;
    while(save->isSerializingOnGameThread() && frames < 100){
        save->stepSerializeForTests();
        ++frames;
    }
    save->finishWriteForTests();
    TestFalse(TEXT("the dropped request did not start a save"), save->hasPendingSaves());
    TestEqual(TEXT("exactly one save committed"), save->getWorldSaveCounter(), 1);
    FS_SaveManifest committed;
    TestFalse(TEXT("the committed set is whole"), FSaveSlotStore::validateSet(FSaveSlotStore::makePaths(scene.slotName, 0).current, 1, committed).IsValid());
    TestEqual(TEXT("the committed set is save 1"), committed.saveCounter, 1);
    TestEqual(TEXT("World, A and held B"), committed.files.Num(), 3);

    // ---- 2. A level change in frame 1..n: the files are finished at once and the write goes on ----
    TestTrue(TEXT("save 2 accepted"), save->requestSaveSession(scene.playerA).success);
    save->stepSerializeForTests();
    TestTrue(TEXT("save 2 is serializing over frames"), save->isSerializingOnGameThread());
    save->flushGameThreadSerialize();   // what PreLoadMap calls
    TestFalse(TEXT("a level change ends the serialization frames"), save->isSerializingOnGameThread());
    TestTrue(TEXT("the write still runs"), save->hasPendingSaves());
    save->finishWriteForTests();
    TestEqual(TEXT("save 2 committed"), save->getWorldSaveCounter(), 2);

    // ---- 3. Leaving the game in frame 1..n: Deinitialize writes the running save, it never drops it ----
    TestTrue(TEXT("save 3 accepted"), save->requestSaveSession(scene.playerA).success);
    save->stepSerializeForTests();
    TestTrue(TEXT("save 3 is serializing over frames"), save->isSerializingOnGameThread());
    const FString slotName = scene.slotName;
    for(USaveSmokeTestParticipant* participant : {scene.worldPlain.Get(), scene.worldReference.Get(), scene.characterA.Get(), scene.characterB.Get()}){
        save->unregisterParticipant(participant);
    }
    fixture.shutDown();
    FS_SaveManifest afterLeaving;
    TestFalse(TEXT("after leaving, the set on disk is whole"), FSaveSlotStore::validateSet(FSaveSlotStore::makePaths(slotName, 0).current, 1, afterLeaving).IsValid());
    TestEqual(TEXT("after leaving, the set on disk is save 3"), afterLeaving.saveCounter, 3);

    scene.slotName.Reset();
    FSaveSlotStore::deleteSlot(slotName);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
