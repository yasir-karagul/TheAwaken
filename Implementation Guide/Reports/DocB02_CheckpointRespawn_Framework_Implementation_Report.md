# Implementation Report — Doc B02 Checkpoint & Respawn Framework

**Guide:** `Implementation Guide/TheAwaken_DocB02_StepByStep_Implementation_Guide.md` (sections CP0–CP10)
**Date:** 2026-11-29 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The Checkpoint & Respawn framework is implemented as the guide describes:
- **Life state:** the life state moves from the TEMPORARY field on `AAwakenPlayerState` to a replicated `UPlayerLifeComponent`.
- **Downed and revive:** in co-op, with a real-time bleed-out.
- **Death:** classified as Enemy or Friendly (dungeons always Enemy). Single-player reloads the save; co-op leaves the bag at the death spot.
- **Arrival:** an arrival ladder (checkpoint → Save Point → game start → released), then the respawn state.
- **Restrained and escape:** Restrained at Enemy checkpoints, with a 3 s escape hold on the checkpoint.
- **Death bag:** a registry and actor (owner-only pick-up, settling), saved through R13.
- **Away players:** the capture and restore of a player who leaves while Downed or Restrained.
- **Tools and tests:** dev commands, a debug view, tier-1 and tier-2 tests.

The editor content and a test map were created headlessly.

| Result | State |
| --- | --- |
| Editor Development build | Clean, no warnings (after one UHT include-order fix, section 4) |
| Whole-module unity stress build | Clean |
| `Awaken.Checkpoint` automation | **16 / 16** (4 tier-1, 12 tier-2) |
| Groups re-run | Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Building 18/18, Survival 6/6, GameFlow 5/5, Save 8/8, Combat 4/4, Interaction 9/9, Session 6/6, Dialogue 6/6 |
| Content (rules, vibes, dungeon table, checkpoint list, test map) | Done (section 5) |
| CP10.6 offline acceptance | Step 1 verified, plus `Death.Force` friendly / enemy / dungeon (section 6) |
| CP10.6 multiplayer steps 3–10 | Not done (listen server + client) |

---

## 2. Files created (B02 framework)

### Public — `Source/TheAwaken/Public/CheckpointRespawnFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `CheckpointLog.h` | 10 | `LogAwakenCheckpoint` and `CHECKPOINT_LOG` (adds the machine role) |
| `UCheckpointSettings.h` | 28 | Project Settings → Game → Awaken Checkpoint: rules asset, dungeon table, per-map checkpoint lists |
| `03Interfaces/BPI_CheckpointGuardService.h` | 24 | Outgoing seam for B12 / R14 guards (CD17) |
| `03Interfaces/BPI_AwayDeathResolver.h` | 25 | Outgoing seam for B20's away players (CD16) |
| `DA_CheckpointRules.h` | 59 | Every number (CD21), with a run-time `validate()` (S2-F16, S2-F07) |
| `DA_CheckpointList.h` | 22 | One list per map (CD6) |
| `BFL_CheckpointValidation.h` | 17 | Data checks (Doc02 19.8) |
| `PlayerLifeComponent.h` | 68 | The one replicated owner of `E_PlayerLifeState`, the Incapacitated tag, the movement lock, the messages (CD1, CD2, CD22) |
| `CheckpointServices.h` | 69 | Game-instance services: R01's player-state query, the bag service bridge, R13's bag provider bridge, the R13 save gate (CD18, CD19) |
| `DeathBagSubsystem.h` | 57 | The host bag registry, save records, settling (CD18) |

### Public — filled (they existed empty or as TEMPORARY shells)

| File | Change |
| --- | --- |
| `00Enums/E_CheckpointRespawnFramework.h` | `E_PlayerLifeState` is now B02's own (TEMPORARY note removed); `E_CheckpointType` and `E_ArrivalRung` added |
| `01Structs/S_CheckpointRespawnFramework.h` | +152: records, dungeon rows, the resolution result, the Downed state, messages, the two delegates, and the CP9.1 `FS_HeldLifeState` |
| `02Tags/T_CheckpointRespawnFramework.h` | +31: `Checkpoint.*` messages, vibes, sources, fail reasons |
| `DA_CheckpointVibeDefinition.h` | +28 (B02 3.3) |
| `CheckpointActor.h` | +69: the checkpoint, plus CP7.1 (`IBPI_Interactable` + `IBPI_InteractableHoldToActivate`, the escape target) |
| `CheckpointSubsystem.h` | +139: registry, nearest, classify, game start, plus every header addition from CP5.2, CP6.1, CP9.2, CP9.4 and CP9.5; includes `S_CombatFramework.h` |
| `DownedComponent.h` | TEMPORARY shell replaced (B02 4.4); `enterDownedState` takes an optional duration (CP9.2) |
| `DeathBagActor.h` | +49 (B02 4.3, owner-only pick-up hold) |

### Private — `Source/TheAwaken/Private/CheckpointRespawnFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `CheckpointLog.cpp`, `UCheckpointSettings.cpp` | 3, 5 | Log category; settings constructor |
| `02Tags/T_CheckpointRespawnFramework.cpp` | 23 | Tag definitions |
| `DA_CheckpointRules.cpp`, `DA_CheckpointList.cpp`, `BFL_CheckpointValidation.cpp` | 53, 32, 63 | Data and checks |
| `CheckpointActor.cpp` | 127 | Id on placement and duplication, records, the CP7.2 escape interaction |
| `CheckpointSubsystem.cpp` | 177 | Records, dungeons, nearest, classification, game start. The Combat listeners are registered in `OnWorldBeginPlay` and released in `Deinitialize` (CP5.2) |
| `CheckpointSubsystemDeath.cpp` | 674 | Assembled from CP5.3, CP6.2 (replacing the empty `onCombatDeath`) and CP9.3–CP9.5. It holds: the HP-depleted entry and the death; the single-player reload; the bag detach with retries (plus the CP9.5 `pendingBagRetries` / `abandonedBagRetries` bookkeeping); the arrival ladder, respawn state, vibe, guards and Restrained; the held-state capture and restore; `getHealthForCapture`; `resetForNewCharacter` |
| `PlayerLifeComponent.cpp`, `CheckpointServices.cpp`, `DownedComponent.cpp` | 178, 154, 235 | The life state, the services and bridges, Downed and revive |
| `DeathBagSubsystem.cpp`, `DeathBagActor.cpp` | 217, 129 | The bag registry and actor |
| `Stubs/CheckpointStubs.h/.cpp` | 34, 23 | `UStubCheckpointGuardService`, `UStubAwayDeathResolver` |
| `DevTools/CheckpointDevCommands.cpp` | 162 | `Awaken.Death.Force`, `Awaken.Checkpoint.Down/Revive/Escape/List/Validate/BuildList` |
| `DevTools/CheckpointDebugView.cpp` | 96 | `Awaken.Debug.Checkpoints` (the guide gave only the drawing; wrapped in R02's debug-view pattern) |
| `Tests/CheckpointRulesTests.cpp` | 85 | Tier 1: Classify, Nearest, DataCheck, and the fourth test the guide asks for (RulesAsset) |
| `Tests/CheckpointSpec.cpp` | 337 | Tier 2 (written from the guide's table, section 4) |

---

## 3. Files changed outside B02

| File | Owner | Change |
| --- | --- | --- |
| `Public/GameFrameworkClassTable/AwakenPlayerState.h` / `.cpp` | B19 (Mohamed) | The TEMPORARY `lifeState` member is removed. A `life` subobject (`UPlayerLifeComponent`, "Life") is added, and `getLifeState` / `setLifeState` forward to it. The old side effects (`vitalsRegen->reevaluate`, `AAreaTriggerVolume::recheckPlayer`) move to `handleLifeStateChanged`, bound in `BeginPlay` (CP4.2). The seven readers are unchanged |
| `Public/GameFrameworkClassTable/AwakenCharacter.h` / `.cpp` | B19 (Mohamed) | The character implements `IBPI_Interactable` + `IBPI_InteractableHoldToActivate`: a Downed character offers `Interaction.Revive`, forwarded to `downed` (CP5.4). The `downed` member is now the real `UDownedComponent` |
| `Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp` | B06 (Mohamed) | The P3 game start comes from `UCheckpointSubsystem::getGameStartTransform`, falling back to `FindPlayerStart` (CP3.2, `TODO_B02` removed) |
| `Private/SurvivalTickFramework/SurvivalMeterComponent.cpp` + `.h` comment | B03 (Mohamed) | `applyRespawnState` raises hunger and thirst to *at least* the percent and never lowers them (CD20, S2-F16) |
| `Private/ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h/.cpp` | R01 test stub | `lifeComponent` (CP4.3) |
| `Private/ItemInventoryFramework/Stubs/AInventoryTestCharacter.h/.cpp` | R01 test stub | `downedComponent` (CP10.4) |
| `Private/ItemInventoryFramework/Tests/InventoryTestFixture.cpp` | R01 tests | Re-registers `UStubPlayerStateQuery` and `UStubBagActorService` after the game instance starts, so R01 / B07 / R02 specs keep reading their stubs (CP4.3) |
| `Config/DefaultGame.ini` | shared | `PrimaryAssetTypesToScan` entry `CheckpointRules` (`/Game/Awaken/Checkpoint`), and a `[/Script/TheAwaken.CheckpointSettings]` block (rules, dungeon table, `DA_CheckpointList_TestMap_Checkpoint`) |

`TheAwaken.Build.cs` was not changed: `UnrealEd` was already added for editor builds (needed by `Awaken.Checkpoint.BuildList`).

---

## 4. Deviations from the guide

1. **Include order (UHT).** Two headers got their new `#include`s after the `.generated.h` line, and UHT refused the build. The generated include was moved back to last. No other code fix was needed: the guide's code compiled as written.
2. **Tier-2 test floor.** The guide's helper spawns the floor deferred and sets the mesh before `FinishSpawning`, which UE 5.8 refuses (the same problem found in B01). The spec uses B01's fix instead: a Movable mesh with the `BlockAll` profile, pushed into the Chaos scene-query structure.
3. **Timers in tests.** The fixture world never steps a frame, and `FTimerManager::Tick` runs at most once per frame, so the bleed-out and arrival timers never fired. The spec's `runTimers` advances `GFrameCounter` before each tick. This is test-only.
4. **`CheckpointSpec.cpp` written from the guide's table.** 12 `It`s:
   - **Life:** 1.
   - **Downed:** 3 (co-op Downed + revive + no self-revive; bleed-out ends; single-player death at once).
   - **Respawn:** 2 (Friendly: bag at the death spot + nearest checkpoint + Healthy; Enemy: Restrained at the Enemy checkpoint).
   - **Escape:** 1.
   - **Bag:** 2 (detach / owner-only pick-up; settling).
   - **Save:** 2 (bag records round trip; Restrained capture and restore).
   - **Data:** 1.

   Not written as tests:
   - Single-player reload.
   - Bagless death.
   - Bag-retry limit.
   - The full ladder down to `Released`.
   - Guard count on Normal (B13 profiles are missing).
   - The away-resolver rows.
5. **Interim stub bodies skipped** (the empty `onCombatDeath`, the CP4.4 `UDeathBagSubsystem` shell): every section went in before the first compile.
6. **Content made headlessly** (`UnrealEditor-Cmd -run=pythonscript`), not in the GUI editor (see the B01 report: the GUI editor ran out of memory twice).
7. **Test map in `/Game/Awaken/Tests`, not `/Game/Maps`.** It has no underwater checkpoint: it needs a water volume (B14), so it is open.
8. **`BP_DeathBag` not created.** The guide keeps `ADeathBagActor::StaticClass()`; no bag mesh yet.
9. **Python cannot create a GUID.** The test map's checkpoint ids were generated with Python's `uuid` (`Awaken.Checkpoint.List` shows four distinct ids).

---

## 5. Content created

| Asset | Notes |
| --- | --- |
| `/Game/Awaken/Checkpoint/DA_CheckpointRules` | Class defaults (bleed-out 60 s, revive 30 %, respawn 50 %, arrival wait 20 s, bag hold 2 s, retry limit 3 …) |
| `/Game/Awaken/Checkpoint/Vibes/DA_Vibe_Plain`, `_EnemyBase`, `_Underwater` (`isUnderwater`), `_Cave` | Escape hold 3 s; no `sceneTag` yet (R17 content) |
| `/Game/Awaken/Checkpoint/DT_DungeonDefinition` | Row struct `S_DungeonDefinitionRow`; one row `CaveA` with region box (−1800, 1200, −100)–(−1200, 1800, 400) |
| `/Game/Awaken/Checkpoint/DA_CheckpointList_TestMap_Checkpoint` | `map` = TestMap_Checkpoint; the four records below |
| `/Game/Awaken/Tests/TestMap_Checkpoint` | Copy of TestMap_Inventory. Four `ACheckpointActor`s plus a Save Point (0, 1200, 0), listed below |

The four checkpoints in `TestMap_Checkpoint`:

| Checkpoint | Type | Location | Other settings |
| --- | --- | --- | --- |
| `CP_GameStart` | Friendly | (−300, −800) | game start |
| `CP_Friendly` | Friendly | (1500, 0) | |
| `CP_EnemyCamp` | Enemy | (−1500, −1000) | zone `Camp1`, EnemyBase vibe |
| `CP_CaveA` | Enemy | (−1500, 1500) | dungeon `CaveA`, Cave vibe |

---

## 6. Acceptance runs (standalone `-game` on TestMap_Checkpoint, read from the log)

- `Checkpoint framework started: 4 checkpoint record(s), 1 dungeon(s)`; `Awaken.Checkpoint.Validate` → **0 errors** (CP10.6 step 1).
- `Awaken.Checkpoint.List` shows the four records with distinct ids, the game-start flag, the zone and the dungeon context.
- `Awaken.Death.Force friendly`: Healthy → Dead, a bag record at the death spot, Arriving → Healthy, `respawned at rung Checkpoint`.
- `Awaken.Death.Force enemy`: the bag is left, then Arriving → Restrained at `CP_EnemyCamp`. The guards were requested with a count of 0: Doc B13's Difficulty profiles are missing (Mohamed's content gap, see the 2026-11-26 integration entry).
- `Awaken.Death.Force dungeon CaveA`: Restrained at `CP_CaveA`, and no guard request (dungeon).

Not run:
- Step 2, single-player fall death and reload: the test GameMode has no save slot.
- The multiplayer steps 3–10.

Observation: the bag is logged at `Z=112` (the pawn's centre height on the test floor). The bag is not visible (no mesh), so this was not checked further.

---

## 7. Build and test log

- Editor Development build (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`): clean, no warnings. One run at `MaxParallelActions=4` hit `C1060 compiler is out of heap space` (machine memory), so builds use 2.
- Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`, one `Module.TheAwaken.cpp`): clean.
- Tests, each group in its own editor process, logged foreign errors suppressed:

| Group | Result |
| --- | --- |
| Awaken.Checkpoint | 16 / 16 |
| Awaken.Inventory | 36 / 36 |
| Awaken.Equipment | 12 / 12 |
| Awaken.Carry | 10 / 10 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Building | 18 / 18 |
| Awaken.Survival | 6 / 6 |
| Awaken.GameFlow | 5 / 5 |
| Awaken.Save | 8 / 8 |
| Awaken.Combat | 4 / 4 |
| Awaken.Interaction | 9 / 9 |
| Awaken.Session | 6 / 6 |
| Awaken.Dialogue | 6 / 6 |

## 8. Open / handoffs (guide Appendix C)

- **Mohamed:**
  - B19: accept the PlayerState / Character patches, and check the capsule overlaps the interaction channel.
  - B20: implement `IBPI_AwayDeathResolver` and make the CP9.6 calls.
  - B03: accept the minimum patch.
  - B06: accept the game-start patch, and consider an underwater flag in `isUsable`.
  - B13: Difficulty profiles (so `guardCount` is not 0).
- **Other owners:**
  - B12 / R14: implement `IBPI_CheckpointGuardService`.
  - R04: a selective clear of timed effects.
  - R07: Downed, restraint and escape animations; end a climb before death.
  - B09: end a rope ride before death.
  - B01: `resettleBagsNear` when a piece is removed, and `IBPI_BuildKeepOut` on the bag.
  - B14: resettle bags on thaw.
  - B17: UI.
  - R13: `resetForNewCharacter` / `getHealthForCapture` on its capture paths.
  - R17: vibe scenes.
- **Designer questions:** Appendix C 1–8 (new pawn per respawn, Save Point rung, ring spacing, away bag timing, revive clears all timed effects, the bag's interaction tag, no escape noise, the numbers).
- **Content still open:** an underwater checkpoint in a water volume, a bag mesh (`BP_DeathBag`), and an escape-post mesh on Enemy checkpoints.

## 9. Imported FAB assets

None.
