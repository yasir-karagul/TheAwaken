# Implementation Report — Doc B01 Building Framework

**Guide:** `Implementation Guide/TheAwaken_DocB01_StepByStep_Implementation_Guide.md` (sections BU0–BU14)
**Date:** 2026-11-29 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The C++ side of the Building framework is implemented as the guide describes: freeform pieces with no snapping, the support graph and its localized recompute, collapse into cosmetic debris, demolition with refunds, repair, prebuilt blueprint sites, two-point lines (ropes and sliders), light pieces with fuel on the game clock, ladders and climbing ropes, the build component with its preview and input, and save/restore through Doc R13. Dev commands, the debug view and tier-1 and tier-2 automation are included.

| Result | State |
| --- | --- |
| Editor Development build | Clean, no compiler errors or warnings |
| Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`) | Clean |
| `Awaken.Building` automation | **18 / 18 pass** (7 tier-1, 11 tier-2) |
| Other groups re-run | Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Cosmetic 2/2, Combat 4/4, GameFlow 5/5, Save 8/8 |
| Editor content (assets, test map, input, preview material) | **Not done**: needs the editor (section 6) |
| BU14.7 offline acceptance, BU14.8 two-player check | **Not done**: they need the content |

The guide said its code "was not compiled". It compiled clean as written. The only changes were in the test helper and the tier-2 spec (section 4).

---

## 2. Files created (Building framework)

### Public — `Source/TheAwaken/Public/BuildingFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `BuildingLog.h` | 11 | `LogAwakenBuilding` and the `BUILD_LOG` macro, which adds the machine role (BU0.2) |
| `UBuildingSettings.h` | 102 | Project Settings → Game → Awaken Building: every tuning number. Includes the BU5.1 (`lineOfSightAllowance`, `groundTag`) and BU12.1 (input actions and mapping context) additions |
| `03Interfaces/BPI_BuildKeepOut.h` | 21 | `IBPI_BuildKeepOut`, the keep-out zone interface (BD15) |
| `BuildingGeometry.h` | 41 | `FS_BuildingBox` and `FBuildingGeometry`: upright boxes, contact, overlap and "can support" (BD4, BD5) |
| `BuildingSupportGraph.h` | 85 | `FBuildingSupportGraph`: attach, detach recompute with a per-frame budget, falling nodes, prediction (3.2, 3.3, 10.2) |
| `DA_BlueprintDefinition.h` | 64 | `UDA_BlueprintDefinition` (B01 9.2), with the BU8.1 pure rules (`makeSlotKey`, `getRequirement`, `findOpenSlotFor`, `isStepComplete`) |
| `BuildingCatalogSubsystem.h` | 37 | `UBuildingCatalogSubsystem`: piece and blueprint definitions by id |
| `BFL_BuildingValidation.h` | 19 | `UBFL_BuildingValidation`: the run-time data checks (Doc B22 3.7) |
| `BuildingDebrisActor.h` | 28 | `ABuildingDebrisActor`: cosmetic, simulated locally, replicated once (BD19) |
| `BlueprintSiteActor.h` | 63 | `ABlueprintSiteActor`: the replicated blueprint site (B01 4.4) |
| `BuildingLineActor.h` | 38 | `ABuildingLineActor`: the two-point line view (BD21) |
| `BuildingLightPieceActor.h` | 58 | `ABuildingLightPieceActor`: a light piece implementing B18's `IBPI_Interactable` and B11's `IBPI_InteractableToggle` (BD18) |
| `BuildPreviewActor.h` | 27 | `ABuildPreviewActor`: the client-only tinted preview |
| `BuildingSaveParticipant.h` | 18 | `UBuildingSaveParticipant`: R13 participant, World scope, key `Building`, version 1 |

### Public — filled (these files existed empty or as shells)

| File | Lines added | What it now holds |
| --- | --- | --- |
| `00Enums/E_BuildingFramework.h` | +58 | Piece category, material, attachment method, placement mode, integrity state, removal reason (B01 §5) |
| `01Structs/S_BuildingFramework.h` | +268 | Every struct and message, the two dynamic delegates, plus the BU3.1 `FS_BlueprintSlot` / `FS_BlueprintStep` |
| `02Tags/T_BuildingFramework.h` | +64 | All `Building.*` native tags, plus the TEMPORARY `Interaction.Deposit` |
| `03Interfaces/BPI_Buildable.h` | +27 | `IBPI_Buildable` (B01 6.1) |
| `03Interfaces/BPI_StructuralNode.h` | +24 | `IBPI_StructuralNode` (B01 6.2) |
| `DA_BuildingPieceDefinition.h` | +129 | `UDA_BuildingPieceDefinition` (B01 9.1 plus the guide's data fields) |
| `BuildingSubsystem.h` | +316 | `UBuildingSubsystem`: core API, plus every header addition from BU4.3, BU5.2, BU5.3, BU6.1, BU7.2, BU8.3, BU8.4, BU9.2, BU10.2 and BU13.1. Also `FS_BuildCheckOptions` / `FS_GroundContact` above the class, and includes for `Containers/Ticker.h` and `TimeFramework/01Structs/S_TimeFramework.h` |
| `BuildingPieceActor.h` | +121 | `ABuildingPieceActor` (B01 4.2), plus BU11.2 `getClimbRoute` |
| `BPC_BuildComponent.h` | +101 | `UBPC_BuildComponent` (B01 4.3): build mode, preview, input, server requests, client refusal |

### Private — `Source/TheAwaken/Private/BuildingFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `BuildingLog.cpp`, `UBuildingSettings.cpp` | 3, 6 | Log category definition; settings constructor (`naturalMaterialItemIds` = Log, Stone, Stick, Rock) |
| `02Tags/T_BuildingFramework.cpp` | +51 | Tag definitions (the file existed empty) |
| `BuildingGeometry.cpp`, `BuildingSupportGraph.cpp` | 107, 319 | The pure structural maths (BU2) |
| `DA_BuildingPieceDefinition.cpp` | 100 | `PreSave` fills `supportBounds` from the mesh; `IsDataValid` covers the 3.15 climbing rules |
| `DA_BlueprintDefinition.cpp` | 120 | Slot lookup, totals, slot transforms, the BU8.1 rules, `IsDataValid` |
| `BuildingCatalogSubsystem.cpp` | 89 | Loads both asset types at game-instance start |
| `BFL_BuildingValidation.cpp` | 165 | Heavy items in a manual cost, floating blueprint steps, materials that cannot be obtained |
| `BuildingSubsystem.cpp` | +392 | Core: carrier, index, views, graph plumbing, messages. Includes `writeObjectState` (BU4.3), the ticker removal in `Deinitialize` (BU6.1) and `restoredOrBuilt = true` in `registerPieceRecord` (BU13.1) |
| `BuildingSubsystemPlacement.cpp` | 460 | `canPlaceAt` / `requestPlacePiece`, the step 0–5 checks, cost, overlap, keep-out, support, ground probe, climb space. Includes the BU8.4 client-site overlap and the BU11.1 climbing-rope "held at the top" check |
| `BuildingSubsystemIntegrity.cpp` | 289 | Remove, damage, ticked recompute, collapse batches, contents drop, debris damage, `movePiece` (BU6.6) |
| `BuildingSubsystemDemolish.cpp` | 216 | Demolish, refunds (with the BD37 structure ledger), repair, `returnItems` |
| `BuildingSubsystemBlueprints.cpp` | 448 | Sites: place, deposit, cancel, complete, totals. Includes the BU9.4 prebuilt-line check, `restoredOrBuilt = true` in `requestPlaceBlueprint`, and the BU12.4 `notifyRefusal` that calls `clientBuildRefused` |
| `BuildingSubsystemLines.cpp` | 270 | Two-point lines: held start, line checks, register, removal on a lost end, prebuilt line completion |
| `BuildingSubsystemLights.cpp` | 183 | Light / refuel, fuel on R12's scheduler (`UTimeSubsystem::scheduleAt`), extinguish |
| `BuildingSubsystemSave.cpp` | 171 | Snapshot, restore in placement order with one full pass, Save Point spots, `clearAll` |
| `BuildingPieceActor.cpp` | +396 | Replicated view, tags, use registry. Includes BU6.4 `applyDamage`, the BU7.1 built-in in-use / holds-items checks and BU11.2 `getClimbRoute` |
| `BuildingDebrisActor.cpp`, `BlueprintSiteActor.cpp`, `BuildingLineActor.cpp`, `BuildingLightPieceActor.cpp`, `BuildPreviewActor.cpp` | 45, 183, 70, 156, 33 | Actor bodies |
| `BPC_BuildComponent.cpp` | +561 | Build component body (the file existed empty) |
| `BuildingSaveParticipant.cpp` | 25 | Forwards to the subsystem |
| `DevTools/BuildingDevCommands.cpp` | 284 | The `Awaken.Build.*` commands (Place, List, Demolish, Collapse, Damage, SpawnSite, CompleteBlueprint, Deposit, Totals, Light, Validate) |
| `DevTools/BuildingDebugView.cpp` | 93 | `Awaken.Debug.Support` |
| `Tests/BuildingGraphTests.cpp` | 199 | Tier 1: Attach, Budget, CutCluster, Geometry, LoadAndPredict, ThreeSupports, RefundRepairFuel |
| `Tests/BuildingTestWorld.h` / `.cpp` | 30, 80 | Tier-2 helper: R01's fixture world, a tagged floor, the progression stub (see section 4) |
| `Tests/BuildingSpec.cpp` | 319 | Tier 2 (written by me from the guide's two examples and its table of rows, see section 4) |

### Deleted

| File | Why |
| --- | --- |
| `Public/BuildingFramework/BuildToolComponent.h` | TEMPORARY B19 stub, replaced by `UBPC_BuildComponent` (BU12.5) |
| `Private/BuildingFramework/BuildToolComponent.cpp` | Same |

---

## 3. Files changed outside Building (other owners' frameworks and shared files)

| File | Owner | Change |
| --- | --- | --- |
| `Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h` / `.cpp` | B19 | The empty shell was filled with the records (pieces, sites, lines, structures), the placement counter, replication and `onTotalsChanged` (BU4.1). Same class name, same component on `AAwakenGameState` |
| `Public/GameFrameworkClassTable/AwakenCharacter.h` | B19 | `class UBuildToolComponent;` became `class UBPC_BuildComponent;`. The `buildTool` member is now `TObjectPtr<UBPC_BuildComponent>`; the name is kept so Blueprint children keep their subobject (BU12.5) |
| `Private/GameFrameworkClassTable/AwakenCharacter.cpp` | B19 | Includes `BPC_BuildComponent.h`; `CreateDefaultSubobject<UBPC_BuildComponent>(TEXT("BuildTool"))`; adds `buildTool->bindInput(playerInputComponent);` after `combat->bindInput` |
| `Public/GameFrameworkClassTable/AwakenGameState.h` / `.cpp` | B19 | New World-scope save participant `buildingSave` (`UBuildingSaveParticipant`, subobject `BuildingSave`) and `getBuildingSave()` (BU13.4) |
| `Private/CombatFramework/CombatComponent.cpp` | R03 (Mohamed) | `routeHitToObject` now sends hits on any `IBPI_Buildable` actor to `Execute_applyDamage` and returns true; includes `BPI_Buildable.h` (BU6.5). `applyExplosion` is untouched (design question, Appendix C 9) |
| `Public/…/CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h` / `.cpp` | B21 (Mohamed) | Two new tags, `Cosmetic.Event.Building.PieceCollapsed` and `.BlueprintStep`, added to `getCosmeticEventTags()` (BU1.4) |
| `Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp` | B06 (Mohamed) | World step 6 now names its save key `Building` (it was `nullptr`, `TODO_B01`) |
| `Private/GameFlowSaveSlotFramework/GameFlowSafeSpot.cpp` | B06 (Mohamed) | The optional BU13.4 patch: `collectSavePoints` first asks `UBuildingSubsystem::getSavePointSpots` (so unloaded Save Points count), then falls back to loaded `ASavePoint` actors. The `TODO_B01` comment was replaced |
| `Source/TheAwaken/TheAwaken.Build.cs` | shared | `"Landscape"` added to `PublicDependencyModuleNames` (BD36: `ALandscapeProxy` counts as ground) |
| `Config/DefaultGame.ini` | shared | Two `PrimaryAssetTypesToScan` entries: `BuildingPiece` (`/Game/Awaken/Building/Pieces`) and `BuildingBlueprint` (`/Game/Awaken/Building/Blueprints`) |
| `Config/DefaultGameplayTags.ini` | R06 content | `Progression.Blueprint.Building.StoneWall` (BU3.6) |

Not touched on purpose:
- R06's `UProgressionComponent` and R02's progression seam (Building uses the existing `IBPI_ProgressionQuery`, BD14).
- R12's time subsystem.
- R13's save code.
- B18's interaction lock.
- R01's inventory classes. Building only calls them.

---

## 4. Deviations from the guide

1. **Tier-2 test floor (`BuildingTestWorld.cpp`).** The guide spawns an `AStaticMeshActor` deferred and calls `SetStaticMesh` before `FinishSpawning`. In UE 5.8 the component is already registered at that point and has Static mobility, so the mesh was refused. The floor had no mesh and no collision, and every world test failed with `NoValidSupport`. Fix: spawn the actor, set the component to Movable, then set the mesh and `BlockAll`. The object type stays WorldStatic, which is what `probeGround` queries. The new body is also pushed into the Chaos scene-query structure (`UpdateActorInAccelerationStructure` + `Flush`), because the fixture world never steps physics.
2. **`BuildingSpec.cpp` written from the guide's table.** The guide gives two tests in full and lists the rest as rows. I wrote 11 `It` blocks:
   - **Place:** 3 tests (the written one; materials, mid-air and locked refusals; score 80, the parent hint and BD7).
   - **Collapse:** 3 tests (the written one; bracing by two foundations; damage to zero through `IBPI_Buildable` with a 1-node budget).
   - **Demolish:** 2 tests (full refund; `InUse` / `NotEmpty`; the S4-F03 chain; repair cost and `NotDamaged`).
   - **Lights:** 1 test (`NoFuel`, refuel, fuel following `testGameTime`, the toggle state, an Infinite lantern).
   - **Climb:** 1 test (a ladder scores 100 but supports nothing; a vertical route).
   - **Save:** 1 test (round trip; an unknown definition is skipped).

   Not written as tests yet:
   - The Blueprint (8) and Lines (9) rows.
   - The Data (3) rows.
   - The keep-out, ice and `movePiece` rows.

   Some need content or actors the fixture does not have; the rest are a follow-up.
3. **Interim stubs skipped.** The guide has temporary bodies (BU5.3 line stubs, empty `removeLinesAttachedTo` / `cancelLightTimer` / `onBlueprintCompletedLine`, the first `notifyRefusal`) that later sections replace. All sections went in before the first compile, so only the final versions exist.
4. **Automation flag.** Logged errors from content that other frameworks have not delivered yet (Difficulty profiles, Survival tuning, UI settings class) are suppressed with `-ini:Engine:[/Script/AutomationController.AutomationControllerSettings]:bSuppressLogErrors=True`, the same rule as the 2026-11-27 status entry.

---

## 5. Decisions taken as written (guide 0.2, BD1–BD39)

All 39 guide decisions are built as written. None was overridden. The questions in the guide's Appendix C are still open for the designer, each with a working default: BD7, BD11, BD16, BD31–BD33, BD35–BD37, BD39, quarter / half log weight, explosions, debris damage, and a `Demolished` message.

---

## 6. Not done (needs the Unreal Editor or other owners)

**Editor content (BU3.6, BU8.5, BU12.2, BU12.6, BU13, BU14.6).** The unreal-mcp server was not reachable this session, so no assets were created:
- `/Game/Awaken/Building/Pieces`: WoodFoundation, WoodWall, WoodFloor, StoneWall, LogBeam, HalfLogBeam, Campfire, Lantern, Ladder, ClimbingRope, Rope, SavePoint.
- `/Game/Awaken/Building/Blueprints`: `DA_Blueprint_LogShelter`.
- Items `LogHalf` / `LogQuarter`, if they are missing.
- `M_BuildPreview` (set it as `previewMaterial`).
- `/Game/Awaken/Input/Building`: `IA_Build*` and `IMC_Building`, set in *Project Settings → Awaken Building → Input*.
- `Interaction.Deposit` in `DA_InteractionSettings.allowedWhileCarrying`.
- `/Game/Maps/TestMap_Building`.

Without these, `Awaken.Build.Validate` and the catalog log show 0 pieces, and build mode has no input actions.

**Acceptance checks:**
- BU14.7 offline acceptance (steps 1–8) and BU14.8 two-player check: not run, they depend on the content above.

**Handoffs to other owners (guide Appendix C):**
- B06: accept the `GameFlowRestoreOrder` / `GameFlowSafeSpot` patches.
- B09: line subclass and `registerUse` while riding.
- B10: cooking gate, jobs.
- B11: own `Interaction.Deposit`; `setObjectState` / `movePiece` for doors and furniture.
- B02 / R14: implement `IBPI_BuildKeepOut`; `cancelLineStart` on Downed.
- R03: accept the `routeHitToObject` patch.
- R07: define `IBPI_Climbable` and call `getClimbRoute`.
- R12: beds.
- R13: name `Building` as a snapshot source in the spec.
- B12: nav mesh and `PlayerBase`.
- B17: UI and the final key map.
- B21: `DT_CosmeticEvents` rows for `PiecePlaced`, `PieceCollapsed`, `BlueprintStep`.
- Doc02 18.1: area streaming (BD25; every area counts as loaded for now).
- R02: a Crafting Table / Forge piece can now carry `UCraftingStationComponent` through `pieceActorClass` (content). The `Station.*` tags are still TEMPORARY in R02.

---

## 7. Build and test log

- Editor Development build (`-NoUBA -MaxParallelActions=4 -DisableAdaptiveUnity`): clean, no warnings. A second build with `BuildingSpec.cpp` included was also clean.
- Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`, module compiled as one `Module.TheAwaken.cpp`): clean.
- First test run: 7 tier-1 pass, 11 tier-2 fail (the floor had no mesh, deviation 1); the save test then hit an array-index assert on the empty snapshot (now guarded).
- After the fix, each group in its own editor process:

| Group | Result |
| --- | --- |
| Awaken.Building | 18 / 18 |
| Awaken.Inventory | 36 / 36 |
| Awaken.Equipment | 12 / 12 |
| Awaken.Carry | 10 / 10 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Cosmetic | 2 / 2 |
| Awaken.Combat | 4 / 4 |
| Awaken.GameFlow | 5 / 5 |
| Awaken.Save | 8 / 8 |

## 8. Imported FAB assets

None.
