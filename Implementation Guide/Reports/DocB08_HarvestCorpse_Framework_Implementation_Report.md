# Implementation Report — Doc B08 Harvest & Corpse Framework

**Guide:** `Implementation Guide/TheAwaken_DocB08_StepByStep_Implementation_Guide.md` (sections HV0–HV13)
**Date:** 2026-11-30 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The Harvest & Corpse framework is built as the guide describes:
- **Corpses:** `UHarvestSubsystem` listens for `Combat.Death` on the host. A victim with a `UHarvestSourceComponent` and a matching profile becomes an `AHarvestableCorpseActor` where it lies (host-simulated ragdoll, settle state, low-rate replication). Dead players are ignored. There is no corpse registry.
- **Profiles:** `UDA_HarvestProfile`, found by `Harvest.Archetype.*` tag (exact tag first, then each parent), through `UHarvestServices` (catalog + seams, every machine).
- **Harvest hold:** a B18 hold whose length depends on the tool read when it starts. A tool is a held item tagged `Item.Tool.Harvest`; bare hands get a slower hold and a reduced yield, rounded with halves up and never below 1. Switching the held item cancels the hold. The B18 exclusive lock means the first request wins (`InUse`). Yields go through `grantOrDrop`; a Bandit also yields their weapon. Then `Harvest.Completed` (client RPC) and `Cosmetic.Event.Interaction.Harvested`.
- **Carrying a corpse:** `UHarvestRequestComponent::serverRequestCarryCorpse` starts a Heavy B07 carry. The despawn timer (real seconds, per profile) pauses while the corpse is carried or being harvested.
- **Trees:** `AHarvestableTreeActor` (kind-3 id from type and grid position). Felling takes chop damage from an `Item.Tool.Fell` weapon through the patched R03 `routeHitToObject`. An `AFallingTreeActor` trunk falls, then breaks into `pieceCount` × height-scale `Log`s and raises `Cosmetic.Event.World.Break`. The stump can have its root removed with a hold (needs a tool).
- **Tree registry:** cut records saved through the R13 World participant `Harvest.Trees`. Regrowth is rolled once at the cut (10–12 days), with stages counted from the saved cut day at R12 day starts. A blocked spot postpones a stage; each stage advance notifies the rope line sink. The view replicates through B19's `UCutTreesCarrierComponent`.
- **Tools and tests:** dev commands, the `Awaken.Debug.Harvest` view, tier-1 and tier-2 tests.

| Result | State |
| --- | --- |
| Editor Development build | Clean on the first compile, **no code fixes needed**, 0 warnings |
| Whole-module unity stress build | **Not verified**: failed with C1060 (compiler out of heap space) while Rider was open; the same check passed for B10 with Rider closed |
| `Awaken.Harvest` automation | **12 / 12** (4 Math + 8 spec) |
| Groups re-run | Combat 4/4, Inventory 36/36, Carry 10/10, Interaction 9/9, Building 18/18, Processing 13/13, Transport 16/16, Equipment 12/12, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Time 3/3 |
| Data checks (standalone `-game -nullrhi`) | `Harvest framework started (3 profiles, 1 tree types)`; Harvest / Item / Build / Processing / Transport Validate all 0 errors |
| Content | 3 profiles, Pine tree type + 4 meshes + `BP_Tree_Pine`, items Hide / Cloth / Knife, StarterAxe tagged (section 5) |
| HV13.6 offline acceptance | Step 1 verified. Steps 2–13 open |
| HV13.7 two-player check | Not done |

---

## 2. Files created (B08 framework) — 3,586 lines

### Public — `Source/TheAwaken/Public/HarvestCorpseFramework/`

| File | What it is |
| --- | --- |
| `HarvestLog.h` | `LogAwakenHarvest`, `HARVEST_LOG` |
| `UHarvestSettings.h` | Project Settings → Game → Awaken Harvest (ranges, net rates, tree id grid 50 cm, fall limits, despawn retry) |
| `00Enums/E_HarvestCorpseFramework.h` | Corpse state, tool kind, tree state |
| `01Structs/S_HarvestCorpseFramework.h` (was empty) | Yield entry, messages, tree record, cut-tree view, World snapshot |
| `02Tags/T_HarvestCorpseFramework.h` (was empty) | `Harvest.*` messages, fail reasons, archetypes, `Interaction.RemoveRoot`, `Harvest.Tree.Changed` |
| `03Interfaces/BPI_HarvestHittable.h` | Incoming: a world object that takes a weapon hit (the tree) |
| `03Interfaces/BPI_TreeRegrowthSpotQuery.h` | Outgoing seam, owner B01 |
| `03Interfaces/BPI_TreeRegrowthLineSink.h` | Outgoing seam, owner B09 |
| `DA_HarvestProfile.h` (was empty), `DA_TreeType.h` | The two data assets |
| `HarvestServices.h` | Game-instance catalog of profiles and tree types, seam registration |
| `HarvestMath.h` | `FHarvestMath` (scaling, rounding, tool rule, regrowth stage, counted days) |
| `HarvestSourceComponent.h` | On an enemy: archetype tag, carried weapon, remove-victim flag |
| `HarvestableCorpseActor.h` (was empty) | The corpse (interactable + hold + carryable) |
| `HarvestSubsystem.h` | Death → corpse, hold forwarding, tree registry, R13 participant |
| `HarvestRequestComponent.h` | Character: carry request, `Harvest.Completed` client RPC |
| `HarvestableTreeActor.h`, `FallingTreeActor.h` | Trees |

### Private — `Source/TheAwaken/Private/HarvestCorpseFramework/`

`HarvestLog.cpp`, `UHarvestSettings.cpp`, `02Tags/T_HarvestCorpseFramework.cpp` (was empty), `DA_HarvestProfile.cpp`, `DA_TreeType.cpp`, `HarvestServices.cpp`, `HarvestMath.cpp`, `HarvestSourceComponent.cpp`, `HarvestableCorpseActor.cpp` (was empty; core), `HarvestableCorpseHarvest.cpp` (HV7.1), `HarvestableCorpseCarry.cpp` (HV8.2), `HarvestSubsystem.cpp`, `HarvestSubsystemTrees.cpp` (HV10.2), `HarvestRequestComponent.cpp`, `HarvestableTreeActor.cpp`, `FallingTreeActor.cpp`, `Stubs/HarvestStubs.h/.cpp` (spot query and line sink stubs), `DevTools/HarvestDevCommands.cpp`, `Tests/HarvestMathTests.cpp`, `Tests/HarvestSpec.cpp`.

---

## 3. Files changed outside Harvest

| File | Owner | Change |
| --- | --- | --- |
| `Public/GameFrameworkClassTable/CutTreesCarrierComponent.h` / `.cpp` | B19 (Mohamed) | Filled: one replicated `TArray<FS_CutTreeView>` with RepNotify feeding `applyCutTreeViews` (HV10.4) |
| `Public/GameFrameworkClassTable/AwakenCharacter.h` / `.cpp` | B19 | `harvestRequests` (`UHarvestRequestComponent`) (HV11.3) |
| `Private/CombatFramework/CombatComponent.cpp` | R03 (Mohamed) | `routeHitToObject`: the `IBPI_HarvestHittable` branch first, then B01's building-piece branch (kept) (HV11.1) |
| `Private/CombatFramework/CombatComponentWeapons.cpp` | R03 | `sweepMelee` object hit also sets `hitDirection` (the felled tree falls away from the swing) |
| `Public/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h` / `.cpp` | R01 | `T_Item_Tool_Harvest`, `T_Item_Tool_Fell` (HV1.6) |
| `Config/DefaultGame.ini` | shared | `+PrimaryAssetTypesToScan` `HarvestProfile` → `/Game/Awaken/Harvest/Profiles`, `TreeType` → `/Game/Awaken/Harvest/Trees` |

Patches to Mohamed's frameworks are applied directly (no approval needed). They are checked by the build and by the Combat group.

---

## 4. Deviations from the guide

1. **No code fixes were needed.** The guide's code compiled clean as written. The TEMPORARY blocks were never written (corpse interaction / carry bodies, the Section 9 registry bodies), because all sections went in before the first compile.
2. **B01 and B09 exist now** (the guide assumed empty files), but the regrowth seams still use the guide's **stubs**: a world-overlap spot query, and a line sink that only counts calls. The spec's tests assert on the stubs. Registering the real B09 bridge (`UTransportSubsystem::destroyLinesTouchingBox`) and a B01 records-based spot query is the follow-up listed in section 8.
3. **Bag slots:** new slots `M_Hide`, `M_Cloth` (Materials) and `W_Knife` (Weapons), each sized like the source item's slot (R01 forbids undeclared sharing). The positions are placeholders.
4. **Knife** is a copy of `Spear` (attack 5, `Item.Tool.Harvest`); **Hide** and **Cloth** are copies of `Stick`.
5. **Tree meshes** are Geometry Script cylinders (radius 20 cm; 600 / 40 / 200 / 400 cm), made headlessly; their collision is the asset default (not checked against a live swing).
6. The **test map** additions (BP_TestDeer, BP_TestBandit, three pines in `TestMap_Inventory`) and the DT_ReasonText / String Table / DT_CosmeticEvents rows (HV11.5) were **not** made.
7. Content was made headlessly (`-run=pythonscript`); the standalone checks ran with `-nullrhi` (memory).

---

## 5. Content

| Asset | Path | Values |
| --- | --- | --- |
| `DA_HarvestProfile_Deer` | `/Game/Awaken/Harvest/Profiles` | `Harvest.Archetype.Animal.Deer`: RawMeat 2, Hide 1; despawn 600 s; carry cost 2 |
| `DA_HarvestProfile_Bandit` | same | `Harvest.Archetype.Human.Bandit`: Cloth 1 + carried weapon; 600 s |
| `DA_HarvestProfile_Monster` | same | `Harvest.Archetype.Monster`: RawMeat 1, Hide 2; 1800 s |
| `DA_TreeType_Pine` | `/Game/Awaken/Harvest/Trees` | chopHealth 100, Log × 4, regrow 10–12 days, 2 growth stages |
| `SM_Tree_Pine_Standing/Stump/Stage1/Stage2` | same | Geometry Script cylinders |
| `BP_Tree_Pine` | same | child of `AHarvestableTreeActor`, `treeType = DA_TreeType_Pine` |
| `DA_Item_Hide`, `DA_Item_Cloth`, `DA_Item_Knife` | `/Game/Awaken/Items` | new |
| `DA_Item_StarterAxe` | same | `itemTags` += `Item.Tool.Harvest`, `Item.Tool.Fell` |
| `DA_Page_Materials`, `DA_Page_Weapons` | `/Game/Awaken/Inventory` | +2 slots, +1 slot |

All numbers are the guide's PROPOSED values.

---

## 6. Tests and acceptance

### Automation (each group in its own editor process, logged foreign errors suppressed)

| Group | Result |
| --- | --- |
| Awaken.Harvest | **12 / 12** |
| Awaken.Combat | 4 / 4 (R03 patch) |
| Awaken.Inventory | 36 / 36 (new items and slots) |
| Awaken.Carry | 10 / 10 |
| Awaken.Interaction | 9 / 9 |
| Awaken.Building | 18 / 18 |
| Awaken.Processing | 13 / 13 |
| Awaken.Transport | 16 / 16 |
| Awaken.Equipment | 12 / 12 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Checkpoint | 16 / 16 |
| Awaken.GameFlow | 5 / 5 |
| Awaken.Save | 8 / 8 |
| Awaken.Time | 3 / 3 |

### HV13.6 offline acceptance

| Step | State |
| --- | --- |
| 1 `Awaken.Harvest.Validate` | **Done:** 0 error(s) |
| 2–13 (kill and harvest a deer with tool / bare hands, switch item cancels, carry and drop, bandit weapon, full bag drops, despawn, fell a pine, regrowth stages and postponing, save / reload, root removal) | **Open.** They need the test enemies and pines in the map, and a player in a live session |

### HV13.7 two-player check
Not done.

---

## 7. Build log

- Editor Development (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`): **Result: Succeeded**, 0 warnings; all 22 Harvest .cpp files are in the unity files.
- Whole-module unity stress build: **failed on memory, not code**. `fatal error C1060: compiler is out of heap space` while compiling the single whole-module file, with Rider open (about 5 GB of commit memory free). Rerun with Rider closed to verify.

---

## 8. Open / handoffs

- **Follow-up (B01 / B09, Yasir's own frameworks):** register the real seams. B09: a small `IBPI_TreeRegrowthLineSink` calling `UTransportSubsystem::destroyLinesTouchingBox`. B01: `IBPI_TreeRegrowthSpotQuery` from piece, site and container records. Keep the stubs for the spec.
- **Designer questions:** guide Appendix C.
- **B12 / R16 / R14:** `UHarvestSourceComponent` on harvestable NPCs.
- **B17 / R04:** the carry-body input → `requestCarryCorpse`; the `Harvest.Completed` popup; the reason lines.
- **R07:** harvest and root-removal montages.
- **R09 / R15:** presentation on `Harvest.CorpseSpawned`, `Harvest.Tree.Changed`, both cosmetic events.
- **R10:** String Table keys and the three reason rows (HV11.5).
- **R13 / B06:** `Harvest.Trees` in the World participant list.
- **Content:** test enemies and pines in the map, a real knife / tree art.
- **Acceptance:** HV13.6 steps 2–13 and HV13.7.

## 9. Imported FAB assets

None.
