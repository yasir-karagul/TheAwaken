#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"

class THEAWAKEN_API FSaveSlotStore{
public:
    // ---- Game thread only: these read the settings ----
    static FS_SaveSlotPaths makePaths(const FString& slotName, int32 counter);
    static bool slotHasFiles(const FString& slotName);   // any of Current, Backup, Retired, Refused or a Staging_*
    static void listSlotNames(TArray<FString>& slotNames);
    static void deleteSlot(const FString& slotName);
    /** The one rule for a slot name: not empty, not "." or "..", no trailing dot or space, at most 64 characters, not a Windows
     *  reserved device name, and unchanged by FPaths::MakeValidFileName. Used by deleteSlot and by the subsystem's slot functions. */
    static bool isUsableSlotName(const FString& slotName);
    /** SchemaTooNew or MigrationMissing: the file was written by another version of the game. It is not damaged. */
    static bool isVersionReason(const FGameplayTag& reason);
    static FString worldFileName(){
        return TEXT("World.sav");
    }
    static FString manifestFileName(){
        return TEXT("Manifest.json");
    }
    static FString characterFileName(const FString& playerIdentity);   // Char_<hex>.sav: any character is safe in a file name

    /** At load. Decides from what is on disk (the table below). Current and Backup are never deleted by it. */
    static FGameplayTag recoverSlot(const FS_SaveSlotPaths& paths, int32 minSchema, bool keepBackup, FS_SaveManifest& manifest,
                                    TArray<FS_SaveManifestEntry>& badCharacterFiles, bool& usedBackup);

    // ---- From here on: paths and primitives only. No UObject, no settings. Safe on any thread. ----
    static FGameplayTag writeManifest(const FString& dir, const FS_SaveManifest& manifest);
    static FGameplayTag readManifest(const FString& dir, FS_SaveManifest& manifest);

    /** Full check of a set. A bad World file or manifest refuses the set. With badCharacterFiles (load), a bad Character
     *  file is listed and skipped instead; without it (the read-back of a staged set) any bad file refuses the set.
     *  A file that exists but cannot be read gives IoError: a lock is never judged as corruption.
     *  A World file or manifest that fails only on version returns that tag, and the caller parks nothing. A Character file that fails
     *  only on version passes (when its size is the manifest's): it is kept in the set as opaque bytes. */
    static FGameplayTag validateSet(const FString& dir, int32 minSchema, FS_SaveManifest& manifest,
                                    TArray<FS_SaveManifestEntry>* badCharacterFiles = nullptr);

    /** Worker thread. Write, carry over, manifest LAST, read back, commit. Fills Job.skippedIdentities. */
    static FGameplayTag executeWriteJob(FS_SaveWriteJob& job);
    /** Worker thread (FIX-14). Serializes each file's captured save (SaveGameToMemory) into its payload, then builds the file's bytes
     *  (header, CRC, full copy) and fills its manifest entry. A file marked serializeOnGameThread must already be serialized when this runs
     *  off the game thread. WriteFailed when a save cannot be serialized; nothing is on disk then. Invalid tag = success. */
    static FGameplayTag finalizeFiles(FS_SaveWriteJob& job);
    // ---- Host handover (Doc B20 3.10 and Step 18.1, Doc R13 3.10). Paths and primitives only, like the write job. ----
    /** Old host. Writes the captured set of job into destDir as one flat, whole set (the files, then Manifest.json LAST), and reads it back.
     *  The files of job.filesToWrite are written as they are (the capture already stamped worldId and counter on them). Each carried Character
     *  file is read from sourceDir (the active slot's Current, which is only read) and restamped with worldId and counter, so every file of the
     *  copy shares the new worldID (R13 3.10: "every file in it is stamped with it"). A carried file of another game version is copied as
     *  opaque bytes; a damaged or missing one is left out of the copy and its identity is added to droppedIdentities. destDir is deleted on failure. */
    static FGameplayTag writeHandoverExport(const FS_SaveWriteJob& job, const FString& sourceDir, const FString& destDir, const FGuid& worldId,
                                            int32 counter, TArray<FString>& droppedIdentities);
    /** New host. Turns a received, md5-checked folder into the Current set of a NEW slot (paths of a slot that has no files): moves it to a
     *  staging folder of that slot, writes the slot name into its manifest, checks the whole set and that its worldID is expectedWorldId,
     *  then commits it. Both or neither: on failure the new slot folder is deleted. */
    static FGameplayTag installHandoverSet(const FString& receivedDir, const FS_SaveSlotPaths& paths, const FString& slotName,
                                           const FString& expectedWorldId, int32 minSchema);
    /** A usable slot name for a handover copy that isTaken says is free: suggested (or "Handover" when it is unusable), then suggested_2,
     *  suggested_3 ... (the base is shortened so the name stays usable). Empty if no free name is found. Never names a taken slot. */
    static FString makeUniqueSlotName(const FString& suggested, TFunctionRef<bool(const FString&)> isTaken);
};