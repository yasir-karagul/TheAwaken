# Implementation Report — Doc B10 Processing Framework

**Guide:** `Implementation Guide/TheAwaken_DocB10_StepByStep_Implementation_Guide.md` (sections PR0–PR15)
**Date:** 2026-11-30 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The Processing framework is built as the guide describes:
- **Recipes as data:** `UDA_ProcessingRecipe` (input → output, game-second duration, station tag, growth / repeat / container flags), the `ProcessingRecipe` primary asset type.
- **Rules without a world:** `FProcessingMath` covers advancing a timed job (whole units, stopping exactly at the heat's end, output room), pause and resume, a growing day (Spring/Summer/Fall, not Snowy, never the partial day), the heat end from B01's light record, and spoiled-at-collection.
- **The registry (host):** `UProcessingSubsystem` keeps one record per station with a job, so jobs finish on time while unloaded and during a sleep skip. It runs one R12 timer per running station, a shared day-start timer for crops, and is the R13 World participant `Processing.World`. Nothing ticks.
- **The station component:** `UProcessingComponent` handles identity (the piece id), station data and a replicated job view. Clients raise `Processing.JobStarted/JobReady/JobInterrupted` locally.
- **Jobs:** insert from the bag or the hands, the check order, mid-job insert refused `InUse`, a repeat job topped up with the same item, an unlit fire refused `RequirementNotMet`.
- **Running:** pause on heat loss with the progress kept, resume on relight, repeat mode until the input runs out or the output is full, boiling converts a pot's whole content.
- **Crops:** growing days counted at 05:00 rollovers by season; Ready until harvested.
- **Collecting:** `grantOrDrop` with the spoil clock started at the oldest finished unit; the spoiled item if it has gone off; the pot comes back.
- **Station actor and requests:** `AProcessingStationPieceActor` (`Interaction.Machine` press: collect / harvest, else insert) and `UProcessingRequestComponent` (station-screen insert and collect for heat sources).
- **Losing a station:** collapse or destruction drops the input and outputs loose; hand demolition is refused while busy.
- **Tools and tests:** dev commands, tier-1 and tier-2 tests.

| Result | State |
| --- | --- |
| Editor Development build | Clean on the first compile, **no code fixes needed**, 0 warnings |
| Whole-module unity stress build | Clean |
| `Awaken.Processing` automation | **13 / 13** (3 Math + 10 spec) |
| Groups re-run | Transport 16/16, Building 18/18, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Interaction 9/9, Combat 4/4, Time 3/3 |
| Data checks (standalone `-game`) | `Awaken.Processing.Validate` 0, `Awaken.Item.Validate` 0, `Awaken.Build.Validate` 0, `Awaken.Transport.Validate` 0; `Processing framework started (6 recipe(s))` |
| Content | 6 recipes, 9 new items, 2 items flagged, 5 station Blueprints, 4 new pieces + Campfire repointed, `Interaction.Machine` allowed while carrying (section 5) |
| PR15.7 offline acceptance | Step 1 verified. Steps 2–8 open |
| PR15.8 two-player check | Not done |

---

## 2. Files created (B10 framework)

### Public — `Source/TheAwaken/Public/ProcessingFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `ProcessingLog.h` | 11 | `LogAwakenProcessing` and `PROCESSING_LOG` |
| `UProcessingSettings.h` | 29 | Project Settings → Game → Awaken Processing: `useRange` 350, `rangeSlack` 50, `rainGrowthBonusPerHour` 0 (not wired), `gameSecondsPerDay` (estimate only) |
| `00Enums/E_ProcessingFramework.h` | 11 | `E_ProcessingInputSource` (Hands, Bag) |
| `04Delegates/D_ProcessingFramework.h` | 4 | Layout file (UHT delegate-only-header fix) |
| `ProcessingMath.h` | 40 | `FS_ProcessingAdvanceResult`, `FS_ProcessingCheckOptions`, `FProcessingMath` |
| `ProcessingSubsystem.h` | 144 | `UProcessingSubsystem` (world subsystem + `IBPI_SaveParticipant`) |
| `ProcessingStationPieceActor.h` | 35 | `AProcessingStationPieceActor` (`ABuildingPieceActor` + `IBPI_Interactable`) |
| `ProcessingRequestComponent.h` | 33 | On the Character: `requestInsert` / `requestCollect` server RPCs |
| `03Interfaces/` | — | Kept empty (PR0.1) |

### Public — filled (they existed as empty files)

| File | Change |
| --- | --- |
| `01Structs/S_ProcessingFramework.h` | +146: `FS_ActiveProcessingJob`, `FS_ProcessingStationRecord`, `FS_ProcessingJobView`, `FS_ProcessingProgress`, `FS_ProcessingResult`, `FS_ProcessingWorldSnapshot`, `FS_ProcessingJobMessage`, `FD_ProcessingJobChanged` |
| `02Tags/T_ProcessingFramework.h` | +35: `Station.HeatSource/DryingRack/SoilPlot/Sawmill/Furnace`, `Processing.State.*`, `Processing.JobStarted/JobReady/JobInterrupted`, `Processing.Reason.HeatLost/OutputFull/Season/StationLost`, `Processing.FailReason.NoRecipe/RequirementNotMet/NothingToCollect` |
| `DA_ProcessingRecipe.h` | +48 |
| `ProcessingComponent.h` | +55 |

### Private — `Source/TheAwaken/Private/ProcessingFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `ProcessingLog.cpp`, `UProcessingSettings.cpp` | 3, 5 | PR0 |
| `02Tags/T_ProcessingFramework.cpp` (was empty) | 20 | Native tags |
| `DA_ProcessingRecipe.cpp` | 30 | `IsDataValid` |
| `ProcessingMath.cpp` | 90 | PR3.2 |
| `ProcessingSubsystem.cpp` | 552 | Lifecycle, recipes and `validateRecipes`, stations, progress, heat end, the clock, uses / view / timers, the save participant, catch-up after a restore (PR5.2) |
| `ProcessingComponent.cpp` (was empty) | 91 | PR6.2 |
| `ProcessingSubsystemJobs.cpp` | 375 | Insert (PR7.1), collect / harvest (PR10.1), the station press (PR11.1) |
| `ProcessingSubsystemRun.cpp` | 96 | `advanceStation`, containers, light messages (PR8.2) |
| `ProcessingSubsystemCrops.cpp` | 80 | Growing days, day-start timer (PR9.1) |
| `ProcessingSubsystemLoss.cpp` | 63 | Collapse / destroy, the drops (PR12.1) |
| `ProcessingStationPieceActor.cpp` | 76 | PR11.2 |
| `ProcessingRequestComponent.cpp` | 83 | PR11.3 |
| `DevTools/ProcessingDevCommands.cpp` | 166 | `Awaken.Processing.List/Insert/InsertCarried/Collect/GrowDay/Validate` |
| `Stubs/ProcessingTestActors.h/.cpp` | 18 / 9 | `AProcessingTestCampfire` (test only) |
| `Tests/ProcessingMathTests.cpp` | 75 | 3 tier-1 tests |
| `Tests/ProcessingTestWorld.h/.cpp` | 32 / 84 | Tier-2 helper on B01's `FBuildingTestWorld` |
| `Tests/ProcessingSpec.cpp` | 323 | 10 tier-2 tests |

---

## 3. Files changed outside Processing

| File | Owner | Change |
| --- | --- | --- |
| `Public/BuildingFramework/BuildingSubsystem.h` | B01 (Yasir) | `extinguishLight(pieceId, raiseMessage, atGameTime = -1)` (PR4.1) |
| `Private/BuildingFramework/BuildingSubsystemLights.cpp` | B01 | `onExtinguishDue` passes its due time; `extinguishLight` records `atGameTime` when given, so a fuel-out during a sleep skip is recorded at the real moment (PR4.2) |
| `Public/GameFrameworkClassTable/AwakenCharacter.h` / `.cpp` | B19 (Mohamed) | `processingRequests` (`UProcessingRequestComponent`) (PR13.1) |
| `Config/DefaultGame.ini` | shared | `+PrimaryAssetTypesToScan` `ProcessingRecipe` → `/Game/Awaken/Processing` (PR2.2) |

`TheAwaken.Build.cs`, `TheAwaken.uproject` and `DefaultGameplayTags.ini` are unchanged (native tags; every module was already a dependency).

---

## 4. Deviations from the guide

1. **No code fixes were needed.** The guide's code compiled clean as written. The PR5.3 TEMPORARY bodies were never written, because all sections went in before the first compile.
2. **Bag slots for the new items.** R01's catalog check needs every bag item in its own slot (only declared variant pairs may share). So the content script added one slot per new item to the item's page layout, copying the source item's slot size: `C_RawFish`, `C_CookedFish`, `C_DriedMeat`, `C_Carrot` (Consumables); `M_SeedCarrot`, `M_Plank`, `M_IronOre`, `M_IronIngot` (Materials); `O_Pot` (Others). The positions are placeholders, one row below the source slot.
3. **Item sources:** food items are copies of `RawMeat` (they keep its consume effects and spoil to `SpoiledMeat`; there is no `SpoiledFish` item). Materials are copies of `Stick`. `Pot` is a copy of `Pouch`, set to Instanced and `Item.Category.Container`, keeping Pouch's capacity rules (5 per type).
4. **`requiresProcessing`** is set on RawFish, RawMeat, UncleanWater, Seed_Carrot and IronOre. It is left off **Log**, because Log is also a building material; R01 reads the flag nowhere else.
5. **Station pieces:** `DA_Piece_Furnace`, `DA_Piece_DryingRack`, `DA_Piece_SoilPlot` and `DA_Piece_Sawmill` are copies of `DA_Piece_Campfire` (its mesh and cost). The rack, plot and sawmill have `emitsLight` off. `DA_Piece_Campfire` now spawns `BP_Station_Campfire`.
6. **Station Blueprints** (`/Game/Awaken/Processing/Stations`): Campfire and Furnace are children of `ABuildingLightPieceActor` with an added `UProcessingComponent` (requires a lit host). DryingRack, SoilPlot and Sawmill are children of `AProcessingStationPieceActor`. The rack and plot have output capacity 1.
7. Content was made headlessly (`-run=pythonscript`). The standalone checks ran with `-nullrhi`, because the rendering run ran out of commit memory with Rider open.

---

## 5. Content

| Asset | Path | Values |
| --- | --- | --- |
| `DA_Proc_CookFish` | `/Game/Awaken/Processing` | RawFish → CookedFish ×1, 300 s, `Station.HeatSource` |
| `DA_Proc_DryMeat` | same | RawMeat → DriedMeat ×1, 14400 s, `Station.DryingRack` |
| `DA_Proc_BoilWater` | same | UncleanWater → CleanWater, 600 s, `Station.HeatSource`, converts container contents |
| `DA_Proc_GrowCarrot` | same | Seed_Carrot → Carrot ×3, 4 days, `Station.SoilPlot`, growth |
| `DA_Proc_SawLog` | same | Log → Plank ×4, 120 s, `Station.Sawmill`, repeat |
| `DA_Proc_SmeltIron` | same | IronOre → IronIngot ×1, 600 s, `Station.Furnace`, repeat |
| Items (new) | `/Game/Awaken/Items` | RawFish (24 h), CookedFish (72 h), DriedMeat (no spoil), Carrot (72 h), Seed_Carrot, Plank, IronOre, IronIngot, Pot |
| Items (changed) | `/Game/Awaken/Items` | RawMeat → `DryMeat`, UncleanWater → `BoilWater` (`requiresProcessing`, `linkedProcessingRecipe`) |
| Page layouts (changed) | `/Game/Awaken/Inventory` | `DA_Page_Consumables` +4 slots, `DA_Page_Materials` +4, `DA_Page_Others` +1 |
| `BP_Station_*` ×5 | `/Game/Awaken/Processing/Stations` | Campfire, Furnace, DryingRack, SoilPlot, Sawmill |
| Pieces | `/Game/Awaken/Building/Pieces` | new: Furnace, DryingRack, SoilPlot, Sawmill; changed: Campfire (`pieceActorClass`) |
| `DA_InteractionSettings` | `/Game/Awaken/Interaction` | `allowedWhileCarrying` += `Interaction.Machine` (PR13.3) |

Every number is a PLACEHOLDER from the guide's table.

---

## 6. Tests and acceptance

### Automation (each group in its own editor process, logged foreign errors suppressed)

| Group | Result |
| --- | --- |
| Awaken.Processing | **13 / 13**: Math Run, Heat, Growth; spec: Data and save, Timed job, Mid-job insert, Heat gate, Fuel ends while away, Repeat and output room, Boil, Crops, Spoiled at collection, Losing a station |
| Awaken.Transport | 16 / 16 |
| Awaken.Building | 18 / 18 (PR4 patch) |
| Awaken.Inventory | 36 / 36 (new items and slots) |
| Awaken.Equipment | 12 / 12 |
| Awaken.Carry | 10 / 10 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Checkpoint | 16 / 16 |
| Awaken.GameFlow | 5 / 5 |
| Awaken.Save | 8 / 8 |
| Awaken.Interaction | 9 / 9 |
| Awaken.Combat | 4 / 4 |
| Awaken.Time | 3 / 3 |

### PR15.7 offline acceptance

| Step | State |
| --- | --- |
| 1 `Awaken.Processing.Validate` | **Done:** 0 error(s); Item, Building and Transport validators 0 too |
| 2–8 (cook with put-out / relight, rack, crop, sawmill, furnace through the night, boil, save and reload) | **Open.** They need stations placed by a player aiming and pressing E in a live session |

### PR15.8 two-player check
Not done.

---

## 7. Build log

- Editor Development (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`): **Result: Succeeded**, 0 warnings; all Processing .cpp files are in the unity files.
- Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`): **Result: Succeeded**.
- Environment: with Rider open, the machine ran out of commit memory ("paging file too small"). It crashed one headless run, the rendering `-game` run, and the first regression pass (Inventory, Equipment, Carry, Crafting died at startup). Every group was rerun after Rider was closed and passed.

---

## 8. Open / handoffs

- **Designer questions:** guide Appendix C 1–12 (registry instead of "no subsystem", output capacity 10, single-shot units, oldest spoil start, campfire cook interaction, unlit refusal, Season paused state, rain bonus, sawmill / furnace numbers, shared collect, season of the rollover day, fuel drop of a collapsed fire).
- **B17:** the station screen (input slot, output slot, `getJobProgress`) calling `requestInsert` / `requestCollect`; the reason lines; a `JobReady` notice; no notice for HeatLost.
- **B14:** a daily rain-hours total (then `rainGrowthBonusPerHour`).
- **R09 / R15:** station loops from the three messages, crop stages from `onJobChanged`.
- **R10:** String Table keys `Processing.Prompt.Insert/Collect/Plant/Harvest`; `DT_ReasonText` rows for the three fail reasons.
- **R13:** list `Processing.World` with the World participants in the save round-trip test.
- **R01 (optional):** a keep-contents `takeOutOfBag` for Portable Containers.
- **B04:** replace the TEMPORARY host eye in `checkPlayerNear`.
- **Content:** real station meshes (all use the campfire mesh), a `SpoiledFish` item if wanted, final bag-slot positions.
- **Acceptance:** PR15.7 steps 2–8 and PR15.8.

## 9. Imported FAB assets

None.
