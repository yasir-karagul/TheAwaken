# Game Flow & Save Slot Framework (Doc B06): Step-by-Step Implementation Guide (v2)

**Target engine:** Unreal Engine 5.8  |  **Module:** `TheAwaken`  |  **Guide version:** v2 (v1 plus the fixes of the review of 20 Nov 2026)
**Status:** decisions D1 to D13 **approved by the designer on 2026-11-20** and recorded in the B06 spec (amendment, Index B06-IG1 to IG14) and in the Tag Registry. The C++ in this guide has not been compiled yet.
**Spec:** `TheAwaken_DocB06_GameFlowSaveSlotFramework_ImplementationSpec_updated.docx` (Framework_v12.zip)
**Reference code:** `TheAwaken.zip` (compiled and built successfully). Every API this guide calls was read from that code, not assumed.
**Code style:** Doc02 section 20 (camelCase, no `b` prefix, `){` on the same line, `}` alone on its line, `}else{` joined). Names Unreal forces (`Initialize`, `Deinitialize`, `StartPlay`, `_Implementation`, `GetNetMode`, and so on) are used exactly as Unreal defines them (Doc02 20.5).

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** What changed in this guide, and nothing else:
> 1. **Step 6 is rewritten.** The cover is built (B16): `showCover`, `openCoverGate` and `failCover` call the loading screen, B06 listens to the four `Loading.*` messages, and the load completes on `Loading.Finished` (SIM-LOAD-001, SIM-LOAD-002). All `TODO_B16` notes are closed.
> 2. **The restore order is the code's.** World rows `2b` (server password and ban list), `5` (enemy zones), `5b` (spawn records), `6` (buildings), `7` (processing), `9` (trees), `10` (NPC records), `11b` (carried items, K23) and `12b` (**seen dialogue, SIM-SAVE-004**) now have participants. Player rows `P5a` (survival), `P5b` (**vitals, K9**) and `P5e` (**opening scene done, SIM-SAVE-004**) are real. The two blocks in Step 9 are the code's. `Awaken.GameFlow.CheckParticipants` proves the order both ways.
> 3. **A new character starts in `restorePlayer`.** A player with no saved character (no file, or a refused file the host chose to replace) is a new character (K5). `restorePlayer` resets the life state (`resetForNewCharacter`), calls `UBFL_InventoryBag::startNewCharacter` (bag and starting kit) and `UEquipmentComponent::resetForNewCharacter`, and only on that path, so a load never wipes a bag.
> 4. **Guest join and leaving (Doc B20 Step 12 and 16).** `beginGuestJoin`, `completeGuestJoin` and `leaveAsGuest` are the guest's three commands (a guest never loads a slot). `returnToMainMenu(leaveAnyway)` and `canReturnToMainMenu` let the host leave while saves are pending.
> 5. **New Game settings.** `setPendingNewGameSettings` and `newGameSettingsSlot` carry the New Game screen's choices to the lobby (Doc B17 D-126).
> 6. **`ToMenu` refuses without a menu level** (SIM-FLOW-001) instead of saying "accepted" and staying in the live world.
> 7. **`Awaken.GameFlow.Unstick` is built** (it was PROPOSED in the Step 11 note): host or standalone only; nearest Save Point, else the game start; it skips the saved-position rung.
> 8. **Not changed:** the states, the tags, the settings, decisions D1 to D12 of this guide, the safe-spot rule (D9) and the failure rules (D4).
> 9. Not yet written into this guide (read the code): `GameFlowSafeSpot` additions, the `Awaken.GameFlow.ContinueAsNewCharacter` and `CheckParticipants` commands' latest wording, and the guest-side tests.

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** (1) The "pause menu" is now the Settings page of the field tablet; its Exit entry still calls `returnToMainMenu()` with no save and no warning (3.9), and single player still pauses only while that page is open. (2) **Start Again is removed from the game's menus** and **Restart Checkpoint was proposed and dropped**. B06 never built a Start Again path, so no code here changes; only the sentence about the sealed pocket (Step 11) and two comments. (3) **Open decision for the designer: a player sealed into a pocket now has no way out.** See the note in Step 11.

### What changed in v2 (from the review of v1)

I checked each point of the review against `TheAwaken.zip` and the B16, B22 and Doc02 specs before changing anything. All of them held.

| Review item | What v2 does | Where |
|---|---|---|
| **1. `Inventory.Character` is not on the real `AAwakenPlayerState`** | The false claim is removed. Step 1 now checks the component and says how to add it. A dev command lists every expected participant and prints an ERROR for a missing one. Manual test 4 proves a bag item comes back. | 0.2, Step 1, Step 9 note, Dev Tools |
| **2. Tests did not meet B22** | Five automated tests (three tier 1, two tier 2 on a real world). A debug view, the two-player check, and "Done when" are added. B22's "Load order" row is checked by a recorded trace. The Dev Tools section is now the last section of the guide. | Dev Tools and Testing |
| **3. `ECC_Pawn` overlap rejected spots held by other pawns** | The spot test now ignores every pawn. A trace that starts inside solid geometry is also unusable. | D9, Step 4, Step 11.3, test 5 |
| **G1. One message struct on all channels** | One struct per channel, as spec section 7 lists them. | D10, Step 2.2, Step 8 |
| **G2. B16 handover** | `InGame` is now set only when the cover is gone (`onCoverGone`, which B16's `OnLoadingFinished` will call). | D12, Steps 6 and 8 |
| **G3. No hook for the "previous save was loaded" notice** | `GameFlow.LoadCompleted` carries `usedBackup`. | D11, Step 2.2, Step 7 |
| **G4. A refused Character file dead-ended a slot** | The host's choice exists as a function and a dev command. Verified in Save: a begin with a `FileRefused` plan is a new character. | D7, Step 12 |
| **G5. The load hitch hid nothing** | The cover goes up first, the file is read a moment later, and the time is measured. | D1, Step 7, `Awaken.GameFlow.Dump` |
| **G6. Menu readiness depended on Blueprint wiring** | A C++ `AAwakenMainMenuGameMode` does it. | D13, Step 13.3 |
| **Small items** | `out` prefixes removed (Appendix B corrected); `Awaken.Save.WriteNow` and `Awaken.Save.RoundTrip` replace `SaveNow`; `debugRespawn` is in `AwakenPlayerController`; the restore loop stops after an abort. | Steps 11, 13, 14, Dev Tools |

One point I could not confirm: whether the GameplayMessage plugin drops a message whose struct type differs from the listener's. v2 follows spec section 7 either way, so it does not matter.

---

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `runPlayerRestore` | A new character (source None or FileRefused) calls `UCheckpointSubsystem::resetForNewCharacter` before the spawn, then `UBFL_InventoryBag::startNewCharacter` and `UEquipmentComponent::resetForNewCharacter` after the P5 loop. | K5 |
| `canReturnToMainMenu` | Refuses with `LevelNotConfigured` when `mainMenuLevel` is not set. | SIM-FLOW-001 |
| Loading cover wiring (`GameFlowSubsystem`) | New: `getLoading`, loading listeners (registered in Initialize), `onLoadingFinished`, `onLoadingFailed`, `onLoadingRetryRequested` (retries `continueGame(retrySlotName)`, a join returns to the menu), `onLoadingReturnToMenuRequested`. `showCover`, `openCoverGate`, `failCover` call B16; `tryCompleteLoad` waits for `Loading.Finished` when a cover is up. | SIM-LOAD-001, SIM-LOAD-002 |
| `GameFlowRestoreOrder.cpp` | Row 12 relabelled; world row 12b `DialogueSeen`; P5b key `Vitals.Character`; player row P5e `Cinematic`. | SIM-SAVE-004, K9 |
| `GameFlowDevCommands` CheckParticipants | Compares `USaveSubsystem::getRegisteredKeys` with the restore order in both directions (MISSING / NOT RESTORED). | SIM-SAVE-004 |
| Config | `mainMenuLevel` = MainMenu, `gameLevel` = GameLevel (`DefaultGame.ini`); the maps are created in the editor. | SIM-FLOW-002 |
| `FGameFlowRestoreOrder::world` | New step 11b, key `Carry`: carried items back as loose items, after the world bags. | K23 |

---

## 0. Read this first

### 0.1 What B06 is, in one paragraph

B06 is the **orchestration layer** between the Main Menu and the running game. It remembers which slot is active, starts the level transition, and then calls every framework's restore in a fixed order. It owns **no save format** and **no widget**. The Save framework (R13) already holds all file reading and writing, and it already contains the restore primitives that B06 is meant to call (`loadSlot`, `beginNewWorld`, `restoreWorldParticipant`, `previewCharacterRestore`, and so on). So most of this guide is *sequencing*, plus two things Save does not do for you: the **player position** (R13 says B06 owns it) and the **safe-position rule** (R13 3.11, "the owner stays PROPOSED as B06").

### 0.2 Where the code stands today

The six B06 files in `TheAwaken.zip` exist but are **empty placeholders** (0 bytes):

```
Public/GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h
Public/GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h
Public/GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h
Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h
Private/GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.cpp
Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp
```

The code that is already there, and that B06 is built on:

| B06 needs | Status in `TheAwaken.zip` | Where |
|---|---|---|
| Save load/new-world/restore primitives (R13) | **Done.** `loadSlot`, `beginNewWorld`, `unloadSlot`, `deleteSlot`, `restoreWorldParticipant`, `restoreWorldBags`, `previewCharacterRestore`, `beginCharacterRestore`, `restorePlayerParticipant`, `finishCharacterRestore`, `markWorldRestored`, `clearAllRestoreMarks` | `SaveFramework/SaveSubsystem.h` |
| Difficulty entry points (B13) | **Done.** `applyChosenDifficulty` (new game), `applyLoadedDifficulty` (restore). The header says "for Doc B06 only" | `DifficultyFramework/DifficultySubsystem.h` |
| Time new-world call (R12) | **Done.** `initializeNewWorld()`, `isClockReady()` | `TimeFramework/TimeSubsystem.h` |
| Weather new-world call (B14) | **Done.** `initializeNewWorld()`, `isWeatherReady()` | `WeatherFramework/WeatherSubsystem.h` |
| Progression new-world call (R06) | **Done.** `seedNewWorld()`, `isReady()` | `ProgressionFramework/ProgressionComponent.h` |
| World participants | **Done:** keys `Difficulty`, `Time`, `Weather`, `Progression`, `Inventory.World` | Participants on `AAwakenGameState`; `UInventoryRegistrySubsystem` |
| Character participant `Equipment.Character` | **Done.** `UEquipmentComponent` is created by the `AAwakenPlayerState` constructor | `AwakenPlayerState.cpp` |
| Character participant `Inventory.Character` | **The participant exists, but `AAwakenPlayerState` does not create it.** The C++ constructor creates AbilitySystem, CoreVitals, VitalsRegen, SurvivalMeters, Equipment and Identity. `UPlayerInventoryComponent` is created only by the test stub `AInventoryTestPlayerState`, and `findFor()` looks for it on the PlayerState. The zip has no Blueprints, so whether your PlayerState Blueprint adds it is unknown. | **Step 1 checks it** |
| The GameMode hold-and-release gate (B19) | **Done, with TEMPORARY blocks.** `onWorldRestoreFinished()`, `HandleStartingNewPlayer_Implementation`, `beginPlayerRestore` | `AwakenGameMode.h/.cpp` |
| `ASavePoint` (hold to save, B06 3.8) | **Done** (the actor), with `placementOrder` for the tie rule | `SaveFramework/SavePoint.h` |
| Session Handshake identity (B05, P1) | **Done.** The identity is on the PlayerState before `Super::PostLogin` | `AwakenGameMode.cpp` |

What B06 depends on that is **not built yet** (amended Dec 18: B16, B02, B03, B07, B08, B10, B12, B14, B20 and the rest of this list are now built; see the banner at the top) (the folders are empty or stubs). The guide wires B06 so that each of these is a **one-line change later**, and every such place is marked `TODO_<framework>`:

| Missing | Why B06 needs it | How this guide handles it |
|---|---|---|
| Loading Screen, **B16** (empty) | Cover screen, gates, engine hand-off | One small adapter inside B06 (Step 6). Today it only logs. |
| UI / HUD / Settings, **B17** (empty) | The slot-selection widget, the confirmation of Delete, the "try again / delete / new game" choice | B06 exposes the commands the widget calls (Step 5). No widget code here. |
| Session Lobby, **B20** (empty) | Host co-op travel, guest join, host handover, the Exit entry of the tablet's Settings page (was: pause menu) | Single-player and local-host flow only. Marked `TODO_B20`. |
| Checkpoint & Respawn, **B02** (stub) | Calls `requestReloadCurrentSlot()` on single-player death; game-start checkpoint | The entry point exists (Step 5); a dev command stands in for the caller (Dev Tools and Testing). |
| Building, **B01** (stub) | Buildings (World step 6), Save Points as data records | World step 6 of the order table is a `TODO_B01` row. The Save Point search reads loaded `ASavePoint` actors for now. |
| Survival Tick **B03**, Stats **R08** timed effects (stubs) | Player step P5 (meters, blood, stats, effects) | `TODO_B03` rows in the player order table. |
| Spawn R14, Enemy zones B12, Processing B10, Harvest B08, Transport B09, NPC R16 | World steps 5, 7, 8 (rope lines), 9, 10 | `TODO_` rows in the world order table. |

> **Why TODO rows instead of invented save keys:** a save key is "stable forever" (Doc02 19.3). This guide does not invent keys for frameworks that do not exist yet. When one of those frameworks is built, its own guide defines the key, and you fill the key into the row (Step 9). The order is already right.

### 0.3 Decisions this guide made that you should confirm (spec gaps and deviations)

Everything below is a place where the spec was silent, open, or could not be followed literally against the real Save code. All were **approved by the designer on 2026-11-20** (the word PROPOSED in the text is historical). None changes a designer decision that is already marked RESOLVED.

| # | Item | What the guide does | Why |
|---|---|---|---|
| **D1** | **When the save file is read.** Spec 3.4 step 5 reads it "on level-ready". | `loadSlot` runs **before** `OpenLevel`, but one short delay **after the cover is up** (`coverLeadSeconds`, default 0.1 s). So `continueGame` answers Ok at once; an unreadable slot is reported by `GameFlow.LoadFailed` and the state returns to `MainMenu`. The slot screen listens to that message (Step 13.4). The read, the level open and the restore are timed (`Awaken.GameFlow.Dump`). | `loadSlot` is atomic and needs no level. An unreadable slot never leaves the menu, so the "try again / delete / new game" choice (Index A102, ST-08) appears with no half-finished transition. The delay lets the cover draw before the blocking read; B22 (Index A100) asks for the hitch to be measured. The restore order (3.6) is unchanged. |
| **D2** | **P3 and P4 swap inside one player's restore.** Spec lists P3 (spawn at the saved position) before P4 (bag reconciliation). | `beginCharacterRestore` (the database half of P4: character id, world-bag removal) runs **just before** P3. The bag rule's *answer* is identical. | The saved position lives in the Character file. Save only lets you read a Character snapshot after `beginCharacterRestore` has pinned the source (`restorePlayerParticipant` refuses without it). So the position cannot be read before Begin. |
| **D3** | **`startNewGame` needs the chosen difficulty.** Spec 4.1 lists `StartNewGame(SlotName)` only, yet 3.4 step 6 applies the chosen difficulty *before the level opens*, and B13 says only B06 may call `applyChosenDifficulty`. | `startNewGame(slotName, settings)` takes a new `FS_NewGameSettings` (difficulty + Peaceful options). `continueGame` on a never-saved slot reuses the settings given to `startNewGame` for that slot, else defaults (Normal, all meters on). | Without a parameter the menu has no legal way to hand the difficulty over. |
| **D4** | **What a failing restore step does.** The spec says this is OPEN for every step except the bag rule and the missing item definition. | A failed **world** step aborts the load: the cover shows the error, the slot is unloaded, the game returns to the Main Menu. Nothing is written or deleted (R13: "a load failure never overwrites a save file"). A failed **player** step does the same for the local player, and **kicks** a remote guest (the same call `AwakenGameMode::PostLogin` already uses). | It is the only behaviour consistent with "a load failure never overwrites a save". |
| **D5** | **CommonUI.** Spec 0.2 says B06 "drives the CommonUI stack transitions". | B06 owns the state (`E_GameFlowState`), the `onStateChanged` delegate and the four `GameFlow.*` messages. The widgets that push and pop CommonUI layers (B16, B17) listen to those. **No CommonUI module is added to `TheAwaken.Build.cs`.** | Keeps B06 compiling and testable now. B06's public behaviour is exactly what the spec describes; only the *last mile* (the push call) lives in the widget. |
| **D6** | **Two extra commands the spec does not list.** | `returnToMainMenu()` and `notifyMainMenuReady()`. | Without them the state machine can enter `InGame` and never leave it. |
| **D7** | **A Character file that failed its check, or that a newer game wrote.** Save reports `FileRefused` / `FileUnsupported` and says "the host chooses". | By default the player is refused with the Save reason (`CorruptFile` / `SchemaTooNew`) and nothing is overwritten. For `FileRefused` the host can choose **a new character**: `chooseNewCharacterForRefusedFile()` (Step 12), with the dev command `Awaken.GameFlow.ContinueAsNewCharacter` until B17 builds the choice. `FileUnsupported` is always refused (Save itself refuses it at Begin). | Verified in `SaveSubsystem.cpp`: `beginCharacterRestore` with a `FileRefused` plan has no source, so it proceeds as a new character. Without this a refused file dead-ends the slot. `TODO_B17`. |
| **D8** | **Save key of the position participant.** R13 says position is B06's; it names no key. | `Position.Character`, matching `Inventory.Character` and `Equipment.Character`. | Confirm it now: it is **stable forever** once a build ships. |
| **D9** | **What counts as "a building piece overlaps the spot".** Buildings (B01) do not exist yet. | A downward ground trace plus a capsule overlap test on a configurable channel, with **every pawn ignored** (players and NPCs). A trace that starts inside solid geometry is also unusable. When B01 exists this one function can be narrowed to pieces only. | Gives the correct *behaviour* today (never spawn inside solid geometry). Ignoring pawns matters: two co-op players saved close together would otherwise block each other's spot, and an idle NPC would block it too. R13 3.11 says "a building piece", not "a pawn". |
| **D10** | **Message payloads.** Spec section 7 gives each tag its own payload. | One struct per channel: `FS_GameFlowLoadStartedMessage` (slot name, isReload), `FS_GameFlowLoadCompletedMessage` (slot name, usedBackup), `FS_GameFlowEmptyMessage` (ReadyForGameplay, WorldRestored), `FS_GameFlowLoadFailedMessage` (slot name, reason). | A listener (B16, B21) must use the struct of its channel. v1 used one struct for all four, which changed the contract without saying so. |
| **D11** | **The "previous save was loaded" notice (B16 3.6, Index A112).** Spec section 7 lists only the slot name for `LoadCompleted`. | PROPOSED: `LoadCompleted` also carries `usedBackup`, read from Save's `didLastLoadUseBackup()` right after the read. `TODO_B16`: the cover shows the one-time notice. | B16 needs to know when the backup set was loaded, and nothing else tells it. |
| **D12** | **Who sets `InGame`.** B16 3.2 exposes `OnLoadingFinished` for B06 to listen to. | `LoadCompleted` is raised when B06 is done. `InGame` and `ReadyForGameplay` come from `onCoverGone()`, which B16's `OnLoadingFinished` will call (`TODO_B16`). Until B16 exists nothing lifts a cover, so B06 calls `onCoverGone()` itself right after `LoadCompleted`. | The state must not become `InGame` while the cover is still fading. |
| **D13** | **The Main Menu GameMode.** v1 asked you to wire `notifyMainMenuReady` in a Blueprint. | A C++ `AAwakenMainMenuGameMode` (plain `AGameModeBase`, no pawn) calls it in `BeginPlay`. | A forgotten Blueprint node would leave the state at `Loading` and every command answering `Busy`. |

New tags this guide adds, which must go into the Tag Registry (Doc B06 owns them): `GameFlow.WorldRestored` (the spec already says "must be added"), plus PROPOSED `GameFlow.LoadFailed` and the `GameFlow.FailReason.*` family listed in Step 3. New payload fields (D10, D11) go into spec section 7.

### 0.4 The sequence you will build

```
Main Menu                         Game level
---------                         ----------
selectSaveSlot(name)              (levels are different maps; B06 lives in the GameInstance and survives the travel)
startNewGame / continueGame
  1  guards (host, MainMenu state)
  2  state -> Loading, cover up, GameFlow.LoadStarted
  3  Continue: a moment later (D1) read the file with loadSlot; failure -> GameFlow.LoadFailed, back to MainMenu
     New game: the slot is begun now; applyChosenDifficulty
  4  clearAllRestoreMarks, OpenLevel  ---------->  AAwakenGameMode::StartPlay
                                                     5  World restore (order table, Step 9)
                                                        new game: Time, Weather, Progression setup (Step 10)
                                                     6  markWorldRestored, onWorldRestoreFinished
                                                        -> raises GameFlow.WorldRestored, releases held players
                                                     7  Player restore per player (P1..P6, Step 12)
                                                     8  GameFlow.LoadCompleted
                                                     9  the cover is gone (B16 OnLoadingFinished -> onCoverGone)
                                                        state -> InGame, GameFlow.ReadyForGameplay
```

Single-player death: `requestReloadCurrentSlot()` re-enters at step 2 using the already-active slot (spec 3.5).

---

## 1. Files to create (Doc02 20.3 layout)

`00Enums`, `01Structs`, `02Tags` hold one file per category. There is no `03Interfaces` file (B06 owns no interface) and no `04Delegates` file: the one delegate type is declared in `GameFlowSubsystem.h`, exactly as the Save framework does, because UHT only reads headers that contain a `UCLASS`/`USTRUCT`. Dev tools and tests live in `DevTools/` and `Tests/` next to the code, as the Equipment and Inventory frameworks do (B22 3.7).

```
Public/GameFlowSaveSlotFramework/
    00Enums/E_GameFlowSaveSlotFramework.h              (placeholder: fill)
    01Structs/S_GameFlowSaveSlotFramework.h            (placeholder: fill)
    02Tags/T_GameFlowSaveSlotFramework.h               (placeholder: fill)
    GameFlowSubsystem.h                                (placeholder: fill)
    AwakenGameFlowSettings.h                           (new)
    AwakenMainMenuGameMode.h                           (new, D13)
    GameFlowRestoreOrder.h                             (new)
    GameFlowSafeSpot.h                                 (new)
    GameFlowPositionSaveParticipant.h                  (new)

Private/GameFlowSaveSlotFramework/
    02Tags/T_GameFlowSaveSlotFramework.cpp             (placeholder: fill)
    GameFlowSubsystem.cpp                              (placeholder: fill)
    AwakenMainMenuGameMode.cpp                         (new)
    GameFlowRestoreOrder.cpp                           (new)
    GameFlowSafeSpot.cpp                               (new)
    GameFlowPositionSaveParticipant.cpp                (new)
    DevTools/GameFlowDevCommands.cpp                   (new, non-Shipping only)
    DevTools/GameFlowDebugView.cpp                     (new, non-Shipping only)
    Tests/GameFlowFrameworkTests.cpp                   (new)
```

**Shared classes this guide edits** (per your rule that a note names which framework owns each change to a shared class):

| File | Change | Owner |
|---|---|---|
| `AwakenGameMode.h/.cpp` | Replace the three TEMPORARY blocks in `StartPlay`; `onWorldRestoreFinished` raises `GameFlow.WorldRestored`; `beginPlayerRestore` calls B06 | **B06** |
| `AwakenPlayerState.h/.cpp` | Add one default subobject, `UGameFlowPositionSaveParticipant` | **B06** |
| `AwakenPlayerState` (or its Blueprint) | Add `UPlayerInventoryComponent` **if Step 1 finds it missing** | **R01 / B19**, done here only so B06 can be tested |

`TheAwaken.Build.cs` needs **no change**: `GameplayMessageRuntime`, `GameplayTags`, `DeveloperSettings` and `Engine` (for `UGameplayStatics`, `TActorIterator`) are already listed.

---

## Step 1. Check the starting point

Before writing anything, confirm these four facts in your copy of the project. The rest of the guide relies on them.

1. `USaveSubsystem` has the functions listed in section 0.2 (open `SaveFramework/SaveSubsystem.h`; they are all there with "Step 9" / "Step 14" comments).
2. `AAwakenGameMode::StartPlay()` contains three TEMPORARY blocks (Time, Weather, Progression) followed by `onWorldRestoreFinished();`.
3. The project builds clean **before** you start. Make a commit now, so every step below can be reverted on its own.
4. **The PlayerState has an inventory component.** This one the code does *not* give you. `AAwakenPlayerState`'s constructor creates AbilitySystem, CoreVitals, VitalsRegen, SurvivalMeters, Equipment and Identity, and no `UPlayerInventoryComponent`. R01 says the bag lives on the PlayerState (decision D5), and `UPlayerInventoryComponent::findFor()` looks for it there with `FindComponentByClass`.
   * Open your PlayerState Blueprint (the child of `AAwakenPlayerState`). The Components list must show a **Player Inventory Component**.
   * If it is missing, add one. Add it in **one** place only: either the Blueprint, or a C++ default subobject in the `AAwakenPlayerState` constructor (owner R01 / B19). Never both: two components would register the same save key.
   * **Why this matters for B06:** without it, step P5c restores nothing. Save returns Ok for a key with no record, so the log still says "done" and nothing fails. Only a test that brings a bag item back proves it works (manual test 4). The dev command `Awaken.GameFlow.CheckParticipants` (Dev Tools and Testing) prints an ERROR for every expected participant that is missing, this one included.

---

## Step 2. Enums and structs

### 2.1 `Public/GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "E_GameFlowSaveSlotFramework.generated.h"

// Doc B06 5. Drives which CommonUI layer the widgets show. B06 only holds the state; the widgets push and pop the layers (decision D5).
UENUM(BlueprintType)
enum class E_GameFlowState : uint8{
    MainMenu,
    Loading,
    InGame
};

// Which rung of the safe-position ladder a player's spot came from (Doc R13 3.11). Used for the log line and the tests.
UENUM(BlueprintType)
enum class E_GameFlowSpotRung : uint8{
    Saved,
    NearestSavePoint,
    GameStart,
    GameStartNearby,
    Unusable
};
```

### 2.2 `Public/GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"
#include "GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h"
#include "S_GameFlowSaveSlotFramework.generated.h"   // always the last include

// Doc B06 6. The slot this session is working on.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ActiveSlotInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") bool isNewGame = false;   // true: the level's default state stands, no restore (3.4 step 6)
};

// What the New Game screen hands over (decision D3). Doc B13 owns the values; B06 only carries them to applyChosenDifficulty.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NewGameSettings{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") E_Difficulty difficulty = E_Difficulty::Normal;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FS_PeacefulOptions peacefulOptions;
};

// The answer of every B06 command. A refusal carries a tag: GameFlow.FailReason.* or, forwarded unchanged, Save.FailReason.*.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") bool success = false;
    UPROPERTY(BlueprintReadOnly, Category = "GameFlow") FGameplayTag failReasonTag;

    static FS_GameFlowResult ok(){
        FS_GameFlowResult result;
        result.success = true;
        return result;
    }
    static FS_GameFlowResult fail(const FGameplayTag& reason){
        FS_GameFlowResult result;
        result.failReasonTag = reason;
        return result;
    }
};

// The payloads of the GameFlow.* messages (Doc B06 7). One struct per channel (decision D10): a listener uses the struct of its channel.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadStartedMessage{   // GameFlow.LoadStarted
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") bool isReload = false;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadCompletedMessage{   // GameFlow.LoadCompleted
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") bool usedBackup = false;   // PROPOSED (D11): B16 3.6 shows a one-time "previous save loaded" notice
};

// GameFlow.ReadyForGameplay and GameFlow.WorldRestored carry no payload ("---" in spec section 7). A message still needs a struct type.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowEmptyMessage{
    GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GameFlowLoadFailedMessage{   // GameFlow.LoadFailed (PROPOSED)
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FString slotName;
    UPROPERTY(BlueprintReadWrite, Category = "GameFlow") FGameplayTag failReasonTag;
};

// Character-scope snapshot of the player's position (Doc R13 3.4 row "Position and rotation", owner B06).
// Yaw only: a capsule must never be spawned tilted, and the camera pitch is not part of "where the player stands".
USTRUCT()
struct THEAWAKEN_API FS_GameFlowPositionRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FVector location = FVector::ZeroVector;
    UPROPERTY(SaveGame) float yaw = 0.0f;
};

// ---- plain structs (not reflected) ----

// One row of a restore order table (Step 9).
struct FS_GameFlowRestoreStep{
    FString number;   // as written in Doc B06 3.6: "3", "2b", "P5"
    FString label;
    FName saveKey;   // the participant to restore. NAME_None = nothing built yet (a TODO_ row) or a special step
    bool isWorldBags = false;   // World step 11 calls restoreWorldBags instead of a participant
    bool skipWhenBagless = false;   // player step: skipped when the world bag won (Doc R13 3.6)
};

// A Save Point as the nearest-spot search sees it (Step 11).
struct FS_GameFlowSpotCandidate{
    FVector location = FVector::ZeroVector;
    int64 placementOrder = 0;   // the earliest-placed wins a tie (Doc R13 3.11, S1-F25)
};

struct FS_GameFlowSpotResult{
    FVector location = FVector::ZeroVector;
    E_GameFlowSpotRung rung = E_GameFlowSpotRung::Unusable;
    bool found = false;   // false: no rung was usable; location is the game start and the caller logs an error
};

// What the last load cost, in milliseconds (B22 Index A100 asks for the hitch to be measured). Shown by Awaken.GameFlow.Dump and the debug view.
struct FS_GameFlowTimings{
    double loadSlotMs = 0.0;   // the blocking read of the slot (Continue and Reload only)
    double levelOpenMs = 0.0;   // OpenLevel to the GameMode's StartPlay
    double worldRestoreMs = 0.0;   // the World restore, or the new-world setup
    double playerRestoreMs = 0.0;   // the Player restore of every player, added up
    double totalMs = 0.0;   // LoadStarted to LoadCompleted
};
```

> **Why `E_GameFlowSpotRung` and the plain structs are an addition:** the spec's section 5 and 6 list only `E_GameFlowState` and `S_ActiveSlotInfo`. The rest are internal helpers the order table, the safe-spot ladder and the tests need. They add no behaviour to the spec.

---

## Step 3. Gameplay tags

The Tag Registry already lists `GameFlow.LoadStarted`, `GameFlow.LoadCompleted` and `GameFlow.ReadyForGameplay`. **Add** `GameFlow.WorldRestored` (required by the B21 review, B06-B21-2) and the PROPOSED tags below.

### 3.1 `Public/GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h`

```cpp
#pragma once
#include "NativeGameplayTags.h"

// Messages (Doc B06 7). All local on every machine (Doc02 19.2).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadCompleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_ReadyForGameplay);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_WorldRestored);   // PROPOSED, review B06-B21-2
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadFailed);   // PROPOSED: the cover shows the error (Doc B16 3.6)

// Refusal and failure reasons (PROPOSED family). A Save refusal is forwarded as Save.FailReason.*, never re-labelled.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_Busy);   // a load is already running
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_NoActiveSlot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_LevelNotConfigured);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_WorldRestoreFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_PlayerRestoreFailed);
```

### 3.2 `Private/GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.cpp`

```cpp
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadStarted, "GameFlow.LoadStarted", "A load began on this machine: slot name, is it a reload");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadCompleted, "GameFlow.LoadCompleted", "B06 finished its steps: the loading cover may begin to lift");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_ReadyForGameplay, "GameFlow.ReadyForGameplay", "The cover is gone: activate the HUD and push the Gameplay layer");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_WorldRestored, "GameFlow.WorldRestored", "World restore finished (host) or world state received (guest): the environment manager snaps now");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadFailed, "GameFlow.LoadFailed", "A load failed after it began; the payload carries the reason");

UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_NotAuthority, "GameFlow.FailReason.NotAuthority");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_Busy, "GameFlow.FailReason.Busy");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_NoActiveSlot, "GameFlow.FailReason.NoActiveSlot");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_LevelNotConfigured, "GameFlow.FailReason.LevelNotConfigured");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_WorldRestoreFailed, "GameFlow.FailReason.WorldRestoreFailed");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_PlayerRestoreFailed, "GameFlow.FailReason.PlayerRestoreFailed");
```

**Check:** build. Open Project Settings → Gameplay Tags and confirm `GameFlow.*` appears in the tag picker.

---

## Step 4. Settings

Level paths and the safe-position numbers are **data**, not constants (Doc02 19.8). They follow the same pattern as `UAwakenSaveSettings`.

### 4.1 `Public/GameFlowSaveSlotFramework/AwakenGameFlowSettings.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "AwakenGameFlowSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Game Flow"))
class THEAWAKEN_API UAwakenGameFlowSettings : public UDeveloperSettings{
    GENERATED_BODY()
public:
    UAwakenGameFlowSettings(){
        CategoryName = TEXT("Awaken");
        SectionName = TEXT("GameFlow");
    }

    /** The Main Menu level. Its GameMode must NOT be AAwakenGameMode (Step 13). */
    UPROPERTY(Config, EditAnywhere, Category = "Levels") TSoftObjectPtr<UWorld> mainMenuLevel;

    /** The single persistent game level (Doc B06 0.3, confirmed). Opened with a plain OpenLevel while the cover is up (3.3). */
    UPROPERTY(Config, EditAnywhere, Category = "Levels") TSoftObjectPtr<UWorld> gameLevel;

    /** A reload or a return to the menu waits this long for a running save write to finish, then gives up (Save: cancelPendingRequests, then wait). */
    UPROPERTY(Config, EditAnywhere, Category = "Load", meta = (ClampMin = "1", Units = "s")) float saveIdleWaitSeconds = 10.0f;

    /** Continue and Reload put the cover up, wait this long so it can be drawn, and only then do the blocking read of the slot (decision D1). */
    UPROPERTY(Config, EditAnywhere, Category = "Load", meta = (ClampMin = "0", Units = "s")) float coverLeadSeconds = 0.1f;

    // ---- Safe position (Doc R13 3.11). PROPOSED values; they are data. ----
    /** Channel of the downward ground trace. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position") TEnumAsByte<ECollisionChannel> groundTraceChannel = ECC_Visibility;
    /** Channel of the capsule overlap test: a spot is unusable when something that blocks this channel overlaps the pawn there. Every pawn is ignored (decision D9). */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position") TEnumAsByte<ECollisionChannel> overlapChannel = ECC_Pawn;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float spotCapsuleRadius = 34.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float spotCapsuleHalfHeight = 88.0f;
    /** The pawn is placed this far above the ground, so the capsule does not overlap the floor it stands on. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "0", Units = "cm")) float spotClearance = 4.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "0", Units = "cm")) float groundTraceUp = 100.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float groundTraceDown = 2000.0f;
    /** R13 3.11: "SafeRestoreFallbackRadius" (PROPOSED name). How far from a Save Point or the game start a free spot is searched for. */
    UPROPERTY(Config, EditAnywhere, Category = "Safe Position", meta = (ClampMin = "1", Units = "cm")) float safeRestoreFallbackRadius = 500.0f;

    static const UAwakenGameFlowSettings* get(){
        return GetDefault<UAwakenGameFlowSettings>();
    }
};
```

**Check:** build. Project Settings → Awaken → **Game Flow** appears. **Set `mainMenuLevel` and `gameLevel` now** (the game level is your `TestMap` for the first tests; the menu level can stay empty until you have one, Step 13 explains what happens).

---

## Step 5. `UGameFlowSubsystem`: the header and the commands

Doc B06 section 2: a `UGameInstanceSubsystem`, because the active slot must survive the Main-Menu-to-Game-Level transition, the one transition that destroys every level-scoped actor. It is the same reasoning the Save subsystem and the Session Handshake subsystem already use.

### 5.1 `Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h` (complete)

Write the whole header now. Steps 6 to 12 fill in the `.cpp` bodies; the header does not change again.

```cpp
// Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"   // FS_CharacterRestorePlan
#include "GameFlowSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenGameFlow, Log, All);   // Doc B22 3.9 names the category LogAwakenGameFlow

/** Blueprint mirror of the state. The loading and menu widgets (Doc B16, B17) bind to it to push and pop their CommonUI layers (decision D5).
 *  Declared here, not in 04Delegates: UHT only reads headers that contain UCLASS, USTRUCT or similar. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FD_GameFlowStateChanged, E_GameFlowState, oldState, E_GameFlowState, newState);

class AAwakenGameMode;
class APlayerController;
class UDifficultySubsystem;
class UGameplayMessageSubsystem;
class USaveSubsystem;

UCLASS()
class THEAWAKEN_API UGameFlowSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "GameFlow") FD_GameFlowStateChanged onStateChanged;

    // ---- Commands the menus call (Doc B06 4.1). Host or offline only: a client gets NotAuthority. ----
    /** 3.1: stores the name and does nothing else. Selection and commitment are separate steps. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void selectSaveSlot(const FString& slotName);
    /** 3.4 with no Load(). Accepted only for a slot with no files (S1-F06); otherwise Save.FailReason.SlotNotEmpty. Decision D3: takes the chosen difficulty. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult startNewGame(const FString& slotName, const FS_NewGameSettings& settings);
    /** 3.4 including Load() and the full restore. A never-saved slot starts the opening state, exactly as startNewGame does.
     *  Decision D1: answers Ok at once. If the slot cannot be read, GameFlow.LoadFailed is raised and the state returns to MainMenu. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult continueGame(const FString& slotName);
    /** 3.5: the function Doc B02 calls on a single-player death (0.3 reconciliation). Uses the active slot. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult requestReloadCurrentSlot();
    /** 3.1: called only after the confirmation of Doc B17 that names the slot. B06 cannot check that the confirmation happened. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult deleteSlot(const FString& slotName);
    /** Decision D6, not in 4.1. Quit to the Main Menu from the Exit entry of the tablet's Settings page (was: the pause menu). No warning about unsaved progress (3.9, Index A50). */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult returnToMainMenu(bool leaveAnyway = false);
    /** Doc B20 Step 16. Invalid tag = the host or offline player may leave now. Otherwise the refusal: NotAuthority, Busy, or Save.FailReason.SaveInProgress. Changes nothing. */
    FGameplayTag canReturnToMainMenu(bool leaveAnyway) const;
    // ---- Doc B20 Step 12: the guest's side of a join. A guest never loads a slot, so it has its own three commands. ----
    /** The guest's join is going to travel: MainMenu to Loading. The cover (B16, reason JoinSession) is shown by the session. */
    FS_GameFlowResult beginGuestJoin();
    /** B16's Loading.Finished for the JoinSession cover arrived: Loading to InGame, then GameFlow.ReadyForGameplay on this machine. */
    void completeGuestJoin();
    /** The guest leaves (by choice, kicked, or the host ended the session): Loading, then the Main Menu level. No cover (B16 3.7 hides the switch). */
    FS_GameFlowResult leaveAsGuest();
    /** Decision D6. The Main Menu GameMode calls it from BeginPlay: the menu level is up, the state is MainMenu. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void notifyMainMenuReady();
    /** Decision D7. The host's choice for a Character file that failed its check: start this player as a new character. Valid for the next load only.
     *  Doc B17 calls it from the choice dialogue (TODO_B17); until then the dev command Awaken.GameFlow.ContinueAsNewCharacter does. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void chooseNewCharacterForRefusedFile();

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    E_GameFlowState getState() const{
        return state;
    }
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    FS_ActiveSlotInfo getActiveSlot() const{
        return activeSlot;
    }
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    FString getSelectedSlotName() const{
        return selectedSlotName;
    }
    bool isLoadAborted() const{
        return loadAborted;
    }
    /** The ordered events of the last load: W2, W3 ..., WorldRestored, P2, P4, P3 ..., LoadCompleted, CoverGone, ReadyForGameplay. Used by the tests and Awaken.GameFlow.Trace. */
    const TArray<FString>& getLoadTrace() const{
        return loadTrace;
    }
    const FS_GameFlowTimings& getLastTimings() const{
        return timings;
    }

    // ---- Called by the GameMode (Doc B19 4). Not Blueprint: only AAwakenGameMode calls them. ----
    /** The game level is up and every GameState component has begun play (AAwakenGameMode::StartPlay). Runs the World restore. */
    void onGameLevelReady(AAwakenGameMode* gameMode);
    /** From inside AAwakenGameMode::onWorldRestoreFinished, before the held players are released (review B06-B21-2). */
    void raiseWorldRestored();
    /** Player restore P1 to P6 for one player (Step 12). */
    FS_GameFlowResult restorePlayer(AAwakenGameMode* gameMode, APlayerController* controller);
    /** A load failed after it began (decision D4). reopenMenu is false only when the level is still the Main Menu. */
    void failLoad(const FGameplayTag& reason, bool reopenMenu);

    // ---- Called by the loading screen (Doc B16 3.2) ----
    /** The cover is fully gone. Doc B16's `Loading.Finished` message calls this (SIM-LOAD-001). Sets InGame and raises ReadyForGameplay (decision D12). */
    void onCoverGone();

#if !UE_BUILD_SHIPPING
    /** Dev only (Awaken.GameFlow.FailStep): the next restore fails when it reaches the step with this number ("6", "P5c"). Empty = off. */
    void setDevFailStep(const FString& stepNumber);
#endif

private:
    friend class FGameFlowMissingProgressionRecordTest;   // Awaken.GameFlow.MissingProgressionRecord runs the real runWorldRestoreSteps
    // ---- Authority, services, messages ----
    bool isHostOrOffline() const;
    USaveSubsystem* getSave() const;
    UDifficultySubsystem* getDifficulty() const;
    UGameplayMessageSubsystem* getMessages() const;
    void raiseLoadStarted() const;
    void raiseLoadCompleted() const;
    void raiseReadyForGameplay() const;
    void raiseLoadFailed(const FGameplayTag& reason) const;
    void setState(E_GameFlowState newState);
    void addTrace(const FString& entry);

    // ---- The cover of Doc B16 (SIM-LOAD-001/002). One small adapter around ULoadingScreenSubsystem (Step 6). ----
    void showCover(const TCHAR* reasonTag);
    void openCoverGate(const TCHAR* gateTag);
    void failCover(const FGameplayTag& reason);

    // ---- Transition (Steps 7 and 8) ----
    FS_GameFlowResult checkCanBegin() const;
    void beginLoad(bool isReload);
    void readSlotThenTravel(bool reopenMenuOnFailure);
    FS_GameFlowResult beginLevelTransition();   // Doc B06 4.1, internal: the 3.3 load strategy
    void runAfterCoverLead(TFunction<void()> thenDo);
    void whenSaveIsIdle(TFunction<void()> thenDo);
    void openMainMenuLevel();
    void tryCompleteLoad();

    // ---- Restore (Steps 9, 10 and 12) ----
    void applySaveDataToWorld(AAwakenGameMode* gameMode);   // Doc B06 4.1, internal: the 3.6 restore order
    bool runNewWorldSetup(AAwakenGameMode* gameMode);
    bool runWorldRestoreSteps();
    FS_GameFlowResult runPlayerRestore(AAwakenGameMode* gameMode, APlayerController* controller, const FS_CharacterRestorePlan& plan);

    // ---- State ----
    E_GameFlowState state = E_GameFlowState::MainMenu;
    FS_ActiveSlotInfo activeSlot;
    FString selectedSlotName;
    FS_NewGameSettings newGameSettings;
    FString newGameSettingsSlot;   // the slot newGameSettings belong to (decision D3)
    bool loadIsReload = false;
    bool worldRestoreDone = false;
    bool localPlayerRestored = false;
    bool loadCompleteRaised = false;   // LoadCompleted went out; only then may onCoverGone set InGame
    bool loadAborted = false;   // failLoad ran: nothing after it may complete the load
    bool usedBackup = false;   // the last read loaded the backup set (decision D11)
    bool refusedFileUsesNewCharacter = false;   // decision D7: valid for the next load only
    float waitedForSaveSeconds = 0.0f;
    FTSTicker::FDelegateHandle saveIdleTicker;
    FTSTicker::FDelegateHandle deferredTicker;

    // ---- Measurement and trace (B22 Index A100) ----
    TArray<FString> loadTrace;
    FS_GameFlowTimings timings;
    double loadStartSeconds = 0.0;
    double levelOpenStartSeconds = 0.0;   // 0 = no level open is being timed (the dev path)

#if !UE_BUILD_SHIPPING
    FString devFailStep;
#endif
};
```

### 5.2 `Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp`: the first part

This file grows over the next steps. Start it with the includes (all of them, now) and the first functions.

```cpp
// Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "GameFramework/GameplayMessageSubsystem.h"   // GameplayMessageRuntime plugin
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"

#if !UE_BUILD_SHIPPING
#include "Components/BoxComponent.h"
#include "HAL/IConsoleManager.h"
#endif

DEFINE_LOG_CATEGORY(LogAwakenGameFlow);

#if !UE_BUILD_SHIPPING
// Non-shipping only. Lets you press Play in the game level with no slot, as you do today (Step 13.2). 0 = a strict flow: no slot means no game.
static TAutoConsoleVariable<int32> cvarDevNewWorldWithoutSlot(
    TEXT("Awaken.GameFlow.DevNewWorldWithoutSlot"), 1,
    TEXT("Non-shipping: a game level opened with no slot starts a new world with no slot, as before Doc B06 existed. Saving then refuses with NoActiveSlot."));

// Non-shipping only. The situation most likely to break a restore (R13 3.11): the saved spot is blocked. 1 = at the next player restore a solid box
// appears on the saved spot, so the ladder has to fall back to the nearest Save Point or the game start.
static TAutoConsoleVariable<int32> cvarDevBlockSavedSpot(
    TEXT("Awaken.GameFlow.DevBlockSavedSpot"), 0,
    TEXT("Non-shipping: 1 = a solid box is placed on a returning player's saved spot before it is tested."));

namespace{
    void spawnDevBlocker(UWorld* world, const FVector& location){
        AActor* blocker = world != nullptr ? world->SpawnActor<AActor>(location, FRotator::ZeroRotator) : nullptr;
        if(blocker == nullptr){
            return;
        }
        UBoxComponent* box = NewObject<UBoxComponent>(blocker);
        box->SetBoxExtent(FVector(100.0, 100.0, 250.0));   // tall enough to contain the trace start of the ground test
        box->SetCollisionProfileName(TEXT("BlockAll"));
        blocker->SetRootComponent(box);
        box->RegisterComponent();
        box->SetWorldLocation(location);
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevBlockSavedSpot: a solid box was placed at %s."), *location.ToString());
    }
}
#endif

void UGameFlowSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // The three services B06 calls on every load exist before B06 does (same pattern as USaveSubsystem::Initialize).
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    collection.InitializeDependency<USaveSubsystem>();
    collection.InitializeDependency<UDifficultySubsystem>();
}

void UGameFlowSubsystem::Deinitialize(){
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    saveIdleTicker.Reset();
    deferredTicker.Reset();
    Super::Deinitialize();
}

// ---- Authority, services, messages -----------------------------------------------------------------------------------

bool UGameFlowSubsystem::isHostOrOffline() const{
    const UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    return world != nullptr && world->GetNetMode() != NM_Client;   // Doc00 5.1: offline = local authority
}

USaveSubsystem* UGameFlowSubsystem::getSave() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
}

UDifficultySubsystem* UGameFlowSubsystem::getDifficulty() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr;
}

UGameplayMessageSubsystem* UGameFlowSubsystem::getMessages() const{
    // Through the game instance, not UGameplayMessageSubsystem::Get(this): that needs a world, and a message can be raised in the middle of a level travel.
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

// One raise function per channel, each with its own payload struct (decision D10). All are local on every machine (Doc02 19.2).
void UGameFlowSubsystem::raiseLoadStarted() const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadStartedMessage message;
    message.slotName = activeSlot.slotName;
    message.isReload = loadIsReload;
    messages->BroadcastMessage(T_GameFlow_LoadStarted, message);
}

void UGameFlowSubsystem::raiseLoadCompleted() const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadCompletedMessage message;
    message.slotName = activeSlot.slotName;
    message.usedBackup = usedBackup;
    messages->BroadcastMessage(T_GameFlow_LoadCompleted, message);
}

void UGameFlowSubsystem::raiseReadyForGameplay() const{
    if(UGameplayMessageSubsystem* messages = getMessages()){
        messages->BroadcastMessage(T_GameFlow_ReadyForGameplay, FS_GameFlowEmptyMessage());
    }
}

void UGameFlowSubsystem::raiseWorldRestored(){
    // Local on the host. A guest raises the same tag where Loading.Gate.WorldStateReceived opens (Doc B20 3.4 step 7): TODO_B20.
    if(UGameplayMessageSubsystem* messages = getMessages()){
        messages->BroadcastMessage(T_GameFlow_WorldRestored, FS_GameFlowEmptyMessage());
    }
    addTrace(TEXT("WorldRestored"));
}

void UGameFlowSubsystem::raiseLoadFailed(const FGameplayTag& reason) const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadFailedMessage message;
    message.slotName = activeSlot.slotName;
    message.failReasonTag = reason;
    messages->BroadcastMessage(T_GameFlow_LoadFailed, message);
}

void UGameFlowSubsystem::setState(E_GameFlowState newState){
    if(state == newState){
        return;
    }
    const E_GameFlowState oldState = state;
    state = newState;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("State: %s -> %s"), *UEnum::GetValueAsString(oldState), *UEnum::GetValueAsString(newState));
    onStateChanged.Broadcast(oldState, newState);
}

void UGameFlowSubsystem::addTrace(const FString& entry){
    loadTrace.Add(entry);
}

#if !UE_BUILD_SHIPPING
void UGameFlowSubsystem::setDevFailStep(const FString& stepNumber){
    devFailStep = stepNumber;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("DevFailStep: %s"), stepNumber.IsEmpty() ? TEXT("off") : *stepNumber);
}
#endif
```

### 5.3 The commands (add to `GameFlowSubsystem.cpp`)

```cpp
// ---- Commands (Doc B06 4.1) ------------------------------------------------------------------------------------------

void UGameFlowSubsystem::selectSaveSlot(const FString& slotName){
    // 3.1: a player backing out of the slot screen has triggered nothing irreversible.
    selectedSlotName = slotName;
}

FS_GameFlowResult UGameFlowSubsystem::checkCanBegin() const{
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    // Only from the Main Menu. A second command during a load, or from inside the game, is refused.
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::startNewGame(const FString& slotName, const FS_NewGameSettings& settings){
    const FS_GameFlowResult guard = checkCanBegin();
    if(!guard.success){
        return guard;
    }
    USaveSubsystem* save = getSave();

    // 3.4 step 2 (designer-approved, S1-F06): a new game is accepted only for a slot with no files.
    // To reuse an occupied slot the player deletes it first (deleteSlot, after a confirmation that names the slot).
    if(save->slotHasFiles(slotName)){
        return FS_GameFlowResult::fail(T_Save_FailReason_SlotNotEmpty);
    }
    const FS_SaveResult begun = save->beginNewWorld(slotName);   // also checks the slot name and that no write is running
    if(!begun.success){
        return FS_GameFlowResult::fail(begun.failReasonTag);
    }

    selectedSlotName = slotName;
    activeSlot.slotName = slotName;
    activeSlot.isNewGame = true;
    newGameSettings = settings;
    newGameSettingsSlot = slotName;
    beginLoad(false);
    return beginLevelTransition();   // nothing to read: the slot is empty
}

FS_GameFlowResult UGameFlowSubsystem::continueGame(const FString& slotName){
    const FS_GameFlowResult guard = checkCanBegin();
    if(!guard.success){
        return guard;
    }

    // Decision D1. Nothing is read yet. The cover goes up first; the blocking read of the slot comes a moment later (readSlotThenTravel),
    // so the player sees the cover instead of a frozen menu. A slot that cannot be read ends in GameFlow.LoadFailed, not in a refusal here.
    selectedSlotName = slotName;
    activeSlot.slotName = slotName;
    activeSlot.isNewGame = false;   // decided after the read
    beginLoad(false);
    runAfterCoverLead([this](){
        readSlotThenTravel(false);   // the level is still the menu
    });
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::requestReloadCurrentSlot(){
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    if(activeSlot.slotName.IsEmpty()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NoActiveSlot);
    }
    if(state == E_GameFlowState::Loading){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    // 3.5: re-enters the same sequence with the already-active slot. The file is read once no write is running and the cover has had a moment to draw.
    beginLoad(true);
    whenSaveIsIdle([this](){
        runAfterCoverLead([this](){
            readSlotThenTravel(true);   // the level is the game level: a failure goes back to the menu
        });
    });
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::deleteSlot(const FString& slotName){
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    // 3.1: Doc B17 shows the confirmation that names the slot BEFORE it calls this. Nothing is ever deleted automatically (R13 3.11).
    const FS_SaveResult deleted = getSave()->deleteSlot(slotName);
    if(!deleted.success){
        return FS_GameFlowResult::fail(deleted.failReasonTag);
    }
    if(activeSlot.slotName == slotName){
        activeSlot = FS_ActiveSlotInfo();
    }
    if(selectedSlotName == slotName){
        selectedSlotName.Reset();
    }
    if(newGameSettingsSlot == slotName){
        newGameSettingsSlot.Reset();
    }
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::chooseNewCharacterForRefusedFile(){
    refusedFileUsesNewCharacter = true;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("The host chose a new character for a refused Character file (next load only)."));
}
```

**Check:** build (it will not link yet: the transition functions come next).

---

## Step 6. The cover adapter (Doc B16, built; rewritten Dec 18, 2026 from the code)

B16 (`ULoadingScreenSubsystem`) exists now, and this step was rewritten to the code as it is in the project (SIM-LOAD-001, SIM-LOAD-002). The three small functions are no longer stubs: `showCover` calls `showLoading`, `openCoverGate` calls `openGate`, `failCover` calls `failLoading`. B06 also **listens** to B16's four messages (`Loading.Finished`, `Loading.Failed`, `Loading.RetryRequested`, `Loading.ReturnToMenuRequested`) and completes the load on `Loading.Finished` instead of calling `onCoverGone` itself. With no loading screen (a dedicated server, or a reason with no cover) B06 completes at once, as before. The `TODO_B16` markers in the earlier steps are all closed.

`Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp`, the cover section:

```cpp
// ---- The cover (Doc B16, SIM-LOAD-001/002) ---------------------------------------------------------------------------------
// B06 shows B16's cover for its own loads, opens the gates it owns (SaveRestored, PawnReady, CharacterRestored) and completes the load on
// Loading.Finished. With no loading screen (a dedicated server, or a reason with no cover) B06 completes at once, as before.

ULoadingScreenSubsystem* UGameFlowSubsystem::getLoading() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
}

void UGameFlowSubsystem::showCover(const TCHAR* reasonTag){
    coverReason = FGameplayTag::RequestGameplayTag(FName(reasonTag), false);
    coverFinished = false;
    coverShown = false;
    if(ULoadingScreenSubsystem* loading = getLoading()){
        loading->showLoading(coverReason);
        coverShown = loading->isLoading();
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Cover up (%s)%s."), reasonTag, coverShown ? TEXT("") : TEXT(": no cover for this reason, the load completes on its own"));
}

void UGameFlowSubsystem::openCoverGate(const TCHAR* gateTag){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Gate open: %s"), gateTag);
    addTrace(FString::Printf(TEXT("Gate:%s"), gateTag));
    if(coverShown){
        if(ULoadingScreenSubsystem* loading = getLoading()){
            loading->openGate(FGameplayTag::RequestGameplayTag(FName(gateTag), false));
        }
    }
}

void UGameFlowSubsystem::failCover(const FGameplayTag& reason){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Cover error: %s"), *reason.ToString());
    ULoadingScreenSubsystem* loading = coverShown ? getLoading() : nullptr;
    // B16's own failure (a gate timeout) reaches failLoad through onLoadingFailed: the dialogue is already up, so it is not raised twice.
    if(loading != nullptr && loading->isLoading() && loading->getState().phase != E_LoadingPhase::Failed){
        loading->failLoading(coverReason, reason);
    }
}

void UGameFlowSubsystem::registerLoadingListeners(){
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    // Game instance scope on both sides: the router and this subsystem live as long as each other, so the object form is not needed.
    const TWeakObjectPtr<UGameFlowSubsystem> weakThis(this);
    loadingFinishedHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_Finished, [weakThis](FGameplayTag, const FS_LoadingMessage&){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingFinished(); }
    });
    loadingFailedHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_Failed, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingFailed(message.reason, message.failCode); }
    });
    loadingRetryHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_RetryRequested, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingRetryRequested(message.reason); }
    });
    loadingReturnHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_ReturnToMenuRequested, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingReturnToMenuRequested(message.reason); }
    });
}

void UGameFlowSubsystem::unregisterLoadingListeners(){
    loadingFinishedHandle.Unregister();
    loadingFailedHandle.Unregister();
    loadingRetryHandle.Unregister();
    loadingReturnHandle.Unregister();
}

void UGameFlowSubsystem::onLoadingFinished(){
    coverFinished = true;
    if(state == E_GameFlowState::Loading && loadCompleteRaised && !loadAborted){
        onCoverGone();
    }
}

void UGameFlowSubsystem::onLoadingFailed(const FGameplayTag& reason, const FGameplayTag& failCode){
    // B16 failed B06's own cover (a gate that never opened: SIM-LOAD-001 (c), a load that used to wait forever). B06 fails the load the
    // normal way; B16's dialogue stays up and its two buttons come back here.
    if(!coverShown || reason != coverReason || state != E_GameFlowState::Loading || loadAborted || loadCompleteRaised){
        return;
    }
    failLoad(failCode.IsValid() ? failCode : T_GameFlow_FailReason_PlayerRestoreFailed.GetTag(), false);
}

void UGameFlowSubsystem::onLoadingRetryRequested(const FGameplayTag& reason){
    // A guest's join is repeated through Doc B20, which has no retry entry yet: Try Again for a join goes back to the menu.
    if(reason == T_Loading_Reason_JoinSession.GetTag() || retrySlotName.IsEmpty() || !isHostOrOffline()){
        UE_LOG(LogAwakenGameFlow, Log, TEXT("Try Again for %s: nothing to repeat here, returning to the Main Menu."), *reason.ToString());
        onLoadingReturnToMenuRequested(reason);
        return;
    }
    const FString slot = retrySlotName;
    retrySlotName.Reset();
    if(state != E_GameFlowState::MainMenu){
        setState(E_GameFlowState::MainMenu);   // failLoad left the flow ready for a new request; make sure of it
    }
    // Continue also covers a new game whose first load failed: a slot with no files continues as a new world (R13 3.8).
    const FS_GameFlowResult result = continueGame(slot);
    if(!result.success){
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("Try Again for slot '%s' was refused (%s): returning to the Main Menu."), *slot, *result.failReasonTag.ToString());
        onLoadingReturnToMenuRequested(reason);
    }
}

void UGameFlowSubsystem::onLoadingReturnToMenuRequested(const FGameplayTag& reason){
    retrySlotName.Reset();
    if(!isHostOrOffline()){
        leaveAsGuest();   // Doc B20: a guest goes offline and opens the menu; B16's cover waits for the menu map
        return;
    }
    if(USaveSubsystem* save = getSave()){
        save->clearAllRestoreMarks();
        save->unloadSlot();
    }
    activeSlot = FS_ActiveSlotInfo();
    setState(E_GameFlowState::Loading);   // the menu GameMode calls notifyMainMenuReady
    openMainMenuLevel();
}
```

What the new members mean (all in `GameFlowSubsystem.h`):

| Member | What it is |
| --- | --- |
| `coverShown` | B16 accepted the cover: the load completes on `Loading.Finished`, not at once |
| `coverFinished` | `Loading.Finished` arrived for the current cover |
| `retrySlotName` | the slot of the last failed load, for B16's Try Again |
| `registerLoadingListeners` / `unregisterLoadingListeners` | the four listeners, registered with a weak pointer (SIM-AI-001) |
| `onLoadingFailed` | B16 failed B06's own cover (a gate that never opened): B06 fails the load the normal way and B16's dialogue stays up |
| `onLoadingRetryRequested` | Try Again repeats `continueGame` for the same slot; a guest's join has no retry and goes back to the menu |
| `onLoadingReturnToMenuRequested` | a host clears the restore marks, unloads the slot and opens the Main Menu; a guest calls `leaveAsGuest` |

The gates B06 opens (B16 3.3), and where:

| Gate | Opened in | Step |
|---|---|---|
| `Loading.Gate.SaveRestored` | end of the World restore, or of the new-world setup (S1-F07, S1-F13) | 9 |
| `Loading.Gate.PawnReady` | local player: pawn spawned and possessed, bag reconciliation done | 12 |
| `Loading.Gate.CharacterRestored` | local player: P5 finished and the player is marked restored (S1-F07) | 12 |
| `Loading.Gate.MapLoaded`, `GroundReady`, `WorldStateReceived`, `SleepSkipDone` | **not B06.** B16 and B05/B20 open them | none |

---

## Step 7. The level transition

Spec 3.3 picks **blocking plus cover** (a plain `OpenLevel`) and says an async upgrade later "is a contained change to `BeginLevelTransition()` internals". That is exactly why `beginLevelTransition` is its own function.

### 7.1 `beginLoad`, the read, the travel, and the menu

```cpp
// ---- Transition (Doc B06 3.3 to 3.5) -----------------------------------------------------------------------------------

void UGameFlowSubsystem::beginLoad(bool isReload){
    loadIsReload = isReload;
    worldRestoreDone = false;
    localPlayerRestored = false;
    loadCompleteRaised = false;
    loadAborted = false;
    usedBackup = false;
    loadTrace.Reset();
    timings = FS_GameFlowTimings();
    loadStartSeconds = FPlatformTime::Seconds();
    levelOpenStartSeconds = 0.0;

    // 3.4 step 3: the Loading layer replaces whatever was on top, Menu or Gameplay alike (3.5). The widgets listen to onStateChanged.
    setState(E_GameFlowState::Loading);
    showCover(isReload ? TEXT("Loading.Reason.ReloadSave") : TEXT("Loading.Reason.MenuToWorld"));
    raiseLoadStarted();
    addTrace(TEXT("LoadStarted"));
}

// Decision D1: the cover is up, a moment has passed, and only now does the blocking read run.
void UGameFlowSubsystem::runAfterCoverLead(TFunction<void()> thenDo){
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    const float lead = UAwakenGameFlowSettings::get()->coverLeadSeconds;
    deferredTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, thenDo](float){
        deferredTicker.Reset();
        thenDo();
        return false;   // one shot
    }), lead);
}

void UGameFlowSubsystem::readSlotThenTravel(bool reopenMenuOnFailure){
    USaveSubsystem* save = getSave();

    // A slot that was never saved has no files. Continue and Reload then start the opening state, exactly as startNewGame does (R13 3.8, Index A93).
    const bool neverSaved = !save->slotHasFiles(activeSlot.slotName);

    const double readStartSeconds = FPlatformTime::Seconds();
    const FS_SaveResult loaded = save->loadSlot(activeSlot.slotName);   // atomic; for a never-saved slot it calls beginNewWorld itself
    timings.loadSlotMs = (FPlatformTime::Seconds() - readStartSeconds) * 1000.0;
    if(!loaded.success){
        // SlotUnreadable, ManifestInvalid and so on. The state returns to MainMenu and GameFlow.LoadFailed carries the reason; the slot screen
        // offers: try again, delete this slot, start a new game (Index A102, ST-08). Nothing was changed on disk.
        failLoad(loaded.failReasonTag, reopenMenuOnFailure);
        return;
    }
    usedBackup = save->didLastLoadUseBackup();   // decision D11: the cover shows the one-time notice (B16 3.6)
    activeSlot.isNewGame = neverSaved;
    addTrace(TEXT("SlotRead"));

    if(neverSaved){
        if(loadIsReload){
            // A death before the first save restarts at the opening state. The world keeps the difficulty it has.
            if(const UDifficultySubsystem* difficulty = getDifficulty()){
                newGameSettings.difficulty = difficulty->getDifficulty();
                newGameSettings.peacefulOptions = difficulty->getPeacefulOptions();
                newGameSettingsSlot = activeSlot.slotName;
            }
        }else if(newGameSettingsSlot != activeSlot.slotName){
            // The slot exists but the app was restarted before it was ever saved: the difficulty that was chosen is gone (decision D3).
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("Slot '%s' was never saved and no new-game settings are known: Normal, all meters on."), *activeSlot.slotName);
            newGameSettings = FS_NewGameSettings();
            newGameSettingsSlot = activeSlot.slotName;
        }
    }
    beginLevelTransition();
}

FS_GameFlowResult UGameFlowSubsystem::beginLevelTransition(){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world == nullptr || settings->gameLevel.IsNull()){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("gameLevel is not set: Project Settings > Awaken > Game Flow."));
        failLoad(T_GameFlow_FailReason_LevelNotConfigured, false);   // the level is still the menu
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_LevelNotConfigured);
    }

    // PlayerStates are recreated on a level change and Save's restore marks live longer than a level (SaveSubsystem.h): every level change clears them.
    getSave()->clearAllRestoreMarks();

    // New game (and Continue of a never-saved slot): the chosen difficulty is the FIRST setup step, before the level opens (3.4 step 6, S1-F13).
    // No GameState exists yet; the Difficulty carrier takes the value at GameState begin play. SaveRestored fires after this.
    if(activeSlot.isNewGame){
        if(UDifficultySubsystem* difficulty = getDifficulty()){
            difficulty->applyChosenDifficulty(newGameSettings.difficulty, newGameSettings.peacefulOptions);
        }
    }

    // 3.3: blocking plus cover. The cover hides the hitch. Upgrading to async touches only this function.
    levelOpenStartSeconds = FPlatformTime::Seconds();
    UGameplayStatics::OpenLevelBySoftObjectPtr(world, settings->gameLevel);
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::whenSaveIsIdle(TFunction<void()> thenDo){
    USaveSubsystem* save = getSave();
    if(save == nullptr || !save->hasPendingSaves()){
        thenDo();
        return;
    }
    // SaveSubsystem.h: the slot changes refuse with SaveInProgress while a write runs. Drop what is only waiting, let the running write finish, then go on.
    save->cancelPendingRequests();
    waitedForSaveSeconds = 0.0f;
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    saveIdleTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, thenDo](float deltaTime){
        USaveSubsystem* currentSave = getSave();
        if(currentSave == nullptr || !currentSave->hasPendingSaves()){
            saveIdleTicker.Reset();
            thenDo();
            return false;   // stop ticking
        }
        waitedForSaveSeconds += deltaTime;
        if(waitedForSaveSeconds >= UAwakenGameFlowSettings::get()->saveIdleWaitSeconds){
            saveIdleTicker.Reset();
            failLoad(T_Save_FailReason_SaveInProgress, true);
            return false;
        }
        return true;
    }));
}

FS_GameFlowResult UGameFlowSubsystem::returnToMainMenu(){
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);   // a guest leaves through Doc B20
    }
    if(state != E_GameFlowState::InGame){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    USaveSubsystem* save = getSave();
    // Quitting loses the unsaved progress with no warning (3.9, Index A50). A save that is being written is the one thing worth waiting for.
    // TODO_B20: the host's "cancel leave / leave anyway" choice when saves are pending (ST-07).
    if(save->hasPendingSaves()){
        return FS_GameFlowResult::fail(T_Save_FailReason_SaveInProgress);
    }
    save->unloadSlot();
    save->clearAllRestoreMarks();
    activeSlot = FS_ActiveSlotInfo();
    setState(E_GameFlowState::Loading);
    showCover(TEXT("Loading.Reason.WorldToMenu"));
    openMainMenuLevel();
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::openMainMenuLevel(){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world == nullptr || settings->mainMenuLevel.IsNull()){
        // Not configured yet (you may have no menu level in the first tests): stay where we are and say so.
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("mainMenuLevel is not set (Project Settings > Awaken > Game Flow): the menu cannot be opened."));
        setState(E_GameFlowState::MainMenu);
        return;
    }
    // The state stays Loading until the menu GameMode calls notifyMainMenuReady (Step 13.3).
    UGameplayStatics::OpenLevelBySoftObjectPtr(world, settings->mainMenuLevel);
}

void UGameFlowSubsystem::notifyMainMenuReady(){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("The Main Menu is ready."));
    setState(E_GameFlowState::MainMenu);
}
```

> **Verify in your build:** `UGameplayStatics::OpenLevelBySoftObjectPtr` to the **same** map you are in (the reload after a death, when the game level is already open) should perform a full reload. Manual test 9 checks it. If your engine build short-circuits it, add the option string `"?restart"` to the call.

---

## Step 8. Completion and failure

When both halves are done, the world restore and the **local** player's restore, B06 is finished: it raises `GameFlow.LoadCompleted`. The state becomes `InGame` only when the cover is gone (decision D12).

```cpp
// ---- Completion and failure (decisions D4, D12) --------------------------------------------------------------------------

void UGameFlowSubsystem::tryCompleteLoad(){
    if(state != E_GameFlowState::Loading || loadAborted || loadCompleteRaised || !worldRestoreDone || !localPlayerRestored){
        return;
    }
    loadCompleteRaised = true;
    refusedFileUsesNewCharacter = false;   // the host's choice was for this load only (decision D7)
    timings.totalMs = (FPlatformTime::Seconds() - loadStartSeconds) * 1000.0;
    raiseLoadCompleted();   // 3.4 step 7: the cover may begin to lift. It carries usedBackup (D11)
    addTrace(TEXT("LoadCompleted"));

    // B16 lifts the cover when every gate for the reason is open; its Loading.Finished message then calls onCoverGone (SIM-LOAD-001).
    // Nothing lifts a cover until B16 exists, so B06 calls it at once.
    onCoverGone();
}

void UGameFlowSubsystem::onCoverGone(){
    if(state != E_GameFlowState::Loading || loadAborted || !loadCompleteRaised){
        return;   // the cover can only be gone after B06 finished, and never after a failure
    }
    addTrace(TEXT("CoverGone"));
    setState(E_GameFlowState::InGame);   // the Loading layer pops and the Gameplay layer is pushed (3.4 step 7)
    raiseReadyForGameplay();
    addTrace(TEXT("ReadyForGameplay"));
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Load timings: read %.1f ms, level open %.1f ms, world restore %.1f ms, player restore %.1f ms, total %.1f ms."),
        timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs);
}

void UGameFlowSubsystem::failLoad(const FGameplayTag& reason, bool reopenMenu){
    UE_LOG(LogAwakenGameFlow, Error, TEXT("Load failed: %s. Nothing was written or deleted."), *reason.ToString());
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    saveIdleTicker.Reset();
    deferredTicker.Reset();
    loadAborted = true;
    refusedFileUsesNewCharacter = false;
    addTrace(FString::Printf(TEXT("LoadFailed:%s"), *reason.ToString()));
    raiseLoadFailed(reason);   // before activeSlot is cleared: the payload carries the slot name
    failCover(reason);

    if(USaveSubsystem* save = getSave()){
        save->clearAllRestoreMarks();
        save->unloadSlot();   // SaveSubsystem.h: "B06's failLoad calls it". A running write is never interrupted: unloadSlot ignores the call then.
    }
    activeSlot = FS_ActiveSlotInfo();
    worldRestoreDone = false;
    localPlayerRestored = false;

    if(reopenMenu){
        openMainMenuLevel();   // state stays Loading until the menu says it is ready
    }else{
        setState(E_GameFlowState::MainMenu);
    }
}
```

**Check:** build. It links only after Steps 9 to 12 add the remaining functions; if you want to compile now, add temporary empty bodies for `onGameLevelReady`, `restorePlayer`, `applySaveDataToWorld`, `runNewWorldSetup`, `runWorldRestoreSteps`, `runPlayerRestore` and remove them as each step replaces them.

---

## Step 9. The restore order (World restore, Doc B06 3.6)

The order is the heart of B06. This guide stores it as **data**, one table, so that (a) the order can be read in one place, (b) a unit test can fail if someone reorders it, and (c) a framework that is built later is a one-row change.

Save already does the hard part. `restoreWorldParticipant(key)` migrates the snapshot to the current version and applies it. It also **returns Ok when the file has no record for that key** (a framework that did not exist when the file was written), and **fails with `ParticipantNotRegistered`** when a record exists but nobody is registered for it. That second rule is why the restore must run only after every GameState component has begun play, which is why Step 13 starts it from `StartPlay`.

### 9.1 `Public/GameFlowSaveSlotFramework/GameFlowRestoreOrder.h`

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"

/** The two restore orders of Doc B06 3.6, as data. */
struct THEAWAKEN_API FGameFlowRestoreOrder{
    /** World restore steps 2 to 12. Step 1 (level and streaming) is the level itself; step 13 (players) is the player table. */
    static const TArray<FS_GameFlowRestoreStep>& world();
    /** Player restore step P5, in order. P1 to P4 and P6 are code, not rows (Step 12). */
    static const TArray<FS_GameFlowRestoreStep>& player();

    /** Pure. Checks a load trace (UGameFlowSubsystem::getLoadTrace) against B22's "B06 Load order": every World step, then WorldRestored, then every
     *  player restore, then LoadCompleted, then CoverGone. problem says what is out of order. Used by Awaken.GameFlow.CheckLoadOrder and the tests. */
    static bool isLoadTraceInOrder(const TArray<FString>& trace, FString& problem);
};
```

### 9.2 `Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp`

```cpp
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"

namespace{
    // saveKey nullptr = a TODO_ row: the framework that owns it is not built, so there is no key to restore yet.
    FS_GameFlowRestoreStep makeStep(const TCHAR* number, const TCHAR* label, const TCHAR* saveKey, bool isWorldBags = false, bool skipWhenBagless = false){
        FS_GameFlowRestoreStep step;
        step.number = number;
        step.label = label;
        step.saveKey = saveKey != nullptr ? FName(saveKey) : NAME_None;
        step.isWorldBags = isWorldBags;
        step.skipWhenBagless = skipWhenBagless;
        return step;
    }
}

const TArray<FS_GameFlowRestoreStep>& FGameFlowRestoreOrder::world(){
    static const TArray<FS_GameFlowRestoreStep> order = [](){
        TArray<FS_GameFlowRestoreStep> rows;
        rows.Add(makeStep(TEXT("2"),  TEXT("Difficulty and Peaceful options (B13)"), TEXT("Difficulty")));   // before any system that reads difficulty
        rows.Add(makeStep(TEXT("2b"), TEXT("Server password hash and ban list (B20)"), TEXT("Session")));   // Doc B20 G3
        rows.Add(makeStep(TEXT("3"),  TEXT("Time: clock, day count, season, Snowy flag (R12)"), TEXT("Time")));   // first simulation system: every later timer is an absolute time on this clock (Doc02 19.4)
        rows.Add(makeStep(TEXT("4"),  TEXT("Weather and water bodies (B14)"), TEXT("Weather")));
        rows.Add(makeStep(TEXT("5"),  TEXT("Enemy zones (B12)"), TEXT("AI.Zones")));   // Doc B12 guide Step 23
        rows.Add(makeStep(TEXT("5b"), TEXT("Spawn records and garrison timers (R14)"), TEXT("Spawn")));   // Doc R14 guide Step 17: records only, actors at WorldRestored
        rows.Add(makeStep(TEXT("6"),  TEXT("Buildings: registry, blueprint sites, one integrity pass (B01)"), TEXT("Building")));   // Doc B01 guide BU13.4
        rows.Add(makeStep(TEXT("7"),  TEXT("Processing jobs, soil plots, station stacks (B10)"), TEXT("Processing.World")));   // Doc B10: after Buildings (its stations are B01 pieces)
        rows.Add(makeStep(TEXT("8"),  TEXT("Container contents (R01); rope and slider lines (B09)"), TEXT("Inventory.World")));   // rope and slider lines: TODO_B09
        rows.Add(makeStep(TEXT("9"),  TEXT("Trees: cut state and regrowth (B08)"), TEXT("Harvest.Trees")));   // Doc B08 HV10: after Time, so regrowth reads the restored clock
        rows.Add(makeStep(TEXT("10"), TEXT("NPC records by NPCId (B12; R16, R14 read them)"), TEXT("AI.NPCs")));   // Doc B12 guide Step 23
        rows.Add(makeStep(TEXT("11"), TEXT("Bags lying in the world (B02, R01)"), nullptr, true));   // restoreWorldBags, needs Save's bag provider (TODO_B02)
        rows.Add(makeStep(TEXT("11b"), TEXT("Carried items, back as loose items at the carriers' feet (B07, K23)"), TEXT("Carry")));   // after Time (spoil times) and Inventory
        rows.Add(makeStep(TEXT("12"), TEXT("Unlocked set and story progression (R06)"), TEXT("Progression")));
        rows.Add(makeStep(TEXT("12b"), TEXT("Seen dialogue (R11)"), TEXT("DialogueSeen")));   // SIM-SAVE-004: saved in every save, never restored before
        return rows;
    }();
    return order;
}

bool FGameFlowRestoreOrder::isLoadTraceInOrder(const TArray<FString>& trace, FString& problem){
    int32 lastWorldStep = INDEX_NONE;
    int32 worldRestored = INDEX_NONE;
    int32 firstPlayerEntry = INDEX_NONE;
    int32 lastPlayerEntry = INDEX_NONE;
    int32 loadCompleted = INDEX_NONE;
    int32 coverGone = INDEX_NONE;
    for(int32 index = 0; index < trace.Num(); index++){
        const FString& entry = trace[index];
        if(entry.Len() > 1 && entry[0] == TEXT('W') && FChar::IsDigit(entry[1])){
            lastWorldStep = index;   // "W3", "W2b skipped"
        }else if(entry == TEXT("WorldRestored")){
            worldRestored = index;
        }else if(entry.Len() > 1 && entry[0] == TEXT('P') && FChar::IsDigit(entry[1])){
            firstPlayerEntry = firstPlayerEntry == INDEX_NONE ? index : firstPlayerEntry;   // "P1 name", "P3 rung", "P5c"
            lastPlayerEntry = index;
        }else if(entry == TEXT("LoadCompleted")){
            loadCompleted = index;
        }else if(entry == TEXT("CoverGone")){
            coverGone = index;
        }
    }
    if(worldRestored == INDEX_NONE){
        problem = TEXT("WorldRestored never came");
        return false;
    }
    if(lastWorldStep > worldRestored){
        problem = TEXT("a World restore step ran after WorldRestored");
        return false;
    }
    if(firstPlayerEntry != INDEX_NONE && firstPlayerEntry < worldRestored){
        problem = TEXT("a player restore began before the world was restored");
        return false;
    }
    if(loadCompleted == INDEX_NONE){
        problem = TEXT("LoadCompleted never came");
        return false;
    }
    if(lastPlayerEntry > loadCompleted){
        problem = TEXT("a player restore ran after LoadCompleted: the cover would open before the characters were restored");
        return false;
    }
    if(coverGone != INDEX_NONE && coverGone < loadCompleted){
        problem = TEXT("the cover was gone before LoadCompleted");
        return false;
    }
    problem.Reset();
    return true;
}

const TArray<FS_GameFlowRestoreStep>& FGameFlowRestoreOrder::player(){
    static const TArray<FS_GameFlowRestoreStep> order = [](){
        TArray<FS_GameFlowRestoreStep> rows;
        // R04-R08-IG15: timed effects and survival tier effects that lower the maximum stamina restore BEFORE the stats,
        // so a restored current value is clamped to the right maximum. The rest are not ordered (none reads another).
        rows.Add(makeStep(TEXT("P5a"), TEXT("Survival meters, blood and survival tier effects (B03)"), TEXT("Survival.Character")));
        rows.Add(makeStep(TEXT("P5b"), TEXT("Timed effects, health, stamina, stats (R04, R08)"), TEXT("Vitals.Character")));   // K9: UVitalsSaveParticipant
        rows.Add(makeStep(TEXT("P5c"), TEXT("Bag contents and hotbar bindings (R01)"), TEXT("Inventory.Character"), false, true));   // skipped when the world bag won (R13 3.6)
        rows.Add(makeStep(TEXT("P5d"), TEXT("Worn armor and clothes (R05)"), TEXT("Equipment.Character")));
        rows.Add(makeStep(TEXT("P5e"), TEXT("Opening scene done (R17, B19 3.2)"), TEXT("Cinematic")));   // SIM-SAVE-004: saved in every save, never restored before
        return rows;
    }();
    return order;
}
```

> **When a framework is built later:** its guide defines its save key. Change that one row's `nullptr` to the key string and delete the `TODO_` comment. Nothing else in B06 changes.
> **The rows that already have a participant in the code:** World `Difficulty`, `Time`, `Weather`, `Inventory.World`, `Progression`; Player `Equipment.Character`, and `Inventory.Character` **only if your PlayerState has the inventory component** (Step 1, item 4: the C++ `AAwakenPlayerState` does not create it). These keys are exactly the strings in the compiled code (`DifficultySaveParticipant.cpp`, `TimeSaveParticipant.h`, `WeatherSaveParticipant.h`, `ProgressionSaveParticipant.cpp`, `UInventoryRegistrySubsystem.cpp`, `UPlayerInventoryComponent.cpp`, `UEquipmentComponent.cpp`).

### 9.3 `applySaveDataToWorld` and `runWorldRestoreSteps` (add to `GameFlowSubsystem.cpp`)

```cpp
// ---- World restore (Doc B06 3.6, 4.1) -----------------------------------------------------------------------------------

void UGameFlowSubsystem::applySaveDataToWorld(AAwakenGameMode* gameMode){
    USaveSubsystem* save = getSave();
    save->clearAllRestoreMarks();   // a level that has just opened has nothing marked restored
    worldRestoreDone = false;
    localPlayerRestored = false;
    loadAborted = false;
    if(levelOpenStartSeconds > 0.0){
        timings.levelOpenMs = (FPlatformTime::Seconds() - levelOpenStartSeconds) * 1000.0;   // OpenLevel to StartPlay
        levelOpenStartSeconds = 0.0;
    }

    // New game, and Continue of a never-saved slot: no restore (3.4 step 6). The level's default state stands and the new-world setup runs.
    const double restoreStartSeconds = FPlatformTime::Seconds();
    const bool succeeded = activeSlot.isNewGame ? runNewWorldSetup(gameMode) : runWorldRestoreSteps();
    timings.worldRestoreMs = (FPlatformTime::Seconds() - restoreStartSeconds) * 1000.0;
    if(!succeeded){
        failLoad(T_GameFlow_FailReason_WorldRestoreFailed, true);   // decision D4
        return;
    }

    // From here Save accepts a save from a restored player. The player's own mark comes in finishCharacterRestore (Step 12).
    save->markWorldRestored(true);

    // Step 13 of the table: hand over to the GameMode (Doc B19 4). It raises GameFlow.WorldRestored FIRST, then releases the held players;
    // the Player restore of every held player runs inside this call (Step 12).
    gameMode->onWorldRestoreFinished();

    if(loadAborted){
        return;   // a player's restore failed inside the call and failLoad already ran
    }
    openCoverGate(TEXT("Loading.Gate.SaveRestored"));   // end of the restore order, or of the new-world setup (S1-F07, S1-F13)
    worldRestoreDone = true;
    tryCompleteLoad();
}

bool UGameFlowSubsystem::runWorldRestoreSteps(){
    USaveSubsystem* save = getSave();
    for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::world()){
        if(!step.isWorldBags && step.saveKey.IsNone()){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("World restore step %s skipped (framework not built yet): %s"), *step.number, *step.label);
            addTrace(FString::Printf(TEXT("W%s skipped"), *step.number));
            continue;
        }
#if !UE_BUILD_SHIPPING
        if(devFailStep == step.number){
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevFailStep: World restore step %s is made to fail."), *step.number);
            return false;
        }
#endif
        const FS_SaveResult result = step.isWorldBags ? save->restoreWorldBags() : save->restoreWorldParticipant(step.saveKey);
        if(!result.success){
            // Nothing is written or deleted (R13 3.11). The caller aborts the load.
            UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore step %s FAILED (%s): %s"), *step.number, *result.failReasonTag.ToString(), *step.label);
            return false;
        }
        UE_LOG(LogAwakenGameFlow, Log, TEXT("World restore step %s done: %s"), *step.number, *step.label);
        addTrace(FString::Printf(TEXT("W%s"), *step.number));
    }

    // Doc R06 (guide 8.1 and 8.4, row 3). Save answers Ok without calling the participant when the file has no Progression record (a World file older than that
    // framework). Unseeded, the set refuses every unlock (NotReady) and is never written, so the world would stay broken in every later save too.
    // After the loop, so the restored difficulty decides the Peaceful grant. isReady() keeps a set that the file did restore untouched.
    UProgressionComponent* progression = UProgressionComponent::findProgression(GetGameInstance());
    if(progression == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore: no Progression component (is the GameState a BP of AAwakenGameState?). Nothing can be unlocked in this world."));
        return true;
    }
    if(!progression->isReady()){
        if(!progression->seedNewWorld()){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore: the file has no Progression record and the unlocked set could not be seeded."));
            return false;
        }
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("World restore: the file has no Progression record. The unlocked set was seeded as for a new world."));
        addTrace(TEXT("ProgressionSeeded"));
    }
    return true;
}
```

> **`restoreWorldBags` today:** it needs Save's bag provider (`setBagProvider`), which nothing registers yet (B02/R01 will). That is safe now: with no provider nothing ever writes a bag record, so the file has none and the step returns Ok. If a file ever has bags and no provider, the step fails and the load aborts, which is the correct, non-destructive result.

---

## Step 10. New-world setup (new game, Continue of a never-saved slot)

Spec 3.4 step 6, with the two PROPOSED additions from the R12 and B14 reviews. The difficulty was already applied before the level opened (Step 7). What is left runs on the host, once, **before any player is released**.

| Order | Call | Source |
|---|---|---|
| 1 | `UTimeSubsystem::initializeNewWorld()` | R12 3.8 (R12-IG14). Draws `SeasonStartOffset` and, in Winter, the Snowy draw. Without it the clock never runs and every world starts in Spring. |
| 2 | `UWeatherSubsystem::initializeNewWorld()` | B14. Needs Time ready first (the subsystem logs a warning if not). |
| 3 | `UProgressionComponent::seedNewWorld()` | R06 (Progression guide 8.4). For a new world. A loaded world needs it only when its file has no `Progression` record: `runWorldRestoreSteps` (Step 9.3) then makes the same call after the last World step. |

```cpp
bool UGameFlowSubsystem::runNewWorldSetup(AAwakenGameMode* gameMode){
    // The difficulty was applied before the level opened (beginLevelTransition). Nothing to do for it here.
    UTimeSubsystem* time = UTimeSubsystem::get(gameMode);
    UWeatherSubsystem* weather = UWeatherSubsystem::get(gameMode);
    UProgressionComponent* progression = UProgressionComponent::findProgression(gameMode);
    if(time == nullptr || weather == nullptr || progression == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("New-world setup: Time, Weather or Progression is missing (is the GameState a BP of AAwakenGameState?)."));
        return false;
    }

    // The guards keep a second call harmless. The subsystems are world subsystems, so they are fresh in a freshly opened level.
    if(!time->isClockReady()){
        time->initializeNewWorld();
    }
    if(!weather->isWeatherReady()){
        weather->initializeNewWorld();
    }
    if(!progression->isReady()){
        if(!progression->seedNewWorld()){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("New-world setup: Progression could not be seeded."));
            return false;
        }
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("New-world setup done: Time, Weather, Progression."));
    addTrace(TEXT("NewWorldSetup"));
    return true;
}
```

> `TODO_B14_B21`: when the water bodies and the environment zones need a new-world seed, add it here, after Weather.

---

## Step 11. The player position and the safe-position rule

R13 gives B06 two jobs Save does not do: write the **position** into the Character file, and decide where a player spawns when the saved spot is no longer usable (R13 3.11, designer-approved, Index A93, option A).

### 11.1 The position participant

A Character-scope participant on the **PlayerState**, like `UEquipmentComponent`. It derives from `USaveParticipantComponent`, which already registers it with Save on the host and knows its owner (`getSaveOwner` returns the PlayerState for Character scope).

**`Public/GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h`**

```cpp
#pragma once
#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "GameFlowPositionSaveParticipant.generated.h"

/** Character-scope save participant of Doc B06 (R13 3.4: "Position and rotation", owner B06). Sits on the PlayerState.
 *  It stores where the player stands. On restore it only REMEMBERS the position: the pawn does not exist yet (Step 12, P3 spawns it there). */
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UGameFlowPositionSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UGameFlowPositionSaveParticipant();

    // BlueprintNativeEvent overrides. The _Implementation suffix is Unreal's (Doc02 20.5).
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

    /** True when the file had a position for this player (a new character has none). */
    bool getRestoredPosition(FVector& location, float& yaw) const;
    void clearRestoredPosition();

private:
    bool hasRestoredPosition = false;
    FVector restoredLocation = FVector::ZeroVector;
    float restoredYaw = 0.0f;
};
```

**`Private/GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.cpp`**

```cpp
#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UGameFlowPositionSaveParticipant::UGameFlowPositionSaveParticipant(){
    saveKey = TEXT("Position.Character");   // PROPOSED (decision D8). Never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::Character;
    snapshotVersion = 1;
}

bool UGameFlowPositionSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* playerState = Cast<APlayerState>(GetOwner());
    const APawn* pawn = playerState != nullptr ? playerState->GetPawn() : nullptr;
    if(pawn == nullptr){
        return false;   // no pawn (downed, away, not spawned): Save keeps the previous record
    }
    FS_GameFlowPositionRecord record;
    record.location = pawn->GetActorLocation();
    const AController* controller = pawn->GetController();
    record.yaw = controller != nullptr ? controller->GetControlRotation().Yaw : pawn->GetActorRotation().Yaw;
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool UGameFlowPositionSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct returns null and refuses the restore instead of crashing.
    const FS_GameFlowPositionRecord* record = snapshot.GetPtr<FS_GameFlowPositionRecord>();
    if(record == nullptr){
        return false;
    }
    restoredLocation = record->location;
    restoredYaw = record->yaw;
    hasRestoredPosition = true;
    return true;
}

bool UGameFlowPositionSaveParticipant::getRestoredPosition(FVector& location, float& yaw) const{
    location = restoredLocation;
    yaw = restoredYaw;
    return hasRestoredPosition;
}

void UGameFlowPositionSaveParticipant::clearRestoredPosition(){
    hasRestoredPosition = false;
}
```

### 11.2 Add it to `AAwakenPlayerState` (owner of the change: B06)

`AwakenPlayerState.h`: add the forward declaration next to the others, and one member next to `equipment`.

```cpp
class UGameFlowPositionSaveParticipant;
```
```cpp
    // Doc B06: the Character-scope participant that saves where the player stands. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UGameFlowPositionSaveParticipant> positionSave;
```

`AwakenPlayerState.cpp`: add `#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"` and, in the constructor, next to the other `CreateDefaultSubobject` lines:

```cpp
    positionSave = CreateDefaultSubobject<UGameFlowPositionSaveParticipant>(TEXT("PositionSave"));
```

**Check:** build; open your PlayerState Blueprint (the `BP_Awaken...` PlayerState subclass): the Components list shows **PositionSave**.

### 11.3 The safe-position helper (used by P3 now; B02 and R14 later)

R13 3.11: "One rule is built once and used by all of them" (a returning player, a respawn, a bag drop, a friendly NPC respawn). So it is a standalone helper, not buried in the subsystem. The ladder for a returning player:

1. The player's own saved position, if usable (ground found, and nothing solid overlaps the pawn there). **Pawns never count** (D9): another player or an idle NPC standing there does not make the spot unusable.
2. Otherwise the **nearest Save Point in a straight line** from the saved position (a tie goes to the earliest placed). The player is placed *beside* it.
3. Otherwise the **game-start location**. If that is blocked too, the nearest usable spot within `safeRestoreFallbackRadius`.

No reachability check is run: a sealed pocket is accepted as rare (designer-approved, option A). This is not an oversight; do not add one.

> **Dec 2026, OPEN (designer).** This paragraph used to end "and Start Again is the way out". Start Again is removed from the game's menus (Doc B17 v5) and Restart Checkpoint was dropped, so **a player sealed in a pocket currently has no way out.** The options: **(a)** a dev and support command only; **(b)** keep the Start Again code (R13 `startAgain()`, B20 Step 19, both dormant) and bring a button back later; **(c)** accept the risk, because this is a game with friends and a host can remove and re-invite a player. **Until the designer answers, build (a) only (PROPOSED):** a non-Shipping command `Awaken.GameFlow.Unstick` that runs the same `FGameFlowSafeSpot::resolve` as the restore, with `hasWanted` false (nearest Save Point, then the game-start location). It adds no player-facing feature and no reachability check.

**`Public/GameFlowSaveSlotFramework/GameFlowSafeSpot.h`**

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"

class UWorld;

/** Doc R13 3.11, owner PROPOSED as B06. All queries: they change nothing. */
struct THEAWAKEN_API FGameFlowSafeSpot{
    /** Pure. Index of the candidate nearest in a straight line. A tie goes to the lowest placementOrder (S1-F25). INDEX_NONE when empty. */
    static int32 pickNearest(const TArray<FS_GameFlowSpotCandidate>& candidates, const FVector& from);

    /** True when the spot has ground and nothing solid overlaps the pawn capsule there. Every pawn is ignored (decision D9). groundedLocation is the ground-snapped spot. */
    static bool isUsable(const UWorld* world, const FVector& location, FVector& groundedLocation);

    /** The nearest usable spot in rings around center, up to safeRestoreFallbackRadius. center itself is not tested (a Save Point occupies it). foundLocation is the spot. */
    static bool findUsableAround(const UWorld* world, const FVector& center, FVector& foundLocation);

    /** The whole ladder. hasWanted false = a new character: only the game-start rungs run. */
    static FS_GameFlowSpotResult resolve(const UWorld* world, bool hasWanted, const FVector& wantedLocation, const FVector& gameStartLocation);
};
```

**`Private/GameFlowSaveSlotFramework/GameFlowSafeSpot.cpp`**

```cpp
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "SaveFramework/SavePoint.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"

namespace{
    // TODO_B01: Save Points are placed pieces and the Building registry owns their records. Until it exists the search sees only the
    // ASavePoint actors that are loaded. When B01 is built, read the nearest record from the registry instead, so an unloaded area counts too.
    void collectSavePoints(const UWorld* world, TArray<FS_GameFlowSpotCandidate>& candidates){
        for(TActorIterator<ASavePoint> iterator(const_cast<UWorld*>(world)); iterator; ++iterator){
            FS_GameFlowSpotCandidate candidate;
            candidate.location = iterator->GetActorLocation();
            candidate.placementOrder = iterator->placementOrder;
            candidates.Add(candidate);
        }
    }
}

int32 FGameFlowSafeSpot::pickNearest(const TArray<FS_GameFlowSpotCandidate>& candidates, const FVector& from){
    int32 best = INDEX_NONE;
    double bestDistance = 0.0;
    for(int32 index = 0; index < candidates.Num(); index++){
        const double distance = FVector::DistSquared(candidates[index].location, from);
        const bool isBetter = best == INDEX_NONE
            || distance < bestDistance
            || (distance == bestDistance && candidates[index].placementOrder < candidates[best].placementOrder);
        if(isBetter){
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

bool FGameFlowSafeSpot::isUsable(const UWorld* world, const FVector& location, FVector& groundedLocation){
    if(world == nullptr){
        return false;
    }
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    FCollisionQueryParams params(SCENE_QUERY_STAT(GameFlowSafeSpot), false);

    // Decision D9: pawns never make a spot unusable. A co-op player restored a moment ago, or an idle NPC, may stand where this player saved
    // (two players who saved side by side at a Save Point would otherwise block each other). R13 3.11 is about building pieces and the world.
    // The same ignore list serves both queries below, so a standing pawn is not mistaken for the ground either.
    for(TActorIterator<APawn> iterator(const_cast<UWorld*>(world)); iterator; ++iterator){
        params.AddIgnoredActor(*iterator);
    }

    // 1. Ground: a trace from a little above the spot down. No hit = no ground.
    FHitResult hit;
    const FVector start = location + FVector(0.0, 0.0, settings->groundTraceUp);
    const FVector end = location - FVector(0.0, 0.0, settings->groundTraceDown);
    if(!world->LineTraceSingleByChannel(hit, start, end, settings->groundTraceChannel.GetValue(), params)){
        return false;
    }
    if(hit.bStartPenetrating){
        return false;   // the trace began inside something solid: a piece or a rock stands on the spot
    }

    // 2. Overlap: the pawn capsule, resting on that ground. Anything solid that blocks the channel and overlaps makes the spot unusable.
    groundedLocation = hit.ImpactPoint + FVector(0.0, 0.0, settings->spotCapsuleHalfHeight + settings->spotClearance);
    const FCollisionShape capsule = FCollisionShape::MakeCapsule(settings->spotCapsuleRadius, settings->spotCapsuleHalfHeight);
    return !world->OverlapBlockingTestByChannel(groundedLocation, FQuat::Identity, settings->overlapChannel.GetValue(), capsule, params);
}

bool FGameFlowSafeSpot::findUsableAround(const UWorld* world, const FVector& center, FVector& foundLocation){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    const float ringStep = FMath::Max(1.0f, settings->spotCapsuleRadius * 3.0f);
    constexpr int32 anglesPerRing = 8;
    // A fixed order (inner ring first, angle 0 first), so the same world always gives the same spot.
    for(float radius = ringStep; radius <= settings->safeRestoreFallbackRadius; radius += ringStep){
        for(int32 angleIndex = 0; angleIndex < anglesPerRing; angleIndex++){
            const double angle = UE_DOUBLE_TWO_PI * angleIndex / anglesPerRing;
            const FVector candidate = center + FVector(FMath::Cos(angle) * radius, FMath::Sin(angle) * radius, 0.0);
            if(isUsable(world, candidate, foundLocation)){
                return true;
            }
        }
    }
    return false;
}

FS_GameFlowSpotResult FGameFlowSafeSpot::resolve(const UWorld* world, bool hasWanted, const FVector& wantedLocation, const FVector& gameStartLocation){
    FS_GameFlowSpotResult result;
    FVector usable = FVector::ZeroVector;

    if(hasWanted){
        // Step 1: the player's own saved position.
        if(isUsable(world, wantedLocation, usable)){
            result.location = usable;
            result.rung = E_GameFlowSpotRung::Saved;
            result.found = true;
            return result;
        }
        // Step 3: the nearest Save Point, measured in a straight line from the saved position (no walking path). The player is placed beside it.
        TArray<FS_GameFlowSpotCandidate> savePoints;
        collectSavePoints(world, savePoints);
        const int32 nearest = pickNearest(savePoints, wantedLocation);
        if(nearest != INDEX_NONE && findUsableAround(world, savePoints[nearest].location, usable)){
            result.location = usable;
            result.rung = E_GameFlowSpotRung::NearestSavePoint;
            result.found = true;
            return result;
        }
    }

    // Step 4: the game-start location, with the same overlap and ground test. Blocked: the nearest usable spot within the data radius.
    if(isUsable(world, gameStartLocation, usable)){
        result.location = usable;
        result.rung = E_GameFlowSpotRung::GameStart;
        result.found = true;
        return result;
    }
    if(findUsableAround(world, gameStartLocation, usable)){
        result.location = usable;
        result.rung = E_GameFlowSpotRung::GameStartNearby;
        result.found = true;
        return result;
    }

    // Nothing usable at all. The caller spawns at the game start anyway (nobody is left without a pawn) and logs an error.
    result.location = gameStartLocation;
    result.rung = E_GameFlowSpotRung::Unusable;
    result.found = false;
    return result;
}
```

> **Water and lava** are also "unusable" for a respawn, a bag drop and an NPC respawn (Index A97), but **not** for a returning player's own saved position (R13: "unchanged by this answer"). So this helper has no water test. When B02 or R14 reuse it, they add a `rejectWaterAndLava` parameter then. `TODO_B02`, `TODO_R14`.

---

## Step 12. Player restore, P1 to P6 (Doc B06 3.6)

Runs for **every** player: at first load, and when a guest joins a world that is already running (the GameMode calls it from `beginPlayerRestore`, Step 13). Save does the mechanics; B06 owns the order.

| Spec | What B06 does | Save call |
|---|---|---|
| **P1** | The identity must already be on the PlayerState. `AwakenGameMode::PostLogin` writes it before `Super::PostLogin` (done). B06 only **checks** it. | none (`getPlayerIdentity`) |
| **P2** | Choose the source: held live state, else Character file, else new character. A different `WorldID` counts as no file. | `previewCharacterRestore` |
| **P4, database half** (decision D2) | Put the `characterID` on the PlayerState; remove the duplicate world bag, or note that the world bag wins; remember a re-key. | `beginCharacterRestore` |
| **P3** | Read the saved position, run the safe-position ladder, spawn the pawn **at** that spot. Never spawn at the default start and move later (review B06-02). | `restorePlayerParticipant(Position.Character)`, then `RestartPlayerAtTransform` |
| **P5** | The player table of Step 9, in order. The Inventory row is skipped when the world bag won. | `restorePlayerParticipant` per key |
| **P5 end, P6** | Mark the player restored (a save may now include them). Open the local gates. The cover lifts when B16's gates are all open. | `finishCharacterRestore(..., true)` |

Add to `GameFlowSubsystem.cpp`:

```cpp
// ---- Player restore (Doc B06 3.6, P1 to P6) -----------------------------------------------------------------------------

FS_GameFlowResult UGameFlowSubsystem::restorePlayer(AAwakenGameMode* gameMode, APlayerController* controller){
    USaveSubsystem* save = getSave();
    APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
    if(gameMode == nullptr || save == nullptr || playerState == nullptr){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
    }
    const double startSeconds = FPlatformTime::Seconds();
    ON_SCOPE_EXIT{
        timings.playerRestoreMs += (FPlatformTime::Seconds() - startSeconds) * 1000.0;
    };
    const FString who = GetNameSafe(playerState);

    // P1: the identity is known (platform account id, with a local unique id as fallback; offline play uses the cached platform id, then the local id).
    if(!playerState->Implements<UBPI_SavePlayerSubject>() || IBPI_SavePlayerSubject::Execute_getPlayerIdentity(playerState).IsEmpty()){
        return FS_GameFlowResult::fail(T_Save_FailReason_NoIdentity);
    }
    addTrace(FString::Printf(TEXT("P1 %s"), *who));

    // P2: choose the source. Read only: it changes nothing, so it may run twice.
    // The hold of an away player can run out between Preview and Begin (Save then answers RestoreFailed): Save's rule is to preview again.
    FS_CharacterRestorePlan plan;
    FS_SaveResult begun;
    for(int32 attempt = 0; attempt < 2; attempt++){
        plan = save->previewCharacterRestore(playerState);
        // A file written by a newer game is never restored or replaced (Save refuses it at Begin as well).
        if(plan.source == E_SaveRestoreSource::FileUnsupported){
            return FS_GameFlowResult::fail(T_Save_FailReason_SchemaTooNew);
        }
        // Decision D7: a file that failed its check. Without the host's choice the player is refused and nothing is overwritten.
        // With the choice, Begin proceeds as a NEW character (Save: a FileRefused plan has no source) and the refused file stays set aside.
        if(plan.source == E_SaveRestoreSource::FileRefused && !refusedFileUsesNewCharacter){
            return FS_GameFlowResult::fail(T_Save_FailReason_CorruptFile);   // TODO_B17: the host's choice dialogue calls chooseNewCharacterForRefusedFile
        }
        addTrace(FString::Printf(TEXT("P2 %s"), *UEnum::GetValueAsString(plan.source)));
        // P4, database half (decision D2). Pins the source; from here a restore never looks it up again.
        begun = save->beginCharacterRestore(playerState, plan);
        if(begun.success || begun.failReasonTag != T_Save_FailReason_RestoreFailed){
            break;
        }
    }
    if(!begun.success){
        save->finishCharacterRestore(playerState, plan, false);   // the player stays NOT restored; their file is left untouched
        return FS_GameFlowResult::fail(begun.failReasonTag);
    }
    addTrace(FString::Printf(TEXT("P4 %s"), *who));

    const FS_GameFlowResult result = runPlayerRestore(gameMode, controller, plan);
    // false = the player stays NOT restored: the save gate refuses them and their previous file is carried untouched (Save: "never saved over").
    save->finishCharacterRestore(playerState, plan, result.success);
    if(!result.success){
        return result;
    }

    // P6, B06's part: the per-player state is restored and the player is marked. The cover lifts when every gate for the reason is open.
    addTrace(FString::Printf(TEXT("P6 %s"), *who));
    if(controller->IsLocalController()){
        openCoverGate(TEXT("Loading.Gate.CharacterRestored"));
        localPlayerRestored = true;
        tryCompleteLoad();
    }
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::runPlayerRestore(AAwakenGameMode* gameMode, APlayerController* controller, const FS_CharacterRestorePlan& plan){
    USaveSubsystem* save = getSave();
    APlayerState* playerState = controller->PlayerState;

    // The saved position is a Character snapshot, so it is read through the participant. It only REMEMBERS the position: no pawn exists yet.
    FVector savedLocation = FVector::ZeroVector;
    float savedYaw = 0.0f;
    bool hasSaved = false;
    UGameFlowPositionSaveParticipant* positionSave = playerState->FindComponentByClass<UGameFlowPositionSaveParticipant>();
    if(positionSave != nullptr){
        positionSave->clearRestoredPosition();
        const FS_SaveResult positionResult = save->restorePlayerParticipant(playerState, positionSave->saveKey);
        if(!positionResult.success){
            return FS_GameFlowResult::fail(positionResult.failReasonTag);
        }
        hasSaved = positionSave->getRestoredPosition(savedLocation, savedYaw);   // false for a new character: no record
    }

#if !UE_BUILD_SHIPPING
    if(hasSaved && cvarDevBlockSavedSpot.GetValueOnGameThread() != 0){
        spawnDevBlocker(gameMode->GetWorld(), savedLocation);   // the situation most likely to break: the saved spot is blocked
    }
#endif

    // P3: the game-start location is the PlayerStart of the map until Doc B02's Game-Start checkpoint exists (TODO_B02).
    const AActor* gameStart = gameMode->FindPlayerStart(controller);
    const FVector gameStartLocation = gameStart != nullptr ? gameStart->GetActorLocation() : FVector::ZeroVector;
    const float gameStartYaw = gameStart != nullptr ? gameStart->GetActorRotation().Yaw : 0.0f;

    // The saved position is checked first. Unusable (a piece overlaps it, or no ground): the nearest Save Point, then the game start. Pawns never count (D9).
    const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(gameMode->GetWorld(), hasSaved, savedLocation, gameStartLocation);
    if(!spot.found){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("No usable spot for %s, not even at the game start. Spawning at the game start anyway."), *GetNameSafe(playerState));
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("P3 %s: spawn at rung %s"), *GetNameSafe(playerState), *UEnum::GetValueAsString(spot.rung));
    addTrace(FString::Printf(TEXT("P3 %s"), *UEnum::GetValueAsString(spot.rung)));

    // TODO_D1: add the spawn spot as a streaming source here, before the cover lifts (B16 3.3, World Partition decision D1). Until D1 is decided the
    // persistent level is not partitioned and there is nothing to add.
    const FRotator spawnRotation(0.0f, hasSaved ? savedYaw : gameStartYaw, 0.0f);
    gameMode->RestartPlayerAtTransform(controller, FTransform(spawnRotation, spot.location));
    if(controller->GetPawn() == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("RestartPlayerAtTransform produced no pawn for %s (is DefaultPawnClass set?)."), *GetNameSafe(playerState));
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
    }
    if(controller->IsLocalController()){
        openCoverGate(TEXT("Loading.Gate.PawnReady"));   // exists, is possessed, and the bag reconciliation (P4) is done
    }

    // P5: the player table, in order. The Inventory row is skipped when the world bag won: the player is Bagless and gets no bag contents.
    for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::player()){
        if(step.saveKey.IsNone()){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s skipped (framework not built yet): %s"), *step.number, *step.label);
            addTrace(FString::Printf(TEXT("%s skipped"), *step.number));
            continue;
        }
        if(step.skipWhenBagless && plan.bagOutcome == E_SaveBagOutcome::WorldBagWinsPlayerBagless){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s skipped: the world bag won, the player is Bagless."), *step.number);
            addTrace(FString::Printf(TEXT("%s skipped"), *step.number));
            continue;
        }
#if !UE_BUILD_SHIPPING
        if(devFailStep == step.number){
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevFailStep: Player restore step %s is made to fail."), *step.number);
            return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
        }
#endif
        const FS_SaveResult result = save->restorePlayerParticipant(playerState, step.saveKey);
        if(!result.success){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("Player restore step %s FAILED (%s) for %s: %s"), *step.number, *result.failReasonTag.ToString(), *GetNameSafe(playerState), *step.label);
            return FS_GameFlowResult::fail(result.failReasonTag);
        }
        UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s done: %s"), *step.number, *step.label);
        addTrace(FString::Printf(TEXT("%s"), *step.number));
    }
    return FS_GameFlowResult::ok();
}
```

Things to know before you move on:

* **A new character** (no held state, no file): `plan.source` is `None`. `beginCharacterRestore` still assigns a fresh `characterID`. `restorePlayerParticipant` returns Ok for every key (nothing to restore), and `finishCharacterRestore(true)` marks the player restored. The starting kit is granted by B20 (R13 3.8), not here.
* **`plan.noticeTag`** (`Save.WorldOlderThanCharacter`) is delivered by `finishCharacterRestore` itself, once, local to that player. B06 does nothing for it.
* **The bag exception** (P4, ST-01) is already inside `previewCharacterRestore` (`bagOutcome`). B06 only reacts to `WorldBagWinsPlayerBagless` by skipping the Inventory row. It does not recompute the rule.
* **A Character file that failed its check** (`FileRefused`): without the host's choice the player is refused with `Save.FailReason.CorruptFile` and nothing is overwritten. After `chooseNewCharacterForRefusedFile()` (or the dev command `Awaken.GameFlow.ContinueAsNewCharacter`) the same player is started as a **new character**; the refused file stays set aside, as Save already does. A file from a newer game (`FileUnsupported`) is always refused.
* **If P5 fails half way** the pawn already exists but the player is not marked restored. Save refuses their saves and keeps their file. For the local player the caller aborts the load (decision D4).

---

## Step 13. Wiring: GameMode, the Main Menu, the dev path, the slot widget

### 13.1 `AAwakenGameMode` (owner of the change: B06)

Today `StartPlay` seeds Time, Weather and Progression itself and releases the players at once. That is the TEMPORARY code the file says to remove. After this step B06 does all of it, in the right order.

**`AwakenGameMode.h`**: change the `StartPlay` line (drop the "TEMPORARY" comment), add one forward declaration and one private helper:

```cpp
class UGameFlowSubsystem;
```
```cpp
    virtual void StartPlay() override;   // Doc B06 3.6: hands the level to the Game Flow subsystem
```
```cpp
private:
    UGameFlowSubsystem* getGameFlow() const;
```
(Keep the other private members. `onWorldRestoreFinished`, `worldRestored` and `pendingPlayers` stay as they are.)

**`AwakenGameMode.cpp`**: add `#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"`. The includes of `WeatherSubsystem.h` and `ProgressionComponent.h` were used only by the code you are deleting; remove them if nothing else in the file needs them (`TimeSubsystem.h` stays: `Logout` uses it). Then replace these four functions.

```cpp
UGameFlowSubsystem* AAwakenGameMode::getGameFlow() const{
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
}

// Doc B06 3.6. Super::StartPlay has run, so every actor in the level, the GameState and its components included, has begun play
// and every World participant is registered with Save. Only now can the World restore run (Save: a record with no registered participant fails).
void AAwakenGameMode::StartPlay(){
    Super::StartPlay();
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr){
        UE_LOG(LogTemp, Error, TEXT("StartPlay: no UGameFlowSubsystem. Players are released with no restore."));
        onWorldRestoreFinished();
        return;
    }
    gameFlow->onGameLevelReady(this);   // runs the World restore (or the new-world setup), then calls onWorldRestoreFinished
}

void AAwakenGameMode::onWorldRestoreFinished(){
    UE_LOG(LogTemp, Warning, TEXT("Restore gate: onWorldRestoreFinished")); // test 8, remove afterwards
    // Review B06-B21-2: raised on the host from INSIDE this function, before the held players are released. The environment manager (Doc B21)
    // snaps to the restored time, weather and water state with no blend.
    if(UGameFlowSubsystem* gameFlow = getGameFlow()){
        gameFlow->raiseWorldRestored();
    }
    worldRestored = true;
    // Moved out first: a failing restore may travel away while we iterate.
    const TArray<TWeakObjectPtr<APlayerController>> held = MoveTemp(pendingPlayers);
    pendingPlayers.Reset();
    const UGameFlowSubsystem* gameFlow = getGameFlow();
    for(const TWeakObjectPtr<APlayerController>& weakPlayer : held){
        if(gameFlow != nullptr && gameFlow->isLoadAborted()){
            break;   // the local player's load already failed and the game is leaving this level: restoring the guests would be wasted work
        }
        if(weakPlayer.IsValid()){
            beginPlayerRestore(weakPlayer.Get());
        }
    }
}

void AAwakenGameMode::beginPlayerRestore(APlayerController* player){
    UE_LOG(LogTemp, Warning, TEXT("Restore gate: beginPlayerRestore")); // test 8, remove afterwards
    UGameFlowSubsystem* gameFlow = getGameFlow();
    if(gameFlow == nullptr){
        RestartPlayer(player);   // no Game Flow: a plain engine start, as before B06
        return;
    }
    // Doc B06 3.6 P1 to P6. P3 spawns with RestartPlayerAtTransform, never with the default start.
    const FS_GameFlowResult result = gameFlow->restorePlayer(this, player);
    if(result.success){
        return;
    }
    if(player->IsLocalController()){
        gameFlow->failLoad(result.failReasonTag, true);   // decision D4: the host's own player cannot restore, so the load is abandoned
        return;
    }
    // A remote guest who cannot be restored does not join. The host's world is fine. TODO_B20: the join screen shows the reason.
    GameSession->KickPlayer(player, FText::FromString(result.failReasonTag.ToString()));
}
```

`HandleStartingNewPlayer_Implementation` is **unchanged**: it holds every player until `onWorldRestoreFinished`, then `beginPlayerRestore` runs for each. A guest who joins later finds `worldRestored` already true and goes straight to `beginPlayerRestore`.

### 13.2 `onGameLevelReady` and the dev path (add to `GameFlowSubsystem.cpp`)

When the GameMode starts play, B06 is in one of three situations:

| State | Meaning | What happens |
|---|---|---|
| `Loading` | A load B06 started | The normal path: `applySaveDataToWorld` |
| `MainMenu` or `InGame`, non-Shipping, `Awaken.GameFlow.DevNewWorldWithoutSlot 1` | You pressed Play in the editor in the game level, as you do today | Dev path: a new world with **no slot**, the TEMPORARY behaviour you have now. Saving then refuses with `NoActiveSlot`. |
| anything else | The level opened with no load (Shipping, or the cvar is 0, or a travel B20 will own) | An error is logged and the game returns to the Main Menu |

```cpp
void UGameFlowSubsystem::onGameLevelReady(AAwakenGameMode* gameMode){
    if(gameMode == nullptr || !isHostOrOffline()){
        return;
    }
    if(state == E_GameFlowState::Loading){
        applySaveDataToWorld(gameMode);
        return;
    }

#if !UE_BUILD_SHIPPING
    if(cvarDevNewWorldWithoutSlot.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("The game level opened with no load in progress: a new world with no slot (Awaken.GameFlow.DevNewWorldWithoutSlot). Saving is refused."));
        activeSlot = FS_ActiveSlotInfo();
        activeSlot.isNewGame = true;   // the difficulty stays whatever the Difficulty subsystem holds (Awaken.Difficulty.Set still works)
        beginLoad(false);   // state Loading, LoadStarted, a fresh trace. No level open is timed: there was none
        applySaveDataToWorld(gameMode);
        return;
    }
#endif

    // TODO_B20: a host handover or a co-op travel opens the level from the lobby. That path is B20's.
    UE_LOG(LogAwakenGameFlow, Error, TEXT("The game level opened with no load in progress. Returning to the Main Menu."));
    setState(E_GameFlowState::Loading);
    openMainMenuLevel();
}
```

### 13.3 The Main Menu level (decision D13)

The **Main Menu level must not use `AAwakenGameMode`**: that GameMode runs a restore the moment it starts play. A small C++ GameMode does the one thing the menu level needs, so no Blueprint node can be forgotten.

**`Public/GameFlowSaveSlotFramework/AwakenMainMenuGameMode.h`**

```cpp
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AwakenMainMenuGameMode.generated.h"

/** Doc B06. The GameMode of the Main Menu level. No pawn, no restore. It tells the Game Flow subsystem that the menu is up. */
UCLASS()
class THEAWAKEN_API AAwakenMainMenuGameMode : public AGameModeBase{
    GENERATED_BODY()

public:
    AAwakenMainMenuGameMode();
    virtual void BeginPlay() override;
};
```

**`Private/GameFlowSaveSlotFramework/AwakenMainMenuGameMode.cpp`**

```cpp
#include "GameFlowSaveSlotFramework/AwakenMainMenuGameMode.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

AAwakenMainMenuGameMode::AAwakenMainMenuGameMode(){
    DefaultPawnClass = nullptr;   // the menu has no body
}

void AAwakenMainMenuGameMode::BeginPlay(){
    Super::BeginPlay();
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    if(UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr){
        gameFlow->notifyMainMenuReady();   // matters after returnToMainMenu or a failed load: the state stays Loading until the menu says it is up
    }
}
```

1. Build, then in the editor create `GM_MainMenu`, a Blueprint of **`AwakenMainMenuGameMode`** (only to have an asset to assign; it needs no graph).
2. In the Main Menu level's World Settings set **GameMode Override** to it. Your menu widgets are created from the level Blueprint or the PlayerController, as you do today.
3. Set `mainMenuLevel` and `gameLevel` in Project Settings → Awaken → Game Flow.

### 13.4 What the slot widget calls (contract for Doc B17; nothing to build here)

| Player action | Call on `GameFlowSubsystem` | Answer |
|---|---|---|
| Highlights a slot | `selectSaveSlot(name)` | none |
| New Game on an empty slot (after choosing difficulty and Peaceful options) | `startNewGame(name, settings)` | `SlotNotEmpty` if the slot has files: the widget offers Delete |
| Continue | `continueGame(name)` | Ok at once (decision D1). If the slot cannot be read, **`GameFlow.LoadFailed`** arrives with the Save reason (`SlotUnreadable` and so on) and the state returns to `MainMenu`: the widget then offers **try again, delete, new game** (Index A102, ST-08) |
| Delete (after a confirmation that **names the slot**) | `deleteSlot(name)` | `SaveInProgress` while a write runs |
| The host chooses "new character" for a refused Character file | `chooseNewCharacterForRefusedFile()`, then `continueGame(name)` | none (`TODO_B17`) |
| Slot list | `USaveSubsystem::listSlotHeaders` (Save, not B06). `hasFiles == false` shows R10 key `UI.SlotList.NeverSaved` | none |

The loading and gameplay layers: bind to `onStateChanged` and to the `GameFlow.*` messages, each with **its own payload struct** (decision D10). `Loading` → push the Loading layer; `InGame` → push the Gameplay layer. `GameFlow.LoadCompleted` carries `usedBackup`: when true the cover shows the one-time "previous save was loaded" notice (B16 3.6, `TODO_B16`).

---

## Step 14. Cleanup

When the tests of the closing section (tests 2 to 4) pass:

1. `AwakenGameMode.cpp`: confirm the three TEMPORARY blocks of `StartPlay` are gone. A search for `TEMPORARY` in that file should leave only the dev door (`devAdmitsEveryone`) and the two "Restore gate" comments. Remove the two `UE_LOG(LogTemp, Warning, TEXT("Restore gate: ...")) // test 8` lines when your test 8 no longer needs them. **`debugRespawn` is not in this file:** it lives in `AwakenPlayerController`. Search there if you want to review it; B06 does not touch it.
2. `AwakenGameMode.h`: no "Until B06 exists" comment is left on `StartPlay`.
3. Leave `Awaken.GameFlow.DevNewWorldWithoutSlot` at 1: it is what lets you press Play in the game level. Shipping never compiles it.
4. Confirm your PlayerState has exactly **one** inventory component (Step 1, item 4): `Awaken.GameFlow.CheckParticipants` must show no MISSING line.

---

## Step 15. Open work (copy into the Developer Note `TODO_README`)

What is **not** done in this guide, and what blocks it. Every `TODO_` marker in the code is on this list.

| Marker | Open work | Blocked by |
|---|---|---|
| `TODO_B16` | **Closed (Dec 18, 2026).** The cover functions call B16 and B06 completes on `Loading.Finished`. Still open: the one-time "previous save was loaded" notice when `LoadCompleted.usedBackup` is true (D11) is B16/B17's to show. |
| `TODO_B17` | The slot screen and its confirmations; listening to `GameFlow.LoadFailed` for the "try again / delete / new game" choice; the host's choice dialogue for a refused Character file, which calls `chooseNewCharacterForRefusedFile()` (D7) | B17 |
| `TODO_B20` | Host co-op travel (the `?listen` open options); a guest raising `GameFlow.WorldRestored` where `Loading.Gate.WorldStateReceived` opens; host handover (a new slot name, never an overwrite); the "cancel leave / leave anyway" choice when saves are pending; the kick reason on the join screen; World step 2b (password hash and ban list) | B20 |
| `TODO_B02` | B02 calls `requestReloadCurrentSlot()` on single-player death; the game-start location becomes B02's Game-Start checkpoint (today: the PlayerStart); a `rejectWaterAndLava` flag on the safe-spot helper for respawn and bag drop; `setBagProvider` (nobody registers a bag provider yet, so World step 11 has nothing to restore) | B02 |
| `TODO_B01` | World step 6 (buildings, then one integrity pass); the nearest Save Point is read from the Building registry instead of loaded `ASavePoint` actors, so an unloaded area counts; the overlap test narrows to "a building piece" (D9) | B01 |
| `TODO_B03` | Player steps P5a (timed and tier effects) and P5b (meters, blood, stats), in that order (R04-R08-IG15); `UStatsLibrary` already has the record and the two functions but no participant owns a save key | B03, R08 |
| `TODO_B22` | `Awaken.Save.WriteNow` and `Awaken.Save.RoundTrip` are implemented in B06's dev file until B22's dev subsystem exists; move them there (B22 lists B06 as co-owner of the round trip) | B22 |
| `TODO_R14_B12`, `TODO_B10`, `TODO_B09`, `TODO_B08`, `TODO_R16`, `TODO_R11` | World steps 5, 7, 8 (rope lines), 9, 10, 12 (seen dialogue): fill each row's key when the framework defines it (Step 9) | those frameworks |
| `TODO_D1` | Add the spawn spot as a streaming source (P3) once World Partition vs data layers (D1) is decided | decision D1 |
| `TODO_B14_B21` | New-world seed for water bodies and environment zones, if they need one | B21 |
| Automation | B22's "B06 Load order" as a full automated functional test on a test map (the guide covers it with the load trace, see the closing section) | a B22 test map |
| Spec | **Done 2026-11-20.** `GameFlow.WorldRestored`, `GameFlow.LoadFailed` and `GameFlow.FailReason.*` are in the Tag Registry; spec section 7 carries D10 and D11; D1 to D13 are recorded in the B06 amendment (B06-IG1 to IG14). Still open: one-line notes in Docs B16, B17, B19, B20, B22 and R13 (listed as OPEN items in the B06 amendment) | designer |

Two spec points you may want to settle in B06 itself, because the guide had to choose:

* **D4** (what a failed step does) is the one OPEN item of 3.6. The guide's answer is the conservative one.
* **D3** (`startNewGame` takes the settings). Say so in 4.1 if you agree.

---

## Appendix A. Spec traceability

| Doc B06 | Where in this guide |
|---|---|
| 3.1 Slot selection, Delete Slot | Step 5.3 (`selectSaveSlot`, `deleteSlot`) |
| 3.2 Loading cover as a CommonUI layer | Steps 6 and 8, decisions D5 and D12 |
| 3.3 Blocking plus cover | Step 7 (`beginLevelTransition`) |
| 3.4 New Game / Continue | Steps 5.3, 7, 10 |
| 3.5 Reload | Steps 5.3, 7 (`requestReloadCurrentSlot`, `readSlotThenTravel`) |
| 3.6 World restore order | Step 9 (table, `runWorldRestoreSteps`) |
| 3.6 `onWorldRestoreFinished`, `GameFlow.WorldRestored` | Step 13.1 |
| 3.6 Player restore P1 to P6 | Step 12, Step 11 (position, safe spot) |
| 3.7 Resource unloading discipline | Nothing to build: B06 holds no hard reference to a menu asset. Its only asset references are the two soft level pointers in the settings |
| 3.8 Saving is manual | Save and `ASavePoint` (already built). `Awaken.Save.WriteNow` stands in until B01 |
| 3.9 Co-op save scopes | Save (already built). B06 only restores each player the same way (Step 12) |
| 3.10 Difficulty | Steps 7 (new game) and 9 (restore step 2) |
| 4.1 Class | Step 5 |
| 5 Enums, 6 Structs | Step 2 |
| 7 Communication contract | Steps 2.2, 3, 5.2, 8, 13.1, decisions D10 and D11 |
| 8 Networking (host only) | `isHostOrOffline` guards every command |

## Appendix B. Doc02 20.7 checklist

* No PascalCase variable or function declared by the project, no `b` prefix on any boolean (`isNewGame`, `loadIsReload`, `hasSaved`, `isWorldBags`, `skipWhenBagless`, `usedBackup`).
* **No `in` or `out` prefix on any parameter or variable** (Doc02 20.1). v1 broke this with `outLocation` and `outDifficulty`; v2 uses `groundedLocation`, `foundLocation` and `parsedDifficulty`. A search for `\b(in|out)[A-Z]` over the guide's code finds nothing. The existing `DifficultyCheatCommands.cpp` still has an `outDifficulty`; that is the Difficulty framework's file and this guide does not touch it.
* Enums `E_`, structs `FS_`, tag variables `T_`, delegate `FD_`. Enum values PascalCase (`MainMenu`, `NearestSavePoint`). No interface in this framework, so no `BPI_`.
* Files To Create shows the layout of 20.3: one file per category in `00Enums`, `01Structs`, `02Tags`. No `03Interfaces` or `04Delegates` file; the reason is written in section 1.
* Every block follows 20.4: `){` on the same line, `}` alone on its line, `}else{` joined, braces always present.
* Names Unreal forces, used exactly as defined (20.5): `Initialize`, `Deinitialize`, `StartPlay`, `BeginPlay`, `PostLogin`, `GetNetMode`, `GetSubsystem`, `FindPlayerStart`, `RestartPlayerAtTransform`, `GetPawn`, `IsLocalController`, `CreateDefaultSubobject`, the `_Implementation` suffix of the two `BlueprintNativeEvent` overrides, and the `Execute_` calls on `IBPI_SavePlayerSubject` and `IBPI_SaveParticipant`.

---

## Dev Tools and Testing

This section closes the guide, as B22 3.10 requires. Everything here is non-Shipping. Put the code in the files named below.

### DT.1 Commands

Naming follows B22 3.2 (`Awaken`, domain, verb). Every command that changes anything runs on the **host**; on a client the same call answers `GameFlow.FailReason.NotAuthority` (it is not forwarded: the compiled Difficulty and Time commands are plain console commands too). In offline play the machine is its own host. Reads run on **this machine only**.

| Command | Arguments | What it does | Where it runs |
|---|---|---|---|
| `Awaken.GameFlow.StartNew` | `<slot> [Normal\|Hard\|Survival\|Peaceful]` | The New Game button: `startNewGame` | Host |
| `Awaken.GameFlow.Continue` | `<slot>` | The Continue button: `continueGame` | Host |
| `Awaken.GameFlow.ContinueAsNewCharacter` | `<slot>` | `chooseNewCharacterForRefusedFile()` then `continueGame`. The way out of a refused Character file until B17 exists (D7) | Host |
| `Awaken.GameFlow.Reload` | none | What B02 calls on a single-player death: `requestReloadCurrentSlot` | Host |
| `Awaken.GameFlow.DeleteSlot` | `<slot>` | Deletes at once (the real widget confirms first) | Host |
| `Awaken.GameFlow.ToMenu` | none | Quit to the Main Menu, no save, no warning: `returnToMainMenu` | Host |
| `Awaken.GameFlow.FailStep` | `<number\|off>` | **Breaks on purpose.** The next restore fails when it reaches that step ("6" a World step, "P5c" a player step). Proves the abort path (D4) | Host |
| `Awaken.GameFlow.DevBlockSavedSpot` | `0\|1` (console variable) | **The situation most likely to break (R13 3.11).** At the next player restore a solid box is placed on the saved spot, so the ladder must fall back | Host |
| `Awaken.GameFlow.DevNewWorldWithoutSlot` | `0\|1` (console variable) | 1 (default): Play in the game level starts a new world with no slot | Host |
| `Awaken.Save.WriteNow` | none | B22's name. Asks Save to write now for the first local player (stands in for a Save Point, which B01 will build) | Host |
| `Awaken.Save.RoundTrip` | none | B22's name, B06 co-owns it. Notes day, difficulty and position, writes, reloads, and prints PASS or FAIL per field when the game is ready again | Host |
| `Awaken.GameFlow.CheckParticipants` | none | Reads: lists every save key the restore order expects and whether a participant exists for it. **Prints an ERROR for a missing one**, `Inventory.Character` included (Step 1, item 4) | This machine |
| `Awaken.GameFlow.CheckLoadOrder` | none | Reads: checks the last load's trace against B22's "B06 Load order" and prints PASS or the problem | This machine |
| `Awaken.GameFlow.Trace` | none | Reads: prints the ordered events of the last load | This machine |
| `Awaken.GameFlow.Dump` | none | Reads: the state, the slots, what Save has loaded, the last load's timings | This machine |

**`Private/GameFlowSaveSlotFramework/DevTools/GameFlowDevCommands.cpp`**

```cpp
// Game Flow Framework (Doc B06): dev commands. Compiled only when the build is not Shipping (Doc B22 3.1).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/00Enums/E_DifficultyFramework.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"

namespace{

    UGameFlowSubsystem* findGameFlow(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
    }

    void logResult(const TCHAR* command, const FS_GameFlowResult& result){
        if(result.success){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("%s: accepted."), command);
        }else{
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("%s: refused: %s"), command, *result.failReasonTag.ToString());
        }
    }

    bool parseDifficulty(const FString& text, E_Difficulty& parsedDifficulty){
        const UEnum* enumType = StaticEnum<E_Difficulty>();
        // NumEnums() counts the hidden _MAX entry, so stop one short.
        for(int32 index = 0; index < enumType->NumEnums() - 1; index++){
            if(enumType->GetNameStringByIndex(index).Equals(text, ESearchCase::IgnoreCase)){
                parsedDifficulty = static_cast<E_Difficulty>(enumType->GetValueByIndex(index));
                return true;
            }
        }
        return false;
    }

    // ---- Awaken.Save.RoundTrip: what is compared before and after (B22 3.4) ----
    struct FRoundTripSummary{
        bool hasPawn = false;
        FVector location = FVector::ZeroVector;
        E_Difficulty difficulty = E_Difficulty::Normal;
        int64 daysPassed = 0;
    };

    FRoundTripSummary roundTripBefore;
    FGameplayMessageListenerHandle roundTripSavedHandle;
    FGameplayMessageListenerHandle roundTripReadyHandle;

    FRoundTripSummary captureSummary(UWorld* world){
        FRoundTripSummary summary;
        const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        if(pawn != nullptr){
            summary.hasPawn = true;
            summary.location = pawn->GetActorLocation();
        }
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        if(const UDifficultySubsystem* difficulty = gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr){
            summary.difficulty = difficulty->getDifficulty();
        }
        if(const UTimeSubsystem* time = UTimeSubsystem::get(world)){
            summary.daysPassed = time->getDaysPassed();
        }
        return summary;
    }

    void compareSummaries(const FRoundTripSummary& before, const FRoundTripSummary& after){
        // The restored pawn is placed a few centimetres above the ground (spotClearance), so the position is compared with a tolerance.
        const bool sameLocation = before.hasPawn && after.hasPawn && FVector::Dist(before.location, after.location) < 15.0;
        const bool sameDifficulty = before.difficulty == after.difficulty;
        const bool sameDay = before.daysPassed == after.daysPassed;
        UE_LOG(LogAwakenGameFlow, Log, TEXT("RoundTrip: position %s, difficulty %s, day %s -> %s"),
            sameLocation ? TEXT("PASS") : TEXT("FAIL"), sameDifficulty ? TEXT("PASS") : TEXT("FAIL"), sameDay ? TEXT("PASS") : TEXT("FAIL"),
            sameLocation && sameDifficulty && sameDay ? TEXT("PASS") : TEXT("FAIL"));
        UE_LOG(LogAwakenGameFlow, Log, TEXT("RoundTrip: the bag is compared by hand (manual test 4): carry one item, run RoundTrip, check it is still there."));
    }

    void collectKeys(const AActor* actor, TSet<FName>& keys){
        if(actor == nullptr){
            return;
        }
        TInlineComponentArray<UActorComponent*> components;
        actor->GetComponents(components);
        for(UActorComponent* component : components){
            if(component != nullptr && component->Implements<UBPI_SaveParticipant>()){
                keys.Add(IBPI_SaveParticipant::Execute_getSaveKey(component));
            }
        }
    }

    // Awaken.GameFlow.StartNew <slot> [Normal|Hard|Survival|Peaceful]
    FAutoConsoleCommandWithWorldAndArgs startNewCommand(
        TEXT("Awaken.GameFlow.StartNew"),
        TEXT("Awaken.GameFlow.StartNew <slot> [Normal|Hard|Survival|Peaceful]: the New Game button."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.StartNew <slot> [difficulty]"));
                return;
            }
            FS_NewGameSettings settings;   // Normal, all four meters on
            if(args.Num() >= 2 && !parseDifficulty(args[1], settings.difficulty)){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Unknown difficulty '%s'."), *args[1]);
                return;
            }
            logResult(TEXT("StartNew"), gameFlow->startNewGame(args[0], settings));
        }));

    // Awaken.GameFlow.Continue <slot>
    FAutoConsoleCommandWithWorldAndArgs continueCommand(
        TEXT("Awaken.GameFlow.Continue"),
        TEXT("Awaken.GameFlow.Continue <slot>: the Continue button."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.Continue <slot>"));
                return;
            }
            logResult(TEXT("Continue"), gameFlow->continueGame(args[0]));
        }));

    // Awaken.GameFlow.ContinueAsNewCharacter <slot>: the host's choice for a refused Character file (D7)
    FAutoConsoleCommandWithWorldAndArgs continueAsNewCharacterCommand(
        TEXT("Awaken.GameFlow.ContinueAsNewCharacter"),
        TEXT("Awaken.GameFlow.ContinueAsNewCharacter <slot>: continue, and start a player whose Character file was refused as a new character."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.ContinueAsNewCharacter <slot>"));
                return;
            }
            gameFlow->chooseNewCharacterForRefusedFile();
            logResult(TEXT("ContinueAsNewCharacter"), gameFlow->continueGame(args[0]));
        }));

    // Awaken.GameFlow.Reload: stands in for Doc B02's single-player death (TODO_B02)
    FAutoConsoleCommandWithWorldAndArgs reloadCommand(
        TEXT("Awaken.GameFlow.Reload"),
        TEXT("Awaken.GameFlow.Reload: what Doc B02 calls on a single-player death."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                logResult(TEXT("Reload"), gameFlow->requestReloadCurrentSlot());
            }
        }));

    // Awaken.GameFlow.DeleteSlot <slot>: no confirmation here. The real widget asks first (3.1).
    FAutoConsoleCommandWithWorldAndArgs deleteSlotCommand(
        TEXT("Awaken.GameFlow.DeleteSlot"),
        TEXT("Awaken.GameFlow.DeleteSlot <slot>: deletes the slot at once (dev only: the real widget confirms first)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.DeleteSlot <slot>"));
                return;
            }
            logResult(TEXT("DeleteSlot"), gameFlow->deleteSlot(args[0]));
        }));

    // Awaken.GameFlow.ToMenu: the Settings page's exit entry, Quit to Main Menu. No save, no warning (3.9).
    FAutoConsoleCommandWithWorldAndArgs toMenuCommand(
        TEXT("Awaken.GameFlow.ToMenu"),
        TEXT("Awaken.GameFlow.ToMenu: quit to the Main Menu without saving."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                logResult(TEXT("ToMenu"), gameFlow->returnToMainMenu());
            }
        }));

    // Awaken.GameFlow.FailStep <number|off>: break the next restore on purpose
    FAutoConsoleCommandWithWorldAndArgs failStepCommand(
        TEXT("Awaken.GameFlow.FailStep"),
        TEXT("Awaken.GameFlow.FailStep <number|off>: the next restore fails at that step (\"6\" a World step, \"P5c\" a player step)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("Usage: Awaken.GameFlow.FailStep <number|off>"));
                return;
            }
            gameFlow->setDevFailStep(args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase) ? FString() : args[0]);
        }));

    // Awaken.Save.WriteNow (B22 3.4 name): stands in for the hold-to-save at a Save Point (B01 is not built). TODO_B22: move to B22's dev subsystem.
    FAutoConsoleCommandWithWorldAndArgs writeNowCommand(
        TEXT("Awaken.Save.WriteNow"),
        TEXT("Awaken.Save.WriteNow: requestSaveSession for the first local player (stands in for a Save Point)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
            APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(save == nullptr || playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("WriteNow: no Save subsystem or no player."));
                return;
            }
            const FS_SaveResult result = save->requestSaveSession(playerState);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("WriteNow: %s %s"), result.success ? TEXT("accepted") : TEXT("refused:"), *result.failReasonTag.ToString());
        }));

    // Awaken.Save.RoundTrip (B22 3.4 name, B06 co-owner): write, reload, compare. TODO_B22: move to B22's dev subsystem.
    FAutoConsoleCommandWithWorldAndArgs roundTripCommand(
        TEXT("Awaken.Save.RoundTrip"),
        TEXT("Awaken.Save.RoundTrip: write now, reload the slot, and compare day, difficulty and position."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
            const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
            APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(save == nullptr || gameFlow == nullptr || messages == nullptr || playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("RoundTrip: needs the game level with a player."));
                return;
            }
            roundTripBefore = captureSummary(world);
            roundTripSavedHandle.Unregister();
            roundTripReadyHandle.Unregister();

            // 1. wait for the write to finish, 2. reload, 3. when the game is ready again, compare.
            roundTripSavedHandle = messages->RegisterListener<FS_SaveMessage>(T_Save_Completed,
                TFunction<void(FGameplayTag, const FS_SaveMessage&)>([gameInstance, gameFlow, messages](FGameplayTag, const FS_SaveMessage&){
                    roundTripSavedHandle.Unregister();
                    roundTripReadyHandle = messages->RegisterListener<FS_GameFlowEmptyMessage>(T_GameFlow_ReadyForGameplay,
                        TFunction<void(FGameplayTag, const FS_GameFlowEmptyMessage&)>([gameInstance](FGameplayTag, const FS_GameFlowEmptyMessage&){
                            roundTripReadyHandle.Unregister();
                            compareSummaries(roundTripBefore, captureSummary(gameInstance->GetWorld()));
                        }));
                    logResult(TEXT("RoundTrip reload"), gameFlow->requestReloadCurrentSlot());
                }));
            const FS_SaveResult written = save->requestSaveSession(playerState);
            if(!written.success){
                roundTripSavedHandle.Unregister();
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("RoundTrip: the write was refused: %s"), *written.failReasonTag.ToString());
            }
        }));

    // Awaken.GameFlow.CheckParticipants: does a participant exist for every key the restore order expects? (Step 1, item 4)
    FAutoConsoleCommandWithWorldAndArgs checkParticipantsCommand(
        TEXT("Awaken.GameFlow.CheckParticipants"),
        TEXT("Awaken.GameFlow.CheckParticipants: lists every save key the restore order expects and whether a participant exists for it."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(world == nullptr){
                return;
            }
            TSet<FName> worldKeys;
            collectKeys(world->GetGameState(), worldKeys);
            for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::world()){
                if(step.saveKey.IsNone()){
                    continue;
                }
                // Container contents are saved by the inventory registry, a world subsystem, not by a component on the GameState.
                const bool isRegistryKey = step.saveKey == FName(TEXT("Inventory.World"));
                const bool exists = isRegistryKey ? world->GetSubsystem<UInventoryRegistrySubsystem>() != nullptr : worldKeys.Contains(step.saveKey);
                if(exists){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("World key %s: OK"), *step.saveKey.ToString());
                }else{
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("World key %s: MISSING. Step %s (%s) would restore nothing."), *step.saveKey.ToString(), *step.number, *step.label);
                }
            }

            const APlayerController* controller = world->GetFirstPlayerController();
            const APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
            if(playerState == nullptr){
                UE_LOG(LogAwakenGameFlow, Warning, TEXT("No player yet: the Character keys were not checked."));
                return;
            }
            TSet<FName> playerKeys;
            collectKeys(playerState, playerKeys);
            TArray<FName> expected;
            expected.Add(FName(TEXT("Position.Character")));   // UGameFlowPositionSaveParticipant (Step 11)
            for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::player()){
                if(!step.saveKey.IsNone()){
                    expected.Add(step.saveKey);
                }
            }
            for(const FName& key : expected){
                if(playerKeys.Contains(key)){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("Character key %s: OK"), *key.ToString());
                }else if(key == FName(TEXT("Inventory.Character"))){
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("Character key %s: MISSING. The PlayerState has no UPlayerInventoryComponent (Step 1, item 4): step P5c would restore nothing and still log done."), *key.ToString());
                }else{
                    UE_LOG(LogAwakenGameFlow, Error, TEXT("Character key %s: MISSING."), *key.ToString());
                }
            }
        }));

    // Awaken.GameFlow.CheckLoadOrder
    FAutoConsoleCommandWithWorldAndArgs checkLoadOrderCommand(
        TEXT("Awaken.GameFlow.CheckLoadOrder"),
        TEXT("Awaken.GameFlow.CheckLoadOrder: checks the last load against B22's \"B06 Load order\": the world first, then each character, then the cover."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            if(gameFlow == nullptr){
                return;
            }
            FString problem;
            if(FGameFlowRestoreOrder::isLoadTraceInOrder(gameFlow->getLoadTrace(), problem)){
                UE_LOG(LogAwakenGameFlow, Log, TEXT("CheckLoadOrder: PASS (%d events)."), gameFlow->getLoadTrace().Num());
            }else{
                UE_LOG(LogAwakenGameFlow, Error, TEXT("CheckLoadOrder: FAIL: %s"), *problem);
            }
        }));

    // Awaken.GameFlow.Trace
    FAutoConsoleCommandWithWorldAndArgs traceCommand(
        TEXT("Awaken.GameFlow.Trace"),
        TEXT("Awaken.GameFlow.Trace: prints the ordered events of the last load."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(const UGameFlowSubsystem* gameFlow = findGameFlow(world)){
                for(int32 index = 0; index < gameFlow->getLoadTrace().Num(); index++){
                    UE_LOG(LogAwakenGameFlow, Log, TEXT("  %02d  %s"), index, *gameFlow->getLoadTrace()[index]);
                }
            }
        }));

    // Awaken.GameFlow.Dump
    FAutoConsoleCommandWithWorldAndArgs dumpCommand(
        TEXT("Awaken.GameFlow.Dump"),
        TEXT("Awaken.GameFlow.Dump: the state, the slots, what Save has loaded, and the last load's timings."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            UGameFlowSubsystem* gameFlow = findGameFlow(world);
            USaveSubsystem* save = gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
            if(gameFlow == nullptr || save == nullptr){
                return;
            }
            const FS_ActiveSlotInfo active = gameFlow->getActiveSlot();
            const FS_GameFlowTimings& timings = gameFlow->getLastTimings();
            UE_LOG(LogAwakenGameFlow, Log, TEXT("State=%s  Selected='%s'  Active='%s' (isNewGame=%d)"),
                *UEnum::GetValueAsString(gameFlow->getState()), *gameFlow->getSelectedSlotName(), *active.slotName, active.isNewGame ? 1 : 0);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Save: slot='%s'  worldID=%s  counter=%d  usedBackup=%d"),
                *save->getActiveSlotName(), *save->getActiveWorldID().ToString(), save->getWorldSaveCounter(), save->didLastLoadUseBackup() ? 1 : 0);
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Last load: read %.1f ms, level open %.1f ms, world restore %.1f ms, player restore %.1f ms, total %.1f ms"),
                timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs);
        }));
}

#endif
```

### DT.2 Debug view

**`Awaken.Debug.GameFlow`** (0 or 1, owner B06, B22 3.5). It draws on screen, on the local machine only, while it is on: the state, the active slot and whether it is a new game, the last load's timings, and the last ten events of the load trace, so a restore can be explained without reading the log. It is a ticker that exists only while the variable is 1 (Doc02 section 5), the same pattern as `Awaken.Debug.Equipment`.

**`Private/GameFlowSaveSlotFramework/DevTools/GameFlowDebugView.cpp`**

```cpp
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace{
    TAutoConsoleVariable<int32> cvarDebugGameFlow(TEXT("Awaken.Debug.GameFlow"), 0, TEXT("1 = draw the Game Flow state, the active slot, the last load's timings and its trace."), ECVF_Default);
    FTSTicker::FDelegateHandle gameFlowTickerHandle;

    bool drawGameFlowDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        int32 messageKey = 9500;
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            const UWorld* world = context.World();
            const UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
            const UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
            if(gameFlow == nullptr){
                continue;
            }
            const FS_ActiveSlotInfo active = gameFlow->getActiveSlot();
            const FS_GameFlowTimings& timings = gameFlow->getLastTimings();
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::Green, FString::Printf(TEXT("[GameFlow] %s  slot '%s'%s"),
                *UEnum::GetValueAsString(gameFlow->getState()), *active.slotName, active.isNewGame ? TEXT(" (new game)") : TEXT("")));
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White, FString::Printf(TEXT("   last load: read %.0f ms, level %.0f ms, world %.0f ms, players %.0f ms, total %.0f ms"),
                timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs));
            const TArray<FString>& trace = gameFlow->getLoadTrace();
            for(int32 index = FMath::Max(0, trace.Num() - 10); index < trace.Num(); index++){
                GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, FColor::White, FString::Printf(TEXT("   %02d  %s"), index, *trace[index]));
            }
        }
        return true;
    }

    void onGameFlowDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !gameFlowTickerHandle.IsValid()){
            gameFlowTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawGameFlowDebug), 0.25f);   // only while the view is on (Doc02 §5)
        }else if(variable->GetInt() == 0 && gameFlowTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(gameFlowTickerHandle);
            gameFlowTickerHandle.Reset();
        }
    }

    struct FGameFlowDebugRegistrar{
        FGameFlowDebugRegistrar(){
            cvarDebugGameFlow->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onGameFlowDebugChanged));
        }
    };
    FGameFlowDebugRegistrar gameFlowDebugRegistrar;
}

#endif
```

### DT.3 Log category

`LogAwakenGameFlow` (B22 3.6, declared in `GameFlowSubsystem.h`). Every state change has a Log-level line:

| Change | Line (Log level unless noted) |
|---|---|
| State `MainMenu`, `Loading`, `InGame` | `State: X -> Y` |
| A load begins | `Cover up (reason)` |
| The slot is read | timings in the closing `Load timings` line |
| Each World restore step | `World restore step N done` / `skipped (framework not built yet)` |
| New-world setup | `New-world setup done: Time, Weather, Progression.` |
| Each Player restore step | `Player restore step PN done` / `skipped` |
| The spawn rung of a player | `P3 <player>: spawn at rung X` |
| A cover gate opens | `Gate open: Loading.Gate.X` |
| The load is complete | `Load timings: read, level open, world restore, player restore, total` |
| The host's choice | `The host chose a new character for a refused Character file` |
| The Main Menu is up | `The Main Menu is ready.` |
| A refusal | `Warning`: `<Command>: refused: <tag>` |
| A failed load, a failed step, no usable spot, no pawn | `Error` |

### DT.4 Automated tests

Run: `Automation RunTests Awaken.GameFlow`. Six tests, two kinds, as B22 3.7 asks (a normal case, a refusal or edge, a save-and-restore case; at least one that is not tier 1).

| # | Test | Tier | Sets up | Checks |
|---|---|---|---|---|
| 1 | `Awaken.GameFlow.NearestSavePoint` | 1 | Candidate lists, no world | The nearer wins; a tie goes to the earlier placed in either array order; no candidate gives `INDEX_NONE`; the distance is from the saved position |
| 2 | `Awaken.GameFlow.RestoreOrder` | 1 | The order tables | Difficulty, Time, Weather, containers, bags, Progression in that order; one row skipped when Bagless; and the **load-order checker**: a valid trace passes, a World step after `WorldRestored`, a player restore before it, a player restore after `LoadCompleted` and a missing `LoadCompleted` each fail with a reason |
| 3 | `Awaken.GameFlow.PositionRefusal` | 1 | A bare participant object | A wrong-type, an empty and a good snapshot: the first two are refused and leave nothing remembered, the third is kept; `clearRestoredPosition` forgets it |
| 4 | `Awaken.GameFlow.PositionRoundTrip` | **2** | A game instance with a world, a PlayerState with a character | The snapshot holds the pawn's location and yaw; a fresh participant restores it; a player with no pawn writes nothing (Save keeps the previous record); key and scope are right |
| 5 | `Awaken.GameFlow.SafeSpotWorld` | **2** | A game instance with a world: a floor, a solid block, a standing character | Free ground is usable; no ground and a spot inside a block are not; **a character standing on the spot does not block it** (D9); `resolve` gives rung `Saved`, then `GameStart`, then `Unusable`; `findUsableAround` leaves the blocked centre |
| 6 | `Awaken.GameFlow.MissingProgressionRecord` | **2** | A game instance with a world and an `AAwakenGameState`; a World file without, then with, a `Progression` record | Runs the real `runWorldRestoreSteps`. Without a record: the set is seeded, a grant is accepted and the next save writes a record. With one: the restored set is kept |

**`Private/GameFlowSaveSlotFramework/Tests/GameFlowFrameworkTests.cpp`**

```cpp
// Game Flow guide, Dev Tools and Testing DT.4. Run: Automation RunTests Awaken.GameFlow
// Tests 1 to 3 are tier 1 (no world). Tests 4 and 5 are tier 2: they use a real game instance and a real world, as the Inventory and Equipment specs do.
// If the line traces of test 5 never hit, the fixture world has no physics scene; create it with FWorldInitializationValues().CreatePhysicsScene(true).
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StructUtils/InstancedStruct.h"
#include "Components/BoxComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "ProgressionFramework/DA_StartingUnlocks.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "UObject/UnrealType.h"

namespace{
    FS_GameFlowSpotCandidate makeCandidate(double x, double y, int64 placementOrder){
        FS_GameFlowSpotCandidate candidate;
        candidate.location = FVector(x, y, 0.0);
        candidate.placementOrder = placementOrder;
        return candidate;
    }

    int32 indexOfKey(const TArray<FS_GameFlowRestoreStep>& order, const TCHAR* key){
        for(int32 index = 0; index < order.Num(); index++){
            if(order[index].saveKey == FName(key)){
                return index;
            }
        }
        return INDEX_NONE;
    }

    // A real game instance and an empty game world (the pattern of FInventoryTestFixture).
    class FGameFlowTestWorld{
    public:
        explicit FGameFlowTestWorld(FAutomationTestBase& test){
            // The same foreign startup error the Inventory fixture expects: the environment settings asset is not in a bare test run.
            const UAssetManager* manager = UAssetManager::GetIfInitialized();
            const FPrimaryAssetId environmentSettings(FPrimaryAssetType(TEXT("EnvironmentSettings")), FName(TEXT("DA_EnvironmentSettings_Default")));
            if(manager == nullptr || !manager->GetPrimaryAssetPath(environmentSettings).IsValid()){
                test.AddExpectedError(TEXT("DA_EnvironmentSettings_Default is missing"), EAutomationExpectedErrorFlags::Contains, 0);
            }
            gameInstance = NewObject<UGameInstance>(GEngine);
            gameInstance->AddToRoot();
            gameInstance->InitializeStandalone();   // a world context, an empty game world, and the game-instance subsystems
            testWorld = gameInstance->GetWorld();
            testWorld->InitializeActorsForPlay(FURL());
            testWorld->GetWorldSettings()->NotifyBeginPlay();   // actors spawned from here on begin play at once
        }

        ~FGameFlowTestWorld(){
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

        UWorld* world() const{
            return testWorld;
        }

        // A solid box that blocks everything.
        AActor* addBox(const FVector& location, const FVector& extent) const{
            AActor* actor = testWorld->SpawnActor<AActor>(location, FRotator::ZeroRotator);
            UBoxComponent* box = NewObject<UBoxComponent>(actor);
            box->SetBoxExtent(extent);
            box->SetCollisionProfileName(TEXT("BlockAll"));
            actor->SetRootComponent(box);
            box->RegisterComponent();
            box->SetWorldLocation(location);
            return actor;
        }

    private:
        UGameInstance* gameInstance = nullptr;
        UWorld* testWorld = nullptr;
    };
}

// ---- Test 1 (tier 1): the nearest Save Point (R13 3.11, S1-F25) ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowNearestSavePointTest, "Awaken.GameFlow.NearestSavePoint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowNearestSavePointTest::RunTest(const FString& parameters){
    const FVector origin = FVector::ZeroVector;

    TArray<FS_GameFlowSpotCandidate> none;
    TestEqual(TEXT("no Save Point: INDEX_NONE"), FGameFlowSafeSpot::pickNearest(none, origin), static_cast<int32>(INDEX_NONE));

    // The nearer one wins, whatever the order in the array.
    TArray<FS_GameFlowSpotCandidate> two;
    two.Add(makeCandidate(500.0, 0.0, 1));
    two.Add(makeCandidate(100.0, 0.0, 2));
    TestEqual(TEXT("the nearer one wins"), FGameFlowSafeSpot::pickNearest(two, origin), 1);

    // A tie: equal straight-line distance. The EARLIEST placed wins (lowest placementOrder), in either array order.
    TArray<FS_GameFlowSpotCandidate> tieA;
    tieA.Add(makeCandidate(100.0, 0.0, 7));
    tieA.Add(makeCandidate(-100.0, 0.0, 3));
    TestEqual(TEXT("tie: the earlier placed wins"), FGameFlowSafeSpot::pickNearest(tieA, origin), 1);
    TArray<FS_GameFlowSpotCandidate> tieB;
    tieB.Add(makeCandidate(-100.0, 0.0, 3));
    tieB.Add(makeCandidate(100.0, 0.0, 7));
    TestEqual(TEXT("tie: same answer with the array reversed"), FGameFlowSafeSpot::pickNearest(tieB, origin), 0);

    // The distance is measured from the SAVED position, not from the origin.
    TestEqual(TEXT("measured from the saved position"), FGameFlowSafeSpot::pickNearest(two, FVector(450.0, 0.0, 0.0)), 0);
    return true;
}

// ---- Test 2 (tier 1): the restore order and the load-order checker (Doc B06 3.6, B22 "B06 Load order") ----------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowRestoreOrderTest, "Awaken.GameFlow.RestoreOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowRestoreOrderTest::RunTest(const FString& parameters){
    const TArray<FS_GameFlowRestoreStep>& world = FGameFlowRestoreOrder::world();
    const int32 difficulty = indexOfKey(world, TEXT("Difficulty"));
    const int32 time = indexOfKey(world, TEXT("Time"));
    const int32 weather = indexOfKey(world, TEXT("Weather"));
    const int32 containers = indexOfKey(world, TEXT("Inventory.World"));
    const int32 progression = indexOfKey(world, TEXT("Progression"));
    int32 bags = INDEX_NONE;
    for(int32 index = 0; index < world.Num(); index++){
        if(world[index].isWorldBags){
            bags = index;
        }
    }

    TestTrue(TEXT("every key with a built framework is in the table"), difficulty != INDEX_NONE && time != INDEX_NONE && weather != INDEX_NONE && containers != INDEX_NONE && progression != INDEX_NONE && bags != INDEX_NONE);
    TestTrue(TEXT("Difficulty before Time: nothing that reads difficulty runs first (step 2)"), difficulty < time);
    TestTrue(TEXT("Time before Weather (step 3 before 4): every later timer is against this clock"), time < weather);
    TestTrue(TEXT("Weather before containers"), weather < containers);
    TestTrue(TEXT("containers before the bags lying in the world (step 8 before 11)"), containers < bags);
    TestTrue(TEXT("the unlocked set last, before any player can use an unlock (step 12)"), bags < progression);

    // R04-R08-IG15: timed effects before stats; the Inventory row is the one skipped when the world bag won.
    const TArray<FS_GameFlowRestoreStep>& player = FGameFlowRestoreOrder::player();
    TestTrue(TEXT("the player table has rows"), player.Num() > 0);
    int32 skipRows = 0;
    for(const FS_GameFlowRestoreStep& step : player){
        if(step.skipWhenBagless){
            skipRows++;
            TestEqual(TEXT("only Inventory.Character is skipped when Bagless"), step.saveKey, FName(TEXT("Inventory.Character")));
        }
    }
    TestEqual(TEXT("exactly one row is skipped when Bagless"), skipRows, 1);

    // The load-order checker: world first, then each character, then the cover.
    FString problem;
    const TArray<FString> good = {TEXT("LoadStarted"), TEXT("SlotRead"), TEXT("W2"), TEXT("W2b skipped"), TEXT("W3"), TEXT("W12"), TEXT("WorldRestored"),
        TEXT("P1 Host"), TEXT("P2 File"), TEXT("P4 Host"), TEXT("P3 Saved"), TEXT("P5c"), TEXT("P6 Host"), TEXT("Gate:Loading.Gate.SaveRestored"),
        TEXT("LoadCompleted"), TEXT("CoverGone"), TEXT("ReadyForGameplay")};
    TestTrue(TEXT("a correct trace passes"), FGameFlowRestoreOrder::isLoadTraceInOrder(good, problem));

    const TArray<FString> worldLate = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("W3"), TEXT("P1 Host"), TEXT("LoadCompleted")};
    TestFalse(TEXT("a World step after WorldRestored fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(worldLate, problem));
    const TArray<FString> playerEarly = {TEXT("LoadStarted"), TEXT("W2"), TEXT("P1 Host"), TEXT("WorldRestored"), TEXT("LoadCompleted")};
    TestFalse(TEXT("a player restore before the world is restored fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(playerEarly, problem));
    const TArray<FString> playerLate = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("P1 Host"), TEXT("LoadCompleted"), TEXT("P5c")};
    TestFalse(TEXT("a player restore after LoadCompleted fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(playerLate, problem));
    const TArray<FString> neverCompleted = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("P1 Host")};
    TestFalse(TEXT("a trace with no LoadCompleted fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(neverCompleted, problem));
    TestFalse(TEXT("the reason is written down"), problem.IsEmpty());

    // A new game has no World steps: only the setup entry.
    const TArray<FString> newGame = {TEXT("LoadStarted"), TEXT("NewWorldSetup"), TEXT("WorldRestored"), TEXT("P1 Host"), TEXT("P6 Host"), TEXT("LoadCompleted"), TEXT("CoverGone")};
    TestTrue(TEXT("a new-game trace passes"), FGameFlowRestoreOrder::isLoadTraceInOrder(newGame, problem));
    return true;
}

// ---- Test 3 (tier 1): the position participant refuses what it cannot read ------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowPositionRefusalTest, "Awaken.GameFlow.PositionRefusal", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowPositionRefusalTest::RunTest(const FString& parameters){
    UGameFlowPositionSaveParticipant* participant = NewObject<UGameFlowPositionSaveParticipant>(GetTransientPackage());
    FVector location = FVector::ZeroVector;
    float yaw = 0.0f;

    // A snapshot of another struct type: refused, and nothing is remembered.
    const FInstancedStruct wrongType = FInstancedStruct::Make(FS_GameFlowEmptyMessage());
    TestFalse(TEXT("a snapshot of the wrong type is refused"), participant->restoreFromSnapshot_Implementation(wrongType, 1));
    TestFalse(TEXT("and nothing is remembered"), participant->getRestoredPosition(location, yaw));

    // An empty snapshot: refused as well.
    const FInstancedStruct empty;
    TestFalse(TEXT("an empty snapshot is refused"), participant->restoreFromSnapshot_Implementation(empty, 1));
    TestFalse(TEXT("and nothing is remembered after it either"), participant->getRestoredPosition(location, yaw));

    // A good snapshot is kept, and clearRestoredPosition forgets it.
    FS_GameFlowPositionRecord record;
    record.location = FVector(10.0, 20.0, 30.0);
    record.yaw = 45.0f;
    const FInstancedStruct good = FInstancedStruct::Make(record);
    TestTrue(TEXT("a good snapshot is accepted"), participant->restoreFromSnapshot_Implementation(good, 1));
    TestTrue(TEXT("and remembered"), participant->getRestoredPosition(location, yaw));
    TestEqual(TEXT("location"), location, record.location);
    TestEqual(TEXT("yaw"), yaw, record.yaw);
    participant->clearRestoredPosition();
    TestFalse(TEXT("clearRestoredPosition forgets it"), participant->getRestoredPosition(location, yaw));
    return true;
}

// ---- Test 4 (tier 2): the position survives a save and a restore on a real PlayerState and pawn ---------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowPositionRoundTripTest, "Awaken.GameFlow.PositionRoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowPositionRoundTripTest::RunTest(const FString& parameters){
    FGameFlowTestWorld fixture(*this);
    UWorld* world = fixture.world();

    APlayerState* playerState = world->SpawnActor<APlayerState>();
    ACharacter* character = world->SpawnActor<ACharacter>(FVector(123.0, 456.0, 789.0), FRotator(0.0f, 90.0f, 0.0f));
    TestNotNull(TEXT("the PlayerState and the character exist"), playerState);
    TestNotNull(TEXT("the character exists"), character);
    if(playerState == nullptr || character == nullptr){
        return false;
    }
    character->SetPlayerState(playerState);   // also tells the PlayerState which pawn is its own

    UGameFlowPositionSaveParticipant* participant = NewObject<UGameFlowPositionSaveParticipant>(playerState);
    TestEqual(TEXT("the key"), participant->saveKey, FName(TEXT("Position.Character")));
    TestTrue(TEXT("the scope is Character"), participant->scope == E_SaveScope::Character);

    FInstancedStruct snapshot;
    TestTrue(TEXT("a player with a pawn writes a record"), participant->getSnapshotForSave_Implementation(snapshot));
    const FS_GameFlowPositionRecord* record = snapshot.GetPtr<FS_GameFlowPositionRecord>();
    TestNotNull(TEXT("the record has the right type"), record);
    if(record != nullptr){
        TestTrue(TEXT("the record holds the pawn's location"), record->location.Equals(character->GetActorLocation(), 0.5));
        TestEqual(TEXT("the record holds the pawn's yaw"), record->yaw, 90.0f, 0.5f);
    }

    // The pawn is gone (a new session): a fresh participant restores the position from the snapshot.
    UGameFlowPositionSaveParticipant* fresh = NewObject<UGameFlowPositionSaveParticipant>(playerState);
    TestTrue(TEXT("the snapshot is accepted"), fresh->restoreFromSnapshot_Implementation(snapshot, 1));
    FVector restoredLocation = FVector::ZeroVector;
    float restoredYaw = 0.0f;
    TestTrue(TEXT("the position is remembered"), fresh->getRestoredPosition(restoredLocation, restoredYaw));
    TestTrue(TEXT("the same location"), restoredLocation.Equals(character->GetActorLocation(), 0.5));
    TestEqual(TEXT("the same yaw"), restoredYaw, 90.0f, 0.5f);

    // A player with no pawn (Downed, away, not spawned) writes nothing, so Save keeps the previous record.
    APlayerState* noPawn = world->SpawnActor<APlayerState>();
    UGameFlowPositionSaveParticipant* idle = NewObject<UGameFlowPositionSaveParticipant>(noPawn);
    FInstancedStruct unused;
    TestFalse(TEXT("a player with no pawn writes no record"), idle->getSnapshotForSave_Implementation(unused));
    return true;
}

// ---- Test 5 (tier 2): the safe-position rule against a real world --------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowSafeSpotWorldTest, "Awaken.GameFlow.SafeSpotWorld", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowSafeSpotWorldTest::RunTest(const FString& parameters){
    FGameFlowTestWorld fixture(*this);
    UWorld* world = fixture.world();

    fixture.addBox(FVector(0.0, 0.0, -50.0), FVector(2000.0, 2000.0, 50.0));   // a floor, its top at z = 0
    fixture.addBox(FVector(500.0, 0.0, 0.0), FVector(60.0, 60.0, 300.0));   // a tall solid block: a piece or a rock on the spot

    FVector spot = FVector::ZeroVector;
    TestTrue(TEXT("free ground is usable"), FGameFlowSafeSpot::isUsable(world, FVector(0.0, 0.0, 50.0), spot));
    TestTrue(TEXT("the spot rests on the floor, not inside it"), spot.Z > 80.0 && spot.Z < 110.0);
    TestFalse(TEXT("no ground is not usable"), FGameFlowSafeSpot::isUsable(world, FVector(9000.0, 9000.0, 50.0), spot));
    TestFalse(TEXT("a spot inside a solid block is not usable"), FGameFlowSafeSpot::isUsable(world, FVector(500.0, 0.0, 50.0), spot));

    // Decision D9: a pawn standing on the spot does not make it unusable (another player, an idle NPC).
    ACharacter* bystander = world->SpawnActor<ACharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
    TestNotNull(TEXT("a character stands on the spot"), bystander);
    TestTrue(TEXT("a pawn on the spot does not block it"), FGameFlowSafeSpot::isUsable(world, FVector(0.0, 0.0, 50.0), spot));

    // The ladder.
    const FVector freeSpot(0.0, 0.0, 50.0);
    const FVector blockedSpot(500.0, 0.0, 50.0);
    const FVector gameStart(200.0, 0.0, 50.0);
    FS_GameFlowSpotResult result = FGameFlowSafeSpot::resolve(world, true, freeSpot, gameStart);
    TestTrue(TEXT("a usable saved spot is used"), result.found && result.rung == E_GameFlowSpotRung::Saved);
    result = FGameFlowSafeSpot::resolve(world, true, blockedSpot, gameStart);
    TestTrue(TEXT("a blocked saved spot falls back to the game start (no Save Point in this world)"), result.found && result.rung == E_GameFlowSpotRung::GameStart);
    result = FGameFlowSafeSpot::resolve(world, false, blockedSpot, gameStart);
    TestTrue(TEXT("a new character starts at the game start"), result.found && result.rung == E_GameFlowSpotRung::GameStart);
    result = FGameFlowSafeSpot::resolve(world, true, FVector(9000.0, 9000.0, 50.0), FVector(9500.0, 9500.0, 50.0));
    TestFalse(TEXT("nothing usable anywhere is reported"), result.found);
    TestTrue(TEXT("and the rung says so"), result.rung == E_GameFlowSpotRung::Unusable);
    TestTrue(TEXT("the caller still gets the game start"), result.location.Equals(FVector(9500.0, 9500.0, 50.0), 0.5));

    // A blocked game start: the nearest usable spot in the rings around it.
    FVector found = FVector::ZeroVector;
    TestTrue(TEXT("a free spot is found around a blocked centre"), FGameFlowSafeSpot::findUsableAround(world, FVector(500.0, 0.0, 0.0), found));
    TestTrue(TEXT("and it is outside the block"), FMath::Abs(found.X - 500.0) > 60.0 || FMath::Abs(found.Y) > 60.0);
    return true;
}

// ---- Test 6 (tier 2): a World file with no Progression record is seeded (R06 guide 8.1 and 8.4) ---------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowMissingProgressionRecordTest, "Awaken.GameFlow.MissingProgressionRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowMissingProgressionRecordTest::RunTest(const FString& parameters){
    const FGameplayTag sawmill = FGameplayTag::RequestGameplayTag(FName(TEXT("Progression.Blueprint.Building.Sawmill")), false);
    const FGameplayTag stoneWall = FGameplayTag::RequestGameplayTag(FName(TEXT("Progression.Blueprint.Building.StoneWall")), false);
    if(!sawmill.IsValid() || !stoneWall.IsValid()){
        AddWarning(TEXT("Skipped: the content tags Progression.Blueprint.Building.Sawmill and StoneWall are needed."));
        return true;
    }

    // Setup data other frameworks still miss in this project. It is logged when the game instance and the GameState start and has nothing to do with
    // this test. -1 = ignored when it comes, not required.
    const TCHAR* foreignErrors[] = {TEXT("Difficulty data check failed"), TEXT("Survival Tick framework"), TEXT("no meter data"), TEXT("DA_UIConfig"), TEXT("DA_SettingsConfig")};
    for(const TCHAR* foreignError : foreignErrors){
        AddExpectedError(foreignError, EAutomationExpectedErrorFlags::Contains, -1, false);
    }

    // One loaded world: a fresh GameState whose starting set is Sawmill, and a World file with or without a Progression record.
    auto runCase = [&](bool fileHasRecord){
        const FString label = fileHasRecord ? TEXT("with a record: ") : TEXT("without a record: ");
        FGameFlowTestWorld fixture(*this);
        UGameInstance* gameInstance = fixture.world()->GetGameInstance();
        UGameFlowSubsystem* gameFlow = gameInstance->GetSubsystem<UGameFlowSubsystem>();
        USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>();
        fixture.world()->SpawnActor<AAwakenGameState>();
        UProgressionComponent* progression = UProgressionComponent::findProgression(gameInstance);
        FObjectPropertyBase* loadedWorld = FindFProperty<FObjectPropertyBase>(USaveSubsystem::StaticClass(), TEXT("loadedWorld"));
        FObjectPropertyBase* startingUnlocks = FindFProperty<FObjectPropertyBase>(UProgressionComponent::StaticClass(), TEXT("loadedStartingUnlocks"));
        if(!TestTrue(label + TEXT("the test world is complete"), gameFlow != nullptr && save != nullptr && progression != nullptr && loadedWorld != nullptr && startingUnlocks != nullptr)){
            return;
        }

        UDA_StartingUnlocks* startingSet = NewObject<UDA_StartingUnlocks>(progression);
        startingSet->startingTags.AddTag(sawmill);
        startingUnlocks->SetObjectPropertyValue_InContainer(progression, startingSet);

        UAwakenWorldSave* file = NewObject<UAwakenWorldSave>(save);
        if(fileHasRecord){
            FS_ProgressionSaveRecord record;
            record.unlockedTags.Add(stoneWall.GetTagName());
            file->setSnapshot(TEXT("Progression"), 1, FInstancedStruct::Make(record));
        }
        loadedWorld->SetObjectPropertyValue_InContainer(save, file);

        TestFalse(label + TEXT("not ready before the restore"), progression->isReady());
        TestTrue(label + TEXT("the World restore succeeds"), gameFlow->runWorldRestoreSteps());
        TestTrue(label + TEXT("the unlocked set is ready after the restore"), progression->isReady());
        TestTrue(label + TEXT("the starting set is unlocked"), progression->isUnlocked(sawmill));
        TestEqual(label + TEXT("StoneWall is unlocked only when the file says so"), progression->isUnlocked(stoneWall), fileHasRecord);
        if(!fileHasRecord){
            TestTrue(label + TEXT("a grant is accepted"), progression->grantUnlock(stoneWall).success);
        }
        TestEqual(label + TEXT("the set holds exactly the two tags"), progression->getAllUnlocked().Num(), 2);
        // The participant refuses to write an unseeded set, so the next save would have no record either.
        FInstancedStruct snapshot;
        const AAwakenGameState* gameState = fixture.world()->GetGameState<AAwakenGameState>();
        USaveParticipantComponent* participant = nullptr;
        for(UActorComponent* component : gameState->GetComponents()){
            USaveParticipantComponent* candidate = Cast<USaveParticipantComponent>(component);
            if(candidate != nullptr && IBPI_SaveParticipant::Execute_getSaveKey(candidate) == FName(TEXT("Progression"))){
                participant = candidate;
            }
        }
        TestTrue(label + TEXT("the next save writes a Progression record"), participant != nullptr && IBPI_SaveParticipant::Execute_getSnapshotForSave(participant, snapshot));
    };
    runCase(false);
    runCase(true);
    return true;
}

#endif
```

The `NearestSavePoint` rung with a real `ASavePoint` is covered by manual test 8, because spawning a Save Point needs its own setup.

### DT.5 Manual tests (single player)

**Set up once:** (a) a minimal **menu level**: an empty map whose GameMode Override is the Blueprint of `AwakenMainMenuGameMode` (Step 13.3); (b) Project Settings → Awaken → Game Flow: `mainMenuLevel` and `gameLevel` (your TestMap); (c) the GameState and PlayerState Blueprints rebuilt after Step 11.2, with exactly one inventory component (Step 1, item 4). Run in **Standalone Game** or PIE starting in the **menu** level. Use the Output Log filter `LogAwakenGameFlow`, and `Awaken.Debug.GameFlow 1` to watch the state.

| # | Do | Expect |
|---|---|---|
| 1 | Build. Project Settings → Gameplay Tags. | `GameFlow.LoadStarted`, `LoadCompleted`, `ReadyForGameplay`, `WorldRestored`, `LoadFailed`, `GameFlow.FailReason.*` exist. |
| 2 | **Dev path.** Press Play in the **game level** (no menu, no slot). Then `Awaken.GameFlow.CheckParticipants`. | Warning "a new world with no slot". `New-world setup done`. `P5c done`, `P5d done`; P5a, P5b "skipped (framework not built yet)". The player spawns at the PlayerStart. State Loading → InGame. `CheckParticipants` shows **no MISSING line** (a missing `Inventory.Character` is an ERROR with the Step 1 hint). `Awaken.Save.WriteNow` answers `refused: Save.FailReason.NoActiveSlot`. |
| 3 | **New game.** From the menu level: `Awaken.GameFlow.StartNew TestSlot Hard`. | State Loading, the cover log line, the game level opens. `New-world setup done`, `P3 ...: spawn at rung GameStart`, `LoadCompleted`, then state InGame (after `CoverGone`). `Awaken.Difficulty.Dump` shows **Hard**. |
| 4 | **Round trip, with a bag item.** In the game: give the player one item (your item dev command), `Awaken.Time.SetDay 5`, walk somewhere, `Awaken.Save.WriteNow`, wait for Save.Completed, `Awaken.GameFlow.ToMenu`, then `Awaken.GameFlow.Continue TestSlot`. Then `Awaken.GameFlow.Trace` and `Awaken.GameFlow.CheckLoadOrder`. | The trace reads: `LoadStarted, SlotRead, W2, W2b skipped, W3, W4, W5-W7 skipped, W8, W9-W10 skipped, W11, W12, WorldRestored, P1, P2 File, P4, P3 Saved, Gate PawnReady, P5a/P5b skipped, P5c, P5d, P6, Gate CharacterRestored, Gate SaveRestored, LoadCompleted, CoverGone, ReadyForGameplay`. `CheckLoadOrder` says **PASS** (B22 "B06 Load order"). Time is day 5, difficulty Hard, the player stands where they saved. **The item is back in the bag**: this is the check that proves `Inventory.Character` restores. Run `Awaken.Save.RoundTrip` too: PASS for position, difficulty and day. |
| 5 | `Awaken.GameFlow.StartNew TestSlot` again (now it has files). | Refused: `Save.FailReason.SlotNotEmpty`. State stays MainMenu. |
| 6 | **Never saved.** `StartNew Fresh1 Survival`, then `ToMenu` with no save, then `Continue Fresh1`. | Starts the opening state: no restore, **Survival** again (D3). Quit the editor and repeat `Continue Fresh1`: warning "no new-game settings are known: Normal, all meters on". |
| 7 | `Awaken.GameFlow.DeleteSlot TestSlot` from the menu, then `Continue TestSlot`. | Delete accepted; Continue now starts the opening state (the slot has no files). |
| 8 | **Blocked spot.** Save, `ToMenu`, set `Awaken.GameFlow.DevBlockSavedSpot 1`, `Continue`. Then put an `ASavePoint` in the level and repeat. | `Dev BlockSavedSpot: a solid box was placed`, then `P3 ...: spawn at rung GameStart`. With the Save Point in the level: rung `NearestSavePoint`, the pawn beside it. Never inside the box. Set the variable back to 0: rung `Saved`. |
| 9 | **Reload.** In the game: `Awaken.Save.WriteNow`, move away, `Awaken.GameFlow.Reload`. | The level reloads (a real reload, not a respawn), the player is back at the saved spot. If the level does **not** reload, add `"?restart"` (Step 7 note). Repeat on a never-saved slot: the player restarts at the opening state and the **difficulty is unchanged**. |
| 10 | **Reload while a write runs.** `Awaken.Save.WriteNow` and `Reload` in the same moment. | The reload waits for the write (no error), then reloads. The saved spot is the new one. |
| 11 | **Damaged slot.** Close the game. Corrupt the World file of `Saved/SaveGames/Awaken/TestSlot/Current/`. `Continue TestSlot`. | The Backup is used if it exists (`Dump` shows `usedBackup=1`, and `LoadCompleted` carries `usedBackup`). With Current **and** Backup damaged: the cover goes up, then **`GameFlow.LoadFailed` with `Save.FailReason.SlotUnreadable`**, state back to MainMenu, **no file deleted or changed**. |
| 12 | **A failing step.** `Awaken.GameFlow.FailStep 6`, then `Continue` a saved slot. Repeat with `Awaken.GameFlow.FailStep P5c`. Then `FailStep off`. | `DevFailStep: ... is made to fail`, "Load failed: GameFlow.FailReason.WorldRestoreFailed (or PlayerRestoreFailed). Nothing was written or deleted.", `GameFlow.LoadFailed` fires, the game returns to the menu, the slot's files are untouched. |
| 13 | **A refused Character file.** Close the game. Corrupt the slot's **Character** file (not World). `Continue TestSlot`. Then `Awaken.GameFlow.ContinueAsNewCharacter TestSlot`. | The first: load failed `Save.FailReason.CorruptFile`, nothing overwritten, back in the menu. The second: the game loads and the player is a **new character** (empty bag, game-start spot), the refused file still on disk. |
| 14 | **Back to the menu.** From the game: `ToMenu`, wait, then `StartNew Another`. | State is Loading until the menu GameMode calls `notifyMainMenuReady`, then MainMenu; the second command is accepted. A command sent while Loading is refused `GameFlow.FailReason.Busy`. |
| 15 | **The hitch.** After any `Continue`, run `Awaken.GameFlow.Dump`. | The `Last load:` line gives the read, level open, world restore and player restore times. Write them down on the test machine (B22 Index A100). |
| 16 | `Automation RunTests Awaken.GameFlow`. | Five tests pass. |

### DT.6 Two-player check (a listen server plus one client)

B20 is not built, so co-op is checked in the editor: PIE with **Number of Players 2**, **Play As Listen Server**, and `Awaken.Handshake.DevAdmitAll 1` on the host. Start in the **game level** (the dev path).

| Step | Do | The host sees | The client must see |
|---|---|---|---|
| 1 | Press Play. | `Awaken.GameFlow.Trace`: the host's `P1` to `P6`, then `LoadCompleted`; the guest's `P1` to `P6` come later, each after `WorldRestored`. `CheckLoadOrder` PASS. | The client is **held** until the host's world is restored, then its pawn appears at the PlayerStart. It runs **no restore of its own**: `Awaken.GameFlow.Dump` on the client shows state `MainMenu` and no active slot (the guest-side messages are `TODO_B20`). |
| 2 | On the client type `Awaken.GameFlow.StartNew X`. | Nothing. | `refused: GameFlow.FailReason.NotAuthority`. |
| 3 | Walk both players to the **same spot**, within 30 cm of each other. On the host: `Awaken.Save.WriteNow`. | Save writes the host's and the guest's Character files (Save). | Nothing special; no hitch beyond the write. |
| 4 | On the host: `Awaken.GameFlow.ToMenu`, then `Continue` the slot (single-player menu path; the guest is not part of it). | The host's `P3` rung is **`Saved`**, not a fallback. | n/a (the client left with the level). |
| 5 | **Pawns do not block each other (D9).** Repeat 1 to 3 with both players saved side by side, then restore the world with both. | The first restored pawn does not make the second's saved spot unusable: both `P3` lines say rung `Saved`. | The client's pawn stands where it saved, beside the host's. |
| 6 | Close the client, reopen it, join again (same dev identity). | The guest's restore runs as a later player; `P2 HeldState` (within the hold) or `P2 File`. | The client returns to its last spot with its bag. If your PIE client gets a **new** identity on each join, it comes back as a new character: that is the Handshake's dev identity, not B06. |
| 7 | A guest whose restore fails: `Awaken.GameFlow.FailStep P5c` on the host, then a guest joins. | The guest is **kicked** with the reason; the host's own game is not disturbed. | The client is disconnected. |

### DT.7 Done when

* Every command of DT.1 runs, including the three that break things on purpose (`FailStep`, `DevBlockSavedSpot`, a corrupt file in tests 11 and 13).
* `Awaken.Debug.GameFlow 1` draws the state and the trace.
* `Automation RunTests Awaken.GameFlow` passes all five tests.
* `Awaken.GameFlow.CheckParticipants` shows no MISSING line, and manual test 4 brought the bag item back.
* `Awaken.GameFlow.CheckLoadOrder` says PASS after a Continue and after a New Game.
* The two-player check of DT.6 has been done, and the load timings of test 15 are written down.
