// Doc B20 Step 18, test HandoverRoundTrip (K7). Run: Automation RunTests Awaken.SessionLobby.HandoverRoundTrip
// Tier 2: a real game instance and an empty game world (the pattern of FInventoryTestFixture), so USaveSubsystem runs as the host.
// It drives the two copy functions of Step 18.1 the way USessionSubsystem does: the old host exports, the folder is "sent" (copied, as the
// chunks rebuild it on the target), the new host imports, then the new slot is loaded as Game Flow would load it.
// A slot is written by hand with real World and Character saves: a guest whose file is in the Character set must come back on the new host.
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/SaveSlotStore.h"
#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/SaveConstants.h"
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"

namespace{
    class FHandoverTestWorld{
    public:
        explicit FHandoverTestWorld(FAutomationTestBase& test){
            // The same foreign startup error the Inventory fixture expects: the environment settings asset is not in a bare test run.
            const UAssetManager* manager = UAssetManager::GetIfInitialized();
            const FPrimaryAssetId environmentSettings(FPrimaryAssetType(TEXT("EnvironmentSettings")), FName(TEXT("DA_EnvironmentSettings_Default")));
            if(manager == nullptr || !manager->GetPrimaryAssetPath(environmentSettings).IsValid()){
                test.AddExpectedError(TEXT("DA_EnvironmentSettings_Default is missing"), EAutomationExpectedErrorFlags::Contains, 0);
            }
            // Other frameworks start in this world and log missing content (no difficulty profiles, survival tuning or settings class in a bare
            // run, and the Difficulty ensure with its stack the first time it fires). Ignored (-1), not required: they are not this test's subject.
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

        ~FHandoverTestWorld(){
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

        USaveSubsystem* save() const{
            return gameInstance ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
        }

    private:
        UGameInstance* gameInstance = nullptr;
        UWorld* testWorld = nullptr;
    };

    struct FWrittenFile{
        TArray<uint8> bytes;
        FS_SaveManifestEntry entry;
    };

    FWrittenFile writeSaveFile(const FString& dir, const FString& fileName, USaveGame* save, FS_SaveFileHeader header){
        TArray<uint8> payload;
        FSaveFileIO::serializeSave(save, payload);
        FWrittenFile written;
        FSaveFileIO::buildFileBytes(header, payload, written.bytes);
        FFileHelper::SaveArrayToFile(written.bytes, *(dir / fileName));
        written.entry.fileName = fileName;
        written.entry.scope = static_cast<int32>(header.scope);
        written.entry.size = written.bytes.Num();
        written.entry.payloadCrc = header.payloadCrc;
        written.entry.playerIdentity = header.playerIdentity;
        return written;
    }

    TArray<uint8> payloadOf(const TArray<uint8>& file){
        FS_SaveFileHeader header;
        int32 offset = 0;
        if(FSaveFileIO::parseHeader(file, header, offset).IsValid()){
            return TArray<uint8>();
        }
        return TArray<uint8>(file.GetData() + offset, file.Num() - offset);
    }

    TMap<FString, TArray<uint8>> readFolder(const FString& dir){
        TMap<FString, TArray<uint8>> files;
        TArray<FString> names;
        IFileManager::Get().FindFiles(names, *(dir / TEXT("*")), true, false);
        for(const FString& name : names){
            FFileHelper::LoadFileToArray(files.Add(name), *(dir / name));
        }
        return files;
    }

    /** What the chunks of Step 18.2 rebuild on the target: the same files in a folder of the target's own. */
    FString sendFolder(const FString& exported){
        const FString received = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SessionHandover"), TEXT("TestRecv_") + FGuid::NewGuid().ToString(EGuidFormats::Digits));
        FPlatformFileManager::Get().GetPlatformFile().CopyDirectoryTree(*received, *exported, true);
        return received;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSessionHandoverRoundTripTest, "Awaken.SessionLobby.HandoverRoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionHandoverRoundTripTest::RunTest(const FString& parameters){
    FHandoverTestWorld fixture(*this);
    USaveSubsystem* save = fixture.save();
    if(!TestNotNull(TEXT("the Save subsystem exists"), save)){
        return false;
    }

    // ---- The old host's slot: a World file and the Character files of two guests (GuestA is the future host, GuestB stays a guest) ----
    const FString oldSlot = TEXT("AutoHandover_") + FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8);
    TArray<FString> slotsToDelete = {oldSlot};
    const FGuid oldWorld = FGuid::NewGuid();
    const FS_SaveSlotPaths oldPaths = FSaveSlotStore::makePaths(oldSlot, 0);
    IFileManager::Get().MakeDirectory(*oldPaths.current, true);

    FS_SaveManifest manifest;
    manifest.schemaVersion = AwakenSave::schemaVersion;
    manifest.slotName = oldSlot;
    manifest.worldId = oldWorld.ToString();
    manifest.saveCounter = 6;
    {
        UAwakenWorldSave* world = NewObject<UAwakenWorldSave>();
        FS_SaveFileHeader header;
        header.scope = E_SaveScope::World;
        header.worldID = oldWorld;
        header.saveCounter = 6;
        header.dayCount = 21;
        manifest.files.Add(writeSaveFile(oldPaths.current, FSaveSlotStore::worldFileName(), world, header).entry);
    }
    TMap<FString, FGuid> characterIds;
    for(const FString& identity : {FString(TEXT("GuestA")), FString(TEXT("GuestB"))}){
        UAwakenCharacterSave* character = NewObject<UAwakenCharacterSave>();
        FS_BagRecord bag;   // stands in for the character's own records
        bag.bagID = FGuid::NewGuid();
        bag.ownerCharacterID = FGuid::NewGuid();
        bag.location = FVector(100.0, 200.0, 300.0);
        character->setSnapshot(TEXT("Automation.Handover"), 1, FInstancedStruct::Make(bag));
        FS_SaveFileHeader header;
        header.scope = E_SaveScope::Character;
        header.worldID = oldWorld;
        header.saveCounter = 6;
        header.playerIdentity = identity;
        header.characterID = bag.ownerCharacterID;
        header.heldBagID = bag.bagID;
        characterIds.Add(identity, header.characterID);
        manifest.files.Add(writeSaveFile(oldPaths.current, FSaveSlotStore::characterFileName(identity), character, header).entry);
    }
    FSaveSlotStore::writeManifest(oldPaths.current, manifest);
    const TMap<FString, TArray<uint8>> oldFilesBefore = readFolder(oldPaths.current);

    const FS_SaveResult loaded = save->loadSlot(oldSlot);
    TestTrue(TEXT("the old host loads its slot"), loaded.success);

    // ---- 1. Export on the old host ----
    FS_HandoverIdentitySet include;
    include.ids = {TEXT("OldHost"), TEXT("GuestA"), TEXT("GuestB")};
    FString exportFolder;
    FS_HandoverManifest wire;
    const FS_SaveResult exported = save->exportHandoverCopy(include, exportFolder, wire);
    TestTrue(TEXT("the copy is exported"), exported.success);
    TestTrue(TEXT("the export folder exists"), IFileManager::Get().DirectoryExists(*exportFolder));
    TestEqual(TEXT("World, two Character files and the manifest"), wire.files.Num(), 4);
    FGuid newWorld;
    TestTrue(TEXT("the copy has a new worldID"), FGuid::Parse(wire.newWorldId, newWorld) && newWorld != oldWorld);
    int64 total = 0;
    for(const FS_HandoverFileInfo& file : wire.files){
        total += file.bytes;
        TestEqual(FString::Printf(TEXT("%s: the size on the wire is the size on disk"), *file.relativePath), file.bytes, IFileManager::Get().FileSize(*(exportFolder / file.relativePath)));
        TestEqual(FString::Printf(TEXT("%s: an md5 is sent"), *file.relativePath), file.md5.Len(), 32);
    }
    TestEqual(TEXT("totalBytes is the sum"), wire.totalBytes, total);
    TestEqual(TEXT("the old host's active world is unchanged"), save->getActiveWorldID(), oldWorld);
    TestEqual(TEXT("the old host's counter is unchanged"), save->getWorldSaveCounter(), 6);
    TestEqual(TEXT("the old host keeps its slot"), save->getActiveSlotName(), oldSlot);

    // ---- 2. Import on the new host ----
    const FString received = sendFolder(exportFolder);
    FString newSlot;
    const FS_SaveResult imported = save->importHandoverCopy(wire, received, newSlot);
    TestTrue(TEXT("the copy is imported"), imported.success);
    slotsToDelete.Add(newSlot);
    TestEqual(TEXT("the new slot takes the suggested name"), newSlot, oldSlot + TEXT("_Handover"));
    TestTrue(TEXT("the new slot has files"), FSaveSlotStore::slotHasFiles(newSlot));

    // The old host's own files are never touched (S1-F03).
    const TMap<FString, TArray<uint8>> oldFilesAfter = readFolder(oldPaths.current);
    TestEqual(TEXT("the old slot has the same files"), oldFilesAfter.Num(), oldFilesBefore.Num());
    for(const TPair<FString, TArray<uint8>>& pair : oldFilesBefore){
        const TArray<uint8>* after = oldFilesAfter.Find(pair.Key);
        TestTrue(FString::Printf(TEXT("the old slot's %s is byte for byte the same"), *pair.Key), after != nullptr && *after == pair.Value);
    }

    // A second handover from the same slot never overwrites the first copy (unique slot name, Index A105).
    FString exportFolder2;
    FS_HandoverManifest wire2;
    TestTrue(TEXT("a second copy is exported"), save->exportHandoverCopy(include, exportFolder2, wire2).success);
    const FString received2 = sendFolder(exportFolder2);
    FString newSlot2;
    TestTrue(TEXT("a second copy is imported"), save->importHandoverCopy(wire2, received2, newSlot2).success);
    slotsToDelete.Add(newSlot2);
    TestEqual(TEXT("the second copy gets a new name"), newSlot2, oldSlot + TEXT("_Handover_2"));

    // A copy changed on the way is refused, and no slot is made for it.
    FString exportFolder3;
    FS_HandoverManifest wire3;
    save->exportHandoverCopy(include, exportFolder3, wire3);
    const FString received3 = sendFolder(exportFolder3);
    const FString tampered = received3 / FSaveSlotStore::characterFileName(TEXT("GuestB"));
    TArray<uint8> tamperedBytes;
    FFileHelper::LoadFileToArray(tamperedBytes, *tampered);
    tamperedBytes.Last() ^= 0xFF;
    FFileHelper::SaveArrayToFile(tamperedBytes, *tampered);
    FString refusedSlot;
    const FS_SaveResult refused = save->importHandoverCopy(wire3, received3, refusedSlot);
    TestFalse(TEXT("a changed copy is refused"), refused.success);
    TestTrue(TEXT("the md5 check names it"), refused.failReasonTag == T_Save_FailReason_ChecksumMismatch);
    TestTrue(TEXT("no slot name is given"), refusedSlot.IsEmpty());
    TestFalse(TEXT("no third slot is made"), FSaveSlotStore::slotHasFiles(oldSlot + TEXT("_Handover_3")));

    // ---- 3. The new host loads the copy: every guest is a returning player with the same character ----
    const FS_SaveResult loadedCopy = save->loadSlot(newSlot);
    TestTrue(TEXT("the new host loads the copy"), loadedCopy.success);
    TestTrue(TEXT("the loaded world is the copy's world"), save->getActiveWorldID() == newWorld);
    TestTrue(TEXT("GuestA (the new host) finds their character"), save->lookupCharacter_Implementation({TEXT("GuestA")}) == E_ReturningLookup::ReturningPlayer);
    TestTrue(TEXT("GuestB finds their character"), save->lookupCharacter_Implementation({TEXT("GuestB")}) == E_ReturningLookup::ReturningPlayer);
    TestTrue(TEXT("a player with no file is new"), save->lookupCharacter_Implementation({TEXT("OldHost")}) == E_ReturningLookup::NewPlayer);

    const FS_SaveSlotPaths newPaths = FSaveSlotStore::makePaths(newSlot, 0);
    for(const FString& identity : {FString(TEXT("GuestA")), FString(TEXT("GuestB"))}){
        const FString name = FSaveSlotStore::characterFileName(identity);
        TArray<uint8> copied;
        FFileHelper::LoadFileToArray(copied, *(newPaths.current / name));
        FS_SaveFileHeader header;
        FSaveFileIO::readHeaderFromDisk(newPaths.current / name, header);
        TestTrue(FString::Printf(TEXT("%s keeps the characterID"), *identity), header.characterID == characterIds[identity]);
        TestTrue(FString::Printf(TEXT("%s is stamped with the copy's worldID"), *identity), header.worldID == newWorld);
        TestTrue(FString::Printf(TEXT("%s: the character data is byte for byte the same"), *identity), payloadOf(copied) == payloadOf(oldFilesBefore[name]));
    }

    // ---- Clean up ----
    save->unloadSlot();
    for(const FString& slot : slotsToDelete){
        if(!slot.IsEmpty()){
            FSaveSlotStore::deleteSlot(slot);
        }
    }
    for(const FString& folder : {exportFolder, exportFolder2, exportFolder3, received, received2, received3}){
        if(!folder.IsEmpty()){
            IFileManager::Get().DeleteDirectory(*folder, false, true);
        }
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
