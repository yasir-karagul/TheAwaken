# TheAwaken — Doc B01 Step-by-Step Implementation Guide
## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UBuildingSubsystem` collapse (`tickIntegrity`, `takeDownRecord`, `finishTakedown`, `drainTakedowns`) | Records of a fallen batch are removed at once; the views (actor removal, contents, damage, messages, logs) are taken down `takedownsPerFrame` (16) per frame. `flushIntegrity` no longer drains views; `clearAll` drains everything. | D7, FIX-12 |
| Build requests during a collapse | `requestPlacePiece`, demolish and `requestPlaceBlueprint` are refused with `InUse` while `isCollapseInProgress()`. | D7 rule 8 |
| Debris | `ABuildingDebrisActor` no longer replicates. Each machine spawns its own from `Cosmetic.Event.Building.PieceCollapsed` (`onCosmeticReceived`), skipped past `debrisMaxDistanceCm` (10000) and on a dedicated server. Debris does not affect navigation. | D7 rules 3, 6 |
| `UDA_BuildingPieceDefinition` | New fields: `collapseOutcome` (`Break` / `Recover`), `collapseRecoverPercent`, `affectsNavigation` (default true), `lightCastsShadows` (default false). A `Recover` piece drops its materials (never more than the demolish refund) as loose items. | D7, FIX-23 |
| `E_CollapseOutcome` | New enum in `E_BuildingFramework.h`. | D7 |
| Integrity score (`BuildingPieceActor`, `UBuildingSubsystem`, `BPC_BuildComponent`) | `currentIntegrityScore` is no longer replicated; only `integrityState` is. A client asks the host (`serverRequestIntegrityScores`, at most 64 ids, rate-limited and range-checked) and caches the answer for 2 s; until then it estimates from the state. | D8, FIX-13 |
| `FBuildingSupportGraph::predictFallingIfRemoved` | Copies only the connected part of the graph, unless a recompute is running. | OPT-BLD-002 |
| `movePiece` | Rebuilds the view with `spawnViewFor` instead of `SetActorTransform`. | OPT-BLD-005 |
| `UBuildingSettings` | New: `pieceCullDistanceCm` (20000), `takedownsPerFrame` (16), `debrisMaxDistanceCm` (10000). | D3, D7 |
| Wake and sleep (`BlueprintSiteActor`, `BuildingLineActor`, `BuildingPieceActor`) | Writes to replicated values go through `AwakenNet::wakeForWrite`; sites and lines go dormant after BeginPlay; pieces set their cull distance. | FIX-5, D3 |
| `BuildingLightPieceActor::applyLightLook`, `BuildingPieceActor::BeginPlay` | Shadows come from `lightCastsShadows`; the mesh nav effect comes from `affectsNavigation`. | FIX-23 |
| `hasPlayerBasePieceWithin` | New query used by the AI base-target check. | FIX-8 |
| `UBuildingSettings::pieceNetUpdateFrequency` (new, 1 Hz), `BuildingPieceActor::BeginPlay`, `wakeForChange` | A placed piece is checked for changes once a second instead of 100 times. `wakeForChange` calls `ForceNetUpdate`, so a change is still sent at once. FIX-22 measured about half the host cost of far pieces, with the same bytes. | FIX-22 follow-up |

---

## Building Framework (freeform pieces, the support graph, collapse, demolition and refunds, prebuilt blueprints, lights, ropes, ladders, saving)

Prepared for Yasir · Target: Unreal Engine 5.8 · C++ core with a thin layer of Blueprints
Companion to: *TheAwaken_DocB01_BuildingFramework_ImplementationSpec* (the spec wins on any conflict). It uses the same format, task-id style and rules as the R01, R05, B07 and R02 guides, but unlike those it is written against the **real project as it is today** (module `TheAwaken`, macro `THEAWAKEN_API`, the existing empty Building files, and the real classes of the frameworks already built). Section 0.4 lists every outside name it calls.


> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** Optimization decisions D3, D7, D8 (cards FIX-4, FIX-5, FIX-8, FIX-12, FIX-13, FIX-22, FIX-23) and finding SIM-BUILD-001 changed this framework. What changed in this guide, and nothing else:
> 1. **A collapse is taken down over frames (D7, FIX-12, OPT-BLD-001).** The **records** of a whole collapse go at once (so the support graph is never half collapsed). The **views** (actors, contents, debris damage, recovered materials, the message, the cosmetic event) are queued and drained `UBuildingSettings::takedownsPerFrame` at a time (16: 200 pieces take 13 frames). While views are still going, build requests are refused with `Building.FailReason.InUse` (`isCollapseInProgress`, D7 rule 8). BU6.3 is the code's file.
> 2. **Debris is local on every machine (D7 rule 3).** `ABuildingDebrisActor` does **not** replicate: `bReplicates = false`. Each machine spawns its own debris from the collapse cosmetic event (piece id, impulse, yaw). A machine spawns none for a piece farther than `debrisMaxDistanceCm` (10000) from its local player (rule 6). BU6.2 is the code's pair of files.
> 3. **Collapse recovery.** New `E_CollapseOutcome` (`Break`, `Recover`) with `collapseOutcome` and `collapseRecoverPercent` on `UDA_BuildingPieceDefinition`. A `Recover` piece gives its materials back as loose items when it **collapses**, never more than a demolish refund (`recoverMaterials`). A piece destroyed by damage is always `Break`.
> 4. **The integrity score stays on the host (D8, FIX-13, OPT-BLD-003).** `currentIntegrityScore` is **not replicated**. Guests get `integrityState` only. The build preview asks the host with `serverRequestIntegrityScores` (owner only, range-checked, at most 64 ids, at most 20 a second, unreliable); the host answers `clientIntegrityScores`; the client keeps the answer in `receiveClientScores` and drops it with `forgetClientScore` when the piece changes state. A cascade after a removal only recomputes the connected group (`BuildingSupportGraph`).
> 5. **Placed pieces sleep (D3, FIX-4, FIX-5, FIX-22 follow-up).** A piece and its lines have a net cull distance (`pieceCullDistanceCm`, 20000), run at a low net rate (`pieceNetUpdateFrequency`, 1 Hz) and go network dormant 2 s after a change. `wakeForChange` flushes dormancy and forces an update. A blueprint site wakes before a deposit (`AwakenNet::wakeForWrite`). Only a change of **state** wakes a piece; a score change alone does not.
> 6. **Navigation and shadows (FIX-23).** `affectsNavigation` (default true) on the definition: decor, lights and small props set it false. `lightCastsShadows` (default false) on light pieces. Debris never affects navigation.
> 7. **A moved piece is respawned (SIM-BUILD-001, OPT-BLD-005).** A dormant piece does not replicate its transform, so `movePiece` now ends with `spawnViewFor(*record)` instead of moving the actor.
> 8. **`hasPlayerBasePieceWithin`** (FIX-8): the host query that AI uses instead of a physics overlap. It reads the records and the spatial index.
> 9. **Not changed:** placement, cost, the support graph's rules, tiers (the Dec 17 amendment above), prebuilt blueprints, lights and fuel, ropes, ladders, saving.
> 10. Appendix E (new, at the end) lists every changed member with its code. Not yet written into this guide: the preload entry (OPT-BLD-004) and `BuildingLineActor` dormancy details. Read those files.

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5, Steps 10.10 to 10.19).** What changed in this guide, and nothing else:
> 1. **Tiers (decision D-104, option A).** A tier is its own definition with its own `requiredBlueprintTag`. Both `UDA_BuildingPieceDefinition` and `UDA_BlueprintDefinition` get `familyId` and `tierNumber`. A higher tier is a **fresh build**, not an upgrade of a placed piece: no upgrade function exists and none is to be added.
> 2. **Locked tiers are never shown.** The catalog lists every tier of a family; `UBPC_BuildComponent::getUnlockedTiers` filters by unlock. Nothing may return a locked tier to the UI, not even as a greyed tile.
> 3. **Tablet data.** Both definitions get `thumbnail`, `technicalDrawing` and `tabletCategoryTag` (BU3.2, BU3.3). The in-game preview keeps using `previewMesh` / `mesh`.
> 4. **New queries** `getBuildableFamilies` and `getUnlockedTiers` (Step 12), and `UBuildingCatalogSubsystem::getFamilyTiers` (BU3.4), plus family data checks (BU3.5).
> 5. **Not changed:** unlocking stays per definition (one tag each); placement, cost, blueprint sites, save records and refunds are untouched. The old build menu and the known-blueprints page are replaced by the tablet (Doc B17), which only reads the queries above.
>
> Marked **PROPOSED (T-1 to T-5)** where the guide chose; the list is in Appendix C, points 15 to 18.
---

## How to use this guide

1. Work top to bottom. Each section ends with **Verify** and **Handoff**. Do not start a section until the previous one compiles and its checks pass.
2. Task ids read `BU5.3` = Building Section 5, task 3. `BU` keeps them apart from `S` (R01), `E` (R05), `C` (B07) and `CR` (R02). Each task cites the B01 clause (or related doc) it implements.
3. **Honesty note:** the code was written against UE 5.8 and against the class and function names that exist in the project on 2026-11-27, but **was not compiled**. Expect a few small API or include fixes. After each section, paste the first compiler error (if any) and fix it before moving on; do not "fix forward" across sections.
4. Everything marked **PROPOSED** (in the spec or in 0.2) is built as written but kept easy to change: every number and every content choice lives in data (Doc00 §2.7).
5. A later section sometimes adds members to a class an earlier section created. Those places say **Header additions** and show only the new lines; the earlier code stays as it is.
6. Build commands: the project builds clean only with `-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity` while Rider is open (see the Integration notes in `IMPLEMENTATION_STATUS.md`). Every dev-command and debug-view file wraps its anonymous namespace in a file-named namespace (unity-build rule of the 2026-11-14 maintenance).

**What this framework is, in seven sentences.** A player places building pieces freely, with a preview that turns red where a piece cannot go; there is no snapping. Every placed piece is a record in a registry on the GameState and, while its area is loaded, a replicated actor. Pieces that rest on terrain are *Anchors* (score 100); every other piece gets its score from the strongest path of touching pieces down to an Anchor, losing a little per hop by material, and falls when its score reaches its own threshold. Removing, demolishing or destroying a piece recomputes only the region it affected, and pieces left without enough support collapse into cosmetic debris that hurts people underneath. Demolishing by hand refunds everything for a hand-built piece and half for a blueprint piece, and is refused while the piece (or anything it holds up) is in use or holds items. A prebuilt blueprint is a site the player feeds with materials step by step, each item landing in a fixed position, and becomes real pieces when complete. Lights burn fuel against the game clock, ropes are placed between two points, ladders are pieces you climb, and the whole registry is saved through Doc R13.

---

## 0.1 Code style reminder (Doc02 §20, designer-confirmed)

| Rule | Right | Wrong |
| --- | --- | --- |
| Variables, params, members, functions | `integrityScore`, `requestPlacePiece()` | `IntegrityScore`, `RequestPlacePiece()` |
| Booleans: no `b` prefix | `isLit`, `requiresFuel`, `isAnchorCapable` | `bIsLit`, `bRequiresFuel` |
| Enum / struct / interface / delegate / tag | `E_BuildPieceCategory`, `FS_PieceSaveRecord`, `UBPI_Buildable` + `IBPI_Buildable`, `FD_BuildModeChanged`, `T_Building_Piece_Placed` | anything else |
| Components and data assets (Doc02 §2) | `UBPC_BuildComponent`, `UDA_BuildingPieceDefinition` | `UBuildComponent` |
| Keyword spacing and braces | `if(x){` … `}else{` … closing `}` alone on its line, braces always | `if (x) {`, `} else {`, `if(x) return;` |
| Indent | 4 spaces | tabs |

Names Unreal forces on us that are new in this guide (Doc02 §20.5): `PreSave`, `GetOwnedGameplayTags`, `OnRep_currentDurability` / `OnRep_integrityState` / `OnRep_objectState` / `OnRep_isLit` / `OnRep_stepIndex` / `OnRep_filledSlotKeys` (the replication-notify rule). Everything else PascalCase in the code is already on the R01 list (`BeginPlay`, `EndPlay`, `Tick`, `Initialize`, `GetLifetimeReplicatedProps`, `_Implementation`, `IsDataValid`, `GetPrimaryAssetId`, the macros).

> The spec writes names the old way (`RequestPlacePiece`, `S_PieceSaveRecord`, `IBuildable`, `bIsLit`, `DA_BuildingPieceDefinition`). In code they become `requestPlacePiece`, `FS_PieceSaveRecord`, `IBPI_Buildable`, `isLit`, `UDA_BuildingPieceDefinition`. Same thing, Doc02 §20 spelling.

---

## 0.2 Decisions this guide makes where the spec is silent

B01 is a long spec and most rules are written, but many mechanisms are PROPOSED or unnamed. These are the choices made so you can build without waiting. Each is small and easy to reverse. **Confirm or override any of them** (they are repeated in Appendix C as questions); none blocks Section 0.

| # | Open point | Choice in this guide | Why |
| --- | --- | --- | --- |
| BD1 | Where the registry lives. B01 §2 says `UBuildingSubsystem` (a world subsystem); 3.14 and Doc02 19.1 say the records are carried on the GameState | The **records** live in `UBuildingRegistryCarrierComponent` (the empty B19 file already on `AAwakenGameState`). `UBuildingSubsystem` is the logic: it owns the support graph cache, the spatial index and the loaded actors, and reads/writes the carrier. In a world with no carrier (automation worlds) the subsystem makes a private one | Doc02 19.1: "the subsystem is the API and the logic, the carrier is the state" |
| BD2 | What a definition id is | An `FName pieceId` / `blueprintId` field on each asset; the `PrimaryAssetId` is `BuildingPiece:<pieceId>` / `BuildingBlueprint:<blueprintId>`. Records store the FName | The R01/R02 rule: renaming the asset never changes the id (Doc02 19.3, 19.8 rule 5) |
| BD3 | The support graph is "rebuilt from physical contact" (3.14) but the meshes of unloaded pieces are not loaded | Every definition stores its **local support box** (`supportBounds`, filled from the mesh when the asset is saved). Contact, overlap and support are worked out from records + boxes, never from loaded actors | 3.14: "the support check runs over the records, not over actors" |
| BD4 | Piece rotation | **Yaw only** for every piece and every blueprint slot (turning left/right). A sloped roof or ramp is modelled sloped in its mesh. The data check refuses a slot with pitch or roll | 3.15 already says this for ladders. It makes every support box an upright box, so contact is a cheap 2D rectangle test plus a height test |
| BD5 | Which neighbour supports which ("a lower or better-anchored neighbour", 3.2) | A touching piece supports another when its **bottom is not above the other's bottom** (within `supportVerticalTolerance`), or when the supported piece is marked `canHangBelow` (lanterns, the climbing rope) and the supporter is above it. Two touching pieces at the same level support each other | Walls side by side brace each other; a roof rests on walls; nothing is held up by a piece standing on it |
| BD6 | Which falloff applies on a hop | The falloff of the piece **receiving** the support: score(child) = score(supporter) − child.integrityFalloffPerHop. Anchors are 100 | 3.12: "wood loses strength faster along the chain"; the wood piece pays for being wood |
| BD7 | A manual piece whose score would already be at or below its CollapseThreshold | Refused with `Building.FailReason.NoValidSupport` (nothing spent), and the preview is red | It would fall the moment it was placed, after the player paid for it. Same principle as the blueprint-site test of 3.9 |
| BD8 | Anchor status | Worked out once at placement (ground contact with static level geometry, `AttachmentMethod = Ground`, `isAnchorCapable`) and **stored in the record** (`isAnchor`) | Terrain never moves, and the terrain under an unloaded piece is not loaded either |
| BD9 | What a refund is computed from | The record keeps `spentMaterials`: what was really paid (manual) or deposited (blueprint slot). A manual piece refunds every line in full. A blueprint piece refunds through its structure's ledger (BD37) | 3.6 (designer-confirmed half / everything, rounded down per material line, S4-F20) |
| BD10 | What a blueprint slot becomes | Each slot names the **piece definition** it becomes and the quantity of the accepted item. On completion every slot spawns one real piece (`builtFromBlueprint = true`) | 3.8 "each item is placed in its correct position", 4.4 "becomes real building pieces" |
| BD11 | One press of E on a site | Deposits **everything that fits now**, hands first then bag, step after step, until nothing more fits (setting `depositAllPerPress`; off = one slot per press) | 3.8: "bring the materials and press E" |
| BD12 | "In use" and "holds anything" (3.6) for systems not built yet (B10 jobs, R12 sleeping, R07 climbing, B09 riders) | A small **use registry on the piece actor**: `registerUse(tag, user)` / `unregisterUse` and `setHolding(tag, isHolding)`. Building already checks the systems that exist: B18 locks, R02 station sessions, R01 container contents and open container screens | One call per future framework; no seam or stub |
| BD13 | How a station or a Save Point becomes a piece | `pieceActorClass` (a Blueprint subclass of `ABuildingPieceActor` carrying e.g. `UCraftingStationComponent` or `UContainerComponent`) and an optional `companionActorClass` (spawned and attached, used for R13's `ASavePoint`). Building sets the piece id into the station, container and Save Point before they begin play | Spec §14: a new piece is a new asset, not C++. R13's `ASavePoint` already says "Building creates this actor" |
| BD14 | Who tells Building about the unlocked set | The existing seam `IBPI_ProgressionQuery` in R01's seam registry (R02 registers the real R06 bridge). An empty tag = no blueprint needed | One unlock answer for crafting and building; tests swap `UStubProgressionQuery`, and `Awaken.Craft.StubUnlock` works for both |
| BD15 | Keep-out zones (3.1 A110, 10.1 A107/A111) | A Building-owned interface `IBPI_BuildKeepOut` (`isBoxKeptOut(center, extent, yaw)`); pieces implement it from a definition field (`keepOutExtent`, used by the Save Point piece). B02 (checkpoints, death bag) and R14 (guard points) implement it later. Refusal tag `Building.FailReason.KeepOut` (new, PROPOSED) | B02's actors are empty files today; one interface lets each owner say where its footprint is |
| BD16 | Repair (§4.1 "consumes materials to restore durability toward max") | One repair restores to full and costs `ceil(line × missingFraction × repairCostFraction)` of the manual cost, at least 1 per line (setting `repairCostFraction = 0.5`), paid like a placement: hands first, then the bag | A number nobody fixed; it is data |
| BD17 | Light fuel units | Fuel is **game seconds of burning**. `fuelBurnDuration` is a full load; one fuel item adds `fuelSecondsPerItem`. The record stores `currentFuelRemaining` valid at `savedGameTime`; while lit, remaining = that − (now − savedGameTime). Extinguish is scheduled with R12's `UTimeSubsystem::scheduleAt` | 3.7 / Doc02 19.4: absolute time, no tick |
| BD18 | Lights and interaction | Light pieces use `ABuildingLightPieceActor` (B18 `IBPI_Interactable` + B11 `IBPI_InteractableToggle`). Press = toggle; refuel is its own request (`serverRefuelLight`) | B11's toggle pattern; a wall must not become focusable |
| BD19 | Collapse debris "simulated on each machine, not replicated body by body" (B01-05) | **Amended Dec 18 (D7 rule 3):** the piece actor is destroyed (so B18's lock, R02's station and R01's container screens clean up in their own `EndPlay`) and the record is removed at once. The debris is **not** an actor the host replicates: every machine spawns its own `ABuildingDebrisActor` from the collapse cosmetic event, and none for a piece far from its local player | No debris traffic at all; every user of the piece is released by the engine's normal teardown |
| BD20 | Debris damage (3.12, amount and area are data) | On the server, at the start of a collapse: every pawn overlapping the piece's box extended down by `debrisDamageDepth` takes `debrisDamage` (definition, else setting) through `UCombatLibrary::applyDamage` with `DamageType.Debris` | R03 owns the damage order |
| BD21 | The two-point line actor (3.13). B09's `TransportLinkActor.h` is empty | `ABuildingLineActor`: a replicated actor with two points and a stretched mesh. B09 later subclasses it and points the definition's `lineActorClass` at its class, for travel | Building owns placing, checking, building and saving a line; B09 owns what it does |
| BD22 | "The first point is held on the server" (3.13) | `serverFixLineStart(definitionId, point)` stores it per player (never saved); the full request must name a first point within `lineStartTolerance` of it. Each end must touch a placed piece (3.13: "builds a supported log on both sides"); a rope end on bare ground is refused | 3.13 S4-F33 |
| BD23 | A prebuilt line (slider) | A blueprint with `isLine = true`: its slots are marked `atSecondEnd`; the site is placed with both transforms; on completion a line record links the slot pieces named by `lineEndSlotA/B` | 3.13: "a blueprint with two parts" |
| BD24 | Cosmetic events `PieceCollapsed`, `BlueprintStep` (A89) are not declared by B21 | Two lines added to B21's tag files (owner B21; PiecePlaced already exists). Raised through `UCosmeticEventSubsystem` | Same as R02/B07: no `IBPI_CosmeticEventSink` exists |
| BD25 | Where world areas stream (Doc02 18.1) — no streaming manager exists yet | The subsystem has `spawnViewFor(record)` / `removeView(pieceId)`; for now **every record gets a view** at restore and at placement (`isAreaLoaded()` returns true, TEMPORARY). The rest of the code already reads records, not actors | Building is ready for World Partition without inventing a streaming system |
| BD26 | Placement requests and the placement range | Server RPCs on `UBPC_BuildComponent` (the owning client owns its pawn), gated by R01's `UInventoryRequestComponent::gate` (rate + Downed/Restrained), then range from the host eye (`placeRange`), line of sight, Bagless | Doc02 19.6; the same gate as every other request |
| BD27 | `Building.Piece.Placed` on clients ("raised locally from replicated state") | Raised in the piece actor's `BeginPlay` on a client only if the piece was placed less than `placedMessageFreshSeconds` ago (server time). A late joiner does not get a dust puff for every wall | Doc02 19.2 |
| BD28 | Doors, windows, fences, furniture (S4-F21) | Pieces with one replicated `objectState` (int32). B11 Blueprints call `setObjectState`; Building saves it | Building owns the record, B11 owns the behaviour |
| BD29 | The deposit interaction tag (hands may be full, Doc B18 10) | New tag `Interaction.Deposit` (TEMPORARY here, owner B11) added to `DA_InteractionSettings.allowedWhileCarrying` | B18's hand check is a list of tags |
| BD30 | Blueprint "materials obtainable" data check (B22 3.7) — B08/B10 have no yield tables yet | Obtainable = a crafting output (R02 catalog) **or** listed in the setting `naturalMaterialItemIds` (Log, Stone, Stick, Rock …) | The check runs today and tightens when B08/B10 publish yields |
| BD31 | "No overlap with level geometry" (10.1 step 3) on uneven ground | A **Ground** piece (a foundation) may sink into static terrain and rock; a FreeformSurface piece may not. Both are refused when they overlap another piece, a site, a pawn or a movable object | Otherwise no foundation could ever be placed on a slope |
| BD32 | Debris damage when a piece is destroyed by damage (not by losing support) | Only a **collapse** hurts people underneath; a piece broken by damage falls as debris without a second hit | 3.12 speaks of "a collapsing piece"; the attacker already did the damage |
| BD33 | A newly placed light | Placed **unlit with no fuel** (an Infinite light: unlit). The player refuels and lights it | Nothing is given for free; a refuel is one press |
| BD34 | A blueprint slot that needs several units (e.g. 3 sticks) | Filled **all at once** or not at all; partial slots do not exist | Keeps a slot's state to filled / empty, which is what the site replicates |
| BD35 | 3.2 makes only Ground pieces Anchors, but 3.12 (designer) says "a piece resting on terrain or rock is fully supported and never falls for lack of support" | Every piece that rests on real ground is a **source** of the graph (score 100). The record still tells a true Anchor (Ground + `isAnchorCapable`) apart from a piece that merely rests on the ground (`restsOnGround`). A ladder on the ground scores 100 but, giving no support, holds nothing up | Otherwise a wall, a ladder or a chair standing on bare terrain would score 0 and BD7 would refuse it |
| BD36 | What "terrain or rock" is (3.2) | A landscape, or an actor or component tagged `BuildingGround` (setting `groundTag`). Props, trees, foliage, Save Points, pieces, sites, water and pawns are never ground | `isAnchor` is stored for ever (BD8): standing on a tree that is later cut would leave a floating Anchor |
| BD37 | "A prebuilt structure refunds half, rounded down per material line" (3.6, S4-F20) with one-item slots | The half is counted over the **whole structure**: each blueprint piece remembers its site (`structureId`); the carrier keeps a per-structure ledger of what its demolished pieces cost and what was refunded; each demolition returns `floor(half of the demolished total) − already refunded`, per line | Per piece, a one-log beam would refund 0 and a house would give almost nothing back, against the designer's "half" |
| BD38 | Blueprint-slot pieces (a log beam) must not appear as manual pieces | A definition flag `manuallyBuildable` (default on). Off: never listed, never placed by hand | Relying on an unlock nobody has breaks the day a bulk unlock (Peaceful, Doc B13) grants everything |
| BD39 | 3.6 S4-F03: refused "if the piece supports, directly or through other pieces, a piece that is in use or holds anything" | Only pieces that **would really fall** count (`predictFallingIfRemoved`, cascade included). A piece braced from elsewhere is not "supported through" this one | The rule exists so a demolished pillar cannot spill the rooms above; a room that stays up spills nothing |

---

## 0.3 Section map and dependency order

```
BU0 scaffolding ─ BU1 types/tags/interfaces ─ BU2 the support graph and contact geometry (pure, unit-tested)
BU3 piece and blueprint data, catalog, data checks
BU4 registry carrier, building subsystem core, the piece actor
BU5 placement: validation, cost, request ─ BU6 integrity: attach, detach, collapse, damage
BU7 demolition, refunds, repair ─ BU8 prebuilt blueprints ─ BU9 two-point lines
BU10 lights and fuel ─ BU11 ladders and climbing ropes
BU12 build component, preview, input, requests ─ BU13 save and restore
BU14 dev tools, debug view, tests, test map, acceptance
```

Each section depends only on earlier ones. BU2 has no Unreal world in it at all, so you can write and test it in isolation.

## 0.4 What this guide uses from the project (check once)

These names were read from the code on 2026-11-27. If one differs in your tree, fix the guide's call, not their code.

| Piece | Used for |
| --- | --- |
| **R01** `UInventoryServices` (`get`, `getSeam`, `isIncapacitated`, `spawnLooseItem`, `getGameTime`), `UBFL_Inventory` (`isServerWorld`, `grantOrDrop`, `grantEntryOrDrop`, `getDropLocation`), `UPlayerInventoryComponent` (`findFor`, `hasBag`, `getPersonalInventory`, `getAvailableQuantity`, `getCharacterId`), `UInventoryData` (`getAvailableQuantity`, `removeStack`, `isEmpty`, `getEntries`), `UInventoryRequestComponent` (`findFor`, `gate`), `UContainerComponent` (`containerId`, `getInventory`), `UContainerViewComponent` (`findFor`, `getViewedContainerId`), `UInventoryRegistrySubsystem` (`get`, `findInventory`), `UItemCatalogSubsystem` (`get`, `getDefinition`), `UDA_ItemDefinition` (`itemId`, `isHeavy()`, `isInstanced()`, `worldMesh`), `FS_InventoryEntry`, `FS_ItemStack`, `FS_InventoryResult::succeeded()` | cost, refunds, Bagless, state gate, container contents |
| **R01 tests** `FInventoryTestFixture` (`world`, `services`, `catalog`, `addStackable`, `addHeavy`, `makePlayer`, `makeCharacterFor`, `expectForeignStartupErrors`), `AInventoryTestPlayerState`, `AInventoryTestCharacter`, `UStubLooseItemSpawner` | automation |
| **B07** `UCarryComponent` (`findFor`, `getCarriedItemsForCost`, `consumeCarriedForCost`) | hands first (3.4) |
| **R02** `IBPI_ProgressionQuery` + `UStubProgressionQuery`, `UCraftingStationComponent` (`findOn`, `setStationId`, `isInUse`, `forceRelease`, `E_CraftingCloseReason::StationLost`), `UCraftingRecipeSubsystem::getAllRecipes` | unlocks (BD14), stations, obtainable check |
| **R03** `UCombatLibrary::applyDamage`, `FS_DamageEvent`, `T_DamageType_Debris`, `UCombatComponent::routeHitToObject` | debris damage; damage to pieces (patch in BU6) |
| **R12** `UTimeSubsystem` (`get`, `getGameTime`, `scheduleAt`, `cancelTimer`), `FD_TimeDue`, `FS_TimerHandle`, `T_Time_SkipEnded` | fuel |
| **R13** `USaveParticipantComponent` (`saveKey`, `scope`, `snapshotVersion`), `ASavePoint` (`savePointId`, `placementOrder`) | save (BU13), Save Point piece |
| **B06** `FGameFlowRestoreOrder::world()` row "6" (`TODO_B01`), `GameFlowSafeSpot.cpp` (`TODO_B01`) | restore order |
| **B18** `UInteractionLockComponent` (`isInUse`), `IBPI_Interactable`, `E_InteractionKind`, `E_InteractionLockPolicy`, `FS_InteractionPrompt`, `FS_InteractionNoise`, tags `T_Interaction_FailReason_OutOfRange` / `_NoLineOfSight` / `_NotAllowedInState` / `_InUse` | player checks, sites, lights |
| **B11** `IBPI_InteractableToggle`, `T_Interaction_FireSource` | lights |
| **B04** `UFirstPersonCameraComponent` (`getAimTraceOrigin`, `getAimTraceDirection`) | the preview trace (0.2 B04 rule: never read the camera elsewhere) |
| **B14/B21** `AAwakenWaterBody` (`isIceSolidNow`) | "ice is not ground" (3.2) |
| **B21** `UCosmeticEventSubsystem` (`get`, `raiseCosmeticEvent`, `makeInstigatorId`), `FS_CosmeticEvent`, `T_Cosmetic_Event_Building_PiecePlaced` | cosmetic events |
| **B19** `AAwakenGameState::getBuildingRegistry()` → `UBuildingRegistryCarrierComponent` (empty), `AAwakenCharacter::buildTool` (TEMPORARY `UBuildToolComponent`) | the carrier, the build component |
| **GameplayMessageRouter** `UGameplayMessageSubsystem` (`HasInstance`, `Get`, `BroadcastMessage`) | messages. **Always** check `GetWorld() != nullptr` before `HasInstance` (the integration crash noted in the status file) |


## 0.5 What already exists in the Building folders

The folders are there with empty files (Doc02 §20.3 layout). This guide fills them, and adds the rest beside them:

```
Public/BuildingFramework/
    00Enums/E_BuildingFramework.h          (empty)
    01Structs/S_BuildingFramework.h        (empty)
    02Tags/T_BuildingFramework.h           (empty)
    03Interfaces/BPI_Buildable.h           (empty)   ← IBuildable (B01 6.1)
    03Interfaces/BPI_StructuralNode.h      (empty)   ← IStructuralNode (B01 6.2)
    BPC_BuildComponent.h                   (empty)   ← BPC_BuildComponent (B01 4.3)
    BuildingPieceActor.h                   (empty)   ← ABuildingPieceActor (B01 4.2)
    BuildingSubsystem.h                    (empty)   ← UBuildingSubsystem (B01 4.1)
    DA_BuildingPieceDefinition.h           (empty)   ← B01 9.1
    BuildToolComponent.h                   (TEMPORARY stub on AAwakenCharacter: replaced in BU12, then deleted)
Private/BuildingFramework/
    02Tags/T_BuildingFramework.cpp         (empty)
    BPC_BuildComponent.cpp, BuildingPieceActor.cpp, BuildingSubsystem.cpp   (empty)
    BuildToolComponent.cpp                 (TEMPORARY)
Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h   (B19 shell on AAwakenGameState: filled in BU4)
```

Neighbours that are **empty files today** and that Building therefore does not call: `CharacterAnimationFramework/03Interfaces/BPI_Climbable.h` and `DA_ClimbKind.h` (R07), everything in `ItemTransportFramework` (B09), `ProcessingFramework` (B10) and `CheckpointRespawnFramework` except `DownedComponent.h` (B02). Each one is a handoff in Appendix C.

---

# SECTION 0 — Scaffolding

**Goal:** an empty Building framework that compiles and logs, with every tuning number in one settings object.
**Spec:** Doc02 §14, §20.3; Doc B22 §3.6 (log category `LogAwakenBuilding`); B01 §16 ("falloff constants are placeholder tuning values").
**Depends on:** nothing new. All modules Building needs (`GameplayTags`, `GameplayAbilities`, `GameplayMessageRuntime`, `NetCore`, `StructUtils`, `EnhancedInput`, `DeveloperSettings`) are already in `TheAwaken.Build.cs`. `PhysicsCore` is listed too (for `FCollisionShape`). **One `Build.cs` change:** add `"Landscape"` to `PublicDependencyModuleNames` (BD36 asks `IsA<ALandscapeProxy>()`).

### Files

```
Source/TheAwaken/Public/BuildingFramework/
    00Enums/ 01Structs/ 02Tags/ 03Interfaces/       (exist)
    BuildingLog.h                                   (new)
    UBuildingSettings.h                             (new)
Source/TheAwaken/Private/BuildingFramework/
    02Tags/                                         (exists)
    BuildingLog.cpp, UBuildingSettings.cpp          (new)
    DevTools/  Tests/                               (new folders)
```

### BU0.1 — Folders

From `Source/TheAwaken`:

```bash
mkdir -p Private/BuildingFramework/DevTools Private/BuildingFramework/Tests
```

There is no `04Delegates` folder: Building's two dynamic delegates live at the top of `S_BuildingFramework.h` (UHT reads only headers that contain a `USTRUCT`/`UCLASS`; the same fix R01, R05, B07 and R02 used).

### BU0.2 — Log category

`Public/BuildingFramework/BuildingLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenBuilding.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenBuilding, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: BUILD_LOG(Log, this, "text %d", value);
#define BUILD_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenBuilding, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

`Private/BuildingFramework/BuildingLog.cpp`

```cpp
#include "BuildingFramework/BuildingLog.h"

DEFINE_LOG_CATEGORY(LogAwakenBuilding);
```

### BU0.3 — Project settings (every tuning number in one place)

`Public/BuildingFramework/UBuildingSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "UBuildingSettings.generated.h"

class UMaterialInterface;

// Project Settings -> Game -> Awaken Building. Every value is tuning data (Doc00 2.7). All values PROPOSED unless noted.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Building"))
class THEAWAKEN_API UBuildingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UBuildingSettings();

    static const UBuildingSettings* get(){
        return GetDefault<UBuildingSettings>();
    }

    // ---- player checks (B01 10.1 step 0, Doc02 19.6) ----
    // Distance from the host's eye to the placed piece's centre, inclusive.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float placeRange = 600.0f;
    // Distance from the host's eye to a piece the player demolishes, repairs, refuels or deposits into.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float useRange = 350.0f;
    // Added to both ranges: the client's view and the host's differ by a few centimetres.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // ---- geometry (B01 3.1, 3.2; review B01-02: "the tolerances are data") ----
    // Two support boxes closer than this touch.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float contactTolerance = 2.0f;
    // A box is shrunk by this much before the overlap test, so pieces that only touch never count as overlapping.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float overlapTolerance = 1.5f;
    // BD5: a supporter's bottom may be this much higher than the supported piece's bottom.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "0")) float supportVerticalTolerance = 5.0f;
    // Size of one cell of the record index. Larger than the largest piece.
    UPROPERTY(Config, EditAnywhere, Category = "Geometry", meta = (ClampMin = "100")) float indexCellSize = 1000.0f;

    // ---- integrity (B01 3.3) ----
    // How many pieces the detach recompute settles per frame; the rest continues next frame (A95).
    UPROPERTY(Config, EditAnywhere, Category = "Integrity", meta = (ClampMin = "1")) int32 recomputeNodesPerFrame = 256;

    // ---- collapse (B01 3.12, 10.3; Doc02 19.7) ----
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float collapseImpulse = 150.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0.5")) float debrisLifetimeSeconds = 8.0f;
    // BD20. A definition's own debrisDamage wins when above zero. Amount and area are data (A94).
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float debrisDamage = 25.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0")) float debrisDamageDepth = 300.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Collapse") FName collapseCollisionProfile = TEXT("PhysicsActor");
    UPROPERTY(Config, EditAnywhere, Category = "Collapse") FName placedCollisionProfile = TEXT("BlockAll");

    // ---- refunds and repair (B01 3.6, BD9, BD16) ----
    // Designer-confirmed: a prebuilt structure returns half, rounded down per material line.
    UPROPERTY(Config, EditAnywhere, Category = "Refund", meta = (ClampMin = "0", ClampMax = "1")) float blueprintRefundFraction = 0.5f;
    UPROPERTY(Config, EditAnywhere, Category = "Refund", meta = (ClampMin = "0", ClampMax = "1")) float repairCostFraction = 0.5f;

    // ---- blueprints (B01 3.8, 3.9, BD11) ----
    UPROPERTY(Config, EditAnywhere, Category = "Blueprint") bool depositAllPerPress = true;
    // BD30: materials that count as obtainable for the B22 data check until B08 / B10 publish their yields.
    UPROPERTY(Config, EditAnywhere, Category = "Blueprint") TArray<FName> naturalMaterialItemIds;

    // ---- two-point lines (B01 3.13, BD22) ----
    UPROPERTY(Config, EditAnywhere, Category = "Lines", meta = (ClampMin = "1")) float lineSweepRadius = 8.0f;
    // The full request's first point must be this close to the point the server holds.
    UPROPERTY(Config, EditAnywhere, Category = "Lines", meta = (ClampMin = "1")) float lineStartTolerance = 50.0f;

    // ---- presentation (client only) ----
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "100")) float previewTraceDistance = 800.0f;
    // How often the moving preview re-runs canPlaceAt (seconds, real time).
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "0.02")) float previewCheckInterval = 0.1f;
    // Degrees per rotate press (BD4: yaw only).
    UPROPERTY(Config, EditAnywhere, Category = "Preview", meta = (ClampMin = "1", ClampMax = "90")) float previewYawStep = 15.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Preview") TSoftObjectPtr<UMaterialInterface> previewMaterial;
    // The preview material's vector parameter that takes the tint.
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FName previewTintParameter = TEXT("Tint");
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FLinearColor validTint = FLinearColor(0.1f, 0.8f, 0.2f, 0.4f);
    UPROPERTY(Config, EditAnywhere, Category = "Preview") FLinearColor invalidTint = FLinearColor(0.9f, 0.1f, 0.1f, 0.4f);

    // ---- messages (BD27) ----
    UPROPERTY(Config, EditAnywhere, Category = "Messages", meta = (ClampMin = "0")) float placedMessageFreshSeconds = 2.0f;
};
```

`Private/BuildingFramework/UBuildingSettings.cpp`

```cpp
#include "BuildingFramework/UBuildingSettings.h"

UBuildingSettings::UBuildingSettings(){
    CategoryName = TEXT("Game");
    naturalMaterialItemIds = {TEXT("Log"), TEXT("Stone"), TEXT("Stick"), TEXT("Rock")};
}
```

### Verify
Clean Editor Development build, zero warnings. *Project Settings → Game → Awaken Building* shows `placeRange = 600`.

### Handoff
Log helper and settings exist. Nothing is exported yet.

---

# SECTION 1 — Types, Tags, Messages and Interfaces

**Goal:** every shared type in one place.
**Spec:** B01 §5, §6, §7, §8, §11; Doc02 §2, §6, §11, §19.2, §20.2; Tag Registry "Building.*".
**Depends on:** Section 0.

### BU1.1 — Enums (B01 §5)

`Public/BuildingFramework/00Enums/E_BuildingFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_BuildingFramework.generated.h"

// B01 §5. Fixed architectural classification; a new category is a code change. Mirrored by Building.Category.* tags.
UENUM(BlueprintType)
enum class E_BuildPieceCategory : uint8{
    Foundation,
    Wall,
    Floor,
    Roof,
    Door,
    Window,
    Furniture,
    Decoration,
    Traversal       // ladder and climbing rope (3.15, A117)
};

// B01 §5. Small, closed, ordinal. The falloff itself is data on the definition (3.2).
UENUM(BlueprintType)
enum class E_BuildMaterialTier : uint8{
    Wood,
    Stone,
    Metal
};

// B01 §5. Only a Ground piece can become an Anchor (3.2).
UENUM(BlueprintType)
enum class E_AttachmentMethod : uint8{
    FreeformSurface,
    Ground
};

// B01 §5, 3.2 (Strained is visual feedback only, A103 S4-F40).
UENUM(BlueprintType)
enum class E_PieceIntegrityState : uint8{
    Stable,
    Strained,
    Collapsing,
    Collapsed
};

// Guide addition: one piece or one line, placed at one or two points (3.13).
UENUM(BlueprintType)
enum class E_BuildPlacementMode : uint8{
    SinglePoint,
    TwoPoint
};

// Guide addition: why a piece left the registry. Drives the message, the refund and what happens to the contents (3.6).
UENUM(BlueprintType)
enum class E_PieceRemovalReason : uint8{
    Demolished,     // chosen by a player: refund, contents must already be empty
    Collapsed,      // lost its support: no refund, contents drop, debris hurts
    Destroyed,      // durability reached zero: no refund, contents drop (Building.Piece.Destroyed)
    Removed         // a dev command or a line whose end went away: no refund, no debris damage
};
```

### BU1.2 — Structs, messages and delegates (B01 §8, §11)

`Public/BuildingFramework/01Structs/S_BuildingFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_BuildingFramework.generated.h"

class APlayerState;

// Delegates are declared here, not in 04Delegates: UHT only reads headers that hold a USTRUCT or UCLASS.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_BuildModeChanged, bool, isInBuildMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_BuildTotalsChanged);

// One line of a cost, a refund or a total. Resolved against Doc R01 item definitions (9.1).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildMaterialCost{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName itemId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1")) int32 quantity = 1;
};

// B01 §8. Transient, single owner: the client's intent. The server checks all of it again (Doc02 19.6).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildPlacementRequest{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FName definitionId;
    UPROPERTY(BlueprintReadWrite) FTransform proposedTransform;
    // Two-point mode only (3.13, PROPOSED).
    UPROPERTY(BlueprintReadWrite) bool hasSecondTransform = false;
    UPROPERTY(BlueprintReadWrite) FTransform secondTransform;
};

// B01 §8. A point-in-time answer, never a bare false (Doc02 §6).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildValidationResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isValid = false;
    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
    UPROPERTY(BlueprintReadOnly) FTransform resolvedTransform;
    // The strongest supporter (a hint only, 3.14). Invalid for an Anchor.
    UPROPERTY(BlueprintReadOnly) FGuid resolvedParentPieceId;
    // Guide additions: what the server learned while checking, reused by the command so nothing is computed twice.
    UPROPERTY(BlueprintReadOnly) bool isAnchor = false;
    // BD35: rests on real ground (any attachment method): fully supported, a source of the graph.
    UPROPERTY(BlueprintReadOnly) bool restsOnGround = false;
    UPROPERTY(BlueprintReadOnly) float predictedIntegrity = 0.0f;
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> supporterIds;
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> supportedIds;
    // Two-point mode: the pieces at each end (3.13 "the ids of its two ends").
    UPROPERTY(BlueprintReadOnly) FGuid lineEndPieceIdA;
    UPROPERTY(BlueprintReadOnly) FGuid lineEndPieceIdB;
};

// The answer of every Building command other than placement (demolish, repair, deposit, cancel, refuel). Success = empty tag.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildCommandResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
    // The piece, site or line the command created or changed.
    UPROPERTY(BlueprintReadOnly) FGuid id;
    // How many units it moved (deposited, refunded, consumed).
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReasonTag.IsValid();
    }

    static FS_BuildCommandResult refusal(const FGameplayTag& reason){
        FS_BuildCommandResult result;
        result.failReasonTag = reason;
        return result;
    }
};

// B01 §8 + A103 additions. The full contract Doc R13 consumes, and the runtime record in the carrier (BD1).
// CurrentIntegrityScore is deliberately absent: it is derived, never stored (§13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PieceSaveRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;                 // Doc02 19.3 kind 2
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FTransform transform;
    // A hint only (3.14): the graph is rebuilt from contact, never from this.
    UPROPERTY(BlueprintReadOnly) FGuid parentPieceId;
    UPROPERTY(BlueprintReadOnly) float currentDurability = 0.0f;
    // Informational only (§16: no ownership model). The placer's character id (Doc R01).
    UPROPERTY(BlueprintReadOnly) FGuid owningPlayerId;
    // Light pieces only (3.7, BD17): fuel in game seconds, valid at savedGameTime.
    UPROPERTY(BlueprintReadOnly) float currentFuelRemaining = 0.0f;
    UPROPERTY(BlueprintReadOnly) bool isLit = false;
    UPROPERTY(BlueprintReadOnly) int64 savedGameTime = 0;
    // Restore order, and the Save Point tie-break (Doc R13 3.11). Never reused.
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
    UPROPERTY(BlueprintReadOnly) bool builtFromBlueprint = false;
    // One generic state for a door, window, fence or furniture (BD28).
    UPROPERTY(BlueprintReadOnly) int32 objectState = 0;
    // Guide additions (BD8, BD9, BD35, BD37).
    UPROPERTY(BlueprintReadOnly) bool isAnchor = false;
    UPROPERTY(BlueprintReadOnly) bool restsOnGround = false;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> spentMaterials;
    // A blueprint piece: the site it came from, so the half refund is counted over the whole structure (BD37).
    UPROPERTY(BlueprintReadOnly) FGuid structureId;
};

// One filled slot of a blueprint site. The site owns the deposited items between sessions (A103 S4-F04).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintFilledSlot{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) int32 slotIndex = 0;
    UPROPERTY(BlueprintReadOnly) FS_InventoryEntry depositedEntry;
};

// B01 §8 (A103 S4-F04).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintSiteRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid siteId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FTransform transform;
    // A prebuilt line (BD23).
    UPROPERTY(BlueprintReadOnly) bool hasSecondTransform = false;
    UPROPERTY(BlueprintReadOnly) FTransform secondTransform;
    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BlueprintFilledSlot> filledSlots;
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
};

// B01 §8 (A103 S4-F04). A line carries no load and takes no part in the support graph (3.13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_LineRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FGuid endPieceIdA;
    UPROPERTY(BlueprintReadOnly) FGuid endPieceIdB;
    UPROPERTY(BlueprintReadOnly) FVector pointA = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FVector pointB = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) int64 placementNumber = 0;
};

// BD37: the half refund of a prebuilt structure, counted over the whole structure and still rounded down per material line.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_StructureRefundRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid structureId;
    // What the demolished pieces of this structure had cost so far, per item.
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> demolishedSpent;
    // What has been refunded for them so far, per item.
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> refunded;
};

// What Doc R13 stores under the key "Building" (BU13).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildingWorldSnapshot{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_PieceSaveRecord> pieces;
    UPROPERTY() TArray<FS_BlueprintSiteRecord> sites;
    UPROPERTY() TArray<FS_LineRecord> lines;
    UPROPERTY() TArray<FS_StructureRefundRecord> structures;
    UPROPERTY() int64 nextPlacementNumber = 1;
};

// GetBlueprintNextRequirement (§4.1): one line per item the open step still accepts.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintRequirement{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
    UPROPERTY(BlueprintReadOnly) int32 stepCount = 0;
    UPROPERTY(BlueprintReadOnly) TArray<FS_BuildMaterialCost> openStepNeeds;
    UPROPERTY(BlueprintReadOnly) bool isComplete = false;
};

// One registered use of a piece (BD12). Never saved, never replicated.
USTRUCT()
struct THEAWAKEN_API FS_PieceUse{
    GENERATED_BODY()

    UPROPERTY() FGameplayTag useTag;
    UPROPERTY() TWeakObjectPtr<AActor> user;
};

// ---- Gameplay Message payloads (§11). Messages are local to the machine that raises them (Doc02 19.2). ----

// Building.Piece.Placed, .Collapsed, .Destroyed.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildPieceMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) FGuid owningPlayerId;
    // Collapsed only: the player whose removal of a support caused it, empty when none (A111, A107 S5-F01).
    UPROPERTY(BlueprintReadOnly) FGuid removedByPlayerId;
    // Destroyed only: the DamageType.* tag of the hit that broke it (3.2: "Building.Piece.Destroyed carries the reason").
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};

// Building.Piece.DurabilityChanged.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildDurabilityMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) float newDurability = 0.0f;
    UPROPERTY(BlueprintReadOnly) float maxDurability = 0.0f;
};

// Building.Placement.Rejected. Raised only on the requesting player's machine (§12).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildRejectedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReasonTag;
};

// Building.Blueprint.StepAdvanced, .Completed.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildBlueprintMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid siteId;
    UPROPERTY(BlueprintReadOnly) int32 stepIndex = 0;
};

// Building.Light.Lit, .Extinguished.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BuildLightMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid pieceId;
    UPROPERTY(BlueprintReadOnly) bool isInfinite = false;
};
```

### BU1.3 — Tags (B01 §7, §11; Tag Registry)

`Public/BuildingFramework/02Tags/T_BuildingFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Building.State.* (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Ghost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Placed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Strained);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Collapsing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Collapsed);

// ---- Building.FailReason.* (§7, 3.6, 3.13, 3.15; Tag Registry) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_InsufficientMaterials);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoValidSupport);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_BlueprintLocked);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_Overlapping);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoClimbSpace);   // PROPOSED, A117
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_TooFar);         // PROPOSED, A71
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_LineBlocked);    // PROPOSED, A71
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_InUse);          // PROPOSED, A92
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotEmpty);       // PROPOSED, A92
// Guide additions (Appendix B): a keep-out footprint (BD15); a request that names a piece, site or definition that does not exist;
// a blueprint deposit that fits no open slot (3.9 "the blueprint says what it needs next"); a repair of an undamaged piece.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_KeepOut);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotFound);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_ItemNotNeeded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotDamaged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoFuel);

// ---- Building.Category.* (§7; mirrors E_BuildPieceCategory for designer-facing filtering) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Foundation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Wall);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Floor);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Roof);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Door);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Window);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Furniture);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Decoration);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Traversal);

// ---- Building.Flag.PlayerBase (§1.2; read by Doc B12) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Flag_PlayerBase);

// ---- Building.Light.* (§7, 3.7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Lit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Extinguished);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Fueled);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Infinite);

// ---- Messages (§11, §16 B01-05) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Placed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Collapsed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Destroyed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_DurabilityChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Placement_Rejected);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Blueprint_StepAdvanced);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Blueprint_Completed);

// ---- Use tags of BD12 (what holds a piece "in use"). Owners register these themselves; Building only reads them. ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Use_Deposit);    // a player is depositing into a site (3.6)

// TEMPORARY here — owner Doc B11 (BD29). Remove when B11's tag file declares it, and include B11's header instead.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_Deposit);
```

`Private/BuildingFramework/02Tags/T_BuildingFramework.cpp`

```cpp
#include "BuildingFramework/02Tags/T_BuildingFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Ghost, "Building.State.Ghost");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Placed, "Building.State.Placed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Strained, "Building.State.Strained");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Collapsing, "Building.State.Collapsing");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Collapsed, "Building.State.Collapsed");

UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_InsufficientMaterials, "Building.FailReason.InsufficientMaterials");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoValidSupport, "Building.FailReason.NoValidSupport");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_BlueprintLocked, "Building.FailReason.BlueprintLocked");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_Overlapping, "Building.FailReason.Overlapping");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoClimbSpace, "Building.FailReason.NoClimbSpace");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_TooFar, "Building.FailReason.TooFar");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_LineBlocked, "Building.FailReason.LineBlocked");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_InUse, "Building.FailReason.InUse");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotEmpty, "Building.FailReason.NotEmpty");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_KeepOut, "Building.FailReason.KeepOut");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotFound, "Building.FailReason.NotFound");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_ItemNotNeeded, "Building.FailReason.ItemNotNeeded");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotDamaged, "Building.FailReason.NotDamaged");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoFuel, "Building.FailReason.NoFuel");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Foundation, "Building.Category.Foundation");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Wall, "Building.Category.Wall");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Floor, "Building.Category.Floor");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Roof, "Building.Category.Roof");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Door, "Building.Category.Door");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Window, "Building.Category.Window");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Furniture, "Building.Category.Furniture");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Decoration, "Building.Category.Decoration");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Traversal, "Building.Category.Traversal");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Flag_PlayerBase, "Building.Flag.PlayerBase");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Lit, "Building.Light.Lit");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Extinguished, "Building.Light.Extinguished");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Fueled, "Building.Light.Fueled");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Infinite, "Building.Light.Infinite");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Placed, "Building.Piece.Placed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Collapsed, "Building.Piece.Collapsed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Destroyed, "Building.Piece.Destroyed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_DurabilityChanged, "Building.Piece.DurabilityChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Placement_Rejected, "Building.Placement.Rejected");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Blueprint_StepAdvanced, "Building.Blueprint.StepAdvanced");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Blueprint_Completed, "Building.Blueprint.Completed");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Use_Deposit, "Building.Use.Deposit");

UE_DEFINE_GAMEPLAY_TAG(T_Interaction_Deposit, "Interaction.Deposit");   // TEMPORARY, owner B11 (BD29)
```

> **Owners' tags are included, not redefined** (the S13.8 rule of the R01 guide): `T_DamageType_Debris` (R03, `CombatFramework/02Tags/T_CombatFramework.h`), `T_Cosmetic_Event_Building_PiecePlaced` (B21), `T_Interaction_FailReason_*` (B18), `T_Interaction_FireSource` (B11), `T_Time_SkipEnded` (R12). The blueprint-unlock tags (`Progression.Blueprint.Building.*`) are **content tags** owned by R06: add them in `DefaultGameplayTags.ini`, never in code (`Progression.Blueprint.Building.Sawmill` is already there).

### BU1.4 — Two cosmetic tags for B21 (BD24, patch to Doc B21's files)

B21 declares `Cosmetic.Event.Building.PiecePlaced`, `LinkPlaced`, `PacketSent`, but not the two B01 raises on collapse and on a blueprint step (B21 A.4 lists all three of B01's). Add them in B21's files, next to `PiecePlaced`:

`Public/CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h`

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Building_PieceCollapsed);   // Doc B01 (A89); added by the B01 guide
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Building_BlueprintStep);    // Doc B01 (A89); added by the B01 guide
```

`Private/CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.cpp` — the two definitions, and two lines in `getCosmeticEventTags()` so B21's validator knows them:

```cpp
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Building_PieceCollapsed, "Cosmetic.Event.Building.PieceCollapsed");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Building_BlueprintStep, "Cosmetic.Event.Building.BlueprintStep");
// ... inside getCosmeticEventTags(), after T_Cosmetic_Event_Building_PacketSent:
            tags.Add(T_Cosmetic_Event_Building_PieceCollapsed.GetTag());
            tags.Add(T_Cosmetic_Event_Building_BlueprintStep.GetTag());
```

Add a `DT_CosmeticEvents` row for each when B21's content exists (handoff; the status file already lists B21's missing content).

### BU1.5 — Interfaces (B01 §6, BD15)

`Public/BuildingFramework/03Interfaces/BPI_Buildable.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BPI_Buildable.generated.h"

class UDA_BuildingPieceDefinition;

UINTERFACE(BlueprintType)
class UBPI_Buildable : public UInterface{
    GENERATED_BODY()
};

// B01 6.1. Implemented by ABuildingPieceActor. Combat (Doc R03) calls applyDamage when a piece is hit, so Building never needs
// to know how the hit was resolved.
class THEAWAKEN_API IBPI_Buildable{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") E_BuildPieceCategory getPieceCategory() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") const UDA_BuildingPieceDefinition* getDefinition() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") float getCurrentDurability() const;
    // Command, server only. Translates combat damage into durability loss (B01 6.1). sourceTag is the DamageType.* tag.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") void applyDamage(float amount, FGameplayTag sourceTag);
};
```

`Public/BuildingFramework/03Interfaces/BPI_StructuralNode.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_StructuralNode.generated.h"

UINTERFACE(BlueprintType)
class UBPI_StructuralNode : public UInterface{
    GENERATED_BODY()
};

// B01 6.2. The narrow view of one node of the support graph. ABuildingPieceActor implements it by asking UBuildingSubsystem,
// which owns the graph (the graph itself is FBuildingSupportGraph, BU2, and works on records, not actors: 3.14).
class THEAWAKEN_API IBPI_StructuralNode{
    GENERATED_BODY()

public:
    // The pieces that hold this one up (its parents in the graph).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") TArray<FGuid> getSupportedBy() const;
    // The pieces this one holds up (its children).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") TArray<FGuid> getSupporting() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") bool isAnchor() const;
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") float getIntegrityScore() const;
};
```

`Public/BuildingFramework/03Interfaces/BPI_BuildKeepOut.h` (new, BD15)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_BuildKeepOut.generated.h"

UINTERFACE(BlueprintType)
class UBPI_BuildKeepOut : public UInterface{
    GENERATED_BODY()
};

// BD15. An actor with a footprint where nothing may be built: the arrival ground beside a Save Point, a Friendly checkpoint,
// a lying death bag (B01 3.1, A110), an enemy checkpoint or a guard spawn point (10.1, A107/A111). Building asks every
// implementing actor near a placement. Owners: R13 (via the piece's keepOutExtent), B02, R14.
class THEAWAKEN_API IBPI_BuildKeepOut{
    GENERATED_BODY()

public:
    // Query. True when a box with this centre, half size and yaw (degrees) touches the actor's keep-out footprint.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") bool isBoxKeptOut(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const;
};
```

> **`IClimbable` is not defined here** (B01 6.2: "defined and owned by Doc R07"). R07's `BPI_Climbable.h` is an empty file today, so BU11 gives the piece the route data and a one-line handoff for R07.

### Verify (Section 1)
- Build clean. In the editor, *Project Settings → GameplayTags* lists `Building.FailReason.NoClimbSpace`, `Building.Piece.Destroyed`, `Interaction.Deposit` and `Cosmetic.Event.Building.PieceCollapsed`.
- B21's existing automation (`Awaken.Cosmetic`) still passes (it validates its tag list).

### Handoff
Types, tags, messages and the three interfaces exist. B21 owns two new tags (tell Mohamed).

---

# SECTION 2 — The Support Graph and Contact Geometry (pure C++, no world)

**Goal:** the structural maths of 3.2, 3.3 and 3.12 as two plain C++ types that the tests can drive with numbers only.
**Spec:** B01 3.2, 3.3 (A95, A103 S4-F06), 3.12, 3.14, 10.2; Doc B22 3.7 "Support graph math" (tier 1).
**Depends on:** Section 0.

### The rules, stated once

- An **Anchor** always scores 100 (3.2), and so does any piece resting on terrain (3.12, BD35): both are *sources* of the graph (the node flag `isAnchor`). Every other piece scores the **best** of its supporters' scores minus its own falloff (BD6), never below 0. Bracing can only help (3.12).
- **Attach** (3.3): the new piece computes its score from its supporters, then offers support to what it touches; those scores can only go **up**. Nothing is lowered by adding a piece.
- **Detach** (3.3, A95): every piece reachable from the removed piece's former children through support edges is marked unknown and recomputed **from the Anchors outward**, highest score first. A piece that no Anchor reaches gets 0. The work per frame is limited (`recomputeNodesPerFrame`) and continues next frame. Collapses are decided **after** the full pass (10.2).
- Starting from the children is enough: a piece outside that region cannot depend on it (if it did, the region would reach it through the same edges). Starting from the removed piece's supporters would only re-check the whole base.
- A collapse removes more pieces, which can make more pieces fall (a heavy piece with a high threshold falls and stops holding up a light one). The subsystem handles the cascade by removing each batch of fallen pieces with one more recompute (BU6); `predictFallingIfRemoved` does the same on a copy (BU7).

### Files

```
Public/BuildingFramework/BuildingGeometry.h          Private/BuildingFramework/BuildingGeometry.cpp
Public/BuildingFramework/BuildingSupportGraph.h      Private/BuildingFramework/BuildingSupportGraph.cpp
```

### BU2.1 — Upright boxes and contact (BD4, BD5)

`Public/BuildingFramework/BuildingGeometry.h`

```cpp
#pragma once

#include "CoreMinimal.h"

// BD4: every piece stands upright and turns about Z only, so its support box is a rectangle in plan plus a height interval.
struct THEAWAKEN_API FS_BuildingBox{
    FVector center = FVector::ZeroVector;
    // Half size, always positive.
    FVector extent = FVector::ZeroVector;
    float yawDegrees = 0.0f;

    float getMinZ() const{
        return center.Z - extent.Z;
    }

    float getMaxZ() const{
        return center.Z + extent.Z;
    }

    FQuat getRotation() const{
        return FQuat(FVector::UpVector, FMath::DegreesToRadians(yawDegrees));
    }

    // An axis-aligned box that contains this one. For index lookups only.
    FBox getAxisAlignedBounds() const;
    FS_BuildingBox expandedBy(float amount) const;
    // Never below a tiny positive size, so a thin piece keeps a volume.
    FS_BuildingBox shrunkBy(float amount) const;
};

struct THEAWAKEN_API FBuildingGeometry{
    // localBounds is the definition's supportBounds (mesh space). Uses the transform's location, yaw and scale; pitch and roll are ignored (BD4).
    static FS_BuildingBox makeBox(const FTransform& transform, const FBox& localBounds);
    // True when the boxes overlap or are closer than padding: a separating-axis test in plan, an interval test in height.
    static bool intersects(const FS_BuildingBox& first, const FS_BuildingBox& second, float padding);
    // BD5. Call only for boxes that already touch. A supporter gives support when its bottom is not above the other's bottom,
    // or when the other piece can hang below it and the supporter is above.
    static bool canSupport(const FS_BuildingBox& supporter, bool supporterProvidesSupport, const FS_BuildingBox& supported, bool supportedCanHang, float verticalTolerance);
    // BD4 data rule.
    static bool isYawOnly(const FRotator& rotation, float toleranceDegrees = 0.5f);
};
```

`Private/BuildingFramework/BuildingGeometry.cpp`

```cpp
#include "BuildingFramework/BuildingGeometry.h"

namespace{
    void getPlanCorners(const FS_BuildingBox& box, FVector2D corners[4]){
        const float radians = FMath::DegreesToRadians(box.yawDegrees);
        const FVector2D axisX(FMath::Cos(radians), FMath::Sin(radians));
        const FVector2D axisY(-axisX.Y, axisX.X);
        const FVector2D centre(box.center.X, box.center.Y);
        const FVector2D alongX = axisX * box.extent.X;
        const FVector2D alongY = axisY * box.extent.Y;
        corners[0] = centre + alongX + alongY;
        corners[1] = centre + alongX - alongY;
        corners[2] = centre - alongX - alongY;
        corners[3] = centre - alongX + alongY;
    }

    bool isSeparatedOn(const FVector2D& axis, const FVector2D first[4], const FVector2D second[4], float padding){
        float firstMin = TNumericLimits<float>::Max();
        float firstMax = -TNumericLimits<float>::Max();
        float secondMin = TNumericLimits<float>::Max();
        float secondMax = -TNumericLimits<float>::Max();
        for(int32 index = 0; index < 4; index++){
            const float firstProjection = FVector2D::DotProduct(first[index], axis);
            const float secondProjection = FVector2D::DotProduct(second[index], axis);
            firstMin = FMath::Min(firstMin, firstProjection);
            firstMax = FMath::Max(firstMax, firstProjection);
            secondMin = FMath::Min(secondMin, secondProjection);
            secondMax = FMath::Max(secondMax, secondProjection);
        }
        return firstMax + padding < secondMin || secondMax + padding < firstMin;
    }

    FVector2D planAxis(float yawDegrees, bool second){
        const float radians = FMath::DegreesToRadians(yawDegrees);
        const FVector2D axisX(FMath::Cos(radians), FMath::Sin(radians));
        if(second){
            return FVector2D(-axisX.Y, axisX.X);
        }
        return axisX;
    }
}

FBox FS_BuildingBox::getAxisAlignedBounds() const{
    const float radians = FMath::DegreesToRadians(yawDegrees);
    const float cosine = FMath::Abs(FMath::Cos(radians));
    const float sine = FMath::Abs(FMath::Sin(radians));
    const FVector planExtent(extent.X * cosine + extent.Y * sine, extent.X * sine + extent.Y * cosine, extent.Z);
    return FBox(center - planExtent, center + planExtent);
}

FS_BuildingBox FS_BuildingBox::expandedBy(float amount) const{
    FS_BuildingBox result = *this;
    result.extent += FVector(amount);
    return result;
}

FS_BuildingBox FS_BuildingBox::shrunkBy(float amount) const{
    FS_BuildingBox result = *this;
    result.extent = (extent - FVector(amount)).ComponentMax(FVector(0.1f));
    return result;
}

FS_BuildingBox FBuildingGeometry::makeBox(const FTransform& transform, const FBox& localBounds){
    FS_BuildingBox box;
    const float yaw = transform.Rotator().Yaw;
    const FVector scale = transform.GetScale3D().GetAbs();
    const FVector localCentre = localBounds.GetCenter() * scale;
    box.extent = localBounds.GetExtent() * scale;
    box.yawDegrees = yaw;
    box.center = transform.GetLocation() + FQuat(FVector::UpVector, FMath::DegreesToRadians(yaw)).RotateVector(localCentre);
    return box;
}

bool FBuildingGeometry::intersects(const FS_BuildingBox& first, const FS_BuildingBox& second, float padding){
    if(first.getMaxZ() + padding < second.getMinZ() || second.getMaxZ() + padding < first.getMinZ()){
        return false;
    }
    FVector2D firstCorners[4];
    FVector2D secondCorners[4];
    getPlanCorners(first, firstCorners);
    getPlanCorners(second, secondCorners);
    const FVector2D axes[4] = {
        planAxis(first.yawDegrees, false), planAxis(first.yawDegrees, true),
        planAxis(second.yawDegrees, false), planAxis(second.yawDegrees, true)
    };
    for(const FVector2D& axis : axes){
        if(isSeparatedOn(axis, firstCorners, secondCorners, padding)){
            return false;
        }
    }
    return true;
}

bool FBuildingGeometry::canSupport(const FS_BuildingBox& supporter, bool supporterProvidesSupport, const FS_BuildingBox& supported, bool supportedCanHang, float verticalTolerance){
    if(!supporterProvidesSupport){
        return false;   // a ladder or climbing rope is a leaf (3.15)
    }
    if(supporter.getMinZ() <= supported.getMinZ() + verticalTolerance){
        return true;    // below or level: a floor under a wall, two walls side by side
    }
    // A lantern or a climbing rope hangs from the piece above it.
    return supportedCanHang && supporter.getMinZ() >= supported.getMaxZ() - verticalTolerance;
}

bool FBuildingGeometry::isYawOnly(const FRotator& rotation, float toleranceDegrees){
    return FMath::Abs(FRotator::NormalizeAxis(rotation.Pitch)) <= toleranceDegrees && FMath::Abs(FRotator::NormalizeAxis(rotation.Roll)) <= toleranceDegrees;
}
```

### BU2.2 — The support graph (3.2, 3.3, 10.2)

`Public/BuildingFramework/BuildingSupportGraph.h`

```cpp
#pragma once

#include "CoreMinimal.h"

// One node of the support graph. Plain data: the subsystem builds it from a record and its definition (3.14).
struct THEAWAKEN_API FS_BuildingSupportNode{
    FGuid id;
    // A source of the graph, scored 100: an Anchor (3.2) or any piece resting on terrain (3.12, BD35).
    bool isAnchor = false;
    // False for a ladder and a climbing rope (3.15): a leaf.
    bool providesSupport = true;
    // The piece's own IntegrityFalloffPerHop (BD6). Never negative (data check).
    float falloff = 0.0f;
    float collapseThreshold = 0.0f;
    float score = 0.0f;
    // Parents (the pieces that hold this one up) and children (the pieces it holds up).
    TArray<FGuid> supporters;
    TArray<FGuid> supported;
};

// B01 3.2, 3.3, 10.2 as pure logic: no world, no actors, no Unreal objects. The tests call it directly (Doc B22 3.7 tier 1).
class THEAWAKEN_API FBuildingSupportGraph{
public:
    static constexpr float anchorScore = 100.0f;
    static constexpr float scoreEpsilon = 0.001f;

    void reset();
    int32 num() const;
    bool contains(const FGuid& id) const;
    const FS_BuildingSupportNode* find(const FGuid& id) const;
    const TMap<FGuid, FS_BuildingSupportNode>& getNodes() const;

    // Adds a node with no edges (its edge lists are cleared). Replaces a node with the same id.
    void addNode(const FS_BuildingSupportNode& node);
    // supporterId holds up supportedId. Ignored when either is missing, when both are the same, when the supporter gives no
    // support or when the edge exists already.
    void addEdge(const FGuid& supporterId, const FGuid& supportedId);

    // The score a node gets from its current supporters alone. Used by the placement check (BD7) and by computeOnAttach.
    float evaluateScore(const FGuid& id) const;
    // 3.3 On Attach. Sets the node's own score, then raises (never lowers) what it supports (A103 S4-F06).
    // changed receives every node whose score went up, the attached node first.
    void computeOnAttach(const FGuid& id, TArray<FGuid>& changed);

    // 3.3 On Detach/Destroy, part 1: removes the nodes and their edges and starts ONE recompute from their former children.
    // A recompute that is still running is finished first, so two cuts never interleave: the caller reads its results before.
    void removeNodesAndBeginRecompute(const TArray<FGuid>& ids);
    void removeNodeAndBeginRecompute(const FGuid& id){
        removeNodesAndBeginRecompute(TArray<FGuid>{id});
    }
    // Part 2. Settles up to budget nodes. True when the recompute is complete (also true when none is running).
    bool stepRecompute(int32 budget);
    bool isRecomputing() const;
    // Valid once the recompute is complete, until the next one begins.
    const TArray<FGuid>& getChangedScores() const;
    const TArray<FGuid>& getFallingNodes() const;

    // §13: one global pass from every Anchor. Never reports anything as falling (A103 S4-F05).
    void fullPass();

    // 3.6 S4-F03: which nodes would fall, cascades included, if these were removed. The graph itself is not changed.
    TArray<FGuid> predictFallingIfRemoved(const TArray<FGuid>& removedIds) const;

private:
    struct FCandidate{
        float score = 0.0f;
        FGuid id;
    };

    void beginRecompute(const TArray<FGuid>& origins);
    void pushCandidate(float score, const FGuid& id);
    void finishRecompute();

    TMap<FGuid, FS_BuildingSupportNode> nodes;

    // ---- recompute state ----
    bool recomputing = false;
    TSet<FGuid> region;
    TSet<FGuid> settled;
    TMap<FGuid, float> oldScores;
    TMap<FGuid, float> bestCandidates;
    TArray<FCandidate> heap;
    TArray<FGuid> changedScores;
    TArray<FGuid> fallingNodes;
};
```

`Private/BuildingFramework/BuildingSupportGraph.cpp`

```cpp
#include "BuildingFramework/BuildingSupportGraph.h"

namespace{
    // Highest score on top (Unreal's heap keeps the element for which the predicate is true first).
    struct FHigherScoreFirst{
        template<typename CandidateType>
        bool operator()(const CandidateType& first, const CandidateType& second) const{
            return first.score > second.score;
        }
    };
}

void FBuildingSupportGraph::reset(){
    nodes.Reset();
    recomputing = false;
    region.Reset();
    settled.Reset();
    oldScores.Reset();
    bestCandidates.Reset();
    heap.Reset();
    changedScores.Reset();
    fallingNodes.Reset();
}

int32 FBuildingSupportGraph::num() const{
    return nodes.Num();
}

bool FBuildingSupportGraph::contains(const FGuid& id) const{
    return nodes.Contains(id);
}

const FS_BuildingSupportNode* FBuildingSupportGraph::find(const FGuid& id) const{
    return nodes.Find(id);
}

const TMap<FGuid, FS_BuildingSupportNode>& FBuildingSupportGraph::getNodes() const{
    return nodes;
}

void FBuildingSupportGraph::addNode(const FS_BuildingSupportNode& node){
    FS_BuildingSupportNode copy = node;
    copy.supporters.Reset();
    copy.supported.Reset();
    if(copy.isAnchor){
        copy.score = anchorScore;
    }
    nodes.Add(copy.id, copy);
}

void FBuildingSupportGraph::addEdge(const FGuid& supporterId, const FGuid& supportedId){
    if(supporterId == supportedId){
        return;
    }
    FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
    FS_BuildingSupportNode* supported = nodes.Find(supportedId);
    if(supporter == nullptr || supported == nullptr || !supporter->providesSupport){
        return;
    }
    supporter->supported.AddUnique(supportedId);
    supported->supporters.AddUnique(supporterId);
}

float FBuildingSupportGraph::evaluateScore(const FGuid& id) const{
    const FS_BuildingSupportNode* node = nodes.Find(id);
    if(node == nullptr){
        return 0.0f;
    }
    if(node->isAnchor){
        return anchorScore;
    }
    float best = 0.0f;
    for(const FGuid& supporterId : node->supporters){
        const FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
        if(supporter != nullptr && supporter->providesSupport){
            best = FMath::Max(best, supporter->score - node->falloff);   // the strongest path counts (3.12)
        }
    }
    return best;
}

void FBuildingSupportGraph::computeOnAttach(const FGuid& id, TArray<FGuid>& changed){
    // The caller finishes a running recompute first (UBuildingSubsystem::flushIntegrity): its region reads 0 until settled.
    ensureMsgf(!recomputing, TEXT("computeOnAttach during a recompute: finish it first"));
    FS_BuildingSupportNode* node = nodes.Find(id);
    if(node == nullptr){
        return;
    }
    node->score = evaluateScore(id);
    changed.AddUnique(id);

    TArray<FCandidate> raiseHeap;
    raiseHeap.HeapPush(FCandidate{node->score, id}, FHigherScoreFirst());
    while(raiseHeap.Num() > 0){
        FCandidate current;
        raiseHeap.HeapPop(current, FHigherScoreFirst());
        const FS_BuildingSupportNode* currentNode = nodes.Find(current.id);
        if(currentNode == nullptr || !currentNode->providesSupport || current.score + scoreEpsilon < currentNode->score){
            continue;   // gone, a leaf, or an older entry for a node that has risen since
        }
        for(const FGuid& childId : currentNode->supported){
            FS_BuildingSupportNode* child = nodes.Find(childId);
            if(child == nullptr || child->isAnchor){
                continue;
            }
            const float candidate = currentNode->score - child->falloff;
            if(candidate > child->score + scoreEpsilon){
                child->score = candidate;   // only ever up (3.3)
                changed.AddUnique(childId);
                raiseHeap.HeapPush(FCandidate{candidate, childId}, FHigherScoreFirst());
            }
        }
    }
}

void FBuildingSupportGraph::removeNodesAndBeginRecompute(const TArray<FGuid>& ids){
    if(recomputing){
        stepRecompute(MAX_int32);   // never interleave two cuts
    }
    TSet<FGuid> removedIds;
    TArray<FGuid> formerChildren;
    for(const FGuid& id : ids){
        FS_BuildingSupportNode* node = nodes.Find(id);
        if(node == nullptr){
            continue;
        }
        removedIds.Add(id);
        for(const FGuid& supporterId : node->supporters){
            if(FS_BuildingSupportNode* supporter = nodes.Find(supporterId)){
                supporter->supported.Remove(id);
            }
        }
        for(const FGuid& childId : node->supported){
            if(FS_BuildingSupportNode* child = nodes.Find(childId)){
                child->supporters.Remove(id);
            }
            formerChildren.AddUnique(childId);
        }
        nodes.Remove(id);
    }
    formerChildren.RemoveAll([&removedIds](const FGuid& childId){
        return removedIds.Contains(childId);
    });
    beginRecompute(formerChildren);
}

void FBuildingSupportGraph::pushCandidate(float score, const FGuid& id){
    const float* best = bestCandidates.Find(id);
    if(best != nullptr && *best >= score){
        return;
    }
    bestCandidates.Add(id, score);
    heap.HeapPush(FCandidate{score, id}, FHigherScoreFirst());
}

void FBuildingSupportGraph::beginRecompute(const TArray<FGuid>& origins){
    region.Reset();
    settled.Reset();
    oldScores.Reset();
    bestCandidates.Reset();
    heap.Reset();
    changedScores.Reset();
    fallingNodes.Reset();

    // 1. The region: everything reachable from the origins through support edges (3.3, A95). It does not grow through an
    // Anchor that is not an origin: an Anchor's score cannot change, and a child that depends on the cut is reached through
    // that other supporter anyway (if any of its supporters is in the region, the edge brings it in).
    const TSet<FGuid> originSet(origins);
    TArray<FGuid> stack;
    for(const FGuid& origin : origins){
        if(nodes.Contains(origin)){
            stack.Add(origin);
        }
    }
    while(stack.Num() > 0){
        const FGuid current = stack.Pop(EAllowShrinking::No);
        if(region.Contains(current)){
            continue;
        }
        region.Add(current);
        const FS_BuildingSupportNode& currentNode = nodes[current];
        if(currentNode.isAnchor && !originSet.Contains(current)){
            continue;
        }
        for(const FGuid& childId : currentNode.supported){
            if(!region.Contains(childId)){
                stack.Add(childId);
            }
        }
    }

    // 2. Unknown scores. Anchors seed themselves at 100; supporters outside the region keep valid scores and seed their children.
    for(const FGuid& id : region){
        FS_BuildingSupportNode& node = nodes[id];
        oldScores.Add(id, node.score);
        if(node.isAnchor){
            node.score = anchorScore;
            pushCandidate(anchorScore, id);
            continue;
        }
        node.score = 0.0f;
        for(const FGuid& supporterId : node.supporters){
            if(region.Contains(supporterId)){
                continue;
            }
            const FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
            if(supporter != nullptr && supporter->providesSupport){
                const float candidate = supporter->score - node.falloff;
                if(candidate > 0.0f){
                    pushCandidate(candidate, id);
                }
            }
        }
    }
    recomputing = true;
}

bool FBuildingSupportGraph::stepRecompute(int32 budget){
    if(!recomputing){
        return true;
    }
    while(heap.Num() > 0 && budget > 0){
        FCandidate current;
        heap.HeapPop(current, FHigherScoreFirst());
        if(settled.Contains(current.id)){
            continue;
        }
        FS_BuildingSupportNode* node = nodes.Find(current.id);
        if(node == nullptr){
            continue;
        }
        settled.Add(current.id);
        node->score = node->isAnchor ? anchorScore : current.score;   // highest first: this is its best path (3.2)
        budget--;
        if(!node->providesSupport){
            continue;
        }
        for(const FGuid& childId : node->supported){
            if(!region.Contains(childId) || settled.Contains(childId)){
                continue;
            }
            const FS_BuildingSupportNode& child = nodes[childId];
            const float candidate = node->score - child.falloff;
            if(candidate > 0.0f){
                pushCandidate(candidate, childId);
            }
        }
    }
    if(heap.Num() == 0){
        finishRecompute();
        return true;
    }
    return false;
}

void FBuildingSupportGraph::finishRecompute(){
    for(const FGuid& id : region){
        FS_BuildingSupportNode* node = nodes.Find(id);
        if(node == nullptr){
            continue;
        }
        if(!settled.Contains(id)){
            node->score = 0.0f;   // no Anchor reaches it: a floating cluster (the cut-cluster case of A95)
        }
        const float* oldScore = oldScores.Find(id);
        if(oldScore == nullptr || FMath::Abs(*oldScore - node->score) > scoreEpsilon){
            changedScores.Add(id);
        }
        if(!node->isAnchor && node->score <= node->collapseThreshold){
            fallingNodes.Add(id);   // decided after the full pass (10.2), collapsed by the caller
        }
    }
    recomputing = false;
    heap.Reset();
}

bool FBuildingSupportGraph::isRecomputing() const{
    return recomputing;
}

const TArray<FGuid>& FBuildingSupportGraph::getChangedScores() const{
    return changedScores;
}

const TArray<FGuid>& FBuildingSupportGraph::getFallingNodes() const{
    return fallingNodes;
}

void FBuildingSupportGraph::fullPass(){
    if(recomputing){
        stepRecompute(MAX_int32);
    }
    TArray<FGuid> everyId;
    nodes.GetKeys(everyId);
    beginRecompute(everyId);
    stepRecompute(MAX_int32);
    fallingNodes.Reset();   // never collapse at load: a weak piece stands until the next detach near it (A103 S4-F05)
}

TArray<FGuid> FBuildingSupportGraph::predictFallingIfRemoved(const TArray<FGuid>& removedIds) const{
    FBuildingSupportGraph copy = *this;
    if(copy.recomputing){
        copy.stepRecompute(MAX_int32);
    }
    TArray<FGuid> result;
    TArray<FGuid> batch = removedIds;
    while(batch.Num() > 0){
        copy.removeNodesAndBeginRecompute(batch);
        copy.stepRecompute(MAX_int32);
        batch.Reset();
        for(const FGuid& fallen : copy.getFallingNodes()){
            if(!removedIds.Contains(fallen) && !result.Contains(fallen)){
                result.Add(fallen);
                batch.Add(fallen);   // the cascade: a fallen piece stops holding up others
            }
        }
    }
    return result;
}
```

> `EAllowShrinking::No` is the UE 5.5+ spelling; if your engine build still uses the bool overload, write `Pop(false)`.

### Verify (Section 2)
Build clean. The tier-1 tests of BU14.5 (`Awaken.Building.Graph.*`) can be written now and must pass: a wall on a foundation scores 100 − wall falloff; a brace from a second Anchor raises it; removing one of three supports leaves the piece standing; cutting the only path drops a two-piece mutual cluster to 0 and reports both as falling; a budget of 1 needs several steps and ends with the same scores as an unlimited run; `fullPass` reports nothing as falling.

### Handoff
`FBuildingGeometry` and `FBuildingSupportGraph` are the only structural maths in the framework; everything else calls them.

---

# SECTION 3 — Piece and Blueprint Data, the Catalog, Data Checks

**Goal:** the two data asset classes, the catalog that finds them by id, the data checks of Doc B22, and the starter content.
**Spec:** B01 §9, 3.5, 3.7, 3.9, 3.13, 3.15, §14; Doc02 19.8; Doc B22 3.7 (data checks), Index A103 S4-F01/F02.
**Depends on:** Sections 1 and 2.

### Files

```
Public/BuildingFramework/DA_BuildingPieceDefinition.h      (exists, empty)   Private/BuildingFramework/DA_BuildingPieceDefinition.cpp (new)
Public/BuildingFramework/DA_BlueprintDefinition.h          (new)             Private/BuildingFramework/DA_BlueprintDefinition.cpp
Public/BuildingFramework/BuildingCatalogSubsystem.h        (new)             Private/BuildingFramework/BuildingCatalogSubsystem.cpp
Public/BuildingFramework/BFL_BuildingValidation.h          (new)             Private/BuildingFramework/BFL_BuildingValidation.cpp
```

### BU3.1 — Blueprint slot structs (header additions to `S_BuildingFramework.h`)

```cpp
// B01 9.2: one slot of a blueprint step. The accepted item and its predefined position; BD10: the piece it becomes.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintSlot{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName acceptedItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1")) int32 quantity = 1;
    // The piece this slot becomes when the blueprint completes (a whole log wall section, a half-log beam, a ladder).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName pieceDefinitionId;
    // Relative to the site (or to the second end, BD23). Yaw only (BD4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform localTransform;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool atSecondEnd = false;
};

// B01 3.9: the slots of one step. The next step opens when every slot of this one is filled.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BlueprintStep{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FS_BlueprintSlot> slots;
};
```

### BU3.2 — `UDA_BuildingPieceDefinition` (B01 9.1)

`Public/BuildingFramework/DA_BuildingPieceDefinition.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "DA_BuildingPieceDefinition.generated.h"

class ABuildingLineActor;
class ABuildingPieceActor;
class UStaticMesh;
class UTexture2D;

// B01 9.1: one asset per placeable piece. A new piece, a refined ladder, a torch that burns forever: a new asset, never new
// code (§14). PrimaryAssetId = BuildingPiece:<pieceId> (BD2).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_BuildingPieceDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("BuildingPiece"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), pieceId);
    }

    // ---- identity ----
    // Stable for ever after release (Doc02 19.8 rule 5). Saved in every record.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName pieceId;
    // A text key (Doc R10 3.3), never a sentence typed into code.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FText displayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_BuildPieceCategory pieceCategory = E_BuildPieceCategory::Wall;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_BuildMaterialTier materialTier = E_BuildMaterialTier::Wood;
    // PROPOSED T-1 (tablet, Doc B17): tiers are separate definitions of one family. A tier is a sturdier, better-looking version that needs
    // more refined or harder-to-find materials. Empty familyId = the piece is its own family, tier 1. Two definitions of one family never share a tierNumber (BU3.5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName familyId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1")) int32 tierNumber = 1;
    // PROPOSED T-2: the tablet's category column. Empty = getCategoryTag() (the piece category). The final category list is a designer decision (Appendix C, 17).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") FGameplayTag tabletCategoryTag;
    // PROPOSED T-3: pictures for the tablet list and the dimensioned drawing. Both optional; the widget shows a plain frame while one is empty.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> thumbnail;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> technicalDrawing;

    // ---- look and actor (BD13) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> mesh;
    // Empty = ABuildingPieceActor. A Blueprint subclass may carry a station, a container or a door's behaviour.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<ABuildingPieceActor> pieceActorClass;
    // Optional actor spawned with the piece and attached to it (the Save Point of Doc R13).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<AActor> companionActorClass;
    // Two-point lines only: empty = ABuildingLineActor. Doc B09 points this at its own subclass (BD21).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftClassPtr<ABuildingLineActor> lineActorClass;

    // ---- placement (3.1, 3.13) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") E_AttachmentMethod attachmentMethod = E_AttachmentMethod::FreeformSurface;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") E_BuildPlacementMode placementMode = E_BuildPlacementMode::SinglePoint;
    // BD38: off for a piece that exists only as a blueprint slot (a log beam): never in the build list, never placed by hand.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") bool manuallyBuildable = true;
    // BD3: the box used for contact, overlap and support, in mesh space. Filled from the mesh on save while autoSupportBounds is on.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") FBox supportBounds = FBox(ForceInit);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") bool autoSupportBounds = true;
    // BD15: nothing may be built inside this half-size box around the piece (the Save Point's arrival ground). Zero = none.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement") FVector keepOutExtent = FVector::ZeroVector;
    // Two-point lines only: Doc B09's MaxDistance for this transport type (starting values rope 30 m, slider 60 m).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0", EditCondition = "placementMode == E_BuildPlacementMode::TwoPoint")) float maxLineDistance = 3000.0f;

    // ---- cost and unlock (3.4, 3.5) ----
    // Manual cost. Never a heavy item (S4-F01): heavy materials go into blueprint sites.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost") TArray<FS_BuildMaterialCost> materialCost;
    // A Progression tag, e.g. Progression.Blueprint.Building.Sawmill. Empty = always available.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (Categories = "Progression.Blueprint")) FGameplayTag requiredBlueprintTag;
    // Manual refund in percent (9.1). Designer-confirmed default: everything (3.6).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0", ClampMax = "100")) float demolishRefundPercent = 100.0f;

    // ---- structure (3.2, 3.12, 3.15) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1")) float maxDurability = 100.0f;
    // BD6. Placeholder tuning (§16): wood falls off faster than stone, stone faster than metal.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100")) float integrityFalloffPerHop = 10.0f;
    // At or below this the piece collapses. Heavier pieces use a higher value (3.2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "99")) float collapseThreshold = 0.0f;
    // Below this (and above collapseThreshold) the piece shows Strained (A103 S4-F40).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100")) float strainedThreshold = 25.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool isAnchorCapable = true;
    // False for the ladder and the climbing rope (3.15).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool providesSupport = true;
    // BD5: hangs below the piece that holds it (a lantern, the climbing rope's top end).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool canHangBelow = false;
    // BD20. Zero = UBuildingSettings::debrisDamage.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0")) float debrisDamage = 0.0f;
    // §1.2: Doc B12 reads Building.Flag.PlayerBase from every piece that has this on.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool countsAsPlayerBase = true;

    // ---- light (3.7, BD17) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light") bool emitsLight = false;
    // False = Infinite: once lit it stays lit with no fuel tracking.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) bool requiresFuel = true;
    // Game seconds a full load burns.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight && requiresFuel")) float fuelBurnDuration = 3600.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight && requiresFuel")) FName fuelItemId;
    // Game seconds of burning one fuel item adds (capped at fuelBurnDuration).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight && requiresFuel")) float fuelSecondsPerItem = 1200.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight")) float lightRadius = 800.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (ClampMin = "0", EditCondition = "emitsLight")) float lightIntensity = 5000.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) FLinearColor lightColor = FLinearColor(1.0f, 0.6f, 0.3f);

    // ---- climbing (3.15, PROPOSED A117) ----
    // Doc R07's DA_ClimbKind. R07's class is an empty file today, so the field is typed as a data asset; narrow it to UDA_ClimbKind when R07 defines it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") TSoftObjectPtr<UDataAsset> climbKind;
    // Local points on the mesh: the bottom and the top of the climb route.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector bottomAnchor = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector topAnchor = FVector::ZeroVector;
    // Full size of the box in front of the climbing side (+X of the mesh) that must be clear.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Climb") FVector climbSpace = FVector(60.0f, 60.0f, 180.0f);

    // ---- queries ----
    bool isClimbable() const{
        return !climbKind.IsNull();
    }

    bool isTwoPoint() const{
        return placementMode == E_BuildPlacementMode::TwoPoint;
    }

    bool isInfiniteLight() const{
        return emitsLight && !requiresFuel;
    }

    // The family this piece belongs to (empty familyId = its own family).
    FName getFamilyId() const{
        return familyId.IsNone() ? pieceId : familyId;
    }

    float getDebrisDamage() const;
    // The category tag that mirrors pieceCategory (§7).
    FGameplayTag getCategoryTag() const;

#if WITH_EDITOR
    // Editor only, like every data asset of the project (UObject declares IsDataValid inside WITH_EDITOR).
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
    virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;
#endif
};
```

`Private/BuildingFramework/DA_BuildingPieceDefinition.cpp`

```cpp
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "Engine/StaticMesh.h"
#include "Misc/DataValidation.h"
#include "UObject/ObjectSaveContext.h"

float UDA_BuildingPieceDefinition::getDebrisDamage() const{
    return debrisDamage > 0.0f ? debrisDamage : UBuildingSettings::get()->debrisDamage;
}

FGameplayTag UDA_BuildingPieceDefinition::getCategoryTag() const{
    switch(pieceCategory){
        case E_BuildPieceCategory::Foundation:
            return T_Building_Category_Foundation;
        case E_BuildPieceCategory::Wall:
            return T_Building_Category_Wall;
        case E_BuildPieceCategory::Floor:
            return T_Building_Category_Floor;
        case E_BuildPieceCategory::Roof:
            return T_Building_Category_Roof;
        case E_BuildPieceCategory::Door:
            return T_Building_Category_Door;
        case E_BuildPieceCategory::Window:
            return T_Building_Category_Window;
        case E_BuildPieceCategory::Furniture:
            return T_Building_Category_Furniture;
        case E_BuildPieceCategory::Decoration:
            return T_Building_Category_Decoration;
        case E_BuildPieceCategory::Traversal:
            return T_Building_Category_Traversal;
    }
    return FGameplayTag();
}

#if WITH_EDITOR
void UDA_BuildingPieceDefinition::PreSave(FObjectPreSaveContext ObjectSaveContext){
    Super::PreSave(ObjectSaveContext);
    // BD3: the support box comes from the mesh, so records can be checked while the mesh is not loaded.
    if(autoSupportBounds && !mesh.IsNull()){
        if(const UStaticMesh* loadedMesh = mesh.LoadSynchronous()){
            supportBounds = loadedMesh->GetBoundingBox();
        }
    }
}
#endif

#if WITH_EDITOR
EDataValidationResult UDA_BuildingPieceDefinition::IsDataValid(FDataValidationContext& Context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
    auto fail = [this, &Context, &result](const FString& text){
        Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *text)));
        result = EDataValidationResult::Invalid;
    };
    if(pieceId.IsNone()){
        fail(TEXT("pieceId is empty (Doc02 19.8)."));
    }
    if(tierNumber < 1){
        fail(TEXT("tierNumber must be 1 or higher (tablet tiers, T-1)."));
    }
    if(mesh.IsNull()){
        fail(TEXT("mesh is empty."));
    }
    if(!supportBounds.IsValid || supportBounds.GetVolume() <= KINDA_SMALL_NUMBER){
        fail(TEXT("supportBounds is empty: save the asset with autoSupportBounds on, or type the box (BD3)."));
    }
    if(collapseThreshold >= strainedThreshold){
        fail(TEXT("strainedThreshold must be above collapseThreshold (A103 S4-F40)."));
    }
    for(const FS_BuildMaterialCost& line : materialCost){
        if(line.itemId.IsNone() || line.quantity < 1){
            fail(TEXT("a materialCost line has no item or a quantity below 1."));
        }
    }
    if(emitsLight){
        // Loaded by path, so this file does not need the actor headers (they are written in BU4 and BU10).
        const UClass* actorClass = Cast<UClass>(pieceActorClass.ToSoftObjectPath().TryLoad());
        if(actorClass == nullptr || !actorClass->ImplementsInterface(UBPI_InteractableToggle::StaticClass())){
            fail(TEXT("a light piece needs pieceActorClass = BuildingLightPieceActor or a subclass (BD18)."));
        }
        if(requiresFuel && (fuelItemId.IsNone() || fuelBurnDuration <= 0.0f || fuelSecondsPerItem <= 0.0f)){
            fail(TEXT("a fueled light needs fuelItemId, fuelBurnDuration and fuelSecondsPerItem (3.7)."));
        }
    }
    if(isClimbable()){
        if(providesSupport || isAnchorCapable){
            fail(TEXT("a ladder or climbing rope gives no support and is never an Anchor (3.15, A117)."));
        }
        if(pieceCategory != E_BuildPieceCategory::Traversal){
            fail(TEXT("a climbing piece belongs to the category Traversal (3.15)."));
        }
        if(bottomAnchor.Equals(topAnchor) || climbSpace.GetMin() <= 0.0f){
            fail(TEXT("a climbing piece needs two different anchors and a climbSpace (3.15)."));
        }
    }
    if(isTwoPoint() && maxLineDistance <= 0.0f){
        fail(TEXT("a two-point line needs maxLineDistance (Doc B09 MaxDistance)."));
    }
    // Item references (unknown item, heavy manual cost) need the item catalog: UBFL_BuildingValidation checks them at run time.
    return result;
}
#endif
```

### BU3.3 — `UDA_BlueprintDefinition` (B01 9.2, 3.9, BD10, BD23)

`Public/BuildingFramework/DA_BlueprintDefinition.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "DA_BlueprintDefinition.generated.h"

class UStaticMesh;
class UTexture2D;

// B01 9.2: a prebuilt structure (a house). Built in a fixed order into fixed positions (3.9). PrimaryAssetId = BuildingBlueprint:<blueprintId>.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_BlueprintDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("BuildingBlueprint"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), blueprintId);
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName blueprintId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FText displayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Progression.Blueprint")) FGameplayTag requiredBlueprintTag;
    // PROPOSED T-1: see UDA_BuildingPieceDefinition. A tier of a blueprint family is another blueprint (Wooden Shelter tier II is its own asset with its own tag).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName familyId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1")) int32 tierNumber = 1;
    // PROPOSED T-2: required for a blueprint (a blueprint has no piece category). Data check in BU3.5.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") FGameplayTag tabletCategoryTag;
    // PROPOSED T-3: tablet pictures. Both optional.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> thumbnail;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tablet") TSoftObjectPtr<UTexture2D> technicalDrawing;
    // The full-structure preview (3.8).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> previewMesh;
    // Box the whole finished structure occupies, relative to the site. Used for the site's own overlap test.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") FBox siteBounds = FBox(ForceInit);
    // Ordered steps (3.9). A step's slots must rest on the ground or on slots of earlier steps (data check).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steps") TArray<FS_BlueprintStep> steps;

    // ---- prebuilt line (3.13, BD23) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line") bool isLine = false;
    // The TwoPoint piece definition whose record and actor represent the finished line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FName lineDefinitionId;
    // (step, slot) of the slot piece that is each end of the line.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FIntPoint lineEndSlotA = FIntPoint(0, 0);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (EditCondition = "isLine")) FIntPoint lineEndSlotB = FIntPoint(0, 1);

    int32 getSlotCount() const;
    FName getFamilyId() const{
        return familyId.IsNone() ? blueprintId : familyId;
    }
    const FS_BlueprintSlot* findSlot(int32 stepIndex, int32 slotIndex) const;
    // Everything the finished structure needs, summed per item (the widget of 3.11 subtracts what was deposited).
    TArray<FS_BuildMaterialCost> getTotalMaterials() const;
    // The world transform of a slot for a site at siteTransform (and secondTransform for atSecondEnd slots).
    FTransform getSlotWorldTransform(const FS_BlueprintSlot& slot, const FTransform& siteTransform, const FTransform& secondTransform) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
```

`Private/BuildingFramework/DA_BlueprintDefinition.cpp`

```cpp
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "Misc/DataValidation.h"

int32 UDA_BlueprintDefinition::getSlotCount() const{
    int32 count = 0;
    for(const FS_BlueprintStep& step : steps){
        count += step.slots.Num();
    }
    return count;
}

const FS_BlueprintSlot* UDA_BlueprintDefinition::findSlot(int32 stepIndex, int32 slotIndex) const{
    if(!steps.IsValidIndex(stepIndex) || !steps[stepIndex].slots.IsValidIndex(slotIndex)){
        return nullptr;
    }
    return &steps[stepIndex].slots[slotIndex];
}

TArray<FS_BuildMaterialCost> UDA_BlueprintDefinition::getTotalMaterials() const{
    TMap<FName, int32> totals;
    for(const FS_BlueprintStep& step : steps){
        for(const FS_BlueprintSlot& slot : step.slots){
            totals.FindOrAdd(slot.acceptedItemId) += slot.quantity;
        }
    }
    TArray<FS_BuildMaterialCost> result;
    for(const TPair<FName, int32>& total : totals){
        FS_BuildMaterialCost line;
        line.itemId = total.Key;
        line.quantity = total.Value;
        result.Add(line);
    }
    return result;
}

FTransform UDA_BlueprintDefinition::getSlotWorldTransform(const FS_BlueprintSlot& slot, const FTransform& siteTransform, const FTransform& secondTransform) const{
    const FTransform& origin = slot.atSecondEnd ? secondTransform : siteTransform;
    return slot.localTransform * origin;
}

#if WITH_EDITOR
EDataValidationResult UDA_BlueprintDefinition::IsDataValid(FDataValidationContext& Context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
    auto fail = [this, &Context, &result](const FString& text){
        Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *text)));
        result = EDataValidationResult::Invalid;
    };
    if(blueprintId.IsNone()){
        fail(TEXT("blueprintId is empty (Doc02 19.8)."));
    }
    if(tierNumber < 1){
        fail(TEXT("tierNumber must be 1 or higher (tablet tiers, T-1)."));
    }
    if(!tabletCategoryTag.IsValid()){
        fail(TEXT("a blueprint needs tabletCategoryTag: the tablet has no other way to place it in a category (T-2)."));
    }
    if(steps.Num() == 0 || getSlotCount() == 0){
        fail(TEXT("a blueprint needs at least one step with one slot (3.9)."));
    }
    for(int32 stepIndex = 0; stepIndex < steps.Num(); stepIndex++){
        for(const FS_BlueprintSlot& slot : steps[stepIndex].slots){
            if(slot.acceptedItemId.IsNone() || slot.pieceDefinitionId.IsNone()){
                fail(FString::Printf(TEXT("step %d has a slot without an item or a piece (BD10)."), stepIndex));
            }
            if(!FBuildingGeometry::isYawOnly(slot.localTransform.Rotator())){
                fail(FString::Printf(TEXT("step %d has a tilted slot: slots turn about Z only (BD4)."), stepIndex));
            }
        }
    }
    if(isLine && (lineDefinitionId.IsNone() || findSlot(lineEndSlotA.X, lineEndSlotA.Y) == nullptr || findSlot(lineEndSlotB.X, lineEndSlotB.Y) == nullptr)){
        fail(TEXT("a prebuilt line needs lineDefinitionId and two valid end slots (BD23)."));
    }
    // The step-order support test needs the piece catalog (support boxes): UBFL_BuildingValidation runs it.
    return result;
}
#endif
```

### BU3.4 — The catalog (`UBuildingCatalogSubsystem`)

Same pattern as R02's `UCraftingRecipeSubsystem`: a game-instance subsystem that loads every asset of the two types at start, keyed by id.

`Public/BuildingFramework/BuildingCatalogSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "BuildingCatalogSubsystem.generated.h"

class UDA_BuildingPieceDefinition;
class UDA_BlueprintDefinition;

// PROPOSED T-1: one tier of a family, as the tablet needs it. A family holds pieces or blueprints, never both (BU3.5).
USTRUCT(BlueprintType)
struct FS_BuildTierRef{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName definitionId;
    UPROPERTY(BlueprintReadOnly) bool isBlueprint = false;
    UPROPERTY(BlueprintReadOnly) int32 tierNumber = 1;
    // Copied from the definition so a caller can ask the unlock question without loading it.
    UPROPERTY(BlueprintReadOnly) FGameplayTag requiredBlueprintTag;
};

// Finds piece and blueprint definitions by id (BD2). Static content: identical on every machine (Doc00 §5).
UCLASS()
class THEAWAKEN_API UBuildingCatalogSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UBuildingCatalogSubsystem* get(const UObject* worldContext);

    const UDA_BuildingPieceDefinition* getPiece(FName pieceId) const;
    const UDA_BlueprintDefinition* getBlueprint(FName blueprintId) const;
    const TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& getAllPieces() const;
    const TMap<FName, TObjectPtr<UDA_BlueprintDefinition>>& getAllBlueprints() const;
    const TArray<FName>& getDuplicateIds() const;

    // PROPOSED T-1 (tablet): every tier of a family, lowest tierNumber first, locked or not. Unlocking is not the catalog's business:
    // UBPC_BuildComponent::getUnlockedTiers filters, and a locked tier must never reach the UI.
    TArray<FS_BuildTierRef> getFamilyTiers(FName familyId) const;
    TArray<FName> getAllFamilyIds() const;
    // Problems found while building the families (a repeated tierNumber, a family that mixes pieces and blueprints). Read by BU3.5.
    const TArray<FString>& getTierProblems() const;

    // Tests only: an empty catalog, then the definitions a test adds.
    void resetForTest();
    void registerPiece(UDA_BuildingPieceDefinition* definition);
    void registerBlueprint(UDA_BlueprintDefinition* definition);

private:
    void loadAll();

    UPROPERTY() TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>> pieces;
    UPROPERTY() TMap<FName, TObjectPtr<UDA_BlueprintDefinition>> blueprints;
    TArray<FName> duplicateIds;

    void addTier(FName familyId, const FS_BuildTierRef& tier);
    TMap<FName, TArray<FS_BuildTierRef>> families;
    TArray<FString> tierProblems;
};
```

`Private/BuildingFramework/BuildingCatalogSubsystem.cpp`

```cpp
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UBuildingCatalogSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    loadAll();
    BUILD_LOG(Log, this, "Building catalog loaded: %d pieces, %d blueprints", pieces.Num(), blueprints.Num());
}

UBuildingCatalogSubsystem* UBuildingCatalogSubsystem::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UBuildingCatalogSubsystem>() : nullptr;
}

void UBuildingCatalogSubsystem::loadAll(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_BuildingPieceDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerPiece(Cast<UDA_BuildingPieceDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
    ids.Reset();
    manager->GetPrimaryAssetIdList(UDA_BlueprintDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerBlueprint(Cast<UDA_BlueprintDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UBuildingCatalogSubsystem::registerPiece(UDA_BuildingPieceDefinition* definition){
    if(definition == nullptr || definition->pieceId.IsNone()){
        BUILD_LOG(Error, this, "Piece %s has no pieceId and was not registered", *GetNameSafe(definition));
        return;
    }
    if(pieces.Contains(definition->pieceId)){
        duplicateIds.AddUnique(definition->pieceId);
        BUILD_LOG(Error, this, "Duplicate pieceId %s: %s was not registered", *definition->pieceId.ToString(), *definition->GetName());
        return;
    }
    pieces.Add(definition->pieceId, definition);
    FS_BuildTierRef tier;
    tier.definitionId = definition->pieceId;
    tier.isBlueprint = false;
    tier.tierNumber = definition->tierNumber;
    tier.requiredBlueprintTag = definition->requiredBlueprintTag;
    addTier(definition->getFamilyId(), tier);
}

void UBuildingCatalogSubsystem::registerBlueprint(UDA_BlueprintDefinition* definition){
    if(definition == nullptr || definition->blueprintId.IsNone()){
        BUILD_LOG(Error, this, "Blueprint %s has no blueprintId and was not registered", *GetNameSafe(definition));
        return;
    }
    if(blueprints.Contains(definition->blueprintId)){
        duplicateIds.AddUnique(definition->blueprintId);
        BUILD_LOG(Error, this, "Duplicate blueprintId %s: %s was not registered", *definition->blueprintId.ToString(), *definition->GetName());
        return;
    }
    blueprints.Add(definition->blueprintId, definition);
    FS_BuildTierRef tier;
    tier.definitionId = definition->blueprintId;
    tier.isBlueprint = true;
    tier.tierNumber = definition->tierNumber;
    tier.requiredBlueprintTag = definition->requiredBlueprintTag;
    addTier(definition->getFamilyId(), tier);
}

void UBuildingCatalogSubsystem::addTier(FName familyId, const FS_BuildTierRef& tier){
    TArray<FS_BuildTierRef>& tiers = families.FindOrAdd(familyId);
    for(const FS_BuildTierRef& existing : tiers){
        if(existing.isBlueprint != tier.isBlueprint){
            tierProblems.Add(FString::Printf(TEXT("family %s mixes pieces and blueprints (%s)"), *familyId.ToString(), *tier.definitionId.ToString()));
            return;
        }
        if(existing.tierNumber == tier.tierNumber){
            tierProblems.Add(FString::Printf(TEXT("family %s has two definitions at tier %d (%s and %s)"), *familyId.ToString(), tier.tierNumber, *existing.definitionId.ToString(), *tier.definitionId.ToString()));
            return;
        }
    }
    tiers.Add(tier);
    tiers.Sort([](const FS_BuildTierRef& a, const FS_BuildTierRef& b){
        return a.tierNumber < b.tierNumber;
    });
}

TArray<FS_BuildTierRef> UBuildingCatalogSubsystem::getFamilyTiers(FName familyId) const{
    const TArray<FS_BuildTierRef>* tiers = families.Find(familyId);
    return tiers != nullptr ? *tiers : TArray<FS_BuildTierRef>();
}

TArray<FName> UBuildingCatalogSubsystem::getAllFamilyIds() const{
    TArray<FName> ids;
    families.GetKeys(ids);
    return ids;
}

const TArray<FString>& UBuildingCatalogSubsystem::getTierProblems() const{
    return tierProblems;
}

void UBuildingCatalogSubsystem::resetForTest(){
    pieces.Reset();
    blueprints.Reset();
    duplicateIds.Reset();
    families.Reset();
    tierProblems.Reset();
}

const UDA_BuildingPieceDefinition* UBuildingCatalogSubsystem::getPiece(FName pieceId) const{
    const TObjectPtr<UDA_BuildingPieceDefinition>* found = pieces.Find(pieceId);
    return found != nullptr ? found->Get() : nullptr;
}

const UDA_BlueprintDefinition* UBuildingCatalogSubsystem::getBlueprint(FName blueprintId) const{
    const TObjectPtr<UDA_BlueprintDefinition>* found = blueprints.Find(blueprintId);
    return found != nullptr ? found->Get() : nullptr;
}

const TMap<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& UBuildingCatalogSubsystem::getAllPieces() const{
    return pieces;
}

const TMap<FName, TObjectPtr<UDA_BlueprintDefinition>>& UBuildingCatalogSubsystem::getAllBlueprints() const{
    return blueprints;
}

const TArray<FName>& UBuildingCatalogSubsystem::getDuplicateIds() const{
    return duplicateIds;
}
```

Register the two asset types in `Config/DefaultGame.ini`, under `[/Script/Engine.AssetManagerSettings]` next to the `Recipe` line:

```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="BuildingPiece",AssetBaseClass="/Script/TheAwaken.DA_BuildingPieceDefinition",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Building/Pieces")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
+PrimaryAssetTypesToScan=(PrimaryAssetType="BuildingBlueprint",AssetBaseClass="/Script/TheAwaken.DA_BlueprintDefinition",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Building/Blueprints")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

### BU3.5 — Run-time data checks (`UBFL_BuildingValidation`, Doc B22 3.7, S4-F01/F02, BD30)

The asset's own `IsDataValid` cannot see other assets. These checks need the item catalog, the piece catalog and the recipe catalog, so they run with a world (the dev command `Awaken.Build.Validate` and a test).

`Public/BuildingFramework/BFL_BuildingValidation.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFL_BuildingValidation.generated.h"

class UDA_BlueprintDefinition;

UCLASS()
class THEAWAKEN_API UBFL_BuildingValidation : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Every check below. Returns the number of errors; each is one line in outErrors and in LogAwakenBuilding.
    static int32 validateCatalog(const UObject* worldContext, TArray<FString>& outErrors);
    // 3.9 / B22: every slot of step k rests on the local ground (bottom at z <= tolerance) or touches a slot of a step <= k
    // that does; step 0 must stand on its own (S4-F02).
    static bool checkStepSupport(const UObject* worldContext, const UDA_BlueprintDefinition& blueprint, FString& outProblem);
};
```

`Private/BuildingFramework/BFL_BuildingValidation.cpp`

```cpp
#include "BuildingFramework/BFL_BuildingValidation.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingSupportGraph.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "CraftingFramework/UCraftingRecipeSubsystem.h"
#include "CraftingFramework/UDA_CraftingRecipe.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"

namespace{
    bool isObtainable(const UObject* worldContext, FName itemId){
        if(UBuildingSettings::get()->naturalMaterialItemIds.Contains(itemId)){
            return true;
        }
        const UCraftingRecipeSubsystem* recipes = UCraftingRecipeSubsystem::get(worldContext);
        if(recipes != nullptr){
            for(const TPair<FName, TObjectPtr<UDA_CraftingRecipe>>& recipe : recipes->getAllRecipes()){
                if(recipe.Value != nullptr && recipe.Value->outputItemId == itemId){
                    return true;
                }
            }
        }
        return false;
    }
}

bool UBFL_BuildingValidation::checkStepSupport(const UObject* worldContext, const UDA_BlueprintDefinition& blueprint, FString& outProblem){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(worldContext);
    const UBuildingSettings* settings = UBuildingSettings::get();
    if(catalog == nullptr){
        outProblem = TEXT("no piece catalog");
        return false;
    }
    // The same trial graph as UBuildingSubsystem::checkBlueprintSite (falloff and thresholds apply), on flat ground at
    // z = 0 with nothing else around. Step k may lean only on steps 0..k (3.9; step 0 stands on its own, S4-F02).
    struct FSlotEntry{
        FGuid id;
        FS_BuildingBox box;
        const UDA_BuildingPieceDefinition* piece = nullptr;
    };
    FBuildingSupportGraph trial;
    TArray<FSlotEntry> placed;
    const FTransform identity = FTransform::Identity;
    for(int32 stepIndex = 0; stepIndex < blueprint.steps.Num(); stepIndex++){
        const int32 firstOfStep = placed.Num();
        for(const FS_BlueprintSlot& slot : blueprint.steps[stepIndex].slots){
            const UDA_BuildingPieceDefinition* piece = catalog->getPiece(slot.pieceDefinitionId);
            if(piece == nullptr){
                outProblem = FString::Printf(TEXT("step %d names an unknown piece %s"), stepIndex, *slot.pieceDefinitionId.ToString());
                return false;
            }
            FSlotEntry entry;
            entry.id = FGuid::NewGuid();
            entry.box = FBuildingGeometry::makeBox(blueprint.getSlotWorldTransform(slot, identity, identity), piece->supportBounds);
            entry.piece = piece;
            FS_BuildingSupportNode node;
            node.id = entry.id;
            node.isAnchor = entry.box.getMinZ() <= settings->contactTolerance;   // rests on the local ground (BD35)
            node.providesSupport = piece->providesSupport;
            node.falloff = piece->integrityFalloffPerHop;
            node.collapseThreshold = piece->collapseThreshold;
            trial.addNode(node);
            for(const FSlotEntry& other : placed){
                if(!FBuildingGeometry::intersects(other.box, entry.box, settings->contactTolerance)){
                    continue;
                }
                if(FBuildingGeometry::canSupport(other.box, other.piece->providesSupport, entry.box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(other.id, entry.id);
                }
                if(FBuildingGeometry::canSupport(entry.box, piece->providesSupport, other.box, other.piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(entry.id, other.id);
                }
            }
            placed.Add(entry);
        }
        // Every edge of the step exists before any score is computed, so the slot order inside a step does not matter.
        TArray<FGuid> changed;
        for(int32 index = firstOfStep; index < placed.Num(); index++){
            trial.computeOnAttach(placed[index].id, changed);
        }
        for(int32 index = firstOfStep; index < placed.Num(); index++){
            const FS_BuildingSupportNode* node = trial.find(placed[index].id);
            if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
                outProblem = FString::Printf(TEXT("step %d slot %d would fall: it rests on nothing strong enough built before it (3.9)"), stepIndex, index - firstOfStep);
                return false;
            }
        }
    }
    return true;
}

int32 UBFL_BuildingValidation::validateCatalog(const UObject* worldContext, TArray<FString>& outErrors){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(worldContext);
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(worldContext);
    if(catalog == nullptr || items == nullptr){
        outErrors.Add(TEXT("catalog missing"));
        return outErrors.Num();
    }
    for(const FName& duplicate : catalog->getDuplicateIds()){
        outErrors.Add(FString::Printf(TEXT("duplicate id %s"), *duplicate.ToString()));
    }
    // PROPOSED T-1: the tablet's family rules.
    for(const FString& problem : catalog->getTierProblems()){
        outErrors.Add(problem);
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& entry : catalog->getAllPieces()){
        const UDA_BuildingPieceDefinition* piece = entry.Value;
        for(const FS_BuildMaterialCost& line : piece->materialCost){
            const UDA_ItemDefinition* item = items->getDefinition(line.itemId);
            if(item == nullptr){
                outErrors.Add(FString::Printf(TEXT("piece %s: cost names unknown item %s"), *entry.Key.ToString(), *line.itemId.ToString()));
            }else if(item->isHeavy()){
                outErrors.Add(FString::Printf(TEXT("piece %s: manual cost names heavy item %s (S4-F01: carry-only items go into blueprint sites)"), *entry.Key.ToString(), *line.itemId.ToString()));
            }else if(item->isInstanced()){
                outErrors.Add(FString::Printf(TEXT("piece %s: cost names instanced item %s (costs are stack items)"), *entry.Key.ToString(), *line.itemId.ToString()));
            }
        }
        if(piece->emitsLight && piece->requiresFuel && items->getDefinition(piece->fuelItemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("piece %s: unknown fuel item %s"), *entry.Key.ToString(), *piece->fuelItemId.ToString()));
        }
        // The asset's IsDataValid exists in the editor only; these must also hold in a cooked game.
        if(piece->emitsLight){
            const UClass* actorClass = Cast<UClass>(piece->pieceActorClass.ToSoftObjectPath().TryLoad());
            if(actorClass == nullptr || !actorClass->ImplementsInterface(UBPI_InteractableToggle::StaticClass())){
                outErrors.Add(FString::Printf(TEXT("piece %s: a light needs pieceActorClass = BuildingLightPieceActor (BD18)"), *entry.Key.ToString()));
            }
        }
        if(piece->isClimbable() && (piece->providesSupport || piece->isAnchorCapable)){
            outErrors.Add(FString::Printf(TEXT("piece %s: a climbing piece gives no support and is never an Anchor (3.15)"), *entry.Key.ToString()));
        }
        if(!piece->supportBounds.IsValid){
            outErrors.Add(FString::Printf(TEXT("piece %s: supportBounds is empty (BD3)"), *entry.Key.ToString()));
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_BlueprintDefinition>>& entry : catalog->getAllBlueprints()){
        const UDA_BlueprintDefinition* blueprint = entry.Value;
        for(const FS_BlueprintStep& step : blueprint->steps){
            for(const FS_BlueprintSlot& slot : step.slots){
                if(items->getDefinition(slot.acceptedItemId) == nullptr){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: unknown item %s"), *entry.Key.ToString(), *slot.acceptedItemId.ToString()));
                }else if(!isObtainable(worldContext, slot.acceptedItemId)){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: %s has no obtainable source (B22 3.7, BD30)"), *entry.Key.ToString(), *slot.acceptedItemId.ToString()));
                }
                if(catalog->getPiece(slot.pieceDefinitionId) == nullptr){
                    outErrors.Add(FString::Printf(TEXT("blueprint %s: unknown piece %s"), *entry.Key.ToString(), *slot.pieceDefinitionId.ToString()));
                }
            }
        }
        if(blueprint->isLine){
            const UDA_BuildingPieceDefinition* line = catalog->getPiece(blueprint->lineDefinitionId);
            if(line == nullptr || !line->isTwoPoint()){
                outErrors.Add(FString::Printf(TEXT("blueprint %s: lineDefinitionId must name a TwoPoint piece"), *entry.Key.ToString()));
            }
        }
        FString problem;
        if(!checkStepSupport(worldContext, *blueprint, problem)){
            outErrors.Add(FString::Printf(TEXT("blueprint %s: %s"), *entry.Key.ToString(), *problem));
        }
        if(!blueprint->tabletCategoryTag.IsValid()){
            outErrors.Add(FString::Printf(TEXT("blueprint %s: tabletCategoryTag is empty (T-2)"), *entry.Key.ToString()));
        }
    }
    for(const FString& error : outErrors){
        BUILD_LOG(Error, worldContext, "Data check: %s", *error);
    }
    return outErrors.Num();
}
```

### BU3.6 — Starter content (editor)

Create `/Game/Awaken/Building/Pieces` and `/Game/Awaken/Building/Blueprints`. Engine basic shapes are fine as meshes (as in R01, no FAB assets needed). Save each asset once so `supportBounds` fills in.

| Asset | Key values |
| --- | --- |
| `DA_Piece_WoodFoundation` | pieceId `WoodFoundation`, Foundation, Wood, **Ground**, mesh cube scaled 300×300×40, cost `Stick ×4`, falloff 10, threshold 0, strained 25 |
| `DA_Piece_WoodWall` | `WoodWall`, Wall, Wood, FreeformSurface, mesh 300×20×250, cost `Stick ×3`, falloff 20, threshold 20, strained 40 |
| `DA_Piece_WoodFloor` | `WoodFloor`, Floor, Wood, FreeformSurface, 300×300×20, cost `Stick ×3`, falloff 25, threshold 10 |
| `DA_Piece_StoneWall` | `StoneWall`, Wall, Stone, FreeformSurface, cost `Rock ×4`, falloff 10, threshold 30, `requiredBlueprintTag = Progression.Blueprint.Building.StoneWall` (add the tag to `DefaultGameplayTags.ini`) |
| `DA_Piece_LogBeam` / `DA_Piece_HalfLogBeam` | blueprint slot pieces: **Ground** attachment (the bottom row rests on terrain), falloff 15, threshold 10, `manuallyBuildable` **off** (never in the build list, never placed by hand, BD38), `materialCost` empty (the slot's item is the cost) |
| `DA_Piece_Campfire` | `Campfire`, Decoration, Ground, **emitsLight**, requiresFuel, fuel `Stick`, `fuelBurnDuration 3600`, `fuelSecondsPerItem 1200`, `pieceActorClass = BuildingLightPieceActor` |
| `DA_Piece_Lantern` | `Lantern`, Decoration, FreeformSurface, emitsLight, **requiresFuel off** (Infinite), canHangBelow, `pieceActorClass = BuildingLightPieceActor` |
| `DA_Piece_Ladder` | `Ladder`, **Traversal**, FreeformSurface, climbKind = any data asset for now, `providesSupport` off, `isAnchorCapable` off, anchors (0,0,0) and (0,0,300), climbSpace 60×60×180 |
| `DA_Piece_ClimbingRope` | `ClimbingRope`, Traversal, canHangBelow, length fixed by the mesh (3.15), same flags as the ladder |
| `DA_Piece_Rope` | `Rope`, placementMode **TwoPoint**, maxLineDistance 3000, cost `Stick ×2` (stand-in for a rope item until B09 / R01 add one) |
| `DA_Blueprint_LogShelter` | blueprintId `LogShelter`; step 0: four `Log` slots (pieces `LogBeam`) on the ground; step 1: two `LogHalf` slots resting on them; step 2: two `Log` slots on top. The designer's ordering example of 3.9 in small |

Items: if `LogHalf` / `LogQuarter` do not exist in R01's content yet, duplicate `Log` into `LogHalf` (carry cost 1) and `LogQuarter` (carry cost 1) and add both to `naturalMaterialItemIds` until the axe cut (Doc B11) produces them. **Ask the designer** whether a quarter log is heavy (Appendix C).

### Verify (Section 3)
- `Awaken.Build.Validate` (BU14.1) reports 0 errors on the starter content.
- Turn `providesSupport` on in the ladder asset: *Validate Data* shows the 3.15 error. Turn it off again.
- The log line `Building catalog loaded: 10 pieces, 1 blueprints` appears at game-instance start.

### Handoff
Designers can author pieces and blueprints. R06 owns the `Progression.Blueprint.Building.*` tags (content in `DefaultGameplayTags.ini`).

---

# SECTION 4 — The Registry Carrier, the Building Subsystem Core, the Piece Actor

**Goal:** records on the GameState, the subsystem that indexes them and keeps the support graph, and the replicated actor that is the loaded view of one record.
**Spec:** B01 §2, 3.14, 4.1, 4.2, §12; Doc02 19.1, 19.2, 19.3, 19.7; B01 §16 B01-07 (dormancy).
**Depends on:** Sections 1 to 3.

### Design rules this section enforces

- **Records are the truth; actors are views** (3.14, Doc02 18.1). A record exists on the host only. Every rule that must work while an area is unloaded (support, contents, refunds, save) reads records.
- One **index** answers "what is near this box?". On the host it is filled from records; on a client it is filled from the loaded actors (so the preview can check against them).
- The actor replicates **ids once** (`COND_InitialOnly`) and **durability, score, state and object state** to everyone (`COND_None`, §12), then goes dormant until something changes (B01-07).
- Mesh and every other static value come from the definition through the replicated `definitionId` (§4.2, Doc02 §7). Nothing static is replicated per piece.
- `OwningPlayerID` is informational only (§16: no ownership model).

### Files

```
Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h   (B19 shell: filled)
Private/GameFrameworkClassTable/BuildingRegistryCarrierComponent.cpp
Public/BuildingFramework/BuildingSubsystem.h                        (exists, empty)
Private/BuildingFramework/BuildingSubsystem.cpp                     (exists, empty)
Public/BuildingFramework/BuildingPieceActor.h                       (exists, empty)
Private/BuildingFramework/BuildingPieceActor.cpp                    (exists, empty)
```

### BU4.1 — Fill the carrier (Doc02 19.1, BD1)

`Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h`

```cpp
// Public/GameFrameworkClassTable/BuildingRegistryCarrierComponent.h
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingRegistryCarrierComponent.generated.h"

// Doc02 19.1, B01 3.14: the building registry's carrier on the GameState (shell by Doc B19, filled by the B01 guide).
// The records are host-only state: clients see pieces as replicated actors. Only the material totals of 3.11 replicate.
// UBuildingSubsystem is the API and the logic; nothing else writes these maps.
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UBuildingRegistryCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UBuildingRegistryCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- host only (never replicated, saved by Doc R13 through the subsystem) ----
    UPROPERTY() TMap<FGuid, FS_PieceSaveRecord> pieces;
    UPROPERTY() TMap<FGuid, FS_BlueprintSiteRecord> sites;
    UPROPERTY() TMap<FGuid, FS_LineRecord> lines;
    UPROPERTY() TMap<FGuid, FS_StructureRefundRecord> structures;   // BD37
    UPROPERTY() int64 nextPlacementNumber = 1;

    // Command, host. A placement number is never reused (restore order, Save Point tie-break).
    int64 takePlacementNumber(){
        return nextPlacementNumber++;
    }

    // ---- replicated to everyone (3.11) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildMaterialCost> getRemainingMaterials() const;
    // Command, host.
    void setRemainingMaterials(const TArray<FS_BuildMaterialCost>& totals);
    // Raised on every machine when the totals change (the widget of 3.11 listens).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Building") FD_BuildTotalsChanged onTotalsChanged;

protected:
    UPROPERTY(ReplicatedUsing = OnRep_remainingMaterials) TArray<FS_BuildMaterialCost> remainingMaterials;

    UFUNCTION()
    void OnRep_remainingMaterials();
};
```

`Private/GameFrameworkClassTable/BuildingRegistryCarrierComponent.cpp`

```cpp
// Private/GameFrameworkClassTable/BuildingRegistryCarrierComponent.cpp
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "Net/UnrealNetwork.h"

UBuildingRegistryCarrierComponent::UBuildingRegistryCarrierComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UBuildingRegistryCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UBuildingRegistryCarrierComponent, remainingMaterials);
}

TArray<FS_BuildMaterialCost> UBuildingRegistryCarrierComponent::getRemainingMaterials() const{
    return remainingMaterials;
}

void UBuildingRegistryCarrierComponent::setRemainingMaterials(const TArray<FS_BuildMaterialCost>& totals){
    remainingMaterials = totals;
    onTotalsChanged.Broadcast();   // the host's own widget; clients get OnRep
}

void UBuildingRegistryCarrierComponent::OnRep_remainingMaterials(){
    onTotalsChanged.Broadcast();
}
```

`AAwakenGameState` already creates this component (`buildingRegistryCarrier`) and exposes `getBuildingRegistry()`. No change there in this section. Building itself finds the carrier with `FindComponentByClass` (as R06's save participant does), so it never depends on the class table.

### BU4.2 — `UBuildingSubsystem`: the core

`Public/BuildingFramework/BuildingSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingSupportGraph.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingSubsystem.generated.h"

class ABlueprintSiteActor;
class ABuildingLineActor;
class ABuildingPieceActor;
class APlayerState;
class UBuildingRegistryCarrierComponent;
class UDA_BlueprintDefinition;
class UDA_BuildingPieceDefinition;

// What the placement checks know about one nearby piece: on the host from a record, on a client from a loaded actor.
struct FS_BuildingNeighbour{
    FGuid id;
    FS_BuildingBox box;
    bool providesSupport = true;
    bool canHangBelow = false;
    float score = 0.0f;
};

// B01 4.1: the API and logic of the building registry and the support graph (BD1). One per game world, on every machine:
// the host runs every command; a client uses only the queries and the preview check.
UCLASS()
class THEAWAKEN_API UBuildingSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UBuildingSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ---- queries ----
    bool isServer() const;
    const UDA_BuildingPieceDefinition* getPieceDefinition(FName pieceId) const;
    // Host: the record. Null on a client: records are host-only (BD1).
    const FS_PieceSaveRecord* findPieceRecord(const FGuid& pieceId) const;
    ABuildingPieceActor* findPieceActor(const FGuid& pieceId) const;
    // B01 GetIntegrityScore: the host reads the graph, a client the replicated actor.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") float getIntegrityScore(const FGuid& pieceId) const;
    const FBuildingSupportGraph& getGraph() const;
    int32 getPieceCount() const;
    UBuildingRegistryCarrierComponent* getCarrier() const;
    // The support box of a definition at a transform (BD3).
    static FS_BuildingBox makePieceBox(const UDA_BuildingPieceDefinition& definition, const FTransform& transform);
    // Every piece whose box touches `box` within padding. Host: records; client: loaded actors.
    void gatherNeighbours(const FS_BuildingBox& box, float padding, TArray<FS_BuildingNeighbour>& outNeighbours) const;

    // ---- views (BD25) ----
    // TEMPORARY until Doc02 18.1 streaming exists: every area counts as loaded.
    bool isAreaLoaded(const FVector& location) const;
    ABuildingPieceActor* spawnViewFor(const FS_PieceSaveRecord& record);
    void removeView(const FGuid& pieceId);
    // A client's loaded actor puts its box in the index so the preview sees it (called by the actor).
    void registerClientView(ABuildingPieceActor* actor);
    void unregisterClientView(ABuildingPieceActor* actor);

    // ---- keep-out sources (BD15). An implementer of IBPI_BuildKeepOut registers in BeginPlay, unregisters in EndPlay. ----
    void registerKeepOut(UObject* source);
    void unregisterKeepOut(UObject* source);

    // ---- messages (Doc02 11, 19.2) and cosmetic events (Doc B21) ----
    template<typename MessageType>
    void broadcast(const FGameplayTag& channel, const MessageType& message) const;
    void raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, AActor* instigator) const;

    // ---- small helpers shared by every section ----
    // A pawn, controller or PlayerState becomes its PlayerState. Null for anything else.
    static APlayerState* toPlayerState(const AActor* requester);
    // The informational placer id (Doc R01 character id). Invalid for no player.
    static FGuid getCharacterIdOf(const APlayerState* player);

protected:
    // ---- registry plumbing (host) ----
    FS_PieceSaveRecord* findPieceRecordMutable(const FGuid& pieceId);
    // Carrier + box cache + index + graph node + edges from contact (3.14). No score is computed here.
    void registerPieceRecord(const FS_PieceSaveRecord& record);
    // Carrier + box cache + index. The graph is the caller's business (Section 6).
    void unregisterPieceRecord(const FGuid& pieceId);
    void connectEdges(const FGuid& pieceId);
    FS_BuildingSupportNode makeNode(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition) const;
    // Pushes the graph's score, and the state that follows from it, to the loaded actor.
    void syncIntegrityToActor(const FGuid& pieceId);
    E_PieceIntegrityState stateForScore(const UDA_BuildingPieceDefinition& definition, float score) const;

    // ---- the index ----
    FIntVector cellOf(const FVector& location) const;
    void addToIndex(const FGuid& id, const FS_BuildingBox& box);
    void removeFromIndex(const FGuid& id);
    void queryIndex(const FBox& bounds, TArray<FGuid>& outIds) const;

    FBuildingSupportGraph graph;
    TMap<FGuid, FS_BuildingBox> pieceBoxes;
    TMap<FGuid, TArray<FIntVector>> indexCellsOf;
    TMap<FIntVector, TArray<FGuid>> index;
    TMap<FGuid, TWeakObjectPtr<ABuildingPieceActor>> pieceViews;
    TArray<TWeakObjectPtr<UObject>> keepOutSources;
    UPROPERTY() mutable TObjectPtr<UBuildingRegistryCarrierComponent> fallbackCarrier;
    mutable TWeakObjectPtr<UBuildingRegistryCarrierComponent> cachedCarrier;
};

template<typename MessageType>
void UBuildingSubsystem::broadcast(const FGameplayTag& channel, const MessageType& message) const{
    UWorld* world = GetWorld();
    // Never call HasInstance without a world: it asserts (the integration crash in IMPLEMENTATION_STATUS.md).
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}
```

`Private/BuildingFramework/BuildingSubsystem.cpp`

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CraftingFramework/UCraftingStationComponent.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UContainerComponent.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "SaveFramework/SavePoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UBuildingSubsystem* UBuildingSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UBuildingSubsystem>() : nullptr;
}

bool UBuildingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBuildingSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    BUILD_LOG(Log, this, "Building framework started");
}

void UBuildingSubsystem::Deinitialize(){
    graph.reset();
    pieceBoxes.Reset();
    index.Reset();
    indexCellsOf.Reset();
    pieceViews.Reset();
    keepOutSources.Reset();
    Super::Deinitialize();
}

bool UBuildingSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

UBuildingRegistryCarrierComponent* UBuildingSubsystem::getCarrier() const{
    if(cachedCarrier.IsValid()){
        return cachedCarrier.Get();
    }
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    UBuildingRegistryCarrierComponent* carrier = gameState != nullptr ? gameState->FindComponentByClass<UBuildingRegistryCarrierComponent>() : nullptr;
    if(carrier == nullptr){
        if(gameState == nullptr && (world == nullptr || !world->HasBegunPlay())){
            return nullptr;   // too early: the real GameState is not spawned yet. Never split the records over two carriers.
        }
        // Automation worlds have no AAwakenGameState: keep the records in a private carrier (BD1). It does not replicate.
        if(fallbackCarrier == nullptr){
            fallbackCarrier = NewObject<UBuildingRegistryCarrierComponent>(const_cast<UBuildingSubsystem*>(this));
        }
        return fallbackCarrier;
    }
    cachedCarrier = carrier;
    return carrier;
}

const UDA_BuildingPieceDefinition* UBuildingSubsystem::getPieceDefinition(FName pieceId) const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getPiece(pieceId) : nullptr;
}

const FS_PieceSaveRecord* UBuildingSubsystem::findPieceRecord(const FGuid& pieceId) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->pieces.Find(pieceId) : nullptr;
}

FS_PieceSaveRecord* UBuildingSubsystem::findPieceRecordMutable(const FGuid& pieceId){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->pieces.Find(pieceId) : nullptr;
}

ABuildingPieceActor* UBuildingSubsystem::findPieceActor(const FGuid& pieceId) const{
    const TWeakObjectPtr<ABuildingPieceActor>* found = pieceViews.Find(pieceId);
    return found != nullptr ? found->Get() : nullptr;
}

float UBuildingSubsystem::getIntegrityScore(const FGuid& pieceId) const{
    if(isServer()){
        const FS_BuildingSupportNode* node = graph.find(pieceId);
        return node != nullptr ? node->score : 0.0f;
    }
    const ABuildingPieceActor* actor = findPieceActor(pieceId);
    return actor != nullptr ? IBPI_StructuralNode::Execute_getIntegrityScore(actor) : 0.0f;
}

const FBuildingSupportGraph& UBuildingSubsystem::getGraph() const{
    return graph;
}

int32 UBuildingSubsystem::getPieceCount() const{
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    return carrier != nullptr ? carrier->pieces.Num() : 0;
}

FS_BuildingBox UBuildingSubsystem::makePieceBox(const UDA_BuildingPieceDefinition& definition, const FTransform& transform){
    return FBuildingGeometry::makeBox(transform, definition.supportBounds);
}

// ---------------------------------------------------------------- index

FIntVector UBuildingSubsystem::cellOf(const FVector& location) const{
    const float cellSize = UBuildingSettings::get()->indexCellSize;
    return FIntVector(FMath::FloorToInt32(location.X / cellSize), FMath::FloorToInt32(location.Y / cellSize), FMath::FloorToInt32(location.Z / cellSize));
}

void UBuildingSubsystem::addToIndex(const FGuid& id, const FS_BuildingBox& box){
    removeFromIndex(id);
    const FBox bounds = box.getAxisAlignedBounds();
    const FIntVector minCell = cellOf(bounds.Min);
    const FIntVector maxCell = cellOf(bounds.Max);
    TArray<FIntVector>& cells = indexCellsOf.Add(id);
    for(int32 x = minCell.X; x <= maxCell.X; x++){
        for(int32 y = minCell.Y; y <= maxCell.Y; y++){
            for(int32 z = minCell.Z; z <= maxCell.Z; z++){
                const FIntVector cell(x, y, z);
                index.FindOrAdd(cell).AddUnique(id);
                cells.Add(cell);
            }
        }
    }
    pieceBoxes.Add(id, box);
}

void UBuildingSubsystem::removeFromIndex(const FGuid& id){
    const TArray<FIntVector>* cells = indexCellsOf.Find(id);
    if(cells != nullptr){
        for(const FIntVector& cell : *cells){
            if(TArray<FGuid>* ids = index.Find(cell)){
                ids->Remove(id);
                if(ids->Num() == 0){
                    index.Remove(cell);
                }
            }
        }
        indexCellsOf.Remove(id);
    }
    pieceBoxes.Remove(id);
}

void UBuildingSubsystem::queryIndex(const FBox& bounds, TArray<FGuid>& outIds) const{
    const FIntVector minCell = cellOf(bounds.Min);
    const FIntVector maxCell = cellOf(bounds.Max);
    for(int32 x = minCell.X; x <= maxCell.X; x++){
        for(int32 y = minCell.Y; y <= maxCell.Y; y++){
            for(int32 z = minCell.Z; z <= maxCell.Z; z++){
                if(const TArray<FGuid>* ids = index.Find(FIntVector(x, y, z))){
                    for(const FGuid& id : *ids){
                        outIds.AddUnique(id);
                    }
                }
            }
        }
    }
}

void UBuildingSubsystem::gatherNeighbours(const FS_BuildingBox& box, float padding, TArray<FS_BuildingNeighbour>& outNeighbours) const{
    TArray<FGuid> candidates;
    queryIndex(box.getAxisAlignedBounds().ExpandBy(padding), candidates);
    const bool onServer = isServer();
    for(const FGuid& id : candidates){
        const FS_BuildingBox* otherBox = pieceBoxes.Find(id);
        if(otherBox == nullptr || !FBuildingGeometry::intersects(box, *otherBox, padding)){
            continue;
        }
        const UDA_BuildingPieceDefinition* definition = nullptr;
        if(onServer){
            const FS_PieceSaveRecord* record = findPieceRecord(id);
            definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
        }else if(const ABuildingPieceActor* actor = findPieceActor(id)){
            definition = actor->findDefinition();
        }
        if(definition == nullptr){
            continue;
        }
        FS_BuildingNeighbour neighbour;
        neighbour.id = id;
        neighbour.box = *otherBox;
        neighbour.providesSupport = definition->providesSupport;
        neighbour.canHangBelow = definition->canHangBelow;
        neighbour.score = getIntegrityScore(id);
        outNeighbours.Add(neighbour);
    }
}

// ---------------------------------------------------------------- records and graph (host)

FS_BuildingSupportNode UBuildingSubsystem::makeNode(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition) const{
    FS_BuildingSupportNode node;
    node.id = record.pieceId;
    node.isAnchor = record.isAnchor || record.restsOnGround;   // BD35: resting on terrain means fully supported (3.12)
    node.providesSupport = definition.providesSupport;
    node.falloff = definition.integrityFalloffPerHop;
    node.collapseThreshold = definition.collapseThreshold;
    return node;
}

void UBuildingSubsystem::registerPieceRecord(const FS_PieceSaveRecord& record){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(definition == nullptr || carrier == nullptr){
        BUILD_LOG(Warning, this, "Piece %s skipped: unknown definition %s", *record.pieceId.ToString(), *record.definitionId.ToString());
        return;
    }
    carrier->pieces.Add(record.pieceId, record);
    addToIndex(record.pieceId, makePieceBox(*definition, record.transform));
    graph.addNode(makeNode(record, *definition));
    connectEdges(record.pieceId);
}

void UBuildingSubsystem::unregisterPieceRecord(const FGuid& pieceId){
    if(UBuildingRegistryCarrierComponent* carrier = getCarrier()){
        carrier->pieces.Remove(pieceId);
    }
    removeFromIndex(pieceId);
}

void UBuildingSubsystem::connectEdges(const FGuid& pieceId){
    const FS_BuildingBox* box = pieceBoxes.Find(pieceId);
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(box == nullptr || definition == nullptr){
        return;
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(*box, settings->contactTolerance, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(neighbour.id == pieceId){
            continue;
        }
        if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, *box, definition->canHangBelow, settings->supportVerticalTolerance)){
            graph.addEdge(neighbour.id, pieceId);
        }
        if(FBuildingGeometry::canSupport(*box, definition->providesSupport, neighbour.box, neighbour.canHangBelow, settings->supportVerticalTolerance)){
            graph.addEdge(pieceId, neighbour.id);
        }
    }
}

E_PieceIntegrityState UBuildingSubsystem::stateForScore(const UDA_BuildingPieceDefinition& definition, float score) const{
    return score < definition.strainedThreshold ? E_PieceIntegrityState::Strained : E_PieceIntegrityState::Stable;
}

void UBuildingSubsystem::syncIntegrityToActor(const FGuid& pieceId){
    ABuildingPieceActor* actor = findPieceActor(pieceId);
    const FS_BuildingSupportNode* node = graph.find(pieceId);
    const UDA_BuildingPieceDefinition* definition = actor != nullptr ? actor->findDefinition() : nullptr;
    if(actor == nullptr || node == nullptr || definition == nullptr){
        return;
    }
    actor->setIntegrity(node->score, stateForScore(*definition, node->score));
}

// ---------------------------------------------------------------- views

bool UBuildingSubsystem::isAreaLoaded(const FVector& location) const{
    return true;   // TEMPORARY (BD25): replace with the World Partition query of Doc02 18.1 when it exists
}

ABuildingPieceActor* UBuildingSubsystem::spawnViewFor(const FS_PieceSaveRecord& record){
    UWorld* world = GetWorld();
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    if(world == nullptr || definition == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return nullptr;
    }
    removeView(record.pieceId);
    UClass* actorClass = definition->pieceActorClass.LoadSynchronous();
    if(actorClass == nullptr){
        actorClass = ABuildingPieceActor::StaticClass();
    }
    ABuildingPieceActor* actor = world->SpawnActorDeferred<ABuildingPieceActor>(actorClass, record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    const FS_BuildingSupportNode* node = graph.find(record.pieceId);
    const float score = node != nullptr ? node->score : 0.0f;
    actor->initializeFromRecord(record, score, stateForScore(*definition, score));
    // BD13: a container's contents are found again by the piece id (Doc02 19.3 kind 2), so set it before its BeginPlay.
    if(UContainerComponent* container = actor->FindComponentByClass<UContainerComponent>()){
        container->containerId = record.pieceId;
    }
    actor->FinishSpawning(record.transform);
    if(UCraftingStationComponent* station = UCraftingStationComponent::findOn(actor)){
        station->setStationId(record.pieceId);   // Doc R02: "Building's id is kept"
    }
    if(UClass* companionClass = definition->companionActorClass.LoadSynchronous()){
        AActor* companion = world->SpawnActorDeferred<AActor>(companionClass, record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(ASavePoint* savePoint = Cast<ASavePoint>(companion)){
            savePoint->savePointId = record.pieceId;           // Doc R13: "read from the Building record"
            savePoint->placementOrder = record.placementNumber;
        }
        if(companion != nullptr){
            companion->FinishSpawning(record.transform);
            companion->AttachToActor(actor, FAttachmentTransformRules::KeepWorldTransform);
            actor->setCompanion(companion);
        }
    }
    pieceViews.Add(record.pieceId, actor);
    return actor;
}

void UBuildingSubsystem::removeView(const FGuid& pieceId){
    TWeakObjectPtr<ABuildingPieceActor> actor;
    if(pieceViews.RemoveAndCopyValue(pieceId, actor) && actor.IsValid()){
        actor->Destroy();
    }
}

void UBuildingSubsystem::registerClientView(ABuildingPieceActor* actor){
    const UDA_BuildingPieceDefinition* definition = actor != nullptr ? actor->findDefinition() : nullptr;
    if(definition == nullptr || isServer()){
        return;   // the host indexes records, never actors
    }
    pieceViews.Add(actor->getPieceId(), actor);
    addToIndex(actor->getPieceId(), makePieceBox(*definition, actor->GetActorTransform()));
}

void UBuildingSubsystem::unregisterClientView(ABuildingPieceActor* actor){
    if(actor == nullptr || isServer()){
        return;
    }
    pieceViews.Remove(actor->getPieceId());
    removeFromIndex(actor->getPieceId());
}

// ---------------------------------------------------------------- keep-out, messages, helpers

void UBuildingSubsystem::registerKeepOut(UObject* source){
    keepOutSources.AddUnique(source);
}

void UBuildingSubsystem::unregisterKeepOut(UObject* source){
    keepOutSources.Remove(source);
}

void UBuildingSubsystem::raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, AActor* instigator) const{
    // B21's own raise function (no IBPI_CosmeticEventSink exists, as for R05, B07 and R02). Raised on the host only.
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
    if(cosmetics == nullptr || !eventTag.IsValid()){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = eventTag;
    event.location = location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    event.magnitude = 1.0f;
    cosmetics->raiseCosmeticEvent(event);
}

APlayerState* UBuildingSubsystem::toPlayerState(const AActor* requester){
    if(requester == nullptr){
        return nullptr;
    }
    if(const APlayerState* player = Cast<APlayerState>(requester)){
        return const_cast<APlayerState*>(player);
    }
    if(const APawn* pawn = Cast<APawn>(requester)){
        return pawn->GetPlayerState();
    }
    if(const AController* controller = Cast<AController>(requester)){
        return controller->PlayerState;
    }
    return nullptr;
}

FGuid UBuildingSubsystem::getCharacterIdOf(const APlayerState* player){
    const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
    return inventory != nullptr ? inventory->getCharacterId() : FGuid();
}
```

### BU4.3 — `ABuildingPieceActor` (B01 4.2)

`Public/BuildingFramework/BuildingPieceActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagAssetInterface.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"
#include "BuildingFramework/03Interfaces/BPI_BuildKeepOut.h"
#include "BuildingFramework/03Interfaces/BPI_StructuralNode.h"
#include "BuildingPieceActor.generated.h"

class UDA_BuildingPieceDefinition;
class UStaticMeshComponent;

// B01 4.2: the physical, replicated view of one placed piece. The record in the carrier is the truth (3.14); this actor only
// exists while the area is loaded. Blueprint subclasses add behaviour (a station, a container, a door) but never state that
// must survive an unload: that goes into the record (objectState, BD28).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingPieceActor : public AActor, public IBPI_Buildable, public IBPI_StructuralNode, public IBPI_BuildKeepOut, public IGameplayTagAssetInterface{
    GENERATED_BODY()

public:
    ABuildingPieceActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- setup: host, between SpawnActorDeferred and FinishSpawning ----
    virtual void initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state);
    void setCompanion(AActor* companion);

    // ---- queries (every machine) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getPieceId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") E_PieceIntegrityState getIntegrityState() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") int32 getObjectState() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool isCollapsing() const;
    const UDA_BuildingPieceDefinition* findDefinition() const;
    FS_BuildingBox getSupportBox() const;

    // ---- IBPI_Buildable (6.1) ----
    virtual E_BuildPieceCategory getPieceCategory_Implementation() const override;
    virtual const UDA_BuildingPieceDefinition* getDefinition_Implementation() const override;
    virtual float getCurrentDurability_Implementation() const override;
    virtual void applyDamage_Implementation(float amount, FGameplayTag sourceTag) override;

    // ---- IBPI_StructuralNode (6.2). The graph lives on the host: a client answers only score and Anchor. ----
    virtual TArray<FGuid> getSupportedBy_Implementation() const override;
    virtual TArray<FGuid> getSupporting_Implementation() const override;
    virtual bool isAnchor_Implementation() const override;
    virtual float getIntegrityScore_Implementation() const override;

    // ---- IBPI_BuildKeepOut (BD15): from the definition's keepOutExtent ----
    virtual bool isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const override;

    // ---- IGameplayTagAssetInterface: category, Building.Flag.PlayerBase, state (§7, §1.2) ----
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

    // ---- host, called by UBuildingSubsystem ----
    void setIntegrity(float score, E_PieceIntegrityState state);
    void setDurability(float value);
    // Doc B11 doors, windows, fences, furniture (BD28). Host. Written into the record so it survives an unload and a save.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void setObjectState(int32 newState);

    // ---- use registry (BD12). Host. Any framework that occupies or fills the piece calls these. ----
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void registerUse(FGameplayTag useTag, AActor* user);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void unregisterUse(FGameplayTag useTag, AActor* user);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void setHolding(FGameplayTag holdTag, bool isHolding);
    // Section 7 adds the built-in checks (locks, stations, containers).
    virtual bool findUse(FGameplayTag& outUseTag) const;
    virtual bool holdsItems() const;

    // Blueprint hooks for presentation (a door swinging, a cracked material).
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onObjectStateChanged(int32 newState);
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onIntegrityStateChanged(E_PieceIntegrityState newState);

protected:
    void applyDefinitionLook();
    void wakeForChange();
    void goDormant();

    UFUNCTION()
    void OnRep_currentDurability();
    UFUNCTION()
    void OnRep_integrityState(E_PieceIntegrityState previousState);
    UFUNCTION()
    void OnRep_objectState();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;

    // ---- replicated once (COND_InitialOnly) ----
    UPROPERTY(Replicated) FGuid pieceId;
    UPROPERTY(Replicated) FName definitionId;
    // Informational only (§16).
    UPROPERTY(Replicated) FGuid owningPlayerId;
    UPROPERTY(Replicated) FGuid attachedParentPieceId;
    UPROPERTY(Replicated) bool isAnchorPiece = false;
    // Server world time when this view was spawned (BD27). At a restore nobody is connected yet, so no client ever raises a stale message.
    UPROPERTY(Replicated) double placedServerSeconds = 0.0;

    // ---- replicated to everyone (COND_None, §12) ----
    UPROPERTY(ReplicatedUsing = OnRep_currentDurability) float currentDurability = 0.0f;
    // D8 (FIX-13, OPT-BLD-003): the score stays on the host. Guests get integrityState only; the build preview asks the host for scores.
    UPROPERTY() float currentIntegrityScore = 0.0f;
    UPROPERTY(ReplicatedUsing = OnRep_integrityState) E_PieceIntegrityState integrityState = E_PieceIntegrityState::Stable;
    UPROPERTY(ReplicatedUsing = OnRep_objectState) int32 objectState = 0;

    // ---- host only ----
    UPROPERTY() TArray<FS_PieceUse> uses;
    TSet<FGameplayTag> holdingTags;
    TWeakObjectPtr<AActor> companionActor;
    FTimerHandle dormancyTimer;
    mutable TWeakObjectPtr<const UDA_BuildingPieceDefinition> cachedDefinition;
};
```

`Private/BuildingFramework/BuildingPieceActor.cpp`

```cpp
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ABuildingPieceActor::ABuildingPieceActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);   // a placed piece never moves; its debris is a separate actor (BD19)
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetMobility(EComponentMobility::Movable);   // spawned at run time (so not Static); it never moves while placed
}

void ABuildingPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, pieceId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, owningPlayerId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, attachedParentPieceId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, isAnchorPiece, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingPieceActor, placedServerSeconds, COND_InitialOnly);
    DOREPLIFETIME(ABuildingPieceActor, currentDurability);
    DOREPLIFETIME(ABuildingPieceActor, integrityState);
    DOREPLIFETIME(ABuildingPieceActor, objectState);
}

void ABuildingPieceActor::initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state){
    pieceId = record.pieceId;
    definitionId = record.definitionId;
    owningPlayerId = record.owningPlayerId;
    attachedParentPieceId = record.parentPieceId;
    isAnchorPiece = record.isAnchor;
    currentDurability = record.currentDurability;
    currentIntegrityScore = integrityScore;
    integrityState = state;
    objectState = record.objectState;
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    placedServerSeconds = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
}

void ABuildingPieceActor::setCompanion(AActor* companion){
    companionActor = companion;
}

void ABuildingPieceActor::BeginPlay(){
    Super::BeginPlay();
    applyDefinitionLook();
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(building != nullptr && definition != nullptr && !definition->keepOutExtent.IsNearlyZero()){
        building->registerKeepOut(this);   // on every machine, so the client's preview is red there too
    }
    if(HasAuthority()){
        goDormant();
        return;
    }
    if(building != nullptr){
        building->registerClientView(this);
        // BD27: "Changes to placed pieces are raised locally from replicated state" (A89), but a late joiner gets no dust puff per wall.
        const AGameStateBase* gameState = GetWorld()->GetGameState();
        const double now = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
        if(placedServerSeconds > 0.0 && now - placedServerSeconds <= UBuildingSettings::get()->placedMessageFreshSeconds){
            FS_BuildPieceMessage message;
            message.pieceId = pieceId;
            message.definitionId = definitionId;
            message.owningPlayerId = owningPlayerId;
            message.location = GetActorLocation();
            building->broadcast(T_Building_Piece_Placed, message);
        }
    }
}

void ABuildingPieceActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->unregisterClientView(this);
        building->unregisterKeepOut(this);
    }
    if(HasAuthority() && companionActor.IsValid()){
        companionActor->Destroy();
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(dormancyTimer);
    }
    Super::EndPlay(EndPlayReason);
}

void ABuildingPieceActor::applyDefinitionLook(){
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr){
        BUILD_LOG(Warning, this, "Piece actor %s has unknown definition %s", *GetName(), *definitionId.ToString());
        return;
    }
    if(UStaticMesh* loadedMesh = definition->mesh.LoadSynchronous()){
        mesh->SetStaticMesh(loadedMesh);
    }
    if(!isCollapsing()){
        mesh->SetCollisionProfileName(UBuildingSettings::get()->placedCollisionProfile);
    }
}

const UDA_BuildingPieceDefinition* ABuildingPieceActor::findDefinition() const{
    if(!cachedDefinition.IsValid()){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        cachedDefinition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    }
    return cachedDefinition.Get();
}

FS_BuildingBox ABuildingPieceActor::getSupportBox() const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    return definition != nullptr ? UBuildingSubsystem::makePieceBox(*definition, GetActorTransform()) : FS_BuildingBox();
}

FGuid ABuildingPieceActor::getPieceId() const{
    return pieceId;
}

FName ABuildingPieceActor::getDefinitionId() const{
    return definitionId;
}

E_PieceIntegrityState ABuildingPieceActor::getIntegrityState() const{
    return integrityState;
}

int32 ABuildingPieceActor::getObjectState() const{
    return objectState;
}

bool ABuildingPieceActor::isCollapsing() const{
    return integrityState == E_PieceIntegrityState::Collapsing || integrityState == E_PieceIntegrityState::Collapsed;
}

// ---------------------------------------------------------------- interfaces

E_BuildPieceCategory ABuildingPieceActor::getPieceCategory_Implementation() const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    return definition != nullptr ? definition->pieceCategory : E_BuildPieceCategory::Decoration;
}

const UDA_BuildingPieceDefinition* ABuildingPieceActor::getDefinition_Implementation() const{
    return findDefinition();
}

float ABuildingPieceActor::getCurrentDurability_Implementation() const{
    return currentDurability;
}

void ABuildingPieceActor::applyDamage_Implementation(float amount, FGameplayTag sourceTag){
    // Section 6 implements UBuildingSubsystem::damagePiece. Until then a hit does nothing.
}

TArray<FGuid> ABuildingPieceActor::getSupportedBy_Implementation() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_BuildingSupportNode* node = building != nullptr ? building->getGraph().find(pieceId) : nullptr;
    return node != nullptr ? node->supporters : TArray<FGuid>();
}

TArray<FGuid> ABuildingPieceActor::getSupporting_Implementation() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_BuildingSupportNode* node = building != nullptr ? building->getGraph().find(pieceId) : nullptr;
    return node != nullptr ? node->supported : TArray<FGuid>();
}

bool ABuildingPieceActor::isAnchor_Implementation() const{
    return isAnchorPiece;
}

float ABuildingPieceActor::getIntegrityScore_Implementation() const{
    return currentIntegrityScore;
}

bool ABuildingPieceActor::isBoxKeptOut_Implementation(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr || definition->keepOutExtent.IsNearlyZero()){
        return false;
    }
    FS_BuildingBox keepOut;
    keepOut.center = GetActorLocation();
    keepOut.extent = definition->keepOutExtent;
    keepOut.yawDegrees = GetActorRotation().Yaw;
    FS_BuildingBox query;
    query.center = boxCenter;
    query.extent = boxExtent;
    query.yawDegrees = boxYawDegrees;
    return FBuildingGeometry::intersects(keepOut, query, 0.0f);
}

void ABuildingPieceActor::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr){
        TagContainer.AddTag(definition->getCategoryTag());
        if(definition->countsAsPlayerBase){
            TagContainer.AddTag(T_Building_Flag_PlayerBase);   // read generically by Doc B12 (§1.2, §16: one player side)
        }
    }
    switch(integrityState){
        case E_PieceIntegrityState::Stable:
            TagContainer.AddTag(T_Building_State_Placed);
            break;
        case E_PieceIntegrityState::Strained:
            TagContainer.AddTag(T_Building_State_Strained);
            break;
        case E_PieceIntegrityState::Collapsing:
            TagContainer.AddTag(T_Building_State_Collapsing);
            break;
        case E_PieceIntegrityState::Collapsed:
            TagContainer.AddTag(T_Building_State_Collapsed);
            break;
    }
}

// ---------------------------------------------------------------- host updates

void ABuildingPieceActor::wakeForChange(){
    FlushNetDormancy();   // B01-07: dormant until durability or state changes
    goDormant();
}

void ABuildingPieceActor::goDormant(){
    // A short delay first, so the change reaches every client before the channel sleeps again.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(dormancyTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
            SetNetDormancy(DORM_DormantAll);
        }), 2.0f, false);
    }
}

void ABuildingPieceActor::setIntegrity(float score, E_PieceIntegrityState state){
    if(FMath::IsNearlyEqual(score, currentIntegrityScore) && state == integrityState){
        return;
    }
    wakeForChange();
    const E_PieceIntegrityState previous = integrityState;
    currentIntegrityScore = score;
    integrityState = state;
    if(previous != state){
        onIntegrityStateChanged(state);   // the host's own presentation; clients get OnRep
    }
}

void ABuildingPieceActor::setDurability(float value){
    if(FMath::IsNearlyEqual(value, currentDurability)){
        return;
    }
    wakeForChange();
    currentDurability = value;
}

void ABuildingPieceActor::setObjectState(int32 newState){
    if(!HasAuthority() || newState == objectState){
        return;
    }
    wakeForChange();
    objectState = newState;
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->writeObjectState(pieceId, newState);   // header addition below
    }
    onObjectStateChanged(newState);
}

void ABuildingPieceActor::OnRep_currentDurability(){
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building != nullptr && definition != nullptr){
        FS_BuildDurabilityMessage message;
        message.pieceId = pieceId;
        message.newDurability = currentDurability;
        message.maxDurability = definition->maxDurability;
        building->broadcast(T_Building_Piece_DurabilityChanged, message);   // local on every machine (Doc02 19.2)
    }
}

void ABuildingPieceActor::OnRep_integrityState(E_PieceIntegrityState previousState){
    onIntegrityStateChanged(integrityState);
}

void ABuildingPieceActor::OnRep_objectState(){
    onObjectStateChanged(objectState);
}

// ---------------------------------------------------------------- use registry (BD12)

void ABuildingPieceActor::registerUse(FGameplayTag useTag, AActor* user){
    if(!HasAuthority() || !useTag.IsValid()){
        return;
    }
    uses.RemoveAll([](const FS_PieceUse& use){
        return !use.user.IsValid();
    });
    FS_PieceUse use;
    use.useTag = useTag;
    use.user = user;
    uses.Add(use);
}

void ABuildingPieceActor::unregisterUse(FGameplayTag useTag, AActor* user){
    uses.RemoveAll([&useTag, user](const FS_PieceUse& use){
        return !use.user.IsValid() || (use.useTag == useTag && use.user.Get() == user);
    });
}

void ABuildingPieceActor::setHolding(FGameplayTag holdTag, bool isHolding){
    if(isHolding){
        holdingTags.Add(holdTag);
    }else{
        holdingTags.Remove(holdTag);
    }
}

bool ABuildingPieceActor::findUse(FGameplayTag& outUseTag) const{
    for(const FS_PieceUse& use : uses){
        if(use.user.IsValid()){
            outUseTag = use.useTag;
            return true;
        }
    }
    return false;
}

bool ABuildingPieceActor::holdsItems() const{
    return holdingTags.Num() > 0;
}
```

**Header additions** to `UBuildingSubsystem` (public), and the body in `BuildingSubsystem.cpp`:

```cpp
    // BD28: the door / window / fence / furniture state into the record. Host.
    void writeObjectState(const FGuid& pieceId, int32 newState);
```

```cpp
void UBuildingSubsystem::writeObjectState(const FGuid& pieceId, int32 newState){
    if(FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId)){
        record->objectState = newState;
    }
}
```

### Verify (Section 4)
- Build clean. Start PIE: `LogAwakenBuilding: [Host] Building framework started` once per world.
- In the editor's *World Outliner* of a PIE session the GameState shows `BuildingRegistryCarrier` (it was there already).

### Handoff
The registry, the index and the actor exist; nothing creates a piece yet. Doc B12 can already read `Building.Flag.PlayerBase` through `IGameplayTagAssetInterface`.

---

# SECTION 5 — Placement: Checks, Cost, the Request

**Goal:** `canPlaceAt` (the preview, any machine) and `requestPlacePiece` (the host), with the fixed check order of 10.1 and no partial application.
**Spec:** B01 3.1, 3.2 (ice), 3.4, 3.5, 3.15 (climb space), 10.1 (steps 0 to 5, A107/A111 keep-out), §16 (first valid placement wins); Doc02 §6, 19.6.
**Depends on:** Section 4.

### The check order (first failure wins, nothing spent before the last step)

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | Player: not Downed/Restrained/in a scene (R01's gate, BU12), has a bag, the target within `placeRange` of the **host's** eye, clear line of sight | `Interaction.FailReason.NotAllowedInState`, `.OutOfRange`, `.NoLineOfSight` |
| 1 | Blueprint unlocked (3.5) | `Building.FailReason.BlueprintLocked` |
| 2 | Materials: hands first, then bag, the bag only for non-heavy items (3.4) | `Building.FailReason.InsufficientMaterials` |
| 3 | Overlap with pieces, sites, pawns and movable objects; with static level geometry only for FreeformSurface pieces (BD31); keep-out (BD15) | `Building.FailReason.Overlapping`, `.KeepOut` |
| 4 | Support: rests on terrain/rock or touches a piece that can hold it (3.1, BD5); a Ground piece on ice is refused (3.2); predicted score above the threshold (BD7); climb space (3.15) | `Building.FailReason.NoValidSupport`, `.NoClimbSpace` |
| 5 | Deduct (last), create the record, spawn, attach pass, `Building.Piece.Placed` | — |

Two players placing in the same spot: the host handles requests one at a time, so the second request fails step 3 and spends nothing (§16, "first valid wins"). The defensive fallback of §16 is in `consumeMaterials`.

### BU5.1 — Settings additions (`UBuildingSettings`, header)

```cpp
    // Doc02 19.6: a trace from the host's eye may hit something this close to the target and still count as a clear line
    // (the surface the piece rests on, the piece being demolished).
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float lineOfSightAllowance = 40.0f;
    // BD36: besides landscape, only actors or components with this tag are ground (terrain meshes, rocks).
    UPROPERTY(Config, EditAnywhere, Category = "Geometry") FName groundTag = TEXT("BuildingGround");
```

### BU5.2 — Header additions to `UBuildingSubsystem` (public)

First two plain structs, **above** the `UCLASS` in `BuildingSubsystem.h` (at namespace scope, so they can be default arguments on every compiler: Clang refuses a nested struct with member initialisers as a default argument inside its own enclosing class):

```cpp
// What a check may skip: dev commands and tests only.
struct FS_BuildCheckOptions{
    bool skipPlayerChecks = false;
    bool skipUnlock = false;
    bool skipCost = false;
};

// What probeGround found under a box (3.2).
struct FS_GroundContact{
    // Real ground: landscape, or an actor or component tagged UBuildingSettings::groundTag (terrain, rock).
    bool touchesGround = false;
    // Frozen water: never ground (Doc B14 3.7).
    bool touchesIce = false;
};
```

Then, inside the class:

```cpp
    // ---- B01 4.1 / 10.1 placement (Section 5) ----
    // B01 CanPlaceAt: the full check without spawning. The preview calls it on the owning client (not authoritative);
    // requestPlacePiece runs it again on the host.
    FS_BuildValidationResult canPlaceAt(APlayerState* player, const FS_BuildPlacementRequest& request) const;
    // B01 RequestPlacePiece. Host. On success outPieceId is the new piece (or, in two-point mode, the new line).
    FS_BuildValidationResult requestPlacePiece(APlayerState* player, const FS_BuildPlacementRequest& request, FGuid& outPieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    FS_BuildValidationResult validatePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options) const;

    // ---- shared checks, reused by demolition, repair, blueprints, lines and lights ----
    // Doc02 19.6 / BD4: yaw only, scale 1. Every transform a client sends goes through this.
    static FTransform sanitiseTransform(const FTransform& transform);
    // Step 0 (Doc02 19.6). targetActor (optional) is ignored by the line-of-sight trace. Empty tag = allowed.
    FGameplayTag checkPlayer(APlayerState* player, const FVector& target, float range, bool requiresBag, const AActor* targetActor) const;
    // 3.5 through Doc R06 (BD14). Empty tag = always unlocked.
    bool isUnlocked(const FGameplayTag& blueprintTag) const;
    // 3.4: carried units first, then the bag, the bag only for non-heavy items.
    int32 countAvailable(APlayerState* player, FName itemId) const;
    bool hasMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost) const;
    // Host. Hands first, then bag. Call only after hasMaterials passed in the same frame.
    void consumeMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost);
    // Step 3 for one box. ignoreActors are left out of the world test.
    FGameplayTag checkOverlap(const FS_BuildingBox& box, bool mayTouchStaticGround, const TArray<const AActor*>& ignoreActors) const;
    FGameplayTag checkKeepOut(const FS_BuildingBox& box) const;
    // Step 4 for one box: fills isAnchor, supporters, supported, predictedIntegrity, resolvedParentPieceId.
    FGameplayTag checkSupport(const FS_BuildingBox& box, const UDA_BuildingPieceDefinition& definition, FS_BuildValidationResult& inOutResult) const;
    FGameplayTag checkClimbSpace(const UDA_BuildingPieceDefinition& definition, const FTransform& transform) const;

    // Static level geometry within contactTolerance of the box (3.2: terrain or rock). Ice is never ground (Doc B14 3.7).
    FS_GroundContact probeGround(const FS_BuildingBox& box) const;
    // BD36: real ground only: a landscape, or an actor or component tagged UBuildingSettings::groundTag.
    static bool isGroundActor(const AActor* actor, const UPrimitiveComponent* component = nullptr);
```

### BU5.3 — `BuildingSubsystemPlacement.cpp` (new file)

`Private/BuildingFramework/BuildingSubsystemPlacement.cpp`

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "BuildingFramework/03Interfaces/BPI_BuildKeepOut.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/AwakenWaterBody.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CraftingFramework/03Interfaces/BPI_ProgressionQuery.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/ALooseItemActor.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "LandscapeProxy.h"

namespace{
    FS_BuildValidationResult refuse(const FGameplayTag& reason){
        FS_BuildValidationResult result;
        result.isValid = false;
        result.failReasonTag = reason;
        return result;
    }

    FCollisionObjectQueryParams blockingObjects(){
        FCollisionObjectQueryParams objects;
        objects.AddObjectTypesToQuery(ECC_WorldStatic);
        objects.AddObjectTypesToQuery(ECC_WorldDynamic);
        objects.AddObjectTypesToQuery(ECC_Pawn);
        objects.AddObjectTypesToQuery(ECC_PhysicsBody);
        return objects;
    }
}

bool UBuildingSubsystem::isGroundActor(const AActor* actor, const UPrimitiveComponent* component){
    // 3.2 "terrain or rock" (BD36): landscape, or anything the level designer tagged as ground. A prop, a tree, a Save Point,
    // a piece, a site, water or a pawn is never ground, so an Anchor can never stand on something that may later go away.
    const FName groundTag = UBuildingSettings::get()->groundTag;
    if(component != nullptr && component->ComponentHasTag(groundTag)){
        return true;
    }
    if(actor == nullptr){
        return false;
    }
    return actor->IsA<ALandscapeProxy>() || actor->ActorHasTag(groundTag);
}

FTransform UBuildingSubsystem::sanitiseTransform(const FTransform& transform){
    FTransform clean = transform;
    clean.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(transform.Rotator().Yaw)));
    clean.SetScale3D(FVector::OneVector);
    return clean;
}

// ---------------------------------------------------------------- step 0

FGameplayTag UBuildingSubsystem::checkPlayer(APlayerState* player, const FVector& target, float range, bool requiresBag, const AActor* targetActor) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(player == nullptr || pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(services != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained (Doc02 19.6)
    }
    if(requiresBag){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        if(inventory == nullptr || !inventory->hasBag()){
            return T_Interaction_FailReason_NotAllowedInState;   // a Bagless player cannot build or deposit (Doc R01 3.8)
        }
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    // The host's eye (Doc B04 3.1: pawn position plus a stance eye height), never a camera.
    const FVector eye = pawn->GetPawnViewLocation();
    const float distance = FVector::Dist(eye, target);
    if(distance > range + settings->rangeSlack){
        return T_Interaction_FailReason_OutOfRange;   // inclusive (Doc02 19.9)
    }
    UWorld* world = GetWorld();
    if(world != nullptr && distance > settings->lineOfSightAllowance){
        FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingLineOfSight), false, pawn);
        if(targetActor != nullptr){
            params.AddIgnoredActor(targetActor);
        }
        FHitResult hit;
        if(world->LineTraceSingleByChannel(hit, eye, target, ECC_Visibility, params) && hit.Distance < distance - settings->lineOfSightAllowance){
            return T_Interaction_FailReason_NoLineOfSight;
        }
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------- steps 1 and 2

bool UBuildingSubsystem::isUnlocked(const FGameplayTag& blueprintTag) const{
    if(!blueprintTag.IsValid()){
        return true;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    UObject* progression = services != nullptr ? services->getSeam(UBPI_ProgressionQuery::StaticClass()) : nullptr;
    // Nobody to ask means locked: a gated piece never slips through because a framework is missing (as R02).
    return progression != nullptr && IBPI_ProgressionQuery::Execute_isUnlocked(progression, blueprintTag);
}

int32 UBuildingSubsystem::countAvailable(APlayerState* player, FName itemId) const{
    if(player == nullptr){
        return 0;
    }
    int32 total = 0;
    if(const UCarryComponent* carry = UCarryComponent::findFor(player)){
        total += carry->getCarriedItemsForCost(itemId);   // hands first (3.4)
    }
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* item = items != nullptr ? items->getDefinition(itemId) : nullptr;
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    if(item != nullptr && !item->isHeavy() && inventory != nullptr && inventory->hasBag()){
        total += inventory->getAvailableQuantity(itemId);   // a heavy item never enters the bag (S4-F01)
    }
    return total;
}

bool UBuildingSubsystem::hasMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost) const{
    for(const FS_BuildMaterialCost& line : cost){
        if(countAvailable(player, line.itemId) < line.quantity){
            return false;
        }
    }
    return true;
}

void UBuildingSubsystem::consumeMaterials(APlayerState* player, const TArray<FS_BuildMaterialCost>& cost){
    UCarryComponent* carry = UCarryComponent::findFor(player);
    UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    for(const FS_BuildMaterialCost& line : cost){
        int32 remaining = line.quantity;
        if(carry != nullptr){
            remaining -= carry->consumeCarriedForCost(line.itemId, remaining);   // ends each carried unit with Placed (Doc B07)
        }
        if(remaining > 0 && bag != nullptr){
            const FS_InventoryResult removed = bag->removeStack(line.itemId, remaining);
            if(removed.succeeded()){
                remaining = 0;
            }
        }
        if(remaining > 0){
            // §16 defensive fallback: hasMaterials passed in this frame, so this is an implementation error. Nothing is lost:
            // the piece is still placed (the units already taken cannot be put back into the hands), and the error is logged.
            BUILD_LOG(Error, this, "consumeMaterials: %d x %s could not be taken after the check passed", remaining, *line.itemId.ToString());
        }
    }
}

// ---------------------------------------------------------------- step 3

FGameplayTag UBuildingSubsystem::checkOverlap(const FS_BuildingBox& box, bool mayTouchStaticGround, const TArray<const AActor*>& ignoreActors) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    const FS_BuildingBox inner = box.shrunkBy(settings->overlapTolerance);

    // Pieces from the index (the host's records include unloaded areas, 3.14).
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(inner, 0.0f, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(FBuildingGeometry::intersects(inner, neighbour.box.shrunkBy(settings->overlapTolerance), 0.0f)){
            return T_Building_FailReason_Overlapping;
        }
    }
    // Blueprint sites occupy their finished structure's space.
    if(const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        for(const TPair<FGuid, FS_BlueprintSiteRecord>& site : carrier->sites){
            const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(site.Value.definitionId) : nullptr;
            if(blueprint != nullptr && blueprint->siteBounds.IsValid
                && FBuildingGeometry::intersects(inner, FBuildingGeometry::makeBox(site.Value.transform, blueprint->siteBounds), 0.0f)){
                return T_Building_FailReason_Overlapping;
            }
        }
    }
    // The world: pawns, movable objects, and static geometry for pieces that may not sink into it (BD31).
    UWorld* world = GetWorld();
    if(world == nullptr){
        return FGameplayTag();
    }
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingOverlap), false);
    for(const AActor* ignored : ignoreActors){
        params.AddIgnoredActor(ignored);
    }
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, inner.center, inner.getRotation(), blockingObjects(), FCollisionShape::MakeBox(inner.extent), params);
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(actor != nullptr && (actor->IsA<ABuildingPieceActor>() || actor->IsA<ABlueprintSiteActor>() || actor->IsA<AAwakenWaterBody>() || actor->IsA<ALooseItemActor>())){
            continue;   // pieces and sites were checked above; water is the support test's business; loose items get pushed aside
        }
        if(isGroundActor(actor, overlap.GetComponent()) && mayTouchStaticGround){
            continue;   // BD31: a foundation may sink into the terrain (never into a prop)
        }
        return T_Building_FailReason_Overlapping;
    }
    return FGameplayTag();
}

FGameplayTag UBuildingSubsystem::checkKeepOut(const FS_BuildingBox& box) const{
    for(const TWeakObjectPtr<UObject>& source : keepOutSources){
        if(source.IsValid() && source->Implements<UBPI_BuildKeepOut>()
            && IBPI_BuildKeepOut::Execute_isBoxKeptOut(source.Get(), box.center, box.extent, box.yawDegrees)){
            return T_Building_FailReason_KeepOut;
        }
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------- step 4

FS_GroundContact UBuildingSubsystem::probeGround(const FS_BuildingBox& box) const{
    FS_GroundContact contact;
    UWorld* world = GetWorld();
    if(world == nullptr){
        return contact;
    }
    const FS_BuildingBox probe = box.expandedBy(UBuildingSettings::get()->contactTolerance);
    FCollisionObjectQueryParams staticOnly;
    staticOnly.AddObjectTypesToQuery(ECC_WorldStatic);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, probe.center, probe.getRotation(), staticOnly, FCollisionShape::MakeBox(probe.extent), FCollisionQueryParams(SCENE_QUERY_STAT(BuildingGround), false));
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(const AAwakenWaterBody* water = Cast<AAwakenWaterBody>(actor)){
            contact.touchesIce = contact.touchesIce || water->isIceSolidNow();
            continue;
        }
        if(isGroundActor(actor, overlap.GetComponent())){
            contact.touchesGround = true;
        }
    }
    return contact;
}

FGameplayTag UBuildingSubsystem::checkSupport(const FS_BuildingBox& box, const UDA_BuildingPieceDefinition& definition, FS_BuildValidationResult& inOutResult) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    const FS_GroundContact ground = probeGround(box);
    if(ground.touchesIce && definition.attachmentMethod == E_AttachmentMethod::Ground){
        return T_Building_FailReason_NoValidSupport;   // an Anchor is never placed on ice (A93 UD17, A106 S3-F16)
    }
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(box, settings->contactTolerance, neighbours);
    float bestScore = 0.0f;
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, box, definition.canHangBelow, settings->supportVerticalTolerance)){
            inOutResult.supporterIds.Add(neighbour.id);
            const float throughNeighbour = neighbour.score - definition.integrityFalloffPerHop;
            if(throughNeighbour > bestScore || !inOutResult.resolvedParentPieceId.IsValid()){
                bestScore = FMath::Max(bestScore, throughNeighbour);
                inOutResult.resolvedParentPieceId = neighbour.id;
            }
        }
        if(FBuildingGeometry::canSupport(box, definition.providesSupport, neighbour.box, neighbour.canHangBelow, settings->supportVerticalTolerance)){
            inOutResult.supportedIds.Add(neighbour.id);
        }
    }
    // 3.1: rest on the ground or touch a piece that holds it. Mid-air (or only touching a ladder) is red.
    if(!ground.touchesGround && inOutResult.supporterIds.Num() == 0){
        return T_Building_FailReason_NoValidSupport;
    }
    // 3.2: an Anchor is a Ground piece on terrain. 3.12 (designer): any piece resting on terrain never falls for lack of support (BD35).
    inOutResult.isAnchor = ground.touchesGround && definition.attachmentMethod == E_AttachmentMethod::Ground && definition.isAnchorCapable;
    inOutResult.restsOnGround = ground.touchesGround;
    if(inOutResult.restsOnGround){
        inOutResult.resolvedParentPieceId.Invalidate();
    }
    inOutResult.predictedIntegrity = inOutResult.restsOnGround ? FBuildingSupportGraph::anchorScore : FMath::Max(0.0f, bestScore);
    // BD7: never sell a piece that falls the moment it is placed.
    if(!inOutResult.restsOnGround && inOutResult.predictedIntegrity <= definition.collapseThreshold){
        return T_Building_FailReason_NoValidSupport;
    }
    return FGameplayTag();
}

FGameplayTag UBuildingSubsystem::checkClimbSpace(const UDA_BuildingPieceDefinition& definition, const FTransform& transform) const{
    if(!definition.isClimbable()){
        return FGameplayTag();
    }
    // A box in front of the climbing side (+X of the mesh), centred on the middle of the route (3.15).
    const FVector middle = (definition.bottomAnchor + definition.topAnchor) * 0.5f;
    const FVector localCentre(definition.supportBounds.Max.X + definition.climbSpace.X * 0.5f, middle.Y, middle.Z);
    FS_BuildingBox space;
    space.center = transform.TransformPosition(localCentre);
    space.extent = definition.climbSpace * 0.5f;
    space.yawDegrees = transform.Rotator().Yaw;
    const FGameplayTag overlap = checkOverlap(space, false, {});
    return overlap.IsValid() ? T_Building_FailReason_NoClimbSpace : FGameplayTag();
}

// ---------------------------------------------------------------- the whole check and the command

FS_BuildValidationResult UBuildingSubsystem::validatePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options) const{
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(definition == nullptr){
        return refuse(T_Building_FailReason_NotFound);
    }
    if(definition->isTwoPoint()){
        return validateLinePlacement(player, request, options, *definition);   // Section 9
    }
    // Doc02 19.6 / BD4: yaw only, no scale (a client must not build a giant piece), no NaN. Straightened, never trusted.
    if(request.proposedTransform.ContainsNaN()){
        return refuse(T_Building_FailReason_NotFound);
    }
    if(!options.skipUnlock && !definition->manuallyBuildable){
        return refuse(T_Building_FailReason_NotFound);   // a blueprint-slot piece is never placed by hand
    }
    const FTransform transform = sanitiseTransform(request.proposedTransform);
    const FS_BuildingBox box = makePieceBox(*definition, transform);

    // 0. Player checks.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, box.center, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return refuse(playerReason);
        }
    }
    // 1. Unlocked.
    if(!options.skipUnlock && !isUnlocked(definition->requiredBlueprintTag)){
        return refuse(T_Building_FailReason_BlueprintLocked);
    }
    // 2. Materials (checked, not taken).
    if(!options.skipCost && !hasMaterials(player, definition->materialCost)){
        return refuse(T_Building_FailReason_InsufficientMaterials);
    }
    // 3. Overlap and keep-out.
    TArray<const AActor*> ignore;
    if(player != nullptr && player->GetPawn() != nullptr && options.skipPlayerChecks){
        ignore.Add(player->GetPawn());   // a dev command may build where the player stands
    }
    const FGameplayTag overlap = checkOverlap(box, definition->attachmentMethod == E_AttachmentMethod::Ground, ignore);
    if(overlap.IsValid()){
        return refuse(overlap);
    }
    const FGameplayTag keepOut = checkKeepOut(box);
    if(keepOut.IsValid()){
        return refuse(keepOut);
    }
    // 4. Support and climb space.
    FS_BuildValidationResult result;
    result.resolvedTransform = transform;
    const FGameplayTag support = checkSupport(box, *definition, result);
    if(support.IsValid()){
        return refuse(support);
    }
    const FGameplayTag climb = checkClimbSpace(*definition, transform);
    if(climb.IsValid()){
        return refuse(climb);
    }
    result.isValid = true;
    return result;
}

FS_BuildValidationResult UBuildingSubsystem::canPlaceAt(APlayerState* player, const FS_BuildPlacementRequest& request) const{
    return validatePlacement(player, request, FS_BuildCheckOptions());
}

FS_BuildValidationResult UBuildingSubsystem::requestPlacePiece(APlayerState* player, const FS_BuildPlacementRequest& request, FGuid& outPieceId, const FS_BuildCheckOptions& options){
    outPieceId.Invalidate();
    if(!isServer()){
        return refuse(T_Building_FailReason_NotFound);   // never trust a client (§12); the RPC brings the request here
    }
    // A recompute still spread over frames has zeroed its region: finish it first, or the checks and the attach pass
    // would read those zeros (and the pieces the new one props up would collapse when it ends).
    flushIntegrity();
    // The host re-runs every check (10.1: never trusts the client's preview).
    FS_BuildValidationResult result = validatePlacement(player, request, options);
    if(!result.isValid){
        BUILD_LOG(Log, this, "Place %s refused: %s", *request.definitionId.ToString(), *result.failReasonTag.ToString());
        return result;
    }
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(definition->isTwoPoint()){
        return placeLine(player, request, result, options, outPieceId);   // Section 9
    }

    // 5. Deduct last (no partial application, Doc02 §6).
    if(!options.skipCost){
        consumeMaterials(player, definition->materialCost);
    }
    FS_PieceSaveRecord record;
    record.pieceId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = definition->pieceId;
    record.transform = result.resolvedTransform;
    record.parentPieceId = result.resolvedParentPieceId;
    record.currentDurability = definition->maxDurability;
    record.owningPlayerId = getCharacterIdOf(player);
    record.placementNumber = getCarrier()->takePlacementNumber();
    record.builtFromBlueprint = false;
    record.isAnchor = result.isAnchor;
    record.restsOnGround = result.restsOnGround;
    record.spentMaterials = options.skipCost ? TArray<FS_BuildMaterialCost>() : definition->materialCost;   // BD9: what was really paid
    registerPieceRecord(record);

    TArray<FGuid> changed;
    graph.computeOnAttach(record.pieceId, changed);   // 3.3 On Attach
    spawnViewFor(record);
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }

    FS_BuildPieceMessage message;
    message.pieceId = record.pieceId;
    message.definitionId = record.definitionId;
    message.owningPlayerId = record.owningPlayerId;
    message.location = record.transform.GetLocation();
    broadcast(T_Building_Piece_Placed, message);   // server only for the logic (A89); clients raise it from the actor (BD27)
    raiseCosmetic(T_Cosmetic_Event_Building_PiecePlaced, message.location, player != nullptr ? player->GetPawn() : nullptr);
    BUILD_LOG(Log, this, "Placed %s %s (score %.1f, anchor %s)", *record.definitionId.ToString(), *record.pieceId.ToString(), getIntegrityScore(record.pieceId), record.isAnchor ? TEXT("yes") : TEXT("no"));
    outPieceId = record.pieceId;
    return result;
}
```

**Header additions** (protected) for the two Section 9 functions this file already calls. Until Section 9, give them these bodies at the end of `BuildingSubsystemPlacement.cpp` (Section 9 replaces both):

```cpp
    FS_BuildValidationResult validateLinePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options, const UDA_BuildingPieceDefinition& definition) const;
    FS_BuildValidationResult placeLine(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildValidationResult& validation, const FS_BuildCheckOptions& options, FGuid& outLineId);
```

```cpp
FS_BuildValidationResult UBuildingSubsystem::validateLinePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options, const UDA_BuildingPieceDefinition& definition) const{
    return refuse(T_Building_FailReason_NotFound);   // replaced in Section 9
}

FS_BuildValidationResult UBuildingSubsystem::placeLine(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildValidationResult& validation, const FS_BuildCheckOptions& options, FGuid& outLineId){
    return refuse(T_Building_FailReason_NotFound);   // replaced in Section 9
}
```

> This file includes `BlueprintSiteActor.h` and `BuildingLineActor.h` for `isGroundActor`. Create both headers now as empty `UCLASS` shells (`class THEAWAKEN_API ABlueprintSiteActor : public AActor{ GENERATED_BODY() };` and the same for `ABuildingLineActor`); Sections 8 and 9 fill them.

### Verify (Section 5)
Write the BU14.6 world tests "Place" now (they use `FS_BuildCheckOptions` only for the dev cases):
- On a static floor, a `WoodFoundation` with 4 sticks in the bag: placed, the bag has 0 sticks, the record is an Anchor with score 100, an actor exists.
- The same with 3 sticks: `InsufficientMaterials`, nothing spent.
- A second foundation in the same spot: `Overlapping`. A wall in mid-air: `NoValidSupport`. A `StoneWall` without the unlock: `BlueprintLocked` (stub progression returns false).
- A wall on the foundation scores 100 − 20 = 80 and its parent hint is the foundation.

### Handoff
Pieces can be placed by code. Nothing removes them yet. `canPlaceAt` is ready for the preview (Section 12).

---

# SECTION 6 — Integrity: Detach, the Recompute, Collapse, Damage

**Goal:** removing a piece for any reason runs the localized recompute of 3.3 over several frames if needed, and pieces left without enough support collapse into cosmetic debris that hurts people below.
**Spec:** B01 3.2 (Strained, Destroyed), 3.3, 3.6 (collapse and destruction rules), 3.12, 6.1, 10.2, 10.3, §16 (B01-05); Doc02 19.7; Doc R03 3.7 (damage order), 3.9 (`DamageType.Debris`).
**Depends on:** Section 5.

### The rules, stated once

- One entry point removes a piece: `removePiece(pieceId, reason, removedBy)`. Demolition (Section 7), destruction by damage, a dev command and the cascade all go through it.
- **Before** the graph starts a new cut, a recompute still running is finished and its results are read (its fallen pieces are queued). No result is ever lost.
- Fallen pieces are taken down **in one batch**, then **one** more recompute runs for the batch (the cascade). This repeats until nothing more falls.
- A **collapse or a destruction** (nobody chose it, 3.6): no refund; contents drop as loose items at the piece's position; a crafting session at a station is closed (staged items return, Doc R02 3.8); B18 locks, container screens and the Save Point are released because the piece actor is destroyed (their own `EndPlay` runs); a collapse hurts pawns underneath with `DamageType.Debris` (BD20, BD32). Doc B10 jobs, sleepers (R12), climbers (R07) and line riders (B09) are told by `Building.Piece.Collapsed` / `.Destroyed` (handoffs).
- Debris is cosmetic (BD19, amended Dec 18, D7 rule 3): nothing replicates. Every machine spawns its own `ABuildingDebrisActor` from the collapse cosmetic event.

### Files

```
Private/BuildingFramework/BuildingSubsystemIntegrity.cpp     (new)
Public/BuildingFramework/BuildingDebrisActor.h               Private/BuildingFramework/BuildingDebrisActor.cpp   (new)
Private/CombatFramework/CombatComponent.cpp                  (patch, owner R03)
```

### BU6.1 — Header additions to `UBuildingSubsystem` (amended Dec 18, 2026: `takeDownPiece` and `pendingCollapses` are replaced by the queued takedown; see Appendix E.5)

Public:

```cpp
    // ---- Section 6: detach, recompute, collapse, damage (host) ----
    // Removes a piece for any reason and starts the localized recompute (3.3). removedByPlayerId is the player behind it
    // (Building.Piece.Collapsed carries it for the pieces that fall as a result, A111).
    void removePiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag = FGameplayTag());
    // B01 6.1, from IBPI_Buildable::applyDamage. At zero durability the piece is destroyed (Building.Piece.Destroyed).
    void damagePiece(const FGuid& pieceId, float amount, const FGameplayTag& sourceTag);
    // True while a recompute or a batch of collapses is still pending.
    bool isIntegrityBusy() const;
    // Finishes every pending recompute and collapse now (tests, the save capture, dev commands).
    void flushIntegrity();
    // A103 S4-F21: "moved furniture updates its record transform and re-checks support". Host. Doc B11 calls it when a
    // grab of a furniture piece ends. The new spot passes the placement checks (no cost, the piece itself ignored); the old
    // place is a detach, the new one an attach. (A cut fence is a demolition: removePiece(id, Demolished, player), no refund.)
    FS_BuildValidationResult movePiece(APlayerState* player, const FGuid& pieceId, const FTransform& newTransform, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
```

Protected:

```cpp
    void finishPendingRecompute();
    void harvestRecompute();
    // One step of the work. Returns true while more remains. Safe to call directly (removePiece, flushIntegrity).
    bool tickIntegrity(float deltaTime);
    // What the core ticker calls: tickIntegrity, and forgets the handle when the work is done.
    bool tickIntegrityFromTicker(float deltaTime);
    void ensureIntegrityTicker();
    // Record, view, contents, debris damage, messages. The graph is the caller's business.
    void takeDownPiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag = FGameplayTag());
    void dropContents(const FS_PieceSaveRecord& record);
    void applyDebrisDamage(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    void spawnDebris(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    // Hooks that Sections 9 and 10 fill: lines on a removed end, a removed light's timer.
    void removeLinesAttachedTo(const FGuid& pieceId);
    void cancelLightTimer(const FGuid& pieceId);

    FTSTicker::FDelegateHandle integrityTicker;
    // Fallen pieces waiting to be taken down, each with the player whose cut made it fall (A111).
    TMap<FGuid, FGuid> pendingCollapses;
    FGuid recomputeCause;
```

Add `#include "Containers/Ticker.h"` to the header, and in `Deinitialize` (before `Super::Deinitialize()`):

```cpp
    if(integrityTicker.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(integrityTicker);
        integrityTicker.Reset();
    }
```

### BU6.2 — The debris actor (BD19; amended Dec 18, 2026: local, never replicated)

The two files below are the files as they are in the project.

`Public/BuildingFramework/BuildingDebrisActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingDebrisActor.generated.h"

class UStaticMeshComponent;

// B01 10.3 and B01-05: what is left of a collapsed or destroyed piece. Replicated ONCE (definition), never its movement:
// each machine simulates its own copy, so it is cosmetic (Doc02 19.7). The host destroys it after debrisLifetimeSeconds.
UCLASS()
class THEAWAKEN_API ABuildingDebrisActor : public AActor{
    GENERATED_BODY()

public:
    ABuildingDebrisActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, before FinishSpawning.
    void setup(FName pieceDefinitionId, const FVector& impulse);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) FVector_NetQuantize10 startImpulse = FVector::ZeroVector;
};
```

`Private/BuildingFramework/BuildingDebrisActor.cpp`

```cpp
#include "BuildingFramework/BuildingDebrisActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ABuildingDebrisActor::ABuildingDebrisActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;   // D7 rule 3 (B01-05): each machine spawns its own debris from the collapse cosmetic event; nothing replicates
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetMobility(EComponentMobility::Movable);
}

void ABuildingDebrisActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingDebrisActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingDebrisActor, startImpulse, COND_InitialOnly);
}

void ABuildingDebrisActor::setup(FName pieceDefinitionId, const FVector& impulse){
    definitionId = pieceDefinitionId;
    startImpulse = impulse;
}

void ABuildingDebrisActor::BeginPlay(){
    Super::BeginPlay();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    if(definition != nullptr){
        mesh->SetStaticMesh(definition->mesh.LoadSynchronous());
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    // 10.3: the placed-state collision is gone and physics takes over: organic, not a canned animation.
    // Tip: make a collision profile "BuildingDebris" that ignores Pawn and set it in the settings, so debris never shoves players.
    mesh->SetCollisionProfileName(settings->collapseCollisionProfile);
    mesh->SetSimulatePhysics(true);
    mesh->AddImpulse(FVector(startImpulse), NAME_None, true);
    SetLifeSpan(settings->debrisLifetimeSeconds);   // Doc02 19.7: a lifetime held in data (every machine owns its local debris)
    mesh->SetCanEverAffectNavigation(false);   // OPT-BLD-008: debris that moves for seconds never dirties the nav mesh
}
```

### BU6.3 — `BuildingSubsystemIntegrity.cpp` (amended Dec 18, 2026: the file as built)

This is the whole file as it is in the project. It replaces the version that took every fallen piece down in one pass. It includes `movePiece` (BU6.6 below is superseded by it and kept only as the explanation), the queued takedown (`takeDownRecord`, `finishTakedown`, `drainTakedowns`), `recoverMaterials` and the local debris from the cosmetic event.

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "BuildingFramework/BuildingDebrisActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CraftingFramework/UCraftingStationComponent.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

void UBuildingSubsystem::removePiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag){
    if(!isServer() || findPieceRecord(pieceId) == nullptr){
        return;
    }
    finishPendingRecompute();          // read the last cut's results before the graph starts a new one
    takeDownPiece(pieceId, reason, removedByPlayerId, reasonTag);
    recomputeCause = removedByPlayerId;
    graph.removeNodeAndBeginRecompute(pieceId);   // 3.3 On Detach/Destroy
    if(tickIntegrity(0.0f)){
        ensureIntegrityTicker();       // the rest continues next frame (A95: the work per frame has a limit)
    }
}

void UBuildingSubsystem::damagePiece(const FGuid& pieceId, float amount, const FGameplayTag& sourceTag){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || amount <= 0.0f){
        return;
    }
    record->currentDurability = FMath::Max(0.0f, record->currentDurability - amount);
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->setDurability(record->currentDurability);
    }
    FS_BuildDurabilityMessage message;
    message.pieceId = pieceId;
    message.newDurability = record->currentDurability;
    message.maxDurability = definition->maxDurability;
    broadcast(T_Building_Piece_DurabilityChanged, message);
    BUILD_LOG(Log, this, "Piece %s took %.1f (%s): %.1f / %.1f", *pieceId.ToString(), amount, *sourceTag.ToString(), record->currentDurability, definition->maxDurability);
    if(record->currentDurability <= 0.0f){
        removePiece(pieceId, E_PieceRemovalReason::Destroyed, FGuid(), sourceTag);
    }
}

bool UBuildingSubsystem::isIntegrityBusy() const{
    return graph.isRecomputing() || pendingCollapses.Num() > 0;
}

void UBuildingSubsystem::flushIntegrity(){
    // D7 rule 8: settle the RECORDS (recompute and cascade) now; the queued views keep draining 16 per frame and are never forced through.
    drainViewsInTick = false;
    while(tickIntegrity(0.0f)){
        if(!isIntegrityBusy()){
            break;   // only the view queue is left
        }
    }
    drainViewsInTick = true;
    if(integrityTicker.IsValid() && takedownQueue.Num() == 0){
        FTSTicker::GetCoreTicker().RemoveTicker(integrityTicker);
        integrityTicker.Reset();
    }else if(takedownQueue.Num() > 0){
        ensureIntegrityTicker();
    }
}

void UBuildingSubsystem::finishPendingRecompute(){
    if(graph.isRecomputing()){
        graph.stepRecompute(MAX_int32);
        harvestRecompute();
    }
}

void UBuildingSubsystem::harvestRecompute(){
    for(const FGuid& changedId : graph.getChangedScores()){
        syncIntegrityToActor(changedId);   // Stable / Strained follow the new score
    }
    for(const FGuid& fallenId : graph.getFallingNodes()){
        if(!pendingCollapses.Contains(fallenId)){
            pendingCollapses.Add(fallenId, recomputeCause);   // the cause of THIS recompute, not of a later cut
        }
    }
}

void UBuildingSubsystem::ensureIntegrityTicker(){
    if(!integrityTicker.IsValid()){
        integrityTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBuildingSubsystem::tickIntegrityFromTicker), 0.0f);
    }
}

bool UBuildingSubsystem::tickIntegrityFromTicker(float deltaTime){
    const bool moreToDo = tickIntegrity(deltaTime);
    if(!moreToDo){
        integrityTicker.Reset();   // returning false removes the ticker: only then is the handle stale
    }
    return moreToDo;
}

bool UBuildingSubsystem::tickIntegrity(float deltaTime){
    // D7: the views of earlier collapses, takedownsPerFrame at a time (16: 200 pieces take 13 frames).
    if(drainViewsInTick && takedownQueue.Num() > 0){
        drainTakedowns(UBuildingSettings::get()->takedownsPerFrame);
    }
    if(graph.isRecomputing()){
        if(!graph.stepRecompute(UBuildingSettings::get()->recomputeNodesPerFrame)){
            return true;   // next frame
        }
        harvestRecompute();
    }
    if(pendingCollapses.Num() > 0){
        // 10.2: collapse is resolved after the full pass, in one batch; the batch then gets one more recompute (the cascade).
        const TMap<FGuid, FGuid> batch = MoveTemp(pendingCollapses);
        pendingCollapses.Reset();
        TArray<FGuid> batchIds;
        for(const TPair<FGuid, FGuid>& fallen : batch){
            // D7 rule 2: the records of the whole batch go now, so the support graph and the building truth are never half-collapsed;
            // the views follow over the next frames, cascade level by cascade level (queue order).
            FQueuedTakedown takedown;
            if(takeDownRecord(fallen.Key, E_PieceRemovalReason::Collapsed, fallen.Value, FGameplayTag(), takedown)){
                takedownQueue.Add(MoveTemp(takedown));
            }
            batchIds.Add(fallen.Key);
            recomputeCause = fallen.Value;   // the cascade inherits the batch's cause
        }
        graph.removeNodesAndBeginRecompute(batchIds);
        return true;
    }
    return takedownQueue.Num() > 0;   // done when the view queue is empty too
}

bool UBuildingSubsystem::drainTakedowns(int32 maxCount){
    const int32 count = FMath::Min(FMath::Max(1, maxCount), takedownQueue.Num());
    for(int32 queueIndex = 0; queueIndex < count; queueIndex++){
        finishTakedown(takedownQueue[queueIndex]);
    }
    takedownQueue.RemoveAt(0, count, EAllowShrinking::No);
    if(count > 0){
        BUILD_LOG(Verbose, this, "Collapse: %d piece view(s) taken down, %d left", count, takedownQueue.Num());
    }
    return takedownQueue.Num() > 0;
}

void UBuildingSubsystem::takeDownPiece(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag){
    // One piece (demolish, destroyed, removed): the record and the view in the same call, as before.
    FQueuedTakedown takedown;
    if(takeDownRecord(pieceId, reason, removedByPlayerId, reasonTag, takedown)){
        finishTakedown(takedown);
    }
}

bool UBuildingSubsystem::takeDownRecord(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag, FQueuedTakedown& outTakedown){
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    if(found == nullptr){
        return false;
    }
    outTakedown.record = *found;
    outTakedown.reason = reason;
    outTakedown.removedByPlayerId = removedByPlayerId;
    outTakedown.reasonTag = reasonTag;
    removeLinesAttachedTo(pieceId);   // 3.13: a line whose end goes away is removed (Section 9)
    cancelLightTimer(pieceId);        // Section 10
    unregisterPieceRecord(pieceId);
    return true;
}

void UBuildingSubsystem::finishTakedown(const FQueuedTakedown& takedown){
    const FS_PieceSaveRecord& record = takedown.record;
    const FGuid& pieceId = record.pieceId;
    const E_PieceRemovalReason reason = takedown.reason;
    const FGuid& removedByPlayerId = takedown.removedByPlayerId;
    const FGameplayTag& reasonTag = takedown.reasonTag;
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    const FVector location = record.transform.GetLocation();
    const bool choseIt = reason == E_PieceRemovalReason::Demolished;

    if(!choseIt){
        // 3.6 S4-F24: close what uses it. A station's session returns its staged items (Doc R02 3.8).
        if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
            if(UCraftingStationComponent* station = UCraftingStationComponent::findOn(actor)){
                station->forceRelease(E_CraftingCloseReason::StationLost);
            }
        }
        dropContents(record);   // 3.6 A92: whatever it held drops loose at its position, no refund
    }
    if(reason == E_PieceRemovalReason::Collapsed && definition != nullptr){
        applyDebrisDamage(record, *definition);   // 3.12, BD32: only a collapse hurts people below (host only; debris on guests is visual)
        if(definition->collapseOutcome == E_CollapseOutcome::Recover){
            recoverMaterials(record, *definition);   // D7: a Destroyed piece is always Break, so only Collapsed reaches this
        }
    }
    // Destroying the actor runs the EndPlay of B18's lock, R01's container and R13's Save Point companion: they release themselves.
    removeView(pieceId);

    if(!choseIt && reason != E_PieceRemovalReason::Removed && definition != nullptr){
        // D7 rule 3: no replicated debris actor. The cosmetic event below carries the piece id, the impulse and the yaw, and every machine
        // (this host included) spawns its own debris in onCosmeticReceived.
        FS_BuildPieceMessage message;
        message.pieceId = pieceId;
        message.definitionId = record.definitionId;
        message.owningPlayerId = record.owningPlayerId;
        message.removedByPlayerId = reason == E_PieceRemovalReason::Collapsed ? removedByPlayerId : FGuid();
        message.reasonTag = reasonTag;
        message.location = location;
        broadcast(reason == E_PieceRemovalReason::Destroyed ? T_Building_Piece_Destroyed : T_Building_Piece_Collapsed, message);
        UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
        if(cosmetics != nullptr){
            const float strength = UBuildingSettings::get()->collapseImpulse;
            FS_CosmeticEvent event;
            event.eventTag = T_Cosmetic_Event_Building_PieceCollapsed;
            event.location = location;
            event.instigator = UCosmeticEventSubsystem::makeInstigatorId(nullptr);
            event.magnitude = 1.0f;
            event.detailId = record.definitionId;
            event.detailVector = FVector(FMath::FRandRange(-strength, strength), FMath::FRandRange(-strength, strength), FMath::FRandRange(0.0f, strength * 0.5f));
            event.detailYaw = record.transform.Rotator().Yaw;
            cosmetics->raiseCosmeticEvent(event);
        }
    }
    BUILD_LOG(Log, this, "Piece %s (%s) removed: %s", *pieceId.ToString(), *record.definitionId.ToString(), *UEnum::GetValueAsString(reason));
}

void UBuildingSubsystem::dropContents(const FS_PieceSaveRecord& record){
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryServices* services = UInventoryServices::get(this);
    UInventoryData* contents = registry != nullptr ? registry->findInventory(record.pieceId) : nullptr;   // found even while unloaded (BD13)
    if(contents == nullptr || services == nullptr){
        return;
    }
    const TArray<FS_InventoryEntry> entries = contents->getEntries();
    const FVector location = record.transform.GetLocation() + FVector(0.0f, 0.0f, 50.0f);
    for(const FS_InventoryEntry& entry : entries){
        services->spawnLooseItem(nullptr, entry, location);   // under the lifetime of Doc02 19.7; nobody instigated it
    }
    registry->destroyInventory(record.pieceId);
}

void UBuildingSubsystem::applyDebrisDamage(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    UWorld* world = GetWorld();
    const float damage = definition.getDebrisDamage();
    if(world == nullptr || damage <= 0.0f){
        return;
    }
    // BD20: the piece's box extended downward by debrisDamageDepth. The shape is data (A94: "not decided and data").
    const float depth = UBuildingSettings::get()->debrisDamageDepth;
    FS_BuildingBox area = makePieceBox(definition, record.transform);
    area.center.Z -= depth * 0.5f;
    area.extent.Z += depth * 0.5f;
    FCollisionObjectQueryParams pawns;
    pawns.AddObjectTypesToQuery(ECC_Pawn);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, area.center, area.getRotation(), pawns, FCollisionShape::MakeBox(area.extent), FCollisionQueryParams(SCENE_QUERY_STAT(BuildingDebris), false));
    TSet<AActor*> hit;
    for(const FOverlapResult& overlap : overlaps){
        AActor* victim = overlap.GetActor();
        if(victim == nullptr || hit.Contains(victim)){
            continue;
        }
        hit.Add(victim);
        FS_DamageEvent event;
        event.victim = victim;
        event.amount = damage;
        event.amountBefore = damage;
        event.damageTypeTag = T_DamageType_Debris;   // behaves like Fall: ignores armor, clothes, Block and Dodge (A94)
        event.hitLocation = victim->GetActorLocation();
        UCombatLibrary::applyDamage(victim, event);   // a normal hit through the damage order of Doc R03 3.7
    }
}

void UBuildingSubsystem::recoverMaterials(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    const UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr){
        return;
    }
    // D7: the materials, never the piece. Never more than a demolish refund: the demolish refund is computed the same way (a blueprint
    // structure through its ledger, so a structure never gives back more than its fraction in total), then scaled by the recover percent.
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildMaterialCost> refund;
    if(record.builtFromBlueprint && record.structureId.IsValid()){
        FS_StructureRefundRecord& ledger = getCarrier()->structures.FindOrAdd(record.structureId);
        ledger.structureId = record.structureId;
        refund = computeStructureRefund(ledger, record.spentMaterials, settings->blueprintRefundFraction);
    }else{
        refund = computeRefund(record.spentMaterials, record.builtFromBlueprint, definition.demolishRefundPercent, settings->blueprintRefundFraction);
    }
    const float share = FMath::Clamp(definition.collapseRecoverPercent / 100.0f, 0.0f, 1.0f);
    const FVector centre = record.transform.GetLocation() + FVector(0.0f, 0.0f, 50.0f);
    int32 line = 0;
    for(const FS_BuildMaterialCost& cost : refund){
        const int32 quantity = FMath::FloorToInt(cost.quantity * share + KINDA_SMALL_NUMBER);
        if(quantity <= 0){
            continue;
        }
        // One loose item per material line, with a count, on spread points (they share the 16-per-frame takedown step).
        const FVector offset = FRotator(0.0f, line * 70.0f, 0.0f).Vector() * 40.0f;
        services->spawnLooseItem(nullptr, makeStackEntry(cost.itemId, quantity), centre + offset);
        line++;
    }
}

void UBuildingSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    if(event.eventTag != T_Cosmetic_Event_Building_PieceCollapsed || event.detailId.IsNone()){
        return;
    }
    UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_DedicatedServer){
        return;   // nobody looks at debris on a dedicated server
    }
    // D7 rule 6: a machine spawns no debris for a piece far from its local player (the piece still goes).
    const float maxDistance = UBuildingSettings::get()->debrisMaxDistanceCm;
    if(maxDistance > 0.0f){
        const APlayerController* controller = world->GetFirstPlayerController();
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        if(pawn != nullptr && FVector::DistSquared(pawn->GetActorLocation(), FVector(event.location)) > FMath::Square(maxDistance)){
            return;
        }
    }
    FS_PieceSaveRecord record;
    record.definitionId = event.detailId;
    record.transform = FTransform(FRotator(0.0f, event.detailYaw, 0.0f), FVector(event.location));
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(event.detailId);
    if(definition == nullptr){
        return;
    }
    if(!isAreaLoaded(record.transform.GetLocation())){
        return;   // Doc02 19.7: debris exists only where the area is loaded
    }
    ABuildingDebrisActor* debris = world->SpawnActorDeferred<ABuildingDebrisActor>(ABuildingDebrisActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(debris != nullptr){
        debris->setup(record.definitionId, FVector(event.detailVector));
        debris->FinishSpawning(record.transform);
    }
}

void UBuildingSubsystem::spawnDebris(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition){
    UWorld* world = GetWorld();
    if(world == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return;   // Doc02 19.7: debris exists only where the area is loaded
    }
    ABuildingDebrisActor* debris = world->SpawnActorDeferred<ABuildingDebrisActor>(ABuildingDebrisActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(debris == nullptr){
        return;
    }
    const float strength = UBuildingSettings::get()->collapseImpulse;
    const FVector impulse(FMath::FRandRange(-strength, strength), FMath::FRandRange(-strength, strength), FMath::FRandRange(0.0f, strength * 0.5f));
    debris->setup(record.definitionId, impulse);   // "a small randomized impulse" (10.3)
    debris->FinishSpawning(record.transform);
}


FS_BuildValidationResult UBuildingSubsystem::movePiece(APlayerState* player, const FGuid& pieceId, const FTransform& newTransform, const FS_BuildCheckOptions& options){
    FS_BuildValidationResult result;
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = found != nullptr ? getPieceDefinition(found->definitionId) : nullptr;
    if(found == nullptr || definition == nullptr){
        result.failReasonTag = T_Building_FailReason_NotFound;
        return result;
    }
    flushIntegrity();
    // Check the new spot like a placement, without the piece itself (out of the index for the check) and without a cost.
    const FS_BuildingBox oldBox = pieceBoxes.FindRef(pieceId);
    removeFromIndex(pieceId);
    FS_BuildPlacementRequest request;
    request.definitionId = found->definitionId;
    request.proposedTransform = newTransform;
    FS_BuildCheckOptions moveOptions = options;
    moveOptions.skipCost = true;
    moveOptions.skipUnlock = true;
    result = validatePlacement(player, request, moveOptions);
    if(!result.isValid){
        addToIndex(pieceId, oldBox);   // nothing changed
        return result;
    }
    // Detach at the old place (3.3), finished at once, then attach at the new one.
    removeLinesAttachedTo(pieceId);   // a moved end breaks its line
    graph.removeNodeAndBeginRecompute(pieceId);
    graph.stepRecompute(MAX_int32);
    const TArray<FGuid> lostSupport = graph.getFallingNodes();
    const TArray<FGuid> changedByDetach = graph.getChangedScores();
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    record->transform = result.resolvedTransform;
    record->parentPieceId = result.resolvedParentPieceId;
    record->isAnchor = result.isAnchor;
    record->restsOnGround = result.restsOnGround;
    addToIndex(pieceId, makePieceBox(*definition, record->transform));
    graph.addNode(makeNode(*record, *definition));
    connectEdges(pieceId);
    TArray<FGuid> changed;
    graph.computeOnAttach(pieceId, changed);
    for(const FGuid& changedId : changedByDetach){
        syncIntegrityToActor(changedId);
    }
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }
    // What the piece held at its old place and is not held again now falls by the normal rules.
    for(const FGuid& fallenId : lostSupport){
        const FS_BuildingSupportNode* node = graph.find(fallenId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            pendingCollapses.Add(fallenId, getCharacterIdOf(player));
        }
    }
    // SIM-BUILD-001 / OPT-BLD-005: a piece is dormant and replicates neither movement nor its transform, so moving the actor moved it on the
    // host only. The view is respawned instead, as a restore does: every machine gets the new place, and attachedParentPieceId comes from the
    // updated record. The companion (a Save Point) and the station id are made again by spawnViewFor; a station session on the old view ends
    // when that view is destroyed.
    spawnViewFor(*record);
    if(pendingCollapses.Num() > 0 && tickIntegrity(0.0f)){
        ensureIntegrityTicker();
    }
    return result;
}
```

### BU6.4 — Damage reaches the piece (`ABuildingPieceActor`)

Replace the empty body in `BuildingPieceActor.cpp`:

```cpp
void ABuildingPieceActor::applyDamage_Implementation(float amount, FGameplayTag sourceTag){
    if(!HasAuthority()){
        return;   // server only (6.1)
    }
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->damagePiece(pieceId, amount, sourceTag);
    }
}
```

### BU6.5 — Patch Doc R03 (`CombatComponent.cpp`, owner Mohamed)

`routeHitToObject` is the hook R03 left for Building (its comment says so). Replace its body:

```cpp
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"   // at the top of CombatComponent.cpp

bool UCombatComponent::routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent){
    // Doc B01 6.1: a building piece turns the hit into durability loss. Doc B08 (a harvestable) is not built yet.
    if(hitActor != nullptr && hitActor->Implements<UBPI_Buildable>()){
        IBPI_Buildable::Execute_applyDamage(hitActor, damageEvent.amount, damageEvent.damageTypeTag);
        return true;
    }
    return false;
}
```

`UCombatLibrary::applyExplosion` says "damage to building pieces goes to Doc B01 (not built)". Leave it: whether a bomb damages pieces is a design question (Appendix C) and R03's to change.

### BU6.6 — Moving a piece (`movePiece`, S4-F21) (superseded: the version in BU6.3 is the code; it ends by respawning the view, SIM-BUILD-001)

Add to `BuildingSubsystemIntegrity.cpp` (it needs Section 5's `validatePlacement`, which is why it is here and not in Section 4):

```cpp
FS_BuildValidationResult UBuildingSubsystem::movePiece(APlayerState* player, const FGuid& pieceId, const FTransform& newTransform, const FS_BuildCheckOptions& options){
    FS_BuildValidationResult result;
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = found != nullptr ? getPieceDefinition(found->definitionId) : nullptr;
    if(found == nullptr || definition == nullptr){
        result.failReasonTag = T_Building_FailReason_NotFound;
        return result;
    }
    flushIntegrity();
    // Check the new spot like a placement, without the piece itself (out of the index for the check) and without a cost.
    const FS_BuildingBox oldBox = pieceBoxes.FindRef(pieceId);
    removeFromIndex(pieceId);
    FS_BuildPlacementRequest request;
    request.definitionId = found->definitionId;
    request.proposedTransform = newTransform;
    FS_BuildCheckOptions moveOptions = options;
    moveOptions.skipCost = true;
    moveOptions.skipUnlock = true;
    result = validatePlacement(player, request, moveOptions);
    if(!result.isValid){
        addToIndex(pieceId, oldBox);   // nothing changed
        return result;
    }
    // Detach at the old place (3.3), finished at once, then attach at the new one.
    removeLinesAttachedTo(pieceId);   // a moved end breaks its line
    graph.removeNodeAndBeginRecompute(pieceId);
    graph.stepRecompute(MAX_int32);
    const TArray<FGuid> lostSupport = graph.getFallingNodes();
    const TArray<FGuid> changedByDetach = graph.getChangedScores();
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    record->transform = result.resolvedTransform;
    record->parentPieceId = result.resolvedParentPieceId;
    record->isAnchor = result.isAnchor;
    record->restsOnGround = result.restsOnGround;
    addToIndex(pieceId, makePieceBox(*definition, record->transform));
    graph.addNode(makeNode(*record, *definition));
    connectEdges(pieceId);
    TArray<FGuid> changed;
    graph.computeOnAttach(pieceId, changed);
    for(const FGuid& changedId : changedByDetach){
        syncIntegrityToActor(changedId);
    }
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }
    // What the piece held at its old place and is not held again now falls by the normal rules.
    for(const FGuid& fallenId : lostSupport){
        const FS_BuildingSupportNode* node = graph.find(fallenId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            pendingCollapses.Add(fallenId, getCharacterIdOf(player));
        }
    }
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->SetActorTransform(record->transform);   // the companion (a Save Point) is attached and follows
    }
    if(pendingCollapses.Num() > 0 && tickIntegrity(0.0f)){
        ensureIntegrityTicker();
    }
    return result;
}
```

### Verify (Section 6)
World tests (BU14.6) "Collapse":
- Foundation → wall → second wall on top (three pieces in a column). Remove the foundation with `removePiece(…, Removed, …)`; `flushIntegrity()`; both walls are gone, `getPieceCount() == 0`, two `Building.Piece.Collapsed` messages carry the given `removedByPlayerId`.
- A wall braced by two foundations: removing one leaves it standing with the same score (3.12 "three supports").
- A piece with 1 durability hit for 5 through `IBPI_Buildable::Execute_applyDamage`: `Building.Piece.Destroyed`, no refund, its container's contents became loose items (the stub loose-item spawner recorded them).
- With `recomputeNodesPerFrame = 1` and a column of five walls: `isIntegrityBusy()` is true after the removal and false after `flushIntegrity()`; the result is the same as with the default.

### Handoff
Doc R03's hits now reach pieces. **Doc B10, R12, R07, B09** should listen to `Building.Piece.Collapsed` and `Building.Piece.Destroyed` (server) to cancel a job, wake a sleeper, drop a climber, drop items on a line.

---

# SECTION 7 — Demolition, Refunds, Repair

**Goal:** a player demolishes any piece (no ownership, §16), is refused while it or anything it holds up is in use or holds items, and gets the right refund through GrantOrDrop; a damaged piece can be repaired.
**Spec:** B01 3.6 (A92, A93, A103 S4-F03, F07, F16, F20, F21; A117), 4.1 (RequestDemolishPiece, RequestRepairPiece), §16; Doc02 19.5.
**Depends on:** Section 6.

### Files

```
Private/BuildingFramework/BuildingSubsystemDemolish.cpp   (new)
```

### BU7.1 — Built-in "in use" and "holds anything" checks (`ABuildingPieceActor`)

Replace `findUse` and `holdsItems` in `BuildingPieceActor.cpp` (add the includes at the top). These read the frameworks that **exist today**; the use registry covers the rest (BD12).

```cpp
#include "CraftingFramework/UCraftingStationComponent.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "ItemInventoryFramework/UContainerComponent.h"
#include "ItemInventoryFramework/UContainerViewComponent.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"

bool ABuildingPieceActor::findUse(FGameplayTag& outUseTag) const{
    for(const FS_PieceUse& use : uses){
        if(use.user.IsValid()){
            outUseTag = use.useTag;   // a sleeper (R12), a climber (R07), a job (B10), a rider (B09)...
            return true;
        }
    }
    // A grabbed piece, a Save Point hold, an Exclusive station (Doc B18 3.7).
    if(const UInteractionLockComponent* lock = FindComponentByClass<UInteractionLockComponent>()){
        if(lock->isInUse){
            outUseTag = T_Interaction_FailReason_InUse;
            return true;
        }
    }
    if(companionActor.IsValid()){
        if(const UInteractionLockComponent* lock = companionActor->FindComponentByClass<UInteractionLockComponent>()){
            if(lock->isInUse){
                outUseTag = T_Interaction_FailReason_InUse;   // a player holding the key at the Save Point
                return true;
            }
        }
    }
    // An open crafting session (Doc R02).
    if(const UCraftingStationComponent* station = UCraftingStationComponent::findOn(this)){
        if(station->isInUse()){
            outUseTag = T_Interaction_FailReason_InUse;
            return true;
        }
    }
    // An open container screen (Doc R01): any player viewing this container.
    if(FindComponentByClass<UContainerComponent>() != nullptr){
        if(const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr){
            for(const APlayerState* player : gameState->PlayerArray){
                const UContainerViewComponent* view = UContainerViewComponent::findFor(player);
                if(view != nullptr && view->getViewedContainerId() == pieceId){
                    outUseTag = T_Interaction_FailReason_InUse;
                    return true;
                }
            }
        }
    }
    return false;
}

bool ABuildingPieceActor::holdsItems() const{
    if(holdingTags.Num() > 0){
        return true;   // a station's fuel or products (Doc B10) via setHolding
    }
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryData* contents = registry != nullptr ? registry->findInventory(pieceId) : nullptr;
    return contents != nullptr && !contents->isEmpty();
}
```

### BU7.2 — Header additions to `UBuildingSubsystem` (public)

```cpp
    // ---- Section 7: demolition, refunds, repair (host) ----
    // B01 RequestDemolishPiece. Any player, any piece (§16). A Bagless player may demolish (S4-F07).
    FS_BuildCommandResult requestDemolishPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // B01 RequestRepairPiece: restores to full (BD16).
    FS_BuildCommandResult requestRepairPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // 3.6: why this piece cannot be demolished by hand now, the support chain included (S4-F03). Empty = it can.
    FGameplayTag findDemolishBlocker(const FGuid& pieceId) const;
    // Pure (tests). BD9: everything (manual, demolishRefundPercent) or half rounded down per line (blueprint).
    static TArray<FS_BuildMaterialCost> computeRefund(const TArray<FS_BuildMaterialCost>& spent, bool builtFromBlueprint, float manualPercent, float blueprintFraction);
    // Pure (tests). BD37: adds `spent` to the structure's ledger and returns what is now owed, so the structure as a whole
    // returns floor(half) per material line however its pieces are demolished.
    static TArray<FS_BuildMaterialCost> computeStructureRefund(FS_StructureRefundRecord& ledger, const TArray<FS_BuildMaterialCost>& spent, float blueprintFraction);
    // Pure (tests). BD16.
    static TArray<FS_BuildMaterialCost> computeRepairCost(const TArray<FS_BuildMaterialCost>& baseCost, float missingFraction, float costFraction);
    // 3.6 S4-F07, Doc02 19.5: heavy items loose at the site; the rest through GrantOrDrop (bag first, surplus at the feet);
    // everything loose at the site when the player is Bagless.
    void returnItems(APlayerState* player, const TArray<FS_InventoryEntry>& entries, const FVector& siteLocation);
    static FS_InventoryEntry makeStackEntry(FName itemId, int32 quantity);
```

Protected:

```cpp
    // InUse or NotEmpty for one piece, loaded or not. Empty = free.
    FGameplayTag findBlockerOnPiece(const FGuid& pieceId) const;
```

### BU7.3 — `BuildingSubsystemDemolish.cpp`

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "GameFramework/PlayerState.h"

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeRefund(const TArray<FS_BuildMaterialCost>& spent, bool builtFromBlueprint, float manualPercent, float blueprintFraction){
    TArray<FS_BuildMaterialCost> refund;
    for(const FS_BuildMaterialCost& line : spent){
        const float fraction = builtFromBlueprint ? blueprintFraction : manualPercent / 100.0f;
        const int32 quantity = FMath::FloorToInt(line.quantity * fraction + KINDA_SMALL_NUMBER);   // rounded down per line (S4-F20)
        if(quantity > 0){
            FS_BuildMaterialCost back;
            back.itemId = line.itemId;
            back.quantity = quantity;
            refund.Add(back);
        }
    }
    return refund;
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeStructureRefund(FS_StructureRefundRecord& ledger, const TArray<FS_BuildMaterialCost>& spent, float blueprintFraction){
    auto lineOf = [](TArray<FS_BuildMaterialCost>& lines, FName itemId) -> FS_BuildMaterialCost&{
        for(FS_BuildMaterialCost& line : lines){
            if(line.itemId == itemId){
                return line;
            }
        }
        FS_BuildMaterialCost& added = lines.AddDefaulted_GetRef();
        added.itemId = itemId;
        added.quantity = 0;
        return added;
    };
    TArray<FS_BuildMaterialCost> refund;
    for(const FS_BuildMaterialCost& line : spent){
        FS_BuildMaterialCost& demolished = lineOf(ledger.demolishedSpent, line.itemId);
        FS_BuildMaterialCost& given = lineOf(ledger.refunded, line.itemId);
        demolished.quantity += line.quantity;
        const int32 owed = FMath::FloorToInt(demolished.quantity * blueprintFraction + KINDA_SMALL_NUMBER) - given.quantity;
        if(owed > 0){
            given.quantity += owed;
            refund.Add(FS_BuildMaterialCost{line.itemId, owed});
        }
    }
    return refund;
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::computeRepairCost(const TArray<FS_BuildMaterialCost>& baseCost, float missingFraction, float costFraction){
    TArray<FS_BuildMaterialCost> cost;
    for(const FS_BuildMaterialCost& line : baseCost){
        FS_BuildMaterialCost needed;
        needed.itemId = line.itemId;
        needed.quantity = FMath::Max(1, FMath::CeilToInt(line.quantity * missingFraction * costFraction - KINDA_SMALL_NUMBER));
        cost.Add(needed);
    }
    return cost;
}

FS_InventoryEntry UBuildingSubsystem::makeStackEntry(FName itemId, int32 quantity){
    FS_InventoryEntry entry;
    entry.itemId = itemId;
    entry.totalQuantity = quantity;
    return entry;
}

void UBuildingSubsystem::returnItems(APlayerState* player, const TArray<FS_InventoryEntry>& entries, const FVector& siteLocation){
    const UInventoryServices* services = UInventoryServices::get(this);
    const UItemCatalogSubsystem* items = UItemCatalogSubsystem::get(this);
    const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
    const bool hasBag = inventory != nullptr && inventory->hasBag();
    const FVector dropLocation = siteLocation + FVector(0.0f, 0.0f, 50.0f);
    for(const FS_InventoryEntry& entry : entries){
        const UDA_ItemDefinition* item = items != nullptr ? items->getDefinition(entry.itemId) : nullptr;
        if(item != nullptr && item->isHeavy()){
            // A heavy item drops loose at the site, one physical item per unit (S4-F07, Doc B07 3.1).
            for(int32 unit = 0; unit < entry.totalQuantity; unit++){
                if(services != nullptr){
                    services->spawnLooseItem(player, makeStackEntry(entry.itemId, 1), dropLocation);
                }
            }
        }else if(hasBag){
            UBFL_Inventory::grantEntryOrDrop(player, entry);   // bag first, the surplus loose at the player's feet (Doc02 19.5)
        }else if(services != nullptr){
            services->spawnLooseItem(player, entry, dropLocation);   // Bagless: everything loose at the site
        }
    }
}

FGameplayTag UBuildingSubsystem::findBlockerOnPiece(const FGuid& pieceId) const{
    if(const ABuildingPieceActor* actor = findPieceActor(pieceId)){
        FGameplayTag useTag;
        if(actor->findUse(useTag)){
            return T_Building_FailReason_InUse;
        }
        if(actor->holdsItems()){
            return T_Building_FailReason_NotEmpty;
        }
        return FGameplayTag();
    }
    // Not loaded: nobody can be using it, but its container still exists as data (BD13).
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const UInventoryData* contents = registry != nullptr ? registry->findInventory(pieceId) : nullptr;
    return contents != nullptr && !contents->isEmpty() ? T_Building_FailReason_NotEmpty : FGameplayTag();
}

FGameplayTag UBuildingSubsystem::findDemolishBlocker(const FGuid& pieceId) const{
    const FGameplayTag own = findBlockerOnPiece(pieceId);
    if(own.IsValid()){
        return own;
    }
    // S4-F03: also refused if a piece it holds up, directly or through others, would fall and is in use or holds anything.
    // Only the pieces that would really fall count: a wall braced from elsewhere is not "supported through" this one.
    for(const FGuid& wouldFall : graph.predictFallingIfRemoved({pieceId})){
        const FGameplayTag chained = findBlockerOnPiece(wouldFall);
        if(chained.IsValid()){
            return chained;
        }
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::requestDemolishPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    const FS_PieceSaveRecord* found = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = found != nullptr ? getPieceDefinition(found->definitionId) : nullptr;
    if(!isServer() || found == nullptr || definition == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    const FS_PieceSaveRecord record = *found;
    const FVector centre = makePieceBox(*definition, record.transform).center;
    if(!options.skipPlayerChecks){
        // Range and line of sight; the player's state. Bagless is allowed here (S4-F07).
        const FGameplayTag playerReason = checkPlayer(player, centre, UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    flushIntegrity();   // decide on settled scores, never on a half-finished recompute
    const FGameplayTag blocker = findDemolishBlocker(pieceId);
    if(blocker.IsValid()){
        BUILD_LOG(Log, this, "Demolish %s refused: %s", *pieceId.ToString(), *blocker.ToString());
        return FS_BuildCommandResult::refusal(blocker);
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    TArray<FS_BuildMaterialCost> refund;
    if(record.builtFromBlueprint && record.structureId.IsValid()){
        // BD37: half of the STRUCTURE's materials, rounded down per line: two one-log beams give one log back.
        FS_StructureRefundRecord& ledger = getCarrier()->structures.FindOrAdd(record.structureId);
        ledger.structureId = record.structureId;
        refund = computeStructureRefund(ledger, record.spentMaterials, settings->blueprintRefundFraction);
    }else{
        refund = computeRefund(record.spentMaterials, record.builtFromBlueprint, definition->demolishRefundPercent, settings->blueprintRefundFraction);
    }
    TArray<FS_InventoryEntry> entries;
    int32 total = 0;
    for(const FS_BuildMaterialCost& line : refund){
        entries.Add(makeStackEntry(line.itemId, line.quantity));
        total += line.quantity;
    }
    // The refund is given before the piece goes, so nothing can be lost in between.
    returnItems(player, entries, centre);
    removePiece(pieceId, E_PieceRemovalReason::Demolished, getCharacterIdOf(player));   // a Detach event (3.6)

    FS_BuildCommandResult result;
    result.id = pieceId;
    result.quantity = total;
    BUILD_LOG(Log, this, "Demolished %s (%s), refunded %d unit(s)", *pieceId.ToString(), record.builtFromBlueprint ? TEXT("blueprint: half") : TEXT("manual: everything"), total);
    return result;
}

FS_BuildCommandResult UBuildingSubsystem::requestRepairPiece(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FVector centre = makePieceBox(*definition, record->transform).center;
        const FGameplayTag playerReason = checkPlayer(player, centre, UBuildingSettings::get()->useRange, true, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    const float missing = definition->maxDurability - record->currentDurability;
    if(missing <= KINDA_SMALL_NUMBER){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotDamaged);
    }
    const TArray<FS_BuildMaterialCost>& base = definition->materialCost.Num() > 0 ? definition->materialCost : record->spentMaterials;
    const TArray<FS_BuildMaterialCost> cost = computeRepairCost(base, missing / definition->maxDurability, UBuildingSettings::get()->repairCostFraction);
    if(!options.skipCost){
        if(!hasMaterials(player, cost)){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_InsufficientMaterials);
        }
        consumeMaterials(player, cost);
    }
    record->currentDurability = definition->maxDurability;
    if(ABuildingPieceActor* actor = findPieceActor(pieceId)){
        actor->setDurability(record->currentDurability);
    }
    FS_BuildDurabilityMessage message;
    message.pieceId = pieceId;
    message.newDurability = record->currentDurability;
    message.maxDurability = definition->maxDurability;
    broadcast(T_Building_Piece_DurabilityChanged, message);
    FS_BuildCommandResult result;
    result.id = pieceId;
    return result;
}
```

### Verify (Section 7)
Tier-1 tests (BU14.5): `computeRefund({Stick 3}, false, 100, 0.5)` = Stick 3; `({Log 5, Stick 1}, true, 100, 0.5)` = Log 2 (the stick line refunds 0, S4-F20); `computeRepairCost({Stick 4}, 0.5, 0.5)` = Stick 1.
World tests (BU14.6) "Demolish":
- A manual wall (3 sticks): demolished, the bag gets 3 sticks back, the piece is gone.
- The same wall with `registerUse(Interaction.Climb, pawn)`: `InUse`. With `setHolding(tag, true)`: `NotEmpty`.
- A foundation under a wall that is in use: demolishing the **foundation** is refused `InUse` (the chain, S4-F03). Brace the wall from a second foundation: now the first foundation can go.
- A Bagless player demolishes a manual wall: three loose sticks at the wall (the stub spawner recorded the location).

### Handoff
Doc B17 can offer Demolish and Repair once Section 12's requests exist. Doc B11 calls `setObjectState` for doors and windows; Doc B10, R12, R07 and B09 call `registerUse` / `setHolding` (BD12).

---

# SECTION 8 — Prebuilt Blueprints

**Goal:** a player places a whole-structure site that is tested in full before anything is spent, feeds it in a fixed order (hands first, then bag), sees what it needs next, and gets real pieces when it completes; a cancel returns everything.
**Spec:** B01 3.8, 3.9 (A103 S4-F02), 3.11, 4.1 (DepositToBlueprint, GetBlueprintNextRequirement, GetTotalRemainingMaterials), 4.4, §8 (site record), 9.2, §11 (StepAdvanced, Completed), amendment Q1–Q21 (cancel returns everything; Bagless cannot deposit).
**Depends on:** Section 7.

### Files

```
Public/BuildingFramework/BlueprintSiteActor.h          Private/BuildingFramework/BlueprintSiteActor.cpp   (the shell from BU5 is filled)
Private/BuildingFramework/BuildingSubsystemBlueprints.cpp   (new)
```

### BU8.1 — Pure blueprint rules (header additions to `UDA_BlueprintDefinition`)

```cpp
    // A filled slot is remembered as one number (step * 1000 + slot); 1000 slots per step is far above any structure.
    static int32 makeSlotKey(int32 stepIndex, int32 slotIndex){
        return stepIndex * 1000 + slotIndex;
    }

    // 3.9: what the open step still needs. Pure, the same on the host (records) and a client (the replicated site).
    FS_BlueprintRequirement getRequirement(int32 stepIndex, const TArray<int32>& filledSlotKeys) const;
    // The first unfilled slot of the open step that takes this item, or INDEX_NONE.
    int32 findOpenSlotFor(int32 stepIndex, const TArray<int32>& filledSlotKeys, FName itemId) const;
    bool isStepComplete(int32 stepIndex, const TArray<int32>& filledSlotKeys) const;
```

`DA_BlueprintDefinition.cpp`:

```cpp
FS_BlueprintRequirement UDA_BlueprintDefinition::getRequirement(int32 stepIndex, const TArray<int32>& filledSlotKeys) const{
    FS_BlueprintRequirement requirement;
    requirement.stepIndex = stepIndex;
    requirement.stepCount = steps.Num();
    requirement.isComplete = stepIndex >= steps.Num();
    if(requirement.isComplete){
        return requirement;
    }
    TMap<FName, int32> needs;
    const TArray<FS_BlueprintSlot>& slots = steps[stepIndex].slots;
    for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
        if(!filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            needs.FindOrAdd(slots[slotIndex].acceptedItemId) += slots[slotIndex].quantity;
        }
    }
    for(const TPair<FName, int32>& need : needs){
        FS_BuildMaterialCost line;
        line.itemId = need.Key;
        line.quantity = need.Value;
        requirement.openStepNeeds.Add(line);
    }
    return requirement;
}

int32 UDA_BlueprintDefinition::findOpenSlotFor(int32 stepIndex, const TArray<int32>& filledSlotKeys, FName itemId) const{
    if(!steps.IsValidIndex(stepIndex)){
        return INDEX_NONE;
    }
    const TArray<FS_BlueprintSlot>& slots = steps[stepIndex].slots;
    for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
        if(slots[slotIndex].acceptedItemId == itemId && !filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            return slotIndex;
        }
    }
    return INDEX_NONE;
}

bool UDA_BlueprintDefinition::isStepComplete(int32 stepIndex, const TArray<int32>& filledSlotKeys) const{
    if(!steps.IsValidIndex(stepIndex)){
        return true;
    }
    for(int32 slotIndex = 0; slotIndex < steps[stepIndex].slots.Num(); slotIndex++){
        if(!filledSlotKeys.Contains(makeSlotKey(stepIndex, slotIndex))){
            return false;
        }
    }
    return true;
}
```

> The designer's example of 3.9 is data, not code: a house of 50 logs, 4 half logs and 10 quarter logs is authored as step 0 = 20 Log slots, step 1 = 2 LogHalf slots, step 2 = 30 Log slots + 10 LogQuarter slots, step 3 = 2 LogHalf slots. After 20 logs `findOpenSlotFor(…, Log)` answers `INDEX_NONE` until both half logs are in.

### BU8.2 — `ABlueprintSiteActor` (B01 4.4)

`Public/BuildingFramework/BlueprintSiteActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "BlueprintSiteActor.generated.h"

class UDA_BlueprintDefinition;
class UStaticMeshComponent;

// B01 4.4: a placed prebuilt blueprint. Shows the full preview and the filled slots, accepts deposits through Doc B18's
// Press interaction (tag Interaction.Deposit, allowed while carrying: BD29). Its record in the carrier is the truth.
UCLASS(Blueprintable)
class THEAWAKEN_API ABlueprintSiteActor : public AActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    ABlueprintSiteActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Host, before FinishSpawning, and after every deposit.
    void applyRecord(const FS_BlueprintSiteRecord& record);

    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getSiteId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    const UDA_BlueprintDefinition* findDefinition() const;
    // B01 GetBlueprintNextRequirement, readable on every machine from replicated state (the prompt of 3.9).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BlueprintRequirement getNextRequirement() const;

    // ---- IBPI_Interactable (Doc B18 3.2): Press, no lock ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

protected:
    void rebuildMeshes();

    UFUNCTION()
    void OnRep_stepIndex();
    UFUNCTION()
    void OnRep_filledSlotKeys();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<USceneComponent> root;
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> previewMesh;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> filledMeshes;

    UPROPERTY(Replicated) FGuid siteId;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) bool hasSecondTransform = false;
    UPROPERTY(Replicated) FTransform secondTransform;
    UPROPERTY(ReplicatedUsing = OnRep_stepIndex) int32 stepIndex = 0;
    UPROPERTY(ReplicatedUsing = OnRep_filledSlotKeys) TArray<int32> filledSlotKeys;
};
```

`Private/BuildingFramework/BlueprintSiteActor.cpp`

```cpp
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

ABlueprintSiteActor::ABlueprintSiteActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);
    root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(root);
    previewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Preview"));
    previewMesh->SetupAttachment(root);
    // Focusable by Doc B18's trace (interactionChannel, ECC_GameTraceChannel1 by default), blocks nothing else.
    previewMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    previewMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    previewMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // B18: "interactables must OVERLAP it"
    previewMesh->SetGenerateOverlapEvents(false);
}

void ABlueprintSiteActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, siteId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, hasSecondTransform, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABlueprintSiteActor, secondTransform, COND_InitialOnly);
    DOREPLIFETIME(ABlueprintSiteActor, stepIndex);
    DOREPLIFETIME(ABlueprintSiteActor, filledSlotKeys);
}

void ABlueprintSiteActor::applyRecord(const FS_BlueprintSiteRecord& record){
    siteId = record.siteId;
    definitionId = record.definitionId;
    hasSecondTransform = record.hasSecondTransform;
    secondTransform = record.secondTransform;
    stepIndex = record.stepIndex;
    filledSlotKeys.Reset();
    for(const FS_BlueprintFilledSlot& filled : record.filledSlots){
        filledSlotKeys.Add(UDA_BlueprintDefinition::makeSlotKey(filled.stepIndex, filled.slotIndex));
    }
    if(HasActorBegunPlay()){
        rebuildMeshes();   // the host's own view; clients rebuild in OnRep
    }
}

void ABlueprintSiteActor::BeginPlay(){
    Super::BeginPlay();
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->registerSiteView(this);   // a client's preview checks against loaded sites
    }
    if(const UDA_BlueprintDefinition* definition = findDefinition()){
        previewMesh->SetStaticMesh(definition->previewMesh.LoadSynchronous());
        if(UMaterialInterface* material = UBuildingSettings::get()->previewMaterial.LoadSynchronous()){
            previewMesh->SetMaterial(0, material);   // translucent: "the full preview of the finished structure" (3.8)
        }
    }
    rebuildMeshes();
}

void ABlueprintSiteActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->unregisterSiteView(this);
    }
    Super::EndPlay(EndPlayReason);
}

void ABlueprintSiteActor::OnRep_stepIndex(){
    rebuildMeshes();
}

void ABlueprintSiteActor::OnRep_filledSlotKeys(){
    rebuildMeshes();
}

void ABlueprintSiteActor::rebuildMeshes(){
    for(UStaticMeshComponent* component : filledMeshes){
        if(component != nullptr){
            component->DestroyComponent();
        }
    }
    filledMeshes.Reset();
    const UDA_BlueprintDefinition* definition = findDefinition();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(definition == nullptr || catalog == nullptr){
        return;
    }
    for(const int32 key : filledSlotKeys){
        const FS_BlueprintSlot* slot = definition->findSlot(key / 1000, key % 1000);
        const UDA_BuildingPieceDefinition* piece = slot != nullptr ? catalog->getPiece(slot->pieceDefinitionId) : nullptr;
        if(piece == nullptr){
            continue;
        }
        UStaticMeshComponent* component = NewObject<UStaticMeshComponent>(this);
        component->SetStaticMesh(piece->mesh.LoadSynchronous());
        component->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // a filled slot is drawn; it is not a piece yet
        component->SetupAttachment(root);
        component->RegisterComponent();
        component->SetWorldTransform(definition->getSlotWorldTransform(*slot, GetActorTransform(), secondTransform));
        filledMeshes.Add(component);
    }
}

FGuid ABlueprintSiteActor::getSiteId() const{
    return siteId;
}

FName ABlueprintSiteActor::getDefinitionId() const{
    return definitionId;
}

const UDA_BlueprintDefinition* ABlueprintSiteActor::findDefinition() const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getBlueprint(definitionId) : nullptr;
}

FS_BlueprintRequirement ABlueprintSiteActor::getNextRequirement() const{
    const UDA_BlueprintDefinition* definition = findDefinition();
    return definition != nullptr ? definition->getRequirement(stepIndex, filledSlotKeys) : FS_BlueprintRequirement();
}

FGameplayTag ABlueprintSiteActor::getInteractionTag_Implementation() const{
    return T_Interaction_Deposit;
}

E_InteractionKind ABlueprintSiteActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;   // "press E on the blueprint" (3.8)
}

bool ABlueprintSiteActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(UBuildingSubsystem::toPlayerState(instigator));
    if(inventory == nullptr || !inventory->hasBag()){
        failReason = T_Interaction_FailReason_NotAllowedInState;   // a Bagless player cannot deposit (amendment Q1-Q21)
        return false;
    }
    return true;
}

FS_InteractionPrompt ABlueprintSiteActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Building.Prompt.Deposit");   // a text key (R10 3.3); Doc B17 shows getNextRequirement beside it
    prompt.objectName = definitionId;
    return prompt;
}

void ABlueprintSiteActor::interact_Implementation(AActor* instigator){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    APlayerState* player = UBuildingSubsystem::toPlayerState(instigator);
    if(building == nullptr || player == nullptr){
        return;
    }
    // B18 already checked range, line of sight, state and hands (Interaction.Deposit is allowed while carrying).
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    const FS_BuildCommandResult result = building->depositToBlueprint(player, siteId, NAME_None, options);
    if(!result.succeeded()){
        building->notifyRefusal(player, result.failReasonTag);
    }
}

E_InteractionLockPolicy ABlueprintSiteActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ABlueprintSiteActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ABlueprintSiteActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ABlueprintSiteActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}
```

### BU8.3 — Header additions to `UBuildingSubsystem` (public)

```cpp
    // ---- Section 8: prebuilt blueprints (host unless noted) ----
    // Places a site after the whole-structure test of 3.9 (S4-F02). Nothing is spent.
    FS_BuildCommandResult requestPlaceBlueprint(APlayerState* player, FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // B01 DepositToBlueprint. itemId None = whatever fits: what is in the hands first, then the bag (3.4, BD11).
    FS_BuildCommandResult depositToBlueprint(APlayerState* player, const FGuid& siteId, FName itemId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Returns every deposited item (amendment Q1-Q21). Never refused for holding items. A Bagless player may cancel.
    FS_BuildCommandResult cancelBlueprint(APlayerState* player, const FGuid& siteId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Turns a finished site into pieces. Called by the last deposit and by Awaken.Build.CompleteBlueprint.
    void completeBlueprint(const FGuid& siteId, APlayerState* player);
    // B01 GetBlueprintNextRequirement. Every machine (a client reads the replicated site).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BlueprintRequirement getBlueprintNextRequirement(const FGuid& siteId) const;
    // B01 GetTotalRemainingMaterials (3.11): every unfinished blueprint in the world. Every machine (the carrier replicates it).
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildMaterialCost> getTotalRemainingMaterials() const;
    // The test of 3.9, also used by the preview. Empty tag = the finished structure would stand.
    FGameplayTag checkBlueprintSite(const UDA_BlueprintDefinition& blueprint, const FTransform& transform, const FTransform& secondTransform) const;
    ABlueprintSiteActor* findSiteActor(const FGuid& siteId) const;
    // A client's loaded site registers itself (the host fills siteViews when it spawns them).
    void registerSiteView(ABlueprintSiteActor* site);
    void unregisterSiteView(ABlueprintSiteActor* site);
    // Tells the requesting player why (Section 12 sends it to their machine). Host.
    void notifyRefusal(APlayerState* player, const FGameplayTag& reason) const;
```

Protected:

```cpp
    ABlueprintSiteActor* spawnSiteView(const FS_BlueprintSiteRecord& record);
    void recomputeTotals();
    TMap<FGuid, TWeakObjectPtr<ABlueprintSiteActor>> siteViews;
```

### BU8.4 — `BuildingSubsystemBlueprints.cpp`

First one addition to `checkOverlap` (BU5.3), right after the host's loop over `carrier->sites`: a client has no records, so it checks the loaded site actors instead (otherwise its preview is green where the host refuses):

```cpp
    if(!isServer()){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        for(const TPair<FGuid, TWeakObjectPtr<ABlueprintSiteActor>>& site : siteViews){
            const UDA_BlueprintDefinition* blueprint = site.Value.IsValid() ? site.Value->findDefinition() : nullptr;
            if(blueprint != nullptr && blueprint->siteBounds.IsValid
                && FBuildingGeometry::intersects(inner, FBuildingGeometry::makeBox(site.Value->GetActorTransform(), blueprint->siteBounds), 0.0f)){
                return T_Building_FailReason_Overlapping;
            }
        }
    }
```

Then the file itself:

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

FGameplayTag UBuildingSubsystem::checkBlueprintSite(const UDA_BlueprintDefinition& blueprint, const FTransform& transform, const FTransform& secondTransform) const{
    const UBuildingSettings* settings = UBuildingSettings::get();
    // A trial graph: the finished structure's slot pieces, plus the existing pieces they touch (fixed at their real scores).
    // Phase 1 builds every node and edge, phase 2 scores, phase 3 judges: the slot order never changes the answer.
    FBuildingSupportGraph trial;
    TArray<FGuid> slotIds;
    TArray<FS_BuildingBox> slotBoxes;
    TArray<const UDA_BuildingPieceDefinition*> slotPieces;
    for(const FS_BlueprintStep& step : blueprint.steps){
        for(const FS_BlueprintSlot& slot : step.slots){
            const UDA_BuildingPieceDefinition* piece = getPieceDefinition(slot.pieceDefinitionId);
            if(piece == nullptr){
                return T_Building_FailReason_NotFound;
            }
            const FS_BuildingBox box = makePieceBox(*piece, blueprint.getSlotWorldTransform(slot, transform, secondTransform));
            const FGameplayTag overlap = checkOverlap(box, piece->attachmentMethod == E_AttachmentMethod::Ground, {});
            if(overlap.IsValid()){
                return overlap;
            }
            const FGameplayTag keepOut = checkKeepOut(box);
            if(keepOut.IsValid()){
                return keepOut;
            }
            const FS_GroundContact ground = probeGround(box);
            if(ground.touchesIce && piece->attachmentMethod == E_AttachmentMethod::Ground){
                return T_Building_FailReason_NoValidSupport;
            }
            FS_BuildingSupportNode node;
            node.id = FGuid::NewGuid();
            node.isAnchor = ground.touchesGround;   // a source: rests on terrain (BD35)
            node.providesSupport = piece->providesSupport;
            node.falloff = piece->integrityFalloffPerHop;
            node.collapseThreshold = piece->collapseThreshold;
            trial.addNode(node);

            TArray<FS_BuildingNeighbour> neighbours;
            gatherNeighbours(box, settings->contactTolerance, neighbours);
            for(const FS_BuildingNeighbour& neighbour : neighbours){
                if(!trial.contains(neighbour.id)){
                    FS_BuildingSupportNode existing;
                    existing.id = neighbour.id;
                    existing.providesSupport = neighbour.providesSupport;
                    existing.score = neighbour.score;   // a fixed supporter: its score is what it is now
                    existing.collapseThreshold = -1.0f;
                    trial.addNode(existing);
                }
                if(FBuildingGeometry::canSupport(neighbour.box, neighbour.providesSupport, box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(neighbour.id, node.id);
                }
            }
            for(int32 other = 0; other < slotIds.Num(); other++){
                if(!FBuildingGeometry::intersects(slotBoxes[other], box, settings->contactTolerance)){
                    continue;
                }
                if(FBuildingGeometry::canSupport(slotBoxes[other], slotPieces[other]->providesSupport, box, piece->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(slotIds[other], node.id);
                }
                if(FBuildingGeometry::canSupport(box, piece->providesSupport, slotBoxes[other], slotPieces[other]->canHangBelow, settings->supportVerticalTolerance)){
                    trial.addEdge(node.id, slotIds[other]);
                }
            }
            slotIds.Add(node.id);
            slotBoxes.Add(box);
            slotPieces.Add(piece);
        }
    }
    TArray<FGuid> changed;
    for(const FGuid& slotId : slotIds){
        trial.computeOnAttach(slotId, changed);
    }
    for(const FGuid& slotId : slotIds){
        const FS_BuildingSupportNode* node = trial.find(slotId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            return T_Building_FailReason_NoValidSupport;   // "a player cannot pay for a house that falls when it is finished" (S4-F02)
        }
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::requestPlaceBlueprint(APlayerState* player, FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform, const FS_BuildCheckOptions& options){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(blueprintId) : nullptr;
    if(!isServer() || blueprint == nullptr || (blueprint->isLine && !hasSecondTransform)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    flushIntegrity();   // the structure test reads settled scores only
    // Doc02 19.6: the host sanitises what the client sent (BD4: yaw only; no scale; no NaN).
    const FTransform siteTransform = sanitiseTransform(transform);
    const FTransform cleanSecond = sanitiseTransform(secondTransform);
    if(transform.ContainsNaN() || secondTransform.ContainsNaN()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, siteTransform.GetLocation(), UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(!options.skipUnlock && !isUnlocked(blueprint->requiredBlueprintTag)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_BlueprintLocked);
    }
    const FGameplayTag structure = checkBlueprintSite(*blueprint, siteTransform, cleanSecond);
    if(structure.IsValid()){
        BUILD_LOG(Log, this, "Blueprint %s refused: %s", *blueprintId.ToString(), *structure.ToString());
        return FS_BuildCommandResult::refusal(structure);
    }
    FS_BlueprintSiteRecord record;
    record.siteId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = blueprintId;
    record.transform = siteTransform;
    record.hasSecondTransform = hasSecondTransform;
    record.secondTransform = cleanSecond;
    record.placementNumber = getCarrier()->takePlacementNumber();
    getCarrier()->sites.Add(record.siteId, record);
    spawnSiteView(record);
    recomputeTotals();
    FS_BuildCommandResult result;
    result.id = record.siteId;
    return result;
}

ABlueprintSiteActor* UBuildingSubsystem::spawnSiteView(const FS_BlueprintSiteRecord& record){
    UWorld* world = GetWorld();
    if(world == nullptr || !isAreaLoaded(record.transform.GetLocation())){
        return nullptr;
    }
    ABlueprintSiteActor* actor = world->SpawnActorDeferred<ABlueprintSiteActor>(ABlueprintSiteActor::StaticClass(), record.transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->applyRecord(record);
    actor->FinishSpawning(record.transform);
    siteViews.Add(record.siteId, actor);
    return actor;
}

void UBuildingSubsystem::registerSiteView(ABlueprintSiteActor* site){
    if(site != nullptr && !isServer()){
        siteViews.Add(site->getSiteId(), site);
    }
}

void UBuildingSubsystem::unregisterSiteView(ABlueprintSiteActor* site){
    if(site != nullptr && !isServer()){
        siteViews.Remove(site->getSiteId());
    }
}

ABlueprintSiteActor* UBuildingSubsystem::findSiteActor(const FGuid& siteId) const{
    const TWeakObjectPtr<ABlueprintSiteActor>* found = siteViews.Find(siteId);
    return found != nullptr ? found->Get() : nullptr;
}

FS_BuildCommandResult UBuildingSubsystem::depositToBlueprint(APlayerState* player, const FGuid& siteId, FName itemId, const FS_BuildCheckOptions& options){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    FS_BlueprintSiteRecord* record = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = record != nullptr && catalog != nullptr ? catalog->getBlueprint(record->definitionId) : nullptr;
    if(record == nullptr || blueprint == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        // Bagless cannot deposit (amendment); hands may be full (Doc B18 10, S4-F08): the hand check is not part of checkPlayer.
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, true, findSiteActor(siteId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }else if(!options.skipCost){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        if(inventory == nullptr || !inventory->hasBag()){
            return FS_BuildCommandResult::refusal(T_Interaction_FailReason_NotAllowedInState);   // the rule holds when B18 asks too
        }
    }
    const UCarryComponent* carry = UCarryComponent::findFor(player);
    TArray<int32> filled;
    for(const FS_BlueprintFilledSlot& slot : record->filledSlots){
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(slot.stepIndex, slot.slotIndex));
    }
    int32 deposited = 0;
    // True when the open step does need something (that matches itemId): then a refusal means "you lack it", not "not needed".
    bool openStepNeedsIt = false;
    while(record->stepIndex < blueprint->steps.Num()){
        const TArray<FS_BlueprintSlot>& slots = blueprint->steps[record->stepIndex].slots;
        int32 chosen = INDEX_NONE;
        // Two passes: first a slot whose item is in the hands (3.4: hands first), then any slot the bag can pay.
        for(int32 pass = 0; pass < 2 && chosen == INDEX_NONE; pass++){
            for(int32 slotIndex = 0; slotIndex < slots.Num(); slotIndex++){
                const FS_BlueprintSlot& slot = slots[slotIndex];
                if(filled.Contains(UDA_BlueprintDefinition::makeSlotKey(record->stepIndex, slotIndex))){
                    continue;
                }
                if(!itemId.IsNone() && slot.acceptedItemId != itemId){
                    continue;
                }
                openStepNeedsIt = true;
                const bool inHands = carry != nullptr && carry->getCarriedItemsForCost(slot.acceptedItemId) > 0;
                if(pass == 0 && !inHands){
                    continue;
                }
                if(options.skipCost || countAvailable(player, slot.acceptedItemId) >= slot.quantity){
                    chosen = slotIndex;
                    break;
                }
            }
        }
        if(chosen == INDEX_NONE){
            break;   // nothing the player has fits the open step (3.9: it says what it needs next)
        }
        const FS_BlueprintSlot& slot = slots[chosen];
        if(!options.skipCost){
            consumeMaterials(player, {FS_BuildMaterialCost{slot.acceptedItemId, slot.quantity}});   // hands first, then bag
        }
        FS_BlueprintFilledSlot filledSlot;
        filledSlot.stepIndex = record->stepIndex;
        filledSlot.slotIndex = chosen;
        filledSlot.depositedEntry = makeStackEntry(slot.acceptedItemId, slot.quantity);
        record->filledSlots.Add(filledSlot);
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(record->stepIndex, chosen));
        deposited += slot.quantity;
        if(blueprint->isStepComplete(record->stepIndex, filled)){
            record->stepIndex++;   // the next step opens (3.9)
            FS_BuildBlueprintMessage message;
            message.siteId = siteId;
            message.stepIndex = record->stepIndex;
            broadcast(T_Building_Blueprint_StepAdvanced, message);
            raiseCosmetic(T_Cosmetic_Event_Building_BlueprintStep, record->transform.GetLocation(), player != nullptr ? player->GetPawn() : nullptr);
        }
        if(!UBuildingSettings::get()->depositAllPerPress){
            break;
        }
    }
    if(deposited == 0){
        return FS_BuildCommandResult::refusal(openStepNeedsIt ? T_Building_FailReason_InsufficientMaterials : T_Building_FailReason_ItemNotNeeded);
    }
    if(ABlueprintSiteActor* actor = findSiteActor(siteId)){
        actor->applyRecord(*record);
    }
    recomputeTotals();
    FS_BuildCommandResult result;
    result.id = siteId;
    result.quantity = deposited;
    if(record->stepIndex >= blueprint->steps.Num()){
        completeBlueprint(siteId, player);   // record is invalid after this line
    }
    return result;
}

void UBuildingSubsystem::completeBlueprint(const FGuid& siteId, APlayerState* player){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* found = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = found != nullptr && catalog != nullptr ? catalog->getBlueprint(found->definitionId) : nullptr;
    if(found == nullptr || blueprint == nullptr){
        return;
    }
    flushIntegrity();   // attach passes need settled scores (see requestPlacePiece)
    const FS_BlueprintSiteRecord site = *found;
    TArray<FGuid> newIds;
    TMap<FIntPoint, FGuid> pieceOfSlot;
    for(int32 stepIndex = 0; stepIndex < blueprint->steps.Num(); stepIndex++){
        for(int32 slotIndex = 0; slotIndex < blueprint->steps[stepIndex].slots.Num(); slotIndex++){
            const FS_BlueprintSlot& slot = blueprint->steps[stepIndex].slots[slotIndex];
            const UDA_BuildingPieceDefinition* piece = getPieceDefinition(slot.pieceDefinitionId);
            if(piece == nullptr){
                continue;
            }
            FS_PieceSaveRecord record;
            record.pieceId = FGuid::NewGuid();
            record.definitionId = piece->pieceId;
            record.transform = blueprint->getSlotWorldTransform(slot, site.transform, site.secondTransform);
            record.currentDurability = piece->maxDurability;
            record.owningPlayerId = getCharacterIdOf(player);
            record.placementNumber = carrier->takePlacementNumber();
            record.builtFromBlueprint = true;   // half refund (3.6), saved (S4-F20)
            const FS_GroundContact ground = probeGround(makePieceBox(*piece, record.transform));
            record.isAnchor = ground.touchesGround && piece->attachmentMethod == E_AttachmentMethod::Ground && piece->isAnchorCapable;
            record.restsOnGround = ground.touchesGround;
            record.spentMaterials = {FS_BuildMaterialCost{slot.acceptedItemId, slot.quantity}};
            record.structureId = siteId;   // BD37: the half refund is counted over the whole structure
            registerPieceRecord(record);
            newIds.Add(record.pieceId);
            pieceOfSlot.Add(FIntPoint(stepIndex, slotIndex), record.pieceId);
        }
    }
    TArray<FGuid> changed;
    for(const FGuid& pieceId : newIds){
        graph.computeOnAttach(pieceId, changed);
    }
    for(const FGuid& pieceId : newIds){
        if(const FS_PieceSaveRecord* record = findPieceRecord(pieceId)){
            spawnViewFor(*record);
        }
        const FS_BuildingSupportNode* node = graph.find(pieceId);
        if(node != nullptr && !node->isAnchor && node->score <= node->collapseThreshold){
            pendingCollapses.Add(pieceId, FGuid());   // the world changed since the site was tested: normal rules apply
        }
    }
    for(const FGuid& changedId : changed){
        syncIntegrityToActor(changedId);
    }
    if(pendingCollapses.Num() > 0){
        ensureIntegrityTicker();
    }
    onBlueprintCompletedLine(site, *blueprint, pieceOfSlot);   // Section 9: a prebuilt line gets its line record
    carrier->sites.Remove(siteId);
    TWeakObjectPtr<ABlueprintSiteActor> siteActor;
    if(siteViews.RemoveAndCopyValue(siteId, siteActor) && siteActor.IsValid()){
        siteActor->Destroy();
    }
    recomputeTotals();
    FS_BuildBlueprintMessage message;
    message.siteId = siteId;
    message.stepIndex = blueprint->steps.Num();
    broadcast(T_Building_Blueprint_Completed, message);
    raiseCosmetic(T_Cosmetic_Event_Building_PiecePlaced, site.transform.GetLocation(), player != nullptr ? player->GetPawn() : nullptr);
    BUILD_LOG(Log, this, "Blueprint %s completed: %d pieces", *site.definitionId.ToString(), newIds.Num());
}

FS_BuildCommandResult UBuildingSubsystem::cancelBlueprint(APlayerState* player, const FGuid& siteId, const FS_BuildCheckOptions& options){
    UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* found = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    if(found == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    const FS_BlueprintSiteRecord site = *found;
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, site.transform.GetLocation(), UBuildingSettings::get()->useRange, false, findSiteActor(siteId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    TArray<FS_InventoryEntry> entries;
    int32 total = 0;
    for(const FS_BlueprintFilledSlot& filled : site.filledSlots){
        entries.Add(filled.depositedEntry);
        total += filled.depositedEntry.totalQuantity;
    }
    returnItems(player, entries, site.transform.GetLocation());   // every deposited item (designer-confirmed)
    carrier->sites.Remove(siteId);
    TWeakObjectPtr<ABlueprintSiteActor> siteActor;
    if(siteViews.RemoveAndCopyValue(siteId, siteActor) && siteActor.IsValid()){
        siteActor->Destroy();
    }
    recomputeTotals();
    FS_BuildCommandResult result;
    result.id = siteId;
    result.quantity = total;
    return result;
}

FS_BlueprintRequirement UBuildingSubsystem::getBlueprintNextRequirement(const FGuid& siteId) const{
    if(const ABlueprintSiteActor* actor = findSiteActor(siteId)){
        return actor->getNextRequirement();
    }
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    const FS_BlueprintSiteRecord* record = carrier != nullptr ? carrier->sites.Find(siteId) : nullptr;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BlueprintDefinition* blueprint = record != nullptr && catalog != nullptr ? catalog->getBlueprint(record->definitionId) : nullptr;
    if(blueprint == nullptr){
        return FS_BlueprintRequirement();
    }
    TArray<int32> filled;
    for(const FS_BlueprintFilledSlot& slot : record->filledSlots){
        filled.Add(UDA_BlueprintDefinition::makeSlotKey(slot.stepIndex, slot.slotIndex));
    }
    return blueprint->getRequirement(record->stepIndex, filled);
}

TArray<FS_BuildMaterialCost> UBuildingSubsystem::getTotalRemainingMaterials() const{
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    return carrier != nullptr ? carrier->getRemainingMaterials() : TArray<FS_BuildMaterialCost>();
}

void UBuildingSubsystem::recomputeTotals(){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(carrier == nullptr || catalog == nullptr){
        return;
    }
    // 3.11: refreshed when a blueprint changes, never every frame.
    TMap<FName, int32> remaining;
    for(const TPair<FGuid, FS_BlueprintSiteRecord>& site : carrier->sites){
        const UDA_BlueprintDefinition* blueprint = catalog->getBlueprint(site.Value.definitionId);
        if(blueprint == nullptr){
            continue;
        }
        for(const FS_BuildMaterialCost& line : blueprint->getTotalMaterials()){
            remaining.FindOrAdd(line.itemId) += line.quantity;
        }
        for(const FS_BlueprintFilledSlot& filled : site.Value.filledSlots){
            remaining.FindOrAdd(filled.depositedEntry.itemId) -= filled.depositedEntry.totalQuantity;
        }
    }
    TArray<FS_BuildMaterialCost> totals;
    for(const TPair<FName, int32>& line : remaining){
        if(line.Value > 0){
            totals.Add(FS_BuildMaterialCost{line.Key, line.Value});
        }
    }
    totals.Sort([](const FS_BuildMaterialCost& first, const FS_BuildMaterialCost& second){
        return first.itemId.LexicalLess(second.itemId);
    });
    carrier->setRemainingMaterials(totals);
}

void UBuildingSubsystem::notifyRefusal(APlayerState* player, const FGameplayTag& reason) const{
    // Section 12 adds the client RPC. Until then the refusal is logged.
    BUILD_LOG(Log, this, "Refused for %s: %s", *GetNameSafe(player), *reason.ToString());
}
```

**Header addition** (protected) for the Section 9 hook called in `completeBlueprint`, with an empty body at the end of this file (Section 9 replaces it):

```cpp
    void onBlueprintCompletedLine(const FS_BlueprintSiteRecord& site, const UDA_BlueprintDefinition& blueprint, const TMap<FIntPoint, FGuid>& pieceOfSlot);
```

```cpp
void UBuildingSubsystem::onBlueprintCompletedLine(const FS_BlueprintSiteRecord& site, const UDA_BlueprintDefinition& blueprint, const TMap<FIntPoint, FGuid>& pieceOfSlot){
    // Section 9.
}
```

> `FS_BuildMaterialCost{itemId, quantity}` aggregate initialization works because the struct has only two `UPROPERTY` fields with defaults and no constructor. If your compiler refuses it (some UHT versions add a constructor), write a two-line helper `makeCost(itemId, quantity)`.

### BU8.5 — Content

- Add `Interaction.Deposit` to `allowedWhileCarrying` in the `DA_InteractionSettings` asset (`/Game/Awaken/Interaction`), BD29.
- `DA_Blueprint_LogShelter.siteBounds`: a box that contains every slot (used for the overlap of later pieces and sites).

### Verify (Section 8)
Tier 1: `getRequirement` on the designer's example (BU8.1 note) — after 20 logs the open step needs `LogHalf 2` only.
World tests (BU14.6) "Blueprint":
- The LogShelter on the floor: placed with nothing spent; totals = 6 Log + 2 LogHalf.
- Carry 2 logs (B07 has two carry slots) and deposit: 2 deposited from the hands, `stepIndex` still 0. Deposit again with empty hands: `InsufficientMaterials` (the step needs logs the player does not have). Logs are heavy, so they never come from the bag (S4-F01): hand the test player two more by `beginCarry` and deposit again; step 0 completes and `Building.Blueprint.StepAdvanced` is raised.
- Fill step 0, then `depositToBlueprint(player, site, "Log")` for step 1: refused `ItemNotNeeded` (step 1 wants `LogHalf`).
- Complete: 8 pieces exist, all `builtFromBlueprint`, the site is gone, totals empty, `Building.Blueprint.Completed` raised.
- Cancel a half-filled site as a Bagless player: every deposited log lies loose at the site.
- A site placed so that step 0 hangs over a cliff: `NoValidSupport`, no site exists.

### Handoff
Doc B17 builds the totals widget from `getTotalRemainingMaterials` + `UBuildingRegistryCarrierComponent::onTotalsChanged`, and the deposit prompt from `getNextRequirement`. Doc B22's `Awaken.Build.CompleteBlueprint` is in BU14.1.

---

# SECTION 9 — Two-Point Lines (Ropes and Sliders)

**Goal:** a manual rope is placed between two supported pieces in two presses; a prebuilt slider is a blueprint with two ends; a line is registered and saved like a piece and is removed when an end goes.
**Spec:** B01 3.13 (PROPOSED; A103 S4-F16, F23, F33; A102 ST-06), §8 (`SecondTransform`, `S_LineRecord`), 3.14; Doc B09 3.4–3.6, 3.10 (B09 owns what a line *does*).
**Depends on:** Section 8.

### The check order for a two-point request (3.13; first failure wins)

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | Player checks against the **second** point; the first point must be the one the host holds for this player (BD22) | `Interaction.FailReason.*`, `Building.FailReason.NotFound` |
| 1 | Unlocked | `BlueprintLocked` |
| 2 | Manual rope only: the cost (hands, then bag) | `InsufficientMaterials` |
| 3 | Each end touches a placed piece, and they are two different pieces | `NoValidSupport` |
| 4 | Distance ≤ the definition's `maxLineDistance` (B09: rope 30 m, slider 60 m) | `TooFar` |
| 5 | A sphere sweep from end to end hits nothing but the two end pieces | `LineBlocked` |
| 6 | Deduct last, register the line, `Building.Piece.Placed` (id = the line id), `Cosmetic.Event.Building.LinkPlaced` | — |

A height difference never refuses a line (3.13); it only decides which way it runs (B09).

### Files

```
Public/BuildingFramework/BuildingLineActor.h      Private/BuildingFramework/BuildingLineActor.cpp   (the BU5 shell is filled)
Private/BuildingFramework/BuildingSubsystemLines.cpp                                                (new)
```

### BU9.1 — `ABuildingLineActor` (BD21)

`Public/BuildingFramework/BuildingLineActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingLineActor.generated.h"

class UStaticMeshComponent;

// B01 3.13: the loaded view of one line record. Building owns placing, checking, building and saving it; Doc B09 owns
// travel, direction and what happens to items on it (B09 subclasses this, or points the definition at its own class).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingLineActor : public AActor{
    GENERATED_BODY()

public:
    ABuildingLineActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, before FinishSpawning.
    void applyRecord(const FS_LineRecord& record);

    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FGuid getLineId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FName getDefinitionId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FVector getPointA() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FVector getPointB() const;

protected:
    void layoutCable();

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> cable;
    UPROPERTY(Replicated) FGuid lineId;
    UPROPERTY(Replicated) FName definitionId;
    UPROPERTY(Replicated) FVector_NetQuantize10 pointA = FVector::ZeroVector;
    UPROPERTY(Replicated) FVector_NetQuantize10 pointB = FVector::ZeroVector;
};
```

`Private/BuildingFramework/BuildingLineActor.cpp`

```cpp
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ABuildingLineActor::ABuildingLineActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);
    cable = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cable"));
    SetRootComponent(cable);
    // Focusable by Doc B18's trace (DA_InteractionSettings::interactionChannel, ECC_GameTraceChannel1 by default) for B09's
    // ride interaction; it blocks nobody and no line of sight.
    cable->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    cable->SetCollisionResponseToAllChannels(ECR_Ignore);
    cable->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // B18: "interactables must OVERLAP it"
}

void ABuildingLineActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, lineId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, pointA, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, pointB, COND_InitialOnly);
}

void ABuildingLineActor::applyRecord(const FS_LineRecord& record){
    lineId = record.lineId;
    definitionId = record.definitionId;
    pointA = record.pointA;
    pointB = record.pointB;
}

void ABuildingLineActor::BeginPlay(){
    Super::BeginPlay();
    layoutCable();
}

void ABuildingLineActor::layoutCable(){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    if(definition == nullptr){
        return;
    }
    UStaticMesh* mesh = definition->mesh.LoadSynchronous();
    cable->SetStaticMesh(mesh);
    // A mesh modelled along +X, one unit long per its bounds, is stretched from A to B.
    const FVector span = FVector(pointB) - FVector(pointA);
    const float meshLength = mesh != nullptr ? FMath::Max(1.0f, static_cast<float>(mesh->GetBoundingBox().GetSize().X)) : 100.0f;
    SetActorLocationAndRotation((FVector(pointA) + FVector(pointB)) * 0.5f, span.Rotation());
    SetActorScale3D(FVector(span.Size() / meshLength, 1.0f, 1.0f));
}

FGuid ABuildingLineActor::getLineId() const{
    return lineId;
}

FName ABuildingLineActor::getDefinitionId() const{
    return definitionId;
}

FVector ABuildingLineActor::getPointA() const{
    return pointA;
}

FVector ABuildingLineActor::getPointB() const{
    return pointB;
}
```

### BU9.2 — Header additions to `UBuildingSubsystem`

Public:

```cpp
    // ---- Section 9: two-point lines (3.13) ----
    // The first press with the rope tool: fixes the first end, held on the host for this player only, never saved (S4-F33).
    FS_BuildCommandResult fixLineStart(APlayerState* player, FName definitionId, const FVector& point, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Discards the held first point. Called by a cancel, and by the pawn's EndPlay (death, Downed, disconnect, scene: BU12.4).
    void cancelLineStart(APlayerState* player);
    const FS_LineRecord* findLineRecord(const FGuid& lineId) const;
    // 3.13 steps 4 and 5. endA / endB may be invalid (a prebuilt line before its ends exist).
    // ignoreActor: the requester's pawn, standing at one end.
    FGameplayTag checkLineGeometry(const UDA_BuildingPieceDefinition& definition, const FVector& pointA, const FVector& pointB, const FGuid& endA, const FGuid& endB, const AActor* ignoreActor = nullptr) const;
```

Protected:

```cpp
    struct FS_PendingLineStart{
        FName definitionId;
        FVector point = FVector::ZeroVector;
        FGuid endPieceId;
    };
    // The placed piece a line end touches (within contactTolerance), or an invalid id.
    FGuid findEndPieceAt(const FVector& point) const;
    void registerLine(const FS_LineRecord& record);
    ABuildingLineActor* spawnLineView(const FS_LineRecord& record);

    TMap<TWeakObjectPtr<APlayerState>, FS_PendingLineStart> pendingLineStarts;
    TMap<FGuid, TWeakObjectPtr<ABuildingLineActor>> lineViews;
```

### BU9.3 — `BuildingSubsystemLines.cpp`

Delete the two stub bodies at the end of `BuildingSubsystemPlacement.cpp`, the empty `removeLinesAttachedTo` in `BuildingSubsystemIntegrity.cpp` and the empty `onBlueprintCompletedLine` in `BuildingSubsystemBlueprints.cpp`; the real ones are here.

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace{
    FS_BuildValidationResult refuseLine(const FGameplayTag& reason){
        FS_BuildValidationResult result;
        result.failReasonTag = reason;
        return result;
    }
}

FGuid UBuildingSubsystem::findEndPieceAt(const FVector& point) const{
    const float tolerance = UBuildingSettings::get()->contactTolerance;
    FS_BuildingBox probe;
    probe.center = point;
    probe.extent = FVector(tolerance + 5.0f);
    TArray<FS_BuildingNeighbour> neighbours;
    gatherNeighbours(probe, tolerance, neighbours);
    for(const FS_BuildingNeighbour& neighbour : neighbours){
        if(neighbour.providesSupport){
            return neighbour.id;   // a supported log, a post: something a rope can be fixed to
        }
    }
    return FGuid();
}

FGameplayTag UBuildingSubsystem::checkLineGeometry(const UDA_BuildingPieceDefinition& definition, const FVector& pointA, const FVector& pointB, const FGuid& endA, const FGuid& endB, const AActor* ignoreActor) const{
    if(FVector::Dist(pointA, pointB) > definition.maxLineDistance){
        return T_Building_FailReason_TooFar;
    }
    UWorld* world = GetWorld();
    if(world == nullptr){
        return FGameplayTag();
    }
    const float radius = UBuildingSettings::get()->lineSweepRadius;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingLineSweep), false);
    if(ignoreActor != nullptr){
        params.AddIgnoredActor(ignoreActor);   // the player who fixes the rope stands at its end
    }
    for(const FGuid& end : {endA, endB}){
        if(const ABuildingPieceActor* actor = findPieceActor(end)){
            params.AddIgnoredActor(actor);   // "apart from the two end structures themselves"
        }
    }
    // Start and stop a little inside the span, so the sweep does not begin inside the end posts' surfaces.
    const FVector direction = (pointB - pointA).GetSafeNormal();
    const FVector start = pointA + direction * radius * 2.0f;
    const FVector stop = pointB - direction * radius * 2.0f;
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    FHitResult hit;
    if(world->SweepSingleByObjectType(hit, start, stop, FQuat::Identity, objects, FCollisionShape::MakeSphere(radius), params)){
        return T_Building_FailReason_LineBlocked;   // anything in the way makes the preview red (Doc B09 3.5)
    }
    return FGameplayTag();
}

FS_BuildCommandResult UBuildingSubsystem::fixLineStart(APlayerState* player, FName definitionId, const FVector& point, const FS_BuildCheckOptions& options){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(definitionId);
    if(!isServer() || definition == nullptr || !definition->isTwoPoint() || player == nullptr){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, point, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(!options.skipUnlock && !isUnlocked(definition->requiredBlueprintTag)){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_BlueprintLocked);
    }
    const FGuid endPiece = findEndPieceAt(point);
    if(!endPiece.IsValid()){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NoValidSupport);
    }
    FS_PendingLineStart start;
    start.definitionId = definitionId;
    start.point = point;
    start.endPieceId = endPiece;
    pendingLineStarts.Add(player, start);   // nothing is spent: cost is deducted only on a full pass
    FS_BuildCommandResult result;
    result.id = endPiece;
    return result;
}

void UBuildingSubsystem::cancelLineStart(APlayerState* player){
    if(player != nullptr && pendingLineStarts.Remove(player) > 0){
        BUILD_LOG(Log, this, "Line start of %s discarded (3.13 S4-F33)", *GetNameSafe(player));
    }
    // Starts of players who are gone (the PlayerState of a disconnected client) are dropped too.
    for(auto iterator = pendingLineStarts.CreateIterator(); iterator; ++iterator){
        if(!iterator->Key.IsValid()){
            iterator.RemoveCurrent();
            BUILD_LOG(Log, this, "Line start of a player who left discarded (3.13 S4-F33)");
        }
    }
}

FS_BuildValidationResult UBuildingSubsystem::validateLinePlacement(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildCheckOptions& options, const UDA_BuildingPieceDefinition& definition) const{
    if(!request.hasSecondTransform){
        return refuseLine(T_Building_FailReason_NotFound);
    }
    const FVector pointA = request.proposedTransform.GetLocation();
    const FVector pointB = request.secondTransform.GetLocation();
    if(request.proposedTransform.ContainsNaN() || request.secondTransform.ContainsNaN()){
        return refuseLine(T_Building_FailReason_NotFound);
    }
    // 0. Player checks (A103 S4-F23), and the held first point on the host. A client's preview has no held point.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, pointB, UBuildingSettings::get()->placeRange, true, nullptr);
        if(playerReason.IsValid()){
            return refuseLine(playerReason);
        }
        if(isServer()){
            const FS_PendingLineStart* start = pendingLineStarts.Find(player);
            if(start == nullptr || start->definitionId != definition.pieceId || FVector::Dist(start->point, pointA) > UBuildingSettings::get()->lineStartTolerance){
                return refuseLine(T_Building_FailReason_NotFound);
            }
        }
    }
    // 1. Unlocked. 2. Cost (a manual rope; a prebuilt line is a blueprint site instead).
    if(!options.skipUnlock && !isUnlocked(definition.requiredBlueprintTag)){
        return refuseLine(T_Building_FailReason_BlueprintLocked);
    }
    if(!options.skipCost && !hasMaterials(player, definition.materialCost)){
        return refuseLine(T_Building_FailReason_InsufficientMaterials);
    }
    // 3. Each end valid: it touches a placed piece; two different pieces.
    const FGuid endA = findEndPieceAt(pointA);
    const FGuid endB = findEndPieceAt(pointB);
    if(!endA.IsValid() || !endB.IsValid() || endA == endB){
        return refuseLine(T_Building_FailReason_NoValidSupport);
    }
    // 4. Distance. 5. A clear line.
    const FGameplayTag geometry = checkLineGeometry(definition, pointA, pointB, endA, endB, player != nullptr ? player->GetPawn() : nullptr);
    if(geometry.IsValid()){
        return refuseLine(geometry);
    }
    FS_BuildValidationResult result;
    result.isValid = true;
    result.resolvedTransform = request.proposedTransform;
    result.lineEndPieceIdA = endA;
    result.lineEndPieceIdB = endB;
    return result;
}

FS_BuildValidationResult UBuildingSubsystem::placeLine(APlayerState* player, const FS_BuildPlacementRequest& request, const FS_BuildValidationResult& validation, const FS_BuildCheckOptions& options, FGuid& outLineId){
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(request.definitionId);
    if(!options.skipCost){
        consumeMaterials(player, definition->materialCost);   // 6. last
    }
    FS_LineRecord record;
    record.lineId = FGuid::NewGuid();   // Doc02 19.3 kind 2
    record.definitionId = request.definitionId;
    record.endPieceIdA = validation.lineEndPieceIdA;
    record.endPieceIdB = validation.lineEndPieceIdB;
    record.pointA = request.proposedTransform.GetLocation();
    record.pointB = request.secondTransform.GetLocation();
    record.placementNumber = getCarrier()->takePlacementNumber();
    registerLine(record);
    pendingLineStarts.Remove(player);
    outLineId = record.lineId;

    FS_BuildPieceMessage message;
    message.pieceId = record.lineId;
    message.definitionId = record.definitionId;
    message.owningPlayerId = getCharacterIdOf(player);
    message.location = (record.pointA + record.pointB) * 0.5f;
    broadcast(T_Building_Piece_Placed, message);
    raiseCosmetic(T_Cosmetic_Event_Building_LinkPlaced, message.location, player != nullptr ? player->GetPawn() : nullptr);
    return validation;
}

void UBuildingSubsystem::registerLine(const FS_LineRecord& record){
    getCarrier()->lines.Add(record.lineId, record);
    spawnLineView(record);
}

ABuildingLineActor* UBuildingSubsystem::spawnLineView(const FS_LineRecord& record){
    UWorld* world = GetWorld();
    const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
    if(world == nullptr || definition == nullptr || !isAreaLoaded(record.pointA)){
        return nullptr;
    }
    UClass* actorClass = definition->lineActorClass.LoadSynchronous();
    if(actorClass == nullptr){
        actorClass = ABuildingLineActor::StaticClass();   // Doc B09 points lineActorClass at its own subclass
    }
    const FTransform transform((record.pointA + record.pointB) * 0.5f);
    ABuildingLineActor* actor = world->SpawnActorDeferred<ABuildingLineActor>(actorClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->applyRecord(record);
    actor->FinishSpawning(transform);
    lineViews.Add(record.lineId, actor);
    return actor;
}

const FS_LineRecord* UBuildingSubsystem::findLineRecord(const FGuid& lineId) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    return carrier != nullptr ? carrier->lines.Find(lineId) : nullptr;
}

void UBuildingSubsystem::removeLinesAttachedTo(const FGuid& pieceId){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(carrier == nullptr){
        return;
    }
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_LineRecord>& line : carrier->lines){
        if(line.Value.endPieceIdA == pieceId || line.Value.endPieceIdB == pieceId){
            doomed.Add(line.Key);
        }
    }
    for(const FGuid& lineId : doomed){
        carrier->lines.Remove(lineId);   // no refund of its own (S4-F16)
        TWeakObjectPtr<ABuildingLineActor> actor;
        if(lineViews.RemoveAndCopyValue(lineId, actor) && actor.IsValid()){
            actor->Destroy();   // Doc B09's EndPlay drops what was on it at the break point (ST-06)
        }
        BUILD_LOG(Log, this, "Line %s removed: its end %s is gone (3.13)", *lineId.ToString(), *pieceId.ToString());
    }
    // A held first point on that piece is discarded too (S4-F33).
    for(auto iterator = pendingLineStarts.CreateIterator(); iterator; ++iterator){
        if(iterator->Value.endPieceId == pieceId){
            iterator.RemoveCurrent();
        }
    }
}

void UBuildingSubsystem::onBlueprintCompletedLine(const FS_BlueprintSiteRecord& site, const UDA_BlueprintDefinition& blueprint, const TMap<FIntPoint, FGuid>& pieceOfSlot){
    if(!blueprint.isLine){
        return;
    }
    const FGuid* endA = pieceOfSlot.Find(blueprint.lineEndSlotA);
    const FGuid* endB = pieceOfSlot.Find(blueprint.lineEndSlotB);
    const FS_PieceSaveRecord* recordA = endA != nullptr ? findPieceRecord(*endA) : nullptr;
    const FS_PieceSaveRecord* recordB = endB != nullptr ? findPieceRecord(*endB) : nullptr;
    const UDA_BuildingPieceDefinition* pieceA = recordA != nullptr ? getPieceDefinition(recordA->definitionId) : nullptr;
    const UDA_BuildingPieceDefinition* pieceB = recordB != nullptr ? getPieceDefinition(recordB->definitionId) : nullptr;
    if(pieceA == nullptr || pieceB == nullptr){
        return;
    }
    FS_LineRecord record;
    record.lineId = FGuid::NewGuid();
    record.definitionId = blueprint.lineDefinitionId;
    record.endPieceIdA = *endA;
    record.endPieceIdB = *endB;
    // The line runs between the tops of the two end pieces.
    record.pointA = recordA->transform.TransformPosition(FVector(0.0f, 0.0f, pieceA->supportBounds.Max.Z));
    record.pointB = recordB->transform.TransformPosition(FVector(0.0f, 0.0f, pieceB->supportBounds.Max.Z));
    record.placementNumber = getCarrier()->takePlacementNumber();
    registerLine(record);
}
```

### BU9.4 — A prebuilt line is checked too (addition to `requestPlaceBlueprint`)

In `BuildingSubsystemBlueprints.cpp`, right after the `checkBlueprintSite` call:

```cpp
    if(blueprint->isLine){
        // 3.13 steps 4 and 5 for the slider: the distance and a clear span between the tops of the two end slots.
        const UDA_BuildingPieceDefinition* lineDefinition = getPieceDefinition(blueprint->lineDefinitionId);
        const FS_BlueprintSlot* slotA = blueprint->findSlot(blueprint->lineEndSlotA.X, blueprint->lineEndSlotA.Y);
        const FS_BlueprintSlot* slotB = blueprint->findSlot(blueprint->lineEndSlotB.X, blueprint->lineEndSlotB.Y);
        const UDA_BuildingPieceDefinition* pieceA = slotA != nullptr ? getPieceDefinition(slotA->pieceDefinitionId) : nullptr;
        const UDA_BuildingPieceDefinition* pieceB = slotB != nullptr ? getPieceDefinition(slotB->pieceDefinitionId) : nullptr;
        if(lineDefinition == nullptr || pieceA == nullptr || pieceB == nullptr){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
        }
        const FVector pointA = blueprint->getSlotWorldTransform(*slotA, siteTransform, cleanSecond).TransformPosition(FVector(0.0f, 0.0f, pieceA->supportBounds.Max.Z));
        const FVector pointB = blueprint->getSlotWorldTransform(*slotB, siteTransform, cleanSecond).TransformPosition(FVector(0.0f, 0.0f, pieceB->supportBounds.Max.Z));
        const FGameplayTag line = checkLineGeometry(*lineDefinition, pointA, pointB, FGuid(), FGuid(), player != nullptr ? player->GetPawn() : nullptr);
        if(line.IsValid()){
            return FS_BuildCommandResult::refusal(line);
        }
    }
```

### Verify (Section 9)
World tests (BU14.6) "Lines":
- Two foundations 10 m apart, a wall on each. `fixLineStart(Rope, top of wall 1)` succeeds; `requestPlacePiece` with both points: a line record links the two walls, `getCarrier()->lines.Num() == 1`, the cost is gone.
- The same request without a held start: `NotFound`. Walls 40 m apart (rope 30 m): `TooFar`, nothing spent. A third wall between them: `LineBlocked`.
- Demolish wall 1: the line record is gone, no refund for it, wall 2 still stands.

### Handoff
Doc B09 owns `TransportLinkActor` behaviour: subclass `ABuildingLineActor` and point the rope definition's `lineActorClass` at it, register a use on both end pieces while a rider or a packet is on the line (BD12: hand demolition of an end is then refused, S4-F16), and drop items at the break point in its `EndPlay`.

---

# SECTION 10 — Light-Emitting Pieces and Fuel

**Goal:** torches, campfires and lanterns light and go out; fueled ones burn against the game clock with no tick and keep the right fuel across saves, sleeps and unloads.
**Spec:** B01 3.7 (A95 CF6, A103 S4-F09/F25), §7 `Building.Light.*`, §11; Doc02 19.4; Doc B11 (toggle pattern); Doc B10 3.3 (reads `isLit`); Doc R12 3.6 (sleep skip).
**Depends on:** Section 9.

### The rules, stated once

- Fuel is game seconds of burning (BD17). The record stores `currentFuelRemaining` valid at `savedGameTime`. While lit: remaining = that − (now − savedGameTime), never below zero. Nothing ticks.
- Lighting a fueled light with no fuel is refused (`Building.FailReason.NoFuel`). An Infinite light (`requiresFuel` off) has no fuel at all.
- The host schedules the moment the fuel ends with R12's scheduler (`UTimeSubsystem::scheduleAt`). A sleep skip moves the clock through the same absolute time, so the light goes out at the right moment (Doc R12 3.6).
- On load: a lit light whose fuel ran out while the game was saved loads extinguished and raises `Building.Light.Extinguished` **once** (S4-F25).
- Doc B10 reads the same flag through B11's `IBPI_InteractableToggle::getCurrentState` (3.7: "no separate light-state").

### Files

```
Public/BuildingFramework/BuildingLightPieceActor.h      Private/BuildingFramework/BuildingLightPieceActor.cpp   (new)
Private/BuildingFramework/BuildingSubsystemLights.cpp                                                           (new)
```

### BU10.1 — `ABuildingLightPieceActor` (BD18)

`Public/BuildingFramework/BuildingLightPieceActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "BuildingLightPieceActor.generated.h"

class UPointLightComponent;

// B01 3.7: a torch, campfire or lantern. The same class serves Fueled and Infinite lights; the definition decides.
// Press = light / put out (Doc B11 toggle pattern, Doc B18 Press, no lock). Refuel is its own request (serverRefuelLight).
UCLASS(Blueprintable)
class THEAWAKEN_API ABuildingLightPieceActor : public ABuildingPieceActor, public IBPI_Interactable, public IBPI_InteractableToggle{
    GENERATED_BODY()

public:
    ABuildingLightPieceActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state) override;
    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

    // Host, from UBuildingSubsystem.
    void setLightState(bool lit, float fuelAtReference, int64 referenceGameTime);
    // Every machine: the fuel left now (the UI's fuel bar), from replicated values.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") float getFuelRemainingNow() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool getIsLit() const;
    // Blueprint hook: swap the flame effect, play the ignite sound locally.
    UFUNCTION(BlueprintImplementableEvent, Category = "Awaken|Building") void onLightChanged(bool lit);

    // ---- IBPI_Interactable ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableToggle (Doc B11): Doc B10 reads getCurrentState as "IsLit" ----
    virtual bool getCurrentState_Implementation() const override;
    virtual bool requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason) override;

protected:
    void applyLightLook();

    UFUNCTION()
    void OnRep_isLit(bool wasLit);

    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UPointLightComponent> light;
    UPROPERTY(ReplicatedUsing = OnRep_isLit) bool isLit = false;
    UPROPERTY(Replicated) float fuelAtReference = 0.0f;
    UPROPERTY(Replicated) int64 referenceGameTime = 0;
};
```

`Private/BuildingFramework/BuildingLightPieceActor.cpp`

```cpp
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/PointLightComponent.h"
#include "Net/UnrealNetwork.h"

ABuildingLightPieceActor::ABuildingLightPieceActor(){
    light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
    light->SetupAttachment(GetRootComponent());
    light->SetVisibility(false);
}

void ABuildingLightPieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ABuildingLightPieceActor, isLit);
    DOREPLIFETIME(ABuildingLightPieceActor, fuelAtReference);
    DOREPLIFETIME(ABuildingLightPieceActor, referenceGameTime);
}

void ABuildingLightPieceActor::initializeFromRecord(const FS_PieceSaveRecord& record, float integrityScore, E_PieceIntegrityState state){
    Super::initializeFromRecord(record, integrityScore, state);
    isLit = record.isLit;
    fuelAtReference = record.currentFuelRemaining;
    referenceGameTime = record.savedGameTime;
}

void ABuildingLightPieceActor::BeginPlay(){
    Super::BeginPlay();
    applyLightLook();
}

void ABuildingLightPieceActor::applyLightLook(){
    if(const UDA_BuildingPieceDefinition* definition = findDefinition()){
        light->SetAttenuationRadius(definition->lightRadius);
        light->SetIntensity(definition->lightIntensity);
        light->SetLightColor(definition->lightColor);
    }
    light->SetVisibility(isLit);
}

void ABuildingLightPieceActor::setLightState(bool lit, float fuel, int64 time){
    wakeForChange();
    const bool wasLit = isLit;
    isLit = lit;
    fuelAtReference = fuel;
    referenceGameTime = time;
    light->SetVisibility(isLit);
    if(wasLit != isLit){
        onLightChanged(isLit);   // the host's own flame; clients call it from OnRep. Doc R15 / R09 listen to the message
    }
}

float ABuildingLightPieceActor::getFuelRemainingNow() const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(building == nullptr || definition == nullptr){
        return 0.0f;
    }
    return UBuildingSubsystem::computeFuelRemaining(isLit, definition->requiresFuel, fuelAtReference, referenceGameTime, building->getGameTimeNow());
}

bool ABuildingLightPieceActor::getIsLit() const{
    return isLit;
}

void ABuildingLightPieceActor::OnRep_isLit(bool wasLit){
    light->SetVisibility(isLit);
    if(wasLit == isLit){
        return;
    }
    onLightChanged(isLit);
    // Local on every machine from replicated state (Doc02 19.2): VFX, Audio and Doc B10 on that machine.
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        FS_BuildLightMessage message;
        message.pieceId = getPieceId();
        message.isInfinite = definition != nullptr && definition->isInfiniteLight();
        building->broadcast(isLit ? T_Building_Light_Lit : T_Building_Light_Extinguished, message);
    }
}

void ABuildingLightPieceActor::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const{
    Super::GetOwnedGameplayTags(TagContainer);
    TagContainer.AddTag(isLit ? T_Building_Light_Lit : T_Building_Light_Extinguished);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr){
        TagContainer.AddTag(definition->requiresFuel ? T_Building_Light_Fueled : T_Building_Light_Infinite);
    }
}

FGameplayTag ABuildingLightPieceActor::getInteractionTag_Implementation() const{
    return T_Interaction_FireSource;   // Doc B11's tag for fires and lights
}

E_InteractionKind ABuildingLightPieceActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool ABuildingLightPieceActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(!isLit && definition != nullptr && definition->requiresFuel && getFuelRemainingNow() <= 0.0f){
        failReason = T_Building_FailReason_NoFuel;   // the prompt shows why; refuel first
        return false;
    }
    return true;
}

FS_InteractionPrompt ABuildingLightPieceActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = isLit ? TEXT("Building.Prompt.Extinguish") : TEXT("Building.Prompt.Light");   // text keys (R10 3.3)
    prompt.objectName = getDefinitionId();
    return prompt;
}

void ABuildingLightPieceActor::interact_Implementation(AActor* instigator){
    FGameplayTag failReason;
    if(!requestToggle_Implementation(instigator, failReason)){
        if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
            building->notifyRefusal(UBuildingSubsystem::toPlayerState(instigator), failReason);
        }
    }
}

E_InteractionLockPolicy ABuildingLightPieceActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool ABuildingLightPieceActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ABuildingLightPieceActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ABuildingLightPieceActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}

bool ABuildingLightPieceActor::getCurrentState_Implementation() const{
    return isLit;
}

bool ABuildingLightPieceActor::requestToggle_Implementation(AActor* instigator, FGameplayTag& failReason){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !HasAuthority()){
        return false;
    }
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;   // Doc B18 already checked range, line of sight and state
    const FS_BuildCommandResult result = building->setLightLit(UBuildingSubsystem::toPlayerState(instigator), getPieceId(), !isLit, options);
    failReason = result.failReasonTag;
    return result.succeeded();
}
```

`wakeForChange` is `protected` in the base, so the subclass may call it.

### BU10.2 — Header additions to `UBuildingSubsystem`

Public:

```cpp
    // ---- Section 10: lights (3.7) ----
    FS_BuildCommandResult setLightLit(APlayerState* player, const FGuid& pieceId, bool lit, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // One fuel item from the hands, then the bag (3.7: "restoring FuelRemaining rather than requiring full replacement").
    FS_BuildCommandResult refuelLight(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options = FS_BuildCheckOptions());
    // Pure (tests). BD17.
    static float computeFuelRemaining(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime, int64 now);
    float getFuelRemaining(const FGuid& pieceId) const;
    // Doc R12's GameTime (Doc02 19.4). Tests set testGameTime instead.
    int64 getGameTimeNow() const;
    TOptional<int64> testGameTime;
```

Protected:

```cpp
    void scheduleExtinguish(const FGuid& pieceId);
    void onExtinguishDue(const FS_TimerHandle& handle, int64 gameTime);
    // raiseMessage false is never used today; kept so a restore could stay silent if the designer asks.
    void extinguishLight(const FGuid& pieceId, bool raiseMessage);
    void raiseLightMessage(const FGuid& pieceId, bool lit) const;
    TMap<FGuid, FS_TimerHandle> lightTimers;
    TMap<FGuid, FGuid> lightOfTimer;
```

Include `"TimeFramework/01Structs/S_TimeFramework.h"` in the header (for `FS_TimerHandle`).

### BU10.3 — `BuildingSubsystemLights.cpp`

Delete the empty `cancelLightTimer` in `BuildingSubsystemIntegrity.cpp`; the real one is here.

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"

float UBuildingSubsystem::computeFuelRemaining(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime, int64 now){
    if(!requiresFuel){
        return 0.0f;   // Infinite: no fuel tracking at all
    }
    if(!isLit){
        return fuelAtReference;
    }
    return FMath::Max(0.0f, fuelAtReference - static_cast<float>(now - referenceGameTime));   // burn rate x time (A95 CF6)
}

int64 UBuildingSubsystem::getGameTimeNow() const{
    if(testGameTime.IsSet()){
        return testGameTime.GetValue();
    }
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        return time->getGameTime();
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getGameTime() : 0;
}

float UBuildingSubsystem::getFuelRemaining(const FGuid& pieceId) const{
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(definition == nullptr){
        return 0.0f;
    }
    return computeFuelRemaining(record->isLit, definition->requiresFuel, record->currentFuelRemaining, record->savedGameTime, getGameTimeNow());
}

void UBuildingSubsystem::raiseLightMessage(const FGuid& pieceId, bool lit) const{
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    FS_BuildLightMessage message;
    message.pieceId = pieceId;
    message.isInfinite = definition != nullptr && definition->isInfiniteLight();
    broadcast(lit ? T_Building_Light_Lit : T_Building_Light_Extinguished, message);   // server; clients from OnRep
}

FS_BuildCommandResult UBuildingSubsystem::setLightLit(APlayerState* player, const FGuid& pieceId, bool lit, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || !definition->emitsLight){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(record->isLit == lit){
        FS_BuildCommandResult unchanged;
        unchanged.id = pieceId;
        return unchanged;
    }
    const int64 now = getGameTimeNow();
    const float fuelNow = computeFuelRemaining(record->isLit, definition->requiresFuel, record->currentFuelRemaining, record->savedGameTime, now);
    if(lit && definition->requiresFuel && fuelNow <= 0.0f){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NoFuel);
    }
    record->currentFuelRemaining = fuelNow;   // stored with a timestamp, never ticked (3.7)
    record->savedGameTime = now;
    record->isLit = lit;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(lit, fuelNow, now);
    }
    if(lit && definition->requiresFuel){
        scheduleExtinguish(pieceId);
    }else{
        cancelLightTimer(pieceId);
    }
    raiseLightMessage(pieceId, lit);
    FS_BuildCommandResult result;
    result.id = pieceId;
    return result;
}

FS_BuildCommandResult UBuildingSubsystem::refuelLight(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || !definition->emitsLight){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!definition->requiresFuel){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_ItemNotNeeded);   // Infinite
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    const int64 now = getGameTimeNow();
    const float fuelNow = computeFuelRemaining(record->isLit, true, record->currentFuelRemaining, record->savedGameTime, now);
    if(fuelNow >= definition->fuelBurnDuration){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_ItemNotNeeded);   // already full
    }
    const TArray<FS_BuildMaterialCost> cost = {FS_BuildMaterialCost{definition->fuelItemId, 1}};
    if(!options.skipCost){
        if(!hasMaterials(player, cost)){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_InsufficientMaterials);
        }
        consumeMaterials(player, cost);   // a carried log first (heavy fuel), then the bag
    }
    record->currentFuelRemaining = FMath::Min(definition->fuelBurnDuration, fuelNow + definition->fuelSecondsPerItem);
    record->savedGameTime = now;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(record->isLit, record->currentFuelRemaining, now);
    }
    if(record->isLit){
        scheduleExtinguish(pieceId);   // the finish time moved
    }
    FS_BuildCommandResult result;
    result.id = pieceId;
    result.quantity = 1;
    return result;
}

void UBuildingSubsystem::scheduleExtinguish(const FGuid& pieceId){
    cancelLightTimer(pieceId);
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(record == nullptr || time == nullptr){
        BUILD_LOG(Warning, this, "Light %s: no Doc R12 clock, the fuel end is not scheduled", *pieceId.ToString());
        return;
    }
    // An absolute finish time on the one game clock (Doc02 19.4); a sleep skip reaches it like any other time.
    const int64 finish = record->savedGameTime + FMath::CeilToInt64(record->currentFuelRemaining);
    const FS_TimerHandle handle = time->scheduleAt(finish, FD_TimeDue::CreateUObject(this, &UBuildingSubsystem::onExtinguishDue));
    lightTimers.Add(pieceId, handle);
    lightOfTimer.Add(handle.id, pieceId);
}

void UBuildingSubsystem::onExtinguishDue(const FS_TimerHandle& handle, int64 gameTime){
    FGuid pieceId;
    if(!lightOfTimer.RemoveAndCopyValue(handle.id, pieceId)){
        return;
    }
    lightTimers.Remove(pieceId);
    if(getFuelRemaining(pieceId) <= KINDA_SMALL_NUMBER){
        extinguishLight(pieceId, true);   // FuelRemaining reached zero: out, and Building.Light.Extinguished (3.7)
    }else{
        scheduleExtinguish(pieceId);      // refuelled in between
    }
}

void UBuildingSubsystem::extinguishLight(const FGuid& pieceId, bool raiseMessage){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    if(record == nullptr){
        return;
    }
    const int64 now = getGameTimeNow();
    record->isLit = false;
    record->currentFuelRemaining = 0.0f;
    record->savedGameTime = now;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(false, 0.0f, now);
    }
    if(raiseMessage){
        raiseLightMessage(pieceId, false);
    }
}

void UBuildingSubsystem::cancelLightTimer(const FGuid& pieceId){
    FS_TimerHandle handle;
    if(lightTimers.RemoveAndCopyValue(pieceId, handle)){
        lightOfTimer.Remove(handle.id);
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(handle);
        }
    }
}
```

> `FMath::CeilToInt64` exists in UE 5.1+. If not, use `static_cast<int64>(FMath::CeilToDouble(...))`.

### Verify (Section 10)
Tier 1: `computeFuelRemaining(true, true, 100, 1000, 1060)` = 40; lit at 1000 with 100, now 1200 → 0; `(false, true, 100, 1000, 5000)` = 100; `(true, false, …)` = 0.
World tests (BU14.6) "Lights" (they set `testGameTime`; the timer path is checked in the PIE run of BU14.8):
- A placed campfire is unlit with no fuel (BD33); lighting it is refused `NoFuel`. Give 1 stick, refuel: fuel 1200. Light it at t=0; at t=600 the fuel left is 600; put it out; at t=5000 still 600.
- A lantern (Infinite) lights with no fuel and refuel is refused `ItemNotNeeded`.
- `IBPI_InteractableToggle::Execute_getCurrentState` on the campfire answers the lit state (what Doc B10 reads).

### Handoff
Doc B10's cooking gate reads `getCurrentState` on any actor implementing B11's toggle interface. Doc R15 / R09 listen to `Building.Light.Lit` / `.Extinguished` (local on every machine).

---

# SECTION 11 — Ladders and Climbing Ropes

**Goal:** the two climbing pieces of 3.15 place with the right rules and offer their route to Doc R07.
**Spec:** B01 3.15 (A117), 3.2/3.3 (leaf, never an Anchor), 3.6 (in use while climbing), 9.1 (ClimbKind, BottomAnchor, TopAnchor, ClimbSpace, bProvidesSupport), 10.1 step 4 (climb space); Doc B22 3.7 "Climbing piece".
**Depends on:** Section 10.

Most of 3.15 is already built: the fields (BU3.2), the data checks (a climbing piece gives no support, is never an Anchor, is Traversal), yaw-only placement (BD4), the climb-space check (BU5 `checkClimbSpace`), and the use registry for "a player climbing the piece" (BD12). This section adds the two remaining pieces.

### BU11.1 — A climbing rope must hang from its top (3.15)

"The top end must touch a placed piece or the ground geometry; the rope hangs straight down from there." A rope that only stands on the ground is not hanging. In `validatePlacement` (BU5), right after `checkSupport` succeeds:

```cpp
    if(definition->isClimbable() && definition->canHangBelow){
        // 3.15: a climbing rope needs something at its TOP: a piece it hangs from, or rock it is fixed to.
        const UBuildingSettings* settings = UBuildingSettings::get();
        bool topHeld = false;
        for(const FGuid& supporterId : result.supporterIds){
            const FS_BuildingBox* supporterBox = pieceBoxes.Find(supporterId);
            if(supporterBox != nullptr && supporterBox->getMinZ() >= box.getMaxZ() - settings->supportVerticalTolerance){
                topHeld = true;
                break;
            }
        }
        if(!topHeld){
            FS_BuildingBox top = box;
            top.extent.Z = settings->contactTolerance;
            top.center.Z = box.getMaxZ();
            topHeld = probeGround(top).touchesGround;
        }
        if(!topHeld){
            return refuse(T_Building_FailReason_NoValidSupport);
        }
    }
```

> On a client `pieceBoxes` is the client index (filled from loaded actors), so the preview gives the same answer.

### BU11.2 — The climb route for Doc R07 (header addition to `ABuildingPieceActor`)

```cpp
    // 3.15: the route Doc R07 climbs (bottom, top, facing), from the asset's anchors and the placed transform.
    // Always a straight vertical line (the piece is never tilted). False for a piece that cannot be climbed.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool getClimbRoute(FVector& bottom, FVector& top, FVector& facing) const;
```

```cpp
bool ABuildingPieceActor::getClimbRoute(FVector& bottom, FVector& top, FVector& facing) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition == nullptr || !definition->isClimbable()){
        return false;
    }
    bottom = GetActorTransform().TransformPosition(definition->bottomAnchor);
    top = GetActorTransform().TransformPosition(definition->topAnchor);
    facing = GetActorForwardVector();   // the climbing side is +X of the mesh, where the climb space was checked
    return true;
}
```

### What Doc R07 does (handoff, not built here)

- Define `IBPI_Climbable` in its empty `BPI_Climbable.h` (B01 6.2: owned by R07) and implement it on `ABuildingPieceActor` (or a `ABuildingClimbPieceActor` subclass that ladder definitions use) by calling `getClimbRoute`. Narrow `UDA_BuildingPieceDefinition::climbKind` to `UDA_ClimbKind` once that class exists.
- While a character climbs: `registerUse(T_Interaction_Climb, character)` on the piece; `unregisterUse` when the climb ends. Hand demolition is then refused `InUse` (3.15).
- Listen to `Building.Piece.Collapsed` / `.Destroyed`: a climber on that piece falls (R07 3.17). A collapse is never refused.
- A climb is never saved (R07 §7): no Building field.

### Verify (Section 11)
- A ladder standing on the ground against a wall: placed with score 100 (it rests on terrain, BD35), yet it holds nothing up: a floor resting only on the ladder is refused `NoValidSupport` (a leaf).
- A ladder facing a wall 20 cm away (climb space 60 cm deep): `NoClimbSpace`.
- A climbing rope with its top under a floor: placed. The same rope standing on the ground with nothing above: `NoValidSupport`.
- `getClimbRoute` on a ladder placed with yaw 90°: bottom and top differ only in Z; facing is the actor's forward vector.

### Handoff
Doc R07 has everything it needs from Building for the B22 "Climbing piece" test.

---

# SECTION 12 — The Build Component: Build Mode, the Preview, Input, Requests

**Goal:** the player enters build mode, sees a tinted preview that follows the camera, rotates it, confirms, and every action reaches the host as a gated request; refusals come back only to the requester.
**Spec:** B01 3.1, 3.5 (filtered piece list), 3.13 (two presses), 4.3, §12 (intent RPCs, rejection to the requester only, preview never replicates), §14 (preview visuals suit Blueprint), §15 (Interaction plumbing); Doc B04 3.1 (aim); Doc02 19.6.
**Depends on:** Section 11.

### Files

```
Public/BuildingFramework/BPC_BuildComponent.h       (exists, empty)    Private/BuildingFramework/BPC_BuildComponent.cpp
Public/BuildingFramework/BuildPreviewActor.h        (new)              Private/BuildingFramework/BuildPreviewActor.cpp
Public/BuildingFramework/BuildToolComponent.h, Private/.../BuildToolComponent.cpp    DELETE (TEMPORARY)
Public/GameFrameworkClassTable/AwakenCharacter.h, Private/.../AwakenCharacter.cpp    (patch, owner B19)
```

### BU12.1 — Settings additions (`UBuildingSettings`, header)

```cpp
    // ---- input (Enhanced Input). The final key map belongs to Doc B17 / R04; these are the actions Building listens to. ----
    // Added while build mode is on, above the default context, so the confirm key does not also attack.
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputMappingContext> buildMappingContext;
    UPROPERTY(Config, EditAnywhere, Category = "Input") int32 buildMappingPriority = 10;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> toggleBuildModeAction;   // in the default context
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> confirmAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> cancelAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> rotateAction;             // Axis1D
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> nextPieceAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> demolishAction;
    UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> repairAction;
```

Forward-declare `class UInputAction; class UInputMappingContext;` at the top of `UBuildingSettings.h`.

### BU12.2 — The preview actor (client only, never replicated, §12)

`Public/BuildingFramework/BuildPreviewActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildPreviewActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

// B01 3.1 / 4.3 / §12: the ghost. Exists only on the owning client, has no collision, never replicates.
// §14: the look (translucent material, tint) is a Blueprint-friendly choice: subclass it to change the presentation.
UCLASS(Blueprintable, NotPlaceable)
class THEAWAKEN_API ABuildPreviewActor : public AActor{
    GENERATED_BODY()

public:
    ABuildPreviewActor();

    void setPreviewMesh(UStaticMesh* mesh);
    // Red where it cannot be built, the same convention as blueprints (3.1).
    void setValid(bool isValid);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UStaticMeshComponent> mesh;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> tintMaterial;
};
```

`Private/BuildingFramework/BuildPreviewActor.cpp`

```cpp
#include "BuildingFramework/BuildPreviewActor.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

ABuildPreviewActor::ABuildPreviewActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    mesh->SetCastShadow(false);
    mesh->SetMobility(EComponentMobility::Movable);
}

void ABuildPreviewActor::setPreviewMesh(UStaticMesh* newMesh){
    mesh->SetStaticMesh(newMesh);
    UMaterialInterface* material = UBuildingSettings::get()->previewMaterial.LoadSynchronous();
    tintMaterial = material != nullptr ? UMaterialInstanceDynamic::Create(material, this) : nullptr;
    if(tintMaterial != nullptr && newMesh != nullptr){
        for(int32 index = 0; index < newMesh->GetStaticMaterials().Num(); index++){
            mesh->SetMaterial(index, tintMaterial);
        }
    }
}

void ABuildPreviewActor::setValid(bool isValid){
    if(tintMaterial != nullptr){
        const UBuildingSettings* settings = UBuildingSettings::get();
        tintMaterial->SetVectorParameterValue(settings->previewTintParameter, isValid ? settings->validTint : settings->invalidTint);
    }
}
```

Content: `M_BuildPreview` — translucent, unlit, a vector parameter `Tint` driving colour and opacity. Set it in the settings (`previewMaterial`).

### BU12.3 — `UBPC_BuildComponent` (B01 4.3)

`Public/BuildingFramework/BPC_BuildComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BPC_BuildComponent.generated.h"

class ABlueprintSiteActor;
class ABuildingPieceActor;
class ABuildPreviewActor;
class APlayerState;
class UInputComponent;
struct FInputActionValue;

// B01 4.3: the local player's build mode (the only per-Character class of Building). On the owning client: the state
// machine, the preview, input. On the host: the requests, gated by Doc R01's request gate and checked again by
// UBuildingSubsystem. Lives on AAwakenCharacter as `buildTool` (replaces the TEMPORARY UBuildToolComponent).
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBPC_BuildComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UBPC_BuildComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    static UBPC_BuildComponent* findFor(const APlayerState* player);

    // Local pawn only, from AAwakenCharacter::SetupPlayerInputComponent.
    void bindInput(UInputComponent* playerInputComponent);

    // ---- build mode (owning client) ----
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void enterBuildMode();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void exitBuildMode();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void toggleBuildMode();
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") bool isInBuildMode() const;
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectPiece(FName definitionId);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectBlueprint(FName blueprintId);
    // Cycles through the unlocked pieces, then the unlocked blueprints.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void selectNext();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void rotatePreview(float steps);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void confirmPlacement();
    // Discards a held first line point, else leaves build mode.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void cancelAction();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void demolishTarget();
    UFUNCTION(BlueprintCallable, Category = "Awaken|Building") void repairTarget();

    // ---- queries (owning client) ----
    // 3.5: only the pieces whose blueprint tag is unlocked. A newly found blueprint appears with no Building change.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildablePieces() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildableBlueprints() const;
    // PROPOSED T-1 (tablet, Doc B17 Step 10.12): the families with at least one unlocked tier, and the unlocked tiers of one family, lowest first.
    // A locked tier is never returned. FS_BuildTierRef lives in BuildingCatalogSubsystem.h; include it in this header.
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FName> getBuildableFamilies() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") TArray<FS_BuildTierRef> getUnlockedTiers(FName familyId) const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") FS_BuildValidationResult getPreviewResult() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Building") ABuildingPieceActor* findTargetedPiece() const;

    UPROPERTY(BlueprintAssignable, Category = "Awaken|Building") FD_BuildModeChanged onBuildModeChanged;

    // ---- requests: intent from the owning client; the host decides (§12, Doc02 19.6) ----
    UFUNCTION(Server, Reliable) void serverPlacePiece(const FS_BuildPlacementRequest& request);
    UFUNCTION(Server, Reliable) void serverFixLineStart(FName definitionId, FVector_NetQuantize10 point);
    UFUNCTION(Server, Reliable) void serverCancelLineStart();
    UFUNCTION(Server, Reliable) void serverDemolishPiece(FGuid pieceId);
    UFUNCTION(Server, Reliable) void serverRepairPiece(FGuid pieceId);
    UFUNCTION(Server, Reliable) void serverPlaceBlueprint(FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform);
    UFUNCTION(Server, Reliable) void serverCancelBlueprint(FGuid siteId);
    UFUNCTION(Server, Reliable) void serverDepositToBlueprint(FGuid siteId, FName itemId);
    UFUNCTION(Server, Reliable) void serverRefuelLight(FGuid pieceId);

    // ---- answers: only to the requester, never broadcast (§12) ----
    UFUNCTION(Client, Reliable) void clientBuildRefused(FGameplayTag reason);
    UFUNCTION(Client, Reliable) void clientLineStartAccepted(FVector_NetQuantize10 point);

protected:
    APlayerState* getPlayerState() const;
    bool isLocalOwner() const;
    // Doc R01's gate: rate limit and Downed / Restrained. False = refused and the requester was told.
    bool passGate();
    bool computeAim(FVector& outPoint) const;
    void updatePreview();
    void ensurePreviewActor();
    void destroyPreviewActor();
    void setMappingContext(bool active);

    void onRotateInput(const FInputActionValue& value);

    UPROPERTY(Transient) TObjectPtr<ABuildPreviewActor> previewActor;
    bool buildMode = false;
    FName selectedPieceId;
    FName selectedBlueprintId;
    float previewYaw = 0.0f;
    double lastCheckSeconds = 0.0;
    FS_BuildValidationResult previewResult;
    FS_BuildPlacementRequest previewRequest;
    bool hasLineStart = false;
    FVector lineStart = FVector::ZeroVector;
    // A prebuilt line (3.13, BD23): the first part's transform, held locally until the second press.
    bool hasBlueprintStart = false;
    FTransform blueprintStart;
};
```

`Private/BuildingFramework/BPC_BuildComponent.cpp`

```cpp
#include "BuildingFramework/BPC_BuildComponent.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildPreviewActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UBPC_BuildComponent::UBPC_BuildComponent(){
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;   // ticks only in build mode, on the owning client (Doc02 §5)
    SetIsReplicatedByDefault(true);                        // for the RPCs
}

UBPC_BuildComponent* UBPC_BuildComponent::findFor(const APlayerState* player){
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    return pawn != nullptr ? pawn->FindComponentByClass<UBPC_BuildComponent>() : nullptr;
}

APlayerState* UBPC_BuildComponent::getPlayerState() const{
    return UBuildingSubsystem::toPlayerState(GetOwner());
}

bool UBPC_BuildComponent::isLocalOwner() const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    return pawn != nullptr && pawn->IsLocallyControlled();
}

// ---------------------------------------------------------------- input

void UBPC_BuildComponent::bindInput(UInputComponent* playerInputComponent){
    UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(playerInputComponent);
    const UBuildingSettings* settings = UBuildingSettings::get();
    if(input == nullptr){
        BUILD_LOG(Warning, this, "bindInput: no Enhanced Input component, build input is not bound");
        return;
    }
    // Started only, never Triggered: Triggered fires every frame and would flood the host (the B18 3.4 rule).
    if(UInputAction* action = settings->toggleBuildModeAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::toggleBuildMode);
    }
    if(UInputAction* action = settings->confirmAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::confirmPlacement);
    }
    if(UInputAction* action = settings->cancelAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::cancelAction);
    }
    if(UInputAction* action = settings->rotateAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::onRotateInput);
    }
    if(UInputAction* action = settings->nextPieceAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::selectNext);
    }
    if(UInputAction* action = settings->demolishAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::demolishTarget);
    }
    if(UInputAction* action = settings->repairAction.LoadSynchronous()){
        input->BindAction(action, ETriggerEvent::Started, this, &UBPC_BuildComponent::repairTarget);
    }
}

void UBPC_BuildComponent::onRotateInput(const FInputActionValue& value){
    rotatePreview(value.Get<float>() >= 0.0f ? 1.0f : -1.0f);
}

void UBPC_BuildComponent::setMappingContext(bool active){
    const APawn* pawn = Cast<APawn>(GetOwner());
    const APlayerController* controller = pawn != nullptr ? Cast<APlayerController>(pawn->GetController()) : nullptr;
    const ULocalPlayer* localPlayer = controller != nullptr ? controller->GetLocalPlayer() : nullptr;
    UEnhancedInputLocalPlayerSubsystem* inputSubsystem = localPlayer != nullptr ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    UInputMappingContext* context = UBuildingSettings::get()->buildMappingContext.LoadSynchronous();
    if(inputSubsystem == nullptr || context == nullptr){
        return;
    }
    if(active){
        inputSubsystem->AddMappingContext(context, UBuildingSettings::get()->buildMappingPriority);
    }else{
        inputSubsystem->RemoveMappingContext(context);
    }
}

// ---------------------------------------------------------------- build mode

void UBPC_BuildComponent::enterBuildMode(){
    if(buildMode || !isLocalOwner()){
        return;
    }
    const APlayerState* player = getPlayerState();
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    const UInventoryServices* services = UInventoryServices::get(this);
    if(inventory == nullptr || !inventory->hasBag() || (services != nullptr && services->isIncapacitated(player))){
        clientBuildRefused_Implementation(T_Interaction_FailReason_NotAllowedInState);   // a Bagless player cannot build (Doc R01 3.8)
        return;
    }
    buildMode = true;
    if(selectedPieceId.IsNone() && selectedBlueprintId.IsNone()){
        selectNext();
    }
    ensurePreviewActor();
    setMappingContext(true);
    SetComponentTickEnabled(true);
    onBuildModeChanged.Broadcast(true);
}

void UBPC_BuildComponent::exitBuildMode(){
    if(!buildMode){
        return;
    }
    buildMode = false;
    hasBlueprintStart = false;
    if(hasLineStart){
        hasLineStart = false;
        serverCancelLineStart();
    }
    SetComponentTickEnabled(false);
    setMappingContext(false);
    destroyPreviewActor();
    onBuildModeChanged.Broadcast(false);
}

void UBPC_BuildComponent::toggleBuildMode(){
    if(buildMode){
        exitBuildMode();
    }else{
        enterBuildMode();
    }
}

bool UBPC_BuildComponent::isInBuildMode() const{
    return buildMode;
}

TArray<FName> UBPC_BuildComponent::getBuildablePieces() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& piece : catalog->getAllPieces()){
        // A slot-only piece (BD38) never shows here, whatever is unlocked.
        if(piece.Value != nullptr && piece.Value->manuallyBuildable && building->isUnlocked(piece.Value->requiredBlueprintTag)){
            result.Add(piece.Key);
        }
    }
    result.Sort([&catalog](const FName& first, const FName& second){
        const UDA_BuildingPieceDefinition* a = catalog->getPiece(first);
        const UDA_BuildingPieceDefinition* b = catalog->getPiece(second);
        return a->pieceCategory != b->pieceCategory ? a->pieceCategory < b->pieceCategory : first.LexicalLess(second);
    });
    return result;
}

TArray<FName> UBPC_BuildComponent::getBuildableBlueprints() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const TPair<FName, TObjectPtr<UDA_BlueprintDefinition>>& blueprint : catalog->getAllBlueprints()){
        if(blueprint.Value != nullptr && building->isUnlocked(blueprint.Value->requiredBlueprintTag)){
            result.Add(blueprint.Key);
        }
    }
    result.Sort([](const FName& first, const FName& second){
        return first.LexicalLess(second);
    });
    return result;
}

TArray<FS_BuildTierRef> UBPC_BuildComponent::getUnlockedTiers(FName familyId) const{
    TArray<FS_BuildTierRef> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(catalog == nullptr || building == nullptr){
        return result;
    }
    for(const FS_BuildTierRef& tier : catalog->getFamilyTiers(familyId)){
        if(!building->isUnlocked(tier.requiredBlueprintTag)){
            continue;
        }
        if(!tier.isBlueprint){
            // A slot-only piece (BD38) is never a tier the player can pick.
            const UDA_BuildingPieceDefinition* piece = catalog->getPiece(tier.definitionId);
            if(piece == nullptr || !piece->manuallyBuildable){
                continue;
            }
        }
        result.Add(tier);
    }
    return result;
}

TArray<FName> UBPC_BuildComponent::getBuildableFamilies() const{
    TArray<FName> result;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(catalog == nullptr){
        return result;
    }
    for(const FName& familyId : catalog->getAllFamilyIds()){
        if(getUnlockedTiers(familyId).Num() > 0){
            result.Add(familyId);
        }
    }
    result.Sort([](const FName& first, const FName& second){
        return first.LexicalLess(second);
    });
    return result;
}

void UBPC_BuildComponent::selectPiece(FName definitionId){
    selectedPieceId = definitionId;
    selectedBlueprintId = NAME_None;
    hasLineStart = false;
    if(previewActor != nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        const UDA_BuildingPieceDefinition* piece = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
        previewActor->setPreviewMesh(piece != nullptr ? piece->mesh.LoadSynchronous() : nullptr);
    }
}

void UBPC_BuildComponent::selectBlueprint(FName blueprintId){
    selectedBlueprintId = blueprintId;
    selectedPieceId = NAME_None;
    hasLineStart = false;
    hasBlueprintStart = false;
    if(previewActor != nullptr){
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(blueprintId) : nullptr;
        previewActor->setPreviewMesh(blueprint != nullptr ? blueprint->previewMesh.LoadSynchronous() : nullptr);
    }
}

void UBPC_BuildComponent::selectNext(){
    TArray<FName> choices = getBuildablePieces();
    const int32 pieceCount = choices.Num();
    choices.Append(getBuildableBlueprints());
    if(choices.Num() == 0){
        return;
    }
    const FName current = selectedPieceId.IsNone() ? selectedBlueprintId : selectedPieceId;
    const int32 next = (choices.IndexOfByKey(current) + 1) % choices.Num();
    if(next < pieceCount){
        selectPiece(choices[next]);
    }else{
        selectBlueprint(choices[next]);
    }
}

void UBPC_BuildComponent::rotatePreview(float steps){
    previewYaw = FRotator::NormalizeAxis(previewYaw + steps * UBuildingSettings::get()->previewYawStep);   // yaw only (BD4)
}

// ---------------------------------------------------------------- the preview (owning client)

void UBPC_BuildComponent::ensurePreviewActor(){
    if(previewActor != nullptr || GetWorld() == nullptr){
        return;
    }
    FActorSpawnParameters parameters;
    parameters.Owner = GetOwner();
    previewActor = GetWorld()->SpawnActor<ABuildPreviewActor>(ABuildPreviewActor::StaticClass(), FTransform::Identity, parameters);
    if(!selectedPieceId.IsNone()){
        selectPiece(selectedPieceId);
    }else if(!selectedBlueprintId.IsNone()){
        selectBlueprint(selectedBlueprintId);
    }
}

void UBPC_BuildComponent::destroyPreviewActor(){
    if(previewActor != nullptr){
        previewActor->Destroy();
        previewActor = nullptr;
    }
}

bool UBPC_BuildComponent::computeAim(FVector& outPoint) const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    UWorld* world = GetWorld();
    if(camera == nullptr || world == nullptr){
        return false;
    }
    // Doc B04 3.1: the one aim origin and direction; first person, from the head (B01 0.2).
    const FVector origin = camera->getAimTraceOrigin();
    const FVector end = origin + camera->getAimTraceDirection() * UBuildingSettings::get()->previewTraceDistance;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingPreviewAim), false, owner);
    if(previewActor != nullptr){
        params.AddIgnoredActor(previewActor);
    }
    FHitResult hit;
    outPoint = world->LineTraceSingleByChannel(hit, origin, end, ECC_Visibility, params) ? hit.ImpactPoint : end;
    return true;
}

void UBPC_BuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction){
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if(buildMode && isLocalOwner()){
        updatePreview();
    }
}

void UBPC_BuildComponent::updatePreview(){
    FVector aimPoint;
    if(previewActor == nullptr || !computeAim(aimPoint)){
        return;
    }
    const APawn* pawn = Cast<APawn>(GetOwner());
    const float yaw = (pawn != nullptr ? pawn->GetActorRotation().Yaw : 0.0f) + previewYaw;
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* piece = catalog != nullptr && !selectedPieceId.IsNone() ? catalog->getPiece(selectedPieceId) : nullptr;
    FVector location = aimPoint;
    if(piece != nullptr && piece->supportBounds.IsValid && !piece->isTwoPoint()){
        location.Z -= piece->supportBounds.Min.Z;   // the piece's bottom rests on the aimed surface
    }
    const FTransform transform(FRotator(0.0f, yaw, 0.0f), location);
    previewActor->SetActorTransform(transform);

    // canPlaceAt is not cheap: run it every previewCheckInterval, not every frame (real time, Doc02 19.4 short timer).
    const double now = GetWorld()->GetRealTimeSeconds();
    if(now - lastCheckSeconds < UBuildingSettings::get()->previewCheckInterval){
        return;
    }
    lastCheckSeconds = now;
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr){
        return;
    }
    if(piece != nullptr){
        previewRequest = FS_BuildPlacementRequest();
        previewRequest.definitionId = selectedPieceId;
        previewRequest.proposedTransform = transform;
        if(piece->isTwoPoint() && hasLineStart){
            previewRequest.proposedTransform = FTransform(lineStart);
            previewRequest.hasSecondTransform = true;
            previewRequest.secondTransform = FTransform(aimPoint);
        }
        previewResult = piece->isTwoPoint() && !hasLineStart ? FS_BuildValidationResult() : building->canPlaceAt(getPlayerState(), previewRequest);
        previewResult.isValid = previewResult.isValid || (piece->isTwoPoint() && !hasLineStart);   // the first point: any piece will do
        previewActor->setValid(previewResult.isValid);
    }else if(const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(selectedBlueprintId) : nullptr){
        previewRequest = FS_BuildPlacementRequest();
        previewRequest.proposedTransform = transform;
        previewResult = FS_BuildValidationResult();
        if(blueprint->isLine && !hasBlueprintStart){
            previewResult.isValid = building->isUnlocked(blueprint->requiredBlueprintTag);   // the first part: checked with the second
            previewActor->setValid(previewResult.isValid);
            return;
        }
        const FTransform first = hasBlueprintStart ? blueprintStart : transform;
        const FGameplayTag reason = building->checkBlueprintSite(*blueprint, first, transform);
        previewResult.isValid = !reason.IsValid() && building->isUnlocked(blueprint->requiredBlueprintTag);
        previewResult.failReasonTag = reason;
        previewActor->setValid(previewResult.isValid);
    }
}

FS_BuildValidationResult UBPC_BuildComponent::getPreviewResult() const{
    return previewResult;
}

ABuildingPieceActor* UBPC_BuildComponent::findTargetedPiece() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera == nullptr || GetWorld() == nullptr){
        return nullptr;
    }
    const FVector origin = camera->getAimTraceOrigin();
    const FVector end = origin + camera->getAimTraceDirection() * UBuildingSettings::get()->useRange;
    FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingTarget), false, owner);
    FHitResult hit;
    if(GetWorld()->LineTraceSingleByChannel(hit, origin, end, ECC_Visibility, params)){
        return Cast<ABuildingPieceActor>(hit.GetActor());
    }
    return nullptr;
}

// ---------------------------------------------------------------- local actions → requests

void UBPC_BuildComponent::confirmPlacement(){
    if(!buildMode){
        return;
    }
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(!selectedBlueprintId.IsNone()){
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(selectedBlueprintId) : nullptr;
        if(blueprint != nullptr && blueprint->isLine && !hasBlueprintStart){
            hasBlueprintStart = true;   // 3.13: "the player places the first part and then the other part"
            blueprintStart = previewRequest.proposedTransform;
            return;
        }
        if(hasBlueprintStart){
            serverPlaceBlueprint(selectedBlueprintId, blueprintStart, true, previewRequest.proposedTransform);
            hasBlueprintStart = false;
        }else{
            serverPlaceBlueprint(selectedBlueprintId, previewRequest.proposedTransform, false, previewRequest.proposedTransform);
        }
        return;
    }
    const UDA_BuildingPieceDefinition* piece = catalog != nullptr ? catalog->getPiece(selectedPieceId) : nullptr;
    if(piece == nullptr){
        return;
    }
    if(piece->isTwoPoint() && !hasLineStart){
        FVector aimPoint;
        if(computeAim(aimPoint)){
            serverFixLineStart(selectedPieceId, aimPoint);   // 3.13: one press with the rope tool fixes the first end
        }
        return;
    }
    // A red preview is still sent: the host's answer is the one the player sees (and the client view may be stale).
    serverPlacePiece(previewRequest);
}

void UBPC_BuildComponent::cancelAction(){
    if(hasBlueprintStart){
        hasBlueprintStart = false;   // only local: nothing was sent
        return;
    }
    if(hasLineStart){
        hasLineStart = false;
        serverCancelLineStart();   // nothing was spent (3.13)
        return;
    }
    exitBuildMode();
}

void UBPC_BuildComponent::demolishTarget(){
    if(ABuildingPieceActor* target = findTargetedPiece()){
        serverDemolishPiece(target->getPieceId());
    }
}

void UBPC_BuildComponent::repairTarget(){
    if(ABuildingPieceActor* target = findTargetedPiece()){
        serverRepairPiece(target->getPieceId());
    }
}

// ---------------------------------------------------------------- host side

bool UBPC_BuildComponent::passGate(){
    APlayerState* player = getPlayerState();
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(player);
    if(requests == nullptr){
        clientBuildRefused(T_Interaction_FailReason_NotAllowedInState);
        return false;
    }
    // One rate limit for bag, carry, crafting and building requests (R01's gate). Hands may be full: a carried log is a
    // building material (3.4), so needsHands is false; Downed / Restrained are refused.
    const FGameplayTag reason = requests->gate(false, false);
    if(reason.IsValid()){
        clientBuildRefused(reason);
        return false;
    }
    return true;
}

void UBPC_BuildComponent::serverPlacePiece_Implementation(const FS_BuildPlacementRequest& request){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    FGuid newId;
    const FS_BuildValidationResult result = building->requestPlacePiece(getPlayerState(), request, newId);
    if(!result.isValid){
        clientBuildRefused(result.failReasonTag);   // sent back only to the requester (§12)
    }
}

void UBPC_BuildComponent::serverFixLineStart_Implementation(FName definitionId, FVector_NetQuantize10 point){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->fixLineStart(getPlayerState(), definitionId, point);
    if(result.succeeded()){
        clientLineStartAccepted(point);
    }else{
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverCancelLineStart_Implementation(){
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->cancelLineStart(getPlayerState());
    }
}

void UBPC_BuildComponent::serverDemolishPiece_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestDemolishPiece(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverRepairPiece_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestRepairPiece(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverPlaceBlueprint_Implementation(FName blueprintId, const FTransform& transform, bool hasSecondTransform, const FTransform& secondTransform){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->requestPlaceBlueprint(getPlayerState(), blueprintId, transform, hasSecondTransform, secondTransform);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverCancelBlueprint_Implementation(FGuid siteId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->cancelBlueprint(getPlayerState(), siteId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverDepositToBlueprint_Implementation(FGuid siteId, FName itemId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->depositToBlueprint(getPlayerState(), siteId, itemId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::serverRefuelLight_Implementation(FGuid pieceId){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !passGate()){
        return;
    }
    const FS_BuildCommandResult result = building->refuelLight(getPlayerState(), pieceId);
    if(!result.succeeded()){
        clientBuildRefused(result.failReasonTag);
    }
}

void UBPC_BuildComponent::clientBuildRefused_Implementation(FGameplayTag reason){
    BUILD_LOG(Log, this, "Build refused: %s", *reason.ToString());   // Doc B22 3.6: the same tag the UI uses
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        FS_BuildRejectedMessage message;
        message.failReasonTag = reason;
        building->broadcast(T_Building_Placement_Rejected, message);   // local: Doc B17 tints the preview and shows the text (R10)
    }
}

void UBPC_BuildComponent::clientLineStartAccepted_Implementation(FVector_NetQuantize10 point){
    hasLineStart = true;
    lineStart = point;
}

void UBPC_BuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // Death (a new pawn), disconnect, travel: the held first point is discarded (S4-F33) and the preview goes. On a disconnect
    // the PlayerState may already be gone: cancelLineStart also drops starts whose player no longer exists. Downed keeps the
    // pawn, so Doc B02 calls cancelLineStart itself (Appendix C).
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
            building->cancelLineStart(getPlayerState());
        }
    }
    exitBuildMode();
    Super::EndPlay(EndPlayReason);
}
```

### BU12.4 — The refusal reaches the requester (replace `notifyRefusal`'s body, BU8)

```cpp
#include "BuildingFramework/BPC_BuildComponent.h"   // at the top of BuildingSubsystemBlueprints.cpp

void UBuildingSubsystem::notifyRefusal(APlayerState* player, const FGameplayTag& reason) const{
    BUILD_LOG(Log, this, "Refused for %s: %s", *GetNameSafe(player), *reason.ToString());
    if(UBPC_BuildComponent* build = UBPC_BuildComponent::findFor(player)){
        build->clientBuildRefused(reason);   // runs locally on a listen-server host, is sent to a client otherwise
    }
}
```

### BU12.5 — Replace the TEMPORARY `UBuildToolComponent` (Doc B19 patch)

1. Delete `Public/BuildingFramework/BuildToolComponent.h` and `Private/BuildingFramework/BuildToolComponent.cpp` (nothing else references them; check with a search for `BuildToolComponent`).
2. `AwakenCharacter.h`: replace `class UBuildToolComponent;` with `class UBPC_BuildComponent;` and the member type:

```cpp
    // Doc B01 4.3 (was the TEMPORARY UBuildToolComponent). Name kept so Blueprint children keep their subobject.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBPC_BuildComponent> buildTool;
```

3. `AwakenCharacter.cpp`: include `"BuildingFramework/BPC_BuildComponent.h"` instead of `BuildToolComponent.h`; the constructor line becomes `buildTool = CreateDefaultSubobject<UBPC_BuildComponent>(TEXT("BuildTool"));`; in `SetupPlayerInputComponent`, after `combat->bindInput(playerInputComponent);` add `buildTool->bindInput(playerInputComponent);`.

### BU12.6 — Content (Enhanced Input)

Under `/Game/Awaken/Input/Building`: `IA_BuildToggle` (bool), `IA_BuildConfirm` (bool, **Consume Input** on), `IA_BuildCancel`, `IA_BuildRotate` (Axis1D: mouse wheel), `IA_BuildNext`, `IA_BuildDemolish`, `IA_BuildRepair`; `IMC_Building` maps all but the toggle (the confirm on the left mouse button, so it consumes the attack key while build mode is on). Map `IA_BuildToggle` in the default context. Set all of them in *Project Settings → Awaken Building → Input*. The final keys are Doc B17's / R04's (handoff).

### Verify (Section 12)
- PIE standalone: the toggle key enters build mode, a green preview follows the camera and turns red in mid-air; the wheel turns it in 15° steps; confirm places the foundation; the left mouse button does not swing the axe while build mode is on.
- A Bagless player (`Awaken.Bag.SetBagless`): the toggle is refused with `NotAllowedInState` in the log.
- Listen server + 1 client: the client places a wall; the host sees it; a refusal (`InsufficientMaterials`) is logged **only** on the client (the host's log shows the host's own refusal line, not a client message).

### Handoff
Doc B17 builds the piece list (`getBuildablePieces`, `getBuildableBlueprints`), the reason line (`Building.Placement.Rejected` + R10's reason text), the totals widget and the fuel bar (`getFuelRemainingNow`). Doc R04 / B17 own the final key map.

---

# SECTION 13 — Save and Restore (the Contract With Doc R13)

**Goal:** the whole registry goes into the World save under one key and comes back in placement order with one full integrity pass that never collapses anything.
**Spec:** B01 §13 (A103 S4-F05, F22), 3.7 (load result), 3.14; Doc R13 (`IBPI_SaveParticipant`, World scope, `getSnapshotForSave` returns false = keep the old record); Doc B06 3.6 world step 6; Doc02 19.3.
**Depends on:** Section 12.

### The rules, stated once

- Building never touches the file. `UBuildingSaveParticipant` (World scope, key **`Building`**, version 1) hands R13 an `FS_BuildingWorldSnapshot`.
- Records omit the integrity score (§13). Light records are brought to the capture time (fuel and `savedGameTime`). A pending collapse is finished first, so a collapsing piece is written as already gone (S4-F05).
- Restore: everything is cleared, pieces are registered in **placement order** (the graph is rebuilt from contact, no edges are stored, S4-F22), **one** full pass runs, and nothing collapses at load. Sites and lines come back with the pieces; a line whose end is missing is dropped with one log line. Unknown definitions are skipped with one log line (Doc R13 3.11).
- Loose items (cut logs lying around) are not Building's and are never saved (§13). In co-op only the host writes this (Doc B06).

### Files

```
Public/BuildingFramework/BuildingSaveParticipant.h    Private/BuildingFramework/BuildingSaveParticipant.cpp   (new)
Private/BuildingFramework/BuildingSubsystemSave.cpp                                                          (new)
Public/GameFrameworkClassTable/AwakenGameState.h / .cpp           (patch, owner B19)
Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp        (patch, owner B06)
Private/GameFlowSaveSlotFramework/GameFlowSafeSpot.cpp            (optional patch, owner B06)
```

### BU13.1 — Header additions to `UBuildingSubsystem` (public)

```cpp
    // ---- Section 13: the Doc R13 contract ----
    // B01 GetSnapshotForSave. Finishes pending collapses first (so a collapsing piece is written as collapsed).
    void getSnapshotForSave(FS_BuildingWorldSnapshot& outSnapshot);
    // B01 RestoreFromSnapshot: no validation (the state was valid when saved), placement order, one full pass, no collapse.
    bool restoreFromSnapshot(const FS_BuildingWorldSnapshot& snapshot);
    // False until a restore ran or something was built: an empty registry must not overwrite a real save.
    bool isReadyForSave() const;
    // Doc B06 safe spot (GameFlowSafeSpot TODO_B01): every Save Point piece, loaded or not, with its placement number.
    void getSavePointSpots(TArray<TPair<FVector, int64>>& outSpots) const;
    // Removes every record and view. Restore and tests.
    void clearAll();
```

Protected: `bool restoredOrBuilt = false;` — and set it to `true` at the end of `registerPieceRecord` and of `requestPlaceBlueprint` (one line each).

### BU13.2 — `BuildingSubsystemSave.cpp`

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "SaveFramework/SavePoint.h"

void UBuildingSubsystem::getSnapshotForSave(FS_BuildingWorldSnapshot& outSnapshot){
    flushIntegrity();
    const UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(carrier == nullptr){
        return;
    }
    const int64 now = getGameTimeNow();
    for(const TPair<FGuid, FS_PieceSaveRecord>& entry : carrier->pieces){
        FS_PieceSaveRecord record = entry.Value;
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
        if(definition != nullptr && definition->emitsLight && definition->requiresFuel){
            // 3.7 S4-F09: isLit, the absolute game time of the save, and the fuel at that time.
            record.currentFuelRemaining = computeFuelRemaining(record.isLit, true, record.currentFuelRemaining, record.savedGameTime, now);
            record.savedGameTime = now;
        }
        outSnapshot.pieces.Add(record);
    }
    outSnapshot.pieces.Sort([](const FS_PieceSaveRecord& first, const FS_PieceSaveRecord& second){
        return first.placementNumber < second.placementNumber;
    });
    carrier->sites.GenerateValueArray(outSnapshot.sites);
    carrier->lines.GenerateValueArray(outSnapshot.lines);
    carrier->structures.GenerateValueArray(outSnapshot.structures);
    outSnapshot.nextPlacementNumber = carrier->nextPlacementNumber;
}

void UBuildingSubsystem::clearAll(){
    flushIntegrity();
    TArray<FGuid> litIds;
    lightTimers.GetKeys(litIds);
    for(const FGuid& id : litIds){
        cancelLightTimer(id);   // every timer, whether its piece has a view or not
    }
    lightTimers.Reset();
    lightOfTimer.Reset();
    TArray<FGuid> ids;
    pieceViews.GetKeys(ids);
    for(const FGuid& id : ids){
        removeView(id);
    }
    for(const TPair<FGuid, TWeakObjectPtr<ABlueprintSiteActor>>& site : siteViews){
        if(site.Value.IsValid()){
            site.Value->Destroy();
        }
    }
    for(const TPair<FGuid, TWeakObjectPtr<ABuildingLineActor>>& line : lineViews){
        if(line.Value.IsValid()){
            line.Value->Destroy();
        }
    }
    siteViews.Reset();
    lineViews.Reset();
    pendingLineStarts.Reset();
    pendingCollapses.Reset();
    graph.reset();
    pieceBoxes.Reset();
    index.Reset();
    indexCellsOf.Reset();
    if(UBuildingRegistryCarrierComponent* carrier = getCarrier()){
        carrier->pieces.Reset();
        carrier->sites.Reset();
        carrier->lines.Reset();
        carrier->structures.Reset();
        carrier->nextPlacementNumber = 1;
    }
}

bool UBuildingSubsystem::restoreFromSnapshot(const FS_BuildingWorldSnapshot& snapshot){
    if(!isServer()){
        return false;
    }
    clearAll();
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(carrier == nullptr || catalog == nullptr){
        return false;
    }
    carrier->nextPlacementNumber = snapshot.nextPlacementNumber;
    for(const FS_StructureRefundRecord& structure : snapshot.structures){
        carrier->structures.Add(structure.structureId, structure);
    }

    // 1. Pieces in placement order (S4-F22). The edges come from contact as each is registered.
    TArray<FS_PieceSaveRecord> pieces = snapshot.pieces;
    pieces.Sort([](const FS_PieceSaveRecord& first, const FS_PieceSaveRecord& second){
        return first.placementNumber < second.placementNumber;
    });
    TSet<FName> unknownLogged;
    int32 restored = 0;
    for(const FS_PieceSaveRecord& record : pieces){
        if(getPieceDefinition(record.definitionId) == nullptr){
            if(!unknownLogged.Contains(record.definitionId)){
                unknownLogged.Add(record.definitionId);
                BUILD_LOG(Warning, this, "Restore: unknown piece definition %s skipped (Doc R13 3.11)", *record.definitionId.ToString());
            }
            continue;
        }
        registerPieceRecord(record);
        restored++;
    }
    // 2. One full pass: the one place a global recompute is right (§13). It never collapses (S4-F05).
    graph.fullPass();
    for(const FS_PieceSaveRecord& record : pieces){
        if(const FS_PieceSaveRecord* registered = findPieceRecord(record.pieceId)){
            spawnViewFor(*registered);
            syncIntegrityToActor(record.pieceId);
        }
    }
    // 3. Sites, with their step and filled slots.
    for(const FS_BlueprintSiteRecord& site : snapshot.sites){
        if(catalog->getBlueprint(site.definitionId) == nullptr){
            BUILD_LOG(Warning, this, "Restore: unknown blueprint %s skipped", *site.definitionId.ToString());
            continue;
        }
        carrier->sites.Add(site.siteId, site);
        spawnSiteView(site);
    }
    // 4. Lines whose two ends exist.
    for(const FS_LineRecord& line : snapshot.lines){
        if(findPieceRecord(line.endPieceIdA) == nullptr || findPieceRecord(line.endPieceIdB) == nullptr){
            BUILD_LOG(Warning, this, "Restore: line %s dropped, an end is missing", *line.lineId.ToString());
            continue;
        }
        registerLine(line);
    }
    // 5. Lights (3.7 S4-F25): a fuel that ended while saved loads extinguished and the message is raised once.
    for(const FS_PieceSaveRecord& record : pieces){
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(record.definitionId);
        if(definition == nullptr || !definition->emitsLight || !definition->requiresFuel || !record.isLit){
            continue;
        }
        if(getFuelRemaining(record.pieceId) <= KINDA_SMALL_NUMBER){
            extinguishLight(record.pieceId, true);
        }else{
            scheduleExtinguish(record.pieceId);
        }
    }
    recomputeTotals();
    restoredOrBuilt = true;
    BUILD_LOG(Log, this, "Building restored: %d pieces, %d sites, %d lines", restored, carrier->sites.Num(), carrier->lines.Num());
    return true;
}

bool UBuildingSubsystem::isReadyForSave() const{
    return restoredOrBuilt;
}

void UBuildingSubsystem::getSavePointSpots(TArray<TPair<FVector, int64>>& outSpots) const{
    const UBuildingRegistryCarrierComponent* carrier = isServer() ? getCarrier() : nullptr;
    if(carrier == nullptr){
        return;
    }
    for(const TPair<FGuid, FS_PieceSaveRecord>& entry : carrier->pieces){
        const UDA_BuildingPieceDefinition* definition = getPieceDefinition(entry.Value.definitionId);
        const UClass* companion = definition != nullptr ? Cast<UClass>(definition->companionActorClass.ToSoftObjectPath().TryLoad()) : nullptr;
        if(companion != nullptr && companion->IsChildOf(ASavePoint::StaticClass())){
            outSpots.Add(TPair<FVector, int64>(entry.Value.transform.GetLocation(), entry.Value.placementNumber));
        }
    }
}
```

### BU13.3 — The save participant

`Public/BuildingFramework/BuildingSaveParticipant.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "BuildingSaveParticipant.generated.h"

// B01 §13: Building's World-scope save participant (key Building). On AAwakenGameState; registers with Save on the host only.
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBuildingSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UBuildingSaveParticipant();

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

`Private/BuildingFramework/BuildingSaveParticipant.cpp`

```cpp
#include "BuildingFramework/BuildingSaveParticipant.h"
#include "BuildingFramework/BuildingSubsystem.h"

UBuildingSaveParticipant::UBuildingSaveParticipant(){
    saveKey = TEXT("Building");     // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;     // host only; a client's save covers only its own character (§13, Doc B06)
    snapshotVersion = 1;
}

bool UBuildingSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !building->isReadyForSave()){
        return false;   // keep the record the file already has
    }
    FS_BuildingWorldSnapshot data;
    building->getSnapshotForSave(data);
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool UBuildingSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_BuildingWorldSnapshot* data = snapshot.GetPtr<FS_BuildingWorldSnapshot>();   // GetPtr: a renamed struct refuses, never crashes
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    return data != nullptr && building != nullptr && building->restoreFromSnapshot(*data);
}
```

> `getSnapshotForSave` on the participant is `const` (R13's interface). The subsystem's capture finishes pending collapses first, which is why the subsystem function is not `const`; reaching it through `UBuildingSubsystem::get` is fine.

### BU13.4 — Patches outside Building

**Doc B19 — `AAwakenGameState`** (next to the other World-scope participants):

```cpp
// AwakenGameState.h
class UBuildingSaveParticipant;
    UBuildingSaveParticipant* getBuildingSave() const{
        return buildingSave;
    }
    // World-scope save participant of Doc B01 (Building guide BU13). Key Building. It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBuildingSaveParticipant> buildingSave;

// AwakenGameState.cpp
#include "BuildingFramework/BuildingSaveParticipant.h"
    buildingSave = CreateDefaultSubobject<UBuildingSaveParticipant>(TEXT("BuildingSave"));
```

**Doc B06 — `GameFlowRestoreOrder.cpp`**, world step 6 gets its key:

```cpp
        rows.Add(makeStep(TEXT("6"),  TEXT("Buildings: registry, blueprint sites, one integrity pass (B01)"), TEXT("Building")));
```

**Doc B06 — `GameFlowSafeSpot.cpp`** (optional, TODO_B01): in `collectSavePoints`, first ask Building, then fall back to loaded actors:

```cpp
#include "BuildingFramework/BuildingSubsystem.h"
    // B01: the registry knows every Save Point piece, loaded or not.
    if(const UBuildingSubsystem* building = UBuildingSubsystem::get(world)){
        TArray<TPair<FVector, int64>> spots;
        building->getSavePointSpots(spots);
        if(spots.Num() > 0){
            for(const TPair<FVector, int64>& spot : spots){
                FS_GameFlowSpotCandidate candidate;
                candidate.location = spot.Key;
                candidate.placementOrder = spot.Value;
                candidates.Add(candidate);
            }
            return;
        }
    }
```

**Doc R13** (§13 IMPLEMENTATION REQUIRED): R13's spec must name Building as a snapshot source. Tell the R13 owner; no code.

### Content: the Save Point piece

`DA_Piece_SavePoint`: Decoration, Ground, `companionActorClass = SavePoint` (R13's class), `keepOutExtent` = the arrival-ground box (e.g. 150×150×100), a cost of your choice. Building seals its id and placement order into the Save Point (BD13).

### Verify (Section 13)
World test (BU14.6) "Save round trip": build foundation + wall + campfire (lit, fuel 1200 at t=0) + a half-filled site + a rope; capture at t=300; `clearAll()`; restore; then: the same piece ids, transforms, durability, `builtFromBlueprint`, `objectState`; the wall's score is equal; the site has the same step and filled slots; the line links the same ends; the campfire has 900 fuel, lit; nothing collapsed; `nextPlacementNumber` equal. A second capture at t=2000 + restore: the campfire loads extinguished and `Building.Light.Extinguished` was raised once.
PIE: `Awaken.Save.RoundTrip` (Doc R13's command) passes with buildings in the world; the B06 load trace shows `W6` before `WorldRestored` (`Awaken.GameFlow.CheckLoadOrder`).

### Handoff
R13 saves and restores Building. B06's safe-spot search sees unloaded Save Points.

---

# SECTION 14 — Dev Tools, the Debug View, Tests, the Test Map, Acceptance

**Goal:** the B22 commands and debug view, tier-1 and tier-2 automation for every section, a test map, and the two-player check.
**Spec:** Doc B22 3.2/3.4 (commands, host only, `Awaken.Build.CompleteBlueprint`, `Awaken.Build.Collapse pieceId`), 3.5 (`Awaken.Debug.Support`), 3.6 (`LogAwakenBuilding`, refusals log their tag), 3.7 (tests: "Support graph math", "Blueprint materials obtainable", "Climbing piece"; at least three tests of different kinds), 3.8 (two-player rule).
**Depends on:** Sections 0 to 13.

### Files

```
Private/BuildingFramework/DevTools/BuildingDevCommands.cpp
Private/BuildingFramework/DevTools/BuildingDebugView.cpp
Private/BuildingFramework/Tests/BuildingGraphTests.cpp        (tier 1)
Private/BuildingFramework/Tests/BuildingTestWorld.h / .cpp    (shared helper for tier 2)
Private/BuildingFramework/Tests/BuildingSpec.cpp              (tier 2)
Content: /Game/Maps/TestMap_Building
```

### BU14.1 — Dev commands (`BuildingDevCommands.cpp`)

Host only, through the subsystem's public functions, each logs its result, none saves, compiled out of Shipping, optional last argument `pN` (player index), all inside a **file-named namespace** (unity-build rule).

| Command | Does |
| --- | --- |
| `Awaken.Build.Place pieceId [free]` | Places at the player's aim (`free` = skip cost and unlock, never the support rules) |
| `Awaken.Build.List` | Every record: id, definition, score, durability, anchor, placement number |
| `Awaken.Build.Demolish [pieceId]` | Demolishes (the aimed piece when no id); prints the refusal tag or the refund |
| `Awaken.Build.Collapse pieceId` | B22: removes a piece with no refund (`Removed`) so the support can be checked; the pieces that fall are listed |
| `Awaken.Build.Damage pieceId amount` | Through `IBPI_Buildable::applyDamage` (the R03 path) |
| `Awaken.Build.SpawnSite blueprintId [free] [len=10]` | Places a site at the aim; a prebuilt line gets its second end `len` metres ahead |
| `Awaken.Build.CompleteBlueprint [siteId]` | B22: finishes the site (the aimed or nearest one) without materials |
| `Awaken.Build.Deposit [siteId]` | One deposit press as the player |
| `Awaken.Build.Totals` | `getTotalRemainingMaterials` |
| `Awaken.Build.Light pieceId on|off|refuel` | The light commands |
| `Awaken.Build.Validate` | `UBFL_BuildingValidation::validateCatalog`; prints the error count |

```cpp
// Doc B01 guide BU14.1: the Awaken.Build.* dev commands (Doc B22 3.2, 3.4). Host only, compiled out of Shipping.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "BuildingFramework/BFL_BuildingValidation.h"
#include "BuildingFramework/BlueprintSiteActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"

namespace BuildingDevCommands{
namespace{
    bool isPlayerArgument(const FString& argument){
        return argument.Len() > 1 && argument.StartsWith(TEXT("p"), ESearchCase::CaseSensitive) && argument.Mid(1).IsNumeric();
    }

    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            BUILD_LOG(Warning, world, "Host command: refused on a client");
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& argument : arguments){
            if(isPlayerArgument(argument)){
                playerIndex = FCString::Atoi(*argument.Mid(1));
            }
        }
        const AGameStateBase* gameState = world->GetGameState();
        if(gameState == nullptr || !gameState->PlayerArray.IsValidIndex(playerIndex)){
            BUILD_LOG(Warning, world, "No player %d", playerIndex);
            return nullptr;
        }
        return gameState->PlayerArray[playerIndex];
    }

    TArray<FString> plainArguments(const TArray<FString>& arguments){
        TArray<FString> plain;
        for(const FString& argument : arguments){
            if(!isPlayerArgument(argument)){
                plain.Add(argument);
            }
        }
        return plain;
    }

    // Where the player looks, from the host's view of the pawn (dev only; the real preview uses Doc B04's camera).
    bool aimPoint(APlayerState* player, FVector& outPoint, AActor** outHitActor = nullptr){
        const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
        if(pawn == nullptr){
            return false;
        }
        const FVector eye = pawn->GetPawnViewLocation();
        const FVector end = eye + pawn->GetBaseAimRotation().Vector() * 800.0f;
        FHitResult hit;
        FCollisionQueryParams params(SCENE_QUERY_STAT(BuildingDevAim), false, pawn);
        const bool hasHit = pawn->GetWorld()->LineTraceSingleByChannel(hit, eye, end, ECC_Visibility, params);
        outPoint = hasHit ? hit.ImpactPoint : end;
        if(outHitActor != nullptr){
            *outHitActor = hasHit ? hit.GetActor() : nullptr;
        }
        return true;
    }

    FGuid parseId(const FString& text){
        FGuid id;
        FGuid::Parse(text, id);
        return id;
    }

    void cmdPlace(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        FVector point;
        if(player == nullptr || building == nullptr || plain.Num() == 0 || !aimPoint(player, point)){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Place pieceId [free] [pN]");
            return;
        }
        const UDA_BuildingPieceDefinition* definition = building->getPieceDefinition(FName(*plain[0]));
        FS_BuildPlacementRequest request;
        request.definitionId = FName(*plain[0]);
        if(definition != nullptr){
            point.Z -= definition->supportBounds.Min.Z;
        }
        request.proposedTransform = FTransform(FRotator(0.0f, player->GetPawn()->GetActorRotation().Yaw, 0.0f), point);
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipCost = plain.Contains(TEXT("free"));
        options.skipUnlock = options.skipCost;
        FGuid pieceId;
        const FS_BuildValidationResult result = building->requestPlacePiece(player, request, pieceId, options);
        BUILD_LOG(Log, world, "Place %s: %s %s", *plain[0], result.isValid ? TEXT("placed") : TEXT("refused"), result.isValid ? *pieceId.ToString() : *result.failReasonTag.ToString());
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const UBuildingRegistryCarrierComponent* carrier = building != nullptr ? building->getCarrier() : nullptr;
        if(carrier == nullptr || resolvePlayer(world, arguments) == nullptr){
            return;
        }
        BUILD_LOG(Log, world, "%d piece(s), %d site(s), %d line(s):", carrier->pieces.Num(), carrier->sites.Num(), carrier->lines.Num());
        for(const TPair<FGuid, FS_PieceSaveRecord>& piece : carrier->pieces){
            BUILD_LOG(Log, world, "   #%lld %s %s score %.1f durability %.1f%s%s", piece.Value.placementNumber, *piece.Value.definitionId.ToString(), *piece.Key.ToString(),
                building->getIntegrityScore(piece.Key), piece.Value.currentDurability, piece.Value.isAnchor ? TEXT(" ANCHOR") : TEXT(""), piece.Value.builtFromBlueprint ? TEXT(" blueprint") : TEXT(""));
        }
    }

    FGuid pieceFromArgumentsOrAim(UWorld* world, APlayerState* player, const TArray<FString>& plain){
        if(plain.Num() > 0){
            return parseId(plain[0]);
        }
        FVector point;
        AActor* hitActor = nullptr;
        aimPoint(player, point, &hitActor);
        const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(hitActor);
        return piece != nullptr ? piece->getPieceId() : FGuid();
    }

    void cmdDemolish(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(player == nullptr || building == nullptr){
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FS_BuildCommandResult result = building->requestDemolishPiece(player, pieceFromArgumentsOrAim(world, player, plainArguments(arguments)), options);
        BUILD_LOG(Log, world, "Demolish: %s", result.succeeded() ? *FString::Printf(TEXT("refunded %d"), result.quantity) : *result.failReasonTag.ToString());
    }

    void cmdCollapse(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || plain.Num() == 0){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Collapse pieceId");
            return;
        }
        const int32 before = building->getPieceCount();
        building->removePiece(parseId(plain[0]), E_PieceRemovalReason::Removed, UBuildingSubsystem::getCharacterIdOf(player));
        building->flushIntegrity();
        BUILD_LOG(Log, world, "Collapse: removed, %d more piece(s) fell", FMath::Max(0, before - building->getPieceCount() - 1));
    }

    void cmdDamage(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(resolvePlayer(world, arguments) == nullptr || building == nullptr || plain.Num() < 2){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Damage pieceId amount");
            return;
        }
        if(ABuildingPieceActor* actor = building->findPieceActor(parseId(plain[0]))){
            IBPI_Buildable::Execute_applyDamage(actor, FCString::Atof(*plain[1]), FGameplayTag());
        }
    }

    ABlueprintSiteActor* nearestSite(UWorld* world, const FVector& from){
        ABlueprintSiteActor* best = nullptr;
        for(TActorIterator<ABlueprintSiteActor> iterator(world); iterator; ++iterator){
            if(best == nullptr || FVector::DistSquared(iterator->GetActorLocation(), from) < FVector::DistSquared(best->GetActorLocation(), from)){
                best = *iterator;
            }
        }
        return best;
    }

    void cmdSpawnSite(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        FVector point;
        if(player == nullptr || building == nullptr || plain.Num() == 0 || !aimPoint(player, point)){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.SpawnSite blueprintId [free]");
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipUnlock = plain.Contains(TEXT("free"));
        const FTransform transform(FRotator(0.0f, player->GetPawn()->GetActorRotation().Yaw, 0.0f), point);
        // A prebuilt line (3.13) gets its second end len metres ahead (len=10 by default).
        float lengthMeters = 10.0f;
        for(const FString& argument : plain){
            if(argument.StartsWith(TEXT("len="))){
                lengthMeters = FCString::Atof(*argument.Mid(4));
            }
        }
        const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(world);
        const UDA_BlueprintDefinition* blueprint = catalog != nullptr ? catalog->getBlueprint(FName(*plain[0])) : nullptr;
        const bool isLine = blueprint != nullptr && blueprint->isLine;
        FTransform second = transform;
        second.AddToTranslation(transform.GetRotation().GetForwardVector() * lengthMeters * 100.0f);
        const FS_BuildCommandResult result = building->requestPlaceBlueprint(player, FName(*plain[0]), transform, isLine, second, options);
        BUILD_LOG(Log, world, "SpawnSite: %s", result.succeeded() ? *result.id.ToString() : *result.failReasonTag.ToString());
    }

    void cmdCompleteBlueprint(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || player->GetPawn() == nullptr){
            return;
        }
        FGuid siteId = plain.Num() > 0 ? parseId(plain[0]) : FGuid();
        if(!siteId.IsValid()){
            if(const ABlueprintSiteActor* site = nearestSite(world, player->GetPawn()->GetActorLocation())){
                siteId = site->getSiteId();
            }
        }
        building->completeBlueprint(siteId, player);
        BUILD_LOG(Log, world, "CompleteBlueprint %s done", *siteId.ToString());
    }

    void cmdDeposit(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(player == nullptr || building == nullptr || player->GetPawn() == nullptr){
            return;
        }
        const ABlueprintSiteActor* site = nearestSite(world, player->GetPawn()->GetActorLocation());
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FS_BuildCommandResult result = building->depositToBlueprint(player, site != nullptr ? site->getSiteId() : FGuid(), NAME_None, options);
        BUILD_LOG(Log, world, "Deposit: %s", result.succeeded() ? *FString::Printf(TEXT("%d unit(s)"), result.quantity) : *result.failReasonTag.ToString());
    }

    void cmdTotals(const TArray<FString>& arguments, UWorld* world){
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        if(building == nullptr){
            return;
        }
        for(const FS_BuildMaterialCost& line : building->getTotalRemainingMaterials()){
            BUILD_LOG(Log, world, "   still needed: %s x%d", *line.itemId.ToString(), line.quantity);
        }
    }

    void cmdLight(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || building == nullptr || plain.Num() < 2){
            BUILD_LOG(Warning, world, "Usage: Awaken.Build.Light pieceId on|off|refuel");
            return;
        }
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        const FGuid pieceId = parseId(plain[0]);
        const FS_BuildCommandResult result = plain[1] == TEXT("refuel") ? building->refuelLight(player, pieceId, options) : building->setLightLit(player, pieceId, plain[1] == TEXT("on"), options);
        BUILD_LOG(Log, world, "Light: %s, fuel %.0f", result.succeeded() ? TEXT("ok") : *result.failReasonTag.ToString(), building->getFuelRemaining(pieceId));
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> errors;
        const int32 count = UBFL_BuildingValidation::validateCatalog(world, errors);
        BUILD_LOG(Log, world, "Building data check: %d error(s)", count);
    }

    FAutoConsoleCommandWithWorldAndArgs placeCommand(TEXT("Awaken.Build.Place"), TEXT("pieceId [free] [pN]: place at the aim"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdPlace));
    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Build.List"), TEXT("every piece, site and line"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs demolishCommand(TEXT("Awaken.Build.Demolish"), TEXT("[pieceId]: demolish (aimed piece by default)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDemolish));
    FAutoConsoleCommandWithWorldAndArgs collapseCommand(TEXT("Awaken.Build.Collapse"), TEXT("pieceId: remove with no refund to check support (B22)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCollapse));
    FAutoConsoleCommandWithWorldAndArgs damageCommand(TEXT("Awaken.Build.Damage"), TEXT("pieceId amount"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDamage));
    FAutoConsoleCommandWithWorldAndArgs spawnSiteCommand(TEXT("Awaken.Build.SpawnSite"), TEXT("blueprintId [free]: place a site at the aim"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSpawnSite));
    FAutoConsoleCommandWithWorldAndArgs completeCommand(TEXT("Awaken.Build.CompleteBlueprint"), TEXT("[siteId]: finish a site without materials (B22)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCompleteBlueprint));
    FAutoConsoleCommandWithWorldAndArgs depositCommand(TEXT("Awaken.Build.Deposit"), TEXT("one deposit press into the nearest site"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDeposit));
    FAutoConsoleCommandWithWorldAndArgs totalsCommand(TEXT("Awaken.Build.Totals"), TEXT("materials still needed by every unfinished blueprint"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdTotals));
    FAutoConsoleCommandWithWorldAndArgs lightCommand(TEXT("Awaken.Build.Light"), TEXT("pieceId on|off|refuel"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdLight));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Build.Validate"), TEXT("the Building data checks"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
```

### BU14.2 — Debug view `Awaken.Debug.Support` (B22 3.5)

"Each piece, its remaining support and the factor that carries it, so a collapse can be explained." On the host it draws the full graph; on a client it draws the replicated scores of loaded pieces (no edges: the graph is host-only).

```cpp
// Doc B01 guide BU14.2: Awaken.Debug.Support (Doc B22 3.5). Local drawing only, non-shipping.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"

namespace BuildingDebugView{
namespace{
    TAutoConsoleVariable<int32> cvarDebugSupport(TEXT("Awaken.Debug.Support"), 0, TEXT("1 = draw each building piece's support box, score, falloff and the edges that carry it."), ECVF_Default);
    FTSTicker::FDelegateHandle supportTickerHandle;

    FColor colourFor(float score, float threshold){
        if(score <= threshold){
            return FColor::Red;
        }
        return score >= 75.0f ? FColor::Green : (score >= 40.0f ? FColor::Yellow : FColor::Orange);
    }

    bool drawSupportDebug(float deltaTime){
        if(GEngine == nullptr){
            return true;
        }
        for(const FWorldContext& context : GEngine->GetWorldContexts()){
            UWorld* world = context.World();
            const UBuildingSubsystem* building = world != nullptr ? UBuildingSubsystem::get(world) : nullptr;
            if(building == nullptr){
                continue;
            }
            for(TActorIterator<ABuildingPieceActor> iterator(world); iterator; ++iterator){
                const ABuildingPieceActor* piece = *iterator;
                const UDA_BuildingPieceDefinition* definition = piece->findDefinition();
                if(definition == nullptr){
                    continue;
                }
                const FS_BuildingBox box = piece->getSupportBox();
                const float score = building->getIntegrityScore(piece->getPieceId());
                const FColor colour = colourFor(score, definition->collapseThreshold);
                DrawDebugBox(world, box.center, box.extent, box.getRotation(), colour, false, 0.3f, 0, 1.5f);
                DrawDebugString(world, box.center + FVector(0.0f, 0.0f, box.extent.Z + 10.0f),
                    FString::Printf(TEXT("%s %.0f (-%.0f/hop, falls <= %.0f)%s"), *definition->pieceId.ToString(), score, definition->integrityFalloffPerHop, definition->collapseThreshold, IBPI_StructuralNode::Execute_isAnchor(piece) ? TEXT(" ANCHOR") : TEXT("")),
                    nullptr, colour, 0.3f, true);
                // Host: the edges, and the supporter that carries the best path drawn thick (the factor of 3.12).
                const FS_BuildingSupportNode* node = building->getGraph().find(piece->getPieceId());
                if(node == nullptr){
                    continue;
                }
                float best = -1.0f;
                FGuid bestId;
                for(const FGuid& supporterId : node->supporters){
                    const FS_BuildingSupportNode* supporter = building->getGraph().find(supporterId);
                    if(supporter != nullptr && supporter->score > best){
                        best = supporter->score;
                        bestId = supporterId;
                    }
                }
                for(const FGuid& supporterId : node->supporters){
                    if(const ABuildingPieceActor* supporterActor = building->findPieceActor(supporterId)){
                        DrawDebugLine(world, supporterActor->getSupportBox().center, box.center, supporterId == bestId ? FColor::Cyan : FColor::Silver, false, 0.3f, 0, supporterId == bestId ? 3.0f : 1.0f);
                    }
                }
            }
        }
        return true;
    }

    void onSupportDebugChanged(IConsoleVariable* variable){
        if(variable->GetInt() != 0 && !supportTickerHandle.IsValid()){
            supportTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&drawSupportDebug), 0.25f);   // only while on (Doc02 §5)
        }else if(variable->GetInt() == 0 && supportTickerHandle.IsValid()){
            FTSTicker::GetCoreTicker().RemoveTicker(supportTickerHandle);
            supportTickerHandle.Reset();
        }
    }

    struct FRegisterSupportDebug{
        FRegisterSupportDebug(){
            cvarDebugSupport->SetOnChangedCallback(FConsoleVariableDelegate::CreateStatic(&onSupportDebugChanged));
        }
    };
    FRegisterSupportDebug registerSupportDebug;
}
}

#endif
```

> If `TAutoConsoleVariable::operator->` is not usable during static initialisation in your build, copy the exact registration R02 used in `CraftingDebugView.cpp` (the rest of that file is the same pattern).

### BU14.3 — Tier 1: the support graph and the pure rules (`BuildingGraphTests.cpp`)

No world. These are B22's "Support graph math" test and the pure halves of Sections 7, 8 and 10.

```cpp
// Doc B01 guide BU14.3: tier-1 tests (Doc B22 3.7 "Support graph math"). Numbers in, numbers out, no world.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingSupportGraph.h"

namespace BuildingGraphTestHelpers{
    FGuid addNode(FBuildingSupportGraph& graph, bool isAnchor, float falloff, float threshold, bool providesSupport = true){
        FS_BuildingSupportNode node;
        node.id = FGuid::NewGuid();
        node.isAnchor = isAnchor;
        node.falloff = falloff;
        node.collapseThreshold = threshold;
        node.providesSupport = providesSupport;
        graph.addNode(node);
        return node.id;
    }

    float scoreOf(const FBuildingSupportGraph& graph, const FGuid& id){
        const FS_BuildingSupportNode* node = graph.find(id);
        return node != nullptr ? node->score : -1.0f;
    }
}

// File-named namespace (unity-build rule): the helpers and the test classes never leak into other files.
namespace BuildingGraphTests{
using namespace BuildingGraphTestHelpers;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphAttachTest, "Awaken.Building.Graph.Attach", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphAttachTest::RunTest(const FString& Parameters){
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid foundation = addNode(graph, true, 10.0f, 0.0f);
    graph.computeOnAttach(foundation, changed);
    const FGuid wall = addNode(graph, false, 20.0f, 20.0f);
    graph.addEdge(foundation, wall);
    graph.computeOnAttach(wall, changed);
    TestEqual(TEXT("an Anchor is 100"), scoreOf(graph, foundation), 100.0f);
    TestEqual(TEXT("wall = 100 - its falloff"), scoreOf(graph, wall), 80.0f);
    // A brace added later (S4-F06): a second, stronger path raises a piece, never lowers it.
    const FGuid upper = addNode(graph, false, 20.0f, 20.0f);
    graph.addEdge(wall, upper);
    graph.computeOnAttach(upper, changed);
    TestEqual(TEXT("upper = 60 through the wall"), scoreOf(graph, upper), 60.0f);
    const FGuid secondAnchor = addNode(graph, true, 10.0f, 0.0f);
    graph.computeOnAttach(secondAnchor, changed);
    graph.addEdge(secondAnchor, upper);
    changed.Reset();
    graph.computeOnAttach(secondAnchor, changed);
    TestEqual(TEXT("the brace lifts upper to 80 (the strongest path counts)"), scoreOf(graph, upper), 80.0f);
    TestEqual(TEXT("the wall is untouched"), scoreOf(graph, wall), 80.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphThreeSupportsTest, "Awaken.Building.Graph.ThreeSupports", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphThreeSupportsTest::RunTest(const FString& Parameters){
    // The designer's rule (3.6, 3.12): three supports, one removed, the other two still hold it: nothing falls.
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    TArray<FGuid> posts;
    for(int32 index = 0; index < 3; index++){
        posts.Add(addNode(graph, true, 10.0f, 0.0f));
    }
    const FGuid floor = addNode(graph, false, 25.0f, 30.0f);
    for(const FGuid& post : posts){
        graph.addEdge(post, floor);
    }
    graph.computeOnAttach(floor, changed);
    graph.removeNodeAndBeginRecompute(posts[0]);
    TestTrue(TEXT("completes"), graph.stepRecompute(MAX_int32));
    TestEqual(TEXT("still 75"), scoreOf(graph, floor), 75.0f);
    TestEqual(TEXT("nothing falls"), graph.getFallingNodes().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphCutClusterTest, "Awaken.Building.Graph.CutCluster", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphCutClusterTest::RunTest(const FString& Parameters){
    // A95 / review B01-03: two pieces that support each other keep stale scores under a stop-when-unchanged flood.
    // Recomputing from the Anchors outward drops the floating pair to 0 and both fall.
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid anchor = addNode(graph, true, 10.0f, 0.0f);
    const FGuid first = addNode(graph, false, 10.0f, 5.0f);
    const FGuid second = addNode(graph, false, 10.0f, 5.0f);
    graph.addEdge(anchor, first);
    graph.addEdge(first, second);
    graph.addEdge(second, first);   // mutual support (two walls side by side)
    graph.computeOnAttach(first, changed);
    graph.computeOnAttach(second, changed);
    graph.removeNodeAndBeginRecompute(anchor);
    graph.stepRecompute(MAX_int32);
    TestEqual(TEXT("first is 0"), scoreOf(graph, first), 0.0f);
    TestEqual(TEXT("second is 0"), scoreOf(graph, second), 0.0f);
    TestEqual(TEXT("exactly the two that lost support fall"), graph.getFallingNodes().Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphBudgetTest, "Awaken.Building.Graph.Budget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphBudgetTest::RunTest(const FString& Parameters){
    // A95: the work per frame has a limit; the result is the same as one unlimited pass.
    auto build = [](FBuildingSupportGraph& graph, TArray<FGuid>& column){
        TArray<FGuid> changed;
        column.Add(addNode(graph, true, 0.0f, 0.0f));
        const FGuid sideAnchor = addNode(graph, true, 0.0f, 0.0f);
        for(int32 index = 0; index < 6; index++){
            column.Add(addNode(graph, false, 10.0f, 25.0f));
            graph.addEdge(column[index], column[index + 1]);
            graph.computeOnAttach(column[index + 1], changed);
        }
        graph.addEdge(sideAnchor, column[3]);   // a second Anchor braces the middle
        graph.computeOnAttach(sideAnchor, changed);
    };
    FBuildingSupportGraph slow;
    FBuildingSupportGraph fast;
    TArray<FGuid> slowColumn;
    TArray<FGuid> fastColumn;
    build(slow, slowColumn);
    build(fast, fastColumn);
    slow.removeNodeAndBeginRecompute(slowColumn[0]);
    fast.removeNodeAndBeginRecompute(fastColumn[0]);
    int32 steps = 0;
    while(!slow.stepRecompute(1)){
        steps++;
    }
    fast.stepRecompute(MAX_int32);
    TestTrue(TEXT("the budget made it take several steps"), steps > 1);
    for(int32 index = 1; index < slowColumn.Num(); index++){
        TestEqual(FString::Printf(TEXT("piece %d same score"), index), scoreOf(slow, slowColumn[index]), scoreOf(fast, fastColumn[index]));
    }
    TestEqual(TEXT("same fallen count"), slow.getFallingNodes().Num(), fast.getFallingNodes().Num());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphLoadAndPredictTest, "Awaken.Building.Graph.LoadAndPredict", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphLoadAndPredictTest::RunTest(const FString& Parameters){
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid anchor = addNode(graph, true, 0.0f, 0.0f);
    const FGuid heavy = addNode(graph, false, 60.0f, 50.0f);   // 40 <= 50: weak
    const FGuid light = addNode(graph, false, 5.0f, 0.0f);     // held only by the heavy piece
    const FGuid ladder = addNode(graph, false, 10.0f, 0.0f, false);
    graph.addEdge(anchor, heavy);
    graph.addEdge(heavy, light);
    graph.addEdge(anchor, ladder);
    graph.addEdge(ladder, light);   // ignored: a ladder gives no support (3.15)
    graph.fullPass();
    TestEqual(TEXT("§13: a load never collapses"), graph.getFallingNodes().Num(), 0);
    TestEqual(TEXT("the ladder is a leaf"), graph.find(ladder)->supported.Num(), 0);
    // Cascade: removing the anchor drops the heavy piece AND the light one it held up.
    const TArray<FGuid> predicted = graph.predictFallingIfRemoved({anchor});
    TestTrue(TEXT("heavy falls"), predicted.Contains(heavy));
    TestTrue(TEXT("light falls with it"), predicted.Contains(light));
    TestTrue(TEXT("the graph itself is unchanged"), graph.contains(anchor));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGeometryTest, "Awaken.Building.Graph.Geometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGeometryTest::RunTest(const FString& Parameters){
    const FBox unit(FVector(-50.0f), FVector(50.0f));
    const FS_BuildingBox floor = FBuildingGeometry::makeBox(FTransform(FVector(0.0f, 0.0f, 50.0f)), unit);
    const FS_BuildingBox above = FBuildingGeometry::makeBox(FTransform(FVector(0.0f, 0.0f, 151.0f)), unit);
    TestTrue(TEXT("1 cm apart touches with a 2 cm tolerance"), FBuildingGeometry::intersects(floor, above, 2.0f));
    TestFalse(TEXT("does not overlap"), FBuildingGeometry::intersects(floor.shrunkBy(1.5f), above.shrunkBy(1.5f), 0.0f));
    TestTrue(TEXT("the lower one supports the upper"), FBuildingGeometry::canSupport(floor, true, above, false, 5.0f));
    TestFalse(TEXT("the upper one does not support the lower"), FBuildingGeometry::canSupport(above, true, floor, false, 5.0f));
    TestTrue(TEXT("unless the lower one hangs"), FBuildingGeometry::canSupport(above, true, floor, true, 5.0f));
    // A 45-degree box: its corner reaches 70.7 cm from its centre. At x = 125 the corner is at x = 54.3, clear of the floor's 50.
    const FS_BuildingBox turned = FBuildingGeometry::makeBox(FTransform(FRotator(0.0f, 45.0f, 0.0f), FVector(125.0f, 0.0f, 50.0f)), unit);
    TestFalse(TEXT("a 45-degree box at x = 125 is clear (gap 4.3 cm)"), FBuildingGeometry::intersects(floor, turned, 0.0f));
    const FS_BuildingBox closer = FBuildingGeometry::makeBox(FTransform(FRotator(0.0f, 45.0f, 0.0f), FVector(120.0f, 0.0f, 50.0f)), unit);
    TestTrue(TEXT("at x = 120 its corner (49.3) is inside: the separating-axis test sees it"), FBuildingGeometry::intersects(floor, closer, 0.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingRefundAndFuelTest, "Awaken.Building.Rules.RefundRepairFuel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingRefundAndFuelTest::RunTest(const FString& Parameters){
    const TArray<FS_BuildMaterialCost> manual = UBuildingSubsystem::computeRefund({FS_BuildMaterialCost{TEXT("Stick"), 3}}, false, 100.0f, 0.5f);
    TestTrue(TEXT("manual refunds everything"), manual.Num() == 1 && manual[0].quantity == 3);
    const TArray<FS_BuildMaterialCost> blueprint = UBuildingSubsystem::computeRefund({FS_BuildMaterialCost{TEXT("Log"), 5}, FS_BuildMaterialCost{TEXT("Stick"), 1}}, true, 100.0f, 0.5f);
    TestTrue(TEXT("blueprint refunds half, rounded down per line; a line of 1 refunds 0 (S4-F20)"), blueprint.Num() == 1 && blueprint[0].itemId == TEXT("Log") && blueprint[0].quantity == 2);
    FS_StructureRefundRecord ledger;
    const TArray<FS_BuildMaterialCost> firstBeam = UBuildingSubsystem::computeStructureRefund(ledger, {FS_BuildMaterialCost{TEXT("Log"), 1}}, 0.5f);
    const TArray<FS_BuildMaterialCost> secondBeam = UBuildingSubsystem::computeStructureRefund(ledger, {FS_BuildMaterialCost{TEXT("Log"), 1}}, 0.5f);
    TestEqual(TEXT("BD37: the first one-log beam gives nothing back yet"), firstBeam.Num(), 0);
    TestTrue(TEXT("BD37: the second gives one log: half of the structure's two"), secondBeam.Num() == 1 && secondBeam[0].quantity == 1);
    const TArray<FS_BuildMaterialCost> repair = UBuildingSubsystem::computeRepairCost({FS_BuildMaterialCost{TEXT("Stick"), 4}}, 0.5f, 0.5f);
    TestTrue(TEXT("repair of half the durability costs a quarter"), repair.Num() == 1 && repair[0].quantity == 1);
    TestEqual(TEXT("fuel burns with game time"), UBuildingSubsystem::computeFuelRemaining(true, true, 100.0f, 1000, 1060), 40.0f);
    TestEqual(TEXT("never below zero"), UBuildingSubsystem::computeFuelRemaining(true, true, 100.0f, 1000, 1200), 0.0f);
    TestEqual(TEXT("an unlit fire keeps its fuel"), UBuildingSubsystem::computeFuelRemaining(false, true, 100.0f, 1000, 5000), 100.0f);
    return true;
}

}   // namespace BuildingGraphTests

#endif
```

The blueprint-order rule (`UDA_BlueprintDefinition::getRequirement` / `findOpenSlotFor`) is pure too: add `Awaken.Building.Rules.BlueprintOrder` building a `NewObject<UDA_BlueprintDefinition>()` with the designer's example (BU8.1 note) and checking that after 20 `Log` slots `findOpenSlotFor(…, "Log")` is `INDEX_NONE` and the requirement is `LogHalf 2`.

### BU14.4 — The tier-2 helper (`BuildingTestWorld.h/.cpp`)

```cpp
// Private/BuildingFramework/Tests/BuildingTestWorld.h
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"

class UBuildingSubsystem;
class UBuildingCatalogSubsystem;
class UDA_BuildingPieceDefinition;
class UStubProgressionQuery;
class AInventoryTestPlayerState;

// R01's fixture world, plus a flat static floor (top at z = 0, 100 m across), an empty building catalog, and the
// progression stub (nothing unlocked unless a test unlocks it).
struct FBuildingTestWorld{
    FBuildingTestWorld();

    FInventoryTestFixture fixture;
    UBuildingSubsystem* building = nullptr;
    UBuildingCatalogSubsystem* catalog = nullptr;
    UStubProgressionQuery* progression = nullptr;

    // A box piece with this half size (cm). falloff and threshold as in 3.2.
    UDA_BuildingPieceDefinition* addPiece(FName pieceId, bool isGround, const FVector& halfSize, float falloff, float threshold, const TArray<FS_BuildMaterialCost>& cost);
    // A player with a bag (and a stub character standing at `location`).
    AInventoryTestPlayerState* makeBuilder(const FVector& location);
    // Places with skipPlayerChecks (the eye and line of sight are tested in PIE, BU14.8). Returns the id, or invalid.
    FGuid place(AInventoryTestPlayerState* player, FName pieceId, const FVector& location, float yaw = 0.0f);
};
```

```cpp
// Private/BuildingFramework/Tests/BuildingTestWorld.cpp
#include "BuildingFramework/Tests/BuildingTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "CraftingFramework/03Interfaces/BPI_ProgressionQuery.h"
#include "CraftingFramework/Stubs/CraftingStubs.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

FBuildingTestWorld::FBuildingTestWorld(){
    UWorld* world = fixture.world();
    building = world->GetSubsystem<UBuildingSubsystem>();
    catalog = UBuildingCatalogSubsystem::get(world);
    catalog->resetForTest();
    progression = NewObject<UStubProgressionQuery>(fixture.services());
    fixture.services()->registerSeam(UBPI_ProgressionQuery::StaticClass(), progression);
    // The floor: static level geometry (3.2 "terrain or rock"). The mesh is set before FinishSpawning, while the
    // component is not registered yet, so Static mobility accepts it.
    const FTransform floorTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, -50.0f), FVector(100.0f, 100.0f, 1.0f));
    AStaticMeshActor* floor = world->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), floorTransform);
    floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    floor->Tags.Add(TEXT("BuildingGround"));   // BD36: only tagged meshes (or landscape) are ground
    floor->FinishSpawning(floorTransform);
}

UDA_BuildingPieceDefinition* FBuildingTestWorld::addPiece(FName pieceId, bool isGround, const FVector& halfSize, float falloff, float threshold, const TArray<FS_BuildMaterialCost>& cost){
    UDA_BuildingPieceDefinition* piece = NewObject<UDA_BuildingPieceDefinition>(catalog);
    piece->pieceId = pieceId;
    piece->attachmentMethod = isGround ? E_AttachmentMethod::Ground : E_AttachmentMethod::FreeformSurface;
    piece->supportBounds = FBox(FVector(-halfSize.X, -halfSize.Y, 0.0f), FVector(halfSize.X, halfSize.Y, halfSize.Z * 2.0f));   // origin at the bottom
    piece->autoSupportBounds = false;
    piece->integrityFalloffPerHop = falloff;
    piece->collapseThreshold = threshold;
    piece->strainedThreshold = threshold + 20.0f;
    piece->materialCost = cost;
    catalog->registerPiece(piece);
    return piece;
}

AInventoryTestPlayerState* FBuildingTestWorld::makeBuilder(const FVector& location){
    AInventoryTestPlayerState* player = fixture.makePlayer();
    AInventoryTestCharacter* character = fixture.makeCharacterFor(player);
    character->SetActorLocation(location);
    return player;
}

FGuid FBuildingTestWorld::place(AInventoryTestPlayerState* player, FName pieceId, const FVector& location, float yaw){
    FS_BuildPlacementRequest request;
    request.definitionId = pieceId;
    request.proposedTransform = FTransform(FRotator(0.0f, yaw, 0.0f), location);
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    FGuid newId;
    building->requestPlacePiece(player, request, newId, options);
    return newId;
}

#endif
```

> The test pieces have no mesh, so their actors draw nothing; every rule reads `supportBounds`, never the mesh (BD3). The test world has no `AAwakenGameState`, so the subsystem uses its private carrier (BD1).

### BU14.5 — Tier 2: `BuildingSpec.cpp` (one `Describe` per section)

Follow `CraftingSpec.cpp` (a `BEGIN_DEFINE_SPEC(FBuildingSpec, "Awaken.Building", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)`, `FInventoryTestFixture::expectForeignStartupErrors(*this)` in `BeforeEach`). Standard pieces for every test: `Foundation` (Ground, 150×150×20 half size, falloff 10, threshold 0, cost Stick ×4), `Wall` (Freeform, 150×10×125, falloff 20, threshold 20, cost Stick ×3), floor at z = 0. Two tests are written out; the rest are the rows below, each a short `It(...)` in the same style.

```cpp
        Describe("Place (Section 5)", [this](){
            It("places a foundation on the ground as an Anchor, takes the cost, refuses the same spot twice", [this](){
                FBuildingTestWorld test;
                test.fixture.addStackable(TEXT("Stick"), 99);
                test.addPiece(TEXT("Foundation"), true, FVector(150.0f, 150.0f, 20.0f), 10.0f, 0.0f, {FS_BuildMaterialCost{TEXT("Stick"), 4}});
                AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
                UInventoryData* bag = UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
                bag->addStack(TEXT("Stick"), 5);
                const FGuid first = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
                TestTrue(TEXT("placed"), first.IsValid());
                TestEqual(TEXT("4 sticks paid"), bag->getTotalQuantity(TEXT("Stick")), 1);
                TestTrue(TEXT("an Anchor"), test.building->findPieceRecord(first)->isAnchor);
                TestEqual(TEXT("score 100"), test.building->getIntegrityScore(first), 100.0f);
                TestNotNull(TEXT("an actor is its view"), test.building->findPieceActor(first));
                bag->addStack(TEXT("Stick"), 4);
                TestFalse(TEXT("the same spot is Overlapping"), test.place(player, TEXT("Foundation"), FVector::ZeroVector).IsValid());
                TestEqual(TEXT("nothing spent on the refusal"), bag->getTotalQuantity(TEXT("Stick")), 5);
            });
        });

        Describe("Collapse (Section 6)", [this](){
            It("removing the foundation drops the column above it, with the cause on the message", [this](){
                FBuildingTestWorld test;
                test.addPiece(TEXT("Foundation"), true, FVector(150.0f, 150.0f, 20.0f), 10.0f, 0.0f, {});
                test.addPiece(TEXT("Wall"), false, FVector(150.0f, 10.0f, 125.0f), 20.0f, 20.0f, {});
                AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
                const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
                const FGuid lower = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
                const FGuid upper = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 290.0f));
                TestEqual(TEXT("lower 80"), test.building->getIntegrityScore(lower), 80.0f);
                TestEqual(TEXT("upper 60"), test.building->getIntegrityScore(upper), 60.0f);
                const FGuid cause = FGuid::NewGuid();
                test.building->removePiece(foundation, E_PieceRemovalReason::Removed, cause);
                test.building->flushIntegrity();
                TestEqual(TEXT("everything fell"), test.building->getPieceCount(), 0);
                TestNull(TEXT("no record for the upper wall"), test.building->findPieceRecord(upper));
            });
        });
```

| Describe | Rows (each one `It`) |
| --- | --- |
| Place (5) | 3 sticks for a 4-stick foundation → `InsufficientMaterials`, nothing spent · a wall in mid-air → `NoValidSupport` · a wall whose score would be ≤ 20 (a third wall on a 2-wall column with falloff 30) → `NoValidSupport` (BD7) · a locked piece → `BlueprintLocked`; after `progression->unlockedTags.AddTag(...)` it places · a Ground piece on an `AAwakenWaterBody` with ice → `NoValidSupport` (optional: needs a water body actor) · a box keep-out source registered → `KeepOut` |
| Collapse (6) | A wall braced by two foundations survives losing one (score unchanged) · `IBPI_Buildable::Execute_applyDamage` to zero → `Building.Piece.Destroyed` carrying the damage type, no refund, a container's contents in the stub spawner · `recomputeNodesPerFrame = 1`: `isIntegrityBusy()` after the cut, same result after `flushIntegrity` · `movePiece` of a wall onto the second foundation: record and actor moved, nothing fell · (debris damage is checked in PIE, BU14.7 step 4: `UCombatLibrary::applyDamage` needs a `UCombatComponent`, which the test character does not have) |
| Demolish (7) | Manual wall refunds 3 sticks · `registerUse` → `InUse` · `setHolding` → `NotEmpty` · the chain (S4-F03): the foundation under a used wall is refused, until a second foundation braces the wall · Bagless refund lands loose at the wall · repair: damaged 50 % costs 1 stick and restores full; an undamaged piece → `NotDamaged` |
| Blueprint (8) | Site placed, nothing spent, totals correct · hands-first deposit and step order (`ItemNotNeeded` for the wrong step) · completion: N pieces `builtFromBlueprint`, site gone, totals empty, `Completed` raised · cancel as Bagless: everything loose at the site · a floating step → `NoValidSupport`, no site · demolishing two one-log beams of a completed structure gives one log back in total; the ledger survives a save round trip (BD37) |
| Lines (9) | Fix start + place: one line record, cost gone · no held start → `NotFound` · too far → `TooFar` · blocked → `LineBlocked` · demolishing an end removes the line, no refund |
| Lights (10) | (with `building->testGameTime`) unlit, no fuel → `NoFuel` · refuel then light; fuel left follows game time · Infinite light lights with no fuel, refuel → `ItemNotNeeded` · `Execute_getCurrentState` = lit |
| Climb (11) | Ladder supports nothing (a floor only on it → `NoValidSupport`) · `NoClimbSpace` against a wall · climbing rope needs a top · `getClimbRoute` |
| Save (13) | The round trip of BU13 Verify (ids, scores, site step, line ends, fuel at capture time, no collapse at load) · an unknown definition in the snapshot is skipped with one warning |
| Data (3) | `validateCatalog` on a catalog with a heavy item in a manual cost → 1 error · a blueprint whose step 1 floats → 1 error · a blueprint item with no source (not a recipe output, not in `naturalMaterialItemIds`) → 1 error (B22 "Blueprint materials obtainable") |

### BU14.6 — The test map

`/Game/Maps/TestMap_Building`: duplicate `TestMap_Inventory` (its GameMode, its test character with a camera) and add a flat landscape (or a large static cube **tagged `BuildingGround`**), a slope, a rock tagged `BuildingGround`, an untagged prop (a crate: never ground) and a frozen `AAwakenWaterBody` (B21). Do not place a Save Point in the editor: it is a player piece, so spawn it in play with `Awaken.Build.Place SavePoint free`. Give the test kit of that map 30 sticks and 10 rocks.

### BU14.7 — Offline acceptance (standalone `-game`, read the log)

1. `Awaken.Build.Validate` → 0 errors.
2. Build mode on; place a foundation on the flat ground (green), on the slope (green, it sinks in: BD31), in mid-air (red).
3. Walls on the foundation, a floor on the walls, a ladder against a wall; `Awaken.Debug.Support 1` shows the scores and the thick edge of each best path.
4. `Awaken.Build.Collapse <foundationId>`: everything above falls as debris; the log lists the collapses; standing under it costs health (Debris).
5. `Awaken.Build.SpawnSite LogShelter`, carry logs to it, press E: deposits from the hands; `Awaken.Build.Totals` shrinks; finish it; demolish two one-log beams: one log back in total (BD37).
6. Campfire: refuse to light (no fuel), refuel with a stick, light, `Awaken.Time.*` skip one hour: it went out at the right time (Doc R12 scheduler).
7. Two walls 10 m apart: rope tool press on one, press on the other: a line; demolish one wall: the line goes.
8. `Awaken.Save.RoundTrip`: equal.

### BU14.8 — The two-player check (Doc B22 3.8; listen server + 1 client, then a late joiner)

- The client places, demolishes, deposits and lights; the host sees each change; the host sees the same scores (`Awaken.Debug.Support` on both).
- A client refusal is shown only to that client.
- Two players place a wall in the same spot in the same second: one wall exists, the loser kept the sticks (§16).
- A late joiner sees every piece, the site's filled slots, the lit fire, and debris that is still falling; no flood of `Building.Piece.Placed` (BD27).
- The client disconnects with a held rope start: the host log shows the start discarded.

### Verify (Section 14)
`Awaken.Building` automation: all tier-1 and tier-2 tests pass (run the group in its own editor process, as the status file recommends). Steps 1–8 of BU14.7 verified from the log. BU14.8 done or listed as open in the status file.

### Handoff
The framework is complete on the Building side. Appendix C lists what other owners must do.

---

# Appendix A — Files

```
Source/TheAwaken/Public/BuildingFramework/
    00Enums/E_BuildingFramework.h                (filled)
    01Structs/S_BuildingFramework.h              (filled: structs, messages, the two delegates)
    02Tags/T_BuildingFramework.h                 (filled)
    03Interfaces/BPI_Buildable.h                 (filled)
    03Interfaces/BPI_StructuralNode.h            (filled)
    03Interfaces/BPI_BuildKeepOut.h              (new)
    BuildingLog.h  UBuildingSettings.h
    BuildingGeometry.h  BuildingSupportGraph.h
    DA_BuildingPieceDefinition.h (filled)  DA_BlueprintDefinition.h
    BuildingCatalogSubsystem.h  BFL_BuildingValidation.h
    BuildingSubsystem.h (filled)
    BuildingPieceActor.h (filled)  BuildingLightPieceActor.h  BuildingDebrisActor.h
    BlueprintSiteActor.h  BuildingLineActor.h  BuildPreviewActor.h
    BPC_BuildComponent.h (filled)
    BuildingSaveParticipant.h
    BuildToolComponent.h                         (DELETED)
Source/TheAwaken/Private/BuildingFramework/
    02Tags/T_BuildingFramework.cpp
    BuildingLog.cpp  UBuildingSettings.cpp  BuildingGeometry.cpp  BuildingSupportGraph.cpp
    DA_BuildingPieceDefinition.cpp  DA_BlueprintDefinition.cpp  BuildingCatalogSubsystem.cpp  BFL_BuildingValidation.cpp
    BuildingSubsystem.cpp  BuildingSubsystemPlacement.cpp  BuildingSubsystemIntegrity.cpp  BuildingSubsystemDemolish.cpp
    BuildingSubsystemBlueprints.cpp  BuildingSubsystemLines.cpp  BuildingSubsystemLights.cpp  BuildingSubsystemSave.cpp
    BuildingPieceActor.cpp  BuildingLightPieceActor.cpp  BuildingDebrisActor.cpp  BlueprintSiteActor.cpp  BuildingLineActor.cpp
    BuildPreviewActor.cpp  BPC_BuildComponent.cpp  BuildingSaveParticipant.cpp
    DevTools/BuildingDevCommands.cpp  DevTools/BuildingDebugView.cpp
    Tests/BuildingGraphTests.cpp  Tests/BuildingTestWorld.h  Tests/BuildingTestWorld.cpp  Tests/BuildingSpec.cpp
    BuildToolComponent.cpp                       (DELETED)
Outside Building (patches, each owner told):
    GameFrameworkClassTable/BuildingRegistryCarrierComponent.h/.cpp (filled, B19 shell)
    GameFrameworkClassTable/AwakenCharacter.h/.cpp (B19: buildTool type, bindInput)
    GameFrameworkClassTable/AwakenGameState.h/.cpp (B19: buildingSave)
    CombatFramework/CombatComponent.cpp (R03: routeHitToObject)
    CosmeticEventsEnvironmentPresentationFramework/02Tags/T_…h/.cpp (B21: two tags)
    GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp (B06: key Building), GameFlowSafeSpot.cpp (B06, optional)
Build: TheAwaken.Build.cs (+ "Landscape", BD36)
Config: DefaultGame.ini (two asset types), DefaultGameplayTags.ini (Progression.Blueprint.Building.* content tags)
Content: /Game/Awaken/Building/Pieces, /Blueprints; M_BuildPreview; /Game/Awaken/Input/Building; DA_InteractionSettings (Interaction.Deposit); TestMap_Building
```

The spec's §17 names `S_BuildPlacementRequest.h`, `S_BuildValidationResult.h`, `S_PieceSaveRecord.h`, `IBuildable.h`, `IStructuralNode.h`, `UBuildingSubsystem.h`, `ABuildingPieceActor.h`: Doc02 §20.3 puts the structs in one `S_` file and the interfaces in `03Interfaces/BPI_*.h`, and the project's existing shells use those names, so the layout above wins (Doc02 §20.7).

# Appendix B — Tags and data to register

| Kind | Name | Owner / note |
| --- | --- | --- |
| Native tags (B01) | `Building.State.*`, `Building.FailReason.*` (incl. `NoClimbSpace`, `TooFar`, `LineBlocked`, `InUse`, `NotEmpty`), `Building.Category.*`, `Building.Flag.PlayerBase`, `Building.Light.*`, `Building.Piece.Placed/Collapsed/Destroyed/DurabilityChanged`, `Building.Placement.Rejected`, `Building.Blueprint.StepAdvanced/Completed` | B01 §7, §11, Tag Registry |
| Native tags (guide additions, PROPOSED) | `Building.FailReason.KeepOut`, `.NotFound`, `.ItemNotNeeded`, `.NotDamaged`, `.NoFuel`; `Building.Use.Deposit` | add to the Tag Registry |
| Native tag, TEMPORARY | `Interaction.Deposit` | owner B11 |
| Native tags in B21's file | `Cosmetic.Event.Building.PieceCollapsed`, `.BlueprintStep` | owner B21 (A89 already lists them) |
| Content tags | `Progression.Blueprint.Building.*` (StoneWall; Sawmill exists) | owner R06, `DefaultGameplayTags.ini` |
| Text keys | `Building.Prompt.Deposit`, `.Light`, `.Extinguish`; one per `Building.FailReason.*` | owner R10 (string table) |
| Asset types | `BuildingPiece`, `BuildingBlueprint` | `DefaultGame.ini` |
| Save key | `Building` (World, version 1) | never rename (Doc02 19.3) |
| Actor / component tag | `BuildingGround` (setting `groundTag`) on terrain meshes and rocks | level design (BD36) |
| Data fields beyond spec 9.1 | `pieceId`, `displayName`, `pieceActorClass`, `companionActorClass`, `lineActorClass`, `placementMode`, `manuallyBuildable`, `supportBounds`, `autoSupportBounds`, `keepOutExtent`, `maxLineDistance`, `strainedThreshold`, `canHangBelow`, `debrisDamage`, `countsAsPlayerBase`, `fuelSecondsPerItem`, `lightColor` | BD2, BD3, BD5, BD13, BD15, BD17, BD20 |
| Record fields beyond spec §8 | `FS_PieceSaveRecord.isAnchor`, `.restsOnGround`, `.spentMaterials`, `.structureId`; `FS_StructureRefundRecord` (the carrier's `structures`, saved in the snapshot); `FS_BlueprintSiteRecord.hasSecondTransform`, `.secondTransform`, `.placementNumber`; `FS_LineRecord.pointA`, `.pointB`, `.placementNumber` | BD8, BD9, BD23 |

# Appendix C — Open points

**Questions for the designer (each has a working default in the guide):**

1. BD7 — refuse a manual piece that would collapse at once? (default: yes, `NoValidSupport`).
2. BD37 — the blueprint half refund is counted over the whole structure (two one-log beams give one log back), still rounded down per material line. Confirm.
12. BD35 — any piece resting on terrain is fully supported (3.12), not only a Ground-method Anchor (3.2). Confirm, and should 3.2 be reworded?
13. BD36 — what counts as ground: landscape plus meshes tagged `BuildingGround` (rocks). Are there other surfaces (cave floors, cliffs made of meshes) that level design must tag?
14. BD39 — the demolition chain refusal counts only pieces that would really fall. Confirm.
3. BD11 — one press deposits everything that fits (default), or one slot per press?
4. BD16 — repair: full repair for `ceil(cost × missing × 0.5)` per line?
5. BD31 — foundations may sink into terrain; walls may not.
6. BD32 — only a collapse hurts people below, not a piece broken by damage.
7. BD33 — a new campfire is unlit and empty.
8. Is a quarter log (and a half log) heavy (carry-only)? The 3.9 example deposits them like logs.
9. Do explosions (R03 `applyExplosion`) damage pieces?
10. Debris damage amount and shape (A94: "data, not decided"): default 25 in a box 3 m below the piece.
11. A `Building.Piece.Demolished` message does not exist in §11. Should hand demolition raise one (for Save "mark dirty", audio)?
15. **T-1 (tablet tiers, decided option A).** `familyId` and `tierNumber` on both definitions; unlocking stays one tag per definition; locked tiers are never listed; a higher tier is a fresh build. Open: does a family's tier I stay buildable once tier II is unlocked? (Default: yes, nothing hides a lower tier.)
16. **T-3 (tablet pictures).** `thumbnail` and `technicalDrawing` are texture fields. Open: are the drawings hand-made textures, or drawn from the mesh at edit time? (Default: textures.)
17. **T-2 (tablet categories).** Pieces have nine `E_BuildPieceCategory` values and blueprints have none. The tablet shows six categories in its preview, which are placeholders. Open: the final category list and which definitions go in each. (Default: `tabletCategoryTag`, empty on a piece = its piece category.)
18. **Blueprint unlock, as the designer wrote it.** The designer said the framework unlocks "the building as a building (full blueprint)". The code unlocks per definition. With option A each tier has its own tag, so a building and its tiers are not unlocked together. If you want tier I and the base building to come as one, give both the same `requiredBlueprintTag`.

**Handoffs to other owners:**

| Owner | What |
| --- | --- |
| B06 (Mohamed) | Accept the `GameFlowRestoreOrder` key and the optional `GameFlowSafeSpot` patch |
| B09 | `ABuildingLineActor` subclass (travel, direction); `registerUse` on both end pieces while a rider/packet is on a line; drop items at the break point in `EndPlay`; replace `maxLineDistance` with B09's own data if it prefers |
| B10 | Read `IBPI_InteractableToggle::getCurrentState` for the cooking gate; `registerUse` for a running job; `setHolding` for fuel/products; listen to `Collapsed`/`Destroyed` to cancel jobs; the sawmill cut |
| B11 | Own `Interaction.Deposit` (move the tag); doors/windows/fences/furniture call `setObjectState`; a moved furniture piece calls `movePiece` when the grab ends; a cut fence calls `removePiece(id, Demolished, player)` (no refund); the axe cut (3.10) |
| B02 / R14 | Implement `IBPI_BuildKeepOut` on the Friendly/Enemy checkpoint, the death bag and guard points (register with `UBuildingSubsystem::registerKeepOut`); call `cancelLineStart` on Downed |
| R03 (Mohamed) | Accept the `routeHitToObject` patch |
| R07 | Define `IBPI_Climbable`, implement it with `getClimbRoute`; `registerUse(Interaction.Climb, …)` while climbing; climber falls on `Collapsed`; narrow `climbKind` to `UDA_ClimbKind` |
| R12 | Sleeping in a bed piece: `registerUse` on the bed; wake the sleeper on `Collapsed` |
| R13 | Name Building (key `Building`) as a World snapshot source in Doc R13 (§13 IMPLEMENTATION REQUIRED) |
| B12 | Read `Building.Flag.PlayerBase` via `IGameplayTagAssetInterface`; update the nav mesh around placed/collapsed pieces while loaded (A104) |
| B17 | Tablet Blueprints page (replaces the build menu and the known-blueprints page): `getBuildableFamilies`, `getUnlockedTiers`, `getFamilyTiers`, the definitions' thumbnail, drawing and category; the reason line, the totals widget (`onTotalsChanged`), the deposit prompt, the fuel bar; final key map with R04 |
| B21 (Mohamed) | `DT_CosmeticEvents` rows for `PiecePlaced`, `PieceCollapsed`, `BlueprintStep` |
| Doc02 18.1 | A streaming manager that calls `spawnViewFor` / `removeView` per area (BD25) |

# Appendix D — Definition of done

- Clean Editor Development build, no new warnings; whole-module unity stress build clean (`-StressTestUnity -DisableAdaptiveUnity`).
- **Tablet (T-1 to T-3):** `Awaken.Building.Validate` reports no tier problem; with tiers I and II of one family and only I unlocked, `getUnlockedTiers` returns one entry, and after unlocking II it returns two, lowest first; a family with no unlocked tier is absent from `getBuildableFamilies`.
- `Awaken.Building` automation all green, and the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13).
- `Awaken.Build.Validate` = 0 errors on the content.
- BU14.7 steps 1–8 verified from the log; BU14.8 done or recorded as open.
- Doc02 §20.7 checklist: no PascalCase project names, no `b` prefixes, `E_/FS_/BPI_/FD_/T_` everywhere, braces per 20.4.
- After finishing (the project's framework routine): add the **Doc B01 Building** section to `Implementation Guide/IMPLEMENTATION_STATUS.md` (sections table BU0–BU14, deviations, open/handoffs, build/test log, imported FAB assets — same format as R01/R05/B07/R02), run `graphify update .`, then commit and push to `yasir`.

# Appendix E — As built, Dec 18, 2026: the members the optimization pass added

These are excerpts of the project's files. Each one is also reflected in the steps above where the banner says so.

### E.1 `E_CollapseOutcome` (D7, FIX-12)

`Public/BuildingFramework/00Enums/E_BuildingFramework.h`

```cpp
// D7 (FIX-12): what a piece gives back when it COLLAPSES. A Destroyed piece (durability zero) is always Break.
UENUM(BlueprintType)
enum class E_CollapseOutcome : uint8{
    Break,      // nothing comes back (the B01 default)
    Recover     // its materials come back as loose items, never more than a demolish refund
};
```

### E.2 `UDA_BuildingPieceDefinition` additions (FIX-12, FIX-23)

```cpp
    // D7 (FIX-12): a collapsed piece of this kind breaks (default) or gives its materials back as loose items (Recover).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") E_CollapseOutcome collapseOutcome = E_CollapseOutcome::Break;
    // D7: for Recover, the share of the demolish refund that comes back, in percent. Never more than the demolish refund.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "100", Units = "Percent")) float collapseRecoverPercent = 100.0f;
    // FIX-23 (OPT-BLD-008): whether placing or removing this piece changes the navigation mesh. Walls, floors and stairs: true.
    // Decor, lights and small props: false, so they do not rebuild nav tiles on the host.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure") bool affectsNavigation = true;
    // ... in the Light category:
    // FIX-23 (OPT-BLD-007): a dynamic shadow per lit piece costs GPU time with no cap. Off by default; turn it on for the few big lights.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light", meta = (EditCondition = "emitsLight")) bool lightCastsShadows = false;
```

### E.3 `UBuildingSettings` additions (D3, D7, FIX-22 follow-up)

```cpp
    // D3 (FIX-4): net cull distance of a placed piece and its lines. A base that pops in late is very visible, so it is long. Starting value.
    UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "0", Units = "cm")) float pieceCullDistanceCm = 20000.0f;
    // FIX-22 follow-up: how often the host checks a placed piece for changes. A piece is dormant and its changes force an update at once,
    // so a low rate only lowers the host cost of pieces far away (measured: about half at 1 Hz, same bytes). Starting value.
    UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (ClampMin = "0.1", Units = "Hz")) float pieceNetUpdateFrequency = 1.0f;
    // ... in the Collapse category:
    // D7 (FIX-12, OPT-BLD-001): pieces taken down per frame in a collapse. Records go at once; actors, debris, damage and messages follow.
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "1")) int32 takedownsPerFrame = 16;
    // D7: a machine spawns no local debris for a piece farther than this from its local player (the piece still goes). 0 = always.
    UPROPERTY(Config, EditAnywhere, Category = "Collapse", meta = (ClampMin = "0", Units = "cm")) float debrisMaxDistanceCm = 10000.0f;
```

### E.4 `UBPC_BuildComponent`: the score request (D8, FIX-13)

```cpp
    // D8 (FIX-13): the build preview asks the host for the integrity scores of pieces near the preview. Owner only, range-checked, at most 64
    // ids and 20 requests a second; the host answers with clientIntegrityScores. Unreliable: a lost answer is asked for again.
    UFUNCTION(Server, Unreliable) void serverRequestIntegrityScores(const TArray<FGuid>& pieceIds);
    UFUNCTION(Client, Unreliable) void clientIntegrityScores(const TArray<FGuid>& pieceIds, const TArray<float>& scores);
    // ... protected:
    double lastScoreRequestTime = -1.0;   // D8: the host's rate limit for serverRequestIntegrityScores
```

### E.5 `UBuildingSubsystem` additions (D7, D8, FIX-8, FIX-12)

```cpp
    /** D7 rule 8: a collapse's views are still being taken down; build requests are refused until it ends (the client can retry). */
    bool isCollapseInProgress() const{
        return takedownQueue.Num() > 0;
    }
    /** QUERY, host. FIX-8 (OPT-AI-003): is any piece that counts as a player base within radius of location? Reads the records and the
     *  spatial index, no physics query, so its cost follows the pieces near the point, not every primitive in the scene. */
    bool hasPlayerBasePieceWithin(const FVector& location, float radiusCm) const;
    // ---- D8 (FIX-13): the client's copy of scores the host sent for its build preview ----
    /** Client. Stores the host's answer to a preview request. */
    void receiveClientScores(const TArray<FGuid>& pieceIds, const TArray<float>& scores);
    /** Client. Drops a cached score (its piece changed state). */
    void forgetClientScore(const FGuid& pieceId);
    // ... protected:
    // ---- D7 (FIX-12, OPT-BLD-001): a collapse takes its records down at once and its views over frames ----
    struct FQueuedTakedown{
        FS_PieceSaveRecord record;
        E_PieceRemovalReason reason = E_PieceRemovalReason::Collapsed;
        FGuid removedByPlayerId;
        FGameplayTag reasonTag;
    };
    TArray<FQueuedTakedown> takedownQueue;
    bool drainViewsInTick = true;   // false while flushIntegrity settles the records: the view queue never runs in one frame
    /** Records part (at once): lines, light timer, record, index, carrier. Returns false when the piece has no record. */
    bool takeDownRecord(const FGuid& pieceId, E_PieceRemovalReason reason, const FGuid& removedByPlayerId, const FGameplayTag& reasonTag, FQueuedTakedown& outTakedown);
    /** View part (queued for collapses): station, contents, debris damage, recovered materials, the actor, the message, the cosmetic event. */
    void finishTakedown(const FQueuedTakedown& takedown);
    /** Runs up to maxCount queued takedowns. Returns true while some remain. */
    bool drainTakedowns(int32 maxCount);
    /** D7 collapse recovery: the piece's materials as loose items, at most its demolish refund. */
    void recoverMaterials(const FS_PieceSaveRecord& record, const UDA_BuildingPieceDefinition& definition);
    /** D7 local debris: every machine spawns its own, from the collapse cosmetic event. */
    void onCosmeticReceived(FGameplayTag channel, const struct FS_CosmeticEvent& event);
    FGameplayMessageListenerHandle cosmeticListener;
    // ... data:
    // D8: scores the host sent to this client, with the time they arrived, and the ids waiting to be asked for (one request per frame).
    struct FClientScore{
        float score = 0.0f;
        double time = 0.0;
    };
    mutable TMap<FGuid, FClientScore> clientScores;
```

### E.6 `ABuildingPieceActor`: sleeping (D3, FIX-4, FIX-22 follow-up, FIX-23)

The host branch of `BeginPlay` and the dormancy functions, as in `Private/BuildingFramework/BuildingPieceActor.cpp`:

```cpp
void ABuildingPieceActor::BeginPlay(){
    Super::BeginPlay();
    applyDefinitionLook();
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    if(definition != nullptr && mesh != nullptr){
        mesh->SetCanEverAffectNavigation(definition->affectsNavigation);   // FIX-23
    }
    if(building != nullptr && definition != nullptr && !definition->keepOutExtent.IsNearlyZero()){
        building->registerKeepOut(this);   // on every machine, so the client's preview is red there too
    }
    if(HasAuthority()){
        SetNetCullDistanceSquared(FMath::Square(UBuildingSettings::get()->pieceCullDistanceCm));   // D3 (FIX-4): a long distance, a late base pops
        SetNetUpdateFrequency(UBuildingSettings::get()->pieceNetUpdateFrequency);   // FIX-22 follow-up: 1 Hz; wakeForChange forces the update
        SetMinNetUpdateFrequency(FMath::Min(GetMinNetUpdateFrequency(), GetNetUpdateFrequency()));
        goDormant();
        return;
    }
    ...
}

void ABuildingPieceActor::wakeForChange(){
    FlushNetDormancy();   // B01-07: dormant until durability or state changes
    ForceNetUpdate();     // the piece runs at a low net rate (FIX-22 follow-up): send this change now, not at the next 1 Hz slot
    goDormant();
}

void ABuildingPieceActor::goDormant(){
    // A short delay first, so the change reaches every client before the channel sleeps again.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(dormancyTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
            SetNetDormancy(DORM_DormantAll);
        }), 2.0f, false);
    }
}
```
