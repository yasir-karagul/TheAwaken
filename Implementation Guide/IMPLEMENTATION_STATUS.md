# Implementation Status — Doc R01 Item & Inventory

Guide: `TheAwaken_DocR01_StepByStep_Implementation_Guide.md` · Module `TheAwaken` (`AWAKEN_API` → `THEAWAKEN_API`)

## Sections
| Section | State |
| --- | --- |
| S0 Scaffolding | done |
| S1 Types, tags, seams | done |
| S2 Item definition, catalog, starter content | done — 25 assets in `/Game/Awaken/Inventory`, `/Game/Awaken/Items`; catalog loads 16 |
| S3 Inventory data | done |
| S4 Registry, bag component, containers, fixture | done |
| S5 Loose items, grantOrDrop, pickup, transfer | done |
| S6 Hotbar and held item | done |
| S7 Craft-staging reservations | done |
| S8 Spoilage, consumables, medicine | done |
| S9 Bag lifecycle, Bagless, starting kit | done |
| S10 Bag-screen data, catalog checks | done — `validateCatalog` = 0 errors on content |
| S11 Save integration | done — against Doc R13's real `IBPI_SaveParticipant` |
| S12 Networking (requests, container views) | done (compiled; see S13.7) |
| S13 Dev tools, tests, test map | done except the client-side half of S13.7 |

## Current task
None. Open: client-side part of the S13.7 two-player check (manual).

## Deviations from the guide (forced by the existing project)
- Owner tags already exist: `Action.Reload` (R04), `Stats.Source.Medicine` (R08), `Cosmetic.Event.Interaction.ItemDropped` (B21) — owners' headers included, not redefined (S13.8 rule).
- Dynamic delegates live at the top of `S_ItemInventoryFramework.h` (the S1.9 fallback).
- S5.7 applied against B21's existing `UCosmeticEventSubsystem` (no `IBPI_CosmeticEventSink` exists).
- S11: Doc R13's `IBPI_SaveParticipant` (FInstancedStruct, `getSaveOwner`, `migrateSnapshotStep`) already exists, so `BPI_SaveParticipantStub.h` and `UStubSaveRegistry` were not created; both participants register with `USaveSubsystem`. `Awaken.Inventory.StubSave/StubLoad` do an in-memory round trip through R13's interface (R13 has no save console command).
- Old TEMPORARY `HeldItemComponent.h/.cpp` replaced by `UHeldItemComponent`; `AwakenCharacter.cpp` include and `GA_Reload::onReloadFinished` (→ `UBFL_Inventory::applyReload`) updated.
- UE 5.8 fixes: `APlayerState::GetActorLocation` is private (called via `AActor`); a `switch` with only `default` is error C4065 (migration step written as `if`).
- Specs mark B21's "DA_EnvironmentSettings_Default is missing" startup errors as expected while that asset is absent (foreign content gap).
- Four B03 tags added to `DefaultGameplayTags.ini` (S1.8 note). `NetCore` added to Build.cs.
- Extra spec `InventorySectionSpec` covers the automatable Verify rows of S1 and S5–S9.

## Blockers / handoffs outside R01 (not done, by design)
- B19: the three inventory components are now on `AAwakenPlayerState` (done after the guide, on request). Still open: nothing in `AAwakenGameMode` calls `UBFL_InventoryBag::startNewCharacter`, so real-game players start Bagless; `heldBagId` on the PlayerState is not set by R01.
- Seams still on stubs: game clock (R12 Time exists), action service (R04 Ability exists), survival, health, carry, player state, equipment, bag actor.
- B21: `DA_EnvironmentSettings_Default` missing; no `DT_CosmeticEvents` row for `ItemDropped`.

## Build / test log
- Baseline (before R01): Editor Development build clean.
- S0–S13: Editor Development build clean, no new warnings.
- Automation `Awaken.Inventory`: 36/36 pass (Data 6, guide specs 5, Sections 15, Slots 8, Save 2).
- PIE listen server + 1 client on `TestMap_Inventory`: steps 1, 2, 3, 5, 8 verified from the host (kits, give, FillBag overflow dropped as loose actor, bind/select/wielded, lazy spoilage, registry 4). Client-perspective rows (owner-only view, client refusals, late joiner) NOT verified: the PIE client window could not be driven reliably.

## Imported FAB assets
None. Placeholder meshes are engine basic shapes (the guide allows any small mesh).

---

# Implementation Status — Doc R05 Equipment

Guide: `TheAwaken_DocR05_StepByStep_Implementation_Guide.md`

## Sections
| Section | State |
| --- | --- |
| E0 Scaffolding | done |
| E1 Types, tags, seams | done |
| E2 Item data, layout asset, content | done — 5 new items + IronVest updated, `DA_ArmorStackLayout` (14 positions) in `/Game/Awaken/Equipment`, set in settings |
| E3 Component core | done — replaces the old placeholder `UEquipmentComponent`, so `AAwakenPlayerState` carries the real one |
| E4 Equip / unequip armor | done |
| E5 Armor damage, `UBFL_Equipment` | done |
| E6 Clothes | done |
| E7 Bag lifecycle seam | done — `UStubEquipmentGear` deleted from R01; test GameMode calls `resetForNewCharacter` |
| E8 Save | done — against Doc R13's real interface, key `Equipment.Character` |
| E9 Requests | done (E9.2 patch was already in R01) |
| E10 Dev tools, specs | done except the client-side half of E10.7 |

## Deviations (forced by the existing project)
- `BPI_CosmeticEventSink` and its stub not created: Doc B21's `UCosmeticEventSubsystem` exists (E1.4/E10.8 rule); `raiseCosmeticEvent` calls it. `Cosmetic.Event.Combat.ArmorBroken` comes from B21's header.
- `FD_EquipmentChanged` lives in `S_EquipmentFramework.h` (UHT delegate-only-header fix, as in R01).
- `UDA_ArmorStackLayout` created with Section 0 (UHT needs the class for the settings' soft pointer).
- E8 implemented on R13's `IBPI_SaveParticipant` (FInstancedStruct), registered with `USaveSubsystem`; migration step written as `if` (C4065).
- Extra spec `EquipmentSectionSpec` covers the automatable Verify rows of E1, E3–E7.
- E10.6 "a BeachOutfit in the chest": container contents are runtime data, so it is covered by the E6 test instead of map content.

## Open / handoffs outside R05
- Stats seam still the stub: R08 has `UStatsLibrary::applyArmorAggregate` but no `IBPI_ArmorStatsSink` registration.
- R03 must call `applyDamageToArmor` / `applyAttackToGear` at damage step 4.
- E2 Verify 4 (layout validator warnings) not run as a test.

## Build / test log
- E0–E10: Editor Development build clean, no new warnings.
- Automation `Awaken.Equipment` 12/12 and `Awaken.Inventory` 36/36 pass (48 total).
- Offline (standalone `-game`, TestMap_Inventory): E10.7 steps 1, 3, 5, 6, 7 verified from the log. Listen-server / client-side rows NOT verified.

## Imported FAB assets
None.

---

# Implementation Status — Doc B07 Carry & Encumbrance

Guide: `TheAwaken_DocB07_StepByStep_Implementation_Guide.md` · Folder `CarryEncumbranceFramework` (the project's existing folder; the guide says `CarryFramework`)

## Sections
| Section | State |
| --- | --- |
| C0 Scaffolding | done — `LogAwakenCarry`, `UCarrySettings` (Project Settings → Game → Awaken Carry), `UCarryServices`. GameplayAbilities was already a dependency |
| C1 Types, tags, seams | done — `IBPI_CarryableActor`, `IBPI_ThrowImpactSink` + stubs |
| C2 Item data | done — `throwImpactDamage` field, IsDataValid carry checks, fixture `addHeavy`; content: Log, Stone, Trunk heavy; Rock created as the ordinary ingredient |
| C3 Component core | done — replaces the TEMPORARY `CarryComponent.h/.cpp` (now `UCarryComponent.h/.cpp`); already on `AAwakenCharacter`, added to `AInventoryTestCharacter` |
| C4 Begin a carry, R01 seam | done — `UCarryServices` is the real `IBPI_CarryService`; `UStubCarryService` and the `carrying` half of `StubFlag` deleted |
| C5 End a carry, cost sourcing | done — `endCarry`, `consumeCarriedForCost`, `UBFL_Carry` |
| C6 Throw pipeline | done — `AThrownItemActor`, `UBFL_Carry::throwEntry` |
| C7 Interrupts, refusal list | done — `interruptCarry`, swim + pawn-removed safety nets; R01 hotbar patch (C7.5) |
| C8 Actor carry | done — `beginCarryActor` |
| C9 Networking | done (compiled) — `serverDropCarried` / `serverThrowCarried` through R01's gate; client-side rows not verified |
| C10 Dev tools, tests | done except C10.7 (two-player) and the C2.3 skeleton sockets |

## Deviations from the guide (forced by the existing project)
- Folder/file names follow the project: `CarryEncumbranceFramework/`, `E_/S_/T_CarryEncumbranceFramework.*`; `FD_CarryChanged` lives in `S_CarryEncumbranceFramework.h` (UHT delegate-only-header fix, as R01/R05); `D_CarryEncumbranceFramework.h` just includes it.
- Not redefined, owners' headers included: `Action.Dodge/Sprint/Block/Reload/WeaponCharge` (R04), `Cosmetic.Event.Carry.Picked/Dropped` (B21).
- No `IBPI_CosmeticEventSink` exists: cosmetic events go through B21's `UCosmeticEventSubsystem` (as R05 did).
- UE 5.8 has no `AddReplicatedLooseGameplayTag`: `Carry.State.Active` is set with `SetLooseGameplayTagCount(…, TagOnly)` (idempotent, replicated).
- Dev-command / debug-view helpers are inside file-named namespaces (unity-build collision rule from the 2026-11-14 maintenance).
- Stone is now heavy (guide C2.3); its bag-page slot moved to the new ordinary `Rock`. R01's `InventorySlotSpec` "slot data check" now uses Rock; R01's S5 grant test uses the real component instead of the deleted stub.
- `AStubCarryableActor` shows a small cube (no collision) so `CarryDummy` is visible; `UStubThrowImpactSink.letItemLand` added for the "do not land" test.
- Extra spec rows beyond the guide's six: defaults, seam registration, Downed refusal, SlotCount cvar, five actions cancelled once, spoil time kept through the hands, pawn-removed safety net, impact sink "do not land", carried actor destroyed.

## Open / handoffs outside B07
- C2.3: sockets `carry_01` / `carry_02` on the character skeleton not added (editor task; without them the mesh draws at the mesh root).
- C10.6: no water volume added to `TestMap_Inventory` (swim net untested live).
- C10.7 two-player check (listen server + client, late joiner, disconnect) NOT done.
- Seams still stubbed: `IBPI_ThrowImpactSink` (R03), `IBPI_ActionService` (R04, from R01). One-line `interruptCarry` calls still to add by B02 (Downed/Death/Restrained), R07 (BeginSwim), R12 (Sleep), B20 (`handlePlayerLeft`).
- Input (R04/B17): drop/throw keys not mapped to `serverDropCarried(-1)` / `serverThrowCarried(-1, cameraForward)`.

## Build / test log
- C0–C10: Editor Development build clean, no new warnings.
- Automation `Awaken.Carry` 10/10, `Awaken.Inventory` 36/36, `Awaken.Equipment` 12/12 (58 total).
- Offline standalone `-game` on TestMap_Inventory: Give Log 3 (2 carried, 1 loose), Drop, Throw (landed as a loose log), FillHands → HandsFull, Interrupt Downed (2 dropped at the feet), Give Trunk (both slots), Drop, CarryDummy → Throw refused CannotThrow → Drop, Give Stick (bag), `Awaken.Item.Validate` 0 errors — all verified from the log.

---

# Implementation Status — Doc R02 Crafting

Guide: `TheAwaken_DocR02_StepByStep_Implementation_Guide.md` · Folder `CraftingFramework`

## Sections
| Section | State |
| --- | --- |
| CR0 Scaffolding | done — `LogAwakenCrafting`, `UCraftingSettings` (Project Settings → Game → Awaken Crafting), `UCraftingServices` |
| CR1 Types, tags, seam | done — `IBPI_ProgressionQuery`; default is the real R06 bridge (see deviations) |
| CR2 Recipe data, catalog, data check | done — `UDA_CraftingRecipe`, `UCraftingRecipeSubsystem`, `UBFL_CraftingValidation`; `Recipe` asset type in DefaultGame.ini; content: 4 recipes in `/Game/Awaken/Recipes`, new items `Hatchling` (Materials slot M4) and `StoneSpear` (new Weapons slot W9); `Awaken.Craft.Validate` 0 errors |
| CR3 Craft button list | done — `UBFL_Crafting::evaluateRecipe` / `buildRecipeList` |
| CR4 Station component | done — `UCraftingStationComponent`, `AStubCraftingStation` |
| CR5 Crafting component, session, staging | done — replaces the TEMPORARY `CraftingComponent.h/.cpp` (now `UCraftingComponent.h/.cpp`); already on `AAwakenCharacter`, added to `AInventoryTestCharacter` (CR5.7) |
| CR6 Request / complete a craft | done |
| CR7 Ending a session | done — pawn and station `EndPlay` safety nets, `UBFL_Crafting::closeSession` / `handlePlayerLeft` |
| CR8 Networking | done (compiled) — five server requests through R01's gate; client-side rows not verified |
| CR9 Dev tools, tests | done except CR9.7 (two-player) |

## Deviations from the guide (forced by the existing project)
- Doc R06 Progression exists: `UCraftingServices` registers `UCraftingProgressionBridge` (asks `UProgressionComponent` on the GameState) instead of the stub. `UStubProgressionQuery` stays for tests; `Awaken.Craft.StubUnlock` switches the local machine to the stub (for TestMap_Inventory, whose GameState has no Progression component) and logs a warning.
- Not redefined, owners' headers included: `Interaction.FailReason.InUse` (B18), `Cosmetic.Event.Craft.Started/Finished` (B21). `Station.CraftingTable` / `Station.Forge` are still TEMPORARY duplicates here (no B01/B10 tag header declares them).
- No `IBPI_CosmeticEventSink` exists: cosmetic events go through B21's `UCosmeticEventSubsystem` (as R05/B07).
- B18's `UInteractionLockComponent` exists: if a station's actor also carries one, `tryLock` / `release` mirror the hold into it (holder = the Character, as B18 uses).
- `FD_CraftingChanged` lives in `S_CraftingFramework.h` (UHT delegate-only-header fix); `D_CraftingFramework.h` just includes it.
- `UCraftingComponent::EndPlay` only stops the timer on `EndPlayInEditor` / `Quit` (world teardown) instead of running the full close; destroy / removal still closes with `PawnRemoved`.
- Dev-command and debug-view helpers are in file-named namespaces (unity-build rule).
- Content: `Hatchling` duplicated from Stick (stackable material), `StoneSpear` from Spear (weapon). StoneSpear needed a 200×100 slot; none was free on the Weapons page, so slot W9 was added to `DA_Page_Weapons`. `Progression.Recipe.StoneSpear` added to DefaultGameplayTags.ini (owner R06).
- Extra spec rows beyond the guide's ten: Defaults (Section 1), Station lifecycle (id kept, forceRelease OutOfRange, pawn removed), Bag refused (NotFound, InsufficientStaged, BagRequired).

## Open / handoffs outside R02
- CR9.7 two-player check (listen server + client, refusals told only to the requester, disconnect frees the station) NOT done.
- One-line `closeSession` calls still to add by B02 (Downed / Died before `detachBag`), R17 (SceneStarted), B20 (`handlePlayerLeft` before R01's), B18 (`forceRelease(OutOfRange)` on lock release).
- B18 should replace `serverUseStation` + `stationUseRange` with its own interaction calling `enterStation`.
- B01: no Crafting Table / Forge piece carries `UCraftingStationComponent` yet; B17: no bag screen calls the five requests.
- R07: no montage behind `animationTag`; `craftSeconds` (K2) is the only crafting time.
- Appendix C open points (K2, K5, K7, K13, K14, K16, heavy / multi-copy outputs) not confirmed with the designer.

## Build / test log
- CR0–CR9: Editor Development build clean, no compiler warnings.
- Automation `Awaken.Crafting` 13/13, `Awaken.Inventory` 36/36, `Awaken.Equipment` 12/12, `Awaken.Carry` 10/10 (71 total). (First run: R01's slot data check failed on StoneSpear's too-small slot; fixed by slot W9.)
- Offline standalone `-game` on TestMap_Inventory, verified from the log: catalog 4 recipes, Validate 0 errors; stage sticks (3 red) → rocks (Arrow/Hatchling/Spear green) → Craft Spear started, second press and a stage refused CraftInProgress, spear granted after 1.5 s; StageAll with spears → 3 white, Craft Hatchling refused ExtraIngredients, Close returned 3 types; SpawnStation CraftingTable entered, StoneSpear refused BlueprintLocked, after StubUnlock listed green, crafted after 2 s.

## Imported FAB assets
None. The stub station shows the engine cube.

---

## Maintenance — 2026-11-14 (project failed to build on open; Rider showed 58 issues)
- **Build failure, cause 1 (code):** a unity-build name collision. `TimeCheatCommands.cpp`, `WeatherCheatCommands.cpp` and `EquipmentDevCommands.cpp` each define `report` / `cmdSet` / `cmdDump` / `dumpCommand` in an anonymous namespace; when UBT's adaptive unity build regrouped files they landed in one translation unit (C2084/C2374). Fix: each file's anonymous namespace is nested in a file-named namespace. Verified by compiling the whole module as a single unity file (`-StressTestUnity -DisableAdaptiveUnity`).
- **Build failure, cause 2 (environment):** the machine runs out of commit memory (16 GB RAM + ~11 GB page file) with Unreal Editor + Rider open; UBA reports "Failed to create shared memory" and Windows killed `cl.exe` (low-virtual-memory event). Not a code issue; enlarging the page file is recommended (user action).
- **Rider "Toolset, Environment" (58 × MSB4236):** Visual Studio Community 2026 lacked its .NET SDK component, so its MSBuild had no .NET SDK resolver and the engine's C# programs could not load. Fixed by adding `Microsoft.NetCore.Component.SDK` with the VS Installer; the solution now loads 60/60 projects. Remaining 3 items are NuGet vulnerability notices in Epic's engine tool programs (not game code).
- **Tests:** `Awaken.Inventory` 36/36 and `Awaken.Equipment` 12/12 pass; live standalone run on TestMap_Inventory exercising both systems is clean.

---

# Integration — Mohamed's frameworks (2026-11-26)

Source: `C:\Users\tr\Desktop\TheAwaken\TheAwaken` (full copy of the module). Every change beyond a plain copy is in `INTEGRATION_CHANGES_Mohamed.md`.

## What came in
- 28 frameworks (R03, R04, R06–R15, R17, B03–B06, B11, B13–B22, R07 in progress): 199 new files, 144 updated, 4 empty placeholders removed (`BPC_FirstPersonCameraComponent`, `WaterBody`). Localization, Time, Spawn, Weather, Dev Tools and Character Animation were already current.
- Files that differed only in line endings were not copied (122, mostly in R01 / R05 / R13).
- Yasir's frameworks unchanged except 3 R01 files (Mohamed's edits: `DamageType.Illness` now owned by R03; the Inventory fixture re-registers the Survival / Health stubs that B03 / R03 now replace).

## Integration fixes (forced by the merge)
- `TheAwaken.Build.cs`: Mohamed's module list; the NVIDIA `DLSSBlueprint` / `StreamlineDLSSGBlueprint` are added only when their plugin is enabled in `TheAwaken.uproject` (not installed on this machine).
- `TheAwaken.uproject`: CommonUI plugin enabled.
- Unity-build collisions (C2084 / C2086): `CombatCheatCommands`, `GameFlowDevCommands`, `CinematicCheatCommands` nested in file-named namespaces; `AudioValidation::findTag` → `findAudioTag`; Settings `dumpCommand` → `settings_dumpCommand`.
- VFX crash: `UVFXCosmeticBridge` / `UVFXWeatherPresenter::Initialize` skip listener registration when the world has no game instance (bare spec worlds) instead of hitting `check(Router)`.

## Open / handoffs
- **Mohamed's Config / Content were not delivered.** At game-instance start his frameworks log errors for the missing setup: no Difficulty profiles (plus an ensure), no Survival tuning asset, `GameUserSettingsClassName` not `AwakenGameUserSettings`, no `DA_UIConfig` / `DA_SettingsConfig`, no Cinematic test scene tag. Automation fails every spec that starts a game instance on those logged errors, **including R01 / R05 / B07 / R02's** — their own assertions all pass.
- **Carry crash in a full `Awaken` run (Yasir's B07, not changed):** after the Carry specs, Mohamed's `Awaken.Cinematic.HostRecord` starts PIE; a leftover spec world's `UCarryComponent::EndPlay → interruptCarry → raiseEnded` calls `UGameplayMessageSubsystem::HasInstance(this)` with no world, and `HasInstance` asserts (`World && bSupported`). Run the groups separately until fixed (guard with `GetWorld() != nullptr` before `HasInstance`; the same pattern is in `UCraftingComponent`).
- `Awaken.Environment.NightMinimum` (B21) fails an assertion in code this integration did not touch — for Mohamed.
- NVIDIA DLSS / Streamline plugins: install + enable if the DLSS and frame-generation settings are wanted.

## Build / test log
- Editor Development build clean, no compiler warnings (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`: the full UBA build runs out of commit memory with Rider open).
- Automation, each group in its own editor process: 168 tests, 85 pass, 83 fail. Of the 83, 79 fail only on the logged missing-setup errors above (R01 33, R05 11, B07 10, R02 13, Audio 4, Loading 3, GameFlow 2, SessionHandshake 2, UI 1); 4 fail an assertion — `Cinematic.HostRecord` (test tag missing), `Settings.PresetTable` / `RangeClamp` (`DA_SettingsConfig` not set), `Environment.NightMinimum` (pre-existing). Fully green: Combat, Cosmetic, Dialogue, Interaction (+Extension), Localization, Progression, Save, SessionLobby, Survival, Time, Weather.
- Rebuilt 2026-11-27 after withdrawing `0f6f565` / `46372a4` (an older integration plus Enhanced Input assets and config entries, see `INTEGRATION_CHANGES_Mohamed.md`, History note): normal build and whole-module unity stress build clean. With logged errors not counted (`bSuppressLogErrors=True`), each group in its own process: **164/168 pass**, no crashes. R01 36/36, R05 12/12, B07 10/10, R02 13/13. The 4 failures are the assertion failures above (`Cinematic.HostRecord`, `Settings.PresetTable`, `Settings.RangeClamp`, `Environment.NightMinimum`).

---

# Implementation Status — Doc B01 Building

Guide: `TheAwaken_DocB01_StepByStep_Implementation_Guide.md` · Folder `BuildingFramework` · Report: `Reports/DocB01_Building_Framework_Implementation_Report.md`

## Sections
| Section | State |
| --- | --- |
| BU0 Scaffolding | done — `LogAwakenBuilding`, `UBuildingSettings` (Project Settings → Game → Awaken Building); `Landscape` added to Build.cs |
| BU1 Types, tags, interfaces | done — `IBPI_Buildable`, `IBPI_StructuralNode`, `IBPI_BuildKeepOut`; two B21 cosmetic tags added |
| BU2 Support graph, geometry | done — tier-1 tests pass |
| BU3 Piece / blueprint data, catalog, data checks | done — 12 `DA_Piece_*`, `DA_Blueprint_LogShelter`, 12 `SM_Build_*` box meshes, LogHalf / LogQuarter items; catalog loads 12 + 1; `Awaken.Build.Validate` 0 errors |
| BU4 Carrier, subsystem core, piece actor | done — B19 carrier shell filled |
| BU5 Placement | done |
| BU6 Integrity, collapse, damage | done — R03 `routeHitToObject` patched |
| BU7 Demolition, refunds, repair | done |
| BU8 Prebuilt blueprints | done (LogShelter content created; deposit flow not played live) |
| BU9 Two-point lines | done (code) |
| BU10 Lights and fuel | done (code) |
| BU11 Ladders, climbing ropes | done (code) |
| BU12 Build component, preview, input | done — replaces TEMPORARY `UBuildToolComponent` (deleted); `IA_Build*` + `IMC_Building`, toggle on B in `IMC_Gameplay`; preview uses the engine `BasicShapeMaterial` (no `M_BuildPreview`, see deviations) |
| BU13 Save and restore | done — `buildingSave` on `AAwakenGameState`; B06 restore-order key and safe-spot patch |
| BU14 Dev tools, tests | dev commands, debug view, tier 1 + tier 2 done; `TestMap_Building` in `/Game/Awaken/Tests`; BU14.7 steps 1–2 only; BU14.8 not done |

## Deviations from the guide
- Tier-2 test floor: UE 5.8 refuses `SetStaticMesh` on a registered Static component, so the floor is spawned Movable (object type still WorldStatic) and pushed into the Chaos query structure (the fixture never steps physics).
- `BuildingSpec.cpp` written from the guide's two examples + table: 11 tests (Place 3, Collapse 3, Demolish 2, Lights 1, Climb 1, Save 1). Blueprint, Lines, Data, keep-out, ice and movePiece rows not yet written.
- Interim stubs of BU5/BU6/BU8 skipped (all sections applied before the first compile).
- No other code change was needed: the guide's code compiled clean as written.
- Content: `M_BuildPreview` not created — compiling its shaders crashed the editor (out of commit memory); the settings point at `/Engine/BasicShapes/BasicShapeMaterial` (`Color`), so the preview is opaque. `climbKind` uses a TEMPORARY `DA_ClimbKind_Placeholder` (PrimaryAssetLabel) until R07. Test map in `/Game/Awaken/Tests`, no frozen water body (ice follows Weather), no per-map kit (use `Awaken.Item.Give`). A second editor crash was caused by `duplicate_asset` + `load_level` of the same map; the map was then made headless.

## Open / handoffs outside B01
- A translucent `M_BuildPreview` (when the page file allows a shader compile).
- BU14.7 steps 2–8 (the dev commands aim along the view, so they need a player at the mouse or a PIE run driven from the editor) and BU14.8 two-player check.
- Handoffs (guide Appendix C): B21 `DT_CosmeticEvents` rows; B09, B10, B11, B02/R14, R07, R12, R13, B12, B17, Doc02 18.1 streaming.
- Appendix C designer questions open (BD7, BD11, BD16, BD31–33, BD35–37, BD39, log weights, explosions, debris damage, Demolished message).

## Build / test log
- Editor Development build clean, no warnings. Whole-module unity stress build clean.
- Content pass, standalone `-game` on TestMap_Building: catalog 12 pieces + 1 blueprint, `Awaken.Build.Validate` 0 errors, a mid-air foundation refused `NoValidSupport`.
- Automation (each group in its own process, logged foreign errors suppressed): Building 18/18, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Cosmetic 2/2, Combat 4/4, GameFlow 5/5, Save 8/8.

## Imported FAB assets
None.

---

# Implementation Status — Doc B02 Checkpoint & Respawn

Guide: `TheAwaken_DocB02_StepByStep_Implementation_Guide.md` · Folder `CheckpointRespawnFramework` · Report: `Reports/DocB02_CheckpointRespawn_Framework_Implementation_Report.md`

## Sections
| Section | State |
| --- | --- |
| CP0 Scaffolding | done — `LogAwakenCheckpoint`, `UCheckpointSettings` (Project Settings → Game → Awaken Checkpoint) |
| CP1 Types, tags, seams, stubs | done — `IBPI_CheckpointGuardService`, `IBPI_AwayDeathResolver` + stubs; `E_PlayerLifeState` now B02's own |
| CP2 Rules, vibes, checkpoints, list, data checks | done — content in `/Game/Awaken/Checkpoint` (rules, 4 vibes, `DT_DungeonDefinition` with CaveA, `DA_CheckpointList_TestMap_Checkpoint`); `CheckpointRules` asset type in DefaultGame.ini |
| CP3 Checkpoint subsystem | done — B06 game start from `getGameStartTransform` (TODO_B02 removed) |
| CP4 Life component, services | done — `UPlayerLifeComponent` on `AAwakenPlayerState` (getLifeState / setLifeState forward to it); `UCheckpointServices` is R01's player-state query and bag service, R13's bag provider and a save gate |
| CP5 Downed and revive | done — `AAwakenCharacter` is the revive target |
| CP6 Death, bag, respawn, arrival ladder | done — B03 respawn meters are minimums |
| CP7 Restrained and escape | done |
| CP8 Death bag registry and actor | done (no bag mesh yet) |
| CP9 Save, away players, returns | done on the B02 side; B20 must make the CP9.6 calls |
| CP10 Dev tools, tests, acceptance | dev commands, debug view, tier 1 + tier 2 done; `TestMap_Checkpoint`; offline step 1 + Death.Force friendly/enemy/dungeon verified; multiplayer steps not done |

## Deviations from the guide
- UHT include order: two headers had includes after `.generated.h` (fixed). Otherwise the guide's code compiled as written.
- Tier-2 floor uses B01's Movable-mesh fix; `runTimers` advances `GFrameCounter` (FTimerManager ticks once per frame and the fixture never steps one).
- `CheckpointSpec.cpp` written from the guide's table: 12 tests (single-player reload, Bagless death, retry limit, the full ladder to Released, guard count, the away-resolver rows not written).
- Content made headlessly (`-run=pythonscript`); test map in `/Game/Awaken/Tests`; no underwater checkpoint (needs a water volume); no `BP_DeathBag`.

## Open / handoffs outside B02
- Patches to Mohamed's frameworks (B19, B03, B06) are final (no approval needed, user 2026-11-29). Still to do on his side: B20 (`IBPI_AwayDeathResolver`, CP9.6 calls), B13 Difficulty profiles (guard count is 0 without them), B19 check the capsule overlaps the interaction channel in PIE, B06 an underwater flag in `isUsable`.
- B12 / R14 guard service; R04 selective clear; R07 animations; B09 / R07 end a ride or climb before death; B01 `resettleBagsNear` + keep-out on the bag; B14 thaw; B17 UI; R13 capture paths; R17 vibe scenes.
- CP10.6 multiplayer steps 3–10 and the single-player reload (step 2) not run.

## Build / test log
- Editor Development build clean, no warnings (`MaxParallelActions=2`: 4 ran out of compiler heap). Whole-module unity stress build clean.
- Automation, each group in its own process: Checkpoint 16/16, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Building 18/18, Survival 6/6, GameFlow 5/5, Save 8/8, Combat 4/4, Interaction 9/9, Session 6/6, Dialogue 6/6.
- Standalone `-game` on TestMap_Checkpoint: 4 records / 1 dungeon, Validate 0 errors; Death.Force friendly → bag + respawn at the checkpoint, Healthy; enemy → Restrained at the camp (guards requested, count 0); dungeon CaveA → Restrained at the cave, no guards.

## Imported FAB assets
None.

---

# Implementation Status — Doc B09 Item Transport

Guide: `TheAwaken_DocB09_StepByStep_Implementation_Guide.md` · Folder `ItemTransportFramework` · Report: `Reports/DocB09_ItemTransport_Framework_Implementation_Report.md`

## Sections
| Section | State |
| --- | --- |
| TR0 Scaffolding | done — `LogAwakenTransport`, `UTransportSettings` (Project Settings → Game → Awaken Transport) |
| TR1 Types, tags, ride seam | done — `IBPI_RideMovement` + `UStubRideMovement` |
| TR2 Line definition, asset type, content | done — `DA_Transport_Rope/Slider/AdvancedSlider` in `/Game/Awaken/Transport`; `TransportLink` asset type in DefaultGame.ini; new `DA_Piece_Slider` / `DA_Piece_AdvancedSlider`; `lineActorClass` = `TransportLinkActor` on all three line pieces. Slider blueprints not made |
| TR3 Pure rules | done — `FTransportMath`, 4 tier-1 tests |
| TR4 B01 patch | done — `removeLine`, `findLineActor`, `onLineRemoved`, `onLinesCleared` (first line of `clearAll`) |
| TR5 Subsystem core | done |
| TR6 Line actor | done |
| TR7 Send from storage, arrival | done |
| TR8 Send carried | done |
| TR9 Riding | done — TEMPORARY `UDefaultRideMovement` until R07; `UTransportRiderComponent` |
| TR10 Line removed, regrown tree | done |
| TR11 Patches outside | done — Character + test character component, GameMode leave cleanups, B06 save position, B07 debug view. TR11.5 needed no change (`Interaction.Rope` already allowed while carrying) |
| TR12 Networking | done (compiled); client-side rows not verified |
| TR13 Dev tools, tests | dev commands, debug view, 16 tests done; TR13.7 step 1 only; TR13.8 not done |

## Deviations from the guide
- The guide's code compiled clean as written; no fixes. TR5.3's TEMPORARY bodies were skipped (all sections written before the first compile).
- Slider pieces are copies of `DA_Piece_Rope` (maxLineDistance 6000, not manually buildable); the B01 slider blueprints (storage / no-storage ends) are not created. TR13.6 map additions not made (pieces are runtime records).
- Content made headlessly (`-run=pythonscript`).

## Open / handoffs outside B09
- Designer questions: guide Appendix C 1–10.
- R07 RopeRide mover (replaces `UDefaultRideMovement`) and look-limit data; R03/R07 fall damage; R04/B17 jump binding and blocks while riding; B17 Send button + refusal lines; B08 `destroyLinesTouchingBox` on regrowth; R09/R15 presentation; R10 strings and reason rows; B04 stance eye.
- TR13.7 steps 2–8 (need placed walls and a player at the mouse) and TR13.8 two-player check NOT done.

## Build / test log
- Editor Development build clean, 0 warnings (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`). Whole-module unity stress build clean.
- Automation, each group in its own process, logged foreign errors suppressed: Transport 16/16, Building 18/18, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Interaction 9/9, Combat 4/4.
- Standalone `-game` on TestMap_Building: 3 line types loaded, `Awaken.Transport.Validate` 0 errors.

## Imported FAB assets
None. Packets use the engine cube.

---

# Implementation Status — Doc B10 Processing

Guide: `TheAwaken_DocB10_StepByStep_Implementation_Guide.md` · Folder `ProcessingFramework` · Report: `Reports/DocB10_Processing_Framework_Implementation_Report.md`

## Sections
| Section | State |
| --- | --- |
| PR0 Scaffolding | done — `LogAwakenProcessing`, `UProcessingSettings` (Project Settings → Game → Awaken Processing) |
| PR1 Types, tags, delegate | done |
| PR2 Recipes, asset type, content | done — 6 `DA_Proc_*` in `/Game/Awaken/Processing`; `ProcessingRecipe` asset type in DefaultGame.ini; 9 new items with their own bag slots; RawMeat / UncleanWater linked |
| PR3 Pure rules | done — `FProcessingMath`, 3 tier-1 tests |
| PR4 B01 patch | done — `extinguishLight(…, atGameTime)`; the fuel-out timer passes its due time |
| PR5 Subsystem core | done — host registry, R13 World participant `Processing.World` |
| PR6 Station component | done |
| PR7 Starting a job | done |
| PR8 Running a job | done |
| PR9 Crops | done |
| PR10 Collecting / harvesting | done |
| PR11 Station actor, request component | done — `AProcessingStationPieceActor`, `UProcessingRequestComponent` |
| PR12 Losing a station | done |
| PR13 Patches outside | done — request component on `AAwakenCharacter`; 5 station Blueprints in `/Game/Awaken/Processing/Stations`; new Furnace / DryingRack / SoilPlot / Sawmill pieces, Campfire repointed; `Interaction.Machine` allowed while carrying |
| PR14 Networking | done (compiled); client-side rows not verified |
| PR15 Dev tools, tests | dev commands, 13 tests done; PR15.7 step 1 only; PR15.8 not done |

## Deviations from the guide
- The guide's code compiled clean as written; no fixes. PR5.3 TEMPORARY bodies skipped (all sections written before the first compile).
- Every new bag item got its own new slot in its page layout (R01 forbids undeclared sharing); positions are placeholders.
- Food items copied from RawMeat (spoil to SpoiledMeat, no SpoiledFish item); materials from Stick; Pot from Pouch (Instanced, `Item.Category.Container`). `requiresProcessing` left off Log (also a building material).
- Station pieces are copies of `DA_Piece_Campfire` (its mesh and cost); rack / plot / sawmill have `emitsLight` off.
- Content made headlessly; standalone checks with `-nullrhi` (rendering runs out of commit memory).

## Open / handoffs outside B10
- Designer questions: guide Appendix C 1–12.
- B17 station screen calling `requestInsert` / `requestCollect`, reason lines, JobReady notice; B14 daily rain hours; R09/R15 station loops and crop stages; R10 strings and reason rows; R13 round-trip test listing `Processing.World` (B06 restore row 7 now names it, 2026-12-02); R01 optional keep-contents `takeOutOfBag`; B04 stance eye.
- Content: real station meshes, a SpoiledFish item if wanted, final slot positions.
- PR15.7 steps 2–8 (need placed stations and a player at the mouse) and PR15.8 two-player check NOT done.

## Build / test log
- Editor Development build clean, 0 warnings; whole-module unity stress build clean.
- Automation, each group in its own process, logged foreign errors suppressed: Processing 13/13, Transport 16/16, Building 18/18, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Interaction 9/9, Combat 4/4, Time 3/3. (First pass: 4 groups crashed at startup on commit memory with Rider open; all passed after Rider was closed.)
- Standalone `-game -nullrhi` on TestMap_Building: `Processing framework started (6 recipe(s))`; Processing / Item / Build / Transport Validate all 0 errors.

## Imported FAB assets
None.

---

# Implementation Status — Doc B08 Harvest & Corpse

Guide: `TheAwaken_DocB08_StepByStep_Implementation_Guide.md` · Folder `HarvestCorpseFramework` · Report: `Reports/DocB08_HarvestCorpse_Framework_Implementation_Report.md`

## Sections
| Section | State |
| --- | --- |
| HV0 Scaffolding | done — `LogAwakenHarvest`, `UHarvestSettings` |
| HV1 Types, tags, interfaces, stubs | done — `IBPI_HarvestHittable`, the two regrowth seams + stubs; R01 tool tags `Item.Tool.Harvest` / `Item.Tool.Fell` |
| HV2 Data, catalog, content | done — 3 profiles, `DA_TreeType_Pine`; `HarvestProfile` / `TreeType` asset types; Hide, Cloth, Knife (own bag slots), StarterAxe tagged |
| HV3 Pure rules | done — `FHarvestMath`, 4 tier-1 tests |
| HV4 Harvest source component | done |
| HV5 Corpse actor core | done |
| HV6 Subsystem core (death → corpse, hold forwarding) | done |
| HV7 Harvest in place | done |
| HV8 Carrying a corpse | done — `UHarvestRequestComponent` |
| HV9 Trees, falling trunk, root | done — `BP_Tree_Pine`, Geometry Script cylinder meshes |
| HV10 Tree registry, carrier, regrowth, save | done — R13 World participant `Harvest.Trees`; B19 `UCutTreesCarrierComponent` filled |
| HV11 Patches outside | done — R03 `routeHitToObject` (harvest branch before B01's) + `hitDirection`; Character component. HV11.5 tables not done |
| HV12 Networking | done (compiled); client-side rows not verified |
| HV13 Dev tools, tests | dev commands, debug view, 12 tests done; HV13.6 step 1 only; HV13.7 not done |

## Deviations from the guide
- The guide's code compiled clean as written; no fixes. TEMPORARY blocks skipped (all sections written before the first compile).
- B01 and B09 now exist, but the regrowth seams stay on the guide's stubs (the spec asserts on them); real registration is a follow-up.
- New bag slots M_Hide, M_Cloth, W_Knife (placeholder positions). Knife copied from Spear, Hide / Cloth from Stick.
- Test map additions (test deer, bandit, pines) and the HV11.5 table rows not made. Content made headlessly.

## Open / handoffs outside B08
- Follow-up (Yasir): register B09's line sink (`destroyLinesTouchingBox`) and a B01 records-based spot query.
- B12 / R16 / R14 source component on NPCs; B17 / R04 carry-body input, popup, reason lines; R07 montages; R09 / R15 presentation; R10 strings and reason rows. (B06 restore row 9 now names `Harvest.Trees`, 2026-12-02.)
- HV13.6 steps 2–13 and HV13.7 two-player check NOT done.

## Build / test log
- Editor Development build clean, 0 warnings. Whole-module unity stress build clean with Rider closed (two runs with Rider open failed with C1060, out of compiler heap).
- Automation, each group in its own process, logged foreign errors suppressed: Harvest 12/12, Combat 4/4, Inventory 36/36, Carry 10/10, Interaction 9/9, Building 18/18, Processing 13/13, Transport 16/16, Equipment 12/12, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Time 3/3.
- Standalone `-game -nullrhi` on TestMap_Inventory: `Harvest framework started (3 profiles, 1 tree types)`; Harvest / Item / Build / Processing / Transport Validate all 0 errors.

## Imported FAB assets
None.

---

# Implementation Status — Doc R07 Character & Animation

Guide: `TheAwaken_DocR07_StepByStep_Implementation_Guide.md` · Folder `CharacterAnimationFramework` · Report: `Reports/DocR07_CharacterAnimation_Framework_Implementation_Report.md`

## Sections
| Step | State |
| --- | --- |
| 1 Folders, log, enums, structs, tags | done |
| 2 Data assets, settings, data check | done — `UCharacterAnimationSettings` (Project Settings → Game → Awaken Character Animation); asset types `ClimbKind`, `WeaponAnimSet`; `Awaken.Character.Validate` |
| 3 Character parts | done — outfit mesh, visuals, breath on `AAwakenCharacter` |
| 4 Cosmetic mesh | done (code); the pool is empty (no meshes in the project) |
| 5 Speed, tags, state, ability blocking, getStance | done — six GA_ constructors, `canAttack`, `bindGatingEvents`, `getStance` |
| 6 Prediction (saved move, network move data) | done — plus the sprint compressed flag (`FLAG_Custom_0`, host-checked) and replay guards (follow-up 2026-12-01); bad-network measurement not run |
| 7 Water, ice, current, breath | done — `UBreathComponent`; `applyIceLift` closes gap G8 |
| 8 Falling, fall damage, drop-ahead | done |
| 9 Climbing | done — `IBPI_Climbable`, `AClimbPointActor`, `AClimbablePieceActor` (B01 ladders and ropes) |
| 10 Squeeze, RopeRide, Dodge | done — Squeeze runs on the engine's crouch inside Walking (follow-up 2026-12-01); RopeRide through B09's `IBPI_RideMovement` (`UAwakenRideMovement` replaces B09's TEMPORARY mover); `GA_Dodge` calls `beginDodge` |
| 11 Look, turn in place | done |
| 12 AnimInstance | done (C++ base `UAwakenAnimInstance`, `UGCN_ActionAnimation`); no animation Blueprint or animations |
| 13 Death presentation, ragdoll | done for players (B08 owns the enemy corpse) |
| 14 Outfit, armor, held item, head hiding | done (code) — Camera `applyOwnerHeadHidingToMeshes` |
| 15 Context montages, bag montage, noise | done — context rows limited to Cosmetic.Received and Interaction.Hold* |
| 16 Notifies never decide | rule kept |
| 8 Dev tools, tests | done — `Awaken.Player.Teleport`, `Awaken.Character.*`, `Awaken.Debug.Locomotion`; 8 tests. Network tests 6–10 and 8.5 not done |

## Deviations from the guide
- The guide gives fragments, not files: most of the code was written from its steps and checked against the 5.8 engine headers.
- The movement component moved from `GameFrameworkClassTable` (same class path); the B19 stub and the empty placeholder pair were deleted.
- RopeRide uses B09's seam and B09's replicated ride instead of a second `FS_RopeRideState`; B01's climbing pieces get `AClimbablePieceActor`; B02's replicated life state feeds the poses; B08 owns the enemy ragdoll.
- The climb press is routed host → client RPC → the owner's next move (B18 runs interact on the host). The jump flag in the move lets go of a climb.
- Swimming overrides `IsInWater` / `ImmersionDepth` from the water registry. The strong current reads Weather's `getRiverStrength(bodyId)` against `getStrongCurrentThreshold()` (follow-up 2026-12-01; the first commit wrongly said B14's function did not exist and used flow / `currentFullStrength`).
- B01 `climbKind` narrowed to `UDA_ClimbKind`; `DA_ClimbKind_Placeholder` deleted. The Camera's `getConfig` made public. `Progression.Ability.Climbing` declared here (TEMPORARY, owner R06).
- Follow-up 2026-12-01 (from the comparison with Mohamed's version, `Reports/DocR07_Comparison_Mohamed_vs_Yasir.md`): Squeeze is Walking + the engine's crouch at `squeezeCapsuleHalfHeight` instead of a custom mode (`E_CustomMoveMode::Squeeze` kept, unused); sprint rides as `FLAG_Custom_0`, honoured by the host while its own `Action.Sprint` is present or for `sprintFlagGraceSeconds` after the flag rose; a replayed climb begin skips the occupied check; the host refuses a climb request beyond `climbReachDistance` of the route (`OutOfRange`). Tuning: `currentFullStrength` and `strongCurrentThreshold` removed, `sprintFlagGraceSeconds` (0.5) and `climbReachDistance` (300) added.
- Compile fixes: `OutLifetimeProps`, a qualified `getClimbRoute`, no `IsInsideWorld` in 5.8 (teleport refuses below `KillZ`).

## Open / handoffs outside R07
- Art: skeletal mesh, animation Blueprint, climb and weapon animations, outfit and armor meshes, GCN Blueprints per cue. `Awaken.Character.Validate` = 20 errors until then.
- Designer decisions in guide 7.2 (firearm aim, Explosion ends a climb, diving tool, view pass, falling into water, rename, the move, `Cosmetic.Event.Combat.Swing`).
- B12 noise tags and seam; B17 `isDropAhead` / `playLocalMontage` / bag check / breath indicator; R06 the climbing tag; R10 `Character.Prompt.Climb`; B21 Swing event.
- Bad-network correction counts (Step 6), guide 8.4 tests 4–10, two-player check 8.5.

## Build / test log
- Editor Development build clean, 0 warnings; whole-module unity stress build clean.
- Automation, each group in its own process, logged foreign errors suppressed: Character 8/8, Combat 4/4, Inventory 36/36, Carry 10/10, Building 18/18, Transport 16/16, Interaction 9/9, Environment 7/8 (NightMinimum, pre-existing), Weather 7/7, Survival 6/6, Equipment 12/12, Crafting 13/13, Checkpoint 16/16, Processing 13/13, Harvest 12/12, GameFlow 5/5, Save 8/8, Time 3/3, Cosmetic 2/2, Dialogue 6/6, Progression 6/6.
- Standalone `-game -nullrhi` on TestMap_Building: `Awaken.Character.Validate` 20 errors (all art gaps), `Awaken.Build.Validate` 0.
- Follow-up 2026-12-01: Editor Development build clean, 0 warnings (unity stress build not re-run). Each group in its own process, logged foreign errors suppressed: Character 8/8, Combat 4/4, Transport 16/16, Building 18/18, GameFlow 5/5, Carry 10/10, Interaction 9/9, Checkpoint 16/16, Survival 6/6.

## Imported FAB assets
None.

---

# Implementation Status — Doc B12 AI & NPC

Guide: `TheAwaken_DocB12_StepByStep_Implementation_Guide.md` · Folder `AINPCFramework` · Report: `Reports/DocB12_AINPC_Framework_Implementation_Report.md`

## Sections
| Step | State |
| --- | --- |
| 1–3 Plugins, modules, nav config, types, tags, settings, data assets, data check | done — StateTree plugins, AI modules, Dynamic nav; `UAINPCSettings` (Project Settings → Game → Awaken AI); 6 asset types |
| 4–5 Pawn, controller, factions, seam owner | done — `ABaseAICharacter`, `ABaseAIController`, `UAIServices` (faction, noise, guard, save gate) |
| 6–9 Perception, memory, awareness registry, gates, aware state | done — save, sleep (R12 edit) and Talk (R11) gates read the registry |
| 10–14 Goals, StateTree tasks, threat, fear, groups, weapons | done (code); no StateTree assets |
| 15–20 Combat, wounded, rescue, navigation, tiers, activity, bosses | done (code) |
| 21–23 Zones, difficulty, NPC records, save keys AI.Zones / AI.NPCs | done |
| 24 Stand-ins and edits outside | done except deleting `ACombatTestDummy` (kept) |
| 8 Dev tools, tests | 15 commands, 4 views, `Awaken.AI` 13 tests; 8.5 two-player not done |

## Deviations / open
See the report, sections 5 and 7. Main open item: StateTree assets (Validate = 4 errors until authored); R14 population seam is a stand-in. Found in passing and fixed 2026-12-02: B06 restore rows 7 and 9 had no key, so B10's `Processing.World` and B08's `Harvest.Trees` were never restored on load; they now name them (GameFlow 5/5, Save 8/8, Harvest 12/12, Processing 13/13, AI 13/13).

## Build / test log
- Editor Development build clean, 0 warnings. Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`) clean, 2026-12-02. `graphify update .` run after the code.
- Each group in its own process, logged foreign errors suppressed: AI 13/13, Combat 4/4, Interaction 9/9, Dialogue 6/6, Time 3/3, Save 8/8, GameFlow 5/5, Checkpoint 16/16, Character 8/8, Carry 10/10, Harvest 12/12, Inventory 36/36, Cosmetic 2/2, Survival 6/6, Building 18/18, Equipment 12/12, Crafting 13/13, Processing 13/13, Transport 16/16, Progression 6/6, Weather 7/7, Environment 7/8 (NightMinimum, pre-existing).
- Standalone `-game -nullrhi` on TestMap_Building: 5 factions; SpawnTest bandit/survivor initialize with StarterAxe; Follow to a bandit refused NotFriendly; AI Validate 4 errors (missing StateTrees); Item Validate 0.

## Imported FAB assets
None.

---

# Implementation Status — Doc R14 Spawn

Guide: `TheAwaken_DocR14_StepByStep_Implementation_Guide.md` · Folder `SpawnFramework` · Report: `Reports/DocR14_Spawn_Framework_Implementation_Report.md`

## Sections
| Step | State |
| --- | --- |
| 1–3 Log, types, tags, lifecycle interface, settings, data assets, roster, point index, data check | done — `USpawnSettings` (Project Settings → Game → Awaken Spawn); asset types SpawnWaveDefinition, ZoneGarrison |
| 4 `ASpawnPoint` | done — keep-out on every machine, state machine on the server |
| 5–8 Registry, population seam, canSpawnAt, requestSpawn, creation queue, budgets, cap | done — `USpawnSubsystem` replaces B12's population stand-in |
| 9–13 Ambient, zone residents, re-garrison, guards, dungeons | done |
| 14–16 Friendly respawn, Peaceful start, despawning | done except the story-only NPC filter (needs R16) |
| 17 Save key `Spawn`, restore row 5b, creation at GameFlow.WorldRestored | done |
| 18 Edits outside (R01, B06, B02, B12) | done; `Awaken.AI.SpawnTest` deleted |
| 8 Dev tools, tests | 11 commands, 2 views, `Awaken.Spawn` 9 tests; test 10 and 8.5 two-player not done |

## Deviations / open
See the report, sections 5 and 7. Main open items: a `TestMap_AI` with BanditCamp spawn points and a baked roster (`Awaken.Spawn.Validate` = 1 error until then); Mohamed's difficulty profile assets (class defaults used); story-only NPC filter at the Peaceful start (R16).

## Build / test log
- Editor Development build clean, 0 warnings. `graphify update .` run after the code.
- Each group in its own process, logged foreign errors suppressed: Spawn 9/9, AI 13/13, GameFlow 5/5, Save 8/8, Checkpoint 16/16, Inventory 36/36, Combat 4/4, Interaction 9/9, Character 8/8, Harvest 12/12, Building 18/18, Carry 10/10, Dialogue 6/6, Time 3/3, Processing 13/13, Transport 16/16.
- Standalone `-game -nullrhi` on TestMap_Building: framework started with 1 garrison and 2 waves; Validate 1 error (expected, no TestMap_AI); `Awaken.AI.Spawn DA_NPC_Bandit` accepted and created by the queue; Dump shows Deer 0/4, Wolf 0/3, cap 40.

## Imported FAB assets
None.

---

# Implementation Status — Doc R16 NPC

Guide: `TheAwaken_DocR16_StepByStep_Implementation_Guide.md` · Folder `NPCFramework` · Report: `Reports/DocR16_NPC_Framework_Implementation_Report.md`

## Sections
| Step | State |
| --- | --- |
| 1–2 Log, tags, structs, settings | done — `UNPCSettings` (Project Settings → Game → Awaken NPC) |
| 3 `ANPC_Base` : `ABaseAICharacter` | done — tree and name as class defaults; story-only removal when quests are off |
| 4–5 Talk (IBPI_Interactable), IBPI_DialogueNpc, talk lock | done — `Interaction.Talk` (B11); replicated `talkingPawn` |
| 6 Scene hand-off | done — B12's goal listener steps aside for ANPC_Base |
| 7 Death and removal | done — B12's `handleDeath` now calls `onDeathConfirmed` first |
| 8 Barks | done — `UNPCAmbientVoiceComponent`, `UNPCBarkSubsystem`; area limit in R09's tuning |
| 9 Facing | code done (R07 look-target values); aim offset in the anim Blueprint not authored |
| 10–11 Identity, persistence, edits outside, stand-ins removed | done — `ADialogueTestNpc` deleted; no `TODO_R16` left |
| 8 Dev tools, tests | 7 commands, 1 view (+ Streaming / Navigation lines), `Awaken.NPC` 8 tests; test 7 and 8.5 two-player not done |

## Deviations / open
See the report, sections 5 and 7. Main open items: two-player check; NPC mesh, voice pool, TestMap_AI scene and aim offset (content); Mohamed's difficulty profiles (quests fall back to "off on Peaceful").

## Build / test log
- Editor Development build clean, 0 warnings. `graphify update .` run after the code.
- Each group in its own process, logged foreign errors suppressed: NPC 8/8, AI 13/13, Spawn 9/9, Dialogue 6/6, Interaction 9/9, InteractionExtension 2/2, Character 8/8, Combat 4/4, Save 8/8, GameFlow 5/5, Checkpoint 16/16, Time 3/3, Carry 10/10, Harvest 12/12, Cosmetic 2/2, Cinematic 4/5 (HostRecord, pre-existing), Audio 9/11 (Mix.Engine, Settings.Volumes: need an audio device; not confirmed on the pre-R16 build).

## Imported FAB assets
None.

# Implementation Status — Fix pass 2026-12 (DECISIONS D1 to D12)

Branch `yasir`. Commits: `1e0ac18` (fix pass), `5d5d573` (K11), `ed79001` (K7), `b8d061a` (co-op tests), `4b99dcf` (K34), `dbc87f4` (FIX-22), plus guide and note commits.

## Sections
| Item | State |
| --- | --- |
| D1 to D12 code changes | done (see `FIXPASS_FRAMEWORKS_CHANGED.md`) |
| Editor side | not started; list in `FIXPASS_EDITOR_CHANGES.md` |
| K11 Steam and Epic auth | done in code; portal setup open (editor note section 13) |
| K7 host handover copy | done; live two-PC check waits for the EOS transport (B20 Step 22) |
| B20 Step 22 EOS session transport | code done (merged `efe12b8`); portal and editor setup open (editor note section 15); live two-PC check open (checklist in the Step 22 report, includes K7's handover check) |
| K34 held life state | done; the gap is closed: a bleed-out whose hold ends stays a pending death (saved in the Session record) and resolves on the next return |
| SIM-TEST-002/003 co-op tests | done, 9 tests |
| FIX-22 / D11 | measured, outcome (c) |
| FIX-9 | done: `UMessageFanOutSubsystem`, listeners keyed by actor or piece id (card item 4, the engine plugin, stays deferred) |
| FIX-10 project-wide relevance owner | done: `URelevanceSubsystem` for players, AI and corpses on every machine (report `Implementation Guide/Reports/FIX10_Relevance_Report.md`); tuning in the editor (editor note section 14) |
| FIX-14 serialization over frames | done: capture frame reads and copies only; `SaveGameToMemory`, CRC and bytes on the worker; files with object references serialized on the game thread over frames (`serializeBudgetMsPerFrame`). Tests `Awaken.Save.SpreadSameBytes`, `Awaken.Save.SpreadCancelMidCapture`. Report `Reports/FIX14_SaveSerializationOffCaptureFrame_Report.md` |
| SIM-ENV-001 night minimum test | done (test fix: default curve keys) |
| SIM-COMBAT-002 self-test spec | done (`Awaken.Combat.SelfTest.DamageOrder`, 24 checks pass) |
| FIX-22 follow-up: piece net rate 1 Hz | done |

## Build / test log
- 2026-12-11: editor build passes after every merge. Co-op 9/9, Save 12/12; no test that passed before fails now. Most remaining failures are missing content (difficulty profiles, survival tuning, environment settings, `DT_DamageTypes`).
- 2026-12-11 (follow-ups): build passes. Environment 8/8, Coop 9/9, Combat damage-order 24/24 checks (test marked failed only by missing difficulty profiles), Building 7/11 as before.
- 2026-12-11 (K34 pending deaths): build passes. Checkpoint 4/19 with 0 failed checks (content logs only), Session Lobby 3/3, Save 12/12, Coop 9/9, Session Handshake 6/2 as before.
- 2026-12-12 (FIX-10 relevance owner): build passes, 0 warnings. Coop 10/10 (new `Awaken.Coop.Relevance.Players`). Relevance 0/5, AI 0/14, Harvest 4/11, Audio 7/11 marked failed only by logged content errors (difficulty profiles, survival tuning, environment settings); no failed check in any of them.
- 2026-12-12 (B20 Step 22): build passes, no warnings. Session Lobby 8/8 (5 new `Wire.*`), Session Handshake 6/2 as before (Modes, Pipeline: missing-content logs), Coop 9/9.
- 2026-12-12 (merge of FIX-10, FIX-14, B20 Step 22 into `yasir`): build passes. Coop 10/10, Save 14/14, Session Lobby 8/8, Session Handshake 6/2, GameFlow 3/5, Relevance 0/5, AI 0/14, Checkpoint 4/19; no failed check anywhere (every failure is the missing-content logs).
| D9 arrow pooling | done: `UProjectilePoolSubsystem` |
| D3 cull distances | done in code: players 300 m, bags 80 m, item override minimum 50 m (data check); numbers still to confirm in play |
- 2026-12-12 (FIX-9, D9 pooling, D3): build passes. Coop 10/10; Combat 3/2, Character 4/4, Interaction 7/0, Cosmetic 2/0, Equipment 1/11, Inventory 3/33, Checkpoint 4/19, Audio 7/4, all as before; no failed check.
| FIX-14 reads over several frames | not built, decided 2026-12-12: the reads stay in one frame (about 0.23 ms; spreading them could save an item twice) |
| OPT-TIM-003 day-0 joiner | done |
| K16 armor sink | done (`UStatsArmorSink`) |
| K23 carried items | done, option B: saved, back as loose items at the carrier's place |
| K18 throw impact | done (Combat sink); K21 key mapping is editor work (editor note 16 D) |
| K25 / K49 station range | done |
| K62 dev tools | command core, forwarding check, `Awaken.Net.Emulate` done; debug views, scenarios and dev menu (B22 phases 4, 8) not built |
| SIM-TEST-003 | Difficulty, Stats, Camera, Dev Tools, Area Trigger now tested; Ability Action, VFX not yet |
- 2026-12-12 (remaining PROBLEMS_AND_ACTIONS items): build passes; no failed check in Dev, Difficulty, Stats, Camera, Combat, Carry, Crafting, Equipment, Interaction, Time, Save, GameFlow, Session Lobby, Coop (failures are content logs only).
- 2026-12-13 (B17 HUD warning state, Mohamed's delivery): 4 files integrated; rules moved to `UDA_HUDElement::warnsAtFraction` / `warnsAtTier`. Build passes, no warnings. UI 3/3 (new `Awaken.UI.HUDWarningState`), Settings 1/3 (PresetTable, RangeClamp: `DA_SettingsConfig` not set, as before). Report: `Reports/DocB17_HUDWarningState_Integration_Report.md`. Open: HUD element assets and the Blueprint `onWarningChanged`.
- 2026-12-17 (B17 New Game Setup, Mohamed's delivery): `UNewGameSetupWidget` added, `GameFlowSubsystem.h` gets the pending new-game settings. Build passes, no warnings. UI 3/3, Session Lobby 8/8, GameFlow 3/5 as before (content logs only). Report: `Reports/DocB17_NewGameSetup_Integration_Report.md`. Open: ST_UI keys, W_NewGameSetup Blueprint, lobby passes the pending settings to startServer.
- 2026-12-17 (R02 Crafting, Mohamed's change): extra staged items no longer block a craft (white state, `extraItems` and `Crafting.FailReason.ExtraIngredients` removed; the extra items stay staged). Build passes, no warnings. Crafting 14/14. Report: `Reports/DocR02_ExtraItemsNoLongerBlock_Integration_Report.md`. Open: R02 / R10 / B17 guides still describe the white state.
- 2026-12-18 (guides after the R02 white-state removal): R02, R10 and B17 guides updated to the two-state rule; R02's code listings match the source. Open: remove `Crafting.FailReason.ExtraIngredients` from the Tag Registry.
- 2026-12-20 (Mohamed's delivery of 2026-12-19, code and 40 guides): B17 v5 field tablet (`UI.Screen.Tablet` with Blueprints, Map and Settings pages; seven old screen tags removed), minimap (`UHUDMinimapController`, `UPlayerMapPositionComponent`, B21 `sampleGroundTypes`), hunger/thirst HUD poll, main menu screen bases (Join and Host, Server Lobby, Join Failed, rows), D-131 slot name at Start; B01 families and tiers (T-1 to T-3); B20 Step 20b Server Friends (`resetInviteLink`, `getInvitableFriends`, `inviteFriend`); R03 v1.4 thrown bomb and `Cosmetic.Event.Combat.Swing` (R07 plays it); B06 `Awaken.GameFlow.Unstick`. 46 files changed, 16 new, taken as delivered. 25 guides merged three-way; our fix-pass sections kept next to Mohamed's AMENDED notes. Build: a unity-build clash (C4459) fixed by renaming a constant in `PieceStorageMeasure.cpp`; then passes, no warnings. UI 6/6, Session Lobby 10/10; Building 7/23, Combat 3/6, GameFlow 3/5, Settings 1/3, all failures content logs only (no difficulty profiles, survival tuning, `DT_DamageTypes`, `DA_SettingsConfig`), no failed check. Report: `Reports/Mohamed_Delivery_2026-12-19_Integration_Report.md`. Open: `DA_UIScreenRegistry` rows (remove 7, add Tablet), `IA_OpenBlueprints`, `DT_ReasonText` row, `tabletCategoryTag` on blueprints, `DA_GroundTypeMap` rebake, the tablet and menu widgets, EOS `getOnlineFriends`.

# Implementation Status — Doc R06 Progression, frontend (editor) phase

Guide: `Progression_R06_StepByStepImplementationGuide_TheAwaken.md` · Report: `Reports/DocR06_Progression_Frontend_Report.md` · Done 2026-12-20 through the editor MCP. No file changed.

## Sections
| Step | State |
| --- | --- |
| 3.3 Story chain table | in place: `/Game/Progression/Data/DT_StoryChain` (named `DT_`, open item 2), rows Part1 to Part3 as the guide |
| 3.4 Starting unlocks and test tags | in place: `DA_StartingUnlocks` = Sawmill; story tags Part1 to Part3. The five real starting tags wait for B01 / R02 data |
| 11.1 GameState wiring | in place: `GS_AwakenGameState` Progression points at both assets; seeding is B06's `runNewWorldSetup` (the guide's temporary GameMode block is not needed) |
| 11.3 Automated tests | `Awaken.Progression` 6/6, headless and in the editor |
| Single-player play check | done: story order, TooEarly on day 0, Part3 plus Story.Complete on day 1, AlreadyUnlocked |
| Two-player check | 1, 2 and 4 pass (listen server and one client, `Awaken.Handshake.DevAdmitAll 1`); 3 and 5 by hand; 6 and 7 blocked (no difficulty profiles, no unlock-gated loadout entry) |

## Open
The five real starting unlocks; two-player checks 3 and 5 in two processes; Peaceful (difficulty profiles); an unlock-gated loadout entry for test 21; optional content tag `Progression.Discovery.NPC.TestSurvivor`.
- 2026-12-20 (B20 Step 20b EOS friends list): `UEosSessionTransport::getOnlineFriends` built (Steam persona state, name and game; EOS presence and display name; pure `pickFriendStatus` rule). Unity-build clashes fixed by renaming file-local helpers in JoinAndHost, ServerLobby, NewGameSetup widgets, Carry, Crafting, Interaction Core and Extension (no behaviour change). Build passes, no warnings. Session Lobby 10/10, UI 6/6, Interaction 9/9; Carry and Crafting content logs only. Live list not tested (needs two real accounts). Report: `Reports/DocB20_Step20b_EosFriendsList_Implementation_Report.md`.
- 2026-12-22 (B06 / R06 load fix): a World file with no `Progression` record is now seeded at the end of `runWorldRestoreSteps`. New test `Awaken.GameFlow.MissingProgressionRecord` fails before the fix, passes after. Compiled with Live Coding only. Progression 6/6, Save 14/14, GameFlow 4/6 (the usual two, content logs only). Report: `Reports/DocB06_R06_MissingProgressionRecord_Fix_Report.md`. Open: full build with the editor closed; a try with a real old save.
- 2026-12-22 (R06 documentation corrections): R06 guide brought in line with the source (`DT_StoryChain`, real Difficulty reads, B06 seeding calls, fifteen GameState components); docs hub Progression and Game Flow pages refreshed. Full build with the load fix passes, no warnings. New process: Progression 6/6, Save 14/14, GameFlow 3/6 (content logs only, no failed check). Report: `Reports/DocR06_Progression_Documentation_Corrections_Report.md`.
- 2026-12-22 (R06 open item 16): `ULocalUIManager::handleUnlockGranted` shows no notice for `Progression.Discovery.*` tags (Yasir's decision). B17 and R06 guides updated. Compiled with Live Coding.
- 2026-12-23 (Mohamed's delivery of 2026-12-23, code only): B14 fog layer over the weather type (`WeatherSimulationFog.cpp`, `fogChancesBySeason`, `getFogAmount`, saved and replicated; `Awaken.Weather.Fog`), drawn by B21; B05 dev commands `Awaken.Handshake.*`; B06 includes moved out of the non-Shipping block; R13 smoke test takes the real gates out. Merged three-way on base `d3309bc`, no conflict. Our correction: three expected-error counts 0 changed to -1. Build passes, no warnings. Weather 7/7, Environment and Cosmetic 10/10, Save 14/14, Session Handshake 6/8, GameFlow 3/6 (content logs only, same as before the merge). Report: `Reports/Mohamed_Delivery_2026-12-23_Integration_Report.md`. Open: Fog rows in `DT_SeasonWeather` (fog can come twice); B14, B21, B05 guides; fog not tried in a running game.
- 2026-12-23 (R06 documentation on the new docs site): R06 editor steps checked again in the editor, all in place, Progression 6/6. `empty_project/` replaced by Mohamed's new site; the Progression page and notes written again in its style. No game file changed. Text approved by the owner on 2026-12-23. Test 13 done (the three Blueprint nodes, host and guest): `/Game/Progression/Test/WBP_ProgressionTest` and `BP_ProgressionTest` added. Blueprint screenshot added on 2026-12-24. Report: `Reports/DocR06_Progression_NewSite_Documentation_Report.md`.
- 2026-12-24 (B18 Interaction Core, frontend phase): editor steps checked; two gaps fixed: `IA_Chat` mapped to Enter in `IMC_Gameplay`, and `DT_ReasonText` / `ST_Reasons` now cover all 11 `Interaction.FailReason.*` tags (seven texts PROPOSED). The 25 cases of Step 12 are automated with a host and two guests on `TestMap_Interaction`: `Awaken.Coop.Interaction.Focus`, `.Holds`, `.Locks`, 3/3. No gameplay code changed. Build passes. Interaction 9/9, UI 6/6, Localization 2/2, Coop Framework 1/1, data validation 5/5. Report: `Reports/DocB18_InteractionCore_Frontend_Report.md`. Open: B17 prompt and reason line on screen, cases 17 and 24 with the real bag screen and scene, real numbers in `DA_InteractionSettings`.
- 2026-12-24 (B18 documentation on the docs site): the Interaction Core page is written (overview, 9 architecture sections, 8 editor steps, 4 checks, notes) with ten editor screenshots. Text and images approved by the owner. `check_project` 0 errors. No game file changed. Report: `Reports/DocB18_InteractionCore_Documentation_Report.md`. Open: How to Extend (owner's text); the Save Point needs a Blueprint a player can aim at.
- 2026-12-25 (B15 Area Trigger Volume, frontend phase): the code matched the guide, Step 13 included. Added the test tag `Progression.Discovery.Location.TestCave` and `TestMap_AreaTrigger` (five volumes, and one that streams in). The testing checklist is automated: `Awaken.AreaTrigger.Validation`, `.CopyPaste`, `Awaken.Coop.AreaTrigger.Volumes`, `.LateGuest`, `.SaveLoad`, 5/5; map data validation 3/3. No gameplay code changed. Also fixed: `InteractionCoopTests.cpp` would have failed the next grouped (unity) build. DebugGame build passes; Coop Interaction 3/3, Coop Framework 1/1, Progression 6/6, GameFlow 3/6 (content logs only, same as before). Report: `Reports/DocB15_AreaTriggerVolume_Frontend_Report.md`. Open: Peaceful (no difficulty profiles), a save through a real Save Point, `MainMenu` opens with the game's GameMode, optional Step 12.
