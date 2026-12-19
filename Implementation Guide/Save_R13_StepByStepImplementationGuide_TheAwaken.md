# Save Framework — UE 5.8 Implementation Guide

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** Start Again is removed from the game's menus. `USaveSubsystem::startAgain()` and the `worldID` rule **stay as written** (built, tested, now with no caller in the UI): do not delete them, so a later reset button needs no rewrite. The "Start Again screen" in the left-to-build list is **no longer wanted**. A restart that keeps the bag but only the items of the last save (the dropped Restart Checkpoint idea) was **not** built; nothing in this guide changes for it.

Oct 18, 2026 · @silver · v5.1 (compiled, linked and tested on UE 5.8: smoke test and 8 automation tests pass; the rest of the test plan is still open, see the test status below)

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `USaveSubsystem` recovery | New `slotNeedsRecovery`, `writeStarted`. A write that fails after starting marks the slot; the next `startSave` runs `FSaveSlotStore::recoverSlot` first. Reset in `beginNewWorld`, `unloadSlot`, `loadSlot`. | SIM-SAVE-003 |
| `isUsableSlotName` | One check, `FSaveSlotStore::isUsableSlotName`. | SIM-SAVE-002 |
| `SaveSmokeTest` | The command exists only outside shipping. | SIM-SAVE-001 |
| `FSaveSlotStore::finalizeFiles` (new), `FS_SaveWriteJob::FS_OutFile` | `addFileToJob` only serializes; bytes, CRC and manifest sizes are built on the worker at the start of `executeWriteJob`. `SaveGameToMemory` still runs on the game thread. | FIX-14 (part) |
| `USaveSubsystem` write path, `FS_SaveWriteJob::FS_OutFile` (`save`, `serializeOnGameThread`), `FS_SaveWriteJob::writeResult`, `FSaveSlotStore::finalizeFiles` (now returns a tag), `FSaveFileIO::holdsOnlyPlainData` (new), `UAwakenSaveSettings::serializeOnWorker` and `serializeBudgetMsPerFrame` (new) | FIX-14 finished. The capture frame only reads the participants and copies their snapshots into each file's save object (Doc R13 3.11, one capture step, kept). `SaveGameToMemory` then runs on the worker for every file that holds plain data, inside `finalizeFiles`, under an `FGCScopeGuard`. A file whose snapshots hold an object reference (R13 asks for ids only) is serialized on the game thread from the next frame on, a few per frame under `serializeBudgetMsPerFrame` (`stepSerialize`, core ticker), then the write starts (`launchWrite`). A level change (`PreLoadMap` → `flushGameThreadSerialize`) finishes those files at once; `Deinitialize` writes a save that is still serializing (never dropped). `exportHandoverCopy` releases its capture only after `writeHandoverExport` has serialized it. Same bytes as before. Report: `Reports/FIX14_SaveSerializationOffCaptureFrame_Report.md`. | FIX-14 |
| `getRegisteredKeys(scope, owner)` (new) | Used by the Game Flow participant check. | SIM-SAVE-004 |
| `SavePoint` | New BeginPlay that goes dormant. | FIX-5 |
| World participants | New key `Carry` (B07, K23): what players carried at the save. | K23 |

---
> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** Optimization card FIX-14 (OPT-SAV-001, OPT-SAV-002) and findings SIM-SAVE-001 to SIM-SAVE-004 changed this framework. What changed in this guide, and nothing else:
> 1. **A save is serialized off the capture frame (FIX-14).** The capture frame only copies each participant's snapshot into a save object (plain copies). Then:
>    - a file whose snapshots hold **only plain data** (`FSaveFileIO::holdsOnlyPlainData`, game thread only, it keeps a type cache) is serialized (`SaveGameToMemory`), checksummed and written **on the worker thread**;
>    - a file whose snapshots hold a hard, weak or lazy **object reference** (a participant that broke the "ids only" rule of 3.11), an interface or a delegate is serialized on the **game thread**, from the next frame on, under `serializeBudgetMsPerFrame` (2 ms, at least one file per frame; 0 means all in the capture frame, the old one-frame save);
>    - a level change (`PreLoadMap`) serializes the rest at once (`flushGameThreadSerialize`), while every object the snapshots name is still alive. `isSerializingOnGameThread()` is true meanwhile, and `hasPendingSaves()` stays true.
> 2. **New settings in `UAwakenSaveSettings`:** `serializeOnWorker` (true; off = every file on the game thread, spread over frames) and `serializeBudgetMsPerFrame` (2.0). `writeAsync` (true) still turns the worker off for fast tests.
> 3. **A failed commit is settled before the next save (SIM-SAVE-003).** A write that failed after it touched the disk may have left `Current` renamed away and `Staging_N` behind. `slotNeedsRecovery` is set, and the next save settles the folders first (`recoverSlot`). If they cannot be settled, the save is refused, so no character can be dropped from the slot.
> 4. **One slot-name rule (SIM-SAVE-002):** the store's `isUsableSlotName` (no trailing dot or space, at most 64 characters, not `.` or `..`, no Windows device names such as CON, NUL, COM1).
> 5. **`SaveSmokeTest` is never registered in Shipping (SIM-SAVE-001);** it deletes the SmokeTest slot and damages a file on purpose.
> 6. **`SavePoint` goes network dormant** (FIX-4, OPT-SAV-002); the interaction lock wakes it before it writes (FIX-5).
> 7. **A dev query:** `USaveSubsystem::getRegisteredKeys(scope, owner)` lists the keys of every registered participant of a scope (SIM-SAVE-004). Game Flow's `Awaken.GameFlow.CheckParticipants` uses it to prove that every saved key is restored.
> 8. **Not changed:** the file layout, the manifest, the backup, the schema versions, the participants' contract.
> 9. New tests: `SaveSpreadTests` (run `Automation RunTests Awaken.Save.Spread`; it prints the measured capture-frame time for the old and the new path) and `SaveHandoverTests` (the file side of the host handover copy, B20 Step 18.1). Appendix X has the new settings and members.

## Overview

Save is one game-instance subsystem that never looks inside your data: each framework hands it an opaque snapshot, the subsystem captures every snapshot in one server step, and it writes a World file plus one Character file per player as a single both-or-neither set (Doc R13 3.3, 3.7, 3.11). This guide builds that in 15 numbered steps, in C++ with every public surface Blueprint-callable, in the same style as your `ULocalizationSubsystem`: commands and queries split, an `FS_...Result` with a `failReasonTag`, native tags, and settings in a `UDeveloperSettings` class.

&#91;embedded content: save architecture · sources, subsystem, slot folder\]

Frameworks hand snapshots in, the subsystem builds the whole set in Staging, and one rename makes it Current; Game Flow reads it back in an order it owns.

What you build, in order:

| Piece | Kind | Job | Steps |
| --- | --- | --- | --- |
| `E_SaveScope`, `E_SaveBagOutcome`, `E_SaveRestoreSource` | Enums | Closed sets that drive branching (Doc02 §3) | 1 |
| `FS_SaveResult`, `FS_SaveSlotHeader`, `FS_SnapshotRecord`, `FS_BagRecord`, `FS_SaveMessage` | Structs | Results, slot list data, snapshot carrier, bag record | 2 |
| `T_SaveFramework` | Native gameplay tags | `Save.*`, `Save.FailReason.*`, `Interaction.Save` | 3 |
| `UAwakenSaveSettings` | Developer settings | Hold time, away hold, backup toggle: all tuning as data | 4 |
| `IBPI_SaveParticipant`, `USaveParticipantComponent` | Interface + base component | What every framework implements to be saved | 5 |
| `IBPI_SavePlayerSubject`, `IBPI_SaveGateSource`, `IBPI_SaveBagProvider` | Interfaces | Player identity, refusal rules, bag records | 5 |
| `UAwakenWorldSave`, `UAwakenCharacterSave` | `USaveGame` | The two payloads | 6 |
| `FSaveFileIO`, `FSaveSlotStore` | C++ helpers | File envelope, checksum, manifest, staging, backup set | 7 |
| `USaveSubsystem` | Game instance subsystem | Registry, gates, queue, capture, write, load, delete | 8, 9 |
| `FSaveBagReconciler` | C++ helper | The "saved state wins" bag rule as a pure function | 10 |
| `ASavePoint` | Actor | Hold-to-save, built on the hold-to-activate pattern | 11 |
| `USaveFeedbackComponent` | Controller component | Tells a co-op client how its save went | 12 |
| Participant examples, Game Flow calls, Blueprint exposure | Integration | How frameworks plug in and how B06 drives restore | 13 to 15 |

Save does not own what is inside a snapshot (each framework owns its struct), the restore order, the loading cover, or the safe-position check. Those stay in B06 and B16 (Doc R13 0.2). Compile after every numbered step; each one builds on the last.

## What changed in v5

v4.1 and earlier were never compiled. (v4.2 was the first compiled version; v5 adds text corrections only, no code changes.) v5 is the same design with every fix needed to **compile and link on UE 5.8** (Win64, Development Editor, `TheAwakenEditor`), checked against a real project. Nothing in it has been *run* yet: the smoke test and the test plan are still to do. If you follow this guide from step 1 you should not meet any of the build errors listed here.

| # | Where | What was wrong | What v5 does |
| --- | --- | --- | --- |
| 1 | Everywhere | The module macro was written `AWAKEN_API`. | Written `THEAWAKEN_API` (module `TheAwaken`). Use `<YOURMODULE>_API`, in capitals, from your `.Build.cs`. |
| 2 | Step 5 | `BlueprintPure` on interface functions. UHT stops with `BlueprintPure specifier is not allowed for interface functions`. | Removed from the 8 query functions of `IBPI_SaveParticipant` and `IBPI_SavePlayerSubject`. In Blueprint they are normal call nodes. |
| 3 | Step 5 | `#include "SaveParticipant.h"` in the component header, a file that does not exist. | `#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"`. |
| 4 | Step 7a | `SaveFileHeader.cpp` has no same-named header. Unreal requires a `.cpp` to include its same-named header **first** (`Expected SaveFileHeader.h to be first header included`). | New `SaveFileHeader.h`, and it is the first include of the `.cpp`. See the first-include rule below. |
| 5 | Step 7b | `reader->totalSize()` does not exist. | `reader->TotalSize()`. |
| 6 | Step 7d | `listSlotNames`, `deleteSlot` and `characterFileName` were described but never written. The settings path was spelled out twice. | All three are written out. A `slotsRootFolder()` helper holds the shared path. `deleteSlot` refuses an empty or altered name, which would otherwise resolve to the folder of every slot. |
| 7 | Step 7d | `recoverSlot` promoted a valid `Staging` set with `if(!reason.IsValid() && moveDir(...))`. When the rename failed (a file lock) the loop fell through and the next block **deleted that valid set** as "partial". | The promotion is its own `if`; a failed move returns `IoError` and deletes nothing. The decision table says so. |
| 8 | Step 8 | `FD_SaveEvent` declared alone in `D_SaveFramework.h`. UHT only reads headers with `UCLASS` or `USTRUCT` markup, so it stops with `Unable to find 'class', 'delegate', 'enum', or 'struct' with name 'FD_SaveEvent'`. A `.generated.h` include does not fix it. | Declared in `SaveSubsystem.h` above the class. `D_SaveFramework.h` stays as an empty placeholder. |
| 9 | Step 8 | "Compile check" told you to add empty bodies, without saying which. | Appendix B has the exact temporary stubs, so Steps 8 to 13 build. The two Step 12 files are needed by Step 8 and are created first. |
| 10 | Steps 8, 9 | `AddUnique` with a raw `UObject*`, and `AsyncTask` given a `TFunction` variable. | Explicit `TWeakObjectPtr<UObject>(...)`, and the lambda passed straight to `AsyncTask` (the form that compiled). |
| 11 | Step 11 | `IBPI_Interactable` and `IBPI_InteractableHoldToActivate` can be empty skeleton files, and `ASavePoint` then cannot inherit them. | **Variant A** compiles without them. **Variant B** is the original, for when the Interaction framework exists. |
| 12 | Step 12 | Said nothing about how to put the component on the PlayerController Blueprint. | Click-by-click steps added. |
| 13 | Step 15 | Said queries are pure nodes. The interface queries no longer are. | Wording corrected. |
| 14 | New | The build errors are not in the guide. | Appendix A lists every error we hit, with its cause and fix. |

## Before you start

**Compile status.** v5 compiles and links on UE 5.8. The compile-time engine questions that were marked *Verify* are answered (the `FInstancedStruct` include, `TStrongObjectPtr` with the complete type, interface defaults with `BlueprintNativeEvent`, `UGameplayMessageSubsystem`). What is still unproven is behaviour at run time: the directory rename, `CopyDirectoryTree`, the `SaveGameToMemory` round trip and the whole test plan.

**Assumptions to replace**

- The module API macro is written `THEAWAKEN_API`, for a module named `TheAwaken`. The macro is the module name in capitals plus `_API`; take it from your `.Build.cs`.
- Interaction signatures (`IBPI_Interactable`, `IBPI_InteractableHoldToActivate`) come from Doc B18 3.2 and B11 3.4, which call their shape PROPOSED. Step 11 follows the names; match the exact signatures to your headers. If those two headers are still empty skeleton files, use Variant A in Step 11, which does not need them.
- Structs use `FS_` in C++ (the `S_` in Doc02 §2 is the Blueprint-facing name), enums use `E_`, as in your Localization code.
- Items marked PROPOSED in Doc R13 are built as proposed and listed under Open items.

**Code style (Doc02 §20)**

- Names: every variable, parameter, member and function is camelCase, with no type or scope prefix (no `b`, `m_`, `In` or `Out`). Types keep their Doc02 §2 prefixes: `E_`, `FS_`, `UBPI_` and `IBPI_`, `FD_`, and `T_` for native tag variables.
- Braces: the opening brace stays on the line of its statement, with no space before it and none after `if`, `for` or `while`. Every body has braces, the closing brace is alone on its line, and `else` is written `}else{`.
- Names Unreal forces stay as the engine spells them: `Initialize`, `Deinitialize`, `BeginPlay`, `EndPlay`, `Execute_` plus the function name, the `_Implementation` suffix, `GENERATED_BODY`, `bReplicates`, the log category `LogAwakenSave` (Doc B22 3.9), and engine calls such as `Num()`, `IsValid()` and `GetWorld()`.
- Interfaces are declared `Blueprintable` (the Doc02 20.2 sample shows `BlueprintType`) for the reason given in Step 5.
- `FSaveFileIO`, `FSaveSlotStore` and `FSaveBagReconciler` are plain C++ classes that Doc02 gives no prefix, so they keep their names.
- Turn off format-on-save for these files. The default clang-format, Rider and Visual Studio settings move braces back to their own line (Doc02 20.6).

**Unreal rules that stop a build.** Each one cost a failed build, so they are written down here.

1. **First-include rule.** If a `.cpp` has a header with the same name in the module (`SaveFileHeader.cpp` and `SaveFileHeader.h`), the **first** `#include` of the `.cpp` must be that header, even when the header is empty. Unreal reports `Expected X.h to be first header included`. An empty `.cpp` is exempt. The `.cpp` files that have no same-named header are exempt too.
2. **A delegate needs a reflected header.** UHT only parses headers that contain `UCLASS`, `USTRUCT`, `UENUM` or `UINTERFACE`. Declare a `DECLARE_DYNAMIC_...` delegate in such a header, above the class that uses it.
3. **No `BlueprintPure` on an interface function.** Use plain `BlueprintNativeEvent`.
4. **A `.h` goes in `Public/`, a `.cpp` in `Private/`.** After copying a file, check that its first line is what the guide shows (`#pragma once` for a header, `#include "SaveFramework/<Name>.h"` for a source) and that it is not a copy of another file. Two swapped files cause `C1014 too many include files: depth = 1024` and `LNK2005`.
5. **Switch off format-on-save** (see Code style): it moves the opening braces.

**Decisions I made where the spec is silent**

| Question | Decision | Why |
| --- | --- | --- |
| How does Save carry a snapshot it cannot see? | `FInstancedStruct` per snapshot, in `FS_SnapshotRecord` | Typed, Blueprint-usable, serializes inside a `USaveGame`. It lives in CoreUObject since 5.5 (`#include "StructUtils/InstancedStruct.h"`), so no extra module. *Verify on 5.8.* |
| File format (Doc R13 3.11) | One envelope per file: magic, binary header, then the `SaveGameToMemory` bytes | The header (schema version, build, time, checksum, ids) can be read without loading the payload, which the world header and slot list need |
| Both-or-neither write | Write every file into a `Staging_N` folder, manifest last, then rename folders: `Current` to `Retired`, `Staging_N` to `Current` (the commit), `Retired` to `Backup`. Nothing is deleted before the new set is in place | One folder rename is the commit. A set is whole or absent |
| Host hitch | Capture and serialize on the game thread, write files on a worker thread | Capture must be one consistent step; disk should not block the host |
| How do rules from B02, B12 and B16 reach Save without a hard link? | Small interfaces they implement and register (`IBPI_SaveGateSource`, `IBPI_SaveBagProvider`) | Doc00 4.2: no hard dependency on a framework that may not exist yet |
| Who stores the 15-minute held state? | `USaveSubsystem` stores it; Doc B20 calls `storeHeldCharacter` from the GameMode's Logout | The held state must be written as a Character file by the same capture, so it has to sit next to the writer. Confirm with B20's owner |
| Delegate or Gameplay Message? | Both, raised together by one function | Doc02 §11 says Gameplay Messages are the one mechanism; the delegate is the Blueprint-friendly mirror, like your `OnLanguageChanged` |

**Build.cs**

```csharp
PublicDependencyModuleNames.AddRange(new string[]
{
    "Core", "CoreUObject", "Engine",
    "GameplayTags", "DeveloperSettings",
    "Json", "JsonUtilities",
    "GameplayMessageRuntime"   // module of the GameplayMessageRouter plugin (Doc02 §1)
});
```

Enable the `GameplayMessageRouter` plugin in the `.uproject` if it is not already (Doc02 §1 lists it).

## Files To Create

Paths follow Doc02 20.3. The same folder tree is used under `Public/` (headers) and `Private/` (sources). The numbered folders hold one file per category; every other file sits in the framework folder.

```text
Source/<YourModule>/
  Public/SaveFramework/
    00Enums/        E_SaveFramework.h                  Step 1
    01Structs/      S_SaveFramework.h                  Step 2; Steps 7, 8 and 10 add structs to it
    02Tags/         T_SaveFramework.h                  Step 3
    03Interfaces/   BPI_SaveParticipant.h  BPI_SavePlayerSubject.h  BPI_SaveGateSource.h  BPI_SaveBagProvider.h    Step 5
    04Delegates/    D_SaveFramework.h                  Step 8 (an empty placeholder: the delegate lives in SaveSubsystem.h)
    SaveConstants.h  AwakenSaveSettings.h              Step 4
    SaveParticipantComponent.h                         Step 5
    AwakenSaveGame.h                                   Step 6
    SaveFileHeader.h  SaveFileIO.h  SaveSlotStore.h    Step 7
    SaveSubsystem.h                                    Step 8
    SaveBagReconciler.h                                Step 10
    SavePoint.h  SaveFeedbackComponent.h               Steps 11, 12
  Private/SaveFramework/
    02Tags/         T_SaveFramework.cpp                Step 3
    SaveParticipantComponent.cpp                       Step 5
    AwakenSaveGame.cpp                                 Step 6
    SaveFileHeader.cpp  SaveFileIO.cpp  SaveSlotStore.cpp    Step 7
    SaveSubsystem.cpp                                  Steps 8, 9, 14
    SaveBagReconciler.cpp                              Step 10
    SavePoint.cpp  SaveFeedbackComponent.cpp           Steps 11, 12
```

## Steps 1 to 4: enums, structs, tags, settings

These four steps are pure data. Nothing talks to the engine yet, so they compile on their own.

### Step 1. Enums

Only closed sets that drive code branching are enums (Doc02 §3). Which things can fail is a tag, not an enum. All three enums share one file (Doc02 20.3).

```cpp
// Public/SaveFramework/00Enums/E_SaveFramework.h  (every enum of the framework, Doc02 20.3)
#pragma once
#include "CoreMinimal.h"
#include "E_SaveFramework.generated.h"

UENUM(BlueprintType)
enum class E_SaveScope : uint8{
    World     UMETA(DisplayName = "World"),   // host owns it: buildings, time, unlocks, bags in the world
    Character UMETA(DisplayName = "Character")   // one player's own state: bag, meters, position
};

// E_SaveBagOutcome: result of the bag rule, Doc R13 3.6
UENUM(BlueprintType)
enum class E_SaveBagOutcome : uint8{
    NoConflict,   // the world holds no bag owned by this character
    SavedStateWinsRemoveWorldBag,   // normal case: the Character file keeps the bag, the world bag is deleted
    WorldBagWinsPlayerBagless   // exception ST-01: the world file is newer and already holds the bag
};

// E_SaveRestoreSource: where a returning player's state comes from, Doc B06 P2
UENUM(BlueprintType)
enum class E_SaveRestoreSource : uint8{
    None,   // new character: no held state, no file (or a different worldID)
    HeldState,   // returned inside the 15-minute hold
    File,   // the Character file on the host
    FileRefused,   // a Character file exists for this player but failed its check: the host chooses (Step 14)
    FileUnsupported   // written by another version of the game: this build cannot read it and never touches it
};
```

### Step 2. Structs

Every persisted field carries `SaveGame`. Inside an `FInstancedStruct` snapshot, a missing `SaveGame` flag does **not** keep a field out of the file: such a field is still written (confirmed on 5.8 by the smoke test). To keep a field out of a snapshot, mark it `Transient`. All structs of the framework live in one file, `S_SaveFramework.h`. The five below start it; Steps 7, 8 and 10 each add more, marked *Add to*.

```cpp
// Public/SaveFramework/01Structs/S_SaveFramework.h  (every struct of the framework; later steps add to it)
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/PlayerState.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/00Enums/E_SaveFramework.h"
#include "S_SaveFramework.generated.h"   // always the last include

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SaveResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Save") bool success = false;
    /** Empty on success. A Save.FailReason.* or Interaction.FailReason.* tag otherwise (Doc02 §6). */
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGameplayTag failReasonTag;
    UPROPERTY(BlueprintReadOnly, Category = "Save") int32 saveCounter = 0;

    static FS_SaveResult ok(int32 inCounter = 0){
        FS_SaveResult r;
        r.success = true;
        r.saveCounter = inCounter;
        return r;
    }
    static FS_SaveResult fail(const FGameplayTag& reason){
        FS_SaveResult r;
        r.failReasonTag = reason;
        return r;
    }
};

// what a framework hands Save; Save never opens data
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SnapshotRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame, BlueprintReadOnly) FName saveKey;   // stable forever (Doc02 19.3)
    UPROPERTY(SaveGame, BlueprintReadOnly) int32 snapshotVersion = 1;
    UPROPERTY(SaveGame, BlueprintReadOnly) FInstancedStruct data;   // the framework's own S_...SaveRecord
};

// Doc R13 section 4; owner is a CHARACTER, not a player
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BagRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame, BlueprintReadWrite) FGuid bagID;
    UPROPERTY(SaveGame, BlueprintReadWrite) FGuid ownerCharacterID;
    UPROPERTY(SaveGame, BlueprintReadWrite) FVector location = FVector::ZeroVector;
    /** Doc R01's snapshot: contents, hotbar bindings, equipped gear. Not worn clothes, no reservations (Index A110). */
    UPROPERTY(SaveGame, BlueprintReadWrite) FInstancedStruct contents;
};

// for the slot-selection screen, Doc B17
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SaveSlotHeader{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FString slotName;
    /** False = a slot that was never saved. The UI shows the R10 key UI.SlotList.NeverSaved ("New, not saved"). */
    UPROPERTY(BlueprintReadWrite) bool hasFiles = false;
    /** Empty when the header was read. Otherwise why a slot WITH files could not be read: SchemaTooNew or MigrationMissing (a newer or older game wrote it; not damaged)
     *  or another reason. With hasFiles true the UI must not show "New, not saved" and must not offer a new game over it. */
    UPROPERTY(BlueprintReadWrite) FGameplayTag unreadableReason;
    UPROPERTY(BlueprintReadWrite) FDateTime savedAtUtc;
    UPROPERTY(BlueprintReadWrite) int32 schemaVersion = 0;
    UPROPERTY(BlueprintReadWrite) int32 dayCount = 0;
    UPROPERTY(BlueprintReadWrite) FGameplayTag seasonTag;
    UPROPERTY(BlueprintReadWrite) FGameplayTag difficultyTag;
};

// Gameplay Message payload for Save.Started / Completed / Failed
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SaveMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) TObjectPtr<APlayerState> player = nullptr;   // UI shows the notice only for its own player
    UPROPERTY(BlueprintReadWrite) FGameplayTag failReasonTag;   // empty unless Save.Failed
};
```

Doc R13 4.1 lists a Scope in the payload. Since Index A93 every save writes the whole set, so Scope is always both and I left it out.

### Step 3. Native tags

Same pattern as your `TAG_Localization_FailReason_NoFallbackAvailable`. Doc02 §2 says to extend an existing root before making a new one: `Save.Started`, `Save.Completed`, `Save.Failed`, `Save.WorldOlderThanCharacter` and `Interaction.Save` already exist in the TagRegistry. The `Save.FailReason.*` family is new and PROPOSED, so add it to the registry (Doc00 7.1).

```cpp
// Public/SaveFramework/02Tags/T_SaveFramework.h
#pragma once
#include "NativeGameplayTags.h"

// Messages (Doc R13 4.1)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_Started);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_Completed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_Failed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_WorldOlderThanCharacter);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_CharacterFileRefused);   // host-only notice: a Character file was set aside
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_Save);

// Refusal and failure reasons (PROPOSED family)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_NoActiveSlot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_RestoreNotFinished);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_WriteFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_ManifestInvalid);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_FileMissing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_CorruptFile);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_ChecksumMismatch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SchemaTooNew);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_MigrationMissing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SlotUnreadable);   // Current and Backup both refused
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_NoIdentity);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SaveInProgress);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_RestoreFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_ParticipantNotRegistered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SnapshotTypeMissing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_IoError);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SlotNameInvalid);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Save_FailReason_SlotNotEmpty);   // beginNewWorld over a slot that has files
```

```cpp
// Private/SaveFramework/02Tags/T_SaveFramework.cpp
#include "SaveFramework/02Tags/T_SaveFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_Started,   "Save.Started",   "A save capture began. Delivery: server, then local to the requesting player (Doc02 19.2)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_Completed, "Save.Completed", "The set was committed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_Failed,    "Save.Failed",    "The save was refused or the write failed; see FailReasonTag");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_WorldOlderThanCharacter, "Save.WorldOlderThanCharacter", "Raised once at join when the world is older than the character");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_CharacterFileRefused, "Save.CharacterFileRefused", "Host only: a Character file failed its check and was set aside; the rest of the set is fine");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Interaction_Save, "Interaction.Save", "Marks the Save Point's hold-to-activate interaction");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_NotAuthority,   "Save.FailReason.NotAuthority",   "A server-only call was made on a client");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_NoActiveSlot,   "Save.FailReason.NoActiveSlot",   "No slot is active (B06 has not selected one)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_RestoreNotFinished, "Save.FailReason.RestoreNotFinished", "The host restore has not finished (Loading.Gate.SaveRestored)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_WriteFailed,    "Save.FailReason.WriteFailed",    "A file could not be written or read back");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_ManifestInvalid,"Save.FailReason.ManifestInvalid","The manifest is missing or unreadable");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_FileMissing,    "Save.FailReason.FileMissing",    "The manifest lists a file that is not there");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_CorruptFile,    "Save.FailReason.CorruptFile",    "Bad magic, bad header or wrong size");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_ChecksumMismatch,"Save.FailReason.ChecksumMismatch","The payload checksum does not match the header");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SchemaTooNew,   "Save.FailReason.SchemaTooNew",   "The file was written by a newer game");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_MigrationMissing,"Save.FailReason.MigrationMissing","No migration step exists for an older snapshot");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SlotUnreadable, "Save.FailReason.SlotUnreadable", "Current and Backup sets are both refused (Doc R13 3.11 recovery choices)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_NoIdentity,     "Save.FailReason.NoIdentity",     "A player has no PlayerIdentity yet");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SaveInProgress, "Save.FailReason.SaveInProgress", "A slot change was refused because a write is running");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_RestoreFailed, "Save.FailReason.RestoreFailed", "A restore step failed; that player or the world counts as not restored");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_ParticipantNotRegistered, "Save.FailReason.ParticipantNotRegistered", "A record exists for a key and no registered participant claims it yet");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SnapshotTypeMissing, "Save.FailReason.SnapshotTypeMissing", "A record's struct type no longer exists (renamed or removed)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_IoError, "Save.FailReason.IoError", "A file exists but could not be read: a lock, not corruption. Nothing is parked or deleted.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SlotNameInvalid, "Save.FailReason.SlotNameInvalid", "The slot name is not a valid folder name");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Save_FailReason_SlotNotEmpty, "Save.FailReason.SlotNotEmpty", "A new world was asked for in a slot that has files; delete the slot first");
```

Refusals from the Save Point gate reuse the Interaction tags from Doc B18 (`Interaction.FailReason.EnemyAware`, `.NotAllowedInState`, and the PROPOSED `.Bagless`). Do not define them again here. The same goes for Interaction.Save: if the Interaction framework already declares it natively, delete the Interaction.Save lines from this file, so that a tag is declared in one place only. The family grew after the review: SaveInProgress, RestoreFailed, ParticipantNotRegistered, SnapshotTypeMissing, IoError, SlotNameInvalid and SlotNotEmpty, plus the host notice Save.CharacterFileRefused. All are PROPOSED and go into the tag registry with the rest.

### Step 4. Settings and constants

Tuning is data (Doc00 2.7), so the numbers live in a developer-settings class. The "nearby" distance for the aware-hostile gate is Doc B12's value, not Save's.

```cpp
// Public/SaveFramework/SaveConstants.h
#pragma once
#include "CoreMinimal.h"

namespace AwakenSave{
    /** Bump when a framework-independent rule changes (not for the header layout: that is envelopeVersion). Files newer than this are refused. */
    constexpr int32 schemaVersion = 1;
    constexpr uint32 fileMagic = 0x41575356;   // 'AWSV'
    /** Layout of the envelope and header. Fields are only ever appended, and a reader ignores trailing header bytes. */
    constexpr int32 envelopeVersion = 1;
}
```

```cpp
// Public/SaveFramework/AwakenSaveSettings.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenSaveSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Save"))
class THEAWAKEN_API UAwakenSaveSettings : public UDeveloperSettings{
    GENERATED_BODY()
public:
    UAwakenSaveSettings(){
        CategoryName = TEXT("Awaken");
        SectionName = TEXT("Save");
    }

    /** Folder under Saved/SaveGames/ that holds every slot. */
    UPROPERTY(Config, EditAnywhere, Category = "Files") FString saveRootFolder = TEXT("Awaken");

    /** Doc R13 3.11: keeping the previous set as a backup is recommended, not required. */
    UPROPERTY(Config, EditAnywhere, Category = "Files") bool keepBackupSet = true;

    /** Write files on a worker thread. Turn off in automation tests so the write finishes inside the test. */
    UPROPERTY(Config, EditAnywhere, Category = "Files") bool writeAsync = true;

    /** Oldest schema this build can still migrate from (Doc R13 3.11: back to the last public release). */
    UPROPERTY(Config, EditAnywhere, Category = "Files", meta = (ClampMin = "1")) int32 minSupportedSchemaVersion = 1;

    /** PROPOSED placeholder: Doc B18 3.6 says hold durations are data and gives no value for Save. */
    UPROPERTY(Config, EditAnywhere, Category = "Save Point", meta = (ClampMin = "0.1", Units = "s")) float saveHoldSeconds = 2.0f;

    /** Doc B20 3.8: the host keeps a dropped player's live state for 15 minutes, on real time. */
    UPROPERTY(Config, EditAnywhere, Category = "Away", meta = (ClampMin = "1", Units = "s")) float awayHoldSeconds = 900.0f;

    static const UAwakenSaveSettings* get(){
        return GetDefault<UAwakenSaveSettings>();
    }
};
```

Compile. Open Project Settings and confirm an **Awaken > Save** page appears.

## Steps 5 and 6: the contracts and the two save classes

### Step 5. Interfaces

Four small interfaces. Each is `BlueprintNativeEvent`, so a framework can implement it in C++ or in Blueprint, and Save always calls it the same way: `IBPI_SaveParticipant::Execute_getSaveKey(obj)`, never `obj->getSaveKey()`. That is what lets your Blueprint layer take part, like the final parts of your Localization example. All four are declared Blueprintable, not just BlueprintType: BlueprintType alone lets Blueprint hold a reference to the interface, but only Blueprintable lets a Blueprint class implement it.

**No `BlueprintPure` on interface functions.** UHT rejects it (`BlueprintPure specifier is not allowed for interface functions`). The read-only queries below are therefore plain `BlueprintNativeEvent` and appear in Blueprint as normal call nodes with exec pins. C++ is not affected: it always calls them through `Execute_`.

`IBPI_SaveParticipant` is the Doc R13 3.7 contract: stable key, scope, snapshot version, snapshot out, restore in, one migration step.

```cpp
// Public/SaveFramework/03Interfaces/BPI_SaveParticipant.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameFramework/PlayerState.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/00Enums/E_SaveFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "BPI_SaveParticipant.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_SaveParticipant : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SaveParticipant{
    GENERATED_BODY()
public:
    /** Written in the file. Never rename or reuse after release (Doc02 19.3, Extension rule 5). */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") FName getSaveKey() const;
    UFUNCTION(BlueprintNativeEvent, Category = "Save") E_SaveScope getSaveScope() const;
    /** Current layout version of this framework's snapshot struct. Starts at 1. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") int32 getSnapshotVersion() const;
    /** Character scope only: the PlayerState this participant belongs to. World scope returns null. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") APlayerState* getSaveOwner() const;

    /** QUERY (Doc02 §4): never mutates. True with a valid struct = write it. False = KEEP the record the file already has for this key.
     *  To delete a record on purpose, return true with an empty (invalid) FInstancedStruct. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") bool getSnapshotForSave(FInstancedStruct& snapshot) const;

    /** COMMAND: rebuild state from a snapshot already migrated to the current version. Skip unknown item ids and log one line (Doc R13 3.11). */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") bool restoreFromSnapshot(const FInstancedStruct& snapshot, int32 savedVersion);

    /** One step from fromVersion to fromVersion + 1, written as data. Return false when no step exists: the set is refused. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") bool migrateSnapshotStep(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const;

    /** World scope only, optional: fill the slot-list fields (day, season, difficulty). Return true if you changed contribution. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") bool contributeToSlotHeader(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const;
};
```

*Verify:* for an interface, UHT normally supplies an empty `_Implementation` for every `BlueprintNativeEvent`, so implementers override only what they need and the rest return 0 or false. If your build complains about a missing `_Implementation`, add the empty one in the implementer. Do not define defaults inside the interface. Save treats a version below 1 as 1.

`IBPI_SavePlayerSubject` goes on the PlayerState (Doc B19 3.2 puts identity, characterID and the inventory data there). Save reads the identity that keys the file (Doc B05 3.5) and the bag the player holds (Doc R13 3.6). It also takes one command, setCharacterId, which Save calls during the join restore (Step 14), so a new character's id and a returning character's saved id both land on the PlayerState. Without it the bag rule has no id to match on.

```cpp
// Public/SaveFramework/03Interfaces/BPI_SavePlayerSubject.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_SavePlayerSubject.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_SavePlayerSubject : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SavePlayerSubject{
    GENERATED_BODY()
public:
    /** Doc B05 3.5: platform account id, else the cached platform id, else the local id. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") FString getPlayerIdentity() const;
    /** The cached platform id and the local id, so a file is found by either (Doc R13 3.10). */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") void getLinkedPlayerIds(TArray<FString>& linkedIds) const;
    /** New unique id per character; owner of every bag the character drops (Doc R13 3.10). */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") FGuid getCharacterId() const;
    /** Doc R01: the bag this player holds, or an invalid Guid when Bagless. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") FGuid getHeldBagId() const;
    /** COMMAND, server only. Save calls it from beginCharacterRestore (Step 14): a new character's id, or the id the file stored. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") void setCharacterId(FGuid newCharacterId);
};
```

`IBPI_SaveGateSource` lets B02, B12 and B16 add rules without Save linking to them. Anything that refuses a save, or excludes a player from the Character write, implements it and registers once.

```cpp
// Public/SaveFramework/03Interfaces/BPI_SaveGateSource.h
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "GameFramework/PlayerState.h"
#include "BPI_SaveGateSource.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_SaveGateSource : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SaveGateSource{
    GENERATED_BODY()
public:
    /** Server only. The requester asked to save. Return a refusal tag (Interaction.FailReason.*), or an invalid tag to allow.
     *  B12: isPlayerDetected -> EnemyAware.  B02: Downed / Restrained / Bagless.  B06 or B16: host restore not finished. */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") FGameplayTag getSaveRefusalReason(APlayerState* requester) const;

    /** Server only. True = this connected player keeps the previous Character file (Bagless, Downed, Restrained: Doc R13 3.3). */
    UFUNCTION(BlueprintNativeEvent, Category = "Save") bool shouldKeepPreviousCharacterFile(APlayerState* player) const;
};
```

`IBPI_SaveBagProvider` is how Save reads and edits the bags lying in the world. Doc B02 owns that registry; Doc R13 owns the record shape.

```cpp
// Public/SaveFramework/03Interfaces/BPI_SaveBagProvider.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "BPI_SaveBagProvider.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_SaveBagProvider : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SaveBagProvider{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, Category = "Save") void getBagRecordsForSave(TArray<FS_BagRecord>& bags) const;   // Query
    UFUNCTION(BlueprintNativeEvent, Category = "Save") void restoreBagRecords(const TArray<FS_BagRecord>& bags);   // Command, B06 World step 11
    UFUNCTION(BlueprintNativeEvent, Category = "Save") void removeBagRecord(FGuid bagID);   // Command, saved state wins
    UFUNCTION(BlueprintNativeEvent, Category = "Save") int32 removeBagsOwnedBy(FGuid ownerCharacterID);   // Command, fresh character
};
```

Finally, a base component so most frameworks write only the snapshot code. It registers on the server only (Doc00 5.2), because clients never save. A Character-scope component must sit on a `PlayerState`; its owner is the player it belongs to. It is `Blueprintable`, so a Blueprint component can override `getSnapshotForSave` and `restoreFromSnapshot` as events.

```cpp
// Public/SaveFramework/SaveParticipantComponent.h
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "SaveParticipantComponent.generated.h"

UCLASS(Abstract, Blueprintable, ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USaveParticipantComponent : public UActorComponent, public IBPI_SaveParticipant{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Save") FName saveKey;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Save") E_SaveScope scope = E_SaveScope::World;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Save", meta = (ClampMin = "1")) int32 snapshotVersion = 1;

    virtual FName getSaveKey_Implementation() const override{
        return saveKey;
    }
    virtual E_SaveScope getSaveScope_Implementation() const override{
        return scope;
    }
    virtual int32 getSnapshotVersion_Implementation() const override{
        return snapshotVersion;
    }
    virtual APlayerState* getSaveOwner_Implementation() const override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
};
```

```cpp
// Private/SaveFramework/SaveParticipantComponent.cpp
#include "SaveFramework/SaveParticipantComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "Engine/GameInstance.h"

APlayerState* USaveParticipantComponent::getSaveOwner_Implementation() const{
    return scope == E_SaveScope::Character ? Cast<APlayerState>(GetOwner()) : nullptr;
}

void USaveParticipantComponent::BeginPlay(){
    Super::BeginPlay();
    ensureMsgf(scope != E_SaveScope::Character || Cast<APlayerState>(GetOwner()),
        TEXT("Character-scope save participant %s must be on a PlayerState."), *GetName());

    if(GetOwner() && GetOwner()->HasAuthority()){
        if(UGameInstance* gameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr){
            if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
                save->registerParticipant(this);
            }
        }
    }
}

void USaveParticipantComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UGameInstance* gameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr){
        if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
            save->unregisterParticipant(this);
        }
    }
    Super::EndPlay(endPlayReason);
}
```

This file will not compile until Step 8 adds `USaveSubsystem`. Write the header now and compile after Step 8.

### Step 6. The two save classes

Doc R13 section 4 names `UAwakenWorldSave` and `UAwakenCharacterSave`. They carry snapshots only. Everything that has to be readable without loading a payload (schema version, build, checksum, worldID, counter, characterID, identity, held bag) lives in the file header you build in Step 7. That header is the "world header" of Doc R13 3.4.

```cpp
// Public/SaveFramework/AwakenSaveGame.h
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "AwakenSaveGame.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenSaveGameBase : public USaveGame{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) TArray<FS_SnapshotRecord> snapshots;

    void setSnapshot(FName key, int32 version, const FInstancedStruct& data);
    const FS_SnapshotRecord* findSnapshot(FName key) const;

    /** Copies every record of Previous that this save did not handle: a framework that is not registered right now, or whose
     *  getSnapshotForSave returned false. A record whose struct type no longer exists cannot be copied (it would be written empty). */
    void carryForward(const UAwakenSaveGameBase* previous, const TSet<FName>& handledKeys);
};

/** One per slot. Owned by the host. Time, buildings, unlocks, bags lying in the world... (Doc R13 3.4). */
UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenWorldSave : public UAwakenSaveGameBase{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) TArray<FS_BagRecord> bags;
};

/** One per player identity, held on the host. Bag, meters, worn gear, position... */
UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenCharacterSave : public UAwakenSaveGameBase{
    GENERATED_BODY()
};
```

```cpp
// Private/SaveFramework/AwakenSaveGame.cpp
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/SaveSubsystem.h"      // LogAwakenSave

void UAwakenSaveGameBase::setSnapshot(FName key, int32 version, const FInstancedStruct& data){
    auto matchesKey = [key](const FS_SnapshotRecord& r){
        return r.saveKey == key;
    };
    FS_SnapshotRecord* existing = snapshots.FindByPredicate(matchesKey);
    FS_SnapshotRecord& rec = existing ? *existing : snapshots.AddDefaulted_GetRef();
    rec.saveKey = key;
    rec.snapshotVersion = FMath::Max(1, version);
    rec.data = data;
}

const FS_SnapshotRecord* UAwakenSaveGameBase::findSnapshot(FName key) const{
    auto matchesKey = [key](const FS_SnapshotRecord& r){
        return r.saveKey == key;
    };
    return snapshots.FindByPredicate(matchesKey);
}

void UAwakenSaveGameBase::carryForward(const UAwakenSaveGameBase* previous, const TSet<FName>& handledKeys){
    if(!previous){
        return;
    }
    for(const FS_SnapshotRecord& old : previous->snapshots){
        if(handledKeys.Contains(old.saveKey) || findSnapshot(old.saveKey)){
            continue;
        }
        if(!old.data.IsValid()){
            UE_LOG(LogAwakenSave, Warning, TEXT("Record '%s' has no struct type any more and cannot be carried forward."), *old.saveKey.ToString());
            continue;
        }
        snapshots.Add(old);
    }
}
```

## Steps 7 to 9: files, subsystem, capture and write

### Step 7. The file layer

This layer knows bytes, folders and checksums, and nothing about gameplay. Two conventions run through it: a function returns a `failReason` tag and an **invalid (empty) tag means success**, the same contract as your `FS_LocalizationResult`; and nothing here touches a `UObject` from a worker thread, so the write job can run off the game thread.

On disk, one slot looks like this:

```text
Saved/SaveGames/Awaken/<Slot>/
  Current/    World.sav  Char_<hex of identity>.sav ...  Manifest.json   <- the committed set
  Backup/     the previous committed set, whole
  Refused/    one set that failed validation, parked, never rotated into Backup
  Staging_7/  a set being written; deleted at next start if it never committed
```

**7a. The file header.** A plain C++ struct, serialized by hand so the layout is exact and readable without the payload (Doc R13 3.11: schema version, build number, write time, checksum; Doc R13 3.10: ids). The layout version is not inside the header: it sits in the file prefix (7b), so even a header this code cannot parse can still be recognised as "newer" instead of "corrupt".

```cpp
// Add to Public/SaveFramework/01Structs/S_SaveFramework.h  (FS_SaveFileHeader)
struct THEAWAKEN_API FS_SaveFileHeader{
    E_SaveScope scope = E_SaveScope::World;
    int32 envelopeVersion = 0;   // read from the envelope prefix (7b) and copied here, so operator<< can branch on it; not stored inside the header
    int32 schemaVersion = 0;
    FString buildVersion;
    FDateTime writtenAtUtc;
    FGuid worldID;   // changes only on Start Again or a handover copy (Doc R13 3.10)
    int32 saveCounter = 0;   // rises by one per committed save; compared only within one worldID
    int32 payloadSize = 0;
    uint32 payloadCrc = 0;

    // Character files
    FGuid characterID;
    FString playerIdentity;
    TArray<FString> linkedIds;
    FGuid heldBagID;   // invalid = no bag (a Character save never says Bagless, Index A85)

    // World file, for the slot list
    int32 dayCount = 0;
    FName seasonTag;
    FName difficultyTag;

    friend THEAWAKEN_API FArchive& operator<<(FArchive& ar, FS_SaveFileHeader& header);
};
```

The struct lives in `S_SaveFramework.h`, but `SaveFileHeader.cpp` still needs a same-named header, because of the first-include rule above. It only forwards to the structs file:

```cpp
// Public/SaveFramework/SaveFileHeader.h
#pragma once
#include "SaveFramework/01Structs/S_SaveFramework.h"
```

```cpp
// Private/SaveFramework/SaveFileHeader.cpp
#include "SaveFramework/SaveFileHeader.h"   // MUST be the first include (Unreal's first-include rule)

FArchive& operator<<(FArchive& ar, FS_SaveFileHeader& header){
    uint8 scopeByte = static_cast<uint8>(header.scope);
    ar << scopeByte;
    header.scope = static_cast<E_SaveScope>(scopeByte);

    ar << header.schemaVersion << header.buildVersion << header.writtenAtUtc << header.worldID << header.saveCounter
       << header.payloadSize << header.payloadCrc << header.characterID << header.playerIdentity << header.linkedIds
       << header.heldBagID << header.dayCount;

    FString season = header.seasonTag.ToString();
    FString difficulty = header.difficultyTag.ToString();
    ar << season << difficulty;
    if(ar.IsLoading()){
        header.seasonTag = FName(*season);
        header.difficultyTag = FName(*difficulty);
    }

    // A later layout change appends its fields here, guarded by the envelope version the reader found:
    // if (header.envelopeVersion >= 2) { ar << header.newField; }
    return ar;
}
```

**7b. The envelope.** A file is `[magic][envelope version][header length][header][payload]`. The reader copies the header bytes into a buffer of its own and parses from that, so it can never run into the payload, and it ignores header bytes it does not know (forward compatible). Header fields are only ever appended, each guarded by the envelope version. `schemaVersion` is a different number: it is the semantic version of the saved data, and it drives migration. The payload is whatever `SaveGameToMemory` produces.

```cpp
// Public/SaveFramework/SaveFileIO.h
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"

class USaveGame;

class THEAWAKEN_API FSaveFileIO{
public:
    static bool serializeSave(USaveGame* save, TArray<uint8>& payload);

    /** Fills schema, build, time, size and CRC in Header, then builds the whole file. */
    static void buildFileBytes(FS_SaveFileHeader& header, const TArray<uint8>& payload, TArray<uint8>& file);

    /** Header only; the payload is not checked. Invalid tag = success. */
    static FGameplayTag parseHeader(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset);

    /** Reads just the first bytes of a file: used by the slot list and the character index. */
    static FGameplayTag readHeaderFromDisk(const FString& path, FS_SaveFileHeader& header);

    /** Header, size, schema and checksum (Doc R13 3.11: a newer schema or a failed checksum is refused). */
    static FGameplayTag validateFile(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset, int32 minSchema);
};
```

```cpp
// Private/SaveFramework/SaveFileIO.cpp
#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/SaveConstants.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace{
    constexpr int32 envelopePrefixBytes = sizeof(uint32) + sizeof(int32) + sizeof(int32);   // magic + envelope version + header length
    constexpr int32 maxHeaderBytes = 64 * 1024;
}

bool FSaveFileIO::serializeSave(USaveGame* save, TArray<uint8>& payload){
    payload.Reset();
    return save && UGameplayStatics::SaveGameToMemory(save, payload);   // game thread only
}

void FSaveFileIO::buildFileBytes(FS_SaveFileHeader& header, const TArray<uint8>& payload, TArray<uint8>& file){
    header.envelopeVersion = AwakenSave::envelopeVersion;
    header.schemaVersion = AwakenSave::schemaVersion;
    header.buildVersion = FApp::GetBuildVersion();
    header.writtenAtUtc = FDateTime::UtcNow();
    header.payloadSize = payload.Num();
    header.payloadCrc = FCrc::MemCrc32(payload.GetData(), payload.Num());

    TArray<uint8> headerBytes;
    FMemoryWriter headerWriter(headerBytes);
    headerWriter << header;

    file.Reset();
    FMemoryWriter writer(file);
    uint32 magic = AwakenSave::fileMagic;
    int32 envelopeVersion = AwakenSave::envelopeVersion;
    int32 headerLen = headerBytes.Num();
    writer << magic << envelopeVersion << headerLen;
    writer.Serialize(headerBytes.GetData(), headerBytes.Num());
    writer.Serialize(const_cast<uint8*>(payload.GetData()), payload.Num());
}

FGameplayTag FSaveFileIO::parseHeader(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset){
    if(file.Num() < envelopePrefixBytes){
        return T_Save_FailReason_CorruptFile;
    }

    FMemoryReader prefix(file);
    uint32 magic = 0; int32 envelopeVersion = 0; int32 headerLen = 0;
    prefix << magic << envelopeVersion << headerLen;
    if(magic != AwakenSave::fileMagic || envelopeVersion < 1 || headerLen <= 0 || headerLen > maxHeaderBytes
        || static_cast<int64>(envelopePrefixBytes) + headerLen > file.Num()){
        return T_Save_FailReason_CorruptFile;
    }
    // written by a newer game
    if(envelopeVersion > AwakenSave::envelopeVersion){
        return T_Save_FailReason_SchemaTooNew;
    }

    // A private copy of the header bytes: parsing can never run into the payload, and unknown trailing bytes are ignored.
    const TArray<uint8> headerBytes(file.GetData() + envelopePrefixBytes, headerLen);
    FMemoryReader headerReader(headerBytes);
    header = FS_SaveFileHeader();
    header.envelopeVersion = envelopeVersion;
    headerReader << header;
    if(headerReader.IsError() || headerReader.IsCriticalError()){
        return T_Save_FailReason_CorruptFile;
    }

    payloadOffset = envelopePrefixBytes + headerLen;
    return FGameplayTag();
}

FGameplayTag FSaveFileIO::readHeaderFromDisk(const FString& path, FS_SaveFileHeader& header){
    TUniquePtr<FArchive> reader(IFileManager::Get().CreateFileReader(*path));
    if(!reader){
        return T_Save_FailReason_FileMissing;
    }

    const int32 toRead = static_cast<int32>(FMath::Min<int64>(reader->TotalSize(), envelopePrefixBytes + maxHeaderBytes));
    TArray<uint8> prefix;
    prefix.SetNumUninitialized(toRead);
    reader->Serialize(prefix.GetData(), toRead);

    int32 offset = 0;
    return parseHeader(prefix, header, offset);
}

FGameplayTag FSaveFileIO::validateFile(const TArray<uint8>& file, FS_SaveFileHeader& header, int32& payloadOffset, int32 minSchema){
    const FGameplayTag parsed = parseHeader(file, header, payloadOffset);
    if(parsed.IsValid()){
        return parsed;
    }

    if(header.schemaVersion > AwakenSave::schemaVersion){
        return T_Save_FailReason_SchemaTooNew;
    }
    if(header.schemaVersion < minSchema){
        return T_Save_FailReason_MigrationMissing;
    }
    if(header.payloadSize < 0 || static_cast<int64>(payloadOffset) + header.payloadSize != file.Num()){
        return T_Save_FailReason_CorruptFile;
    }
    if(FCrc::MemCrc32(file.GetData() + payloadOffset, header.payloadSize) != header.payloadCrc){
        return T_Save_FailReason_ChecksumMismatch;
    }
    return FGameplayTag();
}
```

**7c. The manifest.** A small JSON file written last. It is what makes a set committed: a set whose files do not match it counts as refused (Doc R13 3.11). It uses only strings and ints so `FJsonObjectConverter` round-trips it safely.

```cpp
// Add to Public/SaveFramework/01Structs/S_SaveFramework.h  (FS_SaveManifestEntry, FS_SaveManifest)
USTRUCT()
struct THEAWAKEN_API FS_SaveManifestEntry{
    GENERATED_BODY()
    UPROPERTY() FString fileName;
    UPROPERTY() int32 scope = 0;   // E_SaveScope
    UPROPERTY() int32 size = 0;
    UPROPERTY() int64 payloadCrc = 0;
    UPROPERTY() FString playerIdentity;   // Character files only
};

USTRUCT()
struct THEAWAKEN_API FS_SaveManifest{
    GENERATED_BODY()
    UPROPERTY() int32 schemaVersion = 0;
    UPROPERTY() FString slotName;
    UPROPERTY() FString worldId;
    UPROPERTY() int32 saveCounter = 0;
    UPROPERTY() TArray<FS_SaveManifestEntry> files;   // every file of the set, including carried-over ones
};
```

**7d. Slots, sets, commit, recovery.** The write job is plain bytes, so it can cross to a worker thread.

The two plain structs the store uses go in the same shared structs file (Doc02 20.3):

```cpp
// Add to Public/SaveFramework/01Structs/S_SaveFramework.h  (FS_SaveSlotPaths, FS_SaveWriteJob)
/** Every folder a slot uses. Built ONCE on the game thread (it reads the settings), then handed to the worker as plain strings. */
struct FS_SaveSlotPaths{
    FString root;   // <Saved>/SaveGames/<RootFolder>/<Slot>
    FString current;   // the committed set
    FString backup;   // the set before it
    FString retired;   // Current, only while a commit is in progress
    FString refused;   // one refused set per slot, kept
    FString refusedCharacters;   // single Character files that failed their check
    FString staging;   // Staging_<n>: the set being written
};

/** Everything a save needs on disk, captured as bytes. No UObject inside: safe on a worker thread. */
struct FS_SaveWriteJob{
    struct FS_OutFile{
        FString fileName;
        TArray<uint8> bytes;
        FS_SaveFileHeader header;
    };

    FS_SaveSlotPaths paths;
    int32 counter = 0;
    int32 minSchema = 1;
    bool keepBackup = true;
    FS_SaveManifest manifest;   // written + carried-over files
    TArray<FS_OutFile> filesToWrite;
    TArray<FS_SaveManifestEntry> filesToCarryOver;   // players not rewritten this save: checked, then copied from Current

    // Set by the game thread when the job is built; finishSave applies them only if this job committed.
    TArray<FString> honouredRekeys;   // newIdentity keys whose old file this set leaves out
    TArray<FString> honouredDeletes;   // identities removed by deleteCharacter that this set leaves out
    // Set by the worker.
    TArray<FString> skippedIdentities;   // carried files that failed their check and were set aside
};
```

```cpp
// Public/SaveFramework/SaveSlotStore.h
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
    /** The one rule for a slot name. See the .cpp. */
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
};
```

`makePaths` is the only function here that reads `UAwakenSaveSettings`, so it asserts that it runs on the game thread (`check(IsInGameThread())`) and builds every folder once: `root` is `slotsRootFolder() / FPaths::MakeValidFileName(slotName)`, where `slotsRootFolder()` (a helper in the anonymous namespace, shared with `listSlotNames`) is `FPaths::ProjectSavedDir() / "SaveGames" / settings->saveRootFolder`, and the others append `Current`, `Backup`, `Retired`, `Refused`, `refusedCharacters` or `Staging_<n>`. The write job carries that struct to the worker, so nothing on the worker thread ever calls `GetDefault`. A first version of this guide read the settings inside the worker; the async test run in the test plan exists so that cannot come back. `characterFileName` converts the identity to UTF-8 and returns `"Char_" + BytesToHex(...) + ".sav"`. Now the parts that carry the rules:

```cpp
// Private/SaveFramework/SaveSlotStore.cpp (the rule-carrying functions)
#include "SaveFramework/SaveSlotStore.h"
#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/SaveSubsystem.h"          // LogAwakenSave
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "JsonObjectConverter.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace{
    /** Write, then flush to disk before the handle closes. Verify on 5.8: IFileHandle::Flush(true) is a full flush. */
    bool writeBytesDurably(const FString& path, const uint8* data, int64 num){
        IPlatformFile& platformFile = FPlatformFileManager::Get().GetPlatformFile();
        TUniquePtr<IFileHandle> handle(platformFile.OpenWrite(*path, /*bAppend*/ false, /*bAllowRead*/ false));
        return handle && handle->Write(data, num) && handle->Flush(true);
    }

    /** A lock (antivirus, indexer) fails a read for a moment. Try again before calling it a failure.
     *  At most 3 tries, 50 ms apart: a load on the game thread waits about 0.15 s for one locked file. */
    bool loadWithRetry(const FString& path, TArray<uint8>& bytes){
        for(int32 attempt = 0; attempt < 3; ++attempt){
            if(FFileHelper::LoadFileToArray(bytes, *path)){
                return true;
            }
            // really missing
            if(!IFileManager::Get().FileExists(*path)){
                return false;
            }
            FPlatformProcess::Sleep(0.05f);
        }
        return false;
    }

    /** Folder renames can fail for a moment under a lock on Windows. IFileManager::Move takes (Dest, Src). */
    bool moveDir(const FString& dest, const FString& src){
        for(int32 attempt = 0; attempt < 5; ++attempt){
            if(IFileManager::Get().Move(*dest, *src, true, true, false, /*bDoNotRetryOrError*/ true)){
                return true;
            }
            FPlatformProcess::Sleep(0.05f);
        }
        return false;
    }

    /** One manifest entry against its file. Invalid tag = the file is exactly what the manifest says. */
    FGameplayTag validateEntry(const FString& dir, const FS_SaveManifestEntry& entry, int32 minSchema, FS_SaveFileHeader& header, TArray<uint8>* bytes = nullptr, bool* versionOnly = nullptr){
        const FString path = dir / entry.fileName;
        TArray<uint8> local;
        TArray<uint8>& loadedBytes = bytes ? *bytes : local;
        if(!loadWithRetry(path, loadedBytes)){
            return IFileManager::Get().FileExists(*path) ? T_Save_FailReason_IoError : T_Save_FailReason_FileMissing;
        }

        int32 offset = 0;
        const FGameplayTag reason = FSaveFileIO::validateFile(loadedBytes, header, offset, minSchema);
        if(versionOnly && FSaveSlotStore::isVersionReason(reason)){
            // Written by another version of the game: not damaged. The caller keeps the file as it is, if it has the size the manifest says.
            *versionOnly = true;
            return loadedBytes.Num() == entry.size ? FGameplayTag() : T_Save_FailReason_CorruptFile;
        }
        if(reason.IsValid()){
            return reason;
        }
        if(loadedBytes.Num() != entry.size || static_cast<int64>(header.payloadCrc) != entry.payloadCrc || static_cast<int32>(header.scope) != entry.scope){
            return T_Save_FailReason_ManifestInvalid;   // not the file the manifest describes
        }
        return FGameplayTag();
    }

    /** Staging_<n> folders, newest first. */
    TArray<FString> findStagingDirs(const FS_SaveSlotPaths& p){
        TArray<FString> names;
        IFileManager::Get().FindFiles(names, *(p.root / TEXT("Staging_*")), false, true);
        auto newestFirst = [](const FString& a, const FString& b){
            return FCString::Atoi(*a.RightChop(8)) > FCString::Atoi(*b.RightChop(8));
        };
        names.Sort(newestFirst);   // "Staging_" = 8 characters
        for(FString& name : names){
            name = p.root / name;
        }
        return names;
    }

    /** Last step of a commit: Retired becomes Backup (the old Backup goes first), or is deleted. Current is already in place here,
     *  so a failure only leaves a folder for the next start to settle. */
    void settleRetired(const FS_SaveSlotPaths& p, bool keepBackup){
        IFileManager& fileManager = IFileManager::Get();
        if(!fileManager.DirectoryExists(*p.retired)){
            return;
        }
        if(keepBackup){
            fileManager.DeleteDirectory(*p.backup, false, true);
            if(!moveDir(p.backup, p.retired)){
                UE_LOG(LogAwakenSave, Warning, TEXT("Could not rotate Retired into Backup; it stays for the next start."));
            }
        }else{
            fileManager.DeleteDirectory(*p.retired, false, true);
        }
    }

    /** Current -> Retired, Staging -> Current (THE commit), then settle. Nothing is deleted before the new set is in place. */
    bool commitStage(const FS_SaveSlotPaths& p, bool keepBackup){
        IFileManager& fileManager = IFileManager::Get();
        const bool hadCurrent = fileManager.DirectoryExists(*p.current);

        if(hadCurrent){
            fileManager.DeleteDirectory(*p.retired, false, true);   // leftover of an earlier, interrupted commit
            if(!moveDir(p.retired, p.current)){
                return false;
            }
        }
        if(!moveDir(p.current, p.staging)){
            // roll back
            if(hadCurrent){
                moveDir(p.current, p.retired);
            }
            return false;
        }
        if(hadCurrent){
            settleRetired(p, keepBackup);
        }
        return true;
    }

    /** The folder that holds every slot: <Saved>/SaveGames/<RootFolder>. Reads the settings: game thread only. */
    FString slotsRootFolder(){
        return FPaths::ProjectSavedDir() / TEXT("SaveGames") / UAwakenSaveSettings::get()->saveRootFolder;
    }
}

FS_SaveSlotPaths FSaveSlotStore::makePaths(const FString& slotName, int32 counter){
    check(IsInGameThread());   // it reads the settings
    FS_SaveSlotPaths p;
    p.root = slotsRootFolder() / FPaths::MakeValidFileName(slotName);
    p.current = p.root / TEXT("Current");
    p.backup = p.root / TEXT("Backup");
    p.retired = p.root / TEXT("Retired");
    p.refused = p.root / TEXT("Refused");
    p.refusedCharacters = p.root / TEXT("RefusedCharacters");
    p.staging = p.root / FString::Printf(TEXT("Staging_%d"), counter);
    return p;
}

FGameplayTag FSaveSlotStore::writeManifest(const FString& dir, const FS_SaveManifest& manifest){
    FString json;
    if(!FJsonObjectConverter::UStructToJsonObjectString(manifest, json)){
        return T_Save_FailReason_ManifestInvalid;
    }
    const FTCHARToUTF8 utf8(*json);
    return writeBytesDurably(dir / manifestFileName(), reinterpret_cast<const uint8*>(utf8.Get()), utf8.Length())
        ? FGameplayTag() : T_Save_FailReason_WriteFailed;
}

FGameplayTag FSaveSlotStore::readManifest(const FString& dir, FS_SaveManifest& manifest){
    const FString path = dir / manifestFileName();
    TArray<uint8> bytes;
    if(!loadWithRetry(path, bytes)){
        return IFileManager::Get().FileExists(*path) ? T_Save_FailReason_IoError : T_Save_FailReason_ManifestInvalid;
    }

    FString json;
    FFileHelper::BufferToString(json, bytes.GetData(), bytes.Num());
    return FJsonObjectConverter::JsonObjectStringToUStruct(json, &manifest, 0, 0) ? FGameplayTag() : T_Save_FailReason_ManifestInvalid;
}

FGameplayTag FSaveSlotStore::validateSet(const FString& dir, int32 minSchema, FS_SaveManifest& manifest, TArray<FS_SaveManifestEntry>* badCharacterFiles){
    manifest = FS_SaveManifest();
    if(badCharacterFiles){
        badCharacterFiles->Reset();
    }

    const FGameplayTag manifestReason = readManifest(dir, manifest);
    if(manifestReason.IsValid()){
        return manifestReason;
    }
    if(manifest.files.IsEmpty()){
        return T_Save_FailReason_ManifestInvalid;
    }

    bool hasWorld = false;
    for(const FS_SaveManifestEntry& entry : manifest.files){
        FS_SaveFileHeader header;
        bool versionOnly = false;   // a Character file of another version passes; a World file of another version returns its tag
        const FGameplayTag reason = validateEntry(dir, entry, minSchema, header, nullptr,
            entry.scope == static_cast<int32>(E_SaveScope::World) ? nullptr : &versionOnly);
        const bool world = entry.scope == static_cast<int32>(E_SaveScope::World);

        // never judge a file by a failed read
        if(reason == T_Save_FailReason_IoError){
            return reason;
        }
        if(reason.IsValid()){
            // the World file is the slot: a bad one refuses the set
            if(world || !badCharacterFiles){
                return reason;
            }
            badCharacterFiles->Add(entry);   // a Character file is set aside alone
            continue;
        }
        hasWorld |= world;
    }
    return hasWorld ? FGameplayTag() : T_Save_FailReason_ManifestInvalid;
}

FGameplayTag FSaveSlotStore::recoverSlot(const FS_SaveSlotPaths& p, int32 minSchema, bool keepBackup, FS_SaveManifest& manifest,
                                         TArray<FS_SaveManifestEntry>& bad, bool& usedBackup){
    check(IsInGameThread());
    IFileManager& fileManager = IFileManager::Get();
    usedBackup = false;
    manifest = FS_SaveManifest();
    bad.Reset();

    const TArray<FString> staged = findStagingDirs(p);
    fileManager.DeleteDirectory(*(p.root / TEXT("Restoring")), false, true);   // a leftover fallback copy is never a state, and its name does not match Staging_*

    // 1. Current is whole: it wins. Everything else on disk is the leftover of an interrupted save.
    if(fileManager.DirectoryExists(*p.current)){
        const FGameplayTag reason = validateSet(p.current, minSchema, manifest, &bad);
        if(!reason.IsValid()){
            // never committed (Doc R13 3.11)
            for(const FString& dir : staged){
                fileManager.DeleteDirectory(*dir, false, true);
            }
            settleRetired(p, keepBackup);
            return FGameplayTag();
        }
        // a lock is not corruption, and another version's file is not damage: park nothing, fall back to nothing
        if(reason == T_Save_FailReason_IoError || isVersionReason(reason)){
            return reason;
        }

        // Current was read fine and failed its check: set it aside as a whole. One refused set per slot (Doc R13 3.11).
        fileManager.DeleteDirectory(*p.refused, false, true);
        // nothing is deleted when the move fails
        if(!moveDir(p.refused, p.current)){
            return T_Save_FailReason_SlotUnreadable;
        }
    }

    // 2. Roll forward. A Staging set that validates was fully written and read back before its rename: as good as committed.
    for(const FString& dir : staged){
        const FGameplayTag reason = validateSet(dir, minSchema, manifest, &bad);
        // nothing deleted, nothing promoted
        if(reason == T_Save_FailReason_IoError || isVersionReason(reason)){
            return reason;
        }
        if(!reason.IsValid()){
            if(moveDir(p.current, dir)){
                for(const FString& other : findStagingDirs(p)){
                    fileManager.DeleteDirectory(*other, false, true);
                }
                settleRetired(p, keepBackup);
                return FGameplayTag();
            }
            return T_Save_FailReason_IoError;   // valid but could not be promoted: a lock, not corruption. Nothing is deleted.
        }
    }
    // partial, never committed
    for(const FString& dir : staged){
        fileManager.DeleteDirectory(*dir, false, true);
    }

    // 3. A commit that was cut right after Current was set aside: put it back.
    if(fileManager.DirectoryExists(*p.retired)){
        const FGameplayTag reason = validateSet(p.retired, minSchema, manifest, &bad);
        if(reason == T_Save_FailReason_IoError || isVersionReason(reason)){
            return reason;
        }
        if(!reason.IsValid()){
            if(moveDir(p.current, p.retired)){
                return FGameplayTag();
            }
            return T_Save_FailReason_IoError;   // valid but could not be put back: a lock, not corruption. Nothing is deleted, and the older Backup is not loaded in its place.
        }
    }

    // 4. The backup set AS A WHOLE, through a staging copy so a crash here never leaves a half-written Current.
    if(fileManager.DirectoryExists(*p.backup)){
        const FGameplayTag reason = validateSet(p.backup, minSchema, manifest, &bad);
        if(reason == T_Save_FailReason_IoError || isVersionReason(reason)){
            return reason;
        }
        if(!reason.IsValid()){
            const FString copy = p.root / TEXT("Restoring");
            fileManager.DeleteDirectory(*copy, false, true);
            if(FPlatformFileManager::Get().GetPlatformFile().CopyDirectoryTree(*copy, *p.backup, true)
                && !validateSet(copy, minSchema, manifest, &bad).IsValid()
                && moveDir(p.current, copy)){
                usedBackup = true;   // B16 shows the one-time notice on the loading cover (Doc R13 3.11)
                return FGameplayTag();
            }
            fileManager.DeleteDirectory(*copy, false, true);
        }
    }
    return T_Save_FailReason_SlotUnreadable;   // B06 offers: try again, delete this slot, start a new game
}

FGameplayTag FSaveSlotStore::executeWriteJob(FS_SaveWriteJob& job){
    IFileManager& fileManager = IFileManager::Get();
    const FS_SaveSlotPaths& p = job.paths;
    auto fail = [&](const FGameplayTag& reason){
        fileManager.DeleteDirectory(*p.staging, false, true);   // the previous files stay (Doc R13 3.11)
        return reason;
    };

    fileManager.DeleteDirectory(*p.staging, false, true);
    if(!fileManager.MakeDirectory(*p.staging, true)){
        return fail(T_Save_FailReason_WriteFailed);
    }

    for(const FS_SaveWriteJob::FS_OutFile& file : job.filesToWrite){
        if(!writeBytesDurably(p.staging / file.fileName, file.bytes.GetData(), file.bytes.Num())){
            return fail(T_Save_FailReason_WriteFailed);
        }
    }

    // Carried-over files: each one is checked before it enters the new set. A bad one is set aside alone and left out of the set.
    for(const FS_SaveManifestEntry& entry : job.filesToCarryOver){
        FS_SaveFileHeader header;
        TArray<uint8> bytes;
        bool versionOnly = false;   // another game version wrote it: carried as opaque bytes, never judged
        const FGameplayTag reason = validateEntry(p.current, entry, job.minSchema, header, &bytes, &versionOnly);
        if(reason == T_Save_FailReason_IoError){
            return fail(reason);
        }
        if(reason.IsValid()){
            job.skippedIdentities.Add(entry.playerIdentity);
            auto sameFile = [&entry](const FS_SaveManifestEntry& e){
                return e.fileName == entry.fileName;
            };
            job.manifest.files.RemoveAll(sameFile);
            fileManager.MakeDirectory(*p.refusedCharacters, true);
            fileManager.Copy(*(p.refusedCharacters / entry.fileName), *(p.current / entry.fileName));   // best effort; the original stays in Current and Backup
            continue;
        }
        if(!writeBytesDurably(p.staging / entry.fileName, bytes.GetData(), bytes.Num())){
            return fail(T_Save_FailReason_WriteFailed);
        }
    }

    // LAST
    if(writeManifest(p.staging, job.manifest).IsValid()){
        return fail(T_Save_FailReason_WriteFailed);
    }

    FS_SaveManifest readBack;
    // catches a truncated write
    if(validateSet(p.staging, job.minSchema, readBack).IsValid()){
        return fail(T_Save_FailReason_WriteFailed);
    }

    if(commitStage(p, job.keepBackup)){
        return FGameplayTag();
    }
    // rolled back cleanly
    if(fileManager.DirectoryExists(*p.current)){
        return fail(T_Save_FailReason_WriteFailed);
    }
    return T_Save_FailReason_WriteFailed;   // Current is gone: leave Staging and Retired exactly as they are; recoverSlot rolls forward or back
}

bool FSaveSlotStore::isVersionReason(const FGameplayTag& reason){
    return reason == T_Save_FailReason_SchemaTooNew || reason == T_Save_FailReason_MigrationMissing;
}

bool FSaveSlotStore::slotHasFiles(const FString& slotName){
    const FS_SaveSlotPaths p = makePaths(slotName, 0);
    IFileManager& fileManager = IFileManager::Get();
    return fileManager.DirectoryExists(*p.current) || fileManager.DirectoryExists(*p.backup) || fileManager.DirectoryExists(*p.retired)
        || fileManager.DirectoryExists(*p.refused) || !findStagingDirs(p).IsEmpty();
}

void FSaveSlotStore::listSlotNames(TArray<FString>& slotNames){
    check(IsInGameThread());   // it reads the settings
    slotNames.Reset();
    IFileManager::Get().FindFiles(slotNames, *(slotsRootFolder() / TEXT("*")), /*Files*/ false, /*Directories*/ true);
    slotNames.Sort();
}

void FSaveSlotStore::deleteSlot(const FString& slotName){
    // An empty or altered name would resolve to the root folder of ALL slots. Refuse it: beginNewWorld never lets such a name in.
    if(!isUsableSlotName(slotName)){
        return;
    }
    const FS_SaveSlotPaths p = makePaths(slotName, 0);
    IFileManager::Get().DeleteDirectory(*p.root, false, true);
}

bool FSaveSlotStore::isUsableSlotName(const FString& slotName){
    // "." and ".." survive FPaths::MakeValidFileName (confirmed by the test Awaken.Save.SlotNameSafety on 5.8): they would name the
    // slots folder itself or its parent. A trailing dot or space is dropped by Windows, so "World." and "World" would be the same folder.
    if(slotName.IsEmpty() || slotName == TEXT(".") || slotName == TEXT("..") || slotName.EndsWith(TEXT(".")) || slotName.EndsWith(TEXT(" "))){
        return false;
    }
    // PROPOSED limit: a slot folder plus its files must stay under the Windows path limit.
    if(slotName.Len() > 64){
        return false;
    }
    // Windows reserved device names cannot be folders ("CON", "NUL", "COM1", "con.txt" ...).
    int32 dotIndex = INDEX_NONE;
    slotName.FindChar(TEXT('.'), dotIndex);
    const FString stem = (dotIndex == INDEX_NONE ? slotName : slotName.Left(dotIndex)).TrimEnd().ToUpper();
    static const TCHAR* reservedNames[] = {TEXT("CON"), TEXT("PRN"), TEXT("AUX"), TEXT("NUL"),
        TEXT("COM1"), TEXT("COM2"), TEXT("COM3"), TEXT("COM4"), TEXT("COM5"), TEXT("COM6"), TEXT("COM7"), TEXT("COM8"), TEXT("COM9"),
        TEXT("LPT1"), TEXT("LPT2"), TEXT("LPT3"), TEXT("LPT4"), TEXT("LPT5"), TEXT("LPT6"), TEXT("LPT7"), TEXT("LPT8"), TEXT("LPT9")};
    for(const TCHAR* reserved : reservedNames){
        if(stem == reserved){
            return false;
        }
    }
    // The name in the list must be the name that was typed.
    return FPaths::MakeValidFileName(slotName) == slotName;
}

FString FSaveSlotStore::characterFileName(const FString& playerIdentity){
    const FTCHARToUTF8 utf8(*playerIdentity);
    return TEXT("Char_") + BytesToHex(reinterpret_cast<const uint8*>(utf8.Get()), utf8.Length()) + TEXT(".sav");
}
```

`listSlotNames`, `deleteSlot` and `characterFileName` are the last three functions above. The first two run on the game thread, like `makePaths`. `deleteSlot` refuses an empty or altered name, because that name would resolve to the folder of every slot. A slot name must survive `FPaths::MakeValidFileName` unchanged; `beginNewWorld` refuses one that would not (`Save.FailReason.SlotNameInvalid`), so the name in the list is always the name that was typed.

**The commit, step by step** (`commitStage`, on the worker). Nothing is deleted before the new set is in place:

1. `Current` is renamed to `Retired`.
2. `Staging_<n>` is renamed to `Current`. This is the commit. If it fails, `Retired` is renamed back.
3. `Retired` becomes `Backup` (the old `Backup` is deleted first), or is deleted when `keepBackupSet` is off.

A cut between any two steps leaves something `recoverSlot` can read. The table is the whole decision, and test 4 in the test plan walks every row:

| On disk at the next start | What `recoverSlot` does |
| --- | --- |
| `Current` is valid, with `Staging` or `Retired` leftovers | Keep `Current`. Delete the `Staging` folders. Finish step 3. |
| `Current` is missing and a `Staging` set validates | Promote the newest valid one to `Current` (roll forward). It was read back before its rename, so it is as good as committed. If the rename fails, stop with `IoError` and delete nothing: a lock is not corruption, and the set is still good. |
| `Current` is missing, no `Staging` validates, `Retired` validates | Rename `Retired` back to `Current` (roll back). |
| `Current` was read fine and fails its check | Set it aside as the one `Refused` set (if that move fails nothing is deleted and the result is `SlotUnreadable`), then try the rows below. |
| `Current` exists but cannot be read | Stop with `IoError`. Nothing is parked and nothing falls back: a lock is not corruption. |
| Current fails only on version (SchemaTooNew, MigrationMissing) | Stop and return that tag. Nothing is parked, deleted or replaced by Backup: another game version wrote it, so it is not damaged. B06 tells the player to update the game. |
| A Restoring folder is left over | Delete it first. It is a fallback copy made by an interrupted recovery, never a committed state, and it is never promoted. |
| Only `Backup` validates | Copy it into a staging folder, validate the copy, rename it to `Current`, set `didLastLoadUseBackup`. |
| Something exists and nothing validates | `SlotUnreadable`: try again, delete the slot, or start a new game. |
| No `Current`, `Backup`, `Retired`, `Refused` or `Staging` at all | Never saved: Continue starts the opening state. |

The unit of refusal is different for the two file kinds, and a version problem is not a refusal at all. A bad **World file** or manifest refuses the whole set. A bad **Character file** is judged alone: at load it is listed in `badCharacterFiles` and skipped, and at save time a carried-over file that fails its check is left out of the new set and a copy goes to `refusedCharacters`. That keeps one rotten file of an offline player from making every later save fail. A file that fails only because another game version wrote it (`SchemaTooNew`, `MigrationMissing`) is not damaged, so nothing is parked, deleted or replaced by the backup. For the World file or manifest, `loadSlot` returns that tag and changes nothing; for a Character file, its bytes are kept (the size is checked against the manifest) and carried into every later set, so a player who goes back to an older build or a beta branch never loses a save. (Doc R13 3.11 says a refused file falls back to the backup set as a whole. This is a deliberate exception for Character files, chosen by the project owner, and the designer should confirm it, see open items.)

*Verify on your target platforms:* `IFileManager::Move` renaming a **directory** works on Windows and Linux, which covers D7 (playerController only), and `IFileHandle::Flush(true)` really flushes to disk. UE has no call to flush a directory entry, so a power cut right after the commit rename can still lose the rename; the next start then promotes `Staging` or restores `Retired`, as the table says. Killing the process is not a power cut, so the test plan uses a fault-injection layer around `IPlatformFile` and walks every filesystem operation of a commit, instead of killing the process and hoping.

### Step 8. `USaveSubsystem`: registry, gates, restore marks, feedback

It is a **game instance subsystem** (Doc R13 section 4, Doc B19 3.5), not a local-player subsystem like your Localization one: there is one per machine, it outlives level changes, and only the host or offline machine does the work (Doc00 5.1). Clients still have an instance because the feedback in Step 12 lands there.

The header declares everything B06, B20 and the UI will call. Members marked *Step 9* or *Step 14* are implemented there; to compile after Step 8, create the two Step 12 files first and paste the temporary stubs from Appendix B at the end of `SaveSubsystem.cpp`.

The restore plan joins the shared structs file (Doc02 20.3).

The delegate type is **not** declared in `04Delegates/D_SaveFramework.h`. UHT only reads a header that contains `UCLASS`, `USTRUCT` or similar markup, so a delegate alone in its own header gives `Unable to find 'class', 'delegate', 'enum', or 'struct' with name 'FD_SaveEvent'`, and adding a `.generated.h` include does not help. It is declared in `SaveSubsystem.h`, just above the class (the next block). Keep the delegates file as an empty placeholder if you want the Doc02 20.3 folder layout:

```cpp
// Public/SaveFramework/04Delegates/D_SaveFramework.h
// Intentionally empty. FD_SaveEvent is declared in SaveFramework/SaveSubsystem.h (UHT cannot see a delegate in a header with no UCLASS or USTRUCT).
```

```cpp
// Add to Public/SaveFramework/01Structs/S_SaveFramework.h  (FS_CharacterRestorePlan)
/** What B06 needs to restore one player (Doc B06 P2 and P4). Ids only: no object, nothing applied. */
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CharacterRestorePlan{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category = "Save") E_SaveRestoreSource source = E_SaveRestoreSource::None;
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGuid characterId;   // from the file, or a fresh id for a new character
    UPROPERTY(BlueprintReadOnly, Category = "Save") FString sourceIdentity;   // the identity the source is stored under (differs from the player's when the file is re-keyed)
    UPROPERTY(BlueprintReadOnly, Category = "Save") E_SaveBagOutcome bagOutcome = E_SaveBagOutcome::NoConflict;
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGuid worldBagToRemove;
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGameplayTag noticeTag;   // Save.WorldOlderThanCharacter, or empty
};
```

```cpp
// Public/SaveFramework/SaveSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UObject/StrongObjectPtr.h"
#include "Async/Future.h"
#include "SaveFramework/00Enums/E_SaveFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "SaveFramework/SaveSlotStore.h"
#include "SaveFramework/AwakenSaveGame.h"       // TStrongObjectPtr<UAwakenCharacterSave> needs the complete type
#include "SaveSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSave, Log, All);   // Doc B22 3.9 names the category LogAwakenSave

/** Blueprint mirror of the Gameplay Messages. Raised LOCALLY, and only for the local player (Doc02 19.2).
 *  Declared here, not in 04Delegates: UHT only reads headers that contain UCLASS, USTRUCT or similar, so a header holding just a delegate is not seen. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FD_SaveEvent, FGameplayTag, eventTag, FGameplayTag, failReasonTag);

class APlayerState;
class APlayerController;
class UGameplayMessageSubsystem;

UCLASS()
class THEAWAKEN_API USaveSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "Save") FD_SaveEvent onSaveEvent;

    /** Real-time clock for the 15-minute hold. Tests set this to move time; empty = FPlatformTime::Seconds(). */
    TFunction<double()> realTimeSource;

    // ---- Registration. Server only (a call on a client does nothing). ----
    UFUNCTION(BlueprintCallable, Category = "Save") void registerParticipant(UObject* participant);
    UFUNCTION(BlueprintCallable, Category = "Save") void unregisterParticipant(UObject* participant);
    UFUNCTION(BlueprintCallable, Category = "Save") void registerGateSource(UObject* gateSource);
    UFUNCTION(BlueprintCallable, Category = "Save") void unregisterGateSource(UObject* gateSource);
    UFUNCTION(BlueprintCallable, Category = "Save") void setBagProvider(UObject* provider);

    // ---- Restore marks. B06 calls these (Doc B06 P5; Doc B16 gate Loading.Gate.SaveRestored). Server only. ----
    UFUNCTION(BlueprintCallable, Category = "Save") void markWorldRestored(bool restored);
    UFUNCTION(BlueprintCallable, Category = "Save") void markPlayerRestored(APlayerState* player);
    UFUNCTION(BlueprintCallable, Category = "Save") void clearPlayerRestored(APlayerState* player);
    /** PlayerStates are recreated on level travel, and these marks live longer than a level: B06 calls this on EVERY level change. */
    UFUNCTION(BlueprintCallable, Category = "Save") void clearAllRestoreMarks();

    // ---- Commands. Server only: a client gets NotAuthority or nothing. ----
    /** Doc R13 section 4: the one entry point. A client's hold is a request the Save Point forwards here. */
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult requestSaveSession(APlayerState* requester);   // Step 9
    UFUNCTION(BlueprintCallable, Category = "Save") void cancelPendingRequests();   // Step 9
    /** The four slot changes below refuse with SaveInProgress while a write runs: cancelPendingRequests, then wait for hasPendingSaves() to be false. */
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult loadSlot(const FString& slotName);   // Step 9
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult beginNewWorld(const FString& slotName);   // Step 9: SlotNotEmpty if the slot has files (B06 deletes it first, after its confirmation)
    UFUNCTION(BlueprintCallable, Category = "Save") void unloadSlot();   // Step 9: B06's failLoad calls it
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult deleteSlot(const FString& slotName);   // Step 14
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult startAgain();   // Step 14
    UFUNCTION(BlueprintCallable, Category = "Save") void deleteCharacter(APlayerState* player);   // Step 14
    UFUNCTION(BlueprintCallable, Category = "Save") void storeHeldCharacter(APlayerState* player);   // Step 9, B20 calls on drop
    UFUNCTION(BlueprintCallable, Category = "Save") void discardHeldCharacter(const FString& playerIdentity);   // Step 9

    /** B06 restore primitives: it owns the ORDER, Save owns migrating and applying one snapshot (Step 14). */
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult restoreWorldParticipant(FName saveKey);
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult restoreWorldBags();
    /** READ ONLY: which source this player restores from and what the bag rule says. Changes nothing, safe to call twice. A new character's id is made here, so pass the SAME plan to Begin and Finish. */
    UFUNCTION(BlueprintCallable, Category = "Save") FS_CharacterRestorePlan previewCharacterRestore(APlayerState* player);
    /** COMMAND: puts the characterID on the PlayerState, removes the duplicate world bag, records a re-key. Call before the player's participants restore. It also fixes the source they restore from, so a hold that runs out half way changes nothing. RestoreFailed = the plan is stale (preview again); SchemaTooNew = FileUnsupported. */
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult beginCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan);
    UFUNCTION(BlueprintCallable, Category = "Save") FS_SaveResult restorePlayerParticipant(APlayerState* player, FName saveKey);
    /** succeeded false = the player stays NOT restored: the gate refuses them and their previous file is carried untouched. */
    UFUNCTION(BlueprintCallable, Category = "Save") void finishCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan, bool succeeded);

    /** Local feedback. localController is the controller that shows it: the delegate fires only if it is local (Step 12). */
    void notifyLocalFeedback(FGameplayTag eventTag, APlayerState* player, FGameplayTag failReasonTag, const APlayerController* localController);

    // ---- Queries (never mutate) ----
    /** Invalid tag = allowed. Otherwise the refusal reason (Doc02 §6). Not BlueprintPure: it runs Blueprint gate code, and a pure node would run it once per pin. */
    UFUNCTION(BlueprintCallable, Category = "Save") FGameplayTag evaluateSaveGate(APlayerState* requester) const;
    UFUNCTION(BlueprintPure, Category = "Save") bool hasPendingSaves() const;
    UFUNCTION(BlueprintPure, Category = "Save")
    bool canChangeSlot() const{
        return !hasPendingSaves();
    }
    UFUNCTION(BlueprintPure, Category = "Save") bool slotHasFiles(const FString& slotName) const;
    UFUNCTION(BlueprintPure, Category = "Save")
    FString getActiveSlotName() const{
        return activeSlotName;
    }
    UFUNCTION(BlueprintPure, Category = "Save")
    FGuid getActiveWorldID() const{
        return activeWorldID;
    }
    UFUNCTION(BlueprintPure, Category = "Save")
    int32 getWorldSaveCounter() const{
        return committedCounter;
    }
    UFUNCTION(BlueprintPure, Category = "Save")
    bool didLastLoadUseBackup() const{
        return lastLoadUsedBackup;
    }
    /** Identities whose Character file failed its check at load. B06 and B20 show the host's choice for each (Step 14). */
    UFUNCTION(BlueprintPure, Category = "Save") TArray<FString> getRefusedCharacterIdentities() const;
    UFUNCTION(BlueprintCallable, Category = "Save") void listSlotHeaders(TArray<FS_SaveSlotHeader>& headers) const;   // Step 14

private:
    struct FS_CharacterFileInfo{
        FS_SaveFileHeader header;
        FString fileName;
        int32 fileSize = 0;
    };
    // another game version wrote it: not damaged, carried as opaque bytes
    struct FS_UnsupportedCharacterFile{
        FS_SaveManifestEntry entry;
        FGameplayTag reason;
    };
    // what one player restores from, fixed at beginCharacterRestore (null = a new character)
    struct FS_PinnedRestore{
        TStrongObjectPtr<UAwakenCharacterSave> source;
    };
    struct FS_HeldCharacter{
        FS_SaveFileHeader header;
        TStrongObjectPtr<UAwakenCharacterSave> save;   // keeps the object alive across frames
        double expiresAtRealTime = 0.0;   // real time, not game time (Doc B20 3.8)
        bool keepPreviousFile = false;   // dropped Bagless, Downed or Restrained: restore from it, never write it
    };

    bool isHostOrOffline() const;
    double nowSeconds() const{
        return realTimeSource ? realTimeSource() : FPlatformTime::Seconds();
    }
    UGameplayMessageSubsystem* getMessages() const;
    bool shouldKeepPreviousFile(APlayerState* player) const;
    void resetLoadedState();
    void purgeExpiredHeldStates();
    void deliverToRequester(APlayerState* requester, FGameplayTag eventTag, FGameplayTag failReasonTag);

    // Step 9
    void pumpQueue();
    void startSave();
    FGameplayTag captureSet(FS_SaveWriteJob& job, int32 counter);   // invalid tag = captured
    bool captureCharacterFile(APlayerState* player, int32 counter, FS_SaveFileHeader& header, UAwakenCharacterSave*& save) const;
    bool addFileToJob(FS_SaveWriteJob& job, FS_SaveFileHeader& header, USaveGame* save, const FString& fileName) const;
    void finishSave(FGameplayTag failReason);

    // Step 14
    FS_SaveResult applySnapshot(UObject* participant, const FS_SnapshotRecord& record) const;
    bool resolveCharacterSource(APlayerState* player, FS_CharacterRestorePlan& plan, FS_SaveFileHeader& header, UAwakenCharacterSave*& source) const;   // reads only

    // Participants and rules. Weak: a framework can be destroyed without telling us.
    UPROPERTY() TArray<TWeakObjectPtr<UObject>> participants;
    UPROPERTY() TArray<TWeakObjectPtr<UObject>> gateSources;
    UPROPERTY() TWeakObjectPtr<UObject> bagProvider;

    // Restore marks
    bool worldRestored = false;
    TSet<TWeakObjectPtr<APlayerState>> restoredPlayers;
    TMap<TWeakObjectPtr<APlayerState>, FS_PinnedRestore> pinnedRestores;   // Begin to Finish: a restore never looks its source up again half way

    // The loaded slot
    FString activeSlotName;
    FGuid activeWorldID;
    int32 committedCounter = 0;
    bool lastLoadUsedBackup = false;
    FS_SaveFileHeader loadedWorldHeader;
    UPROPERTY() TObjectPtr<UAwakenWorldSave> loadedWorld;   // the World file as it was last loaded or saved: carry-forward copies from it
    UPROPERTY() TMap<FString, TObjectPtr<UAwakenCharacterSave>> loadedCharacterSaves;   // by the identity the file is stored under (same key as characterIndex): restore reads it, capture carries unclaimed records from it
    TMap<FString, FS_CharacterFileInfo> characterIndex;   // by playerIdentity, headers of the Current set (valid files only)
    TArray<FS_UnsupportedCharacterFile> unsupportedCharacterFiles;   // their players cannot restore (FileUnsupported); the files are carried untouched
    TArray<FS_SaveManifestEntry> refusedCharacterFiles;   // failed their check at load, set aside
    TMap<FString, FString> pendingRekeys;   // newIdentity -> oldIdentity: the old file is dropped once the new one is in a committed set
    TSet<FString> deletedIdentities;   // deleteCharacter only
    TMap<FString, FS_HeldCharacter> heldStates;   // by playerIdentity

    // The save queue
    TArray<TWeakObjectPtr<APlayerState>> pending;
    TArray<TWeakObjectPtr<APlayerState>> inFlightRequesters;
    TSharedPtr<FS_SaveWriteJob, ESPMode::ThreadSafe> inFlightJob;
    UPROPERTY() TObjectPtr<UAwakenWorldSave> inFlightWorldSave;   // what the running write captured; becomes loadedWorld on commit
    UPROPERTY() TMap<FString, TObjectPtr<UAwakenCharacterSave>> inFlightCharacterSaves;
    TFuture<void> inFlightFuture;
    bool writeInFlight = false;
};
```

Now the first half of the `.cpp`: lifetime, registration, restore marks, the gate and the feedback fan-out.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 1: registration, marks, gate, feedback)
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "SaveFramework/03Interfaces/BPI_SaveGateSource.h"
#include "SaveFramework/03Interfaces/BPI_SaveBagProvider.h"
#include "SaveFramework/SaveFeedbackComponent.h"
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/SaveFileIO.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"   // GameplayMessageRouter plugin
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY(LogAwakenSave);

void USaveSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UGameplayMessageSubsystem>();
}

void USaveSubsystem::Deinitialize(){
    // Never cut a write that is mid-commit (Doc R13 3.11: leaving drops waiting requests, never the running write).
    pending.Reset();
    if(inFlightFuture.IsValid()){
        inFlightFuture.Wait();
    }
    Super::Deinitialize();
}

bool USaveSubsystem::isHostOrOffline() const{
    const UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    return world && world->GetNetMode() != NM_Client;   // Doc00 5.1: offline = local authority
}

UGameplayMessageSubsystem* USaveSubsystem::getMessages() const{
    // Not UGameplayMessageSubsystem::Get(this): it needs a world, and finishSave can arrive in the middle of a level travel.
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

// ---- Registration -------------------------------------------------------------------------------------

void USaveSubsystem::registerParticipant(UObject* participant){
    if(!isHostOrOffline() || !participant || !participant->Implements<UBPI_SaveParticipant>()){
        return;
    }

    const FName key = IBPI_SaveParticipant::Execute_getSaveKey(participant);
    if(key.IsNone()){
        UE_LOG(LogAwakenSave, Warning, TEXT("RegisterParticipant: %s has no SaveKey and will not be saved."), *GetNameSafe(participant));
        return;
    }

    // Two participants with the same (scope, key, owner) would silently overwrite each other at capture and both read the record at restore.
    const E_SaveScope scope = IBPI_SaveParticipant::Execute_getSaveScope(participant);
    const APlayerState* owner = IBPI_SaveParticipant::Execute_getSaveOwner(participant);
    auto isStale = [](const TWeakObjectPtr<UObject>& w){
        return !w.IsValid();
    };
    participants.RemoveAll(isStale);
    for(const TWeakObjectPtr<UObject>& weak : participants){
        const UObject* other = weak.Get();
        if(!other || other == participant){
            continue;
        }
        if(IBPI_SaveParticipant::Execute_getSaveKey(other) == key && IBPI_SaveParticipant::Execute_getSaveScope(other) == scope
            && IBPI_SaveParticipant::Execute_getSaveOwner(other) == owner){
            UE_LOG(LogAwakenSave, Error, TEXT("Duplicate save participant: %s and %s both use key '%s'. The second one is NOT registered."),
                *GetNameSafe(other), *GetNameSafe(participant), *key.ToString());
            return;
        }
    }
    participants.AddUnique(TWeakObjectPtr<UObject>(participant));
}

void USaveSubsystem::unregisterParticipant(UObject* participant){
    auto isThisParticipant = [participant](const TWeakObjectPtr<UObject>& w){
        return w.Get() == participant;
    };
    participants.RemoveAll(isThisParticipant);
}

void USaveSubsystem::registerGateSource(UObject* gateSource){
    if(gateSource && gateSource->Implements<UBPI_SaveGateSource>()){
        gateSources.AddUnique(TWeakObjectPtr<UObject>(gateSource));
    }
}

void USaveSubsystem::unregisterGateSource(UObject* gateSource){
    auto isThisSource = [gateSource](const TWeakObjectPtr<UObject>& w){
        return w.Get() == gateSource;
    };
    gateSources.RemoveAll(isThisSource);
}

void USaveSubsystem::setBagProvider(UObject* provider){
    bagProvider = (provider && provider->Implements<UBPI_SaveBagProvider>()) ? provider : nullptr;
}

// ---- Restore marks (server only; B06 resets them on every level change) ---------------------------------

void USaveSubsystem::markWorldRestored(bool restored){
    if(isHostOrOffline()){
        worldRestored = restored;
    }
}
void USaveSubsystem::markPlayerRestored(APlayerState* player){
    if(isHostOrOffline() && player){
        restoredPlayers.Add(TWeakObjectPtr<APlayerState>(player));
    }
}
void USaveSubsystem::clearPlayerRestored(APlayerState* player){
    restoredPlayers.Remove(TWeakObjectPtr<APlayerState>(player));
    pinnedRestores.Remove(TWeakObjectPtr<APlayerState>(player));   // leaving, deleteCharacter and a failed restore all cancel a restore in flight
}
void USaveSubsystem::clearAllRestoreMarks(){
    worldRestored = false;
    restoredPlayers.Reset();
    pinnedRestores.Reset();
}

// ---- The gate (Doc R13 3.2, 3.11) ---------------------------------------------------------------------

FGameplayTag USaveSubsystem::evaluateSaveGate(APlayerState* requester) const{
    if(!isHostOrOffline()){
        return T_Save_FailReason_NotAuthority;
    }
    if(activeSlotName.IsEmpty()){
        return T_Save_FailReason_NoActiveSlot;
    }

    // Saving is refused until the host's restore, and this player's own restore, have finished.
    if(!requester || !worldRestored || !restoredPlayers.Contains(TWeakObjectPtr<APlayerState>(requester))){
        return T_Save_FailReason_RestoreNotFinished;
    }

    // A save is written under the requester's identity, so a player without one cannot save (a gate refusal, not a failed save).
    if(!requester->Implements<UBPI_SavePlayerSubject>() || IBPI_SavePlayerSubject::Execute_getPlayerIdentity(requester).IsEmpty()){
        return T_Save_FailReason_NoIdentity;
    }

    // With no gate source every rule (aware enemy, Bagless, Downed) is off. Say so once instead of failing silently.
    if(gateSources.IsEmpty()){
        static bool logged = false;   // once per run. An ensure would vanish in Shipping.
        if(!logged){
            logged = true;
            UE_LOG(LogAwakenSave, Error, TEXT("EvaluateSaveGate: no IBPI_SaveGateSource is registered, so no save rule is being checked."));
        }
    }

    // The checks run when the request is made, not when the write starts (Doc R13 3.11): a request that waits behind a running save is not asked again.
    for(const TWeakObjectPtr<UObject>& weak : gateSources){
        if(const UObject* source = weak.Get()){
            const FGameplayTag reason = IBPI_SaveGateSource::Execute_getSaveRefusalReason(source, requester);
            // fail fast: the first refusal wins (Doc02 §6)
            if(reason.IsValid()){
                return reason;
            }
        }
    }
    return FGameplayTag();
}

bool USaveSubsystem::shouldKeepPreviousFile(APlayerState* player) const{
    for(const TWeakObjectPtr<UObject>& weak : gateSources){
        if(const UObject* source = weak.Get()){
            if(IBPI_SaveGateSource::Execute_shouldKeepPreviousCharacterFile(source, player)){
                return true;
            }
        }
    }
    return false;
}

// ---- Feedback (Doc R13 5: Save.Completed goes only to the requester) ----------------------------------

void USaveSubsystem::notifyLocalFeedback(FGameplayTag eventTag, APlayerState* player, FGameplayTag failReasonTag, const APlayerController* localController){
    // The delegate is for the local player's UI only. The caller passes the controller: on a client, Player->GetPlayerController()
    // depends on the order in which the PlayerState and the controller replicated.
    if(localController && localController->IsLocalController()){
        onSaveEvent.Broadcast(eventTag, failReasonTag);
    }

    if(UGameplayMessageSubsystem* messages = getMessages()){
        FS_SaveMessage message;
        message.player = player;   // the UI shows a notice only when this is its own player
        message.failReasonTag = failReasonTag;
        messages->BroadcastMessage(eventTag, message);
    }
}

void USaveSubsystem::deliverToRequester(APlayerState* requester, FGameplayTag eventTag, FGameplayTag failReasonTag){
    // the player left; the save still finishes
    if(!requester){
        return;
    }
    const APlayerController* playerController = requester->GetPlayerController();   // on the host this exists for every connected player
    if(!playerController){
        return;
    }

    if(playerController->IsLocalController()){
        notifyLocalFeedback(eventTag, requester, failReasonTag, playerController);   // the host's own UI, and every server-side listener
        return;
    }

    notifyLocalFeedback(eventTag, requester, failReasonTag, nullptr);   // server-side listeners only: the delegate is not for this player
    if(USaveFeedbackComponent* feedback = playerController->FindComponentByClass<USaveFeedbackComponent>()){
        feedback->clientSaveEvent(eventTag, failReasonTag);   // then local on the requesting client
    }else{
        UE_LOG(LogAwakenSave, Warning, TEXT("%s has no USaveFeedbackComponent: this player gets no save feedback."), *GetNameSafe(playerController));
    }
}

bool USaveSubsystem::hasPendingSaves() const{
    return writeInFlight || !pending.IsEmpty();
}
bool USaveSubsystem::slotHasFiles(const FString& slotName) const{
    return FSaveSlotStore::slotHasFiles(slotName);
}

TArray<FString> USaveSubsystem::getRefusedCharacterIdentities() const{
    TArray<FString> identities;
    for(const FS_SaveManifestEntry& entry : refusedCharacterFiles){
        identities.AddUnique(entry.playerIdentity);
    }
    return identities;
}
```

**Compile check.** `USaveFeedbackComponent` is called by `deliverToRequester`, so create both Step 12 files now (they are about 30 lines). The Step 9 and 14 functions are still missing: paste the temporary stubs from Appendix B at the end of `SaveSubsystem.cpp` and you get a green build. Steps 9 and 14 tell you which stubs to delete. Expect a clean build at this point; if Unreal reports `Expected X.h to be first header included` or a `.generated.h` problem, see Appendix A.

**What the registry and the gate promise.** Registration and the restore marks are server only; on a client they do nothing. A second participant with the same scope, key and owner is logged as an error and is not registered, because the last one would silently win at capture. `evaluateSaveGate` is a callable node, not a pure one: it runs Blueprint gate code, and a pure node would run it once per consumer pin. It runs when the request is made, not when the write starts, so a request that waits behind a running save is not asked again. With no gate source registered every rule (aware enemy, Bagless, Downed) is off, so the gate logs one error instead of failing silently (an `ensure` would do nothing in Shipping); a later version may make a set of required gate ids part of the settings. A player without an identity is refused with `NoIdentity` at the gate, not discovered as a failed save later. PlayerStates are recreated on level travel but the marks live in the game instance, so B06 calls `clearAllRestoreMarks` on every level change.

### Step 9. The queue, capture, write and load

The flow of one save, which the code below follows (Doc R13 3.3, 3.11):

1. `requestSaveSession` runs the gate for the requester, then puts the requester in `Pending`. A request belongs to the save system, not to the connection, so it survives the player leaving.
2. `pumpQueue` starts a save only when none is running. `startSave` takes **every** waiting requester into one job, which is the merge rule: requests that wait while a save runs become one follow-up save.
3. `captureSet` builds the World snapshot, every eligible connected player's Character snapshot, and the held states, all in one game-thread step, so the world cannot change mid-save. Players who are excluded or not written keep their previous file by being carried over. A record that no participant claims, or whose participant answered false, is carried forward from the previous file too, so a disabled or newer framework never loses its data.
4. `executeWriteJob` (Step 7) writes the files on a worker thread. The both-or-neither rule is the folder swap. Every path was resolved on the game thread before the job started.
5. `finishSave` runs on the game thread: it advances the counter only on success, updates the file index, forgets a re-keyed or deleted file only if this committed set really left it out, tells each requester, then pumps the queue again.

**Before you paste part 2.** Part 2 starts with three `#include` lines (`SaveConstants.h`, `Misc/Guid.h`, `HAL/PlatformTime.h`). Move them up to the include block at the top of `SaveSubsystem.cpp`, so the file has one include block, and keep `SaveSubsystem.h` as the very first line. Then delete the "Step 9" stubs of Appendix B: `requestSaveSession`, `cancelPendingRequests`, `loadSlot`, `beginNewWorld`, `unloadSlot`, `storeHeldCharacter` and `discardHeldCharacter`.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 2: the save queue)
#include "SaveFramework/SaveConstants.h"
#include "Misc/Guid.h"
#include "HAL/PlatformTime.h"

FS_SaveResult USaveSubsystem::requestSaveSession(APlayerState* requester){
    // The checks run when the request is made, on the server, for the requester only (Doc R13 3.11 and section 5).
    const FGameplayTag refusal = evaluateSaveGate(requester);
    if(refusal.IsValid()){
        deliverToRequester(requester, T_Save_Failed, refusal);
        return FS_SaveResult::fail(refusal);
    }

    pending.AddUnique(TWeakObjectPtr<APlayerState>(requester));
    pumpQueue();
    return FS_SaveResult::ok(committedCounter);   // queued, not yet written: Save.Completed says when it is
}

void USaveSubsystem::cancelPendingRequests(){
    pending.Reset();   // "leave anyway" drops waiting requests, never the write already running (Doc R13 3.11)
}

void USaveSubsystem::pumpQueue(){
    if(!writeInFlight && !pending.IsEmpty()){
        startSave();
    }
}

void USaveSubsystem::startSave(){
    writeInFlight = true;
    inFlightRequesters = MoveTemp(pending);   // the merge: one follow-up save for everyone who waited
    pending.Reset();

    TSharedPtr<FS_SaveWriteJob, ESPMode::ThreadSafe> job = MakeShared<FS_SaveWriteJob, ESPMode::ThreadSafe>();
    inFlightJob = job;

    const FGameplayTag captureFailure = captureSet(*job, committedCounter + 1);   // game thread: reads every UObject and the settings
    if(captureFailure.IsValid()){
        finishSave(captureFailure);   // the real reason, not always WriteFailed
        return;
    }
    for(const TWeakObjectPtr<APlayerState>& requester : inFlightRequesters){
        deliverToRequester(requester.Get(), T_Save_Started, FGameplayTag());
    }

    if(!UAwakenSaveSettings::get()->writeAsync){
        finishSave(FSaveSlotStore::executeWriteJob(*job));   // fast tests only: the write finishes inside the call. Ship and test with writeAsync = true.
        return;
    }

    TWeakObjectPtr<USaveSubsystem> weakThis(this);
    auto finishOnGameThread = [weakThis](FGameplayTag result){
        if(USaveSubsystem* self = weakThis.Get()){
            self->finishSave(result);
        }
    };
    auto writeOnWorker = [job, finishOnGameThread](){
        // Worker thread: the job holds paths and bytes only. No UObject, no settings.
        const FGameplayTag result = FSaveSlotStore::executeWriteJob(*job);
        AsyncTask(ENamedThreads::GameThread, [finishOnGameThread, result](){
            finishOnGameThread(result);
        });
    };
    inFlightFuture = Async(EAsyncExecution::ThreadPool, writeOnWorker);
}

void USaveSubsystem::finishSave(FGameplayTag failReason){
    const TSharedPtr<FS_SaveWriteJob, ESPMode::ThreadSafe> job = inFlightJob;
    const bool ok = !failReason.IsValid() && job.IsValid();
    bool anyFileRefused = false;

    if(ok){
        committedCounter = job->counter;   // advances only when the set committed
        loadedWorld = inFlightWorldSave;   // what was captured is now what is on disk
        for(const FS_SaveWriteJob::FS_OutFile& file : job->filesToWrite){
            if(file.header.scope == E_SaveScope::Character){
                const FString& identity = file.header.playerIdentity;
                characterIndex.Add(identity, FS_CharacterFileInfo{ file.header, file.fileName, file.bytes.Num() });
                if(const TObjectPtr<UAwakenCharacterSave>* captured = inFlightCharacterSaves.Find(identity)){
                    loadedCharacterSaves.Add(identity, *captured);
                }
            }else{
                loadedWorldHeader = file.header;
            }
        }

        // A carried-over file that failed its check on the worker was left out of the set: it is refused now, and only that file.
        for(const FString& skipped : job->skippedIdentities){
            if(const FS_CharacterFileInfo* info = characterIndex.Find(skipped)){
                FS_SaveManifestEntry entry;
                entry.fileName = info->fileName; entry.scope = static_cast<int32>(E_SaveScope::Character);
                entry.size = info->fileSize; entry.payloadCrc = info->header.payloadCrc; entry.playerIdentity = skipped;
                refusedCharacterFiles.Add(entry);
            }
            characterIndex.Remove(skipped);
            loadedCharacterSaves.Remove(skipped);
            anyFileRefused = true;
        }

        // Only what THIS committed set actually left out is forgotten (the lists were fixed at capture time).
        for(const FString& newIdentity : job->honouredRekeys){
            FString oldIdentity;
            if(pendingRekeys.RemoveAndCopyValue(newIdentity, oldIdentity)){
                characterIndex.Remove(oldIdentity);
                loadedCharacterSaves.Remove(oldIdentity);
            }
        }
        for(const FString& deleted : job->honouredDeletes){
            deletedIdentities.Remove(deleted);
            if(!inFlightCharacterSaves.Contains(deleted)){
                characterIndex.Remove(deleted);
                loadedCharacterSaves.Remove(deleted);
            }
        }
        UE_LOG(LogAwakenSave, Log, TEXT("Save committed: slot %s, counter %d, %d file(s) written."),
            *activeSlotName, committedCounter, job->filesToWrite.Num());
    }else{
        UE_LOG(LogAwakenSave, Warning, TEXT("Save failed: %s. The previous files are untouched."), *failReason.ToString());
    }

    TArray<TWeakObjectPtr<APlayerState>> requesters = MoveTemp(inFlightRequesters);
    inFlightRequesters.Reset();
    inFlightJob.Reset();
    inFlightWorldSave = nullptr;
    inFlightCharacterSaves.Reset();
    inFlightFuture = TFuture<void>();
    writeInFlight = false;

    // host-only notice
    if(anyFileRefused){
        notifyLocalFeedback(T_Save_CharacterFileRefused, nullptr, FGameplayTag(), nullptr);
    }
    for(const TWeakObjectPtr<APlayerState>& requester : requesters){
        deliverToRequester(requester.Get(), ok ? T_Save_Completed : T_Save_Failed, ok ? FGameplayTag() : failReason);
    }
    pumpQueue();   // requests that arrived during the write run now, merged into one
}
```

One thing to watch: the worker's own `AsyncTask(GameThread, ...)` is what calls `finishSave`, and `inFlightFuture` only tracks the worker half. That is enough for `Deinitialize`, which only needs the file work to finish before the game exits. While a write runs, loadSlot, beginNewWorld, deleteSlot and startAgain return Save.FailReason.SaveInProgress and unloadSlot does nothing, because recoverSlot would delete the Staging folder the worker is filling. B06's leave-anyway flow calls cancelPendingRequests, then waits for hasPendingSaves() to be false.

Now the capture, which is where Doc R13 3.3 lives.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 3: capture. Game thread only.)

bool USaveSubsystem::addFileToJob(FS_SaveWriteJob& job, FS_SaveFileHeader& header, USaveGame* save, const FString& fileName) const{
    TArray<uint8> payload, fileBytes;
    if(!FSaveFileIO::serializeSave(save, payload)){
        return false;
    }
    FSaveFileIO::buildFileBytes(header, payload, fileBytes);   // fills schema, build, time, size, CRC

    FS_SaveManifestEntry& entry = job.manifest.files.AddDefaulted_GetRef();
    entry.fileName = fileName;
    entry.scope = static_cast<int32>(header.scope);
    entry.size = fileBytes.Num();
    entry.payloadCrc = header.payloadCrc;
    entry.playerIdentity = header.playerIdentity;

    FS_SaveWriteJob::FS_OutFile& writeFile = job.filesToWrite.AddDefaulted_GetRef();
    writeFile.fileName = fileName;
    writeFile.bytes = MoveTemp(fileBytes);
    writeFile.header = header;
    return true;
}

bool USaveSubsystem::captureCharacterFile(APlayerState* player, int32 counter, FS_SaveFileHeader& header, UAwakenCharacterSave*& save) const{
    if(!player || !player->Implements<UBPI_SavePlayerSubject>()){
        return false;
    }

    header = FS_SaveFileHeader();
    header.scope = E_SaveScope::Character;
    header.playerIdentity = IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player);
    // the gate refuses this earlier (NoIdentity)
    if(header.playerIdentity.IsEmpty()){
        return false;
    }
    IBPI_SavePlayerSubject::Execute_getLinkedPlayerIds(player, header.linkedIds);
    header.characterID = IBPI_SavePlayerSubject::Execute_getCharacterId(player);
    if(!header.characterID.IsValid()){
        // beginCharacterRestore puts the id on the PlayerState. Never write a file with an invalid id: bag ownership would fail silently.
        UE_LOG(LogAwakenSave, Warning, TEXT("Capture skipped %s: no CharacterID yet."), *GetNameSafe(player));
        return false;
    }
    header.heldBagID = IBPI_SavePlayerSubject::Execute_getHeldBagId(player);
    header.worldID = activeWorldID;
    header.saveCounter = counter;

    save = NewObject<UAwakenCharacterSave>(GetTransientPackage());
    TSet<FName> handledKeys;
    for(const TWeakObjectPtr<UObject>& weak : participants){
        UObject* p = weak.Get();
        if(!p || IBPI_SaveParticipant::Execute_getSaveScope(p) != E_SaveScope::Character){
            continue;
        }
        if(IBPI_SaveParticipant::Execute_getSaveOwner(p) != player){
            continue;
        }

        FInstancedStruct snapshot;
        if(IBPI_SaveParticipant::Execute_getSnapshotForSave(p, snapshot)){   // true = this participant decided; false = keep the previous record
            const FName key = IBPI_SaveParticipant::Execute_getSaveKey(p);
            handledKeys.Add(key);
            // true + empty = delete on purpose
            if(snapshot.IsValid()){
                save->setSnapshot(key, IBPI_SaveParticipant::Execute_getSnapshotVersion(p), snapshot);
            }
        }
    }

    // Records nobody handled (a framework that is off right now, or a newer one) are carried forward, never dropped.
    // The previous file is found by the player's identity, or by the identity a pending re-key replaces. A file of another
    // worldID (before Start Again) or a deleted character is not a "previous" state: nothing is carried from it.
    const FString& identity = header.playerIdentity;
    const FString* previousKey = &identity;
    if(!characterIndex.Contains(identity)){
        if(const FString* old = pendingRekeys.Find(identity)){
            previousKey = old;
        }
    }
    const FS_CharacterFileInfo* previousInfo = characterIndex.Find(*previousKey);
    const TObjectPtr<UAwakenCharacterSave>* previous = loadedCharacterSaves.Find(*previousKey);
    if(previousInfo && previous && *previous && previousInfo->header.worldID == activeWorldID && !deletedIdentities.Contains(*previousKey)){
        save->carryForward(*previous, handledKeys);
    }
    return true;
}

FGameplayTag USaveSubsystem::captureSet(FS_SaveWriteJob& job, int32 counter){
    UWorld* world = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if(!world){
        return T_Save_FailReason_NoActiveSlot;
    }

    const UAwakenSaveSettings* settings = UAwakenSaveSettings::get();
    purgeExpiredHeldStates();

    // Every path and setting is read HERE, on the game thread. The worker gets plain strings.
    job.paths = FSaveSlotStore::makePaths(activeSlotName, counter);
    job.counter = counter;
    job.minSchema = settings->minSupportedSchemaVersion;
    job.keepBackup = settings->keepBackupSet;
    job.manifest.schemaVersion = AwakenSave::schemaVersion;
    job.manifest.slotName = activeSlotName;
    job.manifest.worldId = activeWorldID.ToString();
    job.manifest.saveCounter = counter;

    inFlightWorldSave = nullptr;
    inFlightCharacterSaves.Reset();

    // ---- 1. The World file ----
    UAwakenWorldSave* worldSave = NewObject<UAwakenWorldSave>(GetTransientPackage());
    TSet<FName> handledWorldKeys;
    FS_SaveSlotHeader display;
    for(const TWeakObjectPtr<UObject>& weak : participants){
        UObject* p = weak.Get();
        if(!p || IBPI_SaveParticipant::Execute_getSaveScope(p) != E_SaveScope::World){
            continue;
        }

        FInstancedStruct snapshot;
        if(IBPI_SaveParticipant::Execute_getSnapshotForSave(p, snapshot)){
            const FName key = IBPI_SaveParticipant::Execute_getSaveKey(p);
            handledWorldKeys.Add(key);
            if(snapshot.IsValid()){
                worldSave->setSnapshot(key, IBPI_SaveParticipant::Execute_getSnapshotVersion(p), snapshot);
            }
        }
        FS_SaveSlotHeader contribution = display;
        if(IBPI_SaveParticipant::Execute_contributeToSlotHeader(p, display, contribution)){
            display = contribution;
        }
    }
    if(UObject* bags = bagProvider.Get()){
        IBPI_SaveBagProvider::Execute_getBagRecordsForSave(bags, worldSave->bags);
    }else if(loadedWorld){
        // no bag system right now: keep the bags that were saved
        worldSave->bags = loadedWorld->bags;
    }
    if(loadedWorld){
        worldSave->carryForward(loadedWorld, handledWorldKeys);
    }

    FS_SaveFileHeader worldHeader;
    worldHeader.scope = E_SaveScope::World;
    worldHeader.worldID = activeWorldID;
    worldHeader.saveCounter = counter;
    worldHeader.dayCount = display.dayCount;
    worldHeader.seasonTag = display.seasonTag.GetTagName();
    worldHeader.difficultyTag = display.difficultyTag.GetTagName();
    if(!addFileToJob(job, worldHeader, worldSave, FSaveSlotStore::worldFileName())){
        return T_Save_FailReason_WriteFailed;
    }
    inFlightWorldSave = worldSave;

    // ---- 2. Every connected player who is eligible (Doc R13 3.3) ----
    TSet<FString> written;
    if(const AGameStateBase* gameState = world->GetGameState()){
        for(APlayerState* player : gameState->PlayerArray){
            // Restore not finished, Bagless, Downed or Restrained: keep the previous file. It is carried over below.
            if(!player || !restoredPlayers.Contains(TWeakObjectPtr<APlayerState>(player)) || shouldKeepPreviousFile(player)){
                continue;
            }

            FS_SaveFileHeader header;
            UAwakenCharacterSave* characterSave = nullptr;
            // logged inside; the previous file is carried
            if(!captureCharacterFile(player, counter, header, characterSave)){
                continue;
            }
            if(!addFileToJob(job, header, characterSave, FSaveSlotStore::characterFileName(header.playerIdentity))){
                return T_Save_FailReason_WriteFailed;
            }
            inFlightCharacterSaves.Add(header.playerIdentity, characterSave);
            written.Add(header.playerIdentity);
        }
    }

    // ---- 3. Players who are away: their held live state is written as their Character file (Doc R13 3.3) ----
    for(TPair<FString, FS_HeldCharacter>& pair : heldStates){
        FS_HeldCharacter& held = pair.Value;
        if(held.keepPreviousFile || written.Contains(pair.Key) || !held.save.IsValid()){
            continue;
        }

        FS_SaveFileHeader header = held.header;   // same set, same counter, same worldID as every other file of this save
        header.worldID = activeWorldID;
        header.saveCounter = counter;
        if(!addFileToJob(job, header, held.save.Get(), FSaveSlotStore::characterFileName(pair.Key))){
            return T_Save_FailReason_WriteFailed;
        }
        inFlightCharacterSaves.Add(pair.Key, held.save.Get());
        written.Add(pair.Key);
    }

    // ---- 4. Everyone else keeps their previous file: copy it into the new set, so the set is whole ----
    for(const TPair<FString, FS_CharacterFileInfo>& pair : characterIndex){
        if(written.Contains(pair.Key) || deletedIdentities.Contains(pair.Key)){
            continue;
        }

        // A re-keyed file is left out ONLY when the file under the new identity is in this same set. If that player is
        // Bagless, Downed, not restored yet or gone, the old file is the only copy of their progress: it stays.
        bool replaced = false;
        for(const TPair<FString, FString>& rekey : pendingRekeys){
            if(rekey.Value == pair.Key && written.Contains(rekey.Key)){
                replaced = true;
                break;
            }
        }
        if(replaced){
            continue;
        }

        FS_SaveManifestEntry entry;
        entry.fileName = pair.Value.fileName;
        entry.scope = static_cast<int32>(E_SaveScope::Character);
        entry.size = pair.Value.fileSize;
        entry.payloadCrc = pair.Value.header.payloadCrc;
        entry.playerIdentity = pair.Key;
        job.filesToCarryOver.Add(entry);
        job.manifest.files.Add(entry);
    }

    // Files written by another version of the game cannot be read here, but they are not damaged: copy them as they are.
    for(const FS_UnsupportedCharacterFile& unsupported : unsupportedCharacterFiles){
        job.filesToCarryOver.Add(unsupported.entry);
        job.manifest.files.Add(unsupported.entry);
    }

    // What this set leaves out, fixed now. finishSave forgets exactly this, and only if the set committed.
    for(const TPair<FString, FString>& rekey : pendingRekeys){
        if(written.Contains(rekey.Key)){
            job.honouredRekeys.Add(rekey.Key);
        }
    }
    job.honouredDeletes = deletedIdentities.Array();
    return FGameplayTag();
}
```

**What capture decides.** (1) Every path and setting is read here, on the game thread, into the job. (2) `getSnapshotForSave` answers three ways: true with a struct writes it, false keeps the record the previous file has for that key, true with an empty struct deletes it on purpose. Keys nobody handled are carried forward by `carryForward`, so a disabled or newer framework never loses its record. (3) A player is written only when restored and not excluded, and a player with no `characterID` is skipped with a log line instead of writing an invalid id. (4) Held states of away players are written under the same counter. (5) Every other Character file is copied from `Current`, except a file whose identity was deleted, or that a pending re-key replaces **and** whose new file is in this same set. A re-keyed player who is Bagless, Downed or gone at the next save keeps the old file. A file written by another game version is copied as opaque bytes (its size is checked against the manifest), so going back to an older build never loses it. (6) The job records exactly which re-keys and deletes this set honoured, and `finishSave` forgets only those, and only after the commit.

The held-state functions are small. `storeHeldCharacter` is called by Doc B20 when a player drops or leaves, **before** their pawn and inventory are torn down. The hook to use is the GameMode's Logout: the PlayerState is still alive there, and a timeout or a hard disconnect also ends in Logout. Agree it with B20 and test it with a dropped connection, not only a menu Quit. A held state is the player's live state, so for the bag rule it counts as newer than the world.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 4: held states)

void USaveSubsystem::storeHeldCharacter(APlayerState* player){
    if(!isHostOrOffline() || !player){
        return;
    }
    pinnedRestores.Remove(TWeakObjectPtr<APlayerState>(player));   // a restore in progress ends with the player

    // A player who dropped before their join restore finished has no held state (Doc R13 3.3).
    if(!restoredPlayers.Contains(TWeakObjectPtr<APlayerState>(player))){
        return;
    }

    FS_HeldCharacter held;
    UAwakenCharacterSave* characterSave = nullptr;
    if(!captureCharacterFile(player, committedCounter, held.header, characterSave)){
        return;
    }

    held.save.Reset(characterSave);
    held.expiresAtRealTime = nowSeconds() + UAwakenSaveSettings::get()->awayHoldSeconds;
    // The same exclusions apply to the state the player was in when they dropped. They still return to this live
    // state inside the hold, but it is never written over their previous file.
    held.keepPreviousFile = shouldKeepPreviousFile(player);
    const FString identity = held.header.playerIdentity;   // copied first: the next line moves Held
    heldStates.Add(identity, MoveTemp(held));
    clearPlayerRestored(player);   // the player is gone: their mark must not outlive their PlayerState
}

void USaveSubsystem::discardHeldCharacter(const FString& playerIdentity){
    heldStates.Remove(playerIdentity);
}

void USaveSubsystem::purgeExpiredHeldStates(){
    const double now = nowSeconds();
    for(auto it = heldStates.CreateIterator(); it; ++it){
        // the known limit of Doc R13 3.3: nothing is written when the hold ends
        if(now >= it->Value.expiresAtRealTime){
            it.RemoveCurrent();
        }
    }
}
```

**Finally loading.** `loadSlot` is atomic. It runs `recoverSlot` (a refused set falls back to the backup as a whole), reads every file into local variables, and only when everything is good does it replace the members. A failure at any point changes nothing: the slot that was loaded before stays loaded, and a half-loaded slot can never pass the `NoActiveSlot` gate. The World file must load. A Character file that fails its check is skipped on its own, a copy goes to `refusedCharacters`, and its identity appears in `getRefusedCharacterIdentities`. A Character file that fails only on its version (a newer game build wrote it) is not damaged: it is not set aside, its player cannot restore from it, and every save carries it untouched. Every good Character file is loaded here and kept in `loadedCharacterSaves`: restore reads from it, and capture carries records from it. A leftover Restoring folder from an interrupted recovery is deleted at this point and never promoted. beginNewWorld refuses a slot that already has files with SlotNotEmpty, so deleting is always an explicit deleteSlot.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 5: load)

void USaveSubsystem::resetLoadedState(){
    loadedWorld = nullptr;
    loadedWorldHeader = FS_SaveFileHeader();
    loadedCharacterSaves.Reset();
    characterIndex.Reset();
    refusedCharacterFiles.Reset();
    pendingRekeys.Reset();
    deletedIdentities.Reset();
    heldStates.Reset();
    unsupportedCharacterFiles.Reset();
    pinnedRestores.Reset();
    restoredPlayers.Reset();
    pending.Reset();
    worldRestored = false;
    lastLoadUsedBackup = false;
    committedCounter = 0;
    activeSlotName.Reset();
    activeWorldID.Invalidate();
}

void USaveSubsystem::unloadSlot(){
    if(!isHostOrOffline()){
        return;
    }
    if(writeInFlight){
        UE_LOG(LogAwakenSave, Warning, TEXT("UnloadSlot ignored: a save is still being written."));
        return;
    }
    resetLoadedState();
}

namespace{
    /** A slot name must survive FPaths::MakeValidFileName unchanged, so the name in the list is the name that was typed. */
    bool isUsableSlotName(const FString& slotName){
        return FSaveSlotStore::isUsableSlotName(slotName);
    }
}

FS_SaveResult USaveSubsystem::beginNewWorld(const FString& slotName){
    if(!isHostOrOffline()){
        return FS_SaveResult::fail(T_Save_FailReason_NotAuthority);
    }
    // the worker may still be writing the old slot
    if(writeInFlight){
        return FS_SaveResult::fail(T_Save_FailReason_SaveInProgress);
    }
    if(!isUsableSlotName(slotName)){
        return FS_SaveResult::fail(T_Save_FailReason_SlotNameInvalid);
    }
    // never a silent overwrite: B06 deletes the slot first, after the confirmation that names it
    if(FSaveSlotStore::slotHasFiles(slotName)){
        return FS_SaveResult::fail(T_Save_FailReason_SlotNotEmpty);
    }

    resetLoadedState();
    activeSlotName = slotName;
    activeWorldID = FGuid::NewGuid();   // a world gets its worldID when it is created (Doc R13 3.10)
    return FS_SaveResult::ok(0);
}

/** Atomic: everything is read into locals first. A failure at any point changes nothing, so the slot that was loaded before stays loaded
 *  and a half-loaded slot can never pass the NoActiveSlot gate. */
FS_SaveResult USaveSubsystem::loadSlot(const FString& slotName){
    if(!isHostOrOffline()){
        return FS_SaveResult::fail(T_Save_FailReason_NotAuthority);
    }
    // recoverSlot would delete the Staging folder the worker is writing
    if(writeInFlight){
        return FS_SaveResult::fail(T_Save_FailReason_SaveInProgress);
    }
    if(!isUsableSlotName(slotName)){
        return FS_SaveResult::fail(T_Save_FailReason_SlotNameInvalid);
    }

    // never saved: Continue starts the opening state
    if(!FSaveSlotStore::slotHasFiles(slotName)){
        return beginNewWorld(slotName);
    }

    const UAwakenSaveSettings* settings = UAwakenSaveSettings::get();
    const FS_SaveSlotPaths paths = FSaveSlotStore::makePaths(slotName, 0);
    FS_SaveManifest manifest;
    TArray<FS_SaveManifestEntry> badFiles;   // Character files that failed their check: set aside one by one, the set still loads
    bool usedBackup = false;
    const FGameplayTag reason = FSaveSlotStore::recoverSlot(paths, settings->minSupportedSchemaVersion, settings->keepBackupSet, manifest, badFiles, usedBackup);
    // B06 offers: try again, delete this slot, start a new game
    if(reason.IsValid()){
        return FS_SaveResult::fail(reason);
    }

    UAwakenWorldSave* newWorld = nullptr;
    FS_SaveFileHeader newWorldHeader;
    TMap<FString, FS_CharacterFileInfo> newIndex;
    TMap<FString, TObjectPtr<UAwakenCharacterSave>> newSaves;
    TArray<FS_UnsupportedCharacterFile> newUnsupported;   // another game version wrote them: carried untouched

    for(const FS_SaveManifestEntry& entry : manifest.files){
        auto isSameFile = [&entry](const FS_SaveManifestEntry& bad){
            return bad.fileName == entry.fileName;
        };
        if(badFiles.ContainsByPredicate(isSameFile)){
            continue;
        }

        TArray<uint8> bytes;
        FS_SaveFileHeader header;
        int32 payloadOffset = 0;
        // it validated a moment ago: a read that fails now is a lock
        if(!FFileHelper::LoadFileToArray(bytes, *(paths.current / entry.fileName))){
            return FS_SaveResult::fail(T_Save_FailReason_IoError);
        }
        const FGameplayTag bad = FSaveFileIO::validateFile(bytes, header, payloadOffset, settings->minSupportedSchemaVersion);
        const TArray<uint8> payload = bad.IsValid() ? TArray<uint8>() : TArray<uint8>(bytes.GetData() + payloadOffset, header.payloadSize);
        USaveGame* loaded = bad.IsValid() ? nullptr : UGameplayStatics::LoadGameFromMemory(payload);

        if(entry.scope == static_cast<int32>(E_SaveScope::World)){
            newWorld = Cast<UAwakenWorldSave>(loaded);
            // the World file is the slot
            if(!newWorld){
                return FS_SaveResult::fail(bad.IsValid() ? bad : T_Save_FailReason_CorruptFile);
            }
            newWorldHeader = header;
        }else if(UAwakenCharacterSave* characterSave = Cast<UAwakenCharacterSave>(loaded)){
            newIndex.Add(header.playerIdentity, FS_CharacterFileInfo{ header, entry.fileName, bytes.Num() });
            newSaves.Add(header.playerIdentity, characterSave);
        }else if(FSaveSlotStore::isVersionReason(bad)){
            // not damaged: never set aside
            newUnsupported.Add(FS_UnsupportedCharacterFile{ entry, bad });
        }else{
            // damaged, or not a Character save: refused alone
            badFiles.Add(entry);
        }
    }
    if(!newWorld){
        return FS_SaveResult::fail(T_Save_FailReason_ManifestInvalid);
    }

    // ---- Everything is good: only now does the loaded state change. ----
    resetLoadedState();
    activeSlotName = slotName;
    lastLoadUsedBackup = usedBackup;
    loadedWorld = newWorld;
    loadedWorldHeader = newWorldHeader;
    activeWorldID = newWorldHeader.worldID;
    committedCounter = newWorldHeader.saveCounter;
    characterIndex = MoveTemp(newIndex);
    loadedCharacterSaves = MoveTemp(newSaves);
    refusedCharacterFiles = badFiles;
    unsupportedCharacterFiles = MoveTemp(newUnsupported);

    // Keep a copy of every refused Character file (best effort). B06 and B20 ask the host what to do for each identity.
    if(!badFiles.IsEmpty()){
        IFileManager& fileManager = IFileManager::Get();
        fileManager.MakeDirectory(*paths.refusedCharacters, true);
        for(const FS_SaveManifestEntry& bad : badFiles){
            fileManager.Copy(*(paths.refusedCharacters / bad.fileName), *(paths.current / bad.fileName));
        }
        UE_LOG(LogAwakenSave, Warning, TEXT("%d Character file(s) failed their check and were set aside. The World file loaded."), badFiles.Num());
        notifyLocalFeedback(T_Save_CharacterFileRefused, nullptr, FGameplayTag(), nullptr);   // host-only notice
    }
    return FS_SaveResult::ok(committedCounter);
}
```

Build now. Nothing is saved yet because no participant exists, but you can call `loadSlot` and `requestSaveSession` from a test and see a World file appear under `Saved/SaveGames/Awaken/<Slot>/Current/`.

## Steps 10 to 12: bag rule, Save Point, co-op feedback

### Step 10. The bag rule as a pure function

Doc R13 3.6 is the rule most likely to be implemented wrong, because three documents describe it. Build it once as a function with no engine dependencies, so it can be unit-tested with plain data. The rule, after the session 8 and 10 amendments:

| Which is newer (same worldID) | World bag | Outcome |
| --- | --- | --- |
| The world file | a bag whose bagID equals the file's heldBagID | WorldBagWins\_PlayerBagless: the bag stays where the world says, the player is Bagless |
| The world file | no such bag (or the file holds no bag) | NoConflict |
| The file (equal counter, or a held state) | a bag whose bagID equals the file's heldBagID | SavedStateWins\_RemoveWorldBag: the file's bag is kept, that one world bag is deleted |
| The file (equal counter, or a held state) | no such bag | NoConflict: other bags this character dropped earlier stay where they are |

"Newer" is a lower counter within the same worldID, never the clock (Doc R13 3.11, S1-F29). Both cases find the bag the same way: the world bag whose bagID equals the heldBagID in the file. A bagID is unique, so the owner is not compared. The third row is the normal return after dying without saving: the world and the file agree, and the world holds a second copy of the bag the file says the player carries. The first row is the one repeatable duplication case ST-01: a downed player's older file still shows a full bag while the newer world file already holds that bag at the death site. Two details that earlier versions got wrong: the duplicate is found by bagID, not by owner alone, because a character owns every bag it ever dropped and only one of them is the copy of the carried bag (matching the first row by owner would leave a player Bagless who later picked up a different bag, although nothing is duplicated); and a held state counts as newer than the world, because its counter is the counter of the moment the player dropped, and the world has been saved many times since.

The decision struct goes in the shared structs file (Doc02 20.3):

```cpp
// Add to Public/SaveFramework/01Structs/S_SaveFramework.h  (FS_SaveBagDecision)
struct FS_SaveBagDecision{
    E_SaveBagOutcome outcome = E_SaveBagOutcome::NoConflict;
    FGuid worldBagToRemove;   // valid only for SavedStateWinsRemoveWorldBag
};
```

```cpp
// Public/SaveFramework/SaveBagReconciler.h
#pragma once
#include "CoreMinimal.h"
#include "SaveFramework/00Enums/E_SaveFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"

class THEAWAKEN_API FSaveBagReconciler{
public:
    /**
     * @param characterId          characterID from the Character file header
     * @param fileHeldBagId        heldBagID from the header: the bag the file says the player holds (invalid = none). A bagID is unique, so the owner is not compared.
     * @param worldBags            bag records of the running world (Doc B02's registry, via IBPI_SaveBagProvider)
     * @param worldNewerThanFile  file counter < world counter, same worldID. A held state is never older than the world: pass false.
     */
    static FS_SaveBagDecision evaluate(const FGuid& characterId, const FGuid& fileHeldBagId,
                                     const TArray<FS_BagRecord>& worldBags, bool worldNewerThanFile);
};
```

```cpp
// Private/SaveFramework/SaveBagReconciler.cpp
#include "SaveFramework/SaveBagReconciler.h"

FS_SaveBagDecision FSaveBagReconciler::evaluate(const FGuid& characterId, const FGuid& fileHeldBagId,
                                              const TArray<FS_BagRecord>& worldBags, bool worldNewerThanFile){
    FS_SaveBagDecision decision;
    // the file holds no bag: nothing can be duplicated
    if(!characterId.IsValid() || !fileHeldBagId.IsValid()){
        return decision;
    }

    // The duplicate is the world bag with the SAME bagID as the bag the file says this character holds. A bagID is unique, so the owner
    // adds nothing, and requiring it could leave a duplicate in the world. A character owns every bag it ever dropped (Doc R13 3.6, 3.10),
    // so matching by owner would strip a player who later picked up a different bag, although nothing is duplicated.
    auto holdsSameBag = [&fileHeldBagId](const FS_BagRecord& bag){
        return bag.bagID == fileHeldBagId;
    };
    const FS_BagRecord* duplicate = worldBags.FindByPredicate(holdsSameBag);
    // NoConflict: other bags this character dropped earlier stay where they are
    if(!duplicate){
        return decision;
    }

    if(worldNewerThanFile){
        decision.outcome = E_SaveBagOutcome::WorldBagWinsPlayerBagless;   // ST-01 exception: the world already holds that bag
        return decision;
    }

    decision.outcome = E_SaveBagOutcome::SavedStateWinsRemoveWorldBag;
    decision.worldBagToRemove = duplicate->bagID;   // no duplicate bag
    return decision;
}
```

Step 14 calls this from previewCharacterRestore, which only reads, and beginCharacterRestore acts on the answer. The test plan has a table-driven test for all four rows, plus a character who dropped two bags and returns with a third.

### Step 11. `ASavePoint`

A Save Point is a player-built piece (Doc R13 3.2, designer-confirmed A50), so the Building framework owns its record and creates this actor as the loaded view of it (Doc02 18.1, Doc B19 3.7). The actor adds one thing: the hold-to-save interaction. It stores no save state. It is also not a respawn checkpoint (Doc B02); keep the two names apart.

The interaction functions below follow the names in Doc B18 3.2 and B11 3.4. Both documents call that shape PROPOSED, so **match the signatures to your real `IBPI_Interactable.h` and `IBPI_InteractableHoldToActivate.h`**. What matters is the logic in the three bodies.

There are two variants. Pick by looking at the two interface headers.

**Variant A: the interface headers are empty skeleton files (compiles today).** `ASavePoint` does not inherit the interfaces yet. It has the same five functions as plain methods, with the same three bodies, so the build is green and the Save logic is in place. The comment in `SavePoint.h` lists the four edits that turn it into Variant B later.

```cpp
// Public/SaveFramework/SavePoint.h (Variant A)
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "SavePoint.generated.h"

class APlayerState;
class USaveSubsystem;

/**
 * A Save Point is a player-built piece (Doc R13 3.2, A50): the Building framework owns its record and creates this actor as the
 * loaded view of it. The actor adds one thing, the hold-to-save interaction. It stores no save state, and it is NOT a respawn checkpoint.
 *
 * WHEN THE INTERACTION FRAMEWORK EXISTS (BPI_Interactable.h and BPI_InteractableHoldToActivate.h are empty files today):
 *   1. #include both interface headers here.
 *   2. class ASavePoint : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate
 *   3. Rename the five functions below to <name>_Implementation, mark them "virtual ... override", and match the signatures.
 *   4. getInteractionTag must return T_Interaction_Save (already declared in T_SaveFramework.h).
 * Nothing else changes: the three bodies hold the logic.
 */
UCLASS(Blueprintable)
class THEAWAKEN_API ASavePoint : public AActor{
    GENERATED_BODY()
public:
    ASavePoint();

    /** Read from the Building record. placementOrder breaks distance ties for the nearest-Save-Point rule of B06
     *  (the earliest-placed wins, Doc R13 3.11 S1-F25). Neither is written by Save. */
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGuid savePointId;
    UPROPERTY(BlueprintReadOnly, Category = "Save") int64 placementOrder = 0;

    // ---- IBPI_Interactable shape (Doc B18 3.2). Hold, Exclusive lock (Doc B18 3.7). ----
    FGameplayTag getInteractionTag() const;
    bool canInteract(AActor* instigator, FGameplayTag& failReason) const;
    // plus GetInteractionKind -> Hold, GetLockPolicy -> Exclusive, GetPrompt -> the R10 keys for "Save"

    // ---- IBPI_InteractableHoldToActivate shape (Doc B11 3.4) ----
    float getHoldDuration() const;
    bool canActivate(AActor* instigator, FGameplayTag& failReason) const;
    void onActivationComplete(AActor* instigator);

private:
    USaveSubsystem* getSave() const;
    static APlayerState* resolvePlayerState(const AActor* instigator);
    bool evaluateGate(AActor* instigator, FGameplayTag& failReason) const;
};
```

```cpp
// Private/SaveFramework/SavePoint.cpp (Variant A)
#include "SaveFramework/SavePoint.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

ASavePoint::ASavePoint(){
    bReplicates = true;
}

USaveSubsystem* ASavePoint::getSave() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
}

APlayerState* ASavePoint::resolvePlayerState(const AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    return pawn ? pawn->GetPlayerState() : nullptr;
}

FGameplayTag ASavePoint::getInteractionTag() const{
    return T_Interaction_Save;
}

float ASavePoint::getHoldDuration() const{
    return UAwakenSaveSettings::get()->saveHoldSeconds;
}

bool ASavePoint::evaluateGate(AActor* instigator, FGameplayTag& failReason) const{
    // Clients show the prompt and let the server decide: the aware-hostile query exists only on the server (Doc B12 3.22).
    if(!HasAuthority()){
        return true;
    }

    USaveSubsystem* save = getSave();
    if(!save){
        failReason = T_Save_FailReason_NoActiveSlot;
        return false;
    }

    failReason = save->evaluateSaveGate(resolvePlayerState(instigator));
    return !failReason.IsValid();
}

bool ASavePoint::canInteract(AActor* instigator, FGameplayTag& failReason) const{
    return evaluateGate(instigator, failReason);
}

// Checked when the hold starts and AGAIN at completion, so an enemy becoming aware mid-hold still refuses (Doc B18 3.6).
bool ASavePoint::canActivate(AActor* instigator, FGameplayTag& failReason) const{
    return evaluateGate(instigator, failReason);
}

void ASavePoint::onActivationComplete(AActor* instigator){
    // only the server completes a hold (Doc B18 3.6)
    if(!HasAuthority()){
        return;
    }
    if(USaveSubsystem* save = getSave()){
        // The result and every later event reach the player through USaveFeedbackComponent (Step 12).
        save->requestSaveSession(resolvePlayerState(instigator));
    }
}
```

**Variant B: the interface headers exist.** This is the original version of this step. Replace Variant A with it, matching the signatures to your headers.

```cpp
// Public/SaveFramework/SavePoint.h (Variant B)
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
// #include your IBPI_Interactable.h and IBPI_InteractableHoldToActivate.h here
#include "SavePoint.generated.h"

UCLASS(Blueprintable)
class THEAWAKEN_API ASavePoint : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()
public:
    ASavePoint();

    /** Read from the Building record. placementOrder breaks distance ties for B06's nearest-Save-Point rule
     *  (the earliest-placed wins, Doc R13 3.11 S1-F25). Neither is written by Save. */
    UPROPERTY(BlueprintReadOnly, Category = "Save") FGuid savePointId;
    UPROPERTY(BlueprintReadOnly, Category = "Save") int64 placementOrder = 0;

    // IBPI_Interactable (Doc B18 3.2). Hold, Exclusive lock (Doc B18 3.7).
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    // plus GetInteractionKind -> Hold, GetLockPolicy -> Exclusive, GetPrompt -> the R10 keys for "Save"

    // IBPI_InteractableHoldToActivate (Doc B11 3.4)
    virtual float getHoldDuration_Implementation() const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

private:
    class USaveSubsystem* getSave() const;
    static class APlayerState* resolvePlayerState(const AActor* instigator);
    bool evaluateGate(AActor* instigator, FGameplayTag& failReason) const;
};
```

```cpp
// Private/SaveFramework/SavePoint.cpp (Variant B)
#include "SaveFramework/SavePoint.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

ASavePoint::ASavePoint(){
    bReplicates = true;
}

USaveSubsystem* ASavePoint::getSave() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
}

APlayerState* ASavePoint::resolvePlayerState(const AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    return pawn ? pawn->GetPlayerState() : nullptr;
}

FGameplayTag ASavePoint::getInteractionTag_Implementation() const{
    return T_Interaction_Save;
}

float ASavePoint::getHoldDuration_Implementation() const{
    return UAwakenSaveSettings::get()->saveHoldSeconds;
}

bool ASavePoint::evaluateGate(AActor* instigator, FGameplayTag& failReason) const{
    // Clients show the prompt and let the server decide: the aware-hostile query exists only on the server (Doc B12 3.22).
    if(!HasAuthority()){
        return true;
    }

    USaveSubsystem* save = getSave();
    if(!save){
        failReason = T_Save_FailReason_NoActiveSlot;
        return false;
    }

    failReason = save->evaluateSaveGate(resolvePlayerState(instigator));
    return !failReason.IsValid();
}

bool ASavePoint::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return evaluateGate(instigator, failReason);
}

// Checked when the hold starts and AGAIN at completion, so an enemy becoming aware mid-hold still refuses (Doc B18 3.6).
bool ASavePoint::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return evaluateGate(instigator, failReason);
}

void ASavePoint::onActivationComplete_Implementation(AActor* instigator){
    // only the server completes a hold (Doc B18 3.6)
    if(!HasAuthority()){
        return;
    }
    if(USaveSubsystem* save = getSave()){
        // The result and every later event reach the player through USaveFeedbackComponent (Step 12).
        save->requestSaveSession(resolvePlayerState(instigator));
    }
}
```

Who cancels the hold: Doc B18 3.6 already says a Save hold is cancelled if the requester becomes Downed, Restrained or Bagless, leaves, an aware enemy appears, or the Save Point is destroyed. That is the Interaction framework's job, not Save's. Once `requestSaveSession` has captured, the save always completes, even if the player is then hit. One rule for the owner of B18: the server RPC that ends in onActivationComplete must take the instigator from the sending connection's pawn, never from a parameter, or a client could save as another player. Test it by sending someone else's pawn.

### Step 12. Telling the requester how it went

A client's hold is a request that travels through Interaction's own RPC (Doc B18 3.5), so Save needs no RPC to receive it. It does need one to answer: `Save.Completed` and `Save.Failed` go only to the requesting player, and the other players whose files were written get no message (Doc R13 5, Index A98). A component on the `PlayerController` carries that reply.

```cpp
// Public/SaveFramework/SaveFeedbackComponent.h
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SaveFeedbackComponent.generated.h"

/** Add to your PlayerController. Server -> owning client; raises the Save.* events locally there (Doc02 19.2). */
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USaveFeedbackComponent : public UActorComponent{
    GENERATED_BODY()
public:
    USaveFeedbackComponent();

    UFUNCTION(Client, Reliable)
    void clientSaveEvent(FGameplayTag eventTag, FGameplayTag failReasonTag);
};
```

```cpp
// Private/SaveFramework/SaveFeedbackComponent.cpp
#include "SaveFramework/SaveFeedbackComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

USaveFeedbackComponent::USaveFeedbackComponent(){
    SetIsReplicatedByDefault(true);   // a component must replicate to receive an RPC
}

void USaveFeedbackComponent::clientSaveEvent_Implementation(FGameplayTag eventTag, FGameplayTag failReasonTag){
    // The controller is the component's own owner: it does not depend on the PlayerState having replicated yet.
    const APlayerController* playerController = Cast<APlayerController>(GetOwner());
    UGameInstance* gameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    if(USaveSubsystem* save = gameInstance ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr){
        save->notifyLocalFeedback(eventTag, playerController ? playerController->GetPlayerState<APlayerState>() : nullptr, failReasonTag, playerController);
    }
}
```

In your PlayerController constructor: `saveFeedback = CreateDefaultSubobject<USaveFeedbackComponent>(TEXT("SaveFeedback"));` (or add the component in the Blueprint subclass).

**Setup in the editor.** Open your PlayerController Blueprint, click **+ Add** in the Components panel, search `Save Feedback`, choose **Save Feedback Component**, then Compile and Save. To find the Blueprint your game uses: Project Settings, Maps & Modes, open the Default GameMode, and look at **Player Controller Class**. If that is the plain engine `PlayerController`, create a Blueprint PlayerController (Content Browser, Blueprint Class, PlayerController) and set it there first. Step 8 calls this class, so create both Step 12 files before the first compile.

The UI side is Blueprint-only. A widget can either bind `onSaveEvent` on the subsystem (the simple route, like your `OnLanguageChanged`), or use Lyra's *Listen for Gameplay Messages* node on `Save.Started`, `Save.Completed` and `Save.Failed` with payload `FS_SaveMessage`, and show the notice only when `message.player` equals its own player state. The words come from Doc R10 keys (a refusal tag maps to a text key through `DT_ReasonText`), never from Save. A controller without a USaveFeedbackComponent gets no feedback and the server logs a warning, so check that the component is on your PlayerController class.

## Steps 13 to 15: frameworks, Game Flow, Blueprint

### Step 13. Writing a participant

This is what every other framework does once, and it is the only part of Save they touch. The component goes on the **GameState** for World scope and on the **PlayerState** for Character scope (Doc B19 3.1, 3.2).

The checklist for any snapshot struct (Doc02 §9, Doc00 §9):

- Every field is `UPROPERTY(SaveGame)`. Ids and tags, never actor pointers (Doc02 19.3, 19.8).
- Do not store derived values (integrity score, meter tier): recompute on load.
- Do not snapshot transient state: carry, an open crafting session, Downed or Restrained, aim and charge, loose items.
- Timestamps: the **World** file keeps absolute game times; a **Character** file stores *time left* and rebuilds the absolute time from the current game clock on restore (Doc R13 3.4, XQ-S3-03).
- `getSnapshotForSave` is a Query and must not mutate. `restoreFromSnapshot` is a Command and must not trigger a save. Return false from getSnapshotForSave when you have nothing new to say: the previous record is kept. Return true with an empty struct only to delete the record on purpose.
- An id that no longer exists is skipped with one log line and the load continues. It never crashes (Doc R13 3.11, ST-13).
- Never rename a `saveKey`. Bump `snapshotVersion` when the struct layout changes and add a migration step. Never rename or move a snapshot struct, UAwakenWorldSave or UAwakenCharacterSave either: the struct path is stored inside the file, so a rename breaks old saves even when the saveKey did not change. If a rename cannot be avoided, add a CoreRedirects entry and keep a golden save file from every released build in the repo, so a test can prove old files still load.

**A World participant** (Time, Doc R12). The fields here are illustrative; Doc R12 owns the real list. `UTimeSubsystem` and its functions stand in for your own API.

```cpp
// In the Time framework (Doc R12)
#pragma once
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "TimeSaveParticipant.generated.h"

USTRUCT(BlueprintType)
struct FS_TimeSaveRecord{
    GENERATED_BODY()
    UPROPERTY(SaveGame) int64 gameTimeSeconds = 0;   // Doc02 19.4: one 64-bit game clock; day and hour are derived
    UPROPERTY(SaveGame) int32 seasonStartOffset = 0;   // Doc R13 4: kept apart from DaysPassed
};

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class UTimeSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UTimeSaveParticipant(){
        saveKey = TEXT("Time");
        scope = E_SaveScope::World;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

```cpp
bool UTimeSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const UTimeSubsystem* time = GetWorld()->GetSubsystem<UTimeSubsystem>();
    if(!time){
        return false;
    }

    FS_TimeSaveRecord rec;
    rec.gameTimeSeconds   = time->getGameTimeSeconds();
    rec.seasonStartOffset = time->getSeasonStartOffset();
    snapshot = FInstancedStruct::Make(rec);
    return true;
}

bool UTimeSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_TimeSaveRecord* rec = snapshot.GetPtr<FS_TimeSaveRecord>();
    UTimeSubsystem* time = GetWorld()->GetSubsystem<UTimeSubsystem>();
    if(!rec || !time){
        return false;
    }

    time->restoreClock(rec->gameTimeSeconds, rec->seasonStartOffset);   // first simulation step: every later timer reads this clock
    return true;
}
```

**A Character participant** (survival, Doc B03), showing the time-left rule. It sits on the PlayerState, so `scope = Character` and the owner is that player.

```cpp
USTRUCT(BlueprintType)
struct FS_IllnessSave{
    GENERATED_BODY()
    UPROPERTY(SaveGame) FGameplayTag sourceTag;
    UPROPERTY(SaveGame) float timeLeftSeconds = 0.f;   // time LEFT, not a finish time: a Character file has no clock of its own
};

USTRUCT(BlueprintType)
struct FS_SurvivalSaveRecord{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TArray<float> meterValues;
    UPROPERTY(SaveGame) float blood = 0.f;
    UPROPERTY(SaveGame) TArray<FS_IllnessSave> illnesses;   // short timed effects are not saved (Doc R13 3.4)
};

// Capture:  rec.illnesses.Add({ source.tag, FMath::Max(0.f, source.finishGameTime - now) });
// Restore:  source.finishGameTime = nowFromClock + illness.timeLeftSeconds;   // the clock is restored before this runs (Doc B06 3.6)
```

**Migrating.** Version 2 of `FS_SurvivalSaveRecord` adds a field. The participant bumps `snapshotVersion` to 2 and answers one step. Save chains the steps from the file's version up to the current one, and a missing step refuses the set rather than guessing (Doc R13 3.11). The example uses GetPtr, not Get: Get asserts when the struct is missing or was renamed, and that must refuse the restore, not crash the game.

```cpp
bool USurvivalSaveParticipant::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    if(fromVersion == 1){
        const FS_SurvivalSaveRecord* old = oldSnapshot.GetPtr<FS_SurvivalSaveRecord>();   // GetPtr, not Get: a missing or renamed struct returns null instead of asserting
        // false = the restore is refused, never a crash
        if(!old){
            return false;
        }
        FS_SurvivalSaveRecord rec = *old;   // the v1 layout is a subset of v2
        rec.newField = defaultForOldFiles;
        newSnapshot = FInstancedStruct::Make(rec);
        return true;
    }
    return false;
}
```

**A rule provider** (Doc B12). The aware-hostile query becomes the Save Point gate with no link from Save to B12. B02 does the same for Bagless, Downed and Restrained, and returns `true` from `shouldKeepPreviousCharacterFile` for those three.

```cpp
// UAwarenessRegistry : UWorldSubsystem, public IBPI_SaveGateSource
virtual FGameplayTag getSaveRefusalReason_Implementation(APlayerState* requester) const override{
    return isPlayerDetected(requester) ? T_Interaction_FailReason_EnemyAware : FGameplayTag();   // Doc B18 tag, not defined here
}
virtual bool shouldKeepPreviousCharacterFile_Implementation(APlayerState*) const override{
    return false;
}

// register once, when the world is ready:
GetGameInstance()->GetSubsystem<USaveSubsystem>()->registerGateSource(this);
```

**Participant in Blueprint.** Create a Blueprint component deriving from `SaveParticipantComponent`, set Save Key and Scope in Class Defaults, and override *Get Snapshot For Save* and *Restore From Snapshot*. Use **Make Instanced Struct** and **Get Instanced Struct Value** with a **C++** snapshot struct: Blueprint-defined structs give you no explicit `SaveGame` flag you can review in code (check how your engine version treats one before relying on it), so keep the snapshot types in C++ and the glue in Blueprint, the same split as your Localization example. A subsystem that is not a component implements `IBPI_SaveParticipant` directly and calls `registerParticipant(this)` in `OnWorldBeginPlay`.

### Step 14. What Game Flow (B06) calls

Doc B06 owns the **order** of restore and Doc R13 owns the **mechanics** of one step. So Save exposes primitives and B06 drives them from a data list. Everything below finishes the subsystem declared in Step 8.

**The restore protocol for one player.** B06 calls four things, in this order. (1) `previewCharacterRestore` reads only and returns the plan: the source (held state, file, refused file, unsupported file or none), the `characterID`, the bag outcome and the join notice. It is safe to call twice, but a new character's id is made there, so B06 keeps one plan and passes that same plan to the next two calls. A held state is looked at first and must still be inside the hold; a file of another worldID counts as no file. (2) If the source is `FileRefused`, B06 asks the host: start a new character for that player (go on with step 3, the bad file stays in `refusedCharacters`), or leave the player out (call nothing, they stay unrestored and cannot save). Restoring that file from the backup set is not built. If the source is `FileUnsupported`, a newer game version wrote the file: it is not damaged, so it is neither restored nor replaced. B06 shows the host a notice and leaves the player out, and `beginCharacterRestore` refuses the plan with `SchemaTooNew`. (3) `beginCharacterRestore` is the command: it checks the plan against the current state, pins the source the player restores from, puts the `characterID` on the PlayerState through `setCharacterId`, removes the duplicate world bag, and remembers a re-key. If the plan is stale (the hold ran out between Preview and Begin) it returns `RestoreFailed` before it changes anything, and B06 previews again. (4) B06 restores the participants with `restorePlayerParticipant`, which reads only the pinned source, so a hold that expires or is purged half way changes nothing. Then B06 calls `finishCharacterRestore(player, plan, succeeded)`. On false, or on true without a successful Begin, the player stays not restored: the gate refuses them, capture skips them and their previous file is carried untouched, so a failed restore never reaches disk. A record whose participant is not registered yet returns `ParticipantNotRegistered` instead of Ok, because that participant would register late and the next save would write its defaults over the real data.

**Before you paste part 6.** Its first line is `#include "SaveFramework/SaveBagReconciler.h"`: move it up to the include block at the top of `SaveSubsystem.cpp`. Then delete the "Step 14" stubs of Appendix B, which leaves no stub in the file.

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 6: restore primitives)
#include "SaveFramework/SaveBagReconciler.h"

/** Migrate one snapshot up to the participant's current version, then apply it (Doc R13 3.11). */
FS_SaveResult USaveSubsystem::applySnapshot(UObject* participant, const FS_SnapshotRecord& record) const{
    // the struct was renamed or removed since this file was written
    if(!record.data.IsValid()){
        return FS_SaveResult::fail(T_Save_FailReason_SnapshotTypeMissing);
    }

    const int32 current = FMath::Max(1, IBPI_SaveParticipant::Execute_getSnapshotVersion(participant));
    int32 version = FMath::Max(1, record.snapshotVersion);
    if(version > current){
        return FS_SaveResult::fail(T_Save_FailReason_SchemaTooNew);
    }

    FInstancedStruct work = record.data;
    while(version < current){
        FInstancedStruct next;
        if(!IBPI_SaveParticipant::Execute_migrateSnapshotStep(participant, version, work, next) || !next.IsValid()){
            return FS_SaveResult::fail(T_Save_FailReason_MigrationMissing);   // a missing or failed step refuses the restore
        }
        work = MoveTemp(next);
        ++version;
    }
    return IBPI_SaveParticipant::Execute_restoreFromSnapshot(participant, work, record.snapshotVersion)
        ? FS_SaveResult::ok() : FS_SaveResult::fail(T_Save_FailReason_RestoreFailed);
}

FS_SaveResult USaveSubsystem::restoreWorldParticipant(FName saveKey){
    // a new world: the level's default state stands (Doc B06 3.4 step 6)
    if(!loadedWorld){
        return FS_SaveResult::ok();
    }

    const FS_SnapshotRecord* record = loadedWorld->findSnapshot(saveKey);
    if(!record){
        UE_LOG(LogAwakenSave, Verbose, TEXT("No snapshot for '%s' in this file (a newer framework, or nothing to save)."), *saveKey.ToString());
        return FS_SaveResult::ok();
    }

    bool found = false;
    for(const TWeakObjectPtr<UObject>& weak : participants){
        UObject* p = weak.Get();
        if(!p || IBPI_SaveParticipant::Execute_getSaveScope(p) != E_SaveScope::World){
            continue;
        }
        if(IBPI_SaveParticipant::Execute_getSaveKey(p) != saveKey){
            continue;
        }

        found = true;
        const FS_SaveResult result = applySnapshot(p, *record);
        if(!result.success){
            return result;
        }
    }
    if(!found){
        // A record exists but nobody is registered for it yet. Returning Ok here would let the participant register late and the
        // next save write its default state over the real one. B06 must restore after every framework has registered.
        UE_LOG(LogAwakenSave, Error, TEXT("Snapshot '%s' exists but no World participant is registered for it."), *saveKey.ToString());
        return FS_SaveResult::fail(T_Save_FailReason_ParticipantNotRegistered);
    }
    return FS_SaveResult::ok();
}

FS_SaveResult USaveSubsystem::restoreWorldBags(){   // Doc B06 World step 11
    if(!loadedWorld || loadedWorld->bags.IsEmpty()){
        return FS_SaveResult::ok();
    }

    UObject* bags = bagProvider.Get();
    // bags exist in the file and nobody can take them
    if(!bags){
        return FS_SaveResult::fail(T_Save_FailReason_ParticipantNotRegistered);
    }
    IBPI_SaveBagProvider::Execute_restoreBagRecords(bags, loadedWorld->bags);
    return FS_SaveResult::ok();
}

/** Where this player restores from: the live state held for them, else their Character file, else (host's choice) a refused file.
 *  Reads only: nothing is applied, nothing is remembered, so it gives the same answer every time until the state changes. */
bool USaveSubsystem::resolveCharacterSource(APlayerState* player, FS_CharacterRestorePlan& plan, FS_SaveFileHeader& header, UAwakenCharacterSave*& source) const{
    plan = FS_CharacterRestorePlan();
    header = FS_SaveFileHeader();
    source = nullptr;
    if(!player || !player->Implements<UBPI_SavePlayerSubject>()){
        return false;
    }

    TArray<FString> ids;
    ids.Add(IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player));
    TArray<FString> linked;
    IBPI_SavePlayerSubject::Execute_getLinkedPlayerIds(player, linked);
    for(const FString& id : linked){
        ids.AddUnique(id);
    }
    auto isBlank = [](const FString& id){
        return id.IsEmpty();
    };
    ids.RemoveAll(isBlank);

    // 1. The live state held for a player who returns inside the hold (Doc B06 P2, Doc B20 3.8).
    const double now = nowSeconds();
    for(const FString& id : ids){
        const FS_HeldCharacter* held = heldStates.Find(id);
        if(held && held->save.IsValid() && now < held->expiresAtRealTime && held->header.worldID == activeWorldID){   // another worldID counts as no file (ST-04)
            source = held->save.Get(); header = held->header;
            plan.source = E_SaveRestoreSource::HeldState; plan.sourceIdentity = id; plan.characterId = held->header.characterID;
            return true;
        }
    }

    // 2. The Character file, loaded and checked when the slot loaded. The lookup matches ANY linked id; the file is re-keyed
    //    by the next save that includes this player (Doc R13 3.10, S1-F04). A deleted character has no file any more.
    for(const FString& id : ids){
        if(deletedIdentities.Contains(id)){
            continue;
        }
        const FS_CharacterFileInfo* info = characterIndex.Find(id);
        const TObjectPtr<UAwakenCharacterSave>* saved = loadedCharacterSaves.Find(id);
        if(!info || !saved || !*saved || info->header.worldID != activeWorldID){
            continue;
        }

        source = *saved; header = info->header;
        plan.source = E_SaveRestoreSource::File; plan.sourceIdentity = id; plan.characterId = info->header.characterID;
        return true;
    }

    // 3. A Character file written by another game version. It is not damaged, so it is neither restored nor replaced:
    //    this player cannot restore (FileUnsupported) and capture carries the file untouched.
    for(const FString& id : ids){
        auto isUnsupported = [&id](const FS_UnsupportedCharacterFile& u){
            return u.entry.playerIdentity == id;
        };
        if(unsupportedCharacterFiles.ContainsByPredicate(isUnsupported)){
            plan.source = E_SaveRestoreSource::FileUnsupported; plan.sourceIdentity = id;
            return false;
        }
    }

    // 4. A file exists for this player but failed its check at load. Nothing is restored from it: the host chooses (Step 14).
    for(const FString& id : ids){
        auto isRefused = [&id](const FS_SaveManifestEntry& e){
            return e.playerIdentity == id;
        };
        if(refusedCharacterFiles.ContainsByPredicate(isRefused)){
            plan.source = E_SaveRestoreSource::FileRefused; plan.sourceIdentity = id;
            return false;
        }
    }
    return false;
}

/** Doc B06 P2 and P4: choose the source, run the bag rule. READ ONLY: safe to call twice. A new character's id is made here,
 *  so B06 passes the SAME plan to Begin and Finish. */
FS_CharacterRestorePlan USaveSubsystem::previewCharacterRestore(APlayerState* player){
    FS_CharacterRestorePlan plan;
    if(!isHostOrOffline() || !player || !player->Implements<UBPI_SavePlayerSubject>()){
        return plan;
    }

    FS_SaveFileHeader header;
    UAwakenCharacterSave* source = nullptr;
    if(!resolveCharacterSource(player, plan, header, source)){
        plan.characterId = FGuid::NewGuid();   // a new character, a refused file (the host chooses) or an unsupported one; nothing is applied until beginCharacterRestore
        return plan;   // B20 grants the starting kit once (Doc R13 3.8)
    }

    // P4: the bag rule. A "newer" world has a higher counter within the same worldID (Doc R13 3.11).
    // A held state is the live state of that player: it is newer than the world, so the world is never "newer" than it.
    const bool worldNewer = plan.source == E_SaveRestoreSource::File && header.saveCounter < committedCounter;
    TArray<FS_BagRecord> worldBags;
    if(UObject* bags = bagProvider.Get()){
        IBPI_SaveBagProvider::Execute_getBagRecordsForSave(bags, worldBags);
    }
    const FS_SaveBagDecision decision = FSaveBagReconciler::evaluate(header.characterID, header.heldBagID, worldBags, worldNewer);
    plan.bagOutcome = decision.outcome;
    plan.worldBagToRemove = decision.worldBagToRemove;

    // The character is AHEAD of the world: accepted, one notice at join (Doc R13 3.11, Index A92).
    if(plan.source == E_SaveRestoreSource::File && header.saveCounter > committedCounter){
        plan.noticeTag = T_Save_WorldOlderThanCharacter;
    }
    return plan;
}

/** COMMAND. Call once per player, before their participants restore. */
FS_SaveResult USaveSubsystem::beginCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan){
    if(!isHostOrOffline()){
        return FS_SaveResult::fail(T_Save_FailReason_NotAuthority);
    }
    if(!player || !player->Implements<UBPI_SavePlayerSubject>()){
        return FS_SaveResult::fail(T_Save_FailReason_NoIdentity);
    }

    const FString identity = IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player);
    if(identity.IsEmpty()){
        return FS_SaveResult::fail(T_Save_FailReason_NoIdentity);
    }

    // 0. Check the plan and fix the source BEFORE anything changes. A file from another game version is never restored or replaced.
    if(plan.source == E_SaveRestoreSource::FileUnsupported){
        return FS_SaveResult::fail(T_Save_FailReason_SchemaTooNew);
    }

    FS_CharacterRestorePlan resolved;
    FS_SaveFileHeader resolvedHeader;
    UAwakenCharacterSave* source = nullptr;
    const bool hasSource = resolveCharacterSource(player, resolved, resolvedHeader, source);
    const bool planHasSource = plan.source == E_SaveRestoreSource::HeldState || plan.source == E_SaveRestoreSource::File;
    if(planHasSource != hasSource || (hasSource && resolved.source != plan.source)){
        // The hold ran out, or another player's save purged it, between Preview and Begin. B06 previews again.
        return FS_SaveResult::fail(T_Save_FailReason_RestoreFailed);
    }

    // The restore reads from this object until Finish, so it cannot be purged or replaced half way. A new character pins nothing.
    // players who left
    for(auto it = pinnedRestores.CreateIterator(); it; ++it){
        if(!it.Key().IsValid()){
            it.RemoveCurrent();
        }
    }
    FS_PinnedRestore pinned;
    if(planHasSource){
        pinned.source.Reset(source);
    }
    pinnedRestores.Add(TWeakObjectPtr<APlayerState>(player), MoveTemp(pinned));

    // 1. The characterID goes onto the PlayerState: the saved one, or a fresh one. Bag ownership and every later file depend on it.
    IBPI_SavePlayerSubject::Execute_setCharacterId(player, plan.characterId.IsValid() ? plan.characterId : FGuid::NewGuid());

    // 2. The bag rule's answer: the file's bag wins, so the duplicate lying in the world goes.
    //    WorldBagWinsPlayerBagless needs nothing here: B06 skips the Inventory snapshot and the player stays Bagless.
    if(plan.bagOutcome == E_SaveBagOutcome::SavedStateWinsRemoveWorldBag && plan.worldBagToRemove.IsValid()){
        if(UObject* bags = bagProvider.Get()){
            IBPI_SaveBagProvider::Execute_removeBagRecord(bags, plan.worldBagToRemove);
        }else{
            UE_LOG(LogAwakenSave, Error, TEXT("Bag rule: no IBPI_SaveBagProvider, the duplicate world bag %s stays."), *plan.worldBagToRemove.ToString());
        }
    }

    // 3. A file found under another linked id is replaced by one under this identity. That is only REMEMBERED here:
    //    the old file is left out of a set only when the new one is in the same set (captureSet step 4).
    if(plan.source != E_SaveRestoreSource::None && plan.sourceIdentity != identity && characterIndex.Contains(plan.sourceIdentity)){
        pendingRekeys.Add(identity, plan.sourceIdentity);
    }

    // 4. The host chose "new character" for a refused file: the choice is made. The bad file stays in refusedCharacters.
    if(plan.source == E_SaveRestoreSource::FileRefused){
        auto isPlanSource = [&plan](const FS_SaveManifestEntry& e){
            return e.playerIdentity == plan.sourceIdentity;
        };
        refusedCharacterFiles.RemoveAll(isPlanSource);
    }
    return FS_SaveResult::ok();
}

FS_SaveResult USaveSubsystem::restorePlayerParticipant(APlayerState* player, FName saveKey){
    // The source was fixed at beginCharacterRestore. Looking it up again here could find nothing (the hold ran out half way),
    // read as "a new character", and the half-restored player would be saved over their file.
    const FS_PinnedRestore* pinned = pinnedRestores.Find(TWeakObjectPtr<APlayerState>(player));
    // Begin was refused or never called
    if(!pinned){
        return FS_SaveResult::fail(T_Save_FailReason_RestoreFailed);
    }
    UAwakenCharacterSave* source = pinned->source.Get();
    // a new character: nothing to restore
    if(!source){
        return FS_SaveResult::ok();
    }

    const FS_SnapshotRecord* record = source->findSnapshot(saveKey);
    if(!record){
        return FS_SaveResult::ok();
    }

    bool found = false;
    for(const TWeakObjectPtr<UObject>& weak : participants){
        UObject* p = weak.Get();
        if(!p || IBPI_SaveParticipant::Execute_getSaveScope(p) != E_SaveScope::Character){
            continue;
        }
        if(IBPI_SaveParticipant::Execute_getSaveKey(p) != saveKey || IBPI_SaveParticipant::Execute_getSaveOwner(p) != player){
            continue;
        }

        found = true;
        const FS_SaveResult result = applySnapshot(p, *record);
        if(!result.success){
            return result;
        }
    }
    if(!found){
        UE_LOG(LogAwakenSave, Error, TEXT("Snapshot '%s' exists for %s but no participant is registered for it yet."), *saveKey.ToString(), *GetNameSafe(player));
        return FS_SaveResult::fail(T_Save_FailReason_ParticipantNotRegistered);
    }
    return FS_SaveResult::ok();
}

void USaveSubsystem::finishCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan, bool succeeded){
    if(!isHostOrOffline() || !player){
        return;
    }

    // Begin pinned this player's source. No pin = Begin was refused or never called, so nothing was restored: never mark them restored.
    const bool pinned = pinnedRestores.Remove(TWeakObjectPtr<APlayerState>(player)) > 0;
    if(succeeded && !pinned){
        UE_LOG(LogAwakenSave, Error, TEXT("Finish(true) for %s without a successful Begin. They stay NOT restored."), *GetNameSafe(player));
        clearPlayerRestored(player);
        return;
    }

    if(!succeeded){
        // A half-restored character must never be saved over their file: they stay NOT restored, the gate refuses them,
        // captureSet skips them, and their previous file is carried untouched (Doc R13 3.11: a load failure never overwrites a save).
        UE_LOG(LogAwakenSave, Error, TEXT("Restore failed for %s. Their file is left untouched and they cannot save."), *GetNameSafe(player));
        clearPlayerRestored(player);
        return;
    }

    // the live pawn replaces the held state
    if(plan.source == E_SaveRestoreSource::HeldState){
        discardHeldCharacter(plan.sourceIdentity);
    }
    markPlayerRestored(player);   // from now on a save may include this player (Doc B06 P5)
    // once, local to that player
    if(plan.noticeTag.IsValid()){
        deliverToRequester(player, plan.noticeTag, FGameplayTag());
    }
}
```

Deleting, fresh characters, Start Again, and the slot list:

```cpp
// Private/SaveFramework/SaveSubsystem.cpp (part 7)

FS_SaveResult USaveSubsystem::deleteSlot(const FString& slotName){
    if(!isHostOrOffline()){
        return FS_SaveResult::fail(T_Save_FailReason_NotAuthority);
    }
    if(writeInFlight){
        return FS_SaveResult::fail(T_Save_FailReason_SaveInProgress);
    }
    if(!isUsableSlotName(slotName)){
        return FS_SaveResult::fail(T_Save_FailReason_SlotNameInvalid);
    }

    // B06 calls this only after the confirmation that names the slot (Doc B06 3.1). Nothing is ever deleted automatically.
    FSaveSlotStore::deleteSlot(slotName);
    if(slotName == activeSlotName){
        resetLoadedState();
    }
    return FS_SaveResult::ok();
}

/** Fresh character: acts on the RUNNING game. The files on disk change at the next save (Doc R13 3.8, PROPOSED reading).
 *  B06 then runs the restore again for this player: previewCharacterRestore finds no file, so they get a new characterID. */
void USaveSubsystem::deleteCharacter(APlayerState* player){
    if(!isHostOrOffline() || !player || !player->Implements<UBPI_SavePlayerSubject>()){
        return;
    }

    const FGuid oldCharacterId = IBPI_SavePlayerSubject::Execute_getCharacterId(player);
    const FString identity = IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player);
    TArray<FString> linked;
    IBPI_SavePlayerSubject::Execute_getLinkedPlayerIds(player, linked);
    linked.AddUnique(identity);

    // lost for good
    if(UObject* bags = bagProvider.Get()){
        IBPI_SaveBagProvider::Execute_removeBagsOwnedBy(bags, oldCharacterId);
    }

    for(const FString& id : linked){
        heldStates.Remove(id);
        // the old file is not carried into the next set
        if(characterIndex.Contains(id)){
            deletedIdentities.Add(id);
        }
    }
    pendingRekeys.Remove(identity);
    clearPlayerRestored(player);   // not saved again until the fresh restore has run
}

/** Start Again by the host: a new worldID makes every older Character file and held state count as "no file". Writes no save. */
FS_SaveResult USaveSubsystem::startAgain(){
    if(!isHostOrOffline()){
        return FS_SaveResult::fail(T_Save_FailReason_NotAuthority);
    }
    // finishSave would write the old counter into the new world
    if(writeInFlight){
        return FS_SaveResult::fail(T_Save_FailReason_SaveInProgress);
    }
    if(activeSlotName.IsEmpty()){
        return FS_SaveResult::fail(T_Save_FailReason_NoActiveSlot);
    }

    activeWorldID = FGuid::NewGuid();
    committedCounter = 0;
    loadedWorld = nullptr;
    heldStates.Reset();
    pendingRekeys.Reset();
    deletedIdentities.Reset();
    characterIndex.Reset();   // the old world's Character files are not carried into the new world's sets
    loadedCharacterSaves.Reset();
    refusedCharacterFiles.Reset();
    unsupportedCharacterFiles.Reset();
    clearAllRestoreMarks();   // B06 restores the new world from scratch
    return FS_SaveResult::ok(0);
}

void USaveSubsystem::listSlotHeaders(TArray<FS_SaveSlotHeader>& headers) const{
    headers.Reset();
    TArray<FString> names;
    FSaveSlotStore::listSlotNames(names);

    for(const FString& name : names){
        FS_SaveSlotHeader slot;
        slot.slotName = name;

        const FS_SaveSlotPaths paths = FSaveSlotStore::makePaths(name, 0);
        FS_SaveFileHeader header;
        const FString worldFile = FSaveSlotStore::worldFileName();
        FGameplayTag reason = FSaveFileIO::readHeaderFromDisk(paths.current / worldFile, header);
        // Backup's header stands in for a damaged Current only. A Current that a newer game wrote is not damaged: loadSlot will not fall back to Backup for it.
        if(reason.IsValid() && !FSaveSlotStore::isVersionReason(reason) && !FSaveFileIO::readHeaderFromDisk(paths.backup / worldFile, header).IsValid()){
            reason = FGameplayTag();
        }
        if(!reason.IsValid()){
            slot.hasFiles = true;
            slot.savedAtUtc = header.writtenAtUtc;
            slot.schemaVersion = header.schemaVersion;
            slot.dayCount = header.dayCount;
            slot.seasonTag = FGameplayTag::RequestGameplayTag(header.seasonTag, false);
            slot.difficultyTag = FGameplayTag::RequestGameplayTag(header.difficultyTag, false);
        }else if(FSaveSlotStore::slotHasFiles(name)){
            // Files exist but no header could be read: a newer game's envelope, or damage. That is NOT "never saved", and the UI
            // must not offer a new game over it. The reason says which one to show.
            slot.hasFiles = true;
            slot.unreadableReason = reason;
        }
        headers.Add(slot);   // hasFiles false => the UI shows "New, not saved" (R10 key UI.SlotList.NeverSaved)
    }
}
```

`deleteCharacter` acts on the running game: the old file is only left out of the next committed set, and the player is marked not restored until B06 runs the restore again and `previewCharacterRestore` finds no file. Deleting in the middle of a restore drops its pin, so the remaining `restorePlayerParticipant` calls fail and `finishCharacterRestore(true)` does not mark the player restored. `startAgain` changes the worldID and drops the old world's Character files from memory, so the next set holds only the new world; the previous set stays on disk as `Backup` until the save after that. `deleteSlot`, `startAgain`, `loadSlot` and `beginNewWorld` all refuse while a write runs.

A slot whose files cannot be read is not a slot that was never saved. `listSlotHeaders` reports `hasFiles = true` with an `unreadableReason` (for example `SchemaTooNew`: a newer game wrote it) so B17 can say so and must not offer a new game over it. A `Current` written by a newer game does not make it fall back to the header of `Backup`.

A slot that was created but never saved has no folder at all, so `listSlotNames` will not return it. B06 owns the list of slots the player created, and adds a header with `hasFiles = false` for any name `listSlotHeaders` did not return.

**How B06 drives it.** The restore order is B06's data (Doc B06 3.6), not code. Keep it as an array of save keys in B06's settings, so adding a framework to the order is a data edit (Doc00 2.3). The keys below are suggestions that match the order of Doc B06 3.6; each framework's participant must use the same key.

| B06 step | Save key | Owner |
| --- | --- | --- |
| 2 | `Difficulty` | B13 |
| 2b | `Session` (password hash, ban list) | B20 |
| 3 | `Time` | R12 |
| 4 | `Weather` | B14 |
| 5 | `Spawn`, `Zones` | R14, B12 |
| 6 | `Buildings` | B01 |
| 7 | `Processing` | B10 |
| 8 | `Containers`, `Transport` | R01, B09 |
| 9 | `Trees` | B08 |
| 10 | `Npcs` | R16, B12, R14 |
| 11 | bags: `restoreWorldBags()`, no key | B02, R01 |
| 12 | `Progression`, `Dialogue` | R06, R11 |
| P5 | `Opening`, `Survival`, `Stats`, `Inventory`, `Equipment`, `Effects` | R17, B03, R08, R01, R05, B03 and R04 |

```cpp
// In Game Flow (B06): World restore, then per player. Reset the marks on EVERY level change (PlayerStates are recreated on travel).
void UGameFlowSubsystem::restoreWorld(){
    USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
    save->clearAllRestoreMarks();
    for(const FName key : settings->worldRestoreOrder){   // data, in the order of Doc B06 3.6
        const FS_SaveResult r = save->restoreWorldParticipant(key);
        if(!r.success){
            failLoad(r.failReasonTag);
            return;
        }
    }
    const FS_SaveResult bags = save->restoreWorldBags();   // step 11, between the keys above and Progression
    if(!bags.success){
        failLoad(bags.failReasonTag);
        return;
    }
    save->markWorldRestored(true);   // Loading.Gate.SaveRestored
}

void UGameFlowSubsystem::failLoad(FGameplayTag reason){
    GetGameInstance()->GetSubsystem<USaveSubsystem>()->unloadSlot();   // a failed load leaves no half-loaded slot behind
    // B16 shows the reason. No file was written, so none was overwritten.
}

void AAwakenGameMode::restorePlayer(APlayerState* playerState){
    USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
    const FS_CharacterRestorePlan plan = save->previewCharacterRestore(playerState);   // P2: held state, then file, then new character. Reads only.
    if(plan.source == E_SaveRestoreSource::FileRefused){
        askHostAboutRefusedFile(playerState, plan);   // B06 and B20 UI: "Start a new character" -> startRestore(playerState, Plan), or "Leave this player out" -> nothing is called
        return;
    }
    startRestore(playerState, plan);
}

void AAwakenGameMode::startRestore(APlayerState* playerState, const FS_CharacterRestorePlan& plan){
    USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>();
    FS_SaveResult r = save->beginCharacterRestore(playerState, plan);   // puts the characterID on the PlayerState, runs the bag rule's answer (P4)
    // P3: spawn the pawn at the saved position. The safe-position check is B06's (Doc R13 3.11).

    for(const FName key : settings->playerRestoreOrder){   // P5
        if(!r.success){
            break;
        }
        if(key == TEXT("Inventory") && plan.bagOutcome == E_SaveBagOutcome::WorldBagWinsPlayerBagless){
            continue;
        }
        r = save->restorePlayerParticipant(playerState, key);
    }
    save->finishCharacterRestore(playerState, plan, r.success);   // false = stays not restored, nothing of theirs is ever overwritten
    if(!r.success){
        showRestoreFailed(playerState, r.failReasonTag);
    }
}
```

What this guide leaves to the other frameworks, on purpose: the **safe-restore position check** (B06 owns it, Doc R13 3.11), the **host handover copy** (B20 3.10: run the same capture into a new slot name, with a new worldID stamped on every file), the **Start Again** UI (B17), and the dev commands (`Awaken.Save.WriteNow` calls `requestSaveSession` with the host's PlayerState, Doc B22 3.4).

### Step 15. Blueprint exposure

The split is the one in your Localization subsystem: rules, snapshots, files and the queue stay in C++, and the last mile is Blueprint. Most of the exposure is already done by the macros in Steps 5 to 12. This step lists what Blueprint sees, closes three gaps, and walks through the two Blueprint classes you will really make: a participant and a notice widget.

**What Blueprint sees**

| Piece | In Blueprint | Notes |
| --- | --- | --- |
| `USaveSubsystem` | The generated **Get Save Subsystem** node. Commands are callable nodes. Queries on the subsystem such as `hasPendingSaves` are pure nodes. The interface queries are not pure: UHT does not allow `BlueprintPure` on an interface function. | Step 8 header |
| `onSaveEvent` | **Bind Event to On Save Event** | Fires for the local player only (gap 3) |
| `FS_SaveResult`, `FS_CharacterRestorePlan`, `FS_SaveSlotHeader` | Break nodes, read only | Check `success`; show `failReasonTag` through R10 |
| `IBPI_SaveParticipant`, `IBPI_SaveGateSource`, `IBPI_SavePlayerSubject`, `IBPI_SaveBagProvider` | Class Settings, Interfaces, Add, then implement the events | They are `BlueprintNativeEvent`, so C++ and Blueprint classes mix freely |
| `USaveParticipantComponent` | Make a Blueprint subclass, add it to the GameState or PlayerState | Set Save Key, Scope, Snapshot Version in Class Defaults |
| `ASavePoint` | Blueprint subclass for mesh, effects and hold duration | The gate and the request stay in C++ |

**Gap 1: registration and restore calls were C++ only.** The five registration functions and the six restore primitives of Step 14 had no `UFUNCTION`. They take `UObject*`, `FName` and two `BlueprintType` structs, so they can be exposed as they are. This guide has already added `UFUNCTION(BlueprintCallable, Category = "Save")` to those eleven lines in the Step 8 header. That lets a Blueprint gate source call **Register Gate Source** from Begin Play, and lets Game Flow be written as a Blueprint graph if you prefer (the C++ in Step 14 is then a reference for the order).

**Gap 2: safe defaults on the component.** A Blueprint subclass that overrides only some events must never reach an undefined native function. Give the base component do-nothing defaults:

```cpp
// SaveParticipantComponent.h, public section
// write nothing
virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override{
    return false;
}
virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override{
    return true;
}
// no step: the set is refused
virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override{
    return false;
}
virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override{
    return false;
}
```

C++ participants such as `UTimeSaveParticipant` in Step 13 keep overriding them exactly as before.

**Gap 3: the delegate and the right player.** `onSaveEvent` has no player parameter, and on the host `deliverToRequester` calls `notifyLocalFeedback` for a remote requester too, so the host's widget would show a client's "Saved" notice. The Step 8 code has been changed so the delegate fires only when the controller the caller passes in is local on this machine. The Gameplay Message still fires everywhere, with `message.player` for listeners that need to filter (tests, logs, a host-side overview).

**Gap 4: what Blueprint does differently.** A native event that returns a value or has an out parameter is overridden as a function, not as an event, and a function marked `const` cannot write member variables. The interfaces are `Blueprintable`; without that a Blueprint class cannot add them in Class Settings. Confirm on the first compile that a Blueprint child of `USaveParticipantComponent` lists the C++ interface functions under Override. `evaluateSaveGate` is a callable node, `previewCharacterRestore` only reads, and `unloadSlot` is exposed so a Blueprint Game Flow can clear a failed load.

**A participant in Blueprint**

1. Content Browser, new Blueprint class, parent **Save Participant Component**. Name it `BP_SaveParticipant_<Framework>`.
2. Class Defaults: Save Key (never empty, never renamed later), Scope, Snapshot Version.
3. Override **Get Snapshot For Save**: fill a C++ snapshot struct, **Make Instanced Struct**, set the **Snapshot** output, return true. A pure read: no variable is changed in this graph. Return false when this component has nothing new to say: the previous record is kept. Return true with an empty struct only to delete it on purpose.
4. Override **Restore From Snapshot**: **Get Instanced Struct Value** into the same struct type, apply it, return true. Return false and do not apply anything if the struct type does not match.
5. Add the component to the GameState (World scope) or the PlayerState (Character scope). It registers itself on the server and unregisters at End Play, so the graph needs no registration call and no authority check.

**A gate source or bag provider in Blueprint.** On any Blueprint actor or component: Class Settings, Interfaces, add **Save Gate Source** (or **Save Bag Provider**). Implement **Get Save Refusal Reason** (an empty tag means allowed) and **Should Keep Previous Character File**. On Begin Play, behind **Switch Has Authority**, call **Register Gate Source** with Self (or **Set Bag Provider**).

**The save notice widget**

1. Event Construct: **Get Game Instance Subsystem** (Save Subsystem), then **Bind Event to On Save Event** pointing at a custom event with the same two tag inputs.
2. In the custom event, use **Matches Tag Exact** against `Save.Started`, `Save.Completed` and `Save.Failed`.
3. On `Save.Failed`, map the fail-reason tag to a text key with `DT_ReasonText` (Doc R10) and show that text. Never show the tag name.
4. Event Destruct: **Unbind Event from On Save Event**.
5. A slot list screen calls **List Slot Headers** and shows the fields of `FS_SaveSlotHeader`. Its Continue and New buttons call B06's flow. They do not call **Load Slot** or **Begin New World** themselves, because B06 owns the order around them.

**What stays C++, on purpose:** capture, the queue, the file layer, the bag rule, migration chaining and every snapshot struct. A struct that must round-trip through `SaveGame` serialization is safest defined in C++ (see the note in Step 13). Blueprint should never call `requestSaveSession` from Tick or Begin Play: the Save Point is the one caller, and the dev command in Doc B22 3.4 the other.

## Test plan and open items

### Verified so far (UE 5.8)

Done on a real project with v5:

- It compiles and links (`TheAwakenEditor`, Win64, Development).
- **Awaken > Awaken Save** appears in Project Settings with all six settings (Save Root Folder, Keep Backup Set, Write Async, Min Supported Schema Version, Save Hold Seconds, Away Hold Seconds).
- The Gameplay Tag Manager lists all 24 `Save.*` tags and `Interaction.Save`.
- **Get Save Subsystem**, **Request Save Session** and **List Slot Headers** appear as Blueprint nodes.
- A Blueprint child of **Save Participant Component** lists the interface functions under Override.

- The smoke test (`Awaken.Save.SmokeTest`) passes (258 checks): new world, join, save, reload, restore, backup fallback, one migration, gate refusal, background write. It also showed that a field without `SaveGame` is still saved inside an `FInstancedStruct` (Step 2), so the test now uses a `Transient` field.
- The Save Feedback Component is on the PlayerController Blueprint (it has not been exercised yet).
- All 8 automation tests pass (`Private/SaveFramework/Tests/SaveFrameworkTests.cpp`, `Automation RunTests Awaken.Save`): `Envelope`, `EnvelopeHugeString`, `BagRule`, `BothOrNeither`, `Recovery`, `CommitFaults`, `IoFaults` and `SlotNameSafety`. The last one found that `FPaths::MakeValidFileName` leaves `.`, `..`, `World.` and `World ` unchanged; `FSaveSlotStore::isUsableSlotName` fixes that (open item 19). `CommitFaults` cuts one commit at each of its 22 (keepBackup on) or 20 (off) file operations, as a crash and as a short write, and recovery always gives exactly the old set or exactly the new set.

Not run yet: see the test status table below.

### Test plan

Doc B22 owns the functional tests (save round trip, co-op split, no duplicate bag, absence). The tests below are the extra ones this design needs, and most of them need no world at all. Write them as Automation Specs under `Tests/` and run them with `Automation RunTests Awaken.Save`.

| # | Test | What it proves | How |
| --- | --- | --- | --- |
| 1 | Envelope | A flipped byte gives `ChecksumMismatch`, a truncated file `CorruptFile`, a wrong magic `CorruptFile`, a newer schema `SchemaTooNew`. A zero-byte file, a negative payload size, an oversized header length and a huge string length give `CorruptFile` with no crash and no big allocation. A header with extra trailing bytes still reads. | `FSaveFileIO` on byte arrays, no disk |
| 2 | Bag rule | All four rows of the table in Step 10, the ST-01 exception, a character with two world bags where only one equals the file's bag, a character who dropped an earlier bag and holds a different one while the world is newer (keeps it: row 1 matches by bagID), and a held state after one intervening save (the world is never newer) | `FSaveBagReconciler::evaluate` with a table of inputs and expected outcomes |
| 3 | Both or neither | When the last file of a set fails to write, `Current` is unchanged, `Staging` is gone and the result is `WriteFailed` | A temp slot root; make the last file name unwritable (a folder with that name) |
| 4 | Recovery | Corrupt `Current` with a good `Backup` loads the backup and sets `didLastLoadUseBackup`. `Staging` complete with `Current` missing is promoted. A cut during the backup copy keeps the earlier `Refused` set. A transient read error does not park `Current`. The `Refused` set survives a second recovery. Everything bad gives `SlotUnreadable` and keeps the refused set. A Current that fails only on version (SchemaTooNew or MigrationMissing) is not parked and Backup is not loaded in its place. A leftover Restoring folder is deleted and never promoted. | `recoverSlot` on hand-built folders, plus a file that fails to read |
| 5 | Queue | Three requests during one write become one merged follow-up, in order. A requester who left still has files written and gets no feedback. | Subsystem in a test game instance, fake participants |
| 6 | Participant round trip | Capture, restore into a fresh object, compare every field. A field missing `SaveGame` is still saved inside an `FInstancedStruct` (confirmed on 5.8), so this test cannot catch it: it checks the fields you flagged, and that a `Transient` field comes back as its default. | One generic test per snapshot struct, using `FInstancedStruct` property iteration |
| 7 | Migration | A v1 snapshot restores through a v2 participant. A v1 to v3 chain works. A step that fails halfway applies nothing. A snapshot whose struct no longer exists gives `SnapshotTypeMissing`. A wrong struct type in `GetPtr` returns false. | Participant with stub steps |
| 8 | Feedback target | A remote requester's save does not fire `onSaveEvent` on the host, and the Gameplay Message still fires with that player | Host with two PlayerStates, one with a non-local controller |
| 9 | Commit-phase faults | Fail or truncate each filesystem operation of a commit, one at a time (a rename, a write, a flush, the read-back), then run `recoverSlot`. After the Nth operation every later operation also fails, including the cleanup in Fail() and the rollback moves, as in a real crash. The result is exactly the old set or exactly the new set, never a mix, never empty, never "never saved". Run with `keepBackupSet` on and off. | A fault-injecting wrapper around `IPlatformFile` that counts operations and stops after the Nth |
| 10 | Corrupt Character file | A bad carried-over Character file: the set still loads, later saves still succeed, the bad file is in `refusedCharacters`, and its identity is listed. A bad World file refuses the set. The host's choice (new character, or leave out) does what it says. | A hand-built slot with one bad file |
| 11 | Re-key and delete | A re-keyed player who is Bagless, Downed or gone at the next save keeps the old file in the new set. Once the new file is in a committed set the old one is gone. `deleteCharacter` then a crash keeps the old file. `deleteCharacter` then a commit drops only that file. | Subsystem tests with fake PlayerStates |
| 12 | Unclaimed and duplicate keys | A key that no participant claims survives a save. A participant that returns false keeps its record, and one that returns true with an empty struct deletes it. A second participant with the same scope, key and owner is rejected. | Fake participants |
| 13 | Restore failure and late registration | A forced migration gap leaves the player unrestored, the gate refuses them, and their file is carried byte for byte. A record with no registered participant returns `ParticipantNotRegistered`. A world restore failure ends in `unloadSlot`. | The restore primitives with stub participants |
| 14 | Held-state clock | A held state restores at 14:59 and is gone at 15:00. A held state does not make the bag rule see a newer world. | Set `realTimeSource` |
| 15 | Slot change during a write | `loadSlot`, `beginNewWorld`, `deleteSlot` and `startAgain` return `SaveInProgress` and change nothing while a write runs. A failed `loadSlot` leaves the previous slot loaded. | `writeAsync = true` with a deliberately slow job |
| 16 | Async path | The whole suite also runs with `writeAsync = true`. Nothing on the worker touches a UObject or the settings. | The same specs run twice, and a `check(IsInGameThread())` in `makePaths` |
| 17 | Golden files | A save file from every released build still loads | Files committed under `Tests/Golden`, loaded in CI |
| 18 | Blueprint interfaces | A tiny Blueprint class that implements each of the four interfaces compiles and is called by Save | An automation test with four test assets |
| 19 | Network | On a real listen server with a client, under latency and loss: only the requester gets Started and Completed, a client that drops mid-save does not stall the write, a client calling `requestSaveSession` gets `NotAuthority`, a client that sends another player's pawn as the instigator is rejected, and the join notice arrives | Two-process PIE with network emulation |
| 20 | Size and time | Capture time and file size for a representative 8-player world stay inside a budget (open item 8) | A timing test with a large fake world |
| 21 | Restore source pin | A held state that expires, or is purged by another player's save, between Begin and Finish: the remaining restorePlayerParticipant calls still read the pinned source. A stale plan at Begin gives RestoreFailed before anything changes. finishCharacterRestore(true) without a successful Begin does not mark the player restored. deleteCharacter or the player leaving in the middle of a restore drops the pin and makes the rest fail. restorePlayerParticipant without beginCharacterRestore returns RestoreFailed. | Subsystem tests with a fake clock (realTimeSource) and fake PlayerStates |
| 22 | New world over an occupied slot | beginNewWorld on a slot with any of Current, Backup, Retired, Refused or Staging\_\* returns SlotNotEmpty and changes nothing. After deleteSlot it succeeds. | Subsystem test on a temp slot root |
| 23 | Version mismatch | A Character file written by a newer game: loadSlot succeeds, the file is not in refusedCharacters, the player's plan is FileUnsupported, Begin refuses it with SchemaTooNew, and every later save carries the file byte for byte. A World file of a newer version: loadSlot returns SchemaTooNew and changes nothing. A Current whose World file gives MigrationMissing behaves the same, and a Character file of the wrong size is still damaged. A slot whose envelope is newer is listed with hasFiles true and an unreadableReason, not as never saved. | Hand-built slots written with a higher schema number |
| 24 | I/O faults in carry-over and rename | An IoError while a file is carried over fails the save and changes nothing on disk; the file is not judged damaged and not skipped. A folder rename that fails twice and then works is retried and the commit succeeds. | The fault-injecting IPlatformFile wrapper from test 9, with a lock that lifts after N tries |

### Test status (v5.1)

| # | Status | Where |
| --- | --- | --- |
| 1 Envelope | Done | `Awaken.Save.Envelope`, `Awaken.Save.EnvelopeHugeString` |
| 2 Bag rule | Done (all four rows, the ST-01 case is row 1, and the edge cases) | `Awaken.Save.BagRule` |
| 3 Both or neither | Done | `Awaken.Save.BothOrNeither` |
| 4 Recovery | Mostly done: damaged Current with good Backup, Staging promoted, Staging next to a whole Current, Retired put back, everything bad and the Refused set after a second recovery, a Current that fails only on version, a leftover Restoring folder, a read error on a good Current. Open: a cut during the backup copy keeping the earlier Refused set | `Awaken.Save.Recovery`, `Awaken.Save.IoFaults` |
| 5 Queue | Open | needs the subsystem in a test game instance |
| 6 Participant round trip | Open: do it for each real participant | with each framework |
| 7 Migration | One 1 to 2 step is covered by the smoke test. Open: chains, a failing step, a missing struct | |
| 8 Feedback target | Open | needs a test GameMode and PlayerController |
| 9 Commit-phase faults | Done | `Awaken.Save.CommitFaults` |
| 10 Corrupt Character file | Open | |
| 11 Re-key and delete | Open | |
| 12 Unclaimed and duplicate keys | Open | |
| 13 Restore failure and late registration | Open (late registration is partly covered by the smoke test, step 10) | |
| 14 Held-state clock | Open | |
| 15 Slot change during a write | Open | |
| 16 Async path | Partly: the smoke test writes in the background once. Open: the whole suite with `writeAsync = true` | |
| 17 Golden files | Open until the first release | |
| 18 Blueprint interfaces | Open | |
| 19 Network | Open | |
| 20 Size and time | Open until several real participants exist | |
| 21 Restore source pin | Open | |
| 22 New world over an occupied slot | Open (the empty-slot case is covered by the smoke test) | |
| 23 Version mismatch | Partly: a Current that fails only on version is covered in `Awaken.Save.Recovery`. Open: the Character file and listing cases | |
| 24 I/O faults | Done | `Awaken.Save.IoFaults` |

The slot-name check (open item 19) is `Awaken.Save.SlotNameSafety`. The same list, with what unlocks each open item, is in `TODO_README.md`.

By hand, once per build until it is boring: kill the process while a save is writing, 20 times, then load the slot each time. It must load the old set or the new set, never a mix. Killing the process is not a power cut: test 9 is the one that models that.

### Open items

These are the points this guide could not settle from the spec set alone. None of them blocks starting.

1. **Hold duration.** `saveHoldSeconds = 2.0` is a placeholder; the specs leave the number to tuning.
2. **Safe restore.** The safe-position check belongs to B06 (Doc R13 3.11). This guide only hands B06 the primitives.
3. **Held-state storage.** Away players' held state (15 minutes, real time) is kept inside `USaveSubsystem` here, written during the hold. B20 owns presence and may be a better home for it.
4. **New tags.** The `Save.FailReason.*` family is new and PROPOSED. It needs an entry in the tag registry before anyone relies on the names.
5. **Interaction signatures.** `IBPI_Interactable` and `IBPI_InteractableHoldToActivate` in Step 11 are PROPOSED shapes. Match them to B18 and B11 as built. In the project this guide was built against those two headers are still empty, so Step 11 ships Variant A, which has no interface dependency.
6. **Engine behaviour on 5.8.** *Confirmed:* every compile question in the list below compiles; the Override list of a Blueprint child of `USaveParticipantComponent` was confirmed in the editor; an `FInstancedStruct` inside a `SaveGame` property goes through `SaveGameToMemory` and back (smoke test), but a field without `SaveGame` inside it is still written (mark such a field `Transient`); renaming a directory with `IFileManager::Move` and `CopyDirectoryTree` work, including under injected failures (`Awaken.Save.Recovery`, `BothOrNeither`, `CommitFaults`, `IoFaults`); a truncated manifest is caught by the read-back; `FPaths::MakeValidFileName` does not refuse `.` or `..` (item 19). *Still open:* interface defaults with `BlueprintNativeEvent` (Step 15, gap 2; test 18), the exact names of the Make and Get Instanced Struct nodes, and that `IFileHandle::Flush(true)` is a full flush to disk (a power cut cannot be tested here). The code avoids calling `UGameplayMessageSubsystem` without a world.
7. **Migration gaps show up late.** A missing migration step is found when that key is restored, after earlier keys were applied. B06 treats a failed World restore primitive as a failed load and calls unloadSlot, and passes succeeded = false to finishCharacterRestore for a player, so nothing half-restored is ever saved.
8. **Size and write time.** Doc R13 F31 asks for measured numbers. Nothing here has been measured.
9. **Left to build:** the host handover copy and the dev commands (end of Step 14). The Start Again screen is no longer wanted (Dec 2026); `startAgain()` stays unused.
10. **A Character file that fails its check** is judged alone, not with the whole set. Doc R13 3.11 says a refused file falls back to the backup set as a whole; this is a deliberate exception chosen by the project owner. At join the host chooses: start a new character for that player, or leave them out. The bad file is kept in refusedCharacters either way. Restoring that file from the backup set is not built. The designer should confirm the exception and the two choices. A file that only fails on version (a newer game build wrote it) is not damaged: it is never set aside, that player cannot join until the game is updated, and the file is carried untouched.
11. **Bag rule wording.** The duplicate is the world bag whose bagID equals the file's heldBagID, and a character may own several bags. Doc R13 3.6 words the rule by owner. Confirm that several bags per character is allowed. The rule matches by bagID alone in both rows. It differs from the owner wording only for a character that holds a different bag from one it dropped earlier. Confirm that a dropped bag keeps its bagID, with B02 and R01.
12. **Held state versus the world.** A returning player's live state counts as newer than the world for the bag rule (the project owner's answer). Confirm with the designer and B20.
13. **Held-state hook.** The guide uses the GameMode's Logout, which also runs on a timeout and a hard disconnect. B20 confirms the exact call point.
14. **Records of a framework that no longer exists** are carried forward forever. Decide whether to drop them with a warning after some number of saves.
15. **Gate sources.** No registered gate source only logs one error. Decide whether B02, B12 and B16 must all exist at the first playable build, and whether to add a required-gate list and a `GateNotReady` tag.
16. **Required and optional keys.** Whether a missing participant (`ParticipantNotRegistered`) fails the load or only warns is B06's data, per key.
17. **Saves from another version.** A save that a newer game wrote (`SchemaTooNew`), or that needs a migration this build lacks (`MigrationMissing`), is never parked, replaced, dropped or deleted; the load stops with that reason. A Character file like that is carried untouched and its player cannot join (`FileUnsupported`) until the game is updated. What B06 and B17 tell the player is a designer decision, and so is whether the host may instead start a new character over it (the file would be replaced in the next set, a copy would stay in `refusedCharacters`, and the old set in `Backup` for one more save).
18. **New game over an occupied slot.** `beginNewWorld` now refuses a slot that has files (`SlotNotEmpty`). Confirm that Doc B06 3.1's new-game flow deletes the slot first, after the confirmation that names it.
19. **Slot names `.` and `..` (FIXED: `FSaveSlotStore::isUsableSlotName`).** The test `Awaken.Save.SlotNameSafety` showed on 5.8 that `FPaths::MakeValidFileName` removes invalid characters only: `.`, `..`, `World.` and `World ` come out unchanged, and spaces are kept, so "My World" is allowed. A `..` name would have resolved to the parent of the slots folder, and `deleteSlot("..")` would have deleted it recursively. The one rule now refuses an empty name, `.`, `..`, a name that ends in a dot or a space (Windows drops them, so `World.` and `World` would be one folder), a Windows reserved device name (`CON`, `NUL`, `COM1`, `con.txt` and so on), and a name over 64 characters (PROPOSED limit), and it requires the name to survive `MakeValidFileName` unchanged. `deleteSlot`, `beginNewWorld`, `loadSlot` and `USaveSubsystem::deleteSlot` all use it. The slot-name screen (Doc B17) must say why a name is refused.
20. **`recoverSlot` step 3 (FIXED in the code above: it now returns `IoError`).** Step 2 returns `IoError` and deletes nothing when a valid `Staging` set cannot be renamed into `Current`. Step 3 (the valid `Retired` set) does not: if that rename fails, the code falls through to the Backup set, which is older. This needs a file lock at the same moment as an interrupted save, so it is rare. The fix is the same as in step 2: a failed move of a valid `Retired` set returns `IoError`. Changed in v5.1; the code above has it.

## Review response

An outside review of the first version of this guide listed 7 P0, 7 P1 and a P2 list. Each item is marked Done, Deferred or Disagree. That review was of the first version, which was not compiled; v5 has been compiled on UE 5.8, and the remaining "Verify" points are in open item 6.

| ID | Item | Status | What changed, or why not |
| --- | --- | --- | --- |
| P0-1 | Commit and recovery windows can lose a save | Done | Step 7d. `Current` is renamed to `Retired`, never deleted, and `Staging` becomes `Current`. `recoverSlot` is a decision table that rolls forward from a valid `Staging` and back from `Retired`. "Never saved" is reported only when no folder exists. Test 9. |
| P0-2 | One bad Character file refuses the slot | Done, with an exception | Character files are judged one by one. Only a bad World file or manifest refuses the set. This departs from Doc R13 3.11 (whole-set fallback) on the project owner's decision: open item 10. |
| P0-3 | Re-keying can delete a character | Done | `pendingRekeys` and `deletedIdentities`. The old file is left out only when the new one is in the same set, and only a committed set forgets it. Test 11. |
| P0-4 | A failed restore can overwrite the file | Done | `finishCharacterRestore(player, plan, succeeded)`, `ParticipantNotRegistered`, `carryForward`, and the rule that `getSnapshotForSave` returning false keeps the record. World side: `failLoad` calls `unloadSlot`, so the gate refuses every save (no separate failed flag). Required and optional key lists: Deferred, they are B06's data. |
| P0-5 | Worker thread reads UObject settings | Done | `FS_SaveSlotPaths` is built once in `captureSet`. `makePaths` asserts the game thread. Test 16 runs the suite async. |
| P0-6 | Interfaces not Blueprintable | Done | `UINTERFACE(MinimalAPI, Blueprintable)` on all four. Test 18. The Override spike is in open item 6. |
| P0-7 | characterID never reaches the PlayerState | Done | `setCharacterId` on `IBPI_SavePlayerSubject`, set by `beginCharacterRestore`. A capture without an id is skipped. |
| P1-1 | Slot changes during a write | Done, one part not adopted | `loadSlot`, `beginNewWorld`, `deleteSlot` and `startAgain` return `SaveInProgress`. `loadSlot` is atomic. `unloadSlot` is exposed. `deleteCharacter` is not blocked: it changes memory only, and the job's lists are fixed at capture. Test 15. |
| P1-2 | Recovery hardening | Done | An unreadable file is `IoError` and is never parked. Bounded retries on reads and renames. The backup fallback goes through a staging copy. A failed move deletes nothing. Files and manifest are flushed. Verify flush on your platforms. |
| P1-3 | Bag rule | Done, with a change | New signature with the file's held bag id, and the duplicate is found by `bagID`. A held state is never older than the world. A list result was not adopted: a `bagID` is unique, so there is at most one duplicate. The review's "owner must also match" was declined: a bagID is unique, so the owner adds nothing. The first row still matched by owner in the second version and now matches by bagID (2R-5). Open item 11. |
| P1-4 | Envelope versioning | Done | `[magic][envelopeVersion][headerLen][header][payload]`, bounded header reader, fields appended only. Test 1 and test 17. |
| P1-5 | Struct and class paths are part of the file | Done | Never-rename rule in Step 13, `SnapshotTypeMissing`, `GetPtr` in the migration example, golden files (test 17). |
| P1-6 | Replication and authority | Done, two parts deferred | Feedback goes to the component's own controller and a missing component is logged. `clearAllRestoreMarks` on every level change. The instigator rule is written as a requirement for B18 (it could not be checked here) and covered by test 19. Held-state hook is the GameMode's Logout: B20 confirms. Deferred: resending the join notice (wait for test 19 to show the need) and a required-gate list with `GateNotReady` (one logged error for now). |
| P1-7 | Blueprint surface | Done | `previewCharacterRestore` only reads and `beginCharacterRestore` is the command. `evaluateSaveGate` is callable. Server-only commands do nothing on a client. Step 15 gap 4 describes event versus function overrides. |
| P2 | Cleanup list | Done | Includes, complete type for `TStrongObjectPtr`, no `Get(this)`, no `pendingRestoreSaves`, duplicate-key error log, `NoIdentity` at the gate, `RestoreFailed`, null checks, one `Interaction.Save`, slot names that `MakeValidFileName` would change are refused, `startAgain` drops the old world's files. `GateNotReady` tag: Deferred with P1-6. |
| Questions | Seven designer questions | Answered or open | 2: live state is newer than the world. 3: host chooses, bad file kept. 5: false keeps the record. 1, 4, 6, 7 are open items 1, 4, 3 and 5. |
| Tests | Test plan additions | Done | The test plan has 24 tests (21 to 24 came with the second review). The crash-point enumeration is test 9, and measuring size and time is test 20. |

### Second review

The second review verified the first round and found one compile error, one data-loss path and smaller issues. Each point was checked against the code in this guide before it was changed.

| ID | Item | Status | What changed, or why not |
| --- | --- | --- | --- |
| 2R-1 | `carryForward` was missing a closing brace | Done | The loop now closes before the function does. |
| 2R-2 | Version mismatch treated as corruption | Done | `SchemaTooNew` and `MigrationMissing` are never parked, deleted or replaced by Backup (Step 7d table, `recoverSlot`). A World or manifest version failure makes `loadSlot` return the tag and change nothing. A Character file written by a newer build is kept as opaque bytes (size checked against the manifest) and carried by every save. Its player gets the `FileUnsupported` source and cannot restore from it or overwrite it. `listSlotHeaders` reports files that exist but cannot be read (`unreadableReason`). Tests 4 and 23, open item 17. |
| 2R-3 | The restore source was looked up again on every call | Done | `beginCharacterRestore` checks the plan and pins the source in `pinnedRestores`. `restorePlayerParticipant` reads only that. A stale plan gives `RestoreFailed` before anything changes. `finishCharacterRestore(true)` without a pin does not mark the player restored. Leaving, `deleteCharacter` and a reset drop the pin. Test 21. |
| 2R-4 | `beginNewWorld` over an occupied slot | Done | Returns the new tag `SlotNotEmpty`. B06 deletes the slot first, after its confirmation, so deletion is always explicit. Test 22, open item 18. |
| 2R-5 | Bag rule row 1 matched by owner | Done, designer to confirm | The first row now matches by bagID, like the third. The owner is not compared: a bagID is unique, and requiring it could leave a duplicate bag in the world. This differs from Doc R13 3.6's wording only for a character that holds a different bag from one it dropped earlier: open item 11. Test 2. |
| 2R-6 | The gate `ensure` does nothing in Shipping | Done | The gate logs one error per run. The duplicate-key check logs an error and still returns early. |
| 2R-7 | Preview "same answer every time" | Done | A new character's id is made in Preview, so B06 passes the same plan to Begin and Finish. |
| 2R-8 | `storeHeldCharacter` reads the key after the move | Done | The identity is copied to a local first. |
| 2R-9 | The `Staging_*` pattern also matched `Staging_R` | Done | The fallback copy is now `Restoring`. It is deleted at the start of `recoverSlot` and never promoted. Test 4. |
| 2R-10 | `loadWithRetry` can hitch a load | Done, in part | `validateSet` returns on the first `IoError`, so a lasting lock costs one pause per load, not one per file. The sleep is now 50 ms anyway, so the worst case is about 0.15 s. |
| 2R-11 | Test plan gaps | Done | Test 9 now fails every operation after the Nth. New tests 21 to 24: restore pin, occupied slot, version mismatch, I/O faults in carry-over and `moveDir`. The leftover-folder case is in test 4. |


## Appendix A. Errors we hit building this on UE 5.8

Every message below came from a real build of this guide. Find the first `Error` line in the Output Log (Visual Studio may also show `MSB3073` or `MSB3077` underneath; those are only the wrapper).

| Message | Cause | Fix |
| --- | --- | --- |
| `Foo.cpp(1): Error : Expected Foo.h to be first header included.` | Unreal's first-include rule: a header with the same name as the `.cpp` exists in the module, and the `.cpp` does not include it first. This also fires when the `.cpp` was overwritten with another file's text. | Make `#include "SaveFramework/Foo.h"` the first include. If the header is unused, create it with `#pragma once` and an include of the file that holds the types (Step 7a), or delete the empty header. If the `.cpp` holds another file's code, replace it. |
| `Foo.h(28): Error : Unable to find 'class', 'delegate', 'enum', or 'struct' with name 'FD_SaveEvent'` | UHT only reads headers that contain reflection markup. A delegate declared alone in its own header is invisible, even with a `.generated.h` include. | Declare the delegate in a header that has a `UCLASS` or `USTRUCT`, above the class (Step 8). |
| `BlueprintPure specifier is not allowed for interface functions` | `UFUNCTION(BlueprintNativeEvent, BlueprintPure, ...)` on an interface function. | Remove `BlueprintPure` (Step 5). |
| `error C1014: too many include files: depth = 1024`, at `Foo.h(1,1)`, showing `#include "SaveFramework/Foo.h"` | The header contains the text of its own `.cpp` (the two files were swapped), so it includes itself. | Replace the header with the real one: it starts with `#pragma once`. |
| `LNK2005 ... already defined in Bar.cpp.obj` and `LNK2019 unresolved external symbol ... Foo::Foo()` | A `.cpp` holds another file's code: `Bar` is defined twice and `Foo` is defined nowhere. | Check the first line and size of the `.cpp` files that were just added, and restore the right contents. |
| `error C4067: unexpected tokens following preprocessor directive` | A stray character after an `#include`, for example a full stop. | Delete it. |
| `MSB3077 ... exited with return value 0, but errors were detected` | The build produced its output, but an earlier line was an error (often the first-include error). | Scroll up to the first `Error` line and fix that. |
| `Expected ... first header included` for a file you never touched | A same-named header exists in the module (even an empty one, for example one created by the editor's New C++ Class), and the `.cpp` does not include it first. | Same as the first row. |

**Habit that prevents most of these.** After copying a file into the project, look at its first line and its size. A header starts with `#pragma once`. A source starts with `#include "SaveFramework/<Name>.h"`. If you copy files from a chat or a zip, the file name alone does not tell `Public/` from `Private/`: check the folder.


## Appendix B. Temporary stubs for compiling Steps 8 to 13

`USaveSubsystem` declares every function B06 will call, and UHT generates a thunk for each `UFUNCTION`, so a function without a body fails to link. To get a green build after Step 8 (and again after Step 9), paste the matching stubs at the very end of `SaveSubsystem.cpp`. Delete each group when the real functions arrive. Nothing calls the private helpers (`applySnapshot`, `resolveCharacterSource`, `captureSet` and the others) before their step, so they need no stub.

**Step 9 stubs. Delete them when you paste part 2 to part 5.**

```cpp
// ---- TEMPORARY: delete in Step 9 ----
FS_SaveResult USaveSubsystem::requestSaveSession(APlayerState* requester){
    UE_LOG(LogAwakenSave, Warning, TEXT("requestSaveSession: not implemented until Step 9."));
    return FS_SaveResult::fail(FGameplayTag());
}
void USaveSubsystem::cancelPendingRequests(){
}
FS_SaveResult USaveSubsystem::loadSlot(const FString& slotName){
    UE_LOG(LogAwakenSave, Warning, TEXT("loadSlot: not implemented until Step 9."));
    return FS_SaveResult::fail(FGameplayTag());
}
FS_SaveResult USaveSubsystem::beginNewWorld(const FString& slotName){
    UE_LOG(LogAwakenSave, Warning, TEXT("beginNewWorld: not implemented until Step 9."));
    return FS_SaveResult::fail(FGameplayTag());
}
void USaveSubsystem::unloadSlot(){
}
void USaveSubsystem::storeHeldCharacter(APlayerState* player){
}
void USaveSubsystem::discardHeldCharacter(const FString& playerIdentity){
}
```

**Step 14 stubs. Delete them when you paste part 6 and part 7.**

```cpp
// ---- TEMPORARY: delete in Step 14 ----
FS_SaveResult USaveSubsystem::deleteSlot(const FString& slotName){
    UE_LOG(LogAwakenSave, Warning, TEXT("deleteSlot: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
FS_SaveResult USaveSubsystem::startAgain(){
    UE_LOG(LogAwakenSave, Warning, TEXT("startAgain: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
void USaveSubsystem::deleteCharacter(APlayerState* player){
}
FS_SaveResult USaveSubsystem::restoreWorldParticipant(FName saveKey){
    UE_LOG(LogAwakenSave, Warning, TEXT("restoreWorldParticipant: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
FS_SaveResult USaveSubsystem::restoreWorldBags(){
    UE_LOG(LogAwakenSave, Warning, TEXT("restoreWorldBags: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
FS_CharacterRestorePlan USaveSubsystem::previewCharacterRestore(APlayerState* player){
    return FS_CharacterRestorePlan();
}
FS_SaveResult USaveSubsystem::beginCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan){
    UE_LOG(LogAwakenSave, Warning, TEXT("beginCharacterRestore: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
FS_SaveResult USaveSubsystem::restorePlayerParticipant(APlayerState* player, FName saveKey){
    UE_LOG(LogAwakenSave, Warning, TEXT("restorePlayerParticipant: not implemented until Step 14."));
    return FS_SaveResult::fail(FGameplayTag());
}
void USaveSubsystem::finishCharacterRestore(APlayerState* player, const FS_CharacterRestorePlan& plan, bool succeeded){
}
void USaveSubsystem::listSlotHeaders(TArray<FS_SaveSlotHeader>& headers) const{
    headers.Reset();
}
```

The stubs are only for compiling. If you build after Step 8 and skip them, the link fails with `LNK2019 unresolved external symbol` for these functions.

# Appendix X — As built, Dec 18, 2026: serialization off the capture frame (FIX-14)

### X.1 `UAwakenSaveSettings` additions

```cpp
	/** FIX-14: serialize the captured files (SaveGameToMemory) on the worker thread, with the CRC and the write. A file whose snapshots hold
	 *  object references is always serialized on the game thread. Off = every file is serialized on the game thread, spread over frames. */
	UPROPERTY(Config, EditAnywhere, Category = "Files") bool serializeOnWorker = true;

	/** FIX-14: game-thread time per frame for the files serialized on the game thread, after the one capture step (Doc R13 3.11). At least
	 *  one file is serialized per frame. 0 = all of them in the capture frame (the old one-frame save). Used only when writeAsync is on. */
	UPROPERTY(Config, EditAnywhere, Category = "Files", meta = (ClampMin = "0", Units = "ms")) float serializeBudgetMsPerFrame = 2.0f;
```

### X.2 `USaveSubsystem` additions

```cpp
    /** FIX-14: a save is captured and some of its files (ones whose snapshots hold object references) are still being serialized on the game
     *  thread, a few each frame. Nothing is on disk yet. hasPendingSaves() is true meanwhile. */
    bool isSerializingOnGameThread() const{
        return serializingOnGameThread;
    }
    /** FIX-14: serialize the rest of those files now and start the write. Called on every level change (PreLoadMap), while every object the
     *  files name is still loaded. Does nothing when no save is serializing. */
    void flushGameThreadSerialize();

    // ---- Automation hooks (FIX-14). A simple automation test runs inside one frame: it drives the frames itself. ----
    /** One frame of the game-thread serialization, as the ticker runs it. */
    void stepSerializeForTests();
    /** Waits for the worker, then finishes the save on this thread now (the worker's own game-thread callback then does nothing). */
    void finishWriteForTests();
    /** QUERY (dev check, SIM-SAVE-004): the keys of every registered participant of this scope. For Character scope, only the participants owned by owner. */
    TArray<FName> getRegisteredKeys(E_SaveScope scope, const APlayerState* owner = nullptr) const;
```

### X.3 `FSaveFileIO`

```cpp
	/** SaveGameToMemory. On the game thread, or (FIX-14) on a worker for a save that holdsOnlyPlainData said yes to: the worker blocks the
	 *  garbage collector while it runs (FGCScopeGuard), and the save object must not change and must be kept alive by its owner meanwhile. */
	static bool serializeSave(USaveGame* save, TArray<uint8>& payload);

	/** FIX-14. Game thread only (it keeps a type cache). True when nothing the save would serialize is a hard, weak or lazy object reference,
	 *  an interface or a delegate, looking inside every FInstancedStruct by its value. Soft references are paths: plain. Doc R13 3.11 asks
	 *  for plain data only (ids, never actor references), so a false here means a participant breaks that rule; its file is then
	 *  serialized on the game thread, where the references are safe to read. */
	static bool holdsOnlyPlainData(const UObject* save);
```
