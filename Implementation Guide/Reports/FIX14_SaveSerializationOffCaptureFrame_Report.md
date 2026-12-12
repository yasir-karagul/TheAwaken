# FIX-14: save serialization off the capture frame (Save, Doc R13)

Branch `claude/fix14-save-frames-e2be5d`, cut from `yasir` 6d79008. Card: `OptReports/FIX_PLAN.md` FIX-14 (OPT-SAV-001). Before this change, part of the card was done: the file bytes, the CRC and the manifest sizes were built on the worker (`finalizeFiles`). `SaveGameToMemory` still ran on the game thread in the capture frame, once for each file of the set.

## 1. Which part costs the most

The capture frame did two things for each file:

1. **The reads.** It asks every participant for its snapshot (`getSnapshotForSave`) and copies the snapshot into the file's `USaveGame` (`setSnapshot`, `carryForward`, the bag records). These are copies of plain structs.
2. **The serialization.** `SaveGameToMemory` writes the save object with tagged properties through an `FObjectAndNameAsStringProxyArchive`. That means a property tag for every field of every element, and every `FName` written as a string. It writes many more bytes than the struct holds, and it runs once per file. Doc R13 3.3 says every save writes the World file and the Character file of every player, so with 8 players there are 9 or more files.

Measured by `Awaken.Save.SpreadSameBytes`, step 5. The World file holds 20,000 numbers, the Character file holds 20,000 items (each an `FName` and a count), and the held player's file is dropped. The numbers below are from the test log on this machine (editor, Development):

| Capture frame (game thread) | Time |
|---|---|
| Reads + copies + `SaveGameToMemory` of both files (the old one-frame save) | **29.8 ms** |
| Reads + copies only (serialization on the worker) | **0.23 ms** |

With the reference files of the same test (World with a reference, held player B with a reference, plain player A):

| Setting | Capture frame | Then |
|---|---|---|
| `serializeBudgetMsPerFrame` = 0, `serializeOnWorker` off (one frame) | 32.9 ms | worker writes |
| tiny budget, `serializeOnWorker` off (spread) | 0.22 ms | 3 frames, one file each |
| shipping (`serializeOnWorker` on, 2 ms) | 0.30 ms | 1 frame for the two reference files, worker for the rest |

**Result:** the serialization is the larger share. The reads alone are a fraction of the frame. This matches the card's estimate. So the work moved off the game thread is the serialization, the CRC, the copy and the write. The reads stay where Doc R13 needs them.

## 2. What changed

### The capture stays one server step (Doc R13 3.11)

The task asked to take the participant snapshots over several frames, with the world made consistent. Doc R13 3.11 says: one capture step, *"captured together in a single server step ... so the world cannot change in the middle of a save"*. The card follows that rule: `captureSet` stays in one frame.

Spreading the reads would break the rule. Example: player A's Character file is read in frame 1. In frame 2, before the World file is read, A moves an item from the bag into a chest. The set then has the item twice. 3.11 exists to stop this. To make spread reads safe, every framework that moves items between a character and the world (inventory, transport, processing, building) would have to refuse moves while a save is capturing, or keep a version number. No framework has that today, and it would change R13 and several other specs.

So the reads, and the copies into each file's save object, stay in frame 0. Measured above, that is the small part. Everything after it moves:

```
frame 0 (capture):   captureSet: read every participant, copy into each file's USaveGame          (game thread, as before)
frames 1..n:         SaveGameToMemory of the files that hold object references, under a budget  (game thread, only those files)
worker:              SaveGameToMemory of the plain-data files, then CRC, bytes, manifest, write, read-back, commit
```

### Serialization on the worker (the card's option B)

- `FS_SaveWriteJob::FS_OutFile` now carries the captured save object (`save`, not owned) and `serializeOnGameThread`. `addFileToJob` no longer serializes anything.
- `FSaveSlotStore::finalizeFiles` serializes each `save` into `payload` (`FSaveFileIO::serializeSave`), then builds the bytes as before. It now returns a tag: WriteFailed if a save cannot be serialized, and nothing is on disk then. `executeWriteJob` and `writeHandoverExport` return that tag.
- `FSaveFileIO::serializeSave` on a worker holds an `FGCScopeGuard` while it runs, so no garbage collection runs while the save object and the struct types it names are being read.
- **The save objects stay alive.** `USaveSubsystem` already holds every captured object in UPROPERTYs (`inFlightWorldSave`, `inFlightCharacterSaves`; held states also in `heldStates`) until `finishSave`. `finishSave` runs on the game thread after the worker is done, and `Deinitialize` waits for the worker. Nothing changes a captured object after the capture: `loadedWorld` and `loadedCharacterSaves` take these objects only in `finishSave`, and restore and carry-forward only read them.

### Which files the worker may serialize

`FSaveFileIO::holdsOnlyPlainData` is new. It walks the save object's properties and looks inside every `FInstancedStruct` (snapshot records, bag contents) at its value. A hard, weak or lazy object reference, an interface or a delegate means the file is serialized on the game thread. Soft references are paths, so they count as plain. The result for each struct type is cached (weak keys, on the game thread).

Doc R13 3.11 asks for *"plain data only (ids, never actor references)"*, so every correct participant takes the worker path. A file that does not logs one Warning per file name per run, naming the file.

### Frames 1..n for the game-thread files

- New settings in `UAwakenSaveSettings` (Project Settings > Awaken > Save, Files):
  - `serializeOnWorker` (default on). Off means every file is serialized on the game thread, spread over frames.
  - `serializeBudgetMsPerFrame` (default 2 ms). At least one file is serialized per frame. 0 means all of them in the capture frame (the old one-frame save).
- `startSave`: after the capture, if any file must be serialized on the game thread and the budget is above 0, it sets `serializingOnGameThread` and adds a core ticker (`tickSerialize` → `stepSerialize`). When those files are done, `launchWrite` starts the worker. `writeStarted` is set only there, so a serialization failure in frames 1..n leaves no recovery mark (nothing touched the disk).
- `writeAsync = false` (fast tests) is unchanged: the serialization and the write finish inside the call.
- The worker's game-thread callback finishes only the job it belongs to (`inFlightJob == job`), so a stale callback can never finish a newer save.

### Rules kept

| Rule | How |
|---|---|
| One write at a time; requests that arrive meanwhile merge into one follow-up save (`inFlightRequesters`) | `writeInFlight` is true from capture to `finishSave`, including frames 1..n |
| `hasPendingSaves`, `canChangeSlot`, the four slot changes refuse with SaveInProgress | unchanged (same flag) |
| `cancelPendingRequests`: drops waiting requests, never the running write (R13 3.11) | unchanged; tested in frames 1..n |
| SIM-SAVE-003 recovery | `startSave` still recovers first; `writeStarted` is set when the write starts |
| Level change mid-job (card risk) | `PreLoadMap` → `flushGameThreadSerialize`: the remaining files are serialized at once, while every object they name is loaded, then the write starts |
| Leaving the game mid-job | `Deinitialize` writes a save that is still serializing, inside the call (never dropped), then waits for the worker as before |
| Host handover (`writeHandoverExport` / `installHandoverSet`) | `exportHandoverCopy` refuses while a save runs (as before). It keeps its captured objects until `writeHandoverExport` has serialized them (`finalizeFiles` on the game thread serializes both kinds). `installHandoverSet` does not touch the job |
| Held characters | still captured by `storeHeldCharacter` and written from `heldStates`; the job serializes the held object without changing it |
| File format, version, restore order | unchanged: the same bytes (tested) |

## 3. Tests

New file `Private/SaveFramework/SaveSpreadTests.cpp`. It runs a real game instance and world, like `Awaken.SessionLobby.HandoverRoundTrip`, with the dev fakes of `SaveSmokeTest.h`. The smoke participant gained `snapshotOverride`, and there is a new `FS_SmokeReferenceRecord`, a record that breaks the "ids only" rule on purpose. The set has three files: a World file with a reference (game thread), a connected player's Character file with plain data (worker), and an away player's held state with a reference (game thread).

- **`Awaken.Save.SpreadSameBytes`**: the payload of every file is byte for byte the same in four cases: the one-frame save (everything in the capture frame), the save spread over frames (one file per frame, 3 frames), the shipping setting (worker plus game thread), and `writeAsync` off. It also checks `holdsOnlyPlainData` on snapshots and on bag contents, and it measures (section 1).
- **`Awaken.Save.SpreadCancelMidCapture`**: in frames 1..n, a second request waits, then `cancelPendingRequests` drops it. `loadSlot` and `exportHandoverCopy` refuse with SaveInProgress, and nothing is on disk yet. The running save commits, exactly one save, and the set is whole. Then a level change mid-job (`flushGameThreadSerialize`) commits save 2. Then leaving the game mid-job (game instance shutdown → `Deinitialize`) leaves save 3 whole on disk.

The fixture unregisters Checkpoint's real save gate (`UCheckpointServices`, the Bagless and Downed rule) from its own game instance, because the fake players have no bag. The smoke gate stands in for it; that rule is not what these tests check.

Test results (Win64 Development Editor, one process per area, `-nullrhi`):

| Area | Result | Baseline on `yasir` |
|---|---|---|
| `Awaken.Save.` | **14/14** (12 existing + 2 new) | 12/12 |
| `Awaken.SessionLobby.` | **3/3** (incl. `HandoverRoundTrip`) | 3/3 |
| `Awaken.Coop.` | **9/9** | 9/9 |
| `Awaken.GameFlow.` | 3/5: `PositionRoundTrip` and `SafeSpotWorld` fail only on missing content (no Difficulty profiles, no Survival tuning, the Difficulty ensure), no assertion | the same two, the same reasons |

Build: `TheAwakenEditor Win64 Development` succeeds with no warning in the changed files.

## 4. Not done / open

- The reads stay in one frame by design (section 2). If a profile of a big world later shows the reads themselves are too slow, the next step is a spec change: R13 3.11 plus a "capture in progress" refusal for item moves in R01, B09, B10 and B01. That is a design decision.
- Real-world numbers (scene P2 of the plan) still need a save that can be written in a played level (K5/K70 in Findings). The measure above is synthetic.
- Peak memory is unchanged from the card's note: the captured objects and their serialized bytes coexist until the worker finishes (two copies of the world save at peak, as before).
