# Implementation Report — Doc R14 Spawn Framework

**Guide:** `Implementation Guide/TheAwaken_DocR14_StepByStep_Implementation_Guide.md` (Steps 1–18, sections 5–8)
**Date:** 2026-12-02 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The Spawn framework is built in the existing `SpawnFramework` folder. The empty placeholders are filled, and the rest is created beside them. About 4,500 lines.

- **Types, settings, data (Steps 1–3).** `LogAwakenSpawn` / `SPAWN_LOG` (every line names Host/Client/Offline). Enums, `FS_` structs, the `Spawn.*` native tags, `IBPI_SpawnLifecycle`, `SpawnMessages` (wraps B12's safe `AIMessages::raise`). `USpawnSettings` (Project Settings → Game → Awaken Spawn: creations per frame 2, global cap 40, distances, timers, the player-count table, `defaultAIClass`, roster and point-index lists picked by `mapName`). Data assets `UDA_SpawnWaveDefinition` (type SpawnWaveDefinition, `maxAlive`), `UDA_ZoneGarrison` (type ZoneGarrison, `activeStage(daysPassed, dayShift)`), `UDA_FriendlyNPCRoster`, `UDA_SpawnPointIndex`, each with `collectProblems` for the data check.
- **Spawn points (Step 4).** `ASpawnPoint` (not replicated) registers its keep-out with B01 on every machine and with `USpawnSubsystem` on the server. It has the state machine (Idle / Reserved / Occupied / OnCooldown / Disabled; a stale tie is ignored), plus kind (Ambient / Guard / Resident), `zoneId`, `guardPointIndex` and the keep-out radius.
- **The subsystem (Steps 5–17).** `USpawnSubsystem` : `UAwakenServerWorldSubsystem`, `IBPI_AIPopulationService` (replaces B12's stand-in), `IBPI_SaveParticipant`. It is split across five `.cpp` files: core, Zones, Friendly, Ambient and Save.
  - `canSpawnAt` checks the loaded area through World Partition (`AreaNotLoaded`), then `FGameFlowSafeSpot::isUsable` with the unit's capsule, the nav mesh (skipped when the world has no nav data) and the player-distance band.
  - `requestSpawn` validates in the guide's order, assigns kind-2 ids at acceptance, and queues creation (`maxCreationsPerFrame` per tick). It runs `SpawnActorDeferred` → `onPreSpawn` → `FinishSpawning` → `onPostSpawn`.
  - Budgets use the player-count table, a fallback straight line and the scaled global cap. Ambient groups get event-driven top-up, a distance timer and cap trimming.
  - Enemy-zone residents have a manifest, re-created on stream-in at their spawn points; the first garrison is filled on `GameFlow.WorldRestored`. Re-garrison timers are record-only when the zone is unloaded, wait while a player is near, and never refill a dungeon whose B02 row forbids it.
  - Guards at a respawn come from the active stage minus bosses, on guard points or the ring tied to the nearest Guard point, then the relaxed ring. Requests are not retried.
  - Friendly NPCs: found places come from `Progression.UnlockGranted`. Death records follow the difficulty rule (1 / 3 sleeps / never). Sleeps are counted on `Time.SkipAnnounced`. Respawn is at the found place or the slot ring beside the nearest Save Point, and the friendly manifest re-creates them on stream-in.
  - The Peaceful start runs once per world. `despawnActor` refuses with `TalkLocked`. Save key `Spawn` (World scope, v1) is restored at the new row 5b. Every actor is created only at `GameFlow.WorldRestored` (the `worldReady` gate).
- **Dev tools and tests (section 8).** 11 commands, the `Awaken.Debug.Spawn` view and R14's half of `Awaken.Debug.Zones`, and the `Awaken.Spawn` spec (9 tests).

| Result | State |
| --- | --- |
| Editor Development build | Clean, **0 warnings** (first build needed include fixes, section 6) |
| `Awaken.Spawn` automation | **9 / 9** (guide tests 1–9) |
| `Awaken.AI` automation | **13 / 13** (B12 now runs against the real population seam) |
| Regression groups (each in its own process, logged foreign errors suppressed) | GameFlow 5/5, Save 8/8, Checkpoint 16/16, Inventory 36/36, Combat 4/4, Interaction 9/9, Character 8/8, Harvest 12/12, Building 18/18, Carry 10/10, Dialogue 6/6, Time 3/3, Processing 13/13, Transport 16/16 |
| Standalone `-game -nullrhi` on TestMap_Building | `Spawn framework started (1 garrison(s), 2 wave(s))`. `Awaken.Spawn.Validate`: 1 error, the expected one (BanditCamp has no Resident spawn point in a baked index: no TestMap_AI yet). `Awaken.AI.Spawn DA_NPC_Bandit`: accepted, created by the queue on the next tick, B12 initialized it (Faction.Bandit, GuardBase). `Awaken.Spawn.Dump`: cap 40, players ×1.00, Deer 0/4, Wolf 0/3 |
| Guide test 10 (Tier 3, listen server + client) and section 8.5 two-player check | Not done |

---

## 2. Files created / filled (R14 framework)

### Public — `Source/TheAwaken/Public/SpawnFramework/`

| File | What it is |
| --- | --- |
| `00Enums/E_SpawnFramework.h` | (was a placeholder) E_SpawnPointState, E_SpawnPointKind, E_PopulationScalingMode, E_SpawnDespawnReason, E_FillResult, E_SpawnRequestStage, E_SpawnCreationOwner |
| `01Structs/S_SpawnFramework.h` | (was a placeholder) FS_SpawnUnit, FS_SpawnWaveEntry, FS_GarrisonEntry, FS_GarrisonStage, FS_SpawnRequest, FS_SpawnResult, FS_PendingCreation, FS_GuardPlace, FS_RegarrisonTimer, FS_NPCRespawnRecord, FS_SpawnedResident, FS_SpawnedFriendly, FS_FriendlyNPCRosterRow, FS_SpawnPointIndexRow, FS_PlayerCountScalingRow, FS_SpawnSaveRecord, FS_SpawnActorMessage, FS_SpawnBudgetMessage |
| `02Tags/T_SpawnFramework.h` | (was a placeholder) Spawn.Source.*, Spawn.FailReason.* (with TalkLocked and AreaNotLoaded), Spawn.PointState.*, Spawn.Rule.*, Spawn.ActorSpawned / ActorDespawned / BudgetExhausted, Spawn.Group |
| `03Interfaces/BPI_SpawnLifecycle.h` | (was a placeholder) onPreSpawn / onPostSpawn / onPreDespawn |
| `04Delegates/D_SpawnFramework.h` | new: FD_SpawnPointStateChanged |
| `SpawnLog.h`, `SpawnMessages.h`, `USpawnSettings.h` | new |
| `DA_SpawnWaveDefinition.h`, `DA_ZoneGarrison.h` | (were placeholders) |
| `DA_FriendlyNPCRoster.h`, `DA_SpawnPointIndex.h` | new |
| `SpawnPoint.h`, `SpawnSubsystem.h` | (were placeholders) |

### Private — `Source/TheAwaken/Private/SpawnFramework/`

| File | What it is |
| --- | --- |
| `02Tags/T_SpawnFramework.cpp`, `DA_SpawnWaveDefinition.cpp`, `DA_ZoneGarrison.cpp`, `SpawnPoint.cpp`, `SpawnSubsystem.cpp` | (were placeholders) |
| `SpawnLog.cpp`, `USpawnSettings.cpp`, `DA_FriendlyNPCRoster.cpp`, `DA_SpawnPointIndex.cpp` | new |
| `SpawnSubsystemZones.cpp`, `SpawnSubsystemFriendly.cpp`, `SpawnSubsystemAmbient.cpp`, `SpawnSubsystemSave.cpp` | new: the subsystem split by concern |
| `SpawnCheatCommands.cpp` | new: the section 8.1 commands (file-named namespace) |
| `SpawnDebugDraw.cpp` | new: `Awaken.Debug.Spawn` and R14's half of `Awaken.Debug.Zones` |
| `Tests/SpawnFrameworkTests.cpp` | new: `Awaken.Spawn` spec |

---

## 3. Files changed outside R14 (Step 18 and config)

| File | Owner | Change |
| --- | --- | --- |
| `Public/ItemInventoryFramework/InventoryServices.h`, `Private/.../InventoryServices.cpp` | R01 | new `unregisterSeam` (problem 3) |
| `Public/GameFlowSaveSlotFramework/GameFlowSafeSpot.h`, `Private/.../GameFlowSafeSpot.cpp` | B06 | `isUsable(world, location, halfHeight, radius, grounded)` capsule overload, `hasGroundAt`, `findNearestSavePoint` (problem 22) |
| `Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp` | B06 | row 5b "Spawn records and garrison timers (R14)", key `Spawn` |
| `Public/CheckpointRespawnFramework/CheckpointSubsystem.h`, `Private/.../CheckpointSubsystem.cpp` | B02 | `findDungeonRow` (re-garrison permission of a dungeon) |
| `Public/AINPCFramework/NPCRecordSubsystem.h` | B12 | `isKilledFriendly` |
| `Public/AINPCFramework/DA_NPCProfile.h` | B12 | optional `spawnClass` (TSoftClassPtr<ABaseAICharacter>) |
| `Public/AINPCFramework/BaseAICharacter.h`, `Private/.../BaseAICharacter.cpp` | B12 | implements `IBPI_SpawnLifecycle`: onPreSpawn → `prepareSpawn`, onPostSpawn → `initializeFromSpawn`, onPreDespawn with `Streamed` writes the friendly record |
| `Private/AINPCFramework/AICheatCommands.cpp` | B12 | `Awaken.AI.SpawnTest` deleted (replaced by `Awaken.AI.Spawn`) |
| `Private/AINPCFramework/Stubs/AIStubs.h` | B12 | comment: the stand-in answers only when R14 did not register |
| `Config/DefaultGame.ini` | shared | asset types SpawnWaveDefinition (`/Game/Awaken/Spawn/Waves`) and ZoneGarrison (`/Game/Awaken/Spawn/Garrisons`); `[/Script/TheAwaken.SpawnSettings] defaultAIClass=/Game/Awaken/AI/BP_AI_Test.BP_AI_Test_C` |
| `Config/DefaultGameplayTags.ini` | shared | Spawn.Group.Wildlife.Deer, Spawn.Group.Wildlife.Wolf |

All of these are my own frameworks except InventoryServices (R01), GameFlowSafeSpot / GameFlowRestoreOrder (B06) and CheckpointSubsystem (B02), which are Mohamed's. The patches are additive and final; each owner's test group still passes (section 1).

---

## 4. Content created (`/Game/Awaken/Spawn`, headless `-run=pythonscript`)

| Asset | Notes |
| --- | --- |
| `DT_PlayerCountScaling` | 8 rows: 1 → ×1 … 8 → ×4, straight line (guide 3.8) |
| `BP_SpawnPoint` | Blueprint child of `ASpawnPoint` |
| `Waves/DA_Wave_Deer`, `Waves/DA_Wave_Wolf` | one unit each (BP_AI_Test + DA_NPC_Deer / DA_NPC_Wolf), PerPlayerCount, budgets 4 and 3 |
| `Garrisons/DA_Garrison_BanditCamp` | zone BanditCamp (B12's test zone), one stage of 3 bandits, re-garrison 10 days |

---

## 5. Deviations from the guide

1. **Story-only NPCs at the Peaceful start:** R11/R16 mark host-only story NPCs, but R16 is not built, so every roster NPC is placed. The filter goes in `runPeacefulStart` when R16 lands.
2. **Difficulty profiles:** Mohamed's `UDifficultyProfile` assets are not delivered (DifficultySubsystem reports 4 missing). `getDifficultyProfile` falls back to the class defaults with one Warning, so guards, respawn rules and the hostile multiplier use those defaults until the assets exist.
3. **Nav check:** skipped (not failed) when the world has no navigation data, so test maps and unbuilt levels can still spawn.
4. **Test hooks:** non-shipping `...ForTest` setters on the subsystem (difficulty override, placement checks skipped, day override, world-ready, garrison/wave/roster/index registration, player locations) instead of building test maps for Tier 2.
5. **Player-count fallback:** when `DT_PlayerCountScaling` is missing, the multiplier is the same straight line computed in code (`1 + (n-1)·3/7`), silently; `Awaken.Spawn.Validate` reports the missing table.

---

## 6. Build / test log

- Build 1: incomplete `UDA_NPCProfile` / `ABaseAICharacter` in the Zones, Friendly and Save files; `EWorldPartitionRuntimeCellState` undeclared (added `WorldPartition/WorldPartitionRuntimeCell.h`); `GetDefaultNavDataInstance` on a const nav system; tests missing `AINPCLibrary.h` → fixed.
- Build 2 onwards: clean, 0 warnings.
- `Awaken.Spawn` first run 8/9: test 2 assumed which point would be reserved. It now detects the used point → 9/9.
- Regression groups and standalone check: section 1. The content run exits 1 only because of the pre-existing GameFeatureData asset-manager errors.

---

## 7. Open / handoffs

- **Content:** `TestMap_AI` with BanditCamp Resident / Guard spawn points, then `Awaken.Spawn.BuildNPCRoster` on it. Until then `Awaken.Spawn.Validate` reports 1 error (BanditCamp has no Resident point in a baked index). No roster is baked yet, so friendly respawn has no rows in a real map.
- **Two-player:** guide test 10 and the section 8.5 listen-server check are not done.
- **B13 / Mohamed:** the four `UDifficultyProfile` assets (deviation 2).
- **R16:** story-only filter at the Peaceful start (deviation 1); `ANPC_Base` inherits the lifecycle from `ABaseAICharacter`.
- **B12 StateTrees:** spawned NPCs initialize but run no tree (the "no behaviorStateTree" error), as in the B12 report.
- **Ripple edits and Index entries (guide 7.1, 7.3)** go to the owning documents; the code follows the guide's versions.
- **Designer decisions (guide 7.2)** and every grey-box number stay at the guide's defaults.

## 8. Imported FAB assets

None.
