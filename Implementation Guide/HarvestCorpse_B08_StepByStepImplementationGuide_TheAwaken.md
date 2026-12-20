# TheAwaken — Doc B08 Step-by-Step Implementation Guide
## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `HarvestableCorpseActor` | Has a `UAwakenNetRestComponent`. `setCorpseState` wakes; Carried and `startSettleChecks` call `notifyMoving`; `checkSettled` calls `notifyRested`. | D2, FIX-4 |
| `UHarvestSettings` | New: `corpseRestMode`, `corpseLowRateHz`, `corpseCullDistanceCm` (6500). | D2, D3 |
| Cut trees | The carrier is now a fast array (see B19); `pushCutTrees` is unchanged. | FIX-17 |
| `HarvestableCorpseActor` (relevance) | Registers with `URelevanceSubsystem` as a Corpse in `BeginPlay` (every machine) and leaves in `EndPlay`. The ragdoll body's tick interval follows `URelevanceSettings::corpseTierSettings` (every frame near, 0.25 s Dormant) and skips the bones when not drawn; it is never turned off. | FIX-10 |

---

## Harvest & Corpse Framework (enemy corpses, the deterministic harvest, carrying a body, despawn, felling trees and their regrowth)

Prepared for Yasir · Target: Unreal Engine 5.8 · C++ core with a thin layer of Blueprints
Companion to: *TheAwaken_DocB08_HarvestCorpseFramework_ImplementationSpec* (the spec wins on any conflict). It uses the same format, task-id style and rules as the R01, R05, B07, R02, B01, B09 and B10 guides. Like the B10 guide, it is written against the **real project as it is today** (module `TheAwaken`, macro `THEAWAKEN_API`, the six empty `HarvestCorpseFramework` files, and the real classes of the frameworks already built: R01, B07, B18/B11, R03, R12, R13, B21, B19). Section 0.4 lists every outside name it calls.

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** Optimization decisions D2, D3 and FIX-4, FIX-5, FIX-10 and FIX-17 changed this framework. What changed in this guide, and nothing else:
> 1. **The cut-tree carrier sends changes, not the whole list (FIX-17, OPT-CLS-003).** `UCutTreesCarrierComponent` now holds a fast array (`FS_CutTreeList` of `FS_CutTreeItem`, each wrapping one `FS_CutTreeView`). A cut or a regrowth stage replicates only the trees that changed. The old `TArray<FS_CutTreeView>` with `OnRep_cutTrees` is gone. A client applies the batch in `onListReceived`, which calls `UHarvestSubsystem::applyCutTreeViews` with the new and the previous views. HV10.4 is rewritten from the code. The list is still `COND_None`, because a late joiner needs all of it.
> 2. **A settled corpse goes network dormant (D2, FIX-4, OPT-HRV-001).** New settings in `UHarvestSettings`: `corpseRestMode` (`E_NetRestMode`, default `Sleep`; `LowRate` is the per-class fallback), `corpseLowRateHz` (2) and `corpseCullDistanceCm` (6500, a starting value, D3). `corpseNetUpdateFrequency` (10) is now the rate **while moving**. Every write to a settled corpse wakes it first (`AwakenNet::wakeForWrite`, FIX-5): harvest, carry and pick-up.
> 3. **A far corpse syncs its ragdoll less (FIX-10, D6):** every machine decides from its own view, and skips the bones when the corpse is not drawn.
> 4. **Not changed:** the deterministic harvest, carrying, the despawn timer, felling and regrowth, saving.
> 5. Not yet written into this guide (the code has them): the corpse actor's `netRest` component (`UAwakenNetRestComponent`, `notifyRested`) and the preload entry (OPT-HRV-002). Read `HarvestableCorpseActor.cpp` for them until this guide is extended.

---

## How to use this guide

1. Work top to bottom. Each section ends with **Verify** and **Handoff**. Do not start a section until the previous one compiles and its checks pass.
2. Task ids read `HV6.2` = Harvest Section 6, task 2. `HV` keeps them apart from `S` (R01), `E` (R05), `C` (B07), `CR` (R02), `BU` (B01), `TR` (B09) and `PR` (B10). Each task cites the B08 clause (or related doc) it implements.
3. **Honesty note:** the code was written against UE 5.8 and against the class and function names that exist in the project on 2026-11-29, but **was not compiled**. Expect a few small API or include fixes. After each section, paste the first compiler error (if any) and fix it before moving on; do not "fix forward" across sections.
4. **Prerequisites (all built today):** R01 (Item & Inventory), B07 (Carry), B18 + B11 hold interface (Interaction), R03 (Combat), R12 (Time), R13 (Save), B21 (Cosmetic events), B19 (class table: Character, GameState). **Not required:** B01 (Building) and B09 (Transport) are empty files today; the two places where tree regrowth needs them go through seams with stubs (HD21), exactly like the R01 guide's seams.
5. Everything marked **PROPOSED** (in the spec or in 0.2) is built as written but kept easy to change: every number and every content choice lives in data (Doc00 §2.7).
6. A later section sometimes adds members to a class an earlier section created. Those places say **Header additions** and show only the new lines; the earlier code stays as it is. Where an earlier section has to call a function a later section writes, the earlier section gives it a **TEMPORARY** body that the later section deletes (the B01 guide's pattern).
7. Build commands: the project builds clean only with `-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity` while Rider is open (Integration notes in `IMPLEMENTATION_STATUS.md`). Every dev-command file wraps its anonymous namespace in a file-named namespace, and every test helper has a name unique in the module (the unity-build rule of the 2026-11-14 maintenance).
8. **Message-router rule (the B09/B10 review finding):** always check `GetWorld() != nullptr` before `UGameplayMessageSubsystem::HasInstance`, and register listeners lazily in `OnWorldBeginPlay`. A bare automation world has no router when world subsystems initialise; the Carry crash in the 2026-11-26 integration notes is exactly this.

**What this framework is, in six sentences.** When an enemy or animal dies, its ragdoll becomes an `AHarvestableCorpseActor` where it lies; which *harvest profile* it uses is decided only by a `Harvest.Archetype.*` tag, so a Deer, a Bandit and a monster go through the same code. Holding the interact key on a corpse runs a hold whose length depends on the held item: a harvest tool (a knife, the Axe) gives full speed and full yield, bare hands a slower hold and a reduced yield, rounded per entry with halves up and never below 1. When the hold completes, every yield goes through R01's `grantOrDrop` (a full bag drops the surplus, a heavy yield goes to the hands) and the corpse is gone; instead of harvesting, a player can carry the whole corpse as a Heavy B07 carry and drop it elsewhere, where it is an ordinary corpse again. An untouched corpse despawns after a per-profile lifetime that pauses while it is carried or being harvested, and corpses are never saved. Trees are harvestables too: hitting a standing tree with a felling tool brings it down with physics, the trunk breaks into wood pieces, and a stump with its root is left. The stump regrows through a few stages over 10 to 12 in-game days counted from the saved cut time, postponed while something stands on the spot, and the cut-tree records are the only part of this framework that is saved.

---

## 0.1 Code style reminder (Doc02 §20, designer-confirmed)

| Rule | Right | Wrong |
| --- | --- | --- |
| Variables, params, members, functions | `yieldEntries`, `beginCarryCorpse()` | `YieldEntries`, `BeginCarryCorpse()` |
| Booleans: no `b` prefix | `isSettled`, `includesCarriedWeapon` | `bIsSettled`, `bIncludesCarriedWeapon` |
| Enum / struct / interface / delegate / tag | `E_CorpseState`, `FS_HarvestYieldEntry`, `UBPI_HarvestHittable` + `IBPI_HarvestHittable`, `T_Harvest_Completed` | anything else |
| Components and data assets (Doc02 §2) | `UHarvestSourceComponent`, `UDA_HarvestProfile`, `UDA_TreeType` | `UHarvestComp`, `UHarvestProfileData` |
| Keyword spacing and braces | `if(x){` … `}else{` … closing `}` alone on its line, braces always | `if (x) {`, `} else {`, `if(x) return;` |
| Indent | 4 spaces | tabs |

Names Unreal forces on us that are new in this guide (Doc02 §20.5): `OnConstruction`, `PostInitializeComponents`, `IsAnyRigidBodyAwake`, `SetSkeletalMeshAsset`, `OnRep_meshAsset` (corpse and falling trunk) / `OnRep_corpseState` / `OnRep_hasSettled` / `PostReplicatedReceive` (the fast array's notify, FIX-17) (the replication-notify rule), `DoesSupportWorldType`, `GetServerWorldTimeSeconds`, `RequestDirectParent`. Everything else PascalCase in the code is already on the R01/B07/B10 lists (`BeginPlay`, `EndPlay`, `Initialize`, `Deinitialize`, `OnWorldBeginPlay`, `GetLifetimeReplicatedProps`, `_Implementation`, `IsDataValid`, `GetPrimaryAssetId`, the macros).

> The spec writes names the old way (`BeginHarvestInteraction`, `CompleteHarvest`, `BeginCarryCorpse`, `S_HarvestYieldEntry`, `DA_HarvestProfile`, `ItemID`, `ToolYieldMultiplier`). In code they become `beginHarvestInteraction`, `completeHarvest`, `beginCarryCorpse`, `FS_HarvestYieldEntry`, `UDA_HarvestProfile`, `itemId`, `toolYieldMultiplier`. Same thing, Doc02 §20 spelling.

---

## 0.2 Decisions this guide makes where the spec is silent

B08 is a short spec with a long amendment tail (A87 to A110) that added the tool rule, the rounding, the "first request wins" rule, the carried-corpse rules and the whole tree lifecycle. These are the choices made so you can build without waiting. Each is small and easy to reverse. **Confirm or override any of them** (they are repeated in Appendix C as questions); none blocks Section 0.

| # | Open point | Choice in this guide | Why |
| --- | --- | --- | --- |
| HD1 | §2 says "No subsystem and no corpse registry", but 3.6 (D1) says "this framework's tree registry on the server … part of the World save" | **No corpse registry.** One host-side world subsystem, **`UHarvestSubsystem`**, does three things only: it listens for `Combat.Death` and spawns the corpse (HD2), it forwards B18's hold messages to the corpse they are about (HD8), and it **is** the tree registry plus its R13 World participant (key `Harvest.Trees`). It never lists, counts or looks up corpses | A corpse still owns its own state and its profile, as §2 says. The tree registry is required by 3.6 and cannot live on a tree actor, which goes away with its area |
| HD2 | "AHarvestableCorpseActor is spawned directly by Combat's death-handling" (§2), but R03 is built and its `confirmDeath` only broadcasts `Combat.Death` (server only) | **B08 listens** to `Combat.Death` on the host and spawns the corpse itself. R03 is not changed for this. A victim that is a player (`UCombatLibrary::isPlayerActor`) is ignored: a dead player's ragdoll is visual only and belongs to Doc B02 (A110, XQ-S2-15) | §11 already describes the direction as "Combat calls into Harvest … the death broadcast". One listener, no change to Mohamed's code |
| HD3 | "Which archetype tag a dying enemy carries … referenced by tag only, no hard class dependency" (1.2), and Doc B12 / R16 are empty files today | A tiny component, **`UHarvestSourceComponent`**, on the enemy or animal Blueprint: `archetypeTag`, `carriedWeaponItemId` (the Bandit's weapon, HD9), `removeVictimOnCorpse`. B12 or R16 later fill it from their NPC profile; until then a designer sets it in the Blueprint. No component, or no profile for the tag → no corpse (one Verbose log line) | Data on the enemy, a tag in the middle, no class dependency in either direction |
| HD4 | What happens to the dead enemy actor (A87: "its ragdoll settles and becomes the harvestable corpse where it lies") | The corpse is spawned at the victim's mesh transform with the victim's skeletal mesh and physics asset, and starts its ragdoll **at once** on the host (so the body that settles *is* the corpse). The victim actor is destroyed on the next tick, after every other `Combat.Death` listener has run, unless its component says `removeVictimOnCorpse = false` (for a B12/R14 that wants to remove it itself) | The pose at death is not copied bone by bone in version one; the body falls from the victim's transform. Copying the pose is a visual improvement (Appendix C) |
| HD5 | Ragdoll networking (Doc02 19.7, A107: the server simulates, clients receive its position) | The host simulates the ragdoll; the actor replicates movement at a low rate (`NetUpdateFrequency` from settings). Clients simulate too, and the engine's physics replication pulls their **root body** (the pelvis) toward the host's; the limbs are local. When the host reports `isSettled` (all bodies asleep) every client puts its bodies to sleep where physics replication left them. While carried, physics is off everywhere and the attachment replicates (B07 C10); with no animation the body then shows its reference pose (Appendix C) | A skeletal ragdoll cannot be replicated bone by bone cheaply. The harvestable object is the host's; only limbs are local decoration. PROPOSED |
| HD6 | How a tag finds its `DA_HarvestProfile` | `UHarvestServices` (a game-instance subsystem, every machine) loads every profile (asset type `HarvestProfile`) and every tree type (asset type `TreeType`) once, like R02's recipe catalog. Lookup is **exact tag first, then each parent** (`Harvest.Archetype.Animal.Deer` → `…Animal`), so a family can share one profile. Two profiles for one tag fail the data check | §3.3: a new enemy's yield is a new Data Asset, never a code path |
| HD7 | §7.1 lists `HarvestDuration` *and* the four resolved fields | **No `harvestDuration` field.** 3.2 says the two duration/yield pairs replace the single value; `toolDuration` is the full-speed duration | One number per meaning |
| HD8 | The tool rule (3.2, A106 S3-F19): "the tool is read when the hold starts; switching the held item during the hold cancels the hold" | A tool is the item in the hand (R01 `getShownDefinition`: any item held, wielded or not) whose `itemTags` contains **`Item.Tool.Harvest`** (PROPOSED name; the knife and the Axe carry it). Empty hands are bare-handed (R03's resolution "always resolves to something": the Unarmed entry, which has no tool tag). B18 asks `getHoldDuration` when the hold starts; the corpse reads the tool there and B18's `Interaction.HoldStarted` (forwarded by HD1) stores a **snapshot** (item id and instance id) on the corpse. The corpse binds the harvester's `UHeldItemComponent::onHeldItemChanged`; any change cancels the hold (`cancelHold(Refused)`), and `canActivate` at completion checks the snapshot again | B18 already calls `canActivate` twice (B11 3.4). Two guards, one rule |
| HD9 | "A Bandit profile yielding their equipped weapon + 1x Cloth" (3.1) | Profile flag `includesCarriedWeapon`. The weapon id comes from the victim's `UHarvestSourceComponent::carriedWeaponItemId` and is copied onto the corpse at spawn. It is granted as **quantity 1, never multiplied** (a bare-handed harvest still gives the whole weapon), as a fresh instance (R01 `grantOrDrop` creates instanced items new). PROPOSED | A weapon is one object; "reduced yield" of a sword makes no sense. Its wear is not tracked (no NPC inventory exists) |
| HD10 | Yield rounding (A93 UD12, A98) | Per entry: `quantity × multiplier`, halves round **up** (`floor(x + 0.5)`), then at least **1**. Written once in `FHarvestMath::scaleQuantity` and unit-tested | The designer's rule, in one place |
| HD11 | "First request wins … the second request is refused as in use" (A106 S3-F18), with the PROPOSED tag `Harvest.FailReason.InUse` (§4.1) | The corpse carries B18's **`UInteractionLockComponent`** and answers `E_InteractionLockPolicy::Exclusive`: B18 refuses a second harvester at the press with **`Interaction.FailReason.InUse`**, and its `finishHold` checks the lock again. `Harvest.FailReason.InUse` is **not** created | The B10 guide and the R02 status made the same choice: one meaning, one tag (B18's). Changing it later is a one-line `canInteract` change |
| HD12 | Messages (§8) and the 4-field cosmetic event of Doc B21 (tag, location, instigator, magnitude — no archetype) | `Harvest.CorpseSpawned`: **Server only** on the host plus **Local on every machine**, raised in the corpse's `BeginPlay` from its replicated `archetypeTag` (VFX/Audio get the archetype, which the cosmetic channel cannot carry). `Harvest.Completed`: **Server, then local to the owning player** (a Client RPC on `UHarvestRequestComponent`). Cosmetic events (A89): `Cosmetic.Event.Interaction.Harvested` when a harvest completes, `Cosmetic.Event.World.Break` when a felled tree breaks into pieces. New PROPOSED message `Harvest.Tree.Changed`, local on every machine from the cut-tree carrier | Doc02 19.2: every message states its delivery. The spec's "Needs the cosmetic channel" for CorpseSpawned is met by the corpse's own replication, since the payload does not fit B21's struct (Appendix C) |
| HD13 | How a player starts `BeginCarryCorpse` — B18 gives an actor **one** interaction tag and kind, and the corpse's is the Hold (harvest) | A second, explicit request: **`UHarvestRequestComponent`** on the Character, `serverRequestCarryCorpse(corpse)`. The host validates range from its own eye (`carryRequestRange + rangeSlack`), the corpse's state, and the request gate of R01, then calls B07's `beginCarryActor`. Which key sends it (for example a long press of the carry key) is Doc B17 / R04's (handoff, exactly like B07's unmapped drop and throw) | One press cannot mean "hold to harvest" and "pick up" at once. The dev command and tests call the same function |
| HD14 | Despawn timer units (3.4) | **Real seconds**, per profile (`despawnSeconds`), because it is a loose-object lifetime (Doc02 19.7) and a short gameplay timer (Doc02 19.4), and a corpse is never saved. It **pauses** (the remaining time is kept) while carried or while a harvest hold runs, and resumes when that ends. When it expires while something still holds the lock or the attachment, it re-arms for `despawnRetrySeconds` | "The timer pauses while the corpse is actively being carried or mid-harvest" |
| HD15 | "It stays as data while its area is streamed out" (§2, Doc02 19.9) | Nothing to build: a corpse is a **spawned** actor in the persistent level, and World Partition never unloads spawned actors. It keeps existing (and its timer keeps running) when its area streams out | Stated so nobody builds a corpse record that §10 says must not exist |
| HD16 | Trees: placed actors or foliage (Doc02 19.3 "kind 1 if placed actors, kind 3 if foliage") | **Placed actors now** (`AHarvestableTreeActor`, one per tree in the level). Their record id is nevertheless **kind 3** (A102 ST-12): built from the tree type and the position rounded to `treeIdGridCm` (setting, PROPOSED 50 cm, **frozen before the first save format ships**). A later switch to foliage instances keeps every save valid. The id is computed in `OnConstruction`; two trees of one type in one grid cell fail the data check | The amendment names exactly this id. Building it now costs nothing |
| HD17 | How a tree is cut ("felling is physics based", 3.5; R03 left `routeHitToObject` "for a harvestable") | Melee hits on a standing tree arrive from R03 through a **one-line patch** to `routeHitToObject` and B08's new interface `IBPI_HarvestHittable`. A hit counts only when the weapon carries **`Item.Tool.Fell`** (PROPOSED; the StarterAxe has it, the knife does not); it adds its `amountBefore` to the tree's chop damage, and at `chopHealth` (data) the tree falls. Chop damage is transient (a half-chopped tree is whole again after a reload) | The hook already exists in R03. A separate tag keeps "harvest tool" (knife, Axe) and "felling tool" (Axe) apart |
| HD18 | The fallen trunk and "4 to 5 wood pieces depending on height" (3.5), versus cutting wood into halves/quarters with a cut line (B01 3.10, not physics) | The tree spawns an **`AFallingTreeActor`** (a loose body: host simulates, movement replicates) with the standing mesh, tipped away from the chopper. When it comes to rest (or after `maxFallSeconds`) it **breaks** into `pieceCount × the tree's height scale` (rounded, at least 1) loose items of `pieceItemId` (data on the tree type: PROPOSED `Log` × 4 at scale 1) laid along its length, and raises `Cosmetic.Event.World.Break`. Cutting those logs further is B01 3.10's cut line | The physical fall is this framework's (B01 3.10 says so); the item that results is data. A designer who wants one `Trunk` instead sets `pieceItemId = Trunk`, `pieceCount = 1` |
| HD19 | "If the player removes the root, the tree does not come back" — how is the root removed? | A **hold** on the stump (`Interaction.RemoveRoot`, PROPOSED tag), duration on the tree type, with any item that carries `Item.Tool.Harvest` or `Item.Tool.Fell`; bare hands are refused with `Harvest.FailReason.NeedsTool`. Allowed while the tree is a stump or still regrowing; it yields nothing | Nothing in the spec says more; the smallest working version |
| HD20 | The regrowth schedule ("after about 10 to 12 in-game days … through several growth stages"; "rolled once, when the tree is cut", A106 S3-F20) | At the cut a whole number `regrowDays` is rolled in `[regrowMinDays, regrowMaxDays]` (tree type, PROPOSED 10–12). With `stageCount` stages (the tree type's growth meshes plus the final standing tree), stage *k* is reached once `countedDays ≥ ceil(k × regrowDays / stageCount)`; at the last stage the tree is **Standing** again and its record is removed. `countedDays` is **whole in-game days elapsed since the saved cut time** (`floor((t − cutGameTime) / 86400)` game seconds, R12's fixed day length) minus the postponed days, evaluated at each R12 day start `t`. A tree cut one minute before a rollover has 0 counted days after it; a save and reload never advances anything (A93 EX6, Doc02 19.4) | A full tree after `regrowDays`, a visible sapling well before. Appendix C asks whether "after 10–12 days" meant the start rather than the end of regrowth |
| HD21 | "Regrowth is postponed, and retried each day, while a building piece, a build site, a container or a character occupies the spot", and "a regrowing tree that touches a rope destroys the rope" — B01 and B09 are empty files | Two **seams** (R01's seam registry): `IBPI_TreeRegrowthSpotQuery` (B01 answers from its records once it exists) and `IBPI_TreeRegrowthLineSink` (B09's `destroyLinesTouchingBox`, TD18 of the B09 guide). The stubs: the spot query does a world overlap of the tree's regrowth box against pawns and world-dynamic objects (unloaded → free); the line sink only counts calls. Before **each** stage advance the spot is checked; blocked → `postponedDays += 1`, retried at the next day; free → the stage advances, then the line sink is called with the box | The B09 guide already exposes exactly that call for B08. Pieces are never destroyed by regrowth |
| HD22 | Which machine knows which trees are cut (Doc02 19.1; B19 places a "cut-tree carrier" on the GameState, confirmed 2026-10-18) | B19's existing **empty** `UCutTreesCarrierComponent` gets one replicated array of `FS_CutTreeView` (id, state, stage). The host writes it from the registry; its `OnRep` re-applies every loaded tree actor and raises `Harvest.Tree.Changed`. A standing tree has no entry. Tree actors themselves do not replicate | Rule 1: one replicated carrier on the GameState. A late joiner gets the whole list in the initial replication |
| HD23 | Save (3.6: the tree records are "part of the World save (Doc B06 3.6 step 9)") | `UHarvestSubsystem` is R13's World participant **`Harvest.Trees`**, version 1: the list of tree records that are not standing. The fallen trunk, logs, corpses and harvest drops are never saved (§10, Doc00 §9, Doc02 19.7) | The same pattern as R01's `Inventory.World` participant |
| HD24 | Catch-up after a sleep skip or a long time away (R12 3.6) | One R12 **day-start timer** for the whole registry (only while a stump record is waiting). Its callback evaluates every missed day in order, from the last evaluated day + 1 to the due day; each day is one retry chance for a blocked tree. Deterministic, and nothing ticks (Doc02 19.4) | The B10 crops use the same timer |
| HD25 | What a corpse refuses | `Harvest.FailReason.Carried` (a harvest press while it is carried — normally unreachable, since a carried corpse is attached to somebody's hands, but B18 asks), `Harvest.FailReason.BeingHarvested` (a carry request while a hold runs), and B07's `Interaction.FailReason.HandsFull` / `Carry.FailReason.*` passed through unchanged | Doc02 §6: a refusal is always a tag |
| HD26 | Harvesting while the harvester carries something (B07 3.6, its guide's handoff "refuse … a harvest while the harvester carries") | Nothing to build: B18 already refuses every interaction whose tag is not in `allowedWhileCarrying` with `Interaction.FailReason.HandsFull`. `Interaction.Harvest` and `Interaction.RemoveRoot` are simply **not** added to that list. The Axe swing is refused by R03's own carry lockout | Both owners already enforce it |
| HD27 | Difficulty or enemy-condition modifiers on the yield (3.1 "if wanted later") | **Not built.** `UDA_HarvestProfile` has no modifier fields yet | 3.1 says "later" |
| HD28 | The heavy yield (A103 S4-F01: "a heavy harvest or cut yield never goes into the bag") | Nothing extra: R01's `grantOrDrop` already sends an item with a carry cost to a free carry slot or drops it loose beside the player (B07 guide C4.2). The felled tree's pieces are loose from the start (HD18) | One rule, one owner |

---

## 0.3 Section map and dependency order

```
HV0 scaffolding ─ HV1 types, tags, interfaces, seams, stubs ─ HV2 data: profiles, tree types, catalog, content
HV3 the pure rules (yield rounding, tree ids, regrowth stages; unit-tested, no world)
HV4 the harvest source component (what a dying enemy is)
HV5 the corpse actor core (state, ragdoll, replication, despawn timer)
HV6 the harvest subsystem core (death → corpse, hold forwarding)
HV7 harvesting in place (B18 hold, tool snapshot, completeHarvest, grantOrDrop, messages)
HV8 carrying the whole corpse (B07 seam, the request component)
HV9 trees: the tree actor, felling, the falling trunk, root removal
HV10 the tree registry: records, the carrier, regrowth, the seams, save
HV11 patches outside Harvest (R03, R01 tags, B19 Character and carrier, content tables)
HV12 networking summary ─ HV13 dev tools, tests, acceptance
```

Each section depends only on earlier ones. HV9 and HV10 are written in that order but compile together (the tree actor calls the registry): HV9 gives the registry calls TEMPORARY bodies.

## 0.4 What this guide uses from the project (check once)

These names were read from the code on 2026-11-29. If one differs in your tree, fix the guide's call, not their code.

| Piece | Used for |
| --- | --- |
| **R01** `UBFL_Inventory` (`isServerWorld`, `grantOrDrop(player, stack)`, `makeFreshInstance`; **not** `makeEntry`, which is private), `InventoryTime::hoursToGameSeconds`, `UInventoryServices` (`get`, `registerSeam`, `getSeam`, `getGameTime`, `spawnLooseItem`), `UItemCatalogSubsystem` (`get`, `getDefinition`), `UDA_ItemDefinition` (`itemId`, `itemTags`, `isInstanced`, `isHeavy`), `FS_ItemStack`, `FS_GrantResult` (`quantityStored`, `quantityDropped`, `quantityCarried`), `UHeldItemComponent` (`findFor(PlayerState)`, `getHeldState`, `getShownDefinition`, `onHeldItemChanged`), `FS_HeldItem` (`itemId`, `instanceId`, `isEmpty`), `UInventoryRequestComponent` (`findFor`, `gate(needsHands, allowWhenIncapacitated)`, `refuse`), `InventoryLog::roleName`, tags `T_Inventory_FailReason_NotServer` / `_NotFound` / `_OutOfRange` / `_InvalidRequest` | yields, the tool, requests, logging |
| **R01 tests** `FInventoryTestFixture` (`world`, `services`, `catalog`, `addStackable`, `addInstanced`, `addHeavy`, `makePlayer`, `makeCharacterFor`, `stub`, `setGameTime`, `expectForeignStartupErrors`), `AInventoryTestPlayerState`, `AInventoryTestCharacter`, `UStubLooseItemSpawner` | automation |
| **B07** `UCarryComponent` (`findOn`, `beginCarryActor`, `isCarryActive`), `FS_CarryBeginResult` (`succeeded`, `failReason`), `IBPI_CarryableActor` (all four), `E_EndCarryReason`, `UBFL_Carry::isCarryActive` | carrying a corpse |
| **B18 / B11** `IBPI_Interactable` (all nine), `IBPI_InteractableHoldToActivate` (all three), `E_InteractionKind::Hold`, `E_InteractionLockPolicy::Exclusive`, `E_InteractionHoldCancelReason::Refused`, `FS_InteractionPrompt`, `FS_InteractionNoise`, `FS_InteractionHoldMessage` (`player`, `target`), `UInteractionComponent::cancelHold`, `UInteractionLockComponent` (`isHeldBy`), tags `T_Interaction_HoldStarted` / `_HoldCancelled`, `T_Interaction_FailReason_InUse` / `_NotAllowedInState` / `_HandsFull` | the two holds |
| **R03** `FS_DeathMessage` (`instigator`, `victim`, `damageTypeTag`), `T_Combat_Death`, `UCombatLibrary` (`isPlayerActor`, `getMessages`), `FS_DamageEvent` (`instigator`, `amountBefore`, `weaponItemId`, `hitLocation`, `hitDirection`), `UCombatComponent::routeHitToObject` (patched in HV11.1) | the entry trigger, felling |
| **R12** `UTimeSubsystem` (`get`, `getGameTime`, `getDaysPassed`, `isClockReady`, `scheduleAtDayStart`, `cancelTimer`), `FD_TimeDue`, `FS_TimerHandle` | cut time, regrowth days |
| **R13** `IBPI_SaveParticipant` (all eight), `USaveSubsystem` (`registerParticipant`, `unregisterParticipant`), `E_SaveScope::World`, `FS_SaveSlotHeader` | the tree records |
| **B21** `UCosmeticEventSubsystem` (`get`, `raiseCosmeticEvent`, `makeInstigatorId`), `FS_CosmeticEvent`, tags `T_Cosmetic_Event_Interaction_Harvested`, `T_Cosmetic_Event_World_Break` | two cosmetic events |
| **B19** `AAwakenCharacter` (constructor), `AAwakenGameState::getCutTrees`, `UCutTreesCarrierComponent` (empty today, filled in HV11.4) | the request component, the carrier |
| **GameplayMessageRouter** `UGameplayMessageSubsystem` (`HasInstance`, `Get`, `BroadcastMessage`, `RegisterListener`, `FGameplayMessageListenerHandle::Unregister`) | messages (rule 8 in "How to use") |

## 0.5 What already exists in the Harvest folders

```
Public/HarvestCorpseFramework/
    01Structs/S_HarvestCorpseFramework.h     (empty)   ← FS_HarvestYieldEntry (B08 §6) and the other structs
    02Tags/T_HarvestCorpseFramework.h        (empty)   ← Harvest.* tags (B08 §5)
    DA_HarvestProfile.h                      (empty)   ← UDA_HarvestProfile (B08 §7.1)
    HarvestableCorpseActor.h                 (empty)   ← AHarvestableCorpseActor (B08 §4.1)
Private/HarvestCorpseFramework/
    02Tags/T_HarvestCorpseFramework.cpp      (empty)
    HarvestableCorpseActor.cpp               (empty)
```

Nothing calls them yet. Other files this guide **fills** that exist today as empty or near-empty placeholders: `GameFrameworkClassTable/CutTreesCarrierComponent.h/.cpp` (B19's carrier, a constructor only). Neighbours that are **empty files today** and that Harvest therefore reaches only through seams or handoffs: `BuildingFramework` (B01: the regrowth spot, HD21), `ItemTransportFramework` (B09: the rope, HD21), `AINPCFramework` / `NPCFramework` / `SpawnFramework` (B12, R16, R14: who sets the archetype tag, HD3), `CharacterAnimationFramework` (R07: the harvest montage). Each one is a handoff in Appendix C.

---

# SECTION 0 — Scaffolding

**Goal:** an empty Harvest framework that compiles and logs.
**Spec:** Doc02 §14, §20.3; Doc B22 3.6 (`LogAwakenHarvest`).
**Depends on:** nothing new (R01, B07, B18, R03, R12, R13, B21, B19 are built).

### Files

```
Public/HarvestCorpseFramework/
    00Enums/   03Interfaces/   04Delegates/ (kept empty)
    HarvestLog.h          UHarvestSettings.h          (new)
Private/HarvestCorpseFramework/
    DevTools/   Stubs/   Tests/
    HarvestLog.cpp        UHarvestSettings.cpp        (new)
```

### HV0.1 — Folders

From `Source/TheAwaken`:

```bash
mkdir -p Public/HarvestCorpseFramework/00Enums Public/HarvestCorpseFramework/03Interfaces Public/HarvestCorpseFramework/04Delegates
mkdir -p Private/HarvestCorpseFramework/DevTools Private/HarvestCorpseFramework/Stubs Private/HarvestCorpseFramework/Tests
```

No `TheAwaken.Build.cs` change: `GameplayTags`, `GameplayAbilities`, `PhysicsCore`, `StructUtils` and the message router are already dependencies (R01, B07, R03, R13).

### HV0.2 — Log category

`Public/HarvestCorpseFramework/HarvestLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenHarvest.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenHarvest, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: HARVEST_LOG(Log, this, "text %d", value);
#define HARVEST_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenHarvest, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

`Private/HarvestCorpseFramework/HarvestLog.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestLog.h"

DEFINE_LOG_CATEGORY(LogAwakenHarvest);
```

### HV0.3 — Project settings

Per-archetype values live on the harvest profile and per-tree-type values on the tree type. Only the framework-wide numbers are here.

`Public/HarvestCorpseFramework/UHarvestSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "UHarvestSettings.generated.h"

class AHarvestableCorpseActor;

// Project Settings -> Game -> Awaken Harvest. Every value is tuning data (Doc00 2.7).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Harvest"))
class THEAWAKEN_API UHarvestSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UHarvestSettings();

    static const UHarvestSettings* get(){
        return GetDefault<UHarvestSettings>();
    }

    // HD13, Doc02 19.6: host eye to the corpse for a carry request. Inclusive.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float carryRequestRange = 300.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // HD4: the class spawned for a corpse. A Blueprint child of AHarvestableCorpseActor may add effects; empty = the C++ class.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse") TSoftClassPtr<AHarvestableCorpseActor> corpseActorClass;
    // MUST equal interactionChannel of Doc B18's DA_InteractionSettings (ECC_GameTraceChannel1 today): the corpse, the stump and
    // a regrowing tree overlap it so the focus sweep finds them (B18: "interactables must OVERLAP it").
    UPROPERTY(Config, EditAnywhere, Category = "Interaction") TEnumAsByte<ECollisionChannel> interactionChannel = ECC_GameTraceChannel1;

    // HD12: Harvest.CorpseSpawned is raised on a machine only if the corpse is younger than this (server seconds), so a late joiner or a
    // corpse that becomes relevant again does not replay the spawn effects.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0.1")) float spawnedMessageWindowSeconds = 2.0f;
    // HD5: how often a corpse sends its position while its ragdoll moves. Low on purpose (Doc02 19.7).
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1")) float corpseNetUpdateFrequency = 10.0f;
    // D2 (FIX-4, OPT-HRV-001): Sleep = dormant once the ragdoll has settled; LowRate = never dormant, corpseLowRateHz once settled.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse") E_NetRestMode corpseRestMode = E_NetRestMode::Sleep;
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1", Units = "Hz")) float corpseLowRateHz = 2.0f;
    // D3: net cull distance of a corpse (starting value, to be tested).
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0", Units = "cm")) float corpseCullDistanceCm = 6500.0f;
    // HD5: seconds between the host's "has the ragdoll come to rest" checks.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "0.1")) float settleCheckSeconds = 0.5f;
    // HD14: a lifetime that ends while the corpse is still held re-arms for this long.
    UPROPERTY(Config, EditAnywhere, Category = "Corpse", meta = (ClampMin = "1")) float despawnRetrySeconds = 5.0f;

    // HD16 (A102 ST-12): the grid of the deterministic tree id. FROZEN before the first save format ships: changing it
    // gives every tree a new id, and every saved cut tree would stand again.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float treeIdGridCm = 50.0f;
    // HD18: a falling trunk that is still moving after this long breaks into pieces where it is.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float maxFallSeconds = 8.0f;
    // HD18: the push at the top of the trunk, away from the chopper (impulse, cm/s x mass is handled by the engine).
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "0")) float fallPushSpeed = 150.0f;
    // HD5/HD18: how often a falling trunk sends its position.
    UPROPERTY(Config, EditAnywhere, Category = "Trees", meta = (ClampMin = "1")) float fallingTreeNetUpdateFrequency = 20.0f;
};
```

`Private/HarvestCorpseFramework/UHarvestSettings.cpp`

```cpp
#include "HarvestCorpseFramework/UHarvestSettings.h"

UHarvestSettings::UHarvestSettings(){
    CategoryName = TEXT("Game");
}
```

### Verify (Section 0)
Clean build, zero new warnings. *Project Settings → Game → Awaken Harvest* shows `carryRequestRange = 300` and `treeIdGridCm = 50`.

### Handoff
Folders, log and settings exist. Nothing is exported to other frameworks yet.

---

# SECTION 1 — Types, Tags, Interfaces, Seams and Stubs

**Goal:** every shared type in one place, the three interfaces, and the two stubs.
**Spec:** B08 §5, §6, §8; 3.2, 3.5, 3.6; Doc02 §2, §6, §20.2, §20.3; Doc00 §4.2.
**Depends on:** Section 0.

### HV1.1 — Enums

`Public/HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_HarvestCorpseFramework.generated.h"

// What a corpse is doing (B08 3.2, 3.4). Replicated; never saved (§10).
UENUM(BlueprintType)
enum class E_CorpseState : uint8{
    Lying,        // an ordinary corpse where it lies: harvestable, carryable, its lifetime runs
    Harvesting,   // a harvest hold runs on it: lifetime paused, a carry is refused (A106 S3-F18)
    Carried       // in somebody's hands (B07): lifetime paused, a harvest is refused (A93)
};

// The three states of a tree record (B08 3.6 "standing, cut with the root left, root removed").
// Standing is the default and has no record. Saved by value: never reorder, only append (Doc02 19.3).
UENUM(BlueprintType)
enum class E_TreeState : uint8{
    Standing,
    Stump,          // cut, the root is left: it regrows (3.5); stage 0 = a bare stump
    RootRemoved     // never comes back (3.5)
};

// Which of the profile's two duration/yield pairs applies (3.2).
UENUM(BlueprintType)
enum class E_HarvestToolKind : uint8{
    BareHanded,
    Tool
};
```

### HV1.2 — Structs and messages

This fills the existing empty `S_HarvestCorpseFramework.h`. Doc02 §20.2 spells the spec's `S_HarvestYieldEntry` as `FS_HarvestYieldEntry`.

`Public/HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_HarvestCorpseFramework.generated.h"

class AActor;
class APlayerState;

// B08 §6. One line of a deterministic harvest table: always exactly this, for this archetype (3.1).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestYieldEntry{
    GENERATED_BODY()

    // An R01 item id. The harvest only grants a reference to it (§0.2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest") FName itemId;
    // Before the tool or bare-handed multiplier (3.2, A98).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "1")) int32 quantity = 1;
};

// ---- Message payloads (B08 §8, HD12). Gameplay Messages are local to the machine that sends them (Doc02 19.2). ----

// Harvest.CorpseSpawned. Server only on the host, and local on every machine from the corpse's replicated archetype (HD12).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestCorpseSpawnedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGameplayTag archetypeTag;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TObjectPtr<AActor> corpse = nullptr;
};

// Harvest.Completed. Server, then local to the owning player (B08 §8). itemsGranted is what the profile gave, after rounding;
// the three counts say where it went (R01 FS_GrantResult: bag, ground, hands).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestCompletedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGameplayTag archetypeTag;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") TArray<FS_ItemStack> itemsGranted;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityStored = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityDropped = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 quantityCarried = 0;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_HarvestToolKind toolKind = E_HarvestToolKind::BareHanded;
};

// Harvest.Tree.Changed (PROPOSED, HD12). Local on every machine, raised from the cut-tree carrier.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestTreeChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGuid treeId;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_TreeState state = E_TreeState::Standing;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 stage = 0;
};

// ---- Trees (B08 3.5, 3.6) ----

// B08 3.6 "the record". Host only; saved in the World save (HD23). Only trees that are not standing have one.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TreeRecord{
    GENERATED_BODY()

    // Kind 3 id (Doc02 19.3, A102 ST-12): type + position on the grid. Never renamed (Doc02 19.8 rule 5).
    UPROPERTY(SaveGame) FGuid treeId;
    UPROPERTY(SaveGame) FName treeTypeId;
    // Kept so the regrowth box can be built while the area is unloaded (HD21).
    UPROPERTY(SaveGame) FVector location = FVector::ZeroVector;
    UPROPERTY(SaveGame) float yaw = 0.0f;
    UPROPERTY(SaveGame) E_TreeState state = E_TreeState::Stump;
    // 0 = a bare stump; stageCount = standing (the record is then removed).
    UPROPERTY(SaveGame) int32 stage = 0;
    // 3.5: "the game time at which it was cut is saved with the tree". Absolute R12 game seconds (Doc02 19.4).
    UPROPERTY(SaveGame) int64 cutGameTime = 0;
    // The R12 day count at the cut: where the day-by-day evaluation starts (HD24). The counting itself uses cutGameTime (HD20).
    UPROPERTY(SaveGame) int64 cutDay = 0;
    // Rolled once, when the tree was cut (A106 S3-F20).
    UPROPERTY(SaveGame) int32 regrowDays = 0;
    // Days a blocked spot postponed the regrowth (HD21).
    UPROPERTY(SaveGame) int32 postponedDays = 0;
    // The last day this record was evaluated (HD24).
    UPROPERTY(SaveGame) int64 lastEvaluatedDay = 0;

    bool isWaitingToRegrow() const{
        return state == E_TreeState::Stump;
    }
};

// The snapshot of the World participant Harvest.Trees, version 1 (HD23).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HarvestTreesSaveSnapshot{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FS_TreeRecord> trees;
};

// What every machine knows about a cut tree (HD22). Replicated in UCutTreesCarrierComponent. A standing tree has no entry.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CutTreeView{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Harvest") FGuid treeId;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") E_TreeState state = E_TreeState::Stump;
    UPROPERTY(BlueprintReadOnly, Category = "Harvest") int32 stage = 0;
};
```

> No delegate is declared in this framework, so `04Delegates` stays empty (Doc02 §20.3 keeps the folder). Message payloads are plain structs, not delegates.

### HV1.3 — Tags (B08 §5, §8; HD8, HD11, HD12, HD17, HD19, HD25)

This fills the existing empty tag files. Tags are declared natively, like every built framework. **Not redefined here** (owners' headers are included where they are used): `Interaction.FailReason.InUse` / `NotAllowedInState` / `HandsFull`, `Interaction.HoldStarted` / `HoldCancelled` (B18), `Combat.Death` (R03), `Cosmetic.Event.Interaction.Harvested` / `World.Break` (B21). `Item.Tool.Harvest` and `Item.Tool.Fell` belong to R01's `Item.*` root and are added to R01's file in HV1.6.

`Public/HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h`

```cpp
#pragma once

#include "NativeGameplayTags.h"

// B08 §5. Which DA_HarvestProfile a dying enemy's corpse uses. The leaves are content: add one per family as profiles are made
// (Doc02 19.8 rule 1). The code only ever uses the root, for the editor filter and the parent walk of HD6.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Human);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Human_Bandit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Animal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Animal_Deer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Monster);

// Messages (B08 §8, HD12)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_CorpseSpawned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Completed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Tree_Changed);          // PROPOSED (HD12)

// Refusal reasons (Doc02 §6, HD19, HD25). Add one DT_ReasonText row per tag (Doc R10 3.9, HV11.5).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_Carried);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_BeingHarvested);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_NeedsTool);

// Interaction type tags owned by this framework (B18 §5: each owner names its interactables). Doc B11 declares the others.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_Harvest);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_RemoveRoot);       // PROPOSED (HD19)
```

`Private/HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.cpp`

```cpp
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype, "Harvest.Archetype", "Root. Which DA_HarvestProfile a corpse uses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Human, "Harvest.Archetype.Human", "Human corpses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Human_Bandit, "Harvest.Archetype.Human.Bandit", "Bandit: weapon + cloth (Doc B08 3.1)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Animal, "Harvest.Archetype.Animal", "Animal corpses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Animal_Deer, "Harvest.Archetype.Animal.Deer", "Deer: meat + hide (Doc B08 3.1)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Monster, "Harvest.Archetype.Monster", "Monster corpses (Doc B08 5)");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_CorpseSpawned, "Harvest.CorpseSpawned", "Server only, and local on every machine from the corpse's replicated archetype. VFX, Audio");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Completed, "Harvest.Completed", "Server, then local to the owning player. UI item popup, Inventory");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Tree_Changed, "Harvest.Tree.Changed", "PROPOSED. Local on every machine, from the cut-tree carrier. Audio, VFX");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_Carried, "Harvest.FailReason.Carried", "The corpse is being carried (Doc B08 3.2, A93)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_BeingHarvested, "Harvest.FailReason.BeingHarvested", "A harvest hold runs on this corpse (Doc B08 3.4)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_NeedsTool, "Harvest.FailReason.NeedsTool", "PROPOSED. Removing a root needs a tool (HD19)");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Interaction_Harvest, "Interaction.Harvest", "Hold. In-place harvest of a corpse (Doc B08 3.2, Doc B11 3.4)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Interaction_RemoveRoot, "Interaction.RemoveRoot", "PROPOSED. Hold. Remove a stump's root (Doc B08 3.5)");
```

> If the project's Tag Registry later gives `Interaction.Harvest` to Doc B11's file, move the two lines there and include that header instead: a second definition with the same C++ name will not link (B11's own warning in `T_InteractionFrameworkExtension.h`).

### HV1.4 — Interfaces

Three small interfaces. One is **incoming** (R03 calls it), two are **outgoing seams** (B01 and B09 will implement them).

`Public/HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h` — **incoming.** A world object that reacts to a weapon hit as a harvestable (a standing tree). R03's `routeHitToObject` calls it (HV11.1).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "BPI_HarvestHittable.generated.h"

UINTERFACE(BlueprintType)
class UBPI_HarvestHittable : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_HarvestHittable{
    GENERATED_BODY()

public:
    // Server. A melee hit landed on this object (Doc R03 3.3, the object branch). Return true when the object took the hit, so
    // Combat stops looking for another receiver. The weapon is damageEvent.weaponItemId (HD17).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    bool receiveHarvestHit(const FS_DamageEvent& damageEvent);
};
```

`Public/HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h` — **outgoing seam, owner Doc B01** (HD21).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_TreeRegrowthSpotQuery.generated.h"

UINTERFACE(BlueprintType)
class UBPI_TreeRegrowthSpotQuery : public UInterface{
    GENERATED_BODY()
};

// OUTGOING, owner Doc B01. Doc B08 3.5: "Regrowth is postponed, and retried each day, while a building piece, a build site,
// a container or a character occupies the spot; pieces are never destroyed." B01 answers from its records, so it works while the
// area is unloaded. Until B01 is built, UStubTreeRegrowthSpotQuery does a world overlap (HV1.5).
class THEAWAKEN_API IBPI_TreeRegrowthSpotQuery{
    GENERATED_BODY()

public:
    // Host. True when something that must not be destroyed stands in the box. blockerName is for the log only.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    bool isRegrowthSpotBlocked(UObject* worldContext, const FBox& box, FString& blockerName);
};
```

`Public/HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h` — **outgoing seam, owner Doc B09** (HD21; the B09 guide's TD18).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_TreeRegrowthLineSink.generated.h"

UINTERFACE(BlueprintType)
class UBPI_TreeRegrowthLineSink : public UInterface{
    GENERATED_BODY()
};

// OUTGOING, owner Doc B09. Doc B08 3.5 / B09 3.5: "a regrowing tree that touches a rope destroys the rope". B09's
// UTransportSubsystem::destroyLinesTouchingBox(box) implements it (B09 guide TD18): only the line goes, never its ends.
class THEAWAKEN_API IBPI_TreeRegrowthLineSink{
    GENERATED_BODY()

public:
    // Host. Returns how many lines were removed.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    int32 destroyLinesTouchingBox(UObject* worldContext, const FBox& box);
};
```

### HV1.5 — Stub implementations

`Private/HarvestCorpseFramework/Stubs/HarvestStubs.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestStubs.generated.h"

// TEMPORARY STUB — owner Doc B01. A world overlap of the box against pawns and world-dynamic objects (characters, containers,
// placed pieces). Loose bodies (physics objects: logs, corpses) do not block: B08 3.5 lists pieces, build sites, containers and
// characters only. Ignores the tree's own stump and the static landscape. Unloaded area: nothing to overlap, so free.
UCLASS()
class THEAWAKEN_API UStubTreeRegrowthSpotQuery : public UObject, public IBPI_TreeRegrowthSpotQuery{
    GENERATED_BODY()

public:
    virtual bool isRegrowthSpotBlocked_Implementation(UObject* worldContext, const FBox& box, FString& blockerName) override;

    // Tests: force an answer without building a world. -1 = do the overlap, 0 = free, 1 = blocked.
    int32 forcedAnswer = -1;
    int32 callCount = 0;
};

// TEMPORARY STUB — owner Doc B09. Counts the calls; removes nothing (there are no lines before B09 exists).
UCLASS()
class THEAWAKEN_API UStubTreeRegrowthLineSink : public UObject, public IBPI_TreeRegrowthLineSink{
    GENERATED_BODY()

public:
    virtual int32 destroyLinesTouchingBox_Implementation(UObject* worldContext, const FBox& box) override;

    int32 callCount = 0;
    FBox lastBox = FBox(ForceInit);
};
```

`Private/HarvestCorpseFramework/Stubs/HarvestStubs.cpp`

```cpp
#include "HarvestStubs.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"

bool UStubTreeRegrowthSpotQuery::isRegrowthSpotBlocked_Implementation(UObject* worldContext, const FBox& box, FString& blockerName){
    callCount++;
    if(forcedAnswer >= 0){
        blockerName = forcedAnswer == 1 ? TEXT("forced") : FString();
        return forcedAnswer == 1;
    }
    UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    if(world == nullptr){
        return false;
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, box.GetCenter(), FQuat::Identity, objects, FCollisionShape::MakeBox(box.GetExtent()));
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(actor != nullptr){
            blockerName = actor->GetName();
            return true;
        }
    }
    return false;
}

int32 UStubTreeRegrowthLineSink::destroyLinesTouchingBox_Implementation(UObject* worldContext, const FBox& box){
    callCount++;
    lastBox = box;
    HARVEST_LOG(Verbose, worldContext, "stub line sink: a regrowing tree box at %s (no lines exist before Doc B09)", *box.GetCenter().ToString());
    return 0;
}
```

> The tree's own components are static meshes on `ECC_WorldStatic` (HV9.1), so the overlap never finds the tree itself.

The stubs are registered by `UHarvestServices` in HV2.4, which is the first class that exists on every machine.

### HV1.6 — Patch Doc R01 (`T_ItemInventoryFramework.h/.cpp`, owner R01): the two tool tags

Section 2 already uses them, so they are added now. In `Public/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h`, next to the `T_Item_Category_*` lines:

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Item_Tool_Harvest);   // Doc B08 3.2 (PROPOSED name): full-speed harvest (the knife, the Axe)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Item_Tool_Fell);      // Doc B08 3.5 (PROPOSED, HD17): fells a tree (the Axe)
```

In `Private/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.cpp`:

```cpp
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Item_Tool_Harvest, "Item.Tool.Harvest", "Doc B08 3.2: a bladed harvest tool, full speed and full yield");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Item_Tool_Fell, "Item.Tool.Fell", "Doc B08 3.5 (PROPOSED): can fell a standing tree");
```

The content is tagged in HV2.5 (`DA_Item_StarterAxe` both, `DA_Item_Knife` `Item.Tool.Harvest`).

### Verify (Section 1)
Clean build. In the editor's Gameplay Tags list: `Item.Tool.Harvest`, `Item.Tool.Fell`, the six `Harvest.Archetype.*`, `Harvest.CorpseSpawned`, `Harvest.Completed`, `Harvest.Tree.Changed`, the three `Harvest.FailReason.*`, `Interaction.Harvest` and `Interaction.RemoveRoot`.

### Handoff
- Tell the B01 owner: implement `IBPI_TreeRegrowthSpotQuery` from the building records and register it with `UInventoryServices::registerSeam` (it replaces the stub).
- Tell the B09 owner: register the transport subsystem as `IBPI_TreeRegrowthLineSink`; its `destroyLinesTouchingBox` already exists in the B09 guide (TD18), so the implementation is one forwarding line.

---

# SECTION 2 — Data: Harvest Profiles, Tree Types, the Catalog and Content

**Goal:** a designer adds a new enemy's harvest, or a new kind of tree, by making one Data Asset (B08 3.3, Doc02 19.8 rule 1).
**Spec:** B08 §7.1, 3.1, 3.2 (the two pairs), 3.4 (per-profile despawn), 3.5 (tree data); Doc02 19.8 (Primary Data Assets, the data check); HD6, HD7, HD9, HD16 to HD20.
**Depends on:** Section 1.

### HV2.1 — `UDA_HarvestProfile` (fills the empty `DA_HarvestProfile.h`)

`Public/HarvestCorpseFramework/DA_HarvestProfile.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "DA_HarvestProfile.generated.h"

// B08 §7.1. One instance per enemy archetype (§13). Adding a new enemy's yield is a designer task, never a code path (3.3).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HarvestProfile : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("HarvestProfile"));
    }
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // 3.6 (HD3, HD6): the dying enemy's tag resolves to this profile; exact match first, then each parent.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Harvest.Archetype")) FGameplayTag archetypeTag;
    // Localization key of the object name in the prompt (Doc R10 3.3: keys, never sentences). PLACEHOLDER values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName displayNameKey;

    // 3.1: the deterministic table. No weights, no chances.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yield") TArray<FS_HarvestYieldEntry> yieldEntries;
    // HD9: also grant the victim's carried weapon (quantity 1, never multiplied). The Bandit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yield") bool includesCarriedWeapon = false;

    // 3.2 (resolved): a harvest tool gives full speed and full yield. Seconds of the hold (a short real-time timer, Doc02 19.4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.1")) float toolDuration = 4.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.01")) float toolYieldMultiplier = 1.0f;
    // 3.2: bare hands still work, slower and with less (never blocked). PROPOSED values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.1")) float bareHandedDuration = 8.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0.01")) float bareHandedYieldMultiplier = 0.5f;
    // Doc B18 3.9: how loud the hold is. 0 = quiet. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = "0")) float harvestNoiseLoudness = 0.2f;

    // 3.4: real seconds an untouched corpse stays. Per profile: a rare monster may persist longer (HD14). PROPOSED values.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse", meta = (ClampMin = "1")) float despawnSeconds = 600.0f;
    // 3.2, B07 3.1 (A93): a carried corpse is Heavy. The number of carry slots it fills. PROPOSED 2 (both hands).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse", meta = (ClampMin = "1")) int32 carrySlotCost = 2;
    // The label B07 shows in its slot, its log and its debug view (IBPI_CarryableActor::getCarryLabel).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Corpse") FName carryLabel = TEXT("Corpse");

    float getDuration(E_HarvestToolKind toolKind) const{
        return toolKind == E_HarvestToolKind::Tool ? toolDuration : bareHandedDuration;
    }
    float getYieldMultiplier(E_HarvestToolKind toolKind) const{
        return toolKind == E_HarvestToolKind::Tool ? toolYieldMultiplier : bareHandedYieldMultiplier;
    }
};
```

`Private/HarvestCorpseFramework/DA_HarvestProfile.cpp` (new)

```cpp
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_HarvestProfile::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    const auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(!archetypeTag.IsValid() || !archetypeTag.MatchesTag(T_Harvest_Archetype) || archetypeTag == T_Harvest_Archetype.GetTag()){
        fail(TEXT("archetypeTag must be under Harvest.Archetype (a leaf such as Animal.Deer, or a family such as Animal; HD6), not the root (B08 5)"));
    }
    if(yieldEntries.IsEmpty() && !includesCarriedWeapon){
        fail(TEXT("a profile with no yield entries and no carried weapon gives nothing (B08 3.1)"));
    }
    for(int32 index = 0; index < yieldEntries.Num(); index++){
        if(yieldEntries[index].itemId.IsNone() || yieldEntries[index].quantity < 1){
            fail(FString::Printf(TEXT("yieldEntries[%d] needs an item id and a quantity of at least 1 (B08 6)"), index));
        }
    }
    if(toolYieldMultiplier < bareHandedYieldMultiplier || toolDuration > bareHandedDuration){
        fail(TEXT("a tool must be at least as fast and give at least as much as bare hands (B08 3.2)"));
    }
    // Item ids are checked against the R01 catalog by Awaken.Harvest.Validate (HV13.1): the catalog does not exist in the editor check.
    return result;
}
#endif
```

### HV2.2 — `UDA_TreeType` (new)

`Public/HarvestCorpseFramework/DA_TreeType.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_TreeType.generated.h"

class UStaticMesh;

// B08 3.5. One per kind of tree (an oak, a pine). Everything about felling, the wood and the regrowth is data here.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_TreeType : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("TreeType"));
    }
    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // Part of the kind 3 tree id (HD16). Never renamed after release (Doc02 19.8 rule 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName treeTypeId;

    // What each state shows. A stage mesh per growth stage between the stump and the full tree (HD20).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TSoftObjectPtr<UStaticMesh> standingMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TSoftObjectPtr<UStaticMesh> stumpMesh;
    // Stage 1 .. stageCount-1. The last stage is the standing tree. 3.5: "it passes through several growth stages". PROPOSED 2 meshes.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual") TArray<TSoftObjectPtr<UStaticMesh>> growthStageMeshes;

    // HD17: the sum of the felling hits (their amountBefore) that brings the tree down. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling", meta = (ClampMin = "1")) float chopHealth = 100.0f;
    // HD18 (3.5: "about 4 to 5 … depends on its height … PROPOSED: derived from tree height"). PROPOSED: Log x 4 for a tree at
    // scale 1; a placed tree scaled taller or shorter gives round(pieceCount x its Z scale), at least 1 (HV9.4).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling") FName pieceItemId = TEXT("Log");
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Felling", meta = (ClampMin = "1")) int32 pieceCount = 4;

    // HD19: seconds of the root-removal hold. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Root", meta = (ClampMin = "0.1")) float rootRemovalSeconds = 5.0f;

    // HD20 (3.5: "about 10 to 12 in-game days"; rolled once at the cut, A106 S3-F20). Whole in-game days.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth", meta = (ClampMin = "1")) int32 regrowMinDays = 10;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth", meta = (ClampMin = "1")) int32 regrowMaxDays = 12;
    // HD21: half size of the box a growing tree needs, around its base point, rotated with the tree's yaw (cm). The spot check
    // and the rope check both use it. PROPOSED.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Regrowth") FVector regrowthBoxHalfExtent = FVector(60.0f, 60.0f, 400.0f);

    // The stump (stage 0), each growth mesh, then the standing tree.
    int32 getStageCount() const{
        return growthStageMeshes.Num() + 1;
    }
};
```

`Private/HarvestCorpseFramework/DA_TreeType.cpp`

```cpp
#include "HarvestCorpseFramework/DA_TreeType.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_TreeType::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    const auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(treeTypeId.IsNone()){
        fail(TEXT("treeTypeId is empty (Doc02 19.3: it is part of the tree id)"));
    }
    if(standingMesh.IsNull() || stumpMesh.IsNull()){
        fail(TEXT("standingMesh and stumpMesh are required (B08 3.6: standing, a stump, or nothing)"));
    }
    if(regrowMinDays > regrowMaxDays){
        fail(TEXT("regrowMinDays is above regrowMaxDays (B08 3.5)"));
    }
    if(pieceItemId.IsNone()){
        fail(TEXT("pieceItemId is empty: a felled tree must give wood (B08 3.5)"));
    }
    return result;
}
#endif
```

### HV2.3 — Register the two asset types (`Config/DefaultGame.ini`)

Under `[/Script/Engine.AssetManagerSettings]`, next to the `Item` and `Recipe` lines:

```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="HarvestProfile",AssetBaseClass="/Script/TheAwaken.DA_HarvestProfile",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Harvest/Profiles")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
+PrimaryAssetTypesToScan=(PrimaryAssetType="TreeType",AssetBaseClass="/Script/TheAwaken.DA_TreeType",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Harvest/Trees")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

### HV2.4 — `UHarvestServices`: the catalog and the seams (every machine)

`Public/HarvestCorpseFramework/HarvestServices.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "HarvestServices.generated.h"

class UDA_HarvestProfile;
class UDA_TreeType;
class UDA_ItemDefinition;

// HD6. The catalog of harvest profiles and tree types (static content, loaded once, like R02's recipe catalog), the tool rules,
// and the registration of this framework's two outgoing seams in R01's seam registry. Exists on every machine.
UCLASS()
class THEAWAKEN_API UHarvestServices : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UHarvestServices* get(const UObject* worldContext);

    // ---- Catalog ----
    // HD6: exact tag first, then each parent. Null when no profile matches (no corpse, HD3).
    const UDA_HarvestProfile* findProfile(const FGameplayTag& archetypeTag) const;
    const UDA_TreeType* findTreeType(FName treeTypeId) const;
    const TMap<FGameplayTag, TObjectPtr<UDA_HarvestProfile>>& getAllProfiles() const{
        return profiles;
    }
    const TMap<FName, TObjectPtr<UDA_TreeType>>& getAllTreeTypes() const{
        return treeTypes;
    }
    // Ids found more than once when loading. The data check reports them (Doc02 19.8).
    const TArray<FString>& getDuplicates() const{
        return duplicates;
    }
    // Every content problem the editor check cannot see: an item id missing from R01's catalog, a duplicate (HV13.1).
    void validateContent(TArray<FString>& outErrors) const;

    void registerProfile(UDA_HarvestProfile* profile);
    void registerTreeType(UDA_TreeType* treeType);
    void resetForTest();

    // ---- Tool rules (HD8, HD17, HD19) ----
    // 3.2: a held item tagged Item.Tool.Harvest is a tool; anything else, the Unarmed entry and empty hands are bare-handed.
    static E_HarvestToolKind resolveToolKind(const UDA_ItemDefinition* heldDefinition);
    // HD17: only an item tagged Item.Tool.Fell brings a tree down.
    static bool canFell(const UDA_ItemDefinition* weaponDefinition);
    // HD19: any harvest or felling tool removes a root.
    static bool canRemoveRoot(const UDA_ItemDefinition* heldDefinition);

    // One loose-item entry for a drop with no player (a felled trunk's pieces, HV9.4). R01's makeEntry is private, so this mirrors
    // grantOrDrop: an instanced item is a fresh instance; a stackable spoils from now, and 0 means "does not spoil".
    static FS_InventoryEntry makeLooseEntry(const UObject* worldContext, const UDA_ItemDefinition& definition, int32 quantity);

    // ---- Seams (HD21). Never null after Initialize: the stub when the owner has not registered yet. ----
    UObject* getRegrowthSpotQuery() const;
    UObject* getRegrowthLineSink() const;

private:
    void loadAll();
    void registerStubSeams();

    UPROPERTY() TMap<FGameplayTag, TObjectPtr<UDA_HarvestProfile>> profiles;
    UPROPERTY() TMap<FName, TObjectPtr<UDA_TreeType>> treeTypes;
    TArray<FString> duplicates;
};
```

`Private/HarvestCorpseFramework/HarvestServices.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/InventoryTime.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UHarvestServices::Initialize(FSubsystemCollectionBase& Collection){
    Collection.InitializeDependency<UInventoryServices>();
    Collection.InitializeDependency<UItemCatalogSubsystem>();
    Super::Initialize(Collection);
    loadAll();
    registerStubSeams();
    HARVEST_LOG(Log, this, "Harvest framework started (%d profiles, %d tree types)", profiles.Num(), treeTypes.Num());
}

UHarvestServices* UHarvestServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UHarvestServices>() : nullptr;
}

// ---------- Catalog ----------

void UHarvestServices::loadAll(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_HarvestProfile::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerProfile(Cast<UDA_HarvestProfile>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
    ids.Reset();
    manager->GetPrimaryAssetIdList(UDA_TreeType::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerTreeType(Cast<UDA_TreeType>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UHarvestServices::registerProfile(UDA_HarvestProfile* profile){
    if(profile == nullptr || !profile->archetypeTag.IsValid()){
        HARVEST_LOG(Error, this, "Harvest profile %s has no archetypeTag and was not registered", *GetNameSafe(profile));
        return;
    }
    if(profiles.Contains(profile->archetypeTag)){
        duplicates.Add(FString::Printf(TEXT("two harvest profiles for %s (%s)"), *profile->archetypeTag.ToString(), *profile->GetName()));
        HARVEST_LOG(Error, this, "Duplicate harvest profile for %s: %s was not registered", *profile->archetypeTag.ToString(), *profile->GetName());
        return;
    }
    profiles.Add(profile->archetypeTag, profile);
}

void UHarvestServices::registerTreeType(UDA_TreeType* treeType){
    if(treeType == nullptr || treeType->treeTypeId.IsNone()){
        HARVEST_LOG(Error, this, "Tree type %s has no treeTypeId and was not registered", *GetNameSafe(treeType));
        return;
    }
    if(treeTypes.Contains(treeType->treeTypeId)){
        duplicates.Add(FString::Printf(TEXT("two tree types with the id %s (%s)"), *treeType->treeTypeId.ToString(), *treeType->GetName()));
        HARVEST_LOG(Error, this, "Duplicate treeTypeId %s: %s was not registered", *treeType->treeTypeId.ToString(), *treeType->GetName());
        return;
    }
    treeTypes.Add(treeType->treeTypeId, treeType);
}

void UHarvestServices::resetForTest(){
    profiles.Reset();
    treeTypes.Reset();
    duplicates.Reset();
}

const UDA_HarvestProfile* UHarvestServices::findProfile(const FGameplayTag& archetypeTag) const{
    FGameplayTag current = archetypeTag;
    while(current.IsValid()){
        if(const TObjectPtr<UDA_HarvestProfile>* found = profiles.Find(current)){
            return found->Get();
        }
        current = current.RequestDirectParent();
    }
    return nullptr;
}

const UDA_TreeType* UHarvestServices::findTreeType(FName treeTypeId) const{
    const TObjectPtr<UDA_TreeType>* found = treeTypes.Find(treeTypeId);
    return found != nullptr ? found->Get() : nullptr;
}

void UHarvestServices::validateContent(TArray<FString>& outErrors) const{
    outErrors.Append(duplicates);
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const auto checkItem = [catalog, &outErrors](FName itemId, const FString& where){
        if(catalog == nullptr || catalog->getDefinition(itemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("%s names the item %s, which is not in the R01 catalog (Doc02 19.8)"), *where, *itemId.ToString()));
        }
    };
    for(const TPair<FGameplayTag, TObjectPtr<UDA_HarvestProfile>>& pair : profiles){
        for(const FS_HarvestYieldEntry& entry : pair.Value->yieldEntries){
            checkItem(entry.itemId, pair.Value->GetName());
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_TreeType>>& pair : treeTypes){
        checkItem(pair.Value->pieceItemId, pair.Value->GetName());
    }
}

// ---------- Tool rules ----------

E_HarvestToolKind UHarvestServices::resolveToolKind(const UDA_ItemDefinition* heldDefinition){
    return heldDefinition != nullptr && heldDefinition->itemTags.HasTag(T_Item_Tool_Harvest) ? E_HarvestToolKind::Tool : E_HarvestToolKind::BareHanded;
}

bool UHarvestServices::canFell(const UDA_ItemDefinition* weaponDefinition){
    return weaponDefinition != nullptr && weaponDefinition->itemTags.HasTag(T_Item_Tool_Fell);
}

bool UHarvestServices::canRemoveRoot(const UDA_ItemDefinition* heldDefinition){
    return heldDefinition != nullptr && (heldDefinition->itemTags.HasTag(T_Item_Tool_Harvest) || heldDefinition->itemTags.HasTag(T_Item_Tool_Fell));
}

FS_InventoryEntry UHarvestServices::makeLooseEntry(const UObject* worldContext, const UDA_ItemDefinition& definition, int32 quantity){
    if(definition.isInstanced()){
        return UBFL_Inventory::makeFreshInstance(worldContext, definition);
    }
    const UInventoryServices* services = UInventoryServices::get(worldContext);
    const int64 now = services != nullptr ? services->getGameTime() : 0;
    FS_InventoryEntry entry;
    entry.itemId = definition.itemId;
    entry.totalQuantity = FMath::Max(quantity, 1);
    entry.spoilAtTime = definition.canSpoil ? now + InventoryTime::hoursToGameSeconds(definition.spoilTimeHours) : 0;
    return entry;
}

// ---------- Seams ----------

void UHarvestServices::registerStubSeams(){
    UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr){
        return;
    }
    // A real owner (B01, B09) that registered first wins; otherwise the stub (R01 guide seam rule).
    if(services->getSeam(UBPI_TreeRegrowthSpotQuery::StaticClass()) == nullptr){
        services->registerSeam(UBPI_TreeRegrowthSpotQuery::StaticClass(), NewObject<UStubTreeRegrowthSpotQuery>(this));
    }
    if(services->getSeam(UBPI_TreeRegrowthLineSink::StaticClass()) == nullptr){
        services->registerSeam(UBPI_TreeRegrowthLineSink::StaticClass(), NewObject<UStubTreeRegrowthLineSink>(this));
    }
}

UObject* UHarvestServices::getRegrowthSpotQuery() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_TreeRegrowthSpotQuery::StaticClass()) : nullptr;
}

UObject* UHarvestServices::getRegrowthLineSink() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_TreeRegrowthLineSink::StaticClass()) : nullptr;
}
```

### HV2.5 — Content (editor)

Folders `/Game/Awaken/Harvest/Profiles` and `/Game/Awaken/Harvest/Trees`. Items first (R01 data; duplicate an existing item asset and change its fields, as the R02 status did for `Hatchling`):

| New item | Duplicate of | Fields to set |
| --- | --- | --- |
| `DA_Item_Hide` | `DA_Item_Stick` | `itemId = Hide`, Material, stackable, a free bag slot on the Materials page |
| `DA_Item_Cloth` | `DA_Item_Stick` | `itemId = Cloth`, Material, stackable, a free Materials slot |
| `DA_Item_Knife` | `DA_Item_Spear` | `itemId = Knife`, Weapon / Melee, instanced, small `attack`, `itemTags += Item.Tool.Harvest`, a free Weapons slot |

Existing items to tag (the tags are from HV1.6): `DA_Item_StarterAxe` → `itemTags += Item.Tool.Harvest, Item.Tool.Fell`.

Profiles (all numbers PROPOSED; B08 3.1 gives the Deer and the Bandit as its examples):

| Asset | `archetypeTag` | `yieldEntries` | Other |
| --- | --- | --- | --- |
| `DA_HarvestProfile_Deer` | `Harvest.Archetype.Animal.Deer` | `RawMeat` 2, `Hide` 1 | `despawnSeconds = 600`, `carrySlotCost = 2` |
| `DA_HarvestProfile_Bandit` | `Harvest.Archetype.Human.Bandit` | `Cloth` 1 | `includesCarriedWeapon = true`, `despawnSeconds = 600` |
| `DA_HarvestProfile_Monster` | `Harvest.Archetype.Monster` | `RawMeat` 1, `Hide` 2 | `despawnSeconds = 1800` (3.4: a rare monster persists longer) |

> The spec says "Meat"; the project's existing item is `RawMeat` (it spoils into `SpoiledMeat`, R01). Use it.

Tree type `DA_TreeType_Pine`: `treeTypeId = Pine`, `standingMesh` = any tall mesh (an engine cylinder scaled to 40×40×600 is enough for grey-box), `stumpMesh` = the same cylinder short (40×40×40), `growthStageMeshes` = two cylinders of 200 and 400 high, `chopHealth = 100`, `pieceItemId = Log`, `pieceCount = 4`, `regrowMinDays = 10`, `regrowMaxDays = 12`.

### Verify (Section 2)
Clean build. Starting PIE logs `Harvest framework started (3 profiles, 1 tree types)`. Each profile and the tree type pass *Asset Actions → Validate*. A profile with an empty yield list and no carried weapon fails validation.

### Handoff
The catalog and the tool rules exist. Nothing spawns a corpse yet.

---

# SECTION 3 — The Pure Rules (no world, unit-tested)

**Goal:** the arithmetic of the spec written once, testable with no world: yield rounding, the tree id, the regrowth stages.
**Spec:** B08 3.2 (A93 UD12, A98: per entry, halves up, minimum 1), 3.5 (A106 S3-F20: rolled once), Amendment A102 ST-12 (type + grid); HD10, HD16, HD20.
**Depends on:** Section 1.

### Files

```
Public/HarvestCorpseFramework/HarvestMath.h        (new)
Private/HarvestCorpseFramework/HarvestMath.cpp     (new)
Private/HarvestCorpseFramework/Tests/HarvestMathTests.cpp   (new)
```

### HV3.1 — `HarvestMath.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"

// The pure rules of B08. No UObject, no world: every function is unit-tested (HV3.3).
struct THEAWAKEN_API FHarvestMath{
    // 3.2 (A93 UD12, A98): quantity x multiplier, halves round up, never less than 1 when the harvest succeeds.
    static int32 scaleQuantity(int32 quantity, float multiplier);

    // 3.1, 3.2, HD9: the stacks a harvest grants, in table order. carriedWeaponItemId is added once, quantity 1, unmultiplied.
    static void buildYield(const TArray<FS_HarvestYieldEntry>& entries, float multiplier, bool includesCarriedWeapon, FName carriedWeaponItemId, TArray<FS_ItemStack>& outStacks);

    // A102 ST-12 (Doc02 19.3 kind 3): an id from the tree type and the position rounded to a fixed grid. Deterministic on every
    // machine and in every run; independent of the streaming cell size.
    static FGuid makeTreeId(FName treeTypeId, const FVector& location, float gridCm);

    // HD20: the stage reached after countedDays of a regrowDays regrowth with stageCount stages. 0 = stump; stageCount = standing.
    // Stage k is reached once countedDays >= ceil(k * regrowDays / stageCount).
    static int32 stageForCountedDays(int64 countedDays, int32 regrowDays, int32 stageCount);

    // HD20, HD21 (3.5, A93 EX6): whole in-game days elapsed from the saved cut time to evaluationGameTime, minus the postponed days.
    static int64 countedDays(const FS_TreeRecord& record, int64 evaluationGameTime);

    // R12's fixed day length in game seconds (UTimeMathLibrary::secondsPerDay). Repeated here so this file needs no world.
    static constexpr int64 gameSecondsPerDay = 86400;

    // A106 S3-F20: rolled once, at the cut. Inclusive on both ends.
    static int32 rollRegrowDays(int32 minDays, int32 maxDays, FRandomStream& stream);
};
```

### HV3.2 — `HarvestMath.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestMath.h"
#include "Misc/Crc.h"

int32 FHarvestMath::scaleQuantity(int32 quantity, float multiplier){
    if(quantity <= 0){
        return 0;
    }
    // floor(x + 0.5) rounds halves up (A98). The epsilon keeps 2 x 0.25 = 0.5 from landing at 0.49999 in float.
    const double scaled = static_cast<double>(quantity) * static_cast<double>(FMath::Max(multiplier, 0.0f));
    const int32 rounded = FMath::FloorToInt32(scaled + 0.5 + 1.0e-6);
    return FMath::Max(1, rounded);
}

void FHarvestMath::buildYield(const TArray<FS_HarvestYieldEntry>& entries, float multiplier, bool includesCarriedWeapon, FName carriedWeaponItemId, TArray<FS_ItemStack>& outStacks){
    outStacks.Reset();
    for(const FS_HarvestYieldEntry& entry : entries){
        if(entry.itemId.IsNone()){
            continue;
        }
        FS_ItemStack stack;
        stack.itemId = entry.itemId;
        stack.quantity = scaleQuantity(entry.quantity, multiplier);
        outStacks.Add(stack);
    }
    if(includesCarriedWeapon && !carriedWeaponItemId.IsNone()){
        FS_ItemStack weapon;
        weapon.itemId = carriedWeaponItemId;
        weapon.quantity = 1;
        outStacks.Add(weapon);
    }
}

FGuid FHarvestMath::makeTreeId(FName treeTypeId, const FVector& location, float gridCm){
    const double grid = FMath::Max(static_cast<double>(gridCm), 1.0);
    const int32 cellX = FMath::RoundToInt32(location.X / grid);
    const int32 cellY = FMath::RoundToInt32(location.Y / grid);
    const int32 cellZ = FMath::RoundToInt32(location.Z / grid);
    // StrCrc32 of the lower-case string is stable across runs and machines (an FName's hash is not).
    const uint32 typeHash = FCrc::StrCrc32(*treeTypeId.ToString().ToLower());
    return FGuid(typeHash, static_cast<uint32>(cellX), static_cast<uint32>(cellY), static_cast<uint32>(cellZ));
}

int32 FHarvestMath::stageForCountedDays(int64 countedDays, int32 regrowDays, int32 stageCount){
    if(stageCount <= 0){
        return 0;
    }
    if(regrowDays <= 0){
        return stageCount;
    }
    if(countedDays <= 0){
        return 0;
    }
    // floor(days * N / R) >= k  <=>  days >= ceil(k * R / N).
    const int64 stage = (countedDays * static_cast<int64>(stageCount)) / static_cast<int64>(regrowDays);
    return static_cast<int32>(FMath::Clamp<int64>(stage, 0, stageCount));
}

int64 FHarvestMath::countedDays(const FS_TreeRecord& record, int64 evaluationGameTime){
    const int64 elapsed = evaluationGameTime - record.cutGameTime;
    if(elapsed <= 0){
        return 0;
    }
    return FMath::Max<int64>(0, elapsed / gameSecondsPerDay - record.postponedDays);
}

int32 FHarvestMath::rollRegrowDays(int32 minDays, int32 maxDays, FRandomStream& stream){
    const int32 low = FMath::Max(1, FMath::Min(minDays, maxDays));
    const int32 high = FMath::Max(low, maxDays);
    return stream.RandRange(low, high);
}
```

### HV3.3 — Tier 1 tests (`HarvestMathTests.cpp`)

```cpp
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HarvestCorpseFramework/HarvestMath.h"

namespace HarvestMathTestHelpers{
    FS_HarvestYieldEntry makeYieldEntry(FName itemId, int32 quantity){
        FS_HarvestYieldEntry entry;
        entry.itemId = itemId;
        entry.quantity = quantity;
        return entry;
    }
}

using namespace HarvestMathTestHelpers;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathRoundingTest, "Awaken.Harvest.Math.Rounding", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathRoundingTest::RunTest(const FString& Parameters){
    // A93 UD12, A98: per entry, halves round up, minimum 1.
    TestEqual(TEXT("2 x 1.0"), FHarvestMath::scaleQuantity(2, 1.0f), 2);
    TestEqual(TEXT("2 x 0.5"), FHarvestMath::scaleQuantity(2, 0.5f), 1);
    TestEqual(TEXT("3 x 0.5 = 1.5 rounds up"), FHarvestMath::scaleQuantity(3, 0.5f), 2);
    TestEqual(TEXT("1 x 0.5 = 0.5 rounds up"), FHarvestMath::scaleQuantity(1, 0.5f), 1);
    TestEqual(TEXT("1 x 0.1 never below 1"), FHarvestMath::scaleQuantity(1, 0.1f), 1);
    TestEqual(TEXT("2 x 0.25 = 0.5 rounds up"), FHarvestMath::scaleQuantity(2, 0.25f), 1);
    TestEqual(TEXT("5 x 0.3 = 1.5 rounds up"), FHarvestMath::scaleQuantity(5, 0.3f), 2);
    TestEqual(TEXT("4 x 0.6 = 2.4 rounds down"), FHarvestMath::scaleQuantity(4, 0.6f), 2);
    TestEqual(TEXT("a zero entry stays zero"), FHarvestMath::scaleQuantity(0, 1.0f), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathYieldTest, "Awaken.Harvest.Math.Yield", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathYieldTest::RunTest(const FString& Parameters){
    TArray<FS_HarvestYieldEntry> deer;
    deer.Add(makeYieldEntry(TEXT("RawMeat"), 2));
    deer.Add(makeYieldEntry(TEXT("Hide"), 1));
    TArray<FS_ItemStack> stacks;

    FHarvestMath::buildYield(deer, 1.0f, false, NAME_None, stacks);
    TestEqual(TEXT("tool: two entries"), stacks.Num(), 2);
    TestEqual(TEXT("tool: 2 meat"), stacks.IsValidIndex(0) ? stacks[0].quantity : -1, 2);
    TestEqual(TEXT("tool: 1 hide"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);

    FHarvestMath::buildYield(deer, 0.5f, false, NAME_None, stacks);
    TestEqual(TEXT("bare: 1 meat"), stacks.IsValidIndex(0) ? stacks[0].quantity : -1, 1);
    TestEqual(TEXT("bare: still 1 hide (minimum 1)"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);

    TArray<FS_HarvestYieldEntry> bandit;
    bandit.Add(makeYieldEntry(TEXT("Cloth"), 1));
    FHarvestMath::buildYield(bandit, 0.5f, true, TEXT("Spear"), stacks);
    TestEqual(TEXT("bandit: cloth + weapon"), stacks.Num(), 2);
    TestEqual(TEXT("bandit: the weapon is never multiplied (HD9)"), stacks.IsValidIndex(1) ? stacks[1].quantity : -1, 1);
    FHarvestMath::buildYield(bandit, 1.0f, true, NAME_None, stacks);
    TestEqual(TEXT("bandit without a weapon: cloth only"), stacks.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathTreeIdTest, "Awaken.Harvest.Math.TreeId", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathTreeIdTest::RunTest(const FString& Parameters){
    const FGuid first = FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f);
    TestTrue(TEXT("valid"), first.IsValid());
    TestEqual(TEXT("same input, same id"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestEqual(TEXT("type is case-insensitive"), FHarvestMath::makeTreeId(TEXT("pine"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestEqual(TEXT("10 cm off stays in the cell"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1010.0f, 1990.0f, 55.0f), 50.0f), first);
    TestNotEqual(TEXT("the next cell is another tree"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(1050.0f, 2000.0f, 50.0f), 50.0f), first);
    TestNotEqual(TEXT("another type is another tree"), FHarvestMath::makeTreeId(TEXT("Oak"), FVector(1000.0f, 2000.0f, 50.0f), 50.0f), first);
    TestTrue(TEXT("negative coordinates work"), FHarvestMath::makeTreeId(TEXT("Pine"), FVector(-1000.0f, -2000.0f, -50.0f), 50.0f).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHarvestMathRegrowthTest, "Awaken.Harvest.Math.Regrowth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHarvestMathRegrowthTest::RunTest(const FString& Parameters){
    // regrowDays 12, 3 stages: stage 1 at day 4, stage 2 at day 8, standing at day 12.
    TestEqual(TEXT("day 0: stump"), FHarvestMath::stageForCountedDays(0, 12, 3), 0);
    TestEqual(TEXT("day 3: stump"), FHarvestMath::stageForCountedDays(3, 12, 3), 0);
    TestEqual(TEXT("day 4: stage 1"), FHarvestMath::stageForCountedDays(4, 12, 3), 1);
    TestEqual(TEXT("day 8: stage 2"), FHarvestMath::stageForCountedDays(8, 12, 3), 2);
    TestEqual(TEXT("day 11: stage 2"), FHarvestMath::stageForCountedDays(11, 12, 3), 2);
    TestEqual(TEXT("day 12: standing"), FHarvestMath::stageForCountedDays(12, 12, 3), 3);
    TestEqual(TEXT("day 40: standing, clamped"), FHarvestMath::stageForCountedDays(40, 12, 3), 3);
    // regrowDays 10, 3 stages: ceil(10/3) = 4, ceil(20/3) = 7, 10.
    TestEqual(TEXT("10 days: day 3 stump"), FHarvestMath::stageForCountedDays(3, 10, 3), 0);
    TestEqual(TEXT("10 days: day 4 stage 1"), FHarvestMath::stageForCountedDays(4, 10, 3), 1);
    TestEqual(TEXT("10 days: day 7 stage 2"), FHarvestMath::stageForCountedDays(7, 10, 3), 2);

    const int64 day = FHarvestMath::gameSecondsPerDay;
    FS_TreeRecord record;
    record.cutGameTime = 5 * day;
    record.postponedDays = 2;
    TestEqual(TEXT("counted: 5 days elapsed - 2 postponed"), FHarvestMath::countedDays(record, 10 * day), static_cast<int64>(3));
    TestEqual(TEXT("counted never negative"), FHarvestMath::countedDays(record, 4 * day), static_cast<int64>(0));
    // A93 EX6: counted from the absolute cut time, not from day rollovers. Cut one minute before a rollover: 0 days after it.
    FS_TreeRecord lateCut;
    lateCut.cutGameTime = day - 60;
    TestEqual(TEXT("one minute later: 0 days"), FHarvestMath::countedDays(lateCut, day), static_cast<int64>(0));
    TestEqual(TEXT("a full day later: 1 day"), FHarvestMath::countedDays(lateCut, 2 * day - 60), static_cast<int64>(1));

    FRandomStream stream(1234);
    for(int32 index = 0; index < 50; index++){
        const int32 days = FHarvestMath::rollRegrowDays(10, 12, stream);
        TestTrue(TEXT("rolled in [10, 12]"), days >= 10 && days <= 12);
    }
    TestEqual(TEXT("min above max: both bounds become the smaller value"), FHarvestMath::rollRegrowDays(12, 10, stream), 10);
    return true;
}

#endif
```

### Verify (Section 3)
Clean build. Session Frontend → Automation → `Awaken.Harvest.Math`: 4/4 pass.

### Handoff
The rules exist. Everything after this calls them instead of computing anything twice.

---

# SECTION 4 — The Harvest Source Component (what a dying enemy is)

**Goal:** the data a corpse needs about the enemy that became it, on the enemy, readable by tag only.
**Spec:** B08 1.2 (by tag only, no hard class dependency), 3.1 (the Bandit's weapon), 3.3; HD3, HD4, HD9.
**Depends on:** Section 1.

### HV4.1 — `UHarvestSourceComponent`

`Public/HarvestCorpseFramework/HarvestSourceComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "HarvestSourceComponent.generated.h"

// HD3. Add it to an enemy or animal Blueprint. When the owner dies (Combat.Death), Doc B08 turns it into a corpse with the profile
// its tag resolves to. Doc B12 / R16 fill these values from their NPC profile once they exist; until then a designer sets them.
// Not replicated: only the host reads it, at the moment of death.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UHarvestSourceComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UHarvestSourceComponent();

    static UHarvestSourceComponent* findOn(const AActor* actor);

    // B08 §5: which DA_HarvestProfile the corpse uses.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest", meta = (Categories = "Harvest.Archetype")) FGameplayTag archetypeTag;
    // HD9: the weapon a Bandit carries. B12/R16 set it when they arm the NPC. None = no weapon.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest") FName carriedWeaponItemId;
    // HD4: Harvest destroys the dead actor the tick after its corpse is spawned. False when another framework removes it itself.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Harvest") bool removeVictimOnCorpse = true;
};
```

`Private/HarvestCorpseFramework/HarvestSourceComponent.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "GameFramework/Actor.h"

UHarvestSourceComponent::UHarvestSourceComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

UHarvestSourceComponent* UHarvestSourceComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UHarvestSourceComponent>() : nullptr;
}
```

### Verify (Section 4)
Clean build. The component shows in *Add Component* on any actor Blueprint under *Awaken*; its tag picker only offers `Harvest.Archetype.*`.

### Handoff
- Tell the B12 and R16 owners: an NPC whose body can be harvested carries `UHarvestSourceComponent`; set `archetypeTag` from the NPC profile and `carriedWeaponItemId` when it is armed. Nothing else is needed for its death to produce a corpse.

---

# SECTION 5 — The Corpse Actor Core (state, ragdoll, replication, despawn)

**Goal:** a corpse that falls as a ragdoll where the enemy died, looks right on every machine, knows its profile, and removes itself after its lifetime unless something holds it.
**Spec:** B08 §2 (no registry; its own lifetime, Doc02 19.7; server-simulated ragdoll, A107 S5-F21), 3.4 (despawn, paused while carried or harvested, A93, A106 S3-F17), §4.1, §9, §10 (never saved), A87 (the ragdoll becomes the corpse where it lies); HD4, HD5, HD14, HD15.
**Depends on:** Sections 2 and 4.

### Files

```
Public/HarvestCorpseFramework/HarvestableCorpseActor.h          (fills the empty file)
Private/HarvestCorpseFramework/HarvestableCorpseActor.cpp       (fills the empty file: the core, this section)
Private/HarvestCorpseFramework/HarvestableCorpseHarvest.cpp     (new, Section 7)
Private/HarvestCorpseFramework/HarvestableCorpseCarry.cpp       (new, Section 8)
```

### Design rules this section enforces

- The host owns everything: state, profile, timer, the harvester. Clients only draw (HD5).
- Exactly five things replicate: the mesh asset, the archetype tag, the state, the "settled" flag and the spawn time, plus the engine's movement and attachment (Doc02 19.1: no carrier needed for an object that exists only while it lies there; it is its own replicated actor, like R01's loose items).
- The profile is never replicated: every machine resolves it from the archetype tag through `UHarvestServices`, whose content is static (HD6).
- Nothing here is saved (§10). There is no `IBPI_SaveParticipant` on the corpse, on purpose.

### HV5.1 — `HarvestableCorpseActor.h` (the whole class; Sections 7 and 8 only add bodies)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "CarryEncumbranceFramework/03Interfaces/BPI_CarryableActor.h"
#include "CarryEncumbranceFramework/01Structs/S_CarryEncumbranceFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "HarvestableCorpseActor.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UInteractionLockComponent;
class UDA_HarvestProfile;
class UHeldItemComponent;
class APlayerState;

// B08 §4.1. The body of a dead enemy or animal. Human, animal and monster corpses all use this class; only the profile differs (3.3).
// Spawned by UHarvestSubsystem when Combat.Death names a victim with a UHarvestSourceComponent (HD2, HD3).
UCLASS(Blueprintable)
class THEAWAKEN_API AHarvestableCorpseActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate, public IBPI_CarryableActor{
    GENERATED_BODY()

public:
    AHarvestableCorpseActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- Set-up (host, between SpawnActorDeferred and FinishSpawning; HV6.2) ----
    void initializeCorpse(const UDA_HarvestProfile* chosenProfile, const FGameplayTag& resolvedArchetypeTag, USkeletalMesh* victimMeshAsset,
                          FName victimWeaponItemId, const FVector& victimVelocity);

    // ---- Queries (any machine) ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") E_CorpseState getCorpseState() const{
        return corpseState;
    }
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") FGameplayTag getArchetypeTag() const{
        return archetypeTag;
    }
    UFUNCTION(BlueprintPure, Category = "Awaken|Harvest") bool isSettled() const{
        return hasSettled;
    }
    // The profile, resolved from the tag on every machine (HD6). Null only for broken content.
    const UDA_HarvestProfile* getProfile() const;
    // Host: the seconds left of the lifetime (paused or running). -1 on a client.
    float getDespawnRemainingSeconds() const;
    bool isDespawnPaused() const{
        return despawnPaused;
    }
    // Host: the player whose harvest hold runs now, or null.
    AActor* getHarvester() const{
        return harvester.Get();
    }
    FName getCarriedWeaponItemId() const{
        return carriedWeaponItemId;
    }

    // ---- B08 §4.1 commands (host) ----
    // BeginHarvestInteraction: B18 starts the hold; its Interaction.HoldStarted reaches us through UHarvestSubsystem (HD1, HD8).
    void beginHarvestInteraction(AActor* instigator);
    // B18's Interaction.HoldCancelled, forwarded the same way: no yield, the lifetime runs again (A106 S3-F18).
    void endHarvestInteraction(AActor* instigator);
    // CompleteHarvest: grants every yield through grantOrDrop and destroys the corpse (3.2). Returns what it gave.
    FS_HarvestCompletedMessage completeHarvest(AActor* instigator);
    // BeginCarryCorpse: delegates into B07's beginCarryActor (3.2). The instigator is the carrying Character.
    FS_CarryBeginResult beginCarryCorpse(AActor* instigator);

    // ---- IBPI_Interactable (Doc B18 3.2; all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableHoldToActivate (Doc B11 3.4) ----
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

    // ---- IBPI_CarryableActor (Doc B07 C10) ----
    virtual int32 getCarrySlotCost_Implementation() override;
    virtual FName getCarryLabel_Implementation() override;
    virtual void onCarryBegan_Implementation(AActor* carrier) override;
    virtual void onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason) override;

    // ---- Tests only (HV13.4): the automation world has no held item to read. ----
    void setToolKindOverrideForTest(E_HarvestToolKind toolKind){
        hasToolKindOverride = true;
        toolKindOverride = toolKind;
    }

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<USkeletalMeshComponent> body;
    // HD11: B18's lock makes the harvest Exclusive (first request wins).
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UInteractionLockComponent> interactionLock;

    // ---- Replicated (HV5 design rules) ----
    UPROPERTY(ReplicatedUsing = OnRep_meshAsset) TObjectPtr<USkeletalMesh> meshAsset;
    UPROPERTY(Replicated) FGameplayTag archetypeTag;
    UPROPERTY(ReplicatedUsing = OnRep_corpseState) E_CorpseState corpseState = E_CorpseState::Lying;
    UPROPERTY(ReplicatedUsing = OnRep_hasSettled) bool hasSettled = false;
    // Server world seconds at the spawn (HD12: Harvest.CorpseSpawned only for a fresh corpse).
    UPROPERTY(Replicated) double spawnServerSeconds = 0.0;

    UFUNCTION() void OnRep_meshAsset();
    UFUNCTION() void OnRep_corpseState();
    UFUNCTION() void OnRep_hasSettled();

private:
    // ---- HarvestableCorpseActor.cpp (Section 5) ----
    void applyMeshAsset();
    // Physics and collision for the current state, on every machine (HD5).
    void applyPhysicsForState();
    void setCorpseState(E_CorpseState newState);
    void startSettleChecks();
    void checkSettled();
    void startDespawnTimer(float seconds);
    void pauseDespawn();
    void resumeDespawn();
    void onDespawnDue();
    void raiseSpawnedLocally() const;
    static APlayerState* getPlayerStateOf(const AActor* actor);

    // ---- HarvestableCorpseHarvest.cpp (Section 7) ----
    E_HarvestToolKind readToolKind(const AActor* instigator, FS_HeldItem& outHeldState) const;
    bool isHeldItemUnchanged(const AActor* instigator) const;
    void clearHarvestHold();
    UFUNCTION() void onHarvesterHeldItemChanged();
    void announceCompleted(AActor* instigator, const FS_HarvestCompletedMessage& message) const;

    // ---- Host state (never replicated, never saved) ----
    UPROPERTY(Transient) TObjectPtr<const UDA_HarvestProfile> profile;
    FName carriedWeaponItemId;
    FVector inheritedVelocity = FVector::ZeroVector;
    FTimerHandle despawnTimer;
    FTimerHandle settleTimer;
    float despawnRemainingSeconds = 0.0f;
    bool despawnPaused = false;
    TWeakObjectPtr<AActor> harvester;
    TWeakObjectPtr<UHeldItemComponent> watchedHeldItem;
    FS_HeldItem toolSnapshot;
    E_HarvestToolKind snapshotToolKind = E_HarvestToolKind::BareHanded;
    bool hasToolKindOverride = false;
    E_HarvestToolKind toolKindOverride = E_HarvestToolKind::BareHanded;
};
```

### HV5.2 — `HarvestableCorpseActor.cpp` (the core)

```cpp
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AHarvestableCorpseActor::AHarvestableCorpseActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    // HD5: low rate on purpose; ForceNetUpdate() is called on every state change.
    SetNetUpdateFrequency(UHarvestSettings::get()->corpseNetUpdateFrequency);

    body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
    SetRootComponent(body);
    body->SetCollisionProfileName(TEXT("Ragdoll"));
    // B18 finds the corpse with its focus sweep: interactables overlap the interaction channel.
    body->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, ECR_Overlap);
    body->SetGenerateOverlapEvents(false);

    interactionLock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
}

void AHarvestableCorpseActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // The mesh and the archetype never change after spawn: initial only.
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, meshAsset, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, archetypeTag, COND_InitialOnly);
    DOREPLIFETIME(AHarvestableCorpseActor, corpseState);
    DOREPLIFETIME(AHarvestableCorpseActor, hasSettled);
    DOREPLIFETIME_CONDITION(AHarvestableCorpseActor, spawnServerSeconds, COND_InitialOnly);
}

void AHarvestableCorpseActor::initializeCorpse(const UDA_HarvestProfile* chosenProfile, const FGameplayTag& resolvedArchetypeTag, USkeletalMesh* victimMeshAsset,
                                               FName victimWeaponItemId, const FVector& victimVelocity){
    profile = chosenProfile;
    archetypeTag = resolvedArchetypeTag;
    meshAsset = victimMeshAsset;
    carriedWeaponItemId = victimWeaponItemId;
    inheritedVelocity = victimVelocity;
    if(const UWorld* world = GetWorld()){
        spawnServerSeconds = world->GetTimeSeconds();
    }
    applyMeshAsset();
}

const UDA_HarvestProfile* AHarvestableCorpseActor::getProfile() const{
    if(profile != nullptr){
        return profile;
    }
    const UHarvestServices* services = UHarvestServices::get(this);
    return services != nullptr ? services->findProfile(archetypeTag) : nullptr;
}

void AHarvestableCorpseActor::BeginPlay(){
    Super::BeginPlay();
    applyMeshAsset();
    applyPhysicsForState();
    if(HasAuthority()){
        if(profile == nullptr){
            profile = getProfile();
        }
        if(!inheritedVelocity.IsNearlyZero()){
            body->SetAllPhysicsLinearVelocity(inheritedVelocity);
        }
        startDespawnTimer(profile != nullptr ? profile->despawnSeconds : 60.0f);
        startSettleChecks();
        HARVEST_LOG(Log, this, "corpse spawned: %s (%s) at %s", *GetName(), *archetypeTag.ToString(), *GetActorLocation().ToString());
    }
    // HD12: Harvest.CorpseSpawned is raised once on every machine, the host included, from the replicated archetype.
    raiseSpawnedLocally();
}

void AHarvestableCorpseActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // First: clearHarvestHold may resume the lifetime, and the timers are cleared after it, so nothing is re-armed on a dying actor.
    clearHarvestHold();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(despawnTimer);
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    Super::EndPlay(EndPlayReason);
}

// ---------- Mesh and physics (HD5) ----------

void AHarvestableCorpseActor::applyMeshAsset(){
    if(meshAsset != nullptr && body->GetSkeletalMeshAsset() != meshAsset){
        body->SetSkeletalMeshAsset(meshAsset);
        // A corpse plays no animation: the physics asset of the mesh drives every bone.
        body->SetAnimInstanceClass(nullptr);
    }
}

void AHarvestableCorpseActor::applyPhysicsForState(){
    if(body->GetSkeletalMeshAsset() == nullptr){
        return;
    }
    if(corpseState == E_CorpseState::Carried){
        // B07 attaches the body to the carrier's hands: no physics, no collision with the carrier (B07 C8.2).
        body->SetSimulatePhysics(false);
        body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        return;
    }
    body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    // Every machine simulates while the body moves (clients for looks only, HD5). A settled body sleeps.
    body->SetSimulatePhysics(true);
    if(hasSettled){
        body->PutAllRigidBodiesToSleep();
    }
}

void AHarvestableCorpseActor::setCorpseState(E_CorpseState newState){
    if(corpseState == newState){
        return;
    }
    corpseState = newState;
    applyPhysicsForState();
    ForceNetUpdate();
}

void AHarvestableCorpseActor::OnRep_meshAsset(){
    applyMeshAsset();
    applyPhysicsForState();
}

void AHarvestableCorpseActor::OnRep_corpseState(){
    applyPhysicsForState();
}

void AHarvestableCorpseActor::OnRep_hasSettled(){
    if(!hasSettled || corpseState == E_CorpseState::Carried){
        return;
    }
    // HD5: the engine's physics replication has already moved the root body to the host's. Do NOT teleport the actor to
    // GetReplicatedMovement(): for a simulating skeletal root that is the pelvis body's transform, not the actor's origin.
    body->PutAllRigidBodiesToSleep();
}

void AHarvestableCorpseActor::startSettleChecks(){
    UWorld* world = GetWorld();
    if(world == nullptr || !HasAuthority()){
        return;
    }
    hasSettled = false;
    world->GetTimerManager().SetTimer(settleTimer, this, &AHarvestableCorpseActor::checkSettled, UHarvestSettings::get()->settleCheckSeconds, true);
}

void AHarvestableCorpseActor::checkSettled(){
    if(corpseState == E_CorpseState::Carried || body->IsAnyRigidBodyAwake()){
        return;
    }
    hasSettled = true;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    ForceNetUpdate();
    HARVEST_LOG(Verbose, this, "corpse %s settled at %s", *GetName(), *GetActorLocation().ToString());
}

// ---------- The lifetime (3.4, HD14) ----------

void AHarvestableCorpseActor::startDespawnTimer(float seconds){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    despawnPaused = false;
    despawnRemainingSeconds = FMath::Max(seconds, 0.1f);
    world->GetTimerManager().SetTimer(despawnTimer, this, &AHarvestableCorpseActor::onDespawnDue, despawnRemainingSeconds, false);
}

void AHarvestableCorpseActor::pauseDespawn(){
    UWorld* world = GetWorld();
    if(world == nullptr || despawnPaused){
        return;
    }
    const float remaining = world->GetTimerManager().GetTimerRemaining(despawnTimer);
    despawnRemainingSeconds = remaining > 0.0f ? remaining : despawnRemainingSeconds;
    world->GetTimerManager().ClearTimer(despawnTimer);
    despawnPaused = true;
}

void AHarvestableCorpseActor::resumeDespawn(){
    if(!despawnPaused){
        return;
    }
    startDespawnTimer(despawnRemainingSeconds);
}

float AHarvestableCorpseActor::getDespawnRemainingSeconds() const{
    const UWorld* world = GetWorld();
    if(!HasAuthority() || world == nullptr){
        return -1.0f;
    }
    return despawnPaused ? despawnRemainingSeconds : world->GetTimerManager().GetTimerRemaining(despawnTimer);
}

void AHarvestableCorpseActor::onDespawnDue(){
    // A hold whose player is gone without a HoldCancelled reaching us (a destroyed pawn) is stale: free the corpse.
    if(corpseState == E_CorpseState::Harvesting && !harvester.IsValid()){
        clearHarvestHold();
    }
    // HD14 safety: a lifetime never ends under a running hold or in somebody's hands.
    const bool held = corpseState != E_CorpseState::Lying || GetAttachParentActor() != nullptr || harvester.IsValid();
    if(held){
        startDespawnTimer(UHarvestSettings::get()->despawnRetrySeconds);
        return;
    }
    HARVEST_LOG(Log, this, "corpse %s despawned (lifetime over)", *GetName());
    Destroy();
}

// ---------- Messages and helpers ----------

void AHarvestableCorpseActor::raiseSpawnedLocally() const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    const AGameStateBase* gameState = world->GetGameState();
    const double serverNow = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
    if(serverNow - spawnServerSeconds > UHarvestSettings::get()->spawnedMessageWindowSeconds){
        return;   // an old corpse seen for the first time here (late joiner, relevancy): no spawn effects
    }
    FS_HarvestCorpseSpawnedMessage message;
    message.archetypeTag = archetypeTag;
    message.location = GetActorLocation();
    message.corpse = const_cast<AHarvestableCorpseActor*>(this);
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_CorpseSpawned, message);
}

APlayerState* AHarvestableCorpseActor::getPlayerStateOf(const AActor* actor){
    if(const APawn* pawn = Cast<APawn>(actor)){
        return pawn->GetPlayerState();
    }
    return const_cast<APlayerState*>(Cast<APlayerState>(actor));
}

// ================= TEMPORARY bodies: Section 7 and Section 8 delete these and write the real ones =================

FGameplayTag AHarvestableCorpseActor::getInteractionTag_Implementation() const{
    return T_Interaction_Harvest;
}
E_InteractionKind AHarvestableCorpseActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;
}
bool AHarvestableCorpseActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return false;
}
FS_InteractionPrompt AHarvestableCorpseActor::getPrompt_Implementation(AActor* instigator) const{
    return FS_InteractionPrompt();
}
void AHarvestableCorpseActor::interact_Implementation(AActor* instigator){
}
E_InteractionLockPolicy AHarvestableCorpseActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;
}
bool AHarvestableCorpseActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}
int32 AHarvestableCorpseActor::getInteractionPriority_Implementation() const{
    return 0;
}
bool AHarvestableCorpseActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}
float AHarvestableCorpseActor::getHoldDuration_Implementation(AActor* instigator) const{
    return 1.0f;
}
bool AHarvestableCorpseActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return false;
}
void AHarvestableCorpseActor::onActivationComplete_Implementation(AActor* instigator){
}
void AHarvestableCorpseActor::beginHarvestInteraction(AActor* instigator){
}
void AHarvestableCorpseActor::endHarvestInteraction(AActor* instigator){
}
FS_HarvestCompletedMessage AHarvestableCorpseActor::completeHarvest(AActor* instigator){
    return FS_HarvestCompletedMessage();
}
void AHarvestableCorpseActor::clearHarvestHold(){
}
void AHarvestableCorpseActor::onHarvesterHeldItemChanged(){
}
int32 AHarvestableCorpseActor::getCarrySlotCost_Implementation(){
    return 0;
}
FName AHarvestableCorpseActor::getCarryLabel_Implementation(){
    return TEXT("Corpse");
}
void AHarvestableCorpseActor::onCarryBegan_Implementation(AActor* carrier){
}
void AHarvestableCorpseActor::onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason){
}
FS_CarryBeginResult AHarvestableCorpseActor::beginCarryCorpse(AActor* instigator){
    return FS_CarryBeginResult();
}
```

> Delete the whole TEMPORARY block in one go when Sections 7 and 8 are written. `readToolKind`, `isHeldItemUnchanged` and `announceCompleted` get no TEMPORARY body because nothing calls them before Section 7.

> `SetNetUpdateFrequency` is the UE 5.5+ setter; on an older branch write `NetUpdateFrequency = …`.

### Verify (Section 5)
Clean build. In PIE, place an `AHarvestableCorpseActor` Blueprint child by hand, set its **Body** component's *Skeletal Mesh* to the engine mannequin (`meshAsset` is runtime-only; `applyPhysicsForState` reads the component), press Play: the body falls and comes to rest; after a few seconds the log shows `corpse … settled`; after `despawnSeconds` (60 s for a corpse with no profile) it logs `despawned` and disappears.

### Handoff
The corpse exists and cleans itself up. Nothing spawns it yet; it cannot be harvested or carried yet.

---

# SECTION 6 — The Harvest Subsystem Core (death → corpse, hold forwarding)

**Goal:** when an enemy with a harvest source dies, its corpse appears where it fell; B18's hold messages reach the corpse they are about.
**Spec:** B08 §2 (no registry), §11 (Combat calls into Harvest: the death broadcast), A87 (where it lies), A110 (a dead player is not a corpse); Doc R03 3.10 (`Combat.Death`, server only); Doc B18 §6 (`Interaction.HoldStarted` / `HoldCancelled`); HD1 to HD4, HD8.
**Depends on:** Section 5.

### Files

```
Public/HarvestCorpseFramework/HarvestSubsystem.h        (new)
Private/HarvestCorpseFramework/HarvestSubsystem.cpp     (new: the core, this section)
Private/HarvestCorpseFramework/HarvestSubsystemTrees.cpp (new, Section 10)
```

### HV6.1 — `HarvestSubsystem.h` (the corpse half; Section 10 adds the tree half as header additions)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "HarvestSubsystem.generated.h"

class AActor;
class AHarvestableCorpseActor;
class UDA_HarvestProfile;
class USkeletalMesh;
struct FS_DeathMessage;
struct FS_InteractionHoldMessage;

// HD1. Host only in its work (it exists on every machine, like every world subsystem, but listens and decides on the host).
// It does NOT keep a list of corpses (B08 §2). Section 10 makes it the tree registry and the R13 World participant.
UCLASS()
class THEAWAKEN_API UHarvestSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    static UHarvestSubsystem* get(const UObject* worldContext);
    bool isServer() const;

    // ---- Corpses (host) ----
    // Combat.Death arrives here (HD2). Public so tests and the dev command can call it without a message router.
    AHarvestableCorpseActor* handleDeath(AActor* victim, AActor* instigator);
    // The spawn itself (HD4). handleDeath and the dev command Awaken.Harvest.SpawnCorpse both use it.
    AHarvestableCorpseActor* spawnCorpse(const UDA_HarvestProfile* profile, const FGameplayTag& archetypeTag, USkeletalMesh* meshAsset,
                                         const FTransform& transform, FName carriedWeaponItemId, const FVector& velocity);
    // B18's hold messages (HD8). Public for the same reason.
    void handleHoldStarted(AActor* player, AActor* target);
    void handleHoldCancelled(AActor* player, AActor* target);

private:
    void registerListeners(UWorld& world);
    void unregisterListeners();
    static void destroyVictimNextTick(AActor* victim);

    FGameplayMessageListenerHandle deathListener;
    FGameplayMessageListenerHandle holdStartedListener;
    FGameplayMessageListenerHandle holdCancelledListener;
};
```

### HV6.2 — `HarvestSubsystem.cpp` (the core)

```cpp
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/01Structs/S_InteractionCoreFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool UHarvestSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UHarvestSubsystem* UHarvestSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UHarvestSubsystem>() : nullptr;
}

bool UHarvestSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

void UHarvestSubsystem::OnWorldBeginPlay(UWorld& InWorld){
    Super::OnWorldBeginPlay(InWorld);
    if(isServer()){
        registerListeners(InWorld);
    }
}

void UHarvestSubsystem::Deinitialize(){
    unregisterListeners();
    Super::Deinitialize();
}

void UHarvestSubsystem::registerListeners(UWorld& world){
    // Rule 8 of "How to use": the bare automation world has no router; tests call the handle* functions directly.
    if(!UGameplayMessageSubsystem::HasInstance(&world)){
        HARVEST_LOG(Verbose, this, "no message router in %s: Harvest listens to nothing (tests drive it directly)", *world.GetName());
        return;
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(&world);
    deathListener = messages.RegisterListener<FS_DeathMessage>(T_Combat_Death, [this](FGameplayTag, const FS_DeathMessage& message){
        handleDeath(message.victim, message.instigator);
    });
    holdStartedListener = messages.RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldStarted, [this](FGameplayTag, const FS_InteractionHoldMessage& message){
        handleHoldStarted(message.player, message.target);
    });
    holdCancelledListener = messages.RegisterListener<FS_InteractionHoldMessage>(T_Interaction_HoldCancelled, [this](FGameplayTag, const FS_InteractionHoldMessage& message){
        handleHoldCancelled(message.player, message.target);
    });
}

void UHarvestSubsystem::unregisterListeners(){
    deathListener.Unregister();
    holdStartedListener.Unregister();
    holdCancelledListener.Unregister();
}

// ---------- Death -> corpse (HD2 to HD4) ----------

AHarvestableCorpseActor* UHarvestSubsystem::handleDeath(AActor* victim, AActor* instigator){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer() || !IsValid(victim)){
        return nullptr;
    }
    // A110 (XQ-S2-15): a dead player's ragdoll is visual only and belongs to Doc B02. The bag is the only loot.
    if(UCombatLibrary::isPlayerActor(victim)){
        return nullptr;
    }
    const UHarvestSourceComponent* source = UHarvestSourceComponent::findOn(victim);
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_HarvestProfile* profile = (source != nullptr && services != nullptr) ? services->findProfile(source->archetypeTag) : nullptr;
    if(profile == nullptr){
        HARVEST_LOG(Verbose, this, "%s died with no harvest profile (%s): no corpse", *victim->GetName(), source != nullptr ? *source->archetypeTag.ToString() : TEXT("no UHarvestSourceComponent"));
        return nullptr;
    }

    // HD4: the corpse takes the victim's body where it fell.
    const USkeletalMeshComponent* victimMesh = victim->FindComponentByClass<USkeletalMeshComponent>();
    const FTransform transform = victimMesh != nullptr ? victimMesh->GetComponentTransform() : victim->GetActorTransform();
    USkeletalMesh* meshAsset = victimMesh != nullptr ? victimMesh->GetSkeletalMeshAsset() : nullptr;
    const FVector velocity = victim->GetVelocity();

    AHarvestableCorpseActor* corpse = spawnCorpse(profile, source->archetypeTag, meshAsset, transform, source->carriedWeaponItemId, velocity);
    if(corpse == nullptr){
        return nullptr;
    }
    HARVEST_LOG(Log, this, "%s died (killed by %s): corpse %s with profile %s", *victim->GetName(), *GetNameSafe(instigator), *corpse->GetName(), *profile->GetName());

    if(source->removeVictimOnCorpse){
        // Hide it now, so the body is not seen twice, and destroy it after every other Combat.Death listener has run.
        victim->SetActorHiddenInGame(true);
        victim->SetActorEnableCollision(false);
        destroyVictimNextTick(victim);
    }
    return corpse;
}

AHarvestableCorpseActor* UHarvestSubsystem::spawnCorpse(const UDA_HarvestProfile* profile, const FGameplayTag& archetypeTag, USkeletalMesh* meshAsset,
                                                        const FTransform& transform, FName carriedWeaponItemId, const FVector& velocity){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer() || profile == nullptr){
        return nullptr;
    }
    UClass* corpseClass = UHarvestSettings::get()->corpseActorClass.LoadSynchronous();
    if(corpseClass == nullptr){
        corpseClass = AHarvestableCorpseActor::StaticClass();
    }
    AHarvestableCorpseActor* corpse = world->SpawnActorDeferred<AHarvestableCorpseActor>(corpseClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(corpse == nullptr){
        HARVEST_LOG(Error, this, "could not spawn a corpse (%s)", *archetypeTag.ToString());
        return nullptr;
    }
    corpse->initializeCorpse(profile, archetypeTag, meshAsset, carriedWeaponItemId, velocity);
    UGameplayStatics::FinishSpawningActor(corpse, transform);
    return corpse;
}

void UHarvestSubsystem::destroyVictimNextTick(AActor* victim){
    UWorld* world = victim->GetWorld();
    if(world == nullptr){
        return;
    }
    TWeakObjectPtr<AActor> weakVictim = victim;
    world->GetTimerManager().SetTimerForNextTick([weakVictim](){
        if(AActor* actor = weakVictim.Get()){
            actor->Destroy();
        }
    });
}

// ---------- Hold forwarding (HD8) ----------

void UHarvestSubsystem::handleHoldStarted(AActor* player, AActor* target){
    if(!isServer()){
        return;
    }
    if(AHarvestableCorpseActor* corpse = Cast<AHarvestableCorpseActor>(target)){
        corpse->beginHarvestInteraction(player);
    }
}

void UHarvestSubsystem::handleHoldCancelled(AActor* player, AActor* target){
    if(!isServer()){
        return;
    }
    if(AHarvestableCorpseActor* corpse = Cast<AHarvestableCorpseActor>(target)){
        corpse->endHarvestInteraction(player);
    }
}
```

> **Why the hold reaches the host exactly once.** B18 raises `Interaction.HoldStarted` on the host for a remote player (`raiseHoldMessageOnServer`) and, for the host's own pawn or offline, through `clientHoldStarted`, which runs on the host itself. The listener is registered on the host only, so either path delivers one message there. A client's own copy of the message is never heard by Harvest.

### Verify (Section 6)
Clean build. In PIE (offline): place any `ACharacter` Blueprint with an `UCombatComponent` (R03) and a `UHarvestSourceComponent` with `archetypeTag = Harvest.Archetype.Animal.Deer`; kill it with R03's dev command (or `Awaken.Harvest.SpawnCorpse` in HV13.1). The log shows `… died … corpse … with profile DA_HarvestProfile_Deer`; the character disappears and its body falls where it stood. With no source component, or with a tag no profile matches, nothing spawns and one Verbose line explains why. A dead player produces no corpse.

### Handoff
- Tell the R03 owner (Mohamed): nothing to change for the death; Harvest listens to `Combat.Death`.
- Tell the B02 owner: a dead player is ignored here (A110); the player's visual ragdoll stays yours.

---

# SECTION 7 — Harvesting in Place (the hold, the tool, the yield)

**Goal:** holding the interact key on a corpse gives its profile's yield, faster and fuller with a harvest tool, and removes the corpse.
**Spec:** B08 3.2 (resolved tool rule; rounding A93/A98; first request wins A106 S3-F18; tool read at the start, switching cancels, success at completion A106 S3-F19), 3.4 (the hold is cancelled if the harvester is Downed, dies, disconnects or moves away; the lifetime resumes), §4.1, §8, §9 (server-authoritative), Amendment A89 (GrantOrDrop; the two cosmetic events), A103 S4-F01 (heavy yields); Doc B11 3.4, B18 3.6; HD7 to HD12, HD26, HD28.
**Depends on:** Section 6.

### What B18 already does for us (do not build it again)

| Spec rule | Where it is enforced |
| --- | --- |
| Downed or dead → hold cancelled, no yield | B18 `onIncapacitatedChanged` / `shouldCancelForState` (cancel reason `Downed`) |
| Disconnects → cancelled | B18 `onPlayerLeft` / `EndPlay` (`Disconnected`) |
| Moves away / loses the line → cancelled | B18's lock watch (`OutOfRange`, `NoLineOfSight`) |
| A hit during the hold → cancelled | B18 `onDamaged` (`Damaged`) |
| A second harvester → refused | B18's Exclusive lock check at the press, plus `canInteract` here (HD11) |
| Harvesting while carrying → refused | B18 `handsAllow` with `allowedWhileCarrying` (HD26) |
| Success at completion only | B18 calls `onActivationComplete` only after the duration and a second `canActivate` |

Every cancel above makes B18 raise `Interaction.HoldCancelled`, which reaches `endHarvestInteraction` (HV6.2): the corpse is free again and its lifetime runs.

### HV7.1 — `HarvestableCorpseHarvest.cpp` (delete the TEMPORARY bodies of the interaction functions, `beginHarvestInteraction`, `endHarvestInteraction`, `completeHarvest`, `clearHarvestHold` and `onHarvesterHeldItemChanged` from `HarvestableCorpseActor.cpp`)

```cpp
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

// ---------- IBPI_Interactable ----------

FGameplayTag AHarvestableCorpseActor::getInteractionTag_Implementation() const{
    return T_Interaction_Harvest;
}

E_InteractionKind AHarvestableCorpseActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // B18 3.2: Harvest is a Hold
}

bool AHarvestableCorpseActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only and cheap: the client calls it for the prompt, the host again for the press (B18 3.2).
    if(corpseState == E_CorpseState::Carried){
        failReason = T_Harvest_FailReason_Carried;   // A93: it cannot be harvested while it is carried
        return false;
    }
    // Host only: harvester does not replicate, so on the harvesting client this branch would hide the player's own prompt and ring.
    // B18's Exclusive lock refuses a second player on the host before this is asked. A stale harvester (gone) is not "in use".
    if(HasAuthority() && corpseState == E_CorpseState::Harvesting && harvester.IsValid() && harvester.Get() != instigator){
        failReason = T_Interaction_FailReason_InUse;   // HD11, A106 S3-F18: first request wins
        return false;
    }
    if(getProfile() == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

FS_InteractionPrompt AHarvestableCorpseActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Harvest.Prompt.Harvest");   // String Table key (Doc R10 3.3), PLACEHOLDER
    const UDA_HarvestProfile* found = getProfile();
    prompt.objectName = found != nullptr ? found->displayNameKey : NAME_None;
    prompt.isHold = true;
    FGameplayTag reason;
    if(!canInteract_Implementation(instigator, reason)){
        prompt.blockedReason = reason;
    }
    return prompt;
}

void AHarvestableCorpseActor::interact_Implementation(AActor* instigator){
    // Not used: a Hold object completes through onActivationComplete (B18 interface rules).
}

E_InteractionLockPolicy AHarvestableCorpseActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;   // HD11
}

bool AHarvestableCorpseActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    const UDA_HarvestProfile* found = getProfile();
    noise.loudness = found != nullptr ? found->harvestNoiseLoudness : 0.0f;
    return noise.loudness > 0.0f;
}

int32 AHarvestableCorpseActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AHarvestableCorpseActor::isInteractableBy_Implementation(AActor* instigator) const{
    // A carried corpse is in somebody's hands: nobody focuses it (it would always be refused).
    return corpseState != E_CorpseState::Carried;
}

// ---------- IBPI_InteractableHoldToActivate ----------

float AHarvestableCorpseActor::getHoldDuration_Implementation(AActor* instigator) const{
    // B11 3.4: "the instigator is the player holding the key: a harvest reads the equipped tool from it. Read once, when the hold starts."
    const UDA_HarvestProfile* found = getProfile();
    if(found == nullptr){
        return 1.0f;
    }
    FS_HeldItem ignored;
    return found->getDuration(readToolKind(instigator, ignored));
}

bool AHarvestableCorpseActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Runs when the hold starts and again at completion (B18 3.6).
    if(!canInteract_Implementation(instigator, failReason)){
        return false;
    }
    // At completion: the item in the hand must be the one read at the start (A106 S3-F19). The live cancel is onHarvesterHeldItemChanged.
    if(harvester.Get() == instigator && !isHeldItemUnchanged(instigator)){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

void AHarvestableCorpseActor::onActivationComplete_Implementation(AActor* instigator){
    completeHarvest(instigator);
}

// ---------- The tool (HD8) ----------

E_HarvestToolKind AHarvestableCorpseActor::readToolKind(const AActor* instigator, FS_HeldItem& outHeldState) const{
    outHeldState = FS_HeldItem();
    if(hasToolKindOverride){
        return toolKindOverride;
    }
    const UHeldItemComponent* held = UHeldItemComponent::findFor(getPlayerStateOf(instigator));
    if(held == nullptr){
        return E_HarvestToolKind::BareHanded;
    }
    outHeldState = held->getHeldState();
    // getShownDefinition, not getHeldDefinition: the latter answers the WIELDED weapon (a weapon held by a player with a bag) and the
    // Unarmed entry otherwise, so a non-weapon tool or a Bagless player's knife would read as bare hands. B08 3.2 asks only for the
    // tag Item.Tool.Harvest on the item in the hand. An empty hand is null, which is bare-handed.
    return UHarvestServices::resolveToolKind(held->getShownDefinition());
}

bool AHarvestableCorpseActor::isHeldItemUnchanged(const AActor* instigator) const{
    if(hasToolKindOverride){
        return true;
    }
    FS_HeldItem now;
    readToolKind(instigator, now);
    return now.itemId == toolSnapshot.itemId && now.instanceId == toolSnapshot.instanceId;
}

// ---------- BeginHarvestInteraction / the end of a hold (host) ----------

void AHarvestableCorpseActor::beginHarvestInteraction(AActor* instigator){
    if(!HasAuthority() || instigator == nullptr){
        return;
    }
    if(harvester.IsValid() && harvester.Get() != instigator){
        // B18's lock already refused the second player; a stale message must not steal the corpse (A106 S3-F18).
        return;
    }
    harvester = instigator;
    snapshotToolKind = readToolKind(instigator, toolSnapshot);
    setCorpseState(E_CorpseState::Harvesting);
    pauseDespawn();   // 3.4: a slow interaction is not interrupted by its own subject disappearing

    // A106 S3-F19: switching the held item during the hold cancels it.
    if(UHeldItemComponent* held = UHeldItemComponent::findFor(getPlayerStateOf(instigator))){
        watchedHeldItem = held;
        held->onHeldItemChanged.AddUniqueDynamic(this, &AHarvestableCorpseActor::onHarvesterHeldItemChanged);
    }
    HARVEST_LOG(Log, this, "harvest hold started on %s by %s (%s)", *GetName(), *GetNameSafe(instigator), snapshotToolKind == E_HarvestToolKind::Tool ? TEXT("tool") : TEXT("bare hands"));
}

void AHarvestableCorpseActor::endHarvestInteraction(AActor* instigator){
    if(!HasAuthority() || harvester.Get() != instigator){
        return;
    }
    clearHarvestHold();
    HARVEST_LOG(Log, this, "harvest hold on %s ended without a yield", *GetName());
}

void AHarvestableCorpseActor::clearHarvestHold(){
    if(UHeldItemComponent* held = watchedHeldItem.Get()){
        held->onHeldItemChanged.RemoveDynamic(this, &AHarvestableCorpseActor::onHarvesterHeldItemChanged);
    }
    watchedHeldItem.Reset();
    const bool wasHarvesting = harvester.IsValid() || corpseState == E_CorpseState::Harvesting;
    harvester.Reset();
    toolSnapshot = FS_HeldItem();
    if(wasHarvesting && corpseState == E_CorpseState::Harvesting){
        setCorpseState(E_CorpseState::Lying);
        resumeDespawn();   // A106 S3-F18: the despawn timer resumes
    }
}

void AHarvestableCorpseActor::onHarvesterHeldItemChanged(){
    AActor* player = harvester.Get();
    if(player == nullptr || isHeldItemUnchanged(player)){
        return;
    }
    HARVEST_LOG(Log, this, "harvest hold on %s cancelled: %s switched the held item", *GetName(), *player->GetName());
    if(UInteractionComponent* interaction = player->FindComponentByClass<UInteractionComponent>()){
        interaction->cancelHold(E_InteractionHoldCancelReason::Refused);   // raises Interaction.HoldCancelled -> endHarvestInteraction
    }
    clearHarvestHold();   // idempotent: also correct when the player has no interaction component
}

// ---------- CompleteHarvest (host) ----------

FS_HarvestCompletedMessage AHarvestableCorpseActor::completeHarvest(AActor* instigator){
    FS_HarvestCompletedMessage message;
    if(!HasAuthority() || IsActorBeingDestroyed()){
        return message;
    }
    const UDA_HarvestProfile* found = getProfile();
    if(found == nullptr){
        HARVEST_LOG(Error, this, "completeHarvest on %s: no profile for %s", *GetName(), *archetypeTag.ToString());
        return message;
    }
    // The tool read when the hold started (A106 S3-F19). A direct call (dev command, test) with no hold reads it now.
    FS_HeldItem ignored;
    const E_HarvestToolKind toolKind = harvester.Get() == instigator ? snapshotToolKind : readToolKind(instigator, ignored);

    TArray<FS_ItemStack> stacks;
    FHarvestMath::buildYield(found->yieldEntries, found->getYieldMultiplier(toolKind), found->includesCarriedWeapon, carriedWeaponItemId, stacks);

    APlayerState* player = getPlayerStateOf(instigator);
    message.player = player;
    message.archetypeTag = archetypeTag;
    message.toolKind = toolKind;
    for(const FS_ItemStack& stack : stacks){
        if(player != nullptr){
            // A89 / Doc02 19.5: a full bag or a Bagless player drops the surplus; a heavy yield goes to the hands (A103 S4-F01).
            const FS_GrantResult result = UBFL_Inventory::grantOrDrop(player, stack);
            message.quantityStored += result.quantityStored;
            message.quantityDropped += result.quantityDropped;
            message.quantityCarried += result.quantityCarried;
        }else{
            // No player (an NPC "harvest" from a dev tool): every item lands loose at the corpse. Nothing is ever destroyed.
            const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
            const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(stack.itemId) : nullptr;
            const UInventoryServices* services = UInventoryServices::get(this);
            if(definition != nullptr && services != nullptr){
                for(int32 unit = 0; unit < (definition->isInstanced() ? stack.quantity : 1); unit++){
                    services->spawnLooseItem(nullptr, UHarvestServices::makeLooseEntry(this, *definition, definition->isInstanced() ? 1 : stack.quantity), GetActorLocation());
                }
            }
            message.quantityDropped += stack.quantity;
        }
        message.itemsGranted.Add(stack);
    }
    HARVEST_LOG(Log, this, "harvest of %s by %s complete (%s): %d stacks, %d stored, %d dropped, %d carried", *GetName(), *GetNameSafe(instigator),
                toolKind == E_HarvestToolKind::Tool ? TEXT("tool") : TEXT("bare hands"), stacks.Num(), message.quantityStored, message.quantityDropped, message.quantityCarried);

    announceCompleted(instigator, message);

    // A89: the cosmetic event, after the gameplay result has been applied (B21 rule).
    if(UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_Interaction_Harvested;
        event.location = GetActorLocation();
        event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
        event.magnitude = static_cast<float>(message.itemsGranted.Num());
        cosmetics->raiseCosmeticEvent(event);
    }

    clearHarvestHold();
    Destroy();   // 3.2: "grants all yield items … and destroys the corpse actor"
    return message;
}

void AHarvestableCorpseActor::announceCompleted(AActor* instigator, const FS_HarvestCompletedMessage& message) const{
    // B08 §8: "Server, then local to the owning player". The Client RPC raises it on the owning machine; on the host's own player
    // that RPC runs here, so the host raises its server copy only for a remote player (the B18 pattern, raiseHoldMessageOnServer).
    const APawn* pawn = Cast<APawn>(instigator);
    const bool isLocalPlayer = pawn != nullptr && pawn->IsLocallyControlled();
    UWorld* world = GetWorld();
    if(!isLocalPlayer && world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
    if(UHarvestRequestComponent* requests = UHarvestRequestComponent::findOn(instigator)){
        requests->clientHarvestCompleted(message);
    }else if(isLocalPlayer && world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
}
```

> `UCosmeticEventSubsystem`'s header path is `CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h` in today's tree; if the include fails, search for `class THEAWAKEN_API UCosmeticEventSubsystem` and use that file.

> `UHarvestRequestComponent` is written in Section 8. Write **all of HV8.1** (the header **and** the .cpp: UHT-generated code needs the constructor and both `_Implementation` bodies to link) before compiling this file; the two sections are built and verified together.

### Verify (Sections 7 and 8 together, after HV8)

| Test | Expect |
| --- | --- |
| Deer corpse, hold E with the StarterAxe in the hand | the hold lasts `toolDuration` (4 s); 2 `RawMeat` + 1 `Hide` in the bag; the corpse is gone; `Harvest.Completed` once on the owning machine; `Cosmetic.Event.Interaction.Harvested` once |
| Same with empty hands | the hold lasts 8 s; 1 `RawMeat` + 1 `Hide` (A98: 2 × 0.5 = 1, 1 × 0.5 = 0.5 → 1) |
| Start with the Axe, switch to an empty hand halfway | the hold is cancelled at once, no yield, the corpse is `Lying`, its lifetime runs again |
| Release E early, take a hit, walk away | each cancels (B18); no yield; the corpse is free; the lifetime resumes |
| A full bag | the surplus lies on the ground beside the player (`quantityDropped` > 0) |
| A Bagless player | everything lands loose (R01 3.8) |
| Bandit corpse whose source had `carriedWeaponItemId = Spear` | 1 `Cloth` and one fresh `Spear`, also bare-handed (HD9) |
| Two players press on one corpse | the second is refused `Interaction.FailReason.InUse`; only the first gets the yield |
| Hold E while carrying a log | refused `Interaction.FailReason.HandsFull` (B18, HD26) |

### Handoff
- Tell the B17 owner: `Harvest.Completed` (local to the owning player) carries `itemsGranted` for the item-received popup; the prompt uses `Harvest.Prompt.Harvest` and the profile's `displayNameKey`.
- Tell the R07 owner: a harvest hold may request a context montage (Doc R07 3.10) from `Interaction.HoldStarted` with tag `Interaction.Harvest`; Harvest itself plays nothing.

---

# SECTION 8 — Carrying the Whole Corpse

**Goal:** a player can pick the whole body up as a Heavy carry, take it somewhere, and drop it; it is an ordinary corpse where it lies.
**Spec:** B08 3.2 (BeginCarryCorpse delegates into Doc B07; Heavy; dropped = an ordinary corpse; not harvestable while carried, A93), 3.4 (the timer pauses while carried), Amendment round 4 (carry and harvest stay separate: no station processing); Doc B07 C10 / C8.2; HD13, HD25.
**Depends on:** Section 7.

### HV8.1 — `UHarvestRequestComponent` (the Character's requests and the one Client RPC)

`Public/HarvestCorpseFramework/HarvestRequestComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "HarvestRequestComponent.generated.h"

class AHarvestableCorpseActor;

// HD13. On the Character (Doc B19, HV11.3). The owning client owns its pawn, so it may call the server RPC.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UHarvestRequestComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UHarvestRequestComponent();

    static UHarvestRequestComponent* findOn(const AActor* actor);

    // Local: what an input binding (Doc B17 / R04) or a UI button calls. Sends the request to the host.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Harvest") void requestCarryCorpse(AHarvestableCorpseActor* corpse);

    // B08 3.2 BeginCarryCorpse. The host validates (Doc02 19.6: range from its own eye, state, the R01 request gate).
    UFUNCTION(Server, Reliable) void serverRequestCarryCorpse(AHarvestableCorpseActor* corpse);

    // Host: the same checks, callable without an RPC (dev command, tests). Empty tag = accepted.
    FGameplayTag handleCarryCorpseRequest(AHarvestableCorpseActor* corpse);

    // B08 §8: Harvest.Completed "server, then local to the owning player".
    UFUNCTION(Client, Reliable) void clientHarvestCompleted(const FS_HarvestCompletedMessage& message);
};
```

`Private/HarvestCorpseFramework/HarvestRequestComponent.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UHarvestRequestComponent::UHarvestRequestComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

UHarvestRequestComponent* UHarvestRequestComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UHarvestRequestComponent>() : nullptr;
}

void UHarvestRequestComponent::requestCarryCorpse(AHarvestableCorpseActor* corpse){
    serverRequestCarryCorpse(corpse);   // on the host this runs locally
}

void UHarvestRequestComponent::serverRequestCarryCorpse_Implementation(AHarvestableCorpseActor* corpse){
    handleCarryCorpseRequest(corpse);
}

FGameplayTag UHarvestRequestComponent::handleCarryCorpseRequest(AHarvestableCorpseActor* corpse){
    APawn* pawn = Cast<APawn>(GetOwner());
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    UInventoryRequestComponent* gate = UInventoryRequestComponent::findFor(player);
    FGameplayTag reason;
    if(pawn == nullptr || !pawn->HasAuthority()){
        return T_Inventory_FailReason_NotServer;
    }
    if(!IsValid(corpse)){
        reason = T_Inventory_FailReason_InvalidRequest;
    }else if(gate != nullptr){
        // One rate limit for every request of this player (R01). Hands are checked by B07 itself (HD25).
        reason = gate->gate(false, false);
    }
    if(!reason.IsValid()){
        // Doc02 19.6: from the host's own eye, never a client position.
        const UHarvestSettings* settings = UHarvestSettings::get();
        const float distance = FVector::Dist(pawn->GetPawnViewLocation(), corpse->GetActorLocation());
        if(distance > settings->carryRequestRange + settings->rangeSlack){
            reason = T_Inventory_FailReason_OutOfRange;
        }
    }
    if(!reason.IsValid()){
        reason = corpse->beginCarryCorpse(pawn).failReason;
    }
    if(reason.IsValid()){
        HARVEST_LOG(Log, this, "carry corpse refused for %s: %s", *GetNameSafe(pawn), *reason.ToString());
        if(gate != nullptr){
            gate->refuse(reason, TEXT("CarryCorpse"));   // R01 tells the requesting client only
        }
    }
    return reason;
}

void UHarvestRequestComponent::clientHarvestCompleted_Implementation(const FS_HarvestCompletedMessage& message){
    UWorld* world = GetWorld();
    if(world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Completed, message);
    }
}
```

### HV8.2 — `HarvestableCorpseCarry.cpp` (delete the TEMPORARY carry bodies and `beginCarryCorpse` from `HarvestableCorpseActor.cpp`)

```cpp
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------- BeginCarryCorpse (host) ----------

FS_CarryBeginResult AHarvestableCorpseActor::beginCarryCorpse(AActor* instigator){
    FS_CarryBeginResult refused;
    if(!HasAuthority()){
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    if(corpseState == E_CorpseState::Harvesting){
        refused.failReason = T_Harvest_FailReason_BeingHarvested;   // HD25: carry and harvest stay separate
        return refused;
    }
    UCarryComponent* carry = UCarryComponent::findOn(instigator);
    if(carry == nullptr){
        refused.failReason = T_Carry_FailReason_NotCarryable;
        return refused;
    }
    // B07 checks everything else: hands full, a carry already attached elsewhere, the carrier's state (B07 C8.1).
    const FS_CarryBeginResult result = carry->beginCarryActor(this);
    HARVEST_LOG(Log, this, "carry corpse %s by %s: %s", *GetName(), *GetNameSafe(instigator), result.succeeded() ? TEXT("accepted") : *result.failReason.ToString());
    return result;
}

// ---------- IBPI_CarryableActor (B07 C8.2) ----------

int32 AHarvestableCorpseActor::getCarrySlotCost_Implementation(){
    // 0 = "not carryable right now": mid-harvest, or already in somebody's hands.
    if(corpseState != E_CorpseState::Lying){
        return 0;
    }
    const UDA_HarvestProfile* found = getProfile();
    return found != nullptr ? found->carrySlotCost : 0;
}

FName AHarvestableCorpseActor::getCarryLabel_Implementation(){
    const UDA_HarvestProfile* found = getProfile();
    return found != nullptr ? found->carryLabel : FName(TEXT("Corpse"));
}

void AHarvestableCorpseActor::onCarryBegan_Implementation(AActor* carrier){
    // B07 calls this before it attaches the body: physics must already be off.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(settleTimer);
    }
    hasSettled = false;
    setCorpseState(E_CorpseState::Carried);   // physics and collision off on every machine (applyPhysicsForState)
    pauseDespawn();                           // 3.4
    HARVEST_LOG(Log, this, "corpse %s carried by %s", *GetName(), *GetNameSafe(carrier));
}

void AHarvestableCorpseActor::onCarryEnded_Implementation(AActor* carrier, E_EndCarryReason reason){
    // B07 has detached it and moved it where it was put down: an ordinary corpse where it lies (A93).
    setCorpseState(E_CorpseState::Lying);   // physics back on; it settles again
    startSettleChecks();
    resumeDespawn();
    HARVEST_LOG(Log, this, "corpse %s put down by %s (reason %d)", *GetName(), *GetNameSafe(carrier), static_cast<int32>(reason));
}
```

> A corpse can only be **put down**: B07 refuses a throw of a carried actor (`Carry.FailReason.CannotThrow`) and refuses it as a building cost or a rope packet (`Interaction.FailReason.NotAllowedInState`, B07 C10). Round 4: a carried corpse is not processed at a station; B10's insert already refuses a carried actor (B10 guide PR7.1). Nothing to build here.

### Verify (Sections 7 and 8)

Add the request component to the Character first (**HV11.3**, three lines in B19's file). Then run the Section 7 table, then:

| Test | Expect |
| --- | --- |
| `requestCarryCorpse(deer)` within range, hands empty | accepted; the body is attached to the hands, physics off; B07 shows two slots filled with the label `Corpse`; `getDespawnRemainingSeconds()` stops falling |
| Hold E on the carried corpse with a second player | it is not focused (`isInteractableBy` false); a forced call is refused `Harvest.FailReason.Carried` |
| Drop it (B07 drop) | it falls, settles, is `Lying`; the lifetime runs again from where it paused |
| Carry it, become Downed (B07 interrupt) | it lies at the feet, `Lying` |
| `requestCarryCorpse` while somebody harvests it | `Harvest.FailReason.BeingHarvested`; the hold continues |
| `requestCarryCorpse` from 10 m away | `Inventory.FailReason.OutOfRange` |
| `requestCarryCorpse` with a log in the hands | `Interaction.FailReason.HandsFull` (B07) |
| Throw while carrying it | B07 `Carry.FailReason.CannotThrow`; still carried |
| Let the lifetime end while carried | it does not despawn; it re-arms every 5 s until it is put down |

### Handoff
- Tell the B17 / R04 owners: bind a "carry body" input to `UHarvestRequestComponent::requestCarryCorpse(focused corpse)` (HD13); B18's `getFocusedTarget()` gives the corpse.
- Tell the B07 owner: nothing to change; the corpse implements `IBPI_CarryableActor` exactly as C8.2 describes.

---

# SECTION 9 — Trees: the Tree Actor, Felling, the Falling Trunk, the Root

**Goal:** a standing tree falls with physics when it is chopped with a felling tool, breaks into wood pieces where it lands, and leaves a stump whose root a player can remove.
**Spec:** B08 3.5 (cutting leaves a root; removing it stops regrowth; physics-based felling; 4–5 pieces depending on height, data), 3.6 (standing, a stump, or nothing; the fallen trunk and logs are loose objects, never saved), A102 ST-12 (the id), A103 S4-F01 (heavy cut yields are loose or in the hands), Amendment A89 (`Cosmetic.Event.World.Break`); Doc B01 3.10 (cutting the pieces further is B01's cut line); Doc02 19.3, 19.7; HD16 to HD19.
**Depends on:** Sections 3 and 6.

### Files

```
Public/HarvestCorpseFramework/HarvestableTreeActor.h      (new)
Private/HarvestCorpseFramework/HarvestableTreeActor.cpp   (new)
Public/HarvestCorpseFramework/FallingTreeActor.h          (new)
Private/HarvestCorpseFramework/FallingTreeActor.cpp       (new)
```

### Design rules this section enforces

- A tree actor **holds no state of its own** beyond what it shows (Doc B19 3.x: "they hold no state that is not also in a record"). The host's registry (Section 10) is the truth; every machine applies a state to the actor with `applyTreeState`.
- A tree actor **does not replicate**. Clients learn which trees are cut from the cut-tree carrier (HD22). The actor is still net-addressable (it is loaded from the level), so B18 can send a press on a stump.
- The chop damage is the only thing the actor keeps itself, it is host-only and transient (HD17).
- The tree's `UInteractionLockComponent` works on the host only: B18's lock replicates only on a replicating actor, so a client's prompt does not show a stump as "in use". The host still refuses a second root-removal press (B18's lock check), which is all the rule needs.
- The trunk and its pieces are loose bodies: never saved, removed by their own lifetime (Doc02 19.7, R01 `looseLifetimeSeconds`).

### HV9.1 — `HarvestableTreeActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HarvestCorpseFramework/00Enums/E_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "HarvestableTreeActor.generated.h"

class UStaticMeshComponent;
class UInteractionLockComponent;
class UDA_TreeType;

// B08 3.5, 3.6. A designer-placed tree (HD16). Standing: it takes felling hits. A stump: it can lose its root (hold) and regrows.
UCLASS(Blueprintable)
class THEAWAKEN_API AHarvestableTreeActor : public AActor, public IBPI_HarvestHittable, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()

public:
    AHarvestableTreeActor();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ---- Queries (any machine) ----
    const FGuid& getTreeId() const{
        return treeId;
    }
    const UDA_TreeType* getTreeType() const{
        return treeType;
    }
    E_TreeState getTreeState() const{
        return shownState;
    }
    int32 getStage() const{
        return shownStage;
    }
    float getChopDamageTaken() const{
        return chopDamageTaken;
    }
    // HD21: the box a regrowing tree needs, built from the type, the base point and the yaw. Also used while unloaded.
    static FBox makeRegrowthBox(const UDA_TreeType& type, const FVector& location, float yaw);

    // ---- Any machine: show a state (called by the registry on the host, by the carrier's OnRep on clients) ----
    void applyTreeState(E_TreeState state, int32 stage);

    // ---- Host ----
    // HD17, HD18: the tree comes down. chopper may be null (a dev command).
    void fell(AActor* chopper, const FVector& pushDirection);

    // ---- IBPI_HarvestHittable (HD17) ----
    virtual bool receiveHarvestHit_Implementation(const FS_DamageEvent& damageEvent) override;

    // ---- IBPI_Interactable: the root-removal hold (HD19; all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_InteractableHoldToActivate ----
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UStaticMeshComponent> treeMesh;
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UInteractionLockComponent> interactionLock;
    // Set per placed tree in the level (or on a Blueprint child per species).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Awaken|Harvest") TObjectPtr<UDA_TreeType> treeType;
    // Kind 3 id (HD16), computed in OnConstruction from the type and the position. Shown, never typed.
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") FGuid treeId;

private:
    void computeTreeId();
    bool holdsRemovalTool(const AActor* instigator) const;

    E_TreeState shownState = E_TreeState::Standing;
    int32 shownStage = 0;
    float chopDamageTaken = 0.0f;   // host, transient (HD17)
};
```

### HV9.2 — `HarvestableTreeActor.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/FallingTreeActor.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "InteractionCoreFramework/InteractionLockComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

AHarvestableTreeActor::AHarvestableTreeActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;   // HD22: the cut-tree carrier says what every machine shows

    treeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
    SetRootComponent(treeMesh);
    // Movable: SetStaticMesh is refused at runtime on a Static component, and the stump and stage meshes are runtime swaps.
    treeMesh->SetMobility(EComponentMobility::Movable);
    treeMesh->SetCollisionProfileName(TEXT("BlockAll"));   // object type WorldStatic: R03's melee sweep finds it (it queries WorldStatic)
    // A standing trunk BLOCKS B18's channel (it is a solid for the line checks); applyTreeState switches a stump to Overlap.
    treeMesh->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, ECR_Block);

    interactionLock = CreateDefaultSubobject<UInteractionLockComponent>(TEXT("InteractionLock"));
}

void AHarvestableTreeActor::OnConstruction(const FTransform& Transform){
    Super::OnConstruction(Transform);
    computeTreeId();
    // The editor shows the standing tree (a cut tree only exists at runtime).
    if(treeType != nullptr && treeMesh->GetStaticMesh() == nullptr){
        treeMesh->SetStaticMesh(treeType->standingMesh.LoadSynchronous());
    }
}

void AHarvestableTreeActor::computeTreeId(){
    treeId = treeType != nullptr ? FHarvestMath::makeTreeId(treeType->treeTypeId, GetActorLocation(), UHarvestSettings::get()->treeIdGridCm) : FGuid();
}

void AHarvestableTreeActor::BeginPlay(){
    Super::BeginPlay();
    computeTreeId();   // the same input gives the same id on every machine (A102 ST-12)
    if(!treeId.IsValid()){
        HARVEST_LOG(Error, this, "tree %s has no tree type: it can never be cut", *GetName());
        return;
    }
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->registerTreeActor(this);   // applies the current state at once (an area that streams in, 3.6)
    }
}

void AHarvestableTreeActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->unregisterTreeActor(this);   // the record stays (3.6: the area streams out, the records stay)
    }
    Super::EndPlay(EndPlayReason);
}

FBox AHarvestableTreeActor::makeRegrowthBox(const UDA_TreeType& type, const FVector& location, float yaw){
    // The box stands on the base point. It is axis-aligned after the yaw (a small over-estimate is the safe side for both checks).
    const FVector half = type.regrowthBoxHalfExtent;
    const FTransform transform(FRotator(0.0f, yaw, 0.0f), location + FVector(0.0f, 0.0f, half.Z));
    return FBox(-half, half).TransformBy(transform);
}

// ---------- Showing a state (any machine) ----------

void AHarvestableTreeActor::applyTreeState(E_TreeState state, int32 stage){
    shownState = state;
    shownStage = stage;
    UStaticMesh* mesh = nullptr;
    if(treeType != nullptr){
        if(state == E_TreeState::Standing){
            mesh = treeType->standingMesh.LoadSynchronous();
        }else if(state == E_TreeState::Stump){
            mesh = (stage >= 1 && treeType->growthStageMeshes.IsValidIndex(stage - 1)) ? treeType->growthStageMeshes[stage - 1].LoadSynchronous() : treeType->stumpMesh.LoadSynchronous();
        }
    }
    treeMesh->SetStaticMesh(mesh);   // the component is Movable (constructor)
    const bool exists = state != E_TreeState::RootRemoved && mesh != nullptr;
    treeMesh->SetVisibility(exists);
    treeMesh->SetCollisionEnabled(exists ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    // B18: interactables overlap its channel, solids block it. A standing tree is a solid; a stump or a young tree is the hold target.
    treeMesh->SetCollisionResponseToChannel(UHarvestSettings::get()->interactionChannel, state == E_TreeState::Standing ? ECR_Block : ECR_Overlap);
    if(state != E_TreeState::Standing){
        chopDamageTaken = 0.0f;
    }
}

// ---------- Felling (host) ----------

bool AHarvestableTreeActor::receiveHarvestHit_Implementation(const FS_DamageEvent& damageEvent){
    if(!HasAuthority()){
        return false;
    }
    if(shownState != E_TreeState::Standing || treeType == nullptr){
        return true;   // a stump or a young tree only stops the swing
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* weapon = catalog != nullptr ? catalog->getDefinition(damageEvent.weaponItemId) : nullptr;
    if(!UHarvestServices::canFell(weapon)){
        HARVEST_LOG(Verbose, this, "%s hit %s with %s: not a felling tool (HD17)", *GetNameSafe(damageEvent.instigator), *GetName(), *damageEvent.weaponItemId.ToString());
        return true;
    }
    chopDamageTaken += FMath::Max(damageEvent.amountBefore, 1.0f);
    HARVEST_LOG(Verbose, this, "%s chops %s: %.0f / %.0f", *GetNameSafe(damageEvent.instigator), *GetName(), chopDamageTaken, treeType->chopHealth);
    if(chopDamageTaken >= treeType->chopHealth){
        fell(damageEvent.instigator, damageEvent.hitDirection);
    }
    return true;
}

void AHarvestableTreeActor::fell(AActor* chopper, const FVector& pushDirection){
    UWorld* world = GetWorld();
    UHarvestSubsystem* harvest = UHarvestSubsystem::get(this);
    if(!HasAuthority() || world == nullptr || harvest == nullptr || treeType == nullptr || shownState != E_TreeState::Standing){
        return;
    }
    // 1. The record first (3.5: the cut time is saved). The registry shows the stump on every machine (HD22).
    //    No clock yet (the first frames of a world) = no cut: the tree stays standing and keeps its chop damage.
    if(!harvest->recordTreeCut(*this)){
        return;
    }

    // 2. The trunk falls with physics (HD18). It starts on top of the stump, not inside it.
    UStaticMesh* stump = treeType->stumpMesh.LoadSynchronous();
    const float stumpTop = stump != nullptr ? (stump->GetBounds().Origin.Z + stump->GetBounds().BoxExtent.Z) * GetActorScale3D().Z : 0.0f;
    const FTransform start(GetActorRotation(), GetActorLocation() + FVector(0.0f, 0.0f, stumpTop + 2.0f), GetActorScale3D());
    FVector push = FVector(pushDirection.X, pushDirection.Y, 0.0f).GetSafeNormal();
    if(push.IsNearlyZero()){
        push = chopper != nullptr ? (GetActorLocation() - chopper->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
    }
    const APawn* pawn = Cast<APawn>(chopper);
    AFallingTreeActor* trunk = world->SpawnActorDeferred<AFallingTreeActor>(AFallingTreeActor::StaticClass(), start, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(trunk != nullptr){
        trunk->initializeFall(treeType, treeType->standingMesh.LoadSynchronous(), push, pawn != nullptr ? pawn->GetPlayerState() : nullptr);
        UGameplayStatics::FinishSpawningActor(trunk, start);
    }
    HARVEST_LOG(Log, this, "tree %s (%s) felled by %s", *GetName(), *treeId.ToString(), *GetNameSafe(chopper));
}

// ---------- The root-removal hold (HD19) ----------

FGameplayTag AHarvestableTreeActor::getInteractionTag_Implementation() const{
    return T_Interaction_RemoveRoot;
}

E_InteractionKind AHarvestableTreeActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;
}

bool AHarvestableTreeActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(shownState != E_TreeState::Stump){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return true;
}

FS_InteractionPrompt AHarvestableTreeActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Harvest.Prompt.RemoveRoot");   // PLACEHOLDER key
    prompt.objectName = treeType != nullptr ? treeType->treeTypeId : NAME_None;
    prompt.isHold = true;
    FGameplayTag reason;
    if(!canInteract_Implementation(instigator, reason)){
        prompt.blockedReason = reason;
    }else if(!holdsRemovalTool(instigator)){
        prompt.blockedReason = T_Harvest_FailReason_NeedsTool;
    }
    return prompt;
}

void AHarvestableTreeActor::interact_Implementation(AActor* instigator){
    // Not used: a Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy AHarvestableTreeActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::Exclusive;
}

bool AHarvestableTreeActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AHarvestableTreeActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AHarvestableTreeActor::isInteractableBy_Implementation(AActor* instigator) const{
    // A standing tree and a removed root are not interactables at all: the focus skips them.
    return shownState == E_TreeState::Stump;
}

float AHarvestableTreeActor::getHoldDuration_Implementation(AActor* instigator) const{
    return treeType != nullptr ? treeType->rootRemovalSeconds : 1.0f;
}

bool AHarvestableTreeActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!canInteract_Implementation(instigator, failReason)){
        return false;
    }
    if(!holdsRemovalTool(instigator)){
        failReason = T_Harvest_FailReason_NeedsTool;   // HD19
        return false;
    }
    return true;
}

void AHarvestableTreeActor::onActivationComplete_Implementation(AActor* instigator){
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->removeRoot(*this, instigator);
    }
}

bool AHarvestableTreeActor::holdsRemovalTool(const AActor* instigator) const{
    const APawn* pawn = Cast<APawn>(instigator);
    const UHeldItemComponent* held = pawn != nullptr ? UHeldItemComponent::findFor(pawn->GetPlayerState()) : nullptr;
    return held != nullptr && UHarvestServices::canRemoveRoot(held->getShownDefinition());   // the item in the hand (HV7.1 note)
}
```

> **Mobility.** `treeMesh` is **Movable** in C++ because the stump and the growth stages are runtime mesh swaps; a Blueprint child must not set it back to Static. Trees then take dynamic lighting. The collision object type stays `WorldStatic`.

### HV9.3 — `FallingTreeActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FallingTreeActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UDA_TreeType;
class APlayerState;

// HD18. The trunk of a felled tree while it falls: a loose body (Doc02 19.7). The host simulates, clients receive its movement.
// When it rests it becomes the tree type's wood pieces (loose items) and goes away. Never saved.
UCLASS()
class THEAWAKEN_API AFallingTreeActor : public AActor{
    GENERATED_BODY()

public:
    AFallingTreeActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host, between SpawnActorDeferred and FinishSpawning.
    void initializeFall(const UDA_TreeType* type, UStaticMesh* mesh, const FVector& pushDirection, APlayerState* chopperPlayer);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Awaken|Harvest") TObjectPtr<UStaticMeshComponent> trunk;
    UPROPERTY(ReplicatedUsing = OnRep_meshAsset) TObjectPtr<UStaticMesh> meshAsset;

    UFUNCTION() void OnRep_meshAsset();

private:
    void checkRest();
    void breakIntoPieces();

    UPROPERTY(Transient) TObjectPtr<const UDA_TreeType> treeType;
    FVector push = FVector::ZeroVector;
    TWeakObjectPtr<APlayerState> chopper;
    FTimerHandle restTimer;
    double fallStartSeconds = 0.0;
};
```

### HV9.4 — `FallingTreeActor.cpp`

```cpp
#include "HarvestCorpseFramework/FallingTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AFallingTreeActor::AFallingTreeActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(UHarvestSettings::get()->fallingTreeNetUpdateFrequency);

    trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk"));
    SetRootComponent(trunk);
    trunk->SetMobility(EComponentMobility::Movable);
    trunk->SetCollisionProfileName(TEXT("PhysicsActor"));
}

void AFallingTreeActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AFallingTreeActor, meshAsset, COND_InitialOnly);
}

void AFallingTreeActor::initializeFall(const UDA_TreeType* type, UStaticMesh* mesh, const FVector& pushDirection, APlayerState* chopperPlayer){
    treeType = type;
    meshAsset = mesh;
    push = pushDirection;
    chopper = chopperPlayer;
    trunk->SetStaticMesh(meshAsset);
}

void AFallingTreeActor::OnRep_meshAsset(){
    trunk->SetStaticMesh(meshAsset);
}

void AFallingTreeActor::BeginPlay(){
    Super::BeginPlay();
    trunk->SetStaticMesh(meshAsset);
    if(!HasAuthority()){
        // Clients: nothing to start. The engine's physics replication (bRepPhysics in the replicated movement) turns simulation on
        // here and pulls the trunk toward the host's (Doc02 19.7).
        return;
    }
    trunk->SetSimulatePhysics(true);
    // Tip it: a push at the top, away from the chopper. VelChange-like: scaled by the mass so every tree size falls alike.
    const FBox bounds = trunk->Bounds.GetBox();
    const FVector top = FVector(bounds.GetCenter().X, bounds.GetCenter().Y, bounds.Max.Z);
    trunk->AddImpulseAtLocation(push * UHarvestSettings::get()->fallPushSpeed * trunk->GetMass(), top);
    if(UWorld* world = GetWorld()){
        fallStartSeconds = world->GetTimeSeconds();
        world->GetTimerManager().SetTimer(restTimer, this, &AFallingTreeActor::checkRest, 0.5f, true);
    }
}

void AFallingTreeActor::checkRest(){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const double elapsed = world->GetTimeSeconds() - fallStartSeconds;
    const bool resting = elapsed > 1.0 && !trunk->IsAnyRigidBodyAwake();
    if(resting || elapsed > UHarvestSettings::get()->maxFallSeconds){
        breakIntoPieces();
    }
}

void AFallingTreeActor::breakIntoPieces(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(restTimer);
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* piece = (catalog != nullptr && treeType != nullptr) ? catalog->getDefinition(treeType->pieceItemId) : nullptr;
    const UInventoryServices* services = UInventoryServices::get(this);
    // 3.5: the count depends on the tree's height. The trunk carries the placed tree's scale (fell() spawns it with it).
    const int32 count = treeType != nullptr ? FMath::Max(1, FMath::RoundToInt32(treeType->pieceCount * GetActorScale3D().Z)) : 0;
    // The trunk's long axis is its local up: lay the pieces along it, from the foot to the crown.
    const FVector axis = GetActorUpVector();
    const float halfLength = trunk->Bounds.BoxExtent.Size();
    const FVector centre = trunk->Bounds.Origin;
    if(piece != nullptr && services != nullptr){
        for(int32 index = 0; index < count; index++){
            const float alpha = (static_cast<float>(index) + 0.5f) / static_cast<float>(count) - 0.5f;
            const FVector location = centre + axis * (alpha * halfLength) + FVector(0.0f, 0.0f, 20.0f);
            // A103 S4-F01: a heavy cut yield is loose from the start; a player picks it up into the hands (B07).
            services->spawnLooseItem(chopper.Get(), UHarvestServices::makeLooseEntry(this, *piece, 1), location);
        }
    }else{
        HARVEST_LOG(Error, this, "felled trunk: no piece item %s in the catalog, nothing dropped", treeType != nullptr ? *treeType->pieceItemId.ToString() : TEXT("(no type)"));
    }
    if(UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_World_Break;   // A89
        event.location = centre;
        event.magnitude = static_cast<float>(count);
        cosmetics->raiseCosmeticEvent(event);
    }
    HARVEST_LOG(Log, this, "felled trunk broke into %d x %s at %s", count, treeType != nullptr ? *treeType->pieceItemId.ToString() : TEXT("-"), *centre.ToString());
    Destroy();
}
```

> `halfLength` uses the bounds' diagonal, which is slightly longer than the trunk; for a tall thin tree the difference is a few centimetres. If the pieces spread too far for very thick trees, replace it with `trunk->GetStaticMesh()->GetBounds().BoxExtent.Z * GetActorScale3D().Z`.

### HV9.5 — Header additions to `UHarvestSubsystem` (the registry calls the tree actor makes) and their TEMPORARY bodies

In `HarvestSubsystem.h`, add the forward declaration `class AHarvestableTreeActor;` and, in the public block:

```cpp
    // ---- Trees (Section 10). Any machine unless marked Host. ----
    void registerTreeActor(AHarvestableTreeActor* tree);
    void unregisterTreeActor(AHarvestableTreeActor* tree);
    // Host: 3.5 "the game time at which it was cut is saved with the tree". False (and nothing recorded) while R12's clock is not
    // ready: a cut with no real cut time would regrow at once on the first evaluation.
    bool recordTreeCut(const AHarvestableTreeActor& tree);
    // Host: HD19. False when there is no stump record.
    bool removeRoot(const AHarvestableTreeActor& tree, AActor* instigator);
    bool removeRootById(const FGuid& treeId, AActor* instigator);
```

At the end of `HarvestSubsystem.cpp` (deleted in HV10.3):

```cpp
// ================= TEMPORARY bodies: Section 10 deletes these =================
#include "HarvestCorpseFramework/HarvestableTreeActor.h"

void UHarvestSubsystem::registerTreeActor(AHarvestableTreeActor* tree){
    tree->applyTreeState(E_TreeState::Standing, 0);
}
void UHarvestSubsystem::unregisterTreeActor(AHarvestableTreeActor* tree){
}
bool UHarvestSubsystem::recordTreeCut(const AHarvestableTreeActor& tree){
    const_cast<AHarvestableTreeActor&>(tree).applyTreeState(E_TreeState::Stump, 0);
    return true;
}
bool UHarvestSubsystem::removeRoot(const AHarvestableTreeActor& tree, AActor* instigator){
    const_cast<AHarvestableTreeActor&>(tree).applyTreeState(E_TreeState::RootRemoved, 0);
    return true;
}
bool UHarvestSubsystem::removeRootById(const FGuid& treeId, AActor* instigator){
    return false;
}
```

### HV9.6 — Content

A Blueprint `BP_Tree_Pine` (child of `AHarvestableTreeActor`) with `treeType = DA_TreeType_Pine` (leave `treeMesh` Movable). Place three in `TestMap_Inventory`, at least 2 m apart (two trees of one type in one 50 cm cell would share an id, HV13.1 reports it).

### Verify (Section 9, with the TEMPORARY registry)

| Test | Expect |
| --- | --- |
| Apply the R03 patch **HV11.1** first (one function; it only needs Section 1's interface). PIE offline, swing the StarterAxe at a pine until `chopHealth` is reached | the pine becomes a stump; a trunk tips away from you, falls, rests, and becomes 4 loose logs along its length; `Cosmetic.Event.World.Break` once; the log shows `tree … felled` and `felled trunk broke into 4 x Log` |
| Swing bare-handed or with the knife | the tree stops the swing; nothing else (Verbose `not a felling tool`) |
| Pick up a log | it goes into the hands (B07; Log is heavy) |
| Look at the stump with the knife | prompt `Harvest.Prompt.RemoveRoot`; hold → the stump disappears |
| Look at the stump empty-handed | the prompt shows the `Harvest.FailReason.NeedsTool` reason; the hold is refused |
| Look at a standing tree | no prompt (`isInteractableBy` false) |

### Handoff
Trees fall and lose their roots. Nothing remembers them yet: a reload brings every tree back. Section 10 adds the memory.

---

# SECTION 10 — The Tree Registry: Records, the Carrier, Regrowth, the Seams, Save

**Goal:** which trees are cut, their regrowth stage and their cut time survive area streaming and a save; a stump regrows over in-game days, postponed while its spot is occupied, and a growing tree removes a rope it touches.
**Spec:** B08 3.5 (regrowth 10–12 days, rolled once, A106 S3-F20; absolute time, not "when the host reopens the game", A93 EX6; several stages; postponed while occupied, retried each day, pieces never destroyed; a regrowing tree destroys a rope), 3.6 (D1: the record, the registry, the World save, stream-out/in, regrowth from records without a tick), A102 ST-12; Doc02 19.1 (carrier), 19.3, 19.4; Doc B06 3.6 step 9; Doc B19 (the cut-tree carrier on the GameState); Doc R12 3.6 (catch-up); Doc R13 (participants); HD20 to HD24.
**Depends on:** Section 9.

### Files

```
Private/HarvestCorpseFramework/HarvestSubsystemTrees.cpp                 (new)
Public/GameFrameworkClassTable/CutTreesCarrierComponent.h                (B19's file, filled in HV10.4)
Private/GameFrameworkClassTable/CutTreesCarrierComponent.cpp             (B19's file, filled in HV10.4)
```

### The rules, stated once

- **The record is the truth** (3.6). It exists only for a tree that is not standing. Its id is the kind 3 id, so it does not need the actor.
- **Nothing ticks** (Doc02 19.4). One R12 day-start timer exists while at least one stump is waiting; at each new day every waiting record is evaluated for every day it has not seen yet (HD24).
- **Days count from the saved cut day** (A93 EX6). Loading a save does not move any day; a sleep skip moves days as R12 moves them.
- **Before each stage step**, the spot is asked (HD21). Blocked → `postponedDays + 1`, the tree waits for the next day. Free → the stage advances, then the rope sink is told the box. Pieces are never destroyed.
- **The last stage** is the standing tree: the record is removed and the actor becomes a full, choppable tree again.
- **Every change** is pushed to the cut-tree carrier, so every machine (and a late joiner) shows the same thing (HD22).

### HV10.1 — Header additions to `UHarvestSubsystem`

Change the class line to implement R13's interface, and add the includes:

```cpp
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"

UCLASS()
class THEAWAKEN_API UHarvestSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
```

Add to the public block (below the Section 9 additions):

```cpp
    // Host: the record without an actor (tests, the dev command, a future foliage tree). cutDay and cutGameTime are the R12 values now.
    FS_TreeRecord& addCutRecord(const FGuid& treeId, FName treeTypeId, const FVector& location, float yaw, int64 cutGameTime, int64 cutDay);
    // Host: evaluate every waiting record up to and including this R12 day (HD24). evaluationGameTime is the game time at which
    // that day is evaluated (its day start, from R12's timer); earlier missed days use evaluationGameTime - n x 86400.
    // Public for tests and the dev command.
    void evaluateTreesUpTo(int64 day, int64 evaluationGameTime);
    // Any machine: the state to show for a tree id (host: the record; client: the carrier).
    void getTreeView(const FGuid& treeId, E_TreeState& outState, int32& outStage) const;
    // Any machine: the carrier's OnRep and the host's push call this. previous = what was shown before.
    void applyCutTreeViews(const TArray<FS_CutTreeView>& views, const TArray<FS_CutTreeView>& previous);
    const TMap<FGuid, FS_TreeRecord>& getTreeRecords() const{
        return treeRecords;
    }
    FS_TreeRecord* findTreeRecord(const FGuid& treeId){
        return treeRecords.Find(treeId);
    }
    // Tests: a fixed seed for the regrowth roll (A106 S3-F20 still holds: rolled once, at the cut).
    void setRegrowSeedForTest(int32 seed){
        regrowStream.Initialize(seed);
    }

    // ---- IBPI_SaveParticipant (Doc R13; HD23) ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;
```

Add to the private block:

```cpp
    // ---- HarvestSubsystemTrees.cpp ----
    bool evaluateRecordForDay(FS_TreeRecord& record, int64 day, int64 evaluationGameTime);
    void pushCutTrees();
    void applyToActor(const FGuid& treeId);
    void scheduleNextDay();
    void onDayDue(const FS_TimerHandle& handle, int64 dueGameTime);
    void registerWithSave(UWorld& world);
    bool hasWaitingTree() const;
    bool getClockNow(int64& outDay, int64& outGameTime) const;

    UPROPERTY() TMap<FGuid, FS_TreeRecord> treeRecords;
    TMap<FGuid, TWeakObjectPtr<AHarvestableTreeActor>> treeActors;
    FS_TimerHandle dayTimer;
    int64 scheduledDay = -1;
    int32 clockWaitTicks = 0;
    FRandomStream regrowStream;
```

And in `OnWorldBeginPlay` (HV6.2), inside `if(isServer()){`, after `registerListeners(InWorld);`:

```cpp
        regrowStream.GenerateNewSeed();
        registerWithSave(InWorld);
        scheduleNextDay();
```

In `Deinitialize`, before `Super::Deinitialize()`:

```cpp
    if(UWorld* world = GetWorld()){
        if(UGameInstance* gameInstance = world->GetGameInstance()){
            if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
                save->unregisterParticipant(this);
            }
        }
        if(UTimeSubsystem* time = UTimeSubsystem::get(world)){
            time->cancelTimer(dayTimer);
        }
    }
```

(add `#include "SaveFramework/SaveSubsystem.h"`, `#include "TimeFramework/TimeSubsystem.h"` and `#include "Engine/GameInstance.h"` at the top of `HarvestSubsystem.cpp`).

### HV10.2 — `HarvestSubsystemTrees.cpp`

```cpp
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "StructUtils/InstancedStruct.h"
#include "TimerManager.h"

// ---------- Tree actors (any machine) ----------

void UHarvestSubsystem::registerTreeActor(AHarvestableTreeActor* tree){
    if(tree == nullptr || !tree->getTreeId().IsValid()){
        return;
    }
    treeActors.Add(tree->getTreeId(), tree);
    E_TreeState state = E_TreeState::Standing;
    int32 stage = 0;
    getTreeView(tree->getTreeId(), state, stage);
    tree->applyTreeState(state, stage);   // 3.6: "the area streams in: each tree is shown from its record"
}

void UHarvestSubsystem::unregisterTreeActor(AHarvestableTreeActor* tree){
    if(tree != nullptr){
        treeActors.Remove(tree->getTreeId());   // 3.6: "the tree actors go with the area. The records stay"
    }
}

void UHarvestSubsystem::getTreeView(const FGuid& treeId, E_TreeState& outState, int32& outStage) const{
    outState = E_TreeState::Standing;
    outStage = 0;
    if(isServer()){
        if(const FS_TreeRecord* record = treeRecords.Find(treeId)){
            outState = record->state;
            outStage = record->stage;
        }
        return;
    }
    const AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    const UCutTreesCarrierComponent* carrier = gameState != nullptr ? gameState->getCutTrees() : nullptr;
    if(carrier == nullptr){
        return;
    }
    for(const FS_CutTreeView& view : carrier->getCutTrees()){
        if(view.treeId == treeId){
            outState = view.state;
            outStage = view.stage;
            return;
        }
    }
}

void UHarvestSubsystem::applyToActor(const FGuid& treeId){
    const TWeakObjectPtr<AHarvestableTreeActor>* found = treeActors.Find(treeId);
    AHarvestableTreeActor* tree = found != nullptr ? found->Get() : nullptr;
    if(tree == nullptr){
        return;   // its area is not loaded: the record is enough (3.6)
    }
    E_TreeState state = E_TreeState::Standing;
    int32 stage = 0;
    getTreeView(treeId, state, stage);
    tree->applyTreeState(state, stage);
}

void UHarvestSubsystem::applyCutTreeViews(const TArray<FS_CutTreeView>& views, const TArray<FS_CutTreeView>& previous){
    // Every id that is in either list may have changed: re-apply it and raise Harvest.Tree.Changed for a real change (HD12).
    TMap<FGuid, FS_CutTreeView> before;
    for(const FS_CutTreeView& view : previous){
        before.Add(view.treeId, view);
    }
    TSet<FGuid> seen;
    UWorld* world = GetWorld();
    const bool canRaise = world != nullptr && UGameplayMessageSubsystem::HasInstance(world);
    const auto raise = [world, canRaise](const FGuid& treeId, E_TreeState state, int32 stage){
        if(!canRaise){
            return;
        }
        FS_HarvestTreeChangedMessage message;
        message.treeId = treeId;
        message.state = state;
        message.stage = stage;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Harvest_Tree_Changed, message);
    };
    for(const FS_CutTreeView& view : views){
        seen.Add(view.treeId);
        const FS_CutTreeView* old = before.Find(view.treeId);
        if(old == nullptr || old->state != view.state || old->stage != view.stage){
            applyToActor(view.treeId);
            raise(view.treeId, view.state, view.stage);
        }
    }
    for(const FS_CutTreeView& view : previous){
        if(!seen.Contains(view.treeId)){
            applyToActor(view.treeId);   // gone from the list: standing again
            raise(view.treeId, E_TreeState::Standing, 0);
        }
    }
}

// ---------- Records (host) ----------

FS_TreeRecord& UHarvestSubsystem::addCutRecord(const FGuid& treeId, FName treeTypeId, const FVector& location, float yaw, int64 cutGameTime, int64 cutDay){
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_TreeType* type = services != nullptr ? services->findTreeType(treeTypeId) : nullptr;
    FS_TreeRecord record;
    record.treeId = treeId;
    record.treeTypeId = treeTypeId;
    record.location = location;
    record.yaw = yaw;
    record.state = E_TreeState::Stump;
    record.stage = 0;
    record.cutGameTime = cutGameTime;
    record.cutDay = cutDay;
    record.lastEvaluatedDay = cutDay;
    // A106 S3-F20: rolled once, now.
    record.regrowDays = type != nullptr ? FHarvestMath::rollRegrowDays(type->regrowMinDays, type->regrowMaxDays, regrowStream) : 11;
    return treeRecords.Add(treeId, record);
}

bool UHarvestSubsystem::getClockNow(int64& outDay, int64& outGameTime) const{
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(time == nullptr || !time->isClockReady()){
        outDay = 0;
        outGameTime = 0;
        return false;
    }
    outDay = time->getDaysPassed();
    outGameTime = time->getGameTime();
    return true;
}

bool UHarvestSubsystem::recordTreeCut(const AHarvestableTreeActor& tree){
    if(!isServer() || tree.getTreeType() == nullptr){
        return false;
    }
    int64 day = 0;
    int64 gameTime = 0;
    if(!getClockNow(day, gameTime)){
        HARVEST_LOG(Warning, this, "tree %s not cut: R12's clock is not ready yet", *tree.GetName());
        return false;
    }
    const FS_TreeRecord& record = addCutRecord(tree.getTreeId(), tree.getTreeType()->treeTypeId, tree.GetActorLocation(), tree.GetActorRotation().Yaw, gameTime, day);
    HARVEST_LOG(Log, this, "tree %s cut on day %lld at game time %lld: regrows in %d days", *record.treeId.ToString(), day, gameTime, record.regrowDays);
    pushCutTrees();
    scheduleNextDay();
    return true;
}

bool UHarvestSubsystem::removeRoot(const AHarvestableTreeActor& tree, AActor* instigator){
    return removeRootById(tree.getTreeId(), instigator);
}

bool UHarvestSubsystem::removeRootById(const FGuid& treeId, AActor* instigator){
    FS_TreeRecord* record = isServer() ? treeRecords.Find(treeId) : nullptr;
    if(record == nullptr || record->state != E_TreeState::Stump){
        return false;
    }
    record->state = E_TreeState::RootRemoved;   // 3.5: "the tree does not come back"
    record->stage = 0;
    HARVEST_LOG(Log, this, "root of tree %s removed by %s: it never regrows", *record->treeId.ToString(), *GetNameSafe(instigator));
    pushCutTrees();
    scheduleNextDay();   // may stop the day timer
    return true;
}

bool UHarvestSubsystem::hasWaitingTree() const{
    for(const TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        if(pair.Value.isWaitingToRegrow()){
            return true;
        }
    }
    return false;
}

// ---------- Regrowth (HD20, HD21, HD24) ----------

bool UHarvestSubsystem::evaluateRecordForDay(FS_TreeRecord& record, int64 day, int64 evaluationGameTime){
    const UHarvestServices* services = UHarvestServices::get(this);
    const UDA_TreeType* type = services != nullptr ? services->findTreeType(record.treeTypeId) : nullptr;
    if(type == nullptr || !record.isWaitingToRegrow()){
        return false;
    }
    const int32 stageCount = type->getStageCount();
    const int32 target = FHarvestMath::stageForCountedDays(FHarvestMath::countedDays(record, evaluationGameTime), record.regrowDays, stageCount);
    if(target <= record.stage){
        return false;
    }
    const FBox box = AHarvestableTreeActor::makeRegrowthBox(*type, record.location, record.yaw);
    FString blocker;
    UObject* spotQuery = services->getRegrowthSpotQuery();
    if(spotQuery != nullptr && IBPI_TreeRegrowthSpotQuery::Execute_isRegrowthSpotBlocked(spotQuery, this, box, blocker)){
        record.postponedDays += 1;   // 3.5: postponed, retried each day; pieces are never destroyed
        HARVEST_LOG(Log, this, "tree %s: regrowth postponed on day %lld (%s on the spot)", *record.treeId.ToString(), day, *blocker);
        return true;
    }
    record.stage = target;
    if(UObject* lineSink = services->getRegrowthLineSink()){
        const int32 removed = IBPI_TreeRegrowthLineSink::Execute_destroyLinesTouchingBox(lineSink, this, box);   // 3.5, Doc B09 3.5
        if(removed > 0){
            HARVEST_LOG(Log, this, "tree %s: its growth removed %d rope line(s)", *record.treeId.ToString(), removed);
        }
    }
    if(record.stage >= stageCount){
        record.state = E_TreeState::Standing;   // the record is removed by the caller
    }
    HARVEST_LOG(Log, this, "tree %s: stage %d of %d on day %lld", *record.treeId.ToString(), record.stage, stageCount, day);
    return true;
}

void UHarvestSubsystem::evaluateTreesUpTo(int64 day, int64 evaluationGameTime){
    if(!isServer()){
        return;
    }
    bool changed = false;
    TArray<FGuid> grownBack;
    for(TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        FS_TreeRecord& record = pair.Value;
        // HD24: each day not seen yet is one chance, in order. R12's days are a fixed 86400 game seconds apart.
        for(int64 next = record.lastEvaluatedDay + 1; next <= day && record.isWaitingToRegrow(); next++){
            const int64 timeOfThatDay = evaluationGameTime - (day - next) * FHarvestMath::gameSecondsPerDay;
            changed |= evaluateRecordForDay(record, next, timeOfThatDay);
            record.lastEvaluatedDay = next;
        }
        if(record.state == E_TreeState::Standing){
            grownBack.Add(pair.Key);
        }
    }
    for(const FGuid& treeId : grownBack){
        treeRecords.Remove(treeId);   // a standing tree has no record (3.6)
        HARVEST_LOG(Log, this, "tree %s stands again", *treeId.ToString());
    }
    if(changed || grownBack.Num() > 0){
        pushCutTrees();
    }
}

void UHarvestSubsystem::scheduleNextDay(){
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!isServer() || time == nullptr){
        return;
    }
    if(!hasWaitingTree()){
        time->cancelTimer(dayTimer);
        scheduledDay = -1;
        return;
    }
    if(!time->isClockReady()){
        // R12 has not restored or created its clock yet: try again next tick (the PD18 pattern of the B10 guide). A world whose clock
        // never starts (a map with no game mode) gives up after a few seconds instead of waking every tick forever.
        if(clockWaitTicks++ > 600){
            HARVEST_LOG(Warning, this, "R12 clock never became ready: tree regrowth is not scheduled in this world");
            return;
        }
        if(UWorld* world = GetWorld()){
            world->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &UHarvestSubsystem::scheduleNextDay));
        }
        return;
    }
    clockWaitTicks = 0;
    const int64 nextDay = time->getDaysPassed() + 1;
    if(scheduledDay == nextDay){
        return;
    }
    time->cancelTimer(dayTimer);
    scheduledDay = nextDay;
    dayTimer = time->scheduleAtDayStart(nextDay, FD_TimeDue::CreateUObject(this, &UHarvestSubsystem::onDayDue));
}

void UHarvestSubsystem::onDayDue(const FS_TimerHandle& handle, int64 dueGameTime){
    const int64 day = scheduledDay;
    scheduledDay = -1;
    // R12 hands us the timer's own due time even during a skip (FD_TimeDue): the start of the day that began, not "now".
    evaluateTreesUpTo(day, dueGameTime);
    scheduleNextDay();
}

// ---------- The carrier (HD22) ----------

void UHarvestSubsystem::pushCutTrees(){
    TArray<FS_CutTreeView> views;
    views.Reserve(treeRecords.Num());
    for(const TPair<FGuid, FS_TreeRecord>& pair : treeRecords){
        FS_CutTreeView view;
        view.treeId = pair.Key;
        view.state = pair.Value.state;
        view.stage = pair.Value.stage;
        views.Add(view);
    }
    AAwakenGameState* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState<AAwakenGameState>() : nullptr;
    UCutTreesCarrierComponent* carrier = gameState != nullptr ? gameState->getCutTrees() : nullptr;
    const TArray<FS_CutTreeView> previous = carrier != nullptr ? carrier->getCutTrees() : TArray<FS_CutTreeView>();
    if(carrier != nullptr){
        carrier->setCutTrees(views);
    }
    // The host shows the change itself (an OnRep does not run on the machine that sets the value).
    if(carrier != nullptr){
        applyCutTreeViews(views, previous);
    }else{
        for(const TPair<FGuid, TWeakObjectPtr<AHarvestableTreeActor>>& pair : treeActors){
            applyToActor(pair.Key);   // no GameState (an automation world): apply straight from the records
        }
    }
}

// ---------- Save (Doc R13; HD23) ----------

void UHarvestSubsystem::registerWithSave(UWorld& world){
    USaveSubsystem* save = world.GetGameInstance() != nullptr ? world.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr){
        save->registerParticipant(this);
    }
}

FName UHarvestSubsystem::getSaveKey_Implementation() const{
    return TEXT("Harvest.Trees");   // never rename after release (Doc02 19.3)
}

E_SaveScope UHarvestSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UHarvestSubsystem::getSnapshotVersion_Implementation() const{
    return 1;
}

APlayerState* UHarvestSubsystem::getSaveOwner_Implementation() const{
    return nullptr;
}

bool UHarvestSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    FS_HarvestTreesSaveSnapshot data;
    treeRecords.GenerateValueArray(data.trees);
    snapshot = FInstancedStruct::Make(data);   // an empty list is a valid record: "no tree is cut"
    return true;
}

bool UHarvestSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_HarvestTreesSaveSnapshot* data = snapshot.GetPtr<FS_HarvestTreesSaveSnapshot>();
    if(data == nullptr){
        return false;
    }
    const UHarvestServices* services = UHarvestServices::get(this);
    treeRecords.Reset();
    for(const FS_TreeRecord& record : data->trees){
        if(services != nullptr && services->findTreeType(record.treeTypeId) == nullptr){
            HARVEST_LOG(Warning, this, "save: unknown tree type %s for tree %s, skipped (Doc R13 3.11)", *record.treeTypeId.ToString(), *record.treeId.ToString());
            continue;
        }
        treeRecords.Add(record.treeId, record);
    }
    HARVEST_LOG(Log, this, "restored %d cut-tree records", treeRecords.Num());
    // A93 EX6: nothing is advanced by the load itself. The carrier and the loaded actors show the records; the next day timer is set
    // once R12's clock is ready (scheduleNextDay retries next tick).
    pushCutTrees();
    scheduledDay = -1;
    scheduleNextDay();
    return true;
}

bool UHarvestSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // version 1 is the first: no step exists yet
}

bool UHarvestSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}
```

### HV10.3 — Delete the TEMPORARY bodies

Delete the Section 9 TEMPORARY block at the end of `HarvestSubsystem.cpp` (`registerTreeActor`, `unregisterTreeActor`, `recordTreeCut`, `removeRoot`, `removeRootById` and its `#include`).

### HV10.4 — Fill B19's `UCutTreesCarrierComponent` (owner: Doc B19, Mohamed; amended Dec 18, 2026: a fast array, FIX-17)

The text below is the pair of files as they are in the project. It replaces the version with `TArray<FS_CutTreeView>` and `OnRep_cutTrees`.

`Public/GameFrameworkClassTable/CutTreesCarrierComponent.h`

```cpp
#pragma once
#include "Components/ActorComponent.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "CutTreesCarrierComponent.generated.h"

// FIX-17 (OPT-CLS-003): one replicated entry per cut tree. A cut or a regrowth stage sends only the trees that changed, never the whole
// list (which grows with every tree cut since the world began), and a client applies only what arrived.
USTRUCT()
struct FS_CutTreeItem : public FFastArraySerializerItem{
    GENERATED_BODY()

    UPROPERTY() FS_CutTreeView view;
};

USTRUCT()
struct FS_CutTreeList : public FFastArraySerializer{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_CutTreeItem> items;

    // Client: runs once after each batch of changes has arrived. Not a UPROPERTY, so it never replicates.
    FSimpleDelegate onReceived;

    bool NetDeltaSerialize(FNetDeltaSerializeInfo& deltaParameters){
        return FFastArraySerializer::FastArrayDeltaSerialize<FS_CutTreeItem, FS_CutTreeList>(items, deltaParameters, *this);
    }

    void PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& parameters){
        onReceived.ExecuteIfBound();
    }
};

template<>
struct TStructOpsTypeTraits<FS_CutTreeList> : public TStructOpsTypeTraitsBase2<FS_CutTreeList>{
    enum{
        WithNetDeltaSerializer = true
    };
};

// Doc B19: "Cut trees — which trees are cut, so clients show them correctly (Doc B08 3.6)". Doc02 19.1: the one replicated carrier
// of this shared world state. The host's UHarvestSubsystem writes it; every client re-applies the tree actors (HD22).
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UCutTreesCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UCutTreesCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host. Makes the replicated list equal to views and marks only the trees that changed.
    void setCutTrees(const TArray<FS_CutTreeView>& views);
    // The list as plain views (the host's last set, or a client's last received).
    const TArray<FS_CutTreeView>& getCutTrees() const{
        return cutTreesView;
    }

protected:
    // COND_None: every client, late joiners included, needs the whole list (Doc02 19.1). The delta carries only what changed.
    UPROPERTY(Replicated)
    FS_CutTreeList cutTrees;

    // Not replicated: the plain views, rebuilt from the list.
    TArray<FS_CutTreeView> cutTreesView;

    void onListReceived();
};
```

`Private/GameFrameworkClassTable/CutTreesCarrierComponent.cpp`

```cpp
#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "Net/UnrealNetwork.h"

UCutTreesCarrierComponent::UCutTreesCarrierComponent(){
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = false;
}

void UCutTreesCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCutTreesCarrierComponent, cutTrees);
}

void UCutTreesCarrierComponent::BeginPlay(){
    Super::BeginPlay();
    cutTrees.onReceived.BindUObject(this, &UCutTreesCarrierComponent::onListReceived);
}

void UCutTreesCarrierComponent::setCutTrees(const TArray<FS_CutTreeView>& views){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    TMap<FGuid, int32> indexById;
    for(int32 index = 0; index < cutTrees.items.Num(); index++){
        indexById.Add(cutTrees.items[index].view.treeId, index);
    }
    TSet<FGuid> wanted;
    for(const FS_CutTreeView& view : views){
        wanted.Add(view.treeId);
        if(const int32* found = indexById.Find(view.treeId)){
            FS_CutTreeItem& item = cutTrees.items[*found];
            if(item.view.state != view.state || item.view.stage != view.stage){
                item.view = view;
                cutTrees.MarkItemDirty(item);
            }
        }else{
            FS_CutTreeItem& item = cutTrees.items.AddDefaulted_GetRef();
            item.view = view;
            cutTrees.MarkItemDirty(item);
        }
    }
    const int32 removed = cutTrees.items.RemoveAll([&wanted](const FS_CutTreeItem& item){
        return !wanted.Contains(item.view.treeId);
    });
    if(removed > 0){
        cutTrees.MarkArrayDirty();
    }
    cutTreesView = views;
}

void UCutTreesCarrierComponent::onListReceived(){
    const TArray<FS_CutTreeView> previous = cutTreesView;
    cutTreesView.Reset(cutTrees.items.Num());
    for(const FS_CutTreeItem& item : cutTrees.items){
        cutTreesView.Add(item.view);
    }
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->applyCutTreeViews(cutTreesView, previous);
    }
}
```

> Why a fast array: the list grows with every tree cut since the world began. A plain replicated array resends changed elements as one property; a fast array marks each changed tree dirty (`MarkItemDirty`) and sends only those, and `PostReplicatedReceive` runs once per batch. `setCutTrees` compares each view with the entry it already has (state and stage), so a push that changes nothing marks nothing. The host keeps `cutTreesView` as a plain copy, so `UHarvestSubsystem` still reads `getCutTrees()` as before.

### Verify (Section 10)

| Test | Expect |
| --- | --- |
| Fell a pine, then `Awaken.Time.SetDay <today + 4>` (R12 cheat) | the stump shows stage 1 (`regrowDays` 12: stage 1 at day 4); log `stage 1 of 3` |
| Stand on the stump's spot, and advance to the **next stage day** (only a stage step asks the spot: for `regrowDays` 12 and 3 stages that is 4, 8 or 12 counted days after the cut; `Awaken.Harvest.Dump` shows `regrowDays`) | log `regrowth postponed … (<your character> on the spot)`; the stage does not change; step off and advance one more day: it advances |
| Advance to day `cut + regrowDays + postponed` | the tree stands again, full size, and can be felled again; its record is gone (`Awaken.Harvest.Dump`) |
| Remove the root of a stump, advance 20 days | nothing grows; the record stays `RootRemoved` |
| Fell a tree, save (R13), quit, load | the stump is still a stump at the same stage; no day was added by the load (A93 EX6); the logs from the fall are **gone** (loose, never saved) |
| Listen server + 1 client: fell a tree on the host | the client sees the stump and the falling trunk; a late joiner sees the stump |
| Stream an area with a stump out and back in (World Partition) | the stump shows again at its current stage (3.6) |
| With the stub line sink: watch a stage advance | `UStubTreeRegrowthLineSink.callCount` increases (`Awaken.Harvest.Dump` prints it) |

### Handoff
- Tell the B19 owner (Mohamed): `UCutTreesCarrierComponent` is filled (HV10.4); nothing else on the GameState changes.
- Tell the B06 owner: `Harvest.Trees` is a World participant (B06 3.6 step 9); it needs no ordering, it reads R12's clock only when scheduling (it retries until R12 is ready).
- Tell the B01 and B09 owners: register the two seams (Section 1 handoff); the B09 guide's `destroyLinesTouchingBox` is exactly the call made here.

---

# SECTION 11 — Patches Outside Harvest

**Goal:** every small change in other frameworks' files that Harvest needs, on one page (HV11.2 and HV11.4 are done earlier, where they are first needed).
**Spec:** HD8, HD13, HD17, HD22; Doc R03 3.3 (`routeHitToObject`); Doc R01 (the `Item.*` root); Doc B19 (the Character, the carrier); Doc R10 3.9 (reason rows); Doc B21 (DT_CosmeticEvents).
**Depends on:** Sections 1 to 10.

### HV11.1 — Patch Doc R03 (`CombatComponent.cpp`, owner Mohamed): a harvestable takes the hit

`routeHitToObject` is the hook R03 left "for Doc B01 and B08". Replace its body (if the B01 guide's BU6.5 is already applied, keep its building-piece branch **after** this one):

```cpp
#include "HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h"   // at the top of CombatComponent.cpp

bool UCombatComponent::routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent){
    // Doc B08 (HD17): a harvestable (a standing tree) takes the hit. It decides itself whether the weapon can fell it.
    if(hitActor != nullptr && hitActor->Implements<UBPI_HarvestHittable>()){
        return IBPI_HarvestHittable::Execute_receiveHarvestHit(hitActor, damageEvent);
    }
    // Doc B01 6.1 (B01 guide BU6.5) adds the building-piece branch here.
    return false;
}
```

And in `CombatComponentWeapons.cpp`, `sweepMelee`, where the object branch fills `objectEvent`, add the one missing field so a felled tree falls away from the swing (today it is never set for an object hit):

```cpp
                objectEvent.hitLocation = hit.ImpactPoint;
                objectEvent.hitDirection = rayDirection;   // Doc B08 HD18: the direction a felled tree falls
```

### HV11.2 — Patch Doc R01 (the two tool tags)

Done in HV1.6 (Section 2 needs them). Listed here so the outside patches are all on one page.

### HV11.3 — Patch Doc B19 (`AwakenCharacter.h/.cpp`, owner Mohamed): the request component

`AwakenCharacter.h`: forward-declare `class UHarvestRequestComponent;` and add, next to the other components:

```cpp
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHarvestRequestComponent> harvestRequests;
```

`AwakenCharacter.cpp`: `#include "HarvestCorpseFramework/HarvestRequestComponent.h"` and, in the constructor after `shelter = …`:

```cpp
    harvestRequests = CreateDefaultSubobject<UHarvestRequestComponent>(TEXT("HarvestRequests"));
```

### HV11.4 — Patch Doc B19 (`CutTreesCarrierComponent.h/.cpp`)

Done in HV10.4. Listed here so the outside patches are all on one page.

### HV11.5 — Content tables

- **DT_ReasonText** (Doc R10 3.9): one row each for `Harvest.FailReason.Carried`, `Harvest.FailReason.BeingHarvested`, `Harvest.FailReason.NeedsTool` (PLACEHOLDER text: "Someone is carrying it", "Someone is harvesting it", "You need a knife or an axe").
- **String Table** (Doc R10 3.3), PLACEHOLDER keys: `Harvest.Prompt.Harvest` ("Harvest"), `Harvest.Prompt.RemoveRoot` ("Remove root"), and each profile's `displayNameKey` (`Harvest.Name.Deer`, `Harvest.Name.Bandit`, `Harvest.Name.Monster`).
- **DT_CosmeticEvents** (Doc B21): rows `Cosmetic.Event.Interaction.Harvested` and `Cosmetic.Event.World.Break` (copy the `Default` row's radius). The integration notes say this table lacks rows for other frameworks too; a missing row falls back to `Default`.
- **B18 `allowedWhileCarrying`:** do **not** add `Interaction.Harvest` or `Interaction.RemoveRoot` (HD26).

### Verify (Section 11)
Clean build after each patch. Felling (Section 9 table) now works through a real swing; the Character in PIE shows a `HarvestRequests` component; the three reason rows show readable text in the prompt.

### Handoff
Tell Mohamed about HV11.1, HV11.3 and HV11.4 (his files). HV11.2 (= HV1.6) is in Yasir's R01.

---

# SECTION 12 — Networking Summary (Doc02 19.1, 19.2, 19.6)

**Carrier (rule 1).** Corpses: none needed; each corpse is its own replicated actor (state, mesh, archetype, settled flag; movement and attachment by the engine). Trees: **`UCutTreesCarrierComponent`** on the GameState, one fast array of the cut trees (`FS_CutTreeList`, FIX-17: only the changed trees are sent), `COND_None`. Tree actors and `UHarvestSubsystem` do not replicate.

| Property | Owner | Condition |
| --- | --- | --- |
| `AHarvestableCorpseActor::meshAsset`, `archetypeTag` | corpse | `COND_InitialOnly` |
| `AHarvestableCorpseActor::corpseState`, `hasSettled` | corpse | `COND_None` |
| `AHarvestableCorpseActor::spawnServerSeconds` | corpse | `COND_InitialOnly` |
| corpse movement, attachment | engine | `corpseNetUpdateFrequency` while moving; **dormant once settled** (`corpseRestMode` `Sleep`, or `corpseLowRateHz` in the `LowRate` fallback); `AwakenNet::wakeForWrite` before every write to a settled corpse (D2, FIX-4, FIX-5); `corpseCullDistanceCm` (D3) |
| `AFallingTreeActor::meshAsset` | trunk | `COND_InitialOnly` |
| `UCutTreesCarrierComponent::cutTrees` (`FS_CutTreeList`, fast array) | GameState | `COND_None` |
| `UInteractionLockComponent` (on the corpse) | B18 | B18's own |

**Messages (rule 2).**

| Message | Delivery | Raised by |
| --- | --- | --- |
| `Harvest.CorpseSpawned` | Server only on the host, and local on every machine (one raise per machine, the host included; not raised for a corpse older than `spawnedMessageWindowSeconds`, e.g. for a late joiner) | the corpse's `BeginPlay`, from replicated state |
| `Harvest.Completed` | Server, then local to the owning player | the host for a remote player; `UHarvestRequestComponent::clientHarvestCompleted` on the owner |
| `Harvest.Tree.Changed` (PROPOSED) | Local on every machine | `applyCutTreeViews` (the host after a push, each client in the carrier's OnRep) |
| `Cosmetic.Event.Interaction.Harvested`, `Cosmetic.Event.World.Break` | Needs the cosmetic channel | the host, after the result is applied (B21) |
| listened: `Combat.Death`, `Interaction.HoldStarted`, `Interaction.HoldCancelled` | Server only (as heard here) | R03, B18 |

**Requests (rule 6).**

| Request | Checks on the host |
| --- | --- |
| The harvest hold (B18 `serverRequestInteract`) | B18's six checks (range, line of sight, state, hands, lock); then `canInteract` / `canActivate` here; the tool from the host's own held-item state |
| The root-removal hold | the same, plus the removal tool (HD19) |
| `serverRequestCarryCorpse` | R01's request gate (rate, Incapacitated), range from the **host's** eye (`carryRequestRange + rangeSlack`), the corpse's state, then everything B07's `beginCarryActor` checks |
| A felling hit | R03's own aim validation (R03 3.3); the tree only reads the weapon id of the host's damage event |

**Never saved:** corpses, harvest drops, the trunk and its pieces, chop damage, a running hold (§10, Doc00 §9, Doc02 19.7). **Saved:** the tree records (`Harvest.Trees`).

---

# SECTION 13 — Dev Tools, Tests, the Test Map, Acceptance

**Goal:** every rule of B08 can be checked by a command, an automated spec, or one scripted walk through the test map.
**Spec:** Doc B22 3.2 (dev commands, host-only where they change state), 3.4 (naming `Awaken.<Framework>.*`), 3.5 (one debug view, `Awaken.Debug.Harvest`), 3.6 (`LogAwakenHarvest`), 3.7 (the data check), 3.8 (the two-player check), 3.10 (the closing section); Doc02 19.8.
**Depends on:** Sections 0 to 12.

### Files

```
Private/HarvestCorpseFramework/DevTools/HarvestDevCommands.cpp      (new)
Private/HarvestCorpseFramework/Tests/HarvestSpec.cpp                (new)
```

### HV13.1 — Dev commands and the debug view (`HarvestDevCommands.cpp`)

| Command | What it does | Where |
| --- | --- | --- |
| `Awaken.Harvest.SpawnCorpse <archetypeTag> [weaponItemId]` | a corpse 2 m in front of player 0, with player 0's body mesh (any skeletal mesh will do) | Host |
| `Awaken.Harvest.Complete [tool\|bare]` | completes a harvest of the nearest corpse for player 0 (the held item, or the given kind) | Host |
| `Awaken.Harvest.Carry` | player 0 asks to carry the nearest corpse (the full request path, HD13) | Host |
| `Awaken.Harvest.Fell` | the nearest standing tree falls away from player 0 | Host |
| `Awaken.Harvest.RemoveRoot` | removes the root of the nearest stump | Host |
| `Awaken.Harvest.EvaluateTrees [day]` | evaluates every waiting tree up to `day` (default: R12's day now), a future day counted as if it had started. Advance days for real with `Awaken.Time.SetDay` (R12) | Host |
| `Awaken.Harvest.Dump` | every corpse (state, lifetime left, harvester, settled) and every tree record (state, stage, cut day, regrow days, postponed), plus the stub seam counters | Any |
| `Awaken.Harvest.Validate` | the content check (HD6, Doc02 19.8): duplicate profiles or tree types, yield or piece items missing from R01's catalog, and in the current level: trees with no type, and two trees with the same id (HD16) | Any |
| `Awaken.Debug.Harvest` | toggles the debug view: a text line above every corpse (state, lifetime, harvester) and every non-standing tree (state, stage) | Any |

```cpp
// Doc B22 3.2, 3.4, 3.5. The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
// Not in a Shipping build (the R12 cheat commands use the same guard).
#if !UE_BUILD_SHIPPING
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestableTreeActor.h"
#include "HarvestCorpseFramework/HarvestRequestComponent.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace HarvestDevCommands{
namespace{
    APawn* firstPawn(UWorld* world){
        return world != nullptr ? UGameplayStatics::GetPlayerPawn(world, 0) : nullptr;
    }

    bool requireHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("%s is host-only (Doc B22 3.2)"), command);
            return false;
        }
        return true;
    }

    template<typename ActorClass, typename Predicate>
    ActorClass* nearest(UWorld* world, const FVector& from, float maxDistance, Predicate accept){
        ActorClass* best = nullptr;
        float bestDistance = maxDistance;
        for(TActorIterator<ActorClass> iterator(world); iterator; ++iterator){
            const float distance = FVector::Dist(from, iterator->GetActorLocation());
            if(distance < bestDistance && accept(**iterator)){
                best = *iterator;
                bestDistance = distance;
            }
        }
        return best;
    }

    void spawnCorpseCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.SpawnCorpse")) || args.Num() < 1){
            UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Harvest.SpawnCorpse <archetypeTag> [weaponItemId]"));
            return;
        }
        const FGameplayTag tag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*args[0]), false);
        const UHarvestServices* services = UHarvestServices::get(world);
        const UDA_HarvestProfile* profile = services != nullptr ? services->findProfile(tag) : nullptr;
        APawn* pawn = firstPawn(world);
        UHarvestSubsystem* harvest = UHarvestSubsystem::get(world);
        if(profile == nullptr || pawn == nullptr || harvest == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("SpawnCorpse: no profile for %s, or no player"), *args[0]);
            return;
        }
        const ACharacter* character = Cast<ACharacter>(pawn);
        USkeletalMesh* mesh = character != nullptr && character->GetMesh() != nullptr ? character->GetMesh()->GetSkeletalMeshAsset() : nullptr;
        const FTransform transform(pawn->GetActorRotation(), pawn->GetActorLocation() + pawn->GetActorForwardVector() * 200.0f + FVector(0.0f, 0.0f, 50.0f));
        const FName weapon = args.Num() > 1 ? FName(*args[1]) : NAME_None;
        AHarvestableCorpseActor* corpse = harvest->spawnCorpse(profile, tag, mesh, transform, weapon, FVector::ZeroVector);
        UE_LOG(LogAwakenHarvest, Display, TEXT("SpawnCorpse: %s (%s)"), *GetNameSafe(corpse), *profile->GetName());
    }

    void completeCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Complete"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableCorpseActor* corpse = pawn != nullptr ? nearest<AHarvestableCorpseActor>(world, pawn->GetActorLocation(), 1000.0f, [](const AHarvestableCorpseActor&){
            return true;
        }) : nullptr;
        if(corpse == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Complete: no corpse within 10 m"));
            return;
        }
        if(args.Num() > 0){
            corpse->setToolKindOverrideForTest(args[0].Equals(TEXT("tool"), ESearchCase::IgnoreCase) ? E_HarvestToolKind::Tool : E_HarvestToolKind::BareHanded);
        }
        const FS_HarvestCompletedMessage result = corpse->completeHarvest(pawn);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Complete: %d stacks, stored %d, dropped %d, carried %d"), result.itemsGranted.Num(), result.quantityStored, result.quantityDropped, result.quantityCarried);
    }

    void carryCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Carry"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableCorpseActor* corpse = pawn != nullptr ? nearest<AHarvestableCorpseActor>(world, pawn->GetActorLocation(), 1000.0f, [](const AHarvestableCorpseActor& candidate){
            return candidate.getCorpseState() != E_CorpseState::Carried;
        }) : nullptr;
        UHarvestRequestComponent* requests = UHarvestRequestComponent::findOn(pawn);
        if(corpse == nullptr || requests == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Carry: no corpse within 10 m, or the pawn has no UHarvestRequestComponent (HV11.3)"));
            return;
        }
        const FGameplayTag reason = requests->handleCarryCorpseRequest(corpse);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Carry: %s"), reason.IsValid() ? *reason.ToString() : TEXT("accepted"));
    }

    void fellCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.Fell"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableTreeActor* tree = pawn != nullptr ? nearest<AHarvestableTreeActor>(world, pawn->GetActorLocation(), 3000.0f, [](const AHarvestableTreeActor& candidate){
            return candidate.getTreeState() == E_TreeState::Standing;
        }) : nullptr;
        if(tree == nullptr){
            UE_LOG(LogAwakenHarvest, Warning, TEXT("Fell: no standing tree within 30 m"));
            return;
        }
        tree->fell(pawn, pawn->GetActorForwardVector());
    }

    void removeRootCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.RemoveRoot"))){
            return;
        }
        APawn* pawn = firstPawn(world);
        AHarvestableTreeActor* tree = pawn != nullptr ? nearest<AHarvestableTreeActor>(world, pawn->GetActorLocation(), 3000.0f, [](const AHarvestableTreeActor& candidate){
            return candidate.getTreeState() == E_TreeState::Stump;
        }) : nullptr;
        UHarvestSubsystem* harvest = UHarvestSubsystem::get(world);
        const bool removed = tree != nullptr && harvest != nullptr && harvest->removeRoot(*tree, pawn);
        UE_LOG(LogAwakenHarvest, Display, TEXT("RemoveRoot: %s"), removed ? TEXT("removed") : TEXT("no stump within 30 m"));
    }

    void evaluateTreesCommand(const TArray<FString>& args, UWorld* world){
        if(!requireHost(world, TEXT("Awaken.Harvest.EvaluateTrees"))){
            return;
        }
        const UTimeSubsystem* time = UTimeSubsystem::get(world);
        const int64 today = time != nullptr ? time->getDaysPassed() : 0;
        const int64 now = time != nullptr ? time->getGameTime() : 0;
        const int64 day = args.Num() > 0 ? FCString::Atoi64(*args[0]) : today;
        // A day in the future is evaluated as if it had started already (dev only; R12's Awaken.Time.SetDay is the real way).
        const int64 evaluationTime = now + (day - today) * FHarvestMath::gameSecondsPerDay;
        if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(world)){
            harvest->evaluateTreesUpTo(day, evaluationTime);
            UE_LOG(LogAwakenHarvest, Display, TEXT("EvaluateTrees: up to day %lld, %d records left"), day, harvest->getTreeRecords().Num());
        }
    }

    const TCHAR* stateName(E_CorpseState state){
        switch(state){
            case E_CorpseState::Lying:
                return TEXT("Lying");
            case E_CorpseState::Harvesting:
                return TEXT("Harvesting");
            case E_CorpseState::Carried:
                return TEXT("Carried");
        }
        return TEXT("?");
    }

    const TCHAR* treeStateName(E_TreeState state){
        switch(state){
            case E_TreeState::Standing:
                return TEXT("Standing");
            case E_TreeState::Stump:
                return TEXT("Stump");
            case E_TreeState::RootRemoved:
                return TEXT("RootRemoved");
        }
        return TEXT("?");
    }

    void dumpCommand(const TArray<FString>& args, UWorld* world){
        for(TActorIterator<AHarvestableCorpseActor> iterator(world); iterator; ++iterator){
            UE_LOG(LogAwakenHarvest, Display, TEXT("corpse %s: %s, %s, life %.0f s%s, harvester %s, settled %d"), *iterator->GetName(), *iterator->getArchetypeTag().ToString(),
                   stateName(iterator->getCorpseState()), iterator->getDespawnRemainingSeconds(), iterator->isDespawnPaused() ? TEXT(" (paused)") : TEXT(""),
                   *GetNameSafe(iterator->getHarvester()), iterator->isSettled() ? 1 : 0);
        }
        if(const UHarvestSubsystem* harvest = UHarvestSubsystem::get(world)){
            for(const TPair<FGuid, FS_TreeRecord>& pair : harvest->getTreeRecords()){
                const FS_TreeRecord& record = pair.Value;
                UE_LOG(LogAwakenHarvest, Display, TEXT("tree %s (%s): %s stage %d, cut day %lld, regrow %d days, postponed %d, evaluated to day %lld"), *record.treeId.ToString(),
                       *record.treeTypeId.ToString(), treeStateName(record.state), record.stage, record.cutDay, record.regrowDays, record.postponedDays, record.lastEvaluatedDay);
            }
        }
        if(const UHarvestServices* services = UHarvestServices::get(world)){
            if(const UStubTreeRegrowthSpotQuery* spot = Cast<UStubTreeRegrowthSpotQuery>(services->getRegrowthSpotQuery())){
                UE_LOG(LogAwakenHarvest, Display, TEXT("stub spot query: %d calls (owner Doc B01)"), spot->callCount);
            }
            if(const UStubTreeRegrowthLineSink* sink = Cast<UStubTreeRegrowthLineSink>(services->getRegrowthLineSink())){
                UE_LOG(LogAwakenHarvest, Display, TEXT("stub line sink: %d calls (owner Doc B09)"), sink->callCount);
            }
        }
    }

    void validateCommand(const TArray<FString>& args, UWorld* world){
        TArray<FString> errors;
        if(const UHarvestServices* services = UHarvestServices::get(world)){
            services->validateContent(errors);
        }
        TMap<FGuid, FString> seen;
        for(TActorIterator<AHarvestableTreeActor> iterator(world); iterator; ++iterator){
            if(!iterator->getTreeId().IsValid()){
                errors.Add(FString::Printf(TEXT("tree %s has no tree type"), *iterator->GetName()));
                continue;
            }
            if(const FString* other = seen.Find(iterator->getTreeId())){
                errors.Add(FString::Printf(TEXT("trees %s and %s share the id %s: move one at least one grid cell (HD16)"), **other, *iterator->GetName(), *iterator->getTreeId().ToString()));
            }else{
                seen.Add(iterator->getTreeId(), iterator->GetName());
            }
        }
        for(const FString& error : errors){
            UE_LOG(LogAwakenHarvest, Error, TEXT("Validate: %s"), *error);
        }
        UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Harvest.Validate: %d error(s)"), errors.Num());
    }

    // ---- Debug view (Doc B22 3.5) ----
    FTimerHandle debugTimer;
    TWeakObjectPtr<UWorld> debugWorld;

    void drawDebug(){
        UWorld* world = debugWorld.Get();
        if(world == nullptr){
            return;
        }
        for(TActorIterator<AHarvestableCorpseActor> iterator(world); iterator; ++iterator){
            const FString text = FString::Printf(TEXT("%s %s %.0fs%s %s"), *iterator->getArchetypeTag().ToString(), stateName(iterator->getCorpseState()),
                                                 iterator->getDespawnRemainingSeconds(), iterator->isDespawnPaused() ? TEXT("(p)") : TEXT(""), *GetNameSafe(iterator->getHarvester()));
            DrawDebugString(world, iterator->GetActorLocation() + FVector(0.0f, 0.0f, 80.0f), text, nullptr, FColor::Yellow, 0.3f, true);
        }
        for(TActorIterator<AHarvestableTreeActor> iterator(world); iterator; ++iterator){
            if(iterator->getTreeState() != E_TreeState::Standing){
                const FString text = FString::Printf(TEXT("%s stage %d"), treeStateName(iterator->getTreeState()), iterator->getStage());
                DrawDebugString(world, iterator->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), text, nullptr, FColor::Green, 0.3f, true);
            }
        }
    }

    void debugViewCommand(const TArray<FString>& args, UWorld* world){
        if(world == nullptr){
            return;
        }
        FTimerManager& timers = world->GetTimerManager();
        if(debugWorld.Get() == world && timers.IsTimerActive(debugTimer)){
            timers.ClearTimer(debugTimer);
            debugWorld.Reset();
            UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Debug.Harvest off"));
            return;
        }
        debugWorld = world;
        timers.SetTimer(debugTimer, FTimerDelegate::CreateStatic(&drawDebug), 0.25f, true);
        UE_LOG(LogAwakenHarvest, Display, TEXT("Awaken.Debug.Harvest on"));
    }

    FAutoConsoleCommandWithWorldAndArgs cmdSpawnCorpse(TEXT("Awaken.Harvest.SpawnCorpse"), TEXT("<archetypeTag> [weaponItemId]: a corpse in front of player 0. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&spawnCorpseCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdComplete(TEXT("Awaken.Harvest.Complete"), TEXT("[tool|bare]: complete a harvest of the nearest corpse. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&completeCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdCarry(TEXT("Awaken.Harvest.Carry"), TEXT("player 0 asks to carry the nearest corpse. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&carryCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdFell(TEXT("Awaken.Harvest.Fell"), TEXT("the nearest standing tree falls. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&fellCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdRemoveRoot(TEXT("Awaken.Harvest.RemoveRoot"), TEXT("remove the root of the nearest stump. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&removeRootCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdEvaluate(TEXT("Awaken.Harvest.EvaluateTrees"), TEXT("[day]: evaluate tree regrowth up to a day. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&evaluateTreesCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdDump(TEXT("Awaken.Harvest.Dump"), TEXT("corpses, tree records, stub seams"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&dumpCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdValidate(TEXT("Awaken.Harvest.Validate"), TEXT("the Harvest content check (Doc02 19.8)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&validateCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdDebug(TEXT("Awaken.Debug.Harvest"), TEXT("toggle the Harvest debug view (Doc B22 3.5)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&debugViewCommand));
}
}

#endif
```

> `Awaken.Harvest.Complete tool|bare` uses the corpse's test override: it is a dev shortcut, not a gameplay path. The real path is the hold.

### HV13.2 — Log lines (Doc B22 3.6)

Every state change writes one `LogAwakenHarvest` line with the machine role: corpse spawned / settled / despawned, hold started / ended / cancelled by a switch, harvest complete (with the three counts), carry accepted / refused, tree felled, trunk broken (count and item), tree cut (day, regrow days), stage reached, postponed (with the blocker), root removed, stands again, records restored. Verbose: no profile for a victim, a non-felling hit, chop progress.

### HV13.3 — What the tier-2 spec covers

| `It` block | B08 rule |
| --- | --- |
| Death → corpse, profile parent walk, no source, a player victim | §2, 1.2, A87, A110, HD3, HD6 |
| Tool and bare-handed yields with rounding | 3.2, A93, A98, HD10 |
| A full bag drops the surplus; the corpse is destroyed | A89, Doc02 19.5 |
| The Bandit's weapon | 3.1, HD9 |
| First request wins; the lifetime pauses during a hold and resumes after | A106 S3-F17, S3-F18, HD11, HD14 |
| Carry: refused mid-harvest, accepted, not harvestable while carried, an ordinary corpse when dropped | 3.2, 3.4, A93, HD13, HD25 |
| Regrowth: stages by day, postponed while blocked, the rope sink, standing again | 3.5, A106 S3-F20, HD20, HD21, HD24 |
| A removed root never regrows | 3.5, HD19 |
| Save round trip; an unknown tree type is skipped | 3.6, HD23, Doc R13 3.11 |

### HV13.4 — `HarvestSpec.cpp`

```cpp
// Doc B08 guide HV13.4: the automation specs of the Harvest & Corpse framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "StructUtils/InstancedStruct.h"

namespace HarvestSpecHelpers{
    UDA_HarvestProfile* makeDeerProfile(const FGameplayTag& tag){
        UDA_HarvestProfile* profile = NewObject<UDA_HarvestProfile>(GetTransientPackage());
        profile->archetypeTag = tag;
        FS_HarvestYieldEntry meat;
        meat.itemId = TEXT("RawMeat");
        meat.quantity = 2;
        FS_HarvestYieldEntry hide;
        hide.itemId = TEXT("Hide");
        hide.quantity = 1;
        profile->yieldEntries = {meat, hide};
        profile->toolYieldMultiplier = 1.0f;
        profile->bareHandedYieldMultiplier = 0.5f;
        profile->despawnSeconds = 600.0f;
        profile->carrySlotCost = 2;
        return profile;
    }

    UDA_TreeType* makePineType(){
        UDA_TreeType* type = NewObject<UDA_TreeType>(GetTransientPackage());
        type->treeTypeId = TEXT("TestPine");
        type->growthStageMeshes.SetNum(2);   // 3 stages: two growth meshes and the standing tree
        type->regrowMinDays = 12;
        type->regrowMaxDays = 12;
        return type;
    }

    AActor* makeVictim(UWorld* world, const FGameplayTag& tag, FName weaponItemId = NAME_None){
        AActor* victim = world->SpawnActor<AActor>();
        UHarvestSourceComponent* source = NewObject<UHarvestSourceComponent>(victim);
        source->archetypeTag = tag;
        source->carriedWeaponItemId = weaponItemId;
        source->RegisterComponent();
        return victim;
    }

    int32 bagQuantity(AInventoryTestPlayerState* player, FName itemId){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        const UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        return bag != nullptr ? bag->getTotalQuantity(itemId) : -1;
    }
}

using namespace HarvestSpecHelpers;

BEGIN_DEFINE_SPEC(FHarvestSpec, "Awaken.Harvest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UHarvestSubsystem* harvest = nullptr;
    UHarvestServices* services = nullptr;
    FGameplayTag deerTag;
END_DEFINE_SPEC(FHarvestSpec)

void FHarvestSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        harvest = UHarvestSubsystem::get(fixture->world());
        services = UHarvestServices::get(fixture->world());
        deerTag = T_Harvest_Archetype_Animal_Deer;
        services->resetForTest();   // only what this test registers (the fixture has its own game instance)
        services->registerProfile(makeDeerProfile(deerTag));
        fixture->addStackable(TEXT("RawMeat"), 20);
        fixture->addStackable(TEXT("Hide"), 20);
        fixture->addStackable(TEXT("Cloth"), 20);
        fixture->addInstanced(TEXT("Spear"), 5, 100.0f);
    });
    AfterEach([this](){
        harvest = nullptr;
        services = nullptr;
        fixture.Reset();
    });

    Describe("Corpses", [this](){
        It("spawn from a death, by tag, and never for a player or without a profile", [this](){
            TestNotNull(TEXT("the world has the subsystem"), harvest);
            AActor* victim = makeVictim(fixture->world(), deerTag);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(victim, nullptr);
            TestNotNull(TEXT("a deer gives a corpse (A87)"), corpse);
            TestEqual(TEXT("its archetype"), corpse != nullptr ? corpse->getArchetypeTag() : FGameplayTag(), deerTag);
            TestTrue(TEXT("the victim is hidden until it is destroyed next tick (HD4)"), victim->IsHidden());

            TestNull(TEXT("no source component, no corpse (HD3)"), harvest->handleDeath(fixture->world()->SpawnActor<AActor>(), nullptr));
            TestNull(TEXT("a tag with no profile, no corpse"), harvest->handleDeath(makeVictim(fixture->world(), T_Harvest_Archetype_Monster), nullptr));

            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* playerBody = fixture->makeCharacterFor(player);
            UHarvestSourceComponent* source = NewObject<UHarvestSourceComponent>(playerBody);
            source->archetypeTag = deerTag;
            source->RegisterComponent();
            TestNull(TEXT("a dead player is never a corpse (A110)"), harvest->handleDeath(playerBody, nullptr));

            // HD6: a family profile serves its children.
            services->resetForTest();
            services->registerProfile(makeDeerProfile(T_Harvest_Archetype_Animal));
            TestNotNull(TEXT("Animal.Deer falls back to Animal"), services->findProfile(deerTag));
        });

        It("gives the deterministic yield, with a tool or bare-handed (3.2, A98)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);

            AHarvestableCorpseActor* withTool = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            withTool->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            const FS_HarvestCompletedMessage toolResult = withTool->completeHarvest(body);
            TestEqual(TEXT("tool: 2 meat"), bagQuantity(player, TEXT("RawMeat")), 2);
            TestEqual(TEXT("tool: 1 hide"), bagQuantity(player, TEXT("Hide")), 1);
            TestTrue(TEXT("the corpse is destroyed (3.2)"), !IsValid(withTool) || withTool->IsActorBeingDestroyed());
            TestEqual(TEXT("the message names the tool"), toolResult.toolKind, E_HarvestToolKind::Tool);

            AHarvestableCorpseActor* bare = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            bare->setToolKindOverrideForTest(E_HarvestToolKind::BareHanded);
            bare->completeHarvest(body);
            TestEqual(TEXT("bare: +1 meat (2 x 0.5)"), bagQuantity(player, TEXT("RawMeat")), 3);
            TestEqual(TEXT("bare: +1 hide (minimum 1)"), bagQuantity(player, TEXT("Hide")), 2);
        });

        It("drops the surplus of a full bag and gives a Bandit's weapon whole (A89, HD9)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);
            // RawMeat's limit is 20 (BeforeEach): fill the bag to 19, so one of the two meats fits.
            FS_ItemStack filler;
            filler.itemId = TEXT("RawMeat");
            filler.quantity = 19;
            UBFL_Inventory::grantOrDrop(player, filler);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            corpse->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            const FS_HarvestCompletedMessage result = corpse->completeHarvest(body);
            TestEqual(TEXT("the bag is full at 20"), bagQuantity(player, TEXT("RawMeat")), 20);
            TestTrue(TEXT("one meat stored (and the hide)"), result.quantityStored >= 1);
            TestEqual(TEXT("the other meat is dropped, never destroyed"), result.quantityDropped, 1);

            UDA_HarvestProfile* bandit = NewObject<UDA_HarvestProfile>(GetTransientPackage());
            bandit->archetypeTag = T_Harvest_Archetype_Human_Bandit;
            FS_HarvestYieldEntry cloth;
            cloth.itemId = TEXT("Cloth");
            bandit->yieldEntries = {cloth};
            bandit->includesCarriedWeapon = true;
            services->registerProfile(bandit);
            AHarvestableCorpseActor* banditCorpse = harvest->handleDeath(makeVictim(fixture->world(), T_Harvest_Archetype_Human_Bandit, TEXT("Spear")), nullptr);
            banditCorpse->setToolKindOverrideForTest(E_HarvestToolKind::BareHanded);
            const FS_HarvestCompletedMessage banditResult = banditCorpse->completeHarvest(body);
            TestEqual(TEXT("cloth + the weapon"), banditResult.itemsGranted.Num(), 2);
            TestEqual(TEXT("the weapon is quantity 1 even bare-handed"), banditResult.itemsGranted.IsValidIndex(1) ? banditResult.itemsGranted[1].quantity : -1, 1);
        });

        It("lets the first harvester win and pauses the lifetime only while a hold runs (A106 S3-F17, S3-F18)", [this](){
            AInventoryTestPlayerState* first = fixture->makePlayer();
            AActor* firstBody = fixture->makeCharacterFor(first);
            AActor* secondBody = fixture->makeCharacterFor(fixture->makePlayer());
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            TestTrue(TEXT("the lifetime runs"), !corpse->isDespawnPaused() && corpse->getDespawnRemainingSeconds() > 0.0f);

            corpse->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            corpse->beginHarvestInteraction(firstBody);
            TestEqual(TEXT("harvesting"), corpse->getCorpseState(), E_CorpseState::Harvesting);
            TestTrue(TEXT("paused during the hold (3.4)"), corpse->isDespawnPaused());
            FGameplayTag reason;
            TestFalse(TEXT("a second harvester is refused"), IBPI_Interactable::Execute_canInteract(corpse, secondBody, reason));
            TestEqual(TEXT("… as in use"), reason, FGameplayTag(T_Interaction_FailReason_InUse));
            TestEqual(TEXT("a carry is refused mid-harvest (HD25)"), corpse->beginCarryCorpse(secondBody).failReason, FGameplayTag(T_Harvest_FailReason_BeingHarvested));

            corpse->endHarvestInteraction(firstBody);
            TestEqual(TEXT("lying again"), corpse->getCorpseState(), E_CorpseState::Lying);
            TestFalse(TEXT("the lifetime resumes"), corpse->isDespawnPaused());
            TestEqual(TEXT("no yield from a cancelled hold"), bagQuantity(first, TEXT("RawMeat")), 0);
        });

        It("is carried as a Heavy actor and is an ordinary corpse when dropped (3.2, A93)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            const FS_CarryBeginResult begin = corpse->beginCarryCorpse(body);
            TestTrue(TEXT("accepted"), begin.succeeded());
            TestEqual(TEXT("carried"), corpse->getCorpseState(), E_CorpseState::Carried);
            TestTrue(TEXT("lifetime paused"), corpse->isDespawnPaused());
            FGameplayTag reason;
            TestFalse(TEXT("not harvestable while carried"), IBPI_Interactable::Execute_canInteract(corpse, body, reason));
            TestEqual(TEXT("… because it is carried"), reason, FGameplayTag(T_Harvest_FailReason_Carried));
            TestEqual(TEXT("not carryable twice"), IBPI_CarryableActor::Execute_getCarrySlotCost(corpse), 0);

            UCarryComponent* carry = UCarryComponent::findOn(body);
            const FS_CarryEndResult end = carry != nullptr ? carry->endCarry(begin.slotIndex, E_EndCarryReason::Dropped) : FS_CarryEndResult();
            TestTrue(TEXT("dropped"), end.succeeded());
            TestEqual(TEXT("lying where it was put down"), corpse->getCorpseState(), E_CorpseState::Lying);
            TestFalse(TEXT("its lifetime runs again"), corpse->isDespawnPaused());
        });
    });

    Describe("Trees", [this](){
        BeforeEach([this](){
            services->registerTreeType(makePineType());
            harvest->setRegrowSeedForTest(7);
        });

        It("regrows by stages, waits while the spot is blocked, removes ropes and stands again (3.5)", [this](){
            UStubTreeRegrowthSpotQuery* spot = Cast<UStubTreeRegrowthSpotQuery>(services->getRegrowthSpotQuery());
            UStubTreeRegrowthLineSink* sink = Cast<UStubTreeRegrowthLineSink>(services->getRegrowthLineSink());
            TestNotNull(TEXT("stub spot query registered"), spot);
            TestNotNull(TEXT("stub line sink registered"), sink);
            if(spot == nullptr || sink == nullptr){
                return;
            }
            spot->forcedAnswer = 0;
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(500.0f, 0.0f, 0.0f), 50.0f);
            // Cut at game time 0, day 0: day d is evaluated at d x 86400, so the counted days equal d.
            FS_TreeRecord& record = harvest->addCutRecord(id, TEXT("TestPine"), FVector(500.0f, 0.0f, 0.0f), 0.0f, 0, 0);
            TestEqual(TEXT("rolled once at the cut: 12 days (min = max)"), record.regrowDays, 12);

            harvest->evaluateTreesUpTo(3, 3 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("day 3: a stump"), harvest->findTreeRecord(id)->stage, 0);
            harvest->evaluateTreesUpTo(4, 4 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("day 4: stage 1"), harvest->findTreeRecord(id)->stage, 1);
            TestEqual(TEXT("the rope sink was asked once"), sink->callCount, 1);

            spot->forcedAnswer = 1;
            harvest->evaluateTreesUpTo(9, 9 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("blocked: still stage 1"), harvest->findTreeRecord(id)->stage, 1);
            TestEqual(TEXT("blocked on days 8 and 9: two days postponed"), harvest->findTreeRecord(id)->postponedDays, 2);

            spot->forcedAnswer = 0;
            harvest->evaluateTreesUpTo(10, 10 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("free again: stage 2 (counted day 8)"), harvest->findTreeRecord(id)->stage, 2);
            harvest->evaluateTreesUpTo(14, 14 * FHarvestMath::gameSecondsPerDay);
            TestNull(TEXT("day 14 (12 counted): standing, no record (3.6)"), harvest->findTreeRecord(id));
            TestEqual(TEXT("the sink was asked at every step"), sink->callCount, 3);
        });

        It("never regrows a tree whose root was removed (3.5)", [this](){
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(900.0f, 0.0f, 0.0f), 50.0f);
            harvest->addCutRecord(id, TEXT("TestPine"), FVector(900.0f, 0.0f, 0.0f), 0.0f, 0, 0);
            TestTrue(TEXT("removed"), harvest->removeRootById(id, nullptr));
            harvest->evaluateTreesUpTo(40, 40 * FHarvestMath::gameSecondsPerDay);
            const FS_TreeRecord* record = harvest->findTreeRecord(id);
            TestNotNull(TEXT("the record stays"), record);
            TestEqual(TEXT("RootRemoved"), record != nullptr ? record->state : E_TreeState::Standing, E_TreeState::RootRemoved);
            TestFalse(TEXT("a second removal does nothing"), harvest->removeRootById(id, nullptr));
        });

        It("keeps cut trees through a save and skips an unknown tree type (3.6, Doc R13 3.11)", [this](){
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(0.0f, 700.0f, 0.0f), 50.0f);
            FS_TreeRecord& record = harvest->addCutRecord(id, TEXT("TestPine"), FVector(0.0f, 700.0f, 0.0f), 30.0f, 123456, 3);
            record.stage = 1;
            record.postponedDays = 2;
            harvest->addCutRecord(FGuid::NewGuid(), TEXT("NoSuchTree"), FVector::ZeroVector, 0.0f, 0, 0);

            FInstancedStruct snapshot;
            TestTrue(TEXT("a snapshot"), IBPI_SaveParticipant::Execute_getSnapshotForSave(harvest, snapshot));
            TestEqual(TEXT("key"), IBPI_SaveParticipant::Execute_getSaveKey(harvest), FName(TEXT("Harvest.Trees")));
            TestTrue(TEXT("restored"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(harvest, snapshot, 1));

            const FS_TreeRecord* restored = harvest->findTreeRecord(id);
            TestNotNull(TEXT("the pine is back"), restored);
            if(restored != nullptr){
                TestEqual(TEXT("cut time kept (A93 EX6)"), restored->cutGameTime, static_cast<int64>(123456));
                TestEqual(TEXT("cut day kept"), restored->cutDay, static_cast<int64>(3));
                TestEqual(TEXT("regrow days kept, not re-rolled (S3-F20)"), restored->regrowDays, 12);
                TestEqual(TEXT("stage kept"), restored->stage, 1);
                TestEqual(TEXT("postponed kept"), restored->postponedDays, 2);
            }
            TestEqual(TEXT("the unknown type was skipped"), harvest->getTreeRecords().Num(), 1);
        });
    });
}

#endif
```

> The restore test logs one `Warning` for the unknown type; that is expected and does not fail the spec (only errors do). If your automation settings treat warnings as failures, add `AddExpectedError(TEXT("unknown tree type"), EAutomationExpectedErrorFlags::Contains, 1);` at the start of that `It`.

### HV13.5 — The test map

Use `TestMap_Inventory`. Add: one enemy Blueprint `BP_TestDeer` (any `ACharacter` with a skeletal mesh, an R03 `UCombatComponent` and a `UHarvestSourceComponent` with `archetypeTag = Harvest.Archetype.Animal.Deer`), one `BP_TestBandit` (`Harvest.Archetype.Human.Bandit`, `carriedWeaponItemId = Spear`), and three `BP_Tree_Pine` at least 2 m apart. Put a `DA_Item_Knife` in the starting kit or give it with R01's dev command.

### HV13.6 — Offline acceptance (standalone `-game`, read the log)

1. `Awaken.Harvest.Validate` → `0 error(s)`.
2. Kill `BP_TestDeer` (R03's dev command or the Axe) → `died … corpse … with profile DA_HarvestProfile_Deer`; the body falls and later `settled`.
3. Hold E on it with the knife → after 4 s: `harvest … complete (tool): 2 stacks`; the bag has 2 RawMeat, 1 Hide; the corpse is gone.
4. Spawn another (`Awaken.Harvest.SpawnCorpse Harvest.Archetype.Animal.Deer`), hold E bare-handed → 8 s, 1 RawMeat, 1 Hide.
5. Spawn one, start holding with the knife, switch to an empty hand → `cancelled: … switched the held item`; no yield.
6. Spawn one, `Awaken.Harvest.Carry` → `accepted`; walk 20 m; drop (B07) → it settles there; `Awaken.Harvest.Dump` shows it `Lying` and its lifetime running again.
7. Kill `BP_TestBandit` and harvest it → Cloth + a Spear.
8. Fill the bag with RawMeat to its limit, harvest a deer → the meat lies on the ground beside you (`dropped 2`).
9. Spawn a corpse and wait `despawnSeconds` (set the test profile to 30 s) → `despawned (lifetime over)`.
10. Chop a pine with the StarterAxe → `felled`, the trunk falls, `broke into 4 x Log`; pick a log up (hands).
11. `Awaken.Time.SetDay <today + 4>`, then `Awaken.Harvest.EvaluateTrees` → stage 1; stand on the stump and advance to the next stage day (4 days later for a 12-day tree) → `postponed`; step off, advance one day → it grows on.
12. Save (R13), quit, reload → the stump keeps its stage; the logs from step 10 are gone.
13. Remove the root of another stump with the knife; advance 20 days → it never grows.

### HV13.7 — The two-player check (Doc B22 3.8; listen server + 1 client, then a late joiner)

1. The client kills a deer: both see the corpse fall; `Harvest.CorpseSpawned` is raised once on each machine.
2. The client harvests: only the client's log shows `Harvest.Completed` locally (the host shows its server line); the client's bag changes.
3. Both press E on one corpse at the same moment: one hold runs, the other gets the `InUse` reason line.
4. The host carries a corpse: the client sees it in the host's hands, then lying where it was dropped, at the same place on both screens after it settles.
5. The client fells a tree: both see the trunk fall and the logs appear; a late joiner sees the stump at once (the carrier's initial replication).
6. The client disconnects mid-harvest: the hold is cancelled on the host (B18 `Disconnected`), the corpse is free, its lifetime runs.

Record each row as done or open in the status file.

### HV13.8 — Stub register (what to delete, and when)

| Stub | File | Owner | Delete when |
| --- | --- | --- | --- |
| `UStubTreeRegrowthSpotQuery` | `Stubs/HarvestStubs.*` | Doc B01 | B01 registers `IBPI_TreeRegrowthSpotQuery` from its records. Keep the stub for the spec (`forcedAnswer`) |
| `UStubTreeRegrowthLineSink` | `Stubs/HarvestStubs.*` | Doc B09 | B09 registers its transport subsystem as `IBPI_TreeRegrowthLineSink`. Keep for the spec |
| `setToolKindOverrideForTest` | corpse actor | — | never in gameplay; only the dev command and the spec call it |

### Verify (Section 13)
- `Awaken.Harvest` green: the spec's 8 `It` blocks plus the 4 `Awaken.Harvest.Math` tests (12 in total, one filter); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13).
- HV13.6 steps 1–13 verified from the log; HV13.7 done or recorded as open.

### Handoff notes for teammates

| Owner | What |
| --- | --- |
| **B01** | Register `IBPI_TreeRegrowthSpotQuery` (pieces, build sites, containers from the records); the cut line of 3.10 works on the `Log` pieces a felled tree drops; keep the BU6.5 branch of `routeHitToObject` after Harvest's |
| **B09** | Register `IBPI_TreeRegrowthLineSink` → `destroyLinesTouchingBox` (TD18) |
| **B12 / R16 / R14** | Put `UHarvestSourceComponent` on harvestable NPCs and fill `archetypeTag` / `carriedWeaponItemId`; set `removeVictimOnCorpse = false` if your own death flow removes the actor |
| **B17 / R04** | The "carry body" input → `UHarvestRequestComponent::requestCarryCorpse`; the item popup on `Harvest.Completed`; the three reason lines |
| **R07** | A harvest montage on `Interaction.HoldStarted` with `Interaction.Harvest`; a root-removal montage with `Interaction.RemoveRoot` |
| **R09 / R15** | Sounds and effects on `Harvest.CorpseSpawned`, `Harvest.Tree.Changed`, `Cosmetic.Event.Interaction.Harvested`, `Cosmetic.Event.World.Break` |
| **R10** | The String Table keys and the reason rows of HV11.5 |
| **R13 / B06** | `Harvest.Trees` in the World participant list |
| **R03 (Mohamed)** | Accept the HV11.1 patch |
| **B19 (Mohamed)** | Accept HV11.3 (the component) and HV10.4 (the carrier) |
| **B02** | Nothing: a dead player is ignored here (A110) |

### HV13.9 — Final review: every confirmed B08 rule maps to a task

| B08 rule | Task |
| --- | --- |
| §0.2 corpse spawn on enemy death | HV6.2 `handleDeath` |
| 3.1 deterministic table, no rolls | HV2.1, HV3.2 `buildYield` |
| 3.2 two modes | HV7 (in place), HV8 (carry) |
| 3.2 tool full / bare reduced, never blocked | HV2.1 pairs, HV7.1 `readToolKind` |
| 3.2 rounding per entry, halves up, min 1 (A93, A98) | HV3.2 `scaleQuantity`, HV3.3 |
| 3.2 first request wins (A106 S3-F18) | HD11, HV7.1 |
| 3.2 Item.Tool.Harvest; tool read at start; switching cancels; success at completion (A106 S3-F19) | HV1.6, HV7.1 |
| 3.2 carried corpse Heavy, dropped = ordinary, not harvestable while carried (A93) | HV2.1 `carrySlotCost`, HV8.2 |
| 3.3 archetype branching is data | HV2.4 `findProfile`, HV4.1 |
| 3.4 per-profile lifetime, paused while carried or harvested; hold cancelled on Downed/death/disconnect/moving away; timer resumes (A106 S3-F17, S3-F18) | HV5.2, HV7 table, HV8.2 |
| 3.5 root left; root removed → never back | HV9.2, HV10.2 `removeRootById` |
| 3.5 10–12 days, stages, rolled once, absolute time (A93 EX6, A106 S3-F20) | HV3.2, HV10.2 |
| 3.5 cut trees and their stage persist; the wood does not | HV10.2 save; HV9.4 loose pieces |
| 3.5 physics felling; 4–5 pieces, data | HV9.2 `fell`, HV9.4 |
| 3.5 regrowth postponed while occupied, retried daily, pieces never destroyed; a growing tree destroys a rope | HV10.2 `evaluateRecordForDay`, HD21 |
| 3.6 the tree record, the registry, the World save, stream-out/in, no tick | HV10 |
| A102 ST-12 the tree id from type + grid | HV3.2 `makeTreeId`, HV9.2 |
| A103 S4-F01 heavy yields never in the bag | HD28 (R01 `grantOrDrop`), HV9.4 |
| A89 GrantOrDrop; the two cosmetic events | HV7.1, HV9.4 |
| A107 S5-F21 the host simulates the ragdoll | HV5.2, HD5 |
| A110 a dead player's ragdoll is not harvestable | HV6.2 |
| §8 messages and their delivery | HV5.2, HV7.1, HV10.2, Section 12 |
| §9 server-authoritative | Section 12 |
| §10 corpses and drops not saved | Section 12 (nothing written) |
| Round 4: carry and harvest separate; no station processing | HV8.2 note |

### The closing section every guide must carry (Doc B22 3.10)

- **What was not verified here:** nothing in this guide was compiled or run; the two-player rows of HV13.7 need a real listen server + client; the ragdoll's look on a client (HD5) needs eyes, not a log.
- **What depends on frameworks that are empty today:** the regrowth spot check is a world overlap until B01 exists; no rope is ever removed until B09 exists; no NPC sets an archetype until B12/R16 exist (test Blueprints do).
- **What a later change must keep:** `treeIdGridCm` is frozen before the first save format ships; the save key `Harvest.Trees` and the values of `E_TreeState` are never renamed or reordered.

---

# Appendix A — Files (Doc02 §20.3 layout)

```
Public/HarvestCorpseFramework/
    00Enums/E_HarvestCorpseFramework.h                 HV1.1
    01Structs/S_HarvestCorpseFramework.h               HV1.2   (was empty)
    02Tags/T_HarvestCorpseFramework.h                  HV1.3   (was empty)
    03Interfaces/BPI_HarvestHittable.h                 HV1.4
    03Interfaces/BPI_TreeRegrowthSpotQuery.h           HV1.4
    03Interfaces/BPI_TreeRegrowthLineSink.h            HV1.4
    04Delegates/                                       (empty: no delegate in this framework)
    DA_HarvestProfile.h                                HV2.1   (was empty)
    DA_TreeType.h                                      HV2.2
    FallingTreeActor.h                                 HV9.3
    HarvestableCorpseActor.h                           HV5.1   (was empty)
    HarvestableTreeActor.h                             HV9.1
    HarvestLog.h                                       HV0.2
    HarvestMath.h                                      HV3.1
    HarvestRequestComponent.h                          HV8.1
    HarvestServices.h                                  HV2.4
    HarvestSourceComponent.h                           HV4.1
    HarvestSubsystem.h                                 HV6.1, HV9.5, HV10.1
    UHarvestSettings.h                                 HV0.3
Private/HarvestCorpseFramework/
    02Tags/T_HarvestCorpseFramework.cpp                HV1.3   (was empty)
    DevTools/HarvestDevCommands.cpp                    HV13.1
    Stubs/HarvestStubs.h/.cpp                          HV1.5
    Tests/HarvestMathTests.cpp                         HV3.3
    Tests/HarvestSpec.cpp                              HV13.4
    DA_HarvestProfile.cpp                              HV2.1
    DA_TreeType.cpp                                    HV2.2
    FallingTreeActor.cpp                               HV9.4
    HarvestableCorpseActor.cpp                         HV5.2   (was empty)
    HarvestableCorpseHarvest.cpp                       HV7.1
    HarvestableCorpseCarry.cpp                         HV8.2
    HarvestableTreeActor.cpp                           HV9.2
    HarvestLog.cpp                                     HV0.2
    HarvestMath.cpp                                    HV3.2
    HarvestRequestComponent.cpp                        HV8.1
    HarvestServices.cpp                                HV2.4
    HarvestSourceComponent.cpp                         HV4.1
    HarvestSubsystem.cpp                               HV6.2
    HarvestSubsystemTrees.cpp                          HV10.2
    UHarvestSettings.cpp                               HV0.3
Outside Harvest (patches, HV11):
    Private/CombatFramework/CombatComponent.cpp                              HV11.1 (R03)
    Public|Private/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.*  HV1.6 (R01)
    Public|Private/GameFrameworkClassTable/AwakenCharacter.*                 HV11.3 (B19)
    Public|Private/GameFrameworkClassTable/CutTreesCarrierComponent.*        HV10.4 (B19)
    Config/DefaultGame.ini                                                   HV2.3
Content:
    /Game/Awaken/Items/DA_Item_Hide, DA_Item_Cloth, DA_Item_Knife            HV2.5
    /Game/Awaken/Harvest/Profiles/DA_HarvestProfile_Deer, _Bandit, _Monster  HV2.5
    /Game/Awaken/Harvest/Trees/DA_TreeType_Pine, BP_Tree_Pine                HV2.5, HV9.6
```

The spec's §13 asked for `AHarvestableCorpseActor.h/.cpp` (done; the project's empty files are named without the `A`), `S_HarvestYieldEntry.h` (it lives in the framework's one struct file, Doc02 §20.3), `DA_HarvestProfile.h` plus one instance per archetype (done), and the tag registration (done).

# Appendix B — Tags and data fields to register

| Tag | Owner | Where |
| --- | --- | --- |
| `Harvest.Archetype` + `.Human`, `.Human.Bandit`, `.Animal`, `.Animal.Deer`, `.Monster` | B08 | HV1.3 (leaves are content: add more freely) |
| `Harvest.CorpseSpawned`, `Harvest.Completed`, `Harvest.Tree.Changed` (PROPOSED) | B08 | HV1.3 |
| `Harvest.FailReason.Carried`, `.BeingHarvested`, `.NeedsTool` | B08 | HV1.3 |
| `Interaction.Harvest`, `Interaction.RemoveRoot` (PROPOSED) | B08 | HV1.3 |
| `Item.Tool.Harvest` (PROPOSED name in B08 3.2), `Item.Tool.Fell` (PROPOSED, HD17) | R01 | HV1.6 |
| Used, not declared: `Combat.Death`, `Interaction.HoldStarted` / `HoldCancelled`, `Interaction.FailReason.InUse` / `NotAllowedInState` / `HandsFull`, `Carry.FailReason.NotCarryable`, `Inventory.FailReason.*`, `Cosmetic.Event.Interaction.Harvested`, `Cosmetic.Event.World.Break` | R03, B18, B07, R01, B21 | — |

Asset types: `HarvestProfile`, `TreeType` (HV2.3). Save key: `Harvest.Trees` (version 1). DT_ReasonText rows: the three `Harvest.FailReason.*`. String Table keys (PLACEHOLDER): `Harvest.Prompt.Harvest`, `Harvest.Prompt.RemoveRoot`, `Harvest.Name.*`. DT_CosmeticEvents rows: `Cosmetic.Event.Interaction.Harvested`, `Cosmetic.Event.World.Break`.

# Appendix C — Open points

**Questions for the designer (each has a working default in the guide):**

1. HD1 — §2 says "no subsystem"; 3.6 needs a tree registry. The guide has one host subsystem that keeps **no** corpse list. Confirm.
2. HD4 — the corpse falls from the victim's transform; the exact pose at the moment of death is not copied in version one. Is that acceptable for now?
3. HD7 — the spec lists `HarvestDuration` next to the two pairs; the guide drops it (`toolDuration` is the full-speed time). Confirm.
4. HD8 — `Item.Tool.Harvest` (the spec's PROPOSED name) on the knife and the Axe. Confirm the name and the list of tools.
5. HD9 — a Bandit's weapon is always given whole (quantity 1), also bare-handed, as a fresh item (its wear is not known). Confirm.
6. HD11 — "refused as in use" uses Interaction's existing `Interaction.FailReason.InUse`, not a new `Harvest.FailReason.InUse`. Confirm.
7. HD12 — `Harvest.CorpseSpawned` is delivered from the corpse's own replication instead of the cosmetic channel, because the cosmetic event cannot carry the archetype. Confirm, or should B21's event get a fifth field (Doc02 19.2 gap G4)?
8. HD13 — carrying a body is a separate input (not E). Which key? (B17/R04.)
9. HD14 — corpse lifetimes are real seconds (PROPOSED 600 s, a monster 1800 s). Confirm the numbers.
10. HD17 — felling needs a separate tag `Item.Tool.Fell` (the Axe); a knife cannot fell a tree. Confirm. And chop damage is not saved: a half-chopped tree is whole after a reload. Confirm.
11. HD18 — a felled tree gives **4 Logs** (`pieceItemId`, `pieceCount` per tree type), laid along the trunk when it comes to rest. Or should it give one `Trunk` that the player cuts with the cut line (B01 3.10)?
12. HD19 — removing a root is a hold with a knife or an axe, gives nothing, and is allowed while the tree is still regrowing. Confirm.
13. HD20 — "regrows … after about 10 to 12 in-game days" is read as **fully grown after 10–12 days**, with the stages in between (3 stages: a sapling at about a third). Or does regrowth **start** after 10–12 days?
14. HD21 — while the spot is blocked, the regrowth waits a day and tries again; the days it waited do not count. Confirm (the alternative is to keep counting and only delay the visible step).
15. HD21 — a loose log or a corpse lying on the stump does not block regrowth (the spec lists pieces, build sites, containers and characters). Confirm.
16. HD27 — difficulty and enemy-condition modifiers are not built (3.1 "later").
16a. HD5 — a carried corpse has physics off and no animation, so it shows its mesh's reference pose (a T-pose) in the hands. Should R07 give carried bodies a carry pose (an anim instance or a pose snapshot taken at pick-up)?
16b. HD18 — the wood count scales with the placed tree's height (Z scale) from `pieceCount` at scale 1. Confirm, or should each tree type list counts per height band?
17. 3.6 — the fallen trunk and logs when their area streams out are not decided (Doc02 18.1). Today they are spawned actors and simply stay.
18. Ambiguity Log — a carried corpse is never processed at a station (round 4). Confirmed; nothing built.

**Handoffs to other owners:** see the table in HV13 ("Handoff notes for teammates").

# Appendix D — Definition of done

- Clean Editor Development build, no new warnings; whole-module unity stress build clean (`-StressTestUnity -DisableAdaptiveUnity`).
- `Awaken.Harvest` 12/12 green (spec 8/8 plus Math 4/4); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13).
- `Awaken.Harvest.Validate` = 0 errors on the content and the test map; *Data Validation* on `/Game/Awaken/Harvest` = 0 errors.
- HV13.6 steps 1–13 verified from the log; HV13.7 done or recorded as open.
- Doc02 §20.7 checklist: no PascalCase project names, no `b` prefixes, `E_/FS_/BPI_/FD_/T_` everywhere, braces per 20.4, the 00Enums–04Delegates layout with one file per category, every Unreal-forced name listed in 0.1.
- After finishing (the project's framework routine): add the **Doc B08 Harvest & Corpse** section to `Implementation Guide/IMPLEMENTATION_STATUS.md` (sections table HV0–HV13, deviations, open/handoffs, build/test log, imported FAB assets — same format as R01/R05/B07/R02), run `graphify update .`, then commit and push to `yasir`.
