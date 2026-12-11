// Automation tests for the file side of the host handover copy (Doc B20 3.10 and Step 18.1, Doc R13 3.10, K7).
// No world: they drive FSaveFileIO and FSaveSlotStore on temporary folders under Intermediate/SaveAutomation (each test deletes its own folder).
// The whole round trip through USaveSubsystem (export, transfer, import, load) is Awaken.SessionLobby.HandoverRoundTrip.
//
// Run (Output Log "Cmd" box, no Play needed):   Automation RunTests Awaken.Save.Handover
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/SaveSlotStore.h"
#include "SaveFramework/SaveConstants.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

namespace AwakenSaveHandoverTests{
    TArray<uint8> makePayload(int32 size, int32 seed){
        TArray<uint8> payload;
        payload.SetNumUninitialized(size);
        for(int32 index = 0; index < size; ++index){
            payload[index] = static_cast<uint8>((index * 31 + seed * 7) & 0xFF);
        }
        return payload;
    }

    TArray<uint8> makeFile(E_SaveScope scope, const FGuid& worldId, int32 counter, const FString& identity, int32 payloadSize, FS_SaveFileHeader* outHeader = nullptr){
        FS_SaveFileHeader header;
        header.scope = scope;
        header.worldID = worldId;
        header.saveCounter = counter;
        header.playerIdentity = identity;
        if(scope == E_SaveScope::Character){
            header.characterID = FGuid::NewGuid();
            header.heldBagID = FGuid::NewGuid();
            header.linkedIds = {identity + TEXT("-steam")};
        }else{
            header.dayCount = 12;
        }
        TArray<uint8> bytes;
        FSaveFileIO::buildFileBytes(header, makePayload(payloadSize, counter + identity.Len()), bytes);
        if(outHeader){
            *outHeader = header;
        }
        return bytes;
    }

    FS_SaveManifestEntry makeEntry(const FString& fileName, E_SaveScope scope, const TArray<uint8>& bytes, const FString& identity){
        FS_SaveFileHeader header;
        int32 offset = 0;
        FSaveFileIO::parseHeader(bytes, header, offset);
        FS_SaveManifestEntry entry;
        entry.fileName = fileName;
        entry.scope = static_cast<int32>(scope);
        entry.size = bytes.Num();
        entry.payloadCrc = header.payloadCrc;
        entry.playerIdentity = identity;
        return entry;
    }

    FS_SaveFileHeader readHeader(const FString& path){
        FS_SaveFileHeader header;
        FSaveFileIO::readHeaderFromDisk(path, header);
        return header;
    }

    TArray<uint8> payloadOf(const TArray<uint8>& file){
        FS_SaveFileHeader header;
        int32 offset = 0;
        if(FSaveFileIO::parseHeader(file, header, offset).IsValid()){
            return TArray<uint8>();
        }
        return TArray<uint8>(file.GetData() + offset, file.Num() - offset);
    }

    struct FTempRoot{
        FString root;
        FTempRoot(){
            root = FPaths::ConvertRelativePathToFull(FPaths::ProjectIntermediateDir()) / TEXT("SaveAutomation") / FGuid::NewGuid().ToString();
            IFileManager::Get().MakeDirectory(*root, true);
        }
        ~FTempRoot(){
            IFileManager::Get().DeleteDirectory(*root, false, true);
        }
    };

    /** A whole set written by hand into dir: World + one Character file per identity (all of oldWorld). */
    FS_SaveManifest writeSet(const FString& dir, const FGuid& worldId, int32 counter, const TArray<FString>& identities){
        IFileManager::Get().MakeDirectory(*dir, true);
        FS_SaveManifest manifest;
        manifest.schemaVersion = AwakenSave::schemaVersion;
        manifest.slotName = TEXT("AutomationSlot");
        manifest.worldId = worldId.ToString();
        manifest.saveCounter = counter;
        const TArray<uint8> world = makeFile(E_SaveScope::World, worldId, counter, FString(), 200);
        FFileHelper::SaveArrayToFile(world, *(dir / FSaveSlotStore::worldFileName()));
        manifest.files.Add(makeEntry(FSaveSlotStore::worldFileName(), E_SaveScope::World, world, FString()));
        for(const FString& identity : identities){
            const FString name = FSaveSlotStore::characterFileName(identity);
            const TArray<uint8> character = makeFile(E_SaveScope::Character, worldId, counter, identity, 120);
            FFileHelper::SaveArrayToFile(character, *(dir / name));
            manifest.files.Add(makeEntry(name, E_SaveScope::Character, character, identity));
        }
        FSaveSlotStore::writeManifest(dir, manifest);
        return manifest;
    }

    FS_SaveSlotPaths pathsUnder(const FString& root){
        FS_SaveSlotPaths paths;
        paths.root = root;
        paths.current = root / TEXT("Current");
        paths.backup = root / TEXT("Backup");
        paths.retired = root / TEXT("Retired");
        paths.refused = root / TEXT("Refused");
        paths.refusedCharacters = root / TEXT("RefusedCharacters");
        paths.staging = root / TEXT("Staging_1");
        return paths;
    }
}

using namespace AwakenSaveHandoverTests;

// ---- restampFile: new worldID and counter, everything else unchanged --------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveHandoverRestampTest, "Awaken.Save.HandoverRestamp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveHandoverRestampTest::RunTest(const FString& parameters){
    const FGuid oldWorld = FGuid::NewGuid();
    const FGuid newWorld = FGuid::NewGuid();
    FS_SaveFileHeader original;
    const TArray<uint8> file = makeFile(E_SaveScope::Character, oldWorld, 9, TEXT("PlayerB"), 300, &original);

    TArray<uint8> out;
    const FGameplayTag reason = FSaveFileIO::restampFile(file, newWorld, 1, 1, out);
    TestFalse(TEXT("a good file is restamped"), reason.IsValid());

    FS_SaveFileHeader header;
    int32 offset = 0;
    TestFalse(TEXT("the restamped file validates"), FSaveFileIO::validateFile(out, header, offset, 1).IsValid());
    TestTrue(TEXT("new worldID"), header.worldID == newWorld);
    TestEqual(TEXT("new counter"), header.saveCounter, 1);
    TestTrue(TEXT("same characterID"), header.characterID == original.characterID);
    TestEqual(TEXT("same identity"), header.playerIdentity, original.playerIdentity);
    TestTrue(TEXT("same linked ids"), header.linkedIds == original.linkedIds);
    TestTrue(TEXT("same held bag"), header.heldBagID == original.heldBagID);
    TestEqual(TEXT("same schema (an older file still migrates)"), header.schemaVersion, original.schemaVersion);
    TestTrue(TEXT("same write time"), header.writtenAtUtc == original.writtenAtUtc);
    TestEqual(TEXT("same CRC"), header.payloadCrc, original.payloadCrc);
    TestTrue(TEXT("the payload is byte for byte the same"), payloadOf(out) == payloadOf(file));

    TArray<uint8> damaged = file;
    damaged.Last() ^= 0xFF;
    TArray<uint8> notWritten;
    TestTrue(TEXT("a damaged file is not restamped"), FSaveFileIO::restampFile(damaged, newWorld, 1, 1, notWritten) == T_Save_FailReason_ChecksumMismatch);
    TestEqual(TEXT("nothing is produced for a damaged file"), notWritten.Num(), 0);
    return true;
}

// ---- writeHandoverExport: the old host's side ------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveHandoverExportTest, "Awaken.Save.HandoverExportSet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveHandoverExportTest::RunTest(const FString& parameters){
    FTempRoot temp;
    const FGuid oldWorld = FGuid::NewGuid();
    const FGuid newWorld = FGuid::NewGuid();
    const FString source = temp.root / TEXT("OldHost") / TEXT("Current");
    // PlayerA is connected (written by the capture), PlayerB is offline (carried), PlayerC is offline with a damaged file.
    const FS_SaveManifest sourceManifest = writeSet(source, oldWorld, 7, {TEXT("PlayerA"), TEXT("PlayerB"), TEXT("PlayerC")});
    const FString fileC = source / FSaveSlotStore::characterFileName(TEXT("PlayerC"));
    TArray<uint8> bytesC;
    FFileHelper::LoadFileToArray(bytesC, *fileC);
    bytesC.Last() ^= 0xFF;
    FFileHelper::SaveArrayToFile(bytesC, *fileC);

    TMap<FString, TArray<uint8>> before;
    TArray<FString> sourceFiles;
    IFileManager::Get().FindFiles(sourceFiles, *(source / TEXT("*")), true, false);
    for(const FString& name : sourceFiles){
        FFileHelper::LoadFileToArray(before.Add(name), *(source / name));
    }

    // The job a capture with stampWorldId = newWorld builds: World and PlayerA written, PlayerB and PlayerC carried.
    auto makeJob = [&](const FGuid& stamp){
        FS_SaveWriteJob job;
        job.counter = 1;
        job.minSchema = 1;
        job.manifest.schemaVersion = AwakenSave::schemaVersion;
        job.manifest.slotName = TEXT("AutomationSlot");
        job.manifest.worldId = stamp.ToString();
        job.manifest.saveCounter = 1;
        auto addWritten = [&job, &stamp](E_SaveScope scope, const FString& identity){
            FS_SaveWriteJob::FS_OutFile& out = job.filesToWrite.AddDefaulted_GetRef();
            out.fileName = scope == E_SaveScope::World ? FSaveSlotStore::worldFileName() : FSaveSlotStore::characterFileName(identity);
            out.bytes = makeFile(scope, stamp, 1, identity, 150, &out.header);
            job.manifest.files.Add(makeEntry(out.fileName, scope, out.bytes, identity));
        };
        addWritten(E_SaveScope::World, FString());
        addWritten(E_SaveScope::Character, TEXT("PlayerA"));
        for(const FS_SaveManifestEntry& entry : sourceManifest.files){
            if(entry.playerIdentity == TEXT("PlayerB") || entry.playerIdentity == TEXT("PlayerC")){
                job.filesToCarryOver.Add(entry);
                job.manifest.files.Add(entry);
            }
        }
        return job;
    };

    const FString dest = temp.root / TEXT("Export");
    TArray<FString> dropped;
    const FGameplayTag reason = FSaveSlotStore::writeHandoverExport(makeJob(newWorld), source, dest, newWorld, 1, dropped);
    TestFalse(TEXT("the copy is written"), reason.IsValid());

    FS_SaveManifest copyManifest;
    TestFalse(TEXT("the copy is a whole set"), FSaveSlotStore::validateSet(dest, 1, copyManifest).IsValid());
    TestEqual(TEXT("the copy's manifest has the new worldID"), copyManifest.worldId, newWorld.ToString());
    TestEqual(TEXT("World, PlayerA and PlayerB are in the copy"), copyManifest.files.Num(), 3);
    TestTrue(TEXT("the damaged PlayerC is left out and reported"), dropped.Num() == 1 && dropped[0] == TEXT("PlayerC"));
    TestFalse(TEXT("no PlayerC file in the copy"), IFileManager::Get().FileExists(*(dest / FSaveSlotStore::characterFileName(TEXT("PlayerC")))));
    for(const FS_SaveManifestEntry& entry : copyManifest.files){
        const FS_SaveFileHeader header = readHeader(dest / entry.fileName);
        TestTrue(FString::Printf(TEXT("%s carries the new worldID"), *entry.fileName), header.worldID == newWorld);
        TestEqual(FString::Printf(TEXT("%s carries the copy's counter"), *entry.fileName), header.saveCounter, 1);
    }

    // The offline player's character data is the same, only restamped (Doc R13 3.10).
    const FString nameB = FSaveSlotStore::characterFileName(TEXT("PlayerB"));
    TArray<uint8> copiedB;
    FFileHelper::LoadFileToArray(copiedB, *(dest / nameB));
    TestTrue(TEXT("PlayerB's payload survives byte for byte"), payloadOf(copiedB) == payloadOf(before[nameB]));
    TestTrue(TEXT("PlayerB keeps the characterID"), readHeader(dest / nameB).characterID == readHeader(source / nameB).characterID);

    // The old host's slot is never touched (S1-F03).
    for(const TPair<FString, TArray<uint8>>& pair : before){
        TArray<uint8> now;
        FFileHelper::LoadFileToArray(now, *(source / pair.Key));
        TestTrue(FString::Printf(TEXT("the old slot's %s is unchanged"), *pair.Key), now == pair.Value);
    }

    // A capture that stamped the OLD worldID on a written file is refused, and its folder removed.
    const FString destBad = temp.root / TEXT("ExportBad");
    const FGameplayTag refused = FSaveSlotStore::writeHandoverExport(makeJob(oldWorld), source, destBad, newWorld, 1, dropped);
    TestTrue(TEXT("a file of the old world is never shipped"), refused == T_Save_FailReason_ManifestInvalid);
    TestFalse(TEXT("the refused copy's folder is deleted"), IFileManager::Get().DirectoryExists(*destBad));
    return true;
}

// ---- installHandoverSet: the new host's side -------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveHandoverInstallTest, "Awaken.Save.HandoverInstall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveHandoverInstallTest::RunTest(const FString& parameters){
    FTempRoot temp;
    const FGuid newWorld = FGuid::NewGuid();

    // A good copy becomes the Current set of the new slot, with the slot's own name in its manifest.
    const FString received = temp.root / TEXT("Received");
    writeSet(received, newWorld, 1, {TEXT("PlayerA"), TEXT("PlayerB")});
    const FS_SaveSlotPaths paths = pathsUnder(temp.root / TEXT("Slots") / TEXT("World_Handover"));
    const FGameplayTag reason = FSaveSlotStore::installHandoverSet(received, paths, TEXT("World_Handover"), newWorld.ToString(), 1);
    TestFalse(TEXT("a good copy is installed"), reason.IsValid());
    FS_SaveManifest installed;
    TestFalse(TEXT("the new slot's Current is a whole set"), FSaveSlotStore::validateSet(paths.current, 1, installed).IsValid());
    TestEqual(TEXT("the manifest names the new slot"), installed.slotName, FString(TEXT("World_Handover")));
    TestEqual(TEXT("three files"), installed.files.Num(), 3);
    TestFalse(TEXT("no staging folder is left"), IFileManager::Get().DirectoryExists(*paths.staging));

    // Never over a slot that exists (Index A105, S1-F23).
    const FString receivedAgain = temp.root / TEXT("ReceivedAgain");
    writeSet(receivedAgain, newWorld, 1, {TEXT("PlayerA")});
    TestTrue(TEXT("an existing slot is never overwritten"),
        FSaveSlotStore::installHandoverSet(receivedAgain, paths, TEXT("World_Handover"), newWorld.ToString(), 1) == T_Save_FailReason_SlotNotEmpty);
    FS_SaveManifest unchanged;
    FSaveSlotStore::validateSet(paths.current, 1, unchanged);
    TestEqual(TEXT("the existing slot still has its three files"), unchanged.files.Num(), 3);

    // A copy whose worldID is not the one the host announced: both or neither, no slot is left behind.
    const FS_SaveSlotPaths wrongPaths = pathsUnder(temp.root / TEXT("Slots") / TEXT("Wrong"));
    TestTrue(TEXT("a copy of another world is refused"),
        FSaveSlotStore::installHandoverSet(receivedAgain, wrongPaths, TEXT("Wrong"), FGuid::NewGuid().ToString(), 1) == T_Save_FailReason_ManifestInvalid);
    TestFalse(TEXT("the refused slot folder is deleted"), IFileManager::Get().DirectoryExists(*wrongPaths.root));

    // A copy that is not a whole set (the World file damaged) is refused the same way.
    const FString broken = temp.root / TEXT("Broken");
    writeSet(broken, newWorld, 1, {TEXT("PlayerA")});
    TArray<uint8> world;
    FFileHelper::LoadFileToArray(world, *(broken / FSaveSlotStore::worldFileName()));
    world.Last() ^= 0xFF;
    FFileHelper::SaveArrayToFile(world, *(broken / FSaveSlotStore::worldFileName()));
    const FS_SaveSlotPaths brokenPaths = pathsUnder(temp.root / TEXT("Slots") / TEXT("Broken"));
    TestTrue(TEXT("a damaged copy is refused"), FSaveSlotStore::installHandoverSet(broken, brokenPaths, TEXT("Broken"), newWorld.ToString(), 1).IsValid());
    TestFalse(TEXT("no slot is made for a damaged copy"), IFileManager::Get().DirectoryExists(*brokenPaths.root));
    return true;
}

// ---- makeUniqueSlotName ----------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSaveHandoverSlotNameTest, "Awaken.Save.HandoverSlotName", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSaveHandoverSlotNameTest::RunTest(const FString& parameters){
    TSet<FString> taken;
    auto isTaken = [&taken](const FString& name){
        return taken.Contains(name);
    };
    TestEqual(TEXT("a free suggestion is kept"), FSaveSlotStore::makeUniqueSlotName(TEXT("Isle_Handover"), isTaken), FString(TEXT("Isle_Handover")));
    taken.Add(TEXT("Isle_Handover"));
    TestEqual(TEXT("a taken name gets _2"), FSaveSlotStore::makeUniqueSlotName(TEXT("Isle_Handover"), isTaken), FString(TEXT("Isle_Handover_2")));
    taken.Add(TEXT("Isle_Handover_2"));
    TestEqual(TEXT("then _3"), FSaveSlotStore::makeUniqueSlotName(TEXT("Isle_Handover"), isTaken), FString(TEXT("Isle_Handover_3")));
    TestEqual(TEXT("an unusable suggestion becomes Handover"), FSaveSlotStore::makeUniqueSlotName(TEXT(".."), isTaken), FString(TEXT("Handover")));
    TestEqual(TEXT("an empty suggestion becomes Handover"), FSaveSlotStore::makeUniqueSlotName(FString(), isTaken), FString(TEXT("Handover")));

    const FString longName = FString::ChrN(64, TEXT('a'));
    taken.Add(longName);
    const FString unique = FSaveSlotStore::makeUniqueSlotName(longName, isTaken);
    TestTrue(TEXT("a long taken name is shortened and stays usable"), FSaveSlotStore::isUsableSlotName(unique) && !taken.Contains(unique) && unique.EndsWith(TEXT("_2")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
