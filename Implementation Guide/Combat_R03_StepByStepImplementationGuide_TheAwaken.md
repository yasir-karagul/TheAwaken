# Combat Framework (Doc R03): UE 5.8 Step-by-Step Implementation Guide v1.4

> ## PROGRESS LOG: where the project stopped (Dec 19, 2026). Read this first when resuming.
>
> **One-line state:** all Combat **C++ is written** (steps 1 to 6 code, compile points 1 to 6, reported finished by the project owner, not verified by a build here). The **Combat data assets are made and assigned** (Step 2.3 and 2.4). **Every other Editor step is NOT done yet.** The owner started Combat before the other frameworks, and has so far done editor work **only for Combat and the UI framework**. Editor work for Inventory, Equipment, Stats, Ability, Camera, Cosmetic, Character, Game Flow and the rest has **not** been done, and several Combat checks depend on it.
>
> **Verified in `TheAwaken.zip` (Dec 19):** every Combat file this guide lists exists in the project (no file missing); the edits of Step 1.2 (`T_DamageType_Illness` moved), 1.3 (seven cosmetic leaves), 4.3a (`explosionRadius`), 5.1 (`GA_WeaponCharge`), 5.2 (`combat->bindInput`) and 5.2a (`Swing` branch in `AwakenAnimInstance`) are all present.
>
> | Step | What | State |
> |---|---|---|
> | 1.1 to 1.4 | Tags, enums, structs, tag move, seven cosmetic leaves (C++) | DONE (verified in zip) |
> | **1.5** | **Editor: seven new rows in `DT_CosmeticEvents`** | **NOT DONE.** Needs the Cosmetic framework's editor setup (the table itself) first. Until then the Cosmetic data check fails and Combat cosmetic events have no rules. |
> | 2.1, 2.2 | Data and math (C++), compile point 2 | DONE |
> | 2.3 | Editor: `DT_DamageTypes` (imported with row struct `FS_DamageTypeRow`), `DA_CombatTuning`, `DA_HitZoneMultipliers` | DONE. Owner confirmed `DT_DamageTypes` has 11 rows. |
> | 2.4 | Editor: Project Settings, Game, Awaken Combat | DONE: Tuning, Hit Zones, Damage Type Table, Attack Action `IA_Attack`, Projectile Class `AwakenProjectile`. Pool size left at 32. The owner does not use git, so there is nothing to commit: the settings are saved in `Config/DefaultGame.ini`, which only needs to be in the owner's own backups. |
> | 3.1 to 3.3 | The two seams (C++), compile point 3 | DONE |
> | 4.1 to 4.9 | Library, services, projectile, component (C++), compile points 4 | DONE (C++) |
> | 5.1, 5.2, 5.2a, 5.3 | `GA_WeaponCharge`, input bind, other players' swing (C++) | DONE (verified in zip) |
> | 5.4 | Editor: `IA_Attack` | DONE. Owner confirmed `IA_Attack` exists, is assigned in Project Settings and is in the Input Mapping Context. |
> | **5.5** | **Editor: weapon data on item definitions** (Unarmed, Axe, Bow, Arrow) | **NOT DONE. BLOCKED by Inventory (Doc R01) editor work.** `UDA_ItemDefinition` is the Inventory framework's class, not Combat's. The item assets, the Unarmed item (Item Id must be exactly `Unarmed`, see Project Settings, Inventory, `unarmedItemId`), the item catalog, the Asset Manager primary asset type `Item`, and the starting kit are all Inventory editor steps. |
> | 6.1 to 6.4 | Tests and dev commands (C++), compile point 6 | DONE (C++). The automation tests have **not been run**. |
> | 6.4 run | `Automation RunTests Awaken.Combat` (six tests) | **RUN Dec 19. 4 of 6 PASS:** `Math`, `HitZones`, `DamageEventShape`, `DamageTypeTable`. **`SelfTest.DamageOrder` reports Fail but its own result is `24 passed, 0 failed`** (D1 skipped, as expected). **`ThrowImpact` reports Fail** (its own check lines were not in the log; same cause most likely). **Cause of both fails: not Combat.** The test fixture starts the whole game instance, and `UDifficultySubsystem::loadProfiles` (Doc B13) logs four Error lines `No difficulty profile exists for Normal/Hard/Survival/Peaceful` and raises an `ensureMsgf` (`DifficultySubsystem.cpp:111`). The automation framework counts those as failures; the fixture only whitelists the `DA_EnvironmentSettings_Default` error. **Fix = Doc B13 editor work (create the four difficulty profile assets), then re-run these two tests.** Other harmless startup notes in the log (no VFX effects, no Audio tuning, no Survival tuning, `No rule for Cosmetic.Event.Combat.*` = Step 1.5) belong to other frameworks. |
> | **6.5** | Editor: `BP_CombatDummy` with a mesh (hit-zone test) | **NOT DONE** (optional, only for check S24). |
> | **7.1 to 7.4** | Verify in the editor (S0 to S34, M rows, Section 7.4 record) | **NOT DONE. BLOCKED** by a working player character in PIE (Game Flow, Character, Stats, Ability, Camera editor setup) and by item data (Inventory). |
> | 8 | Open items (OI-1 to OI-28), tag registry additions | Open. Yours to confirm: OI-24 (`raisesHitEvent` values), OI-26 (spec amendment for D14), OI-15 (Peaceful floor retest). |
>
> **Resume order once the other frameworks' editor work is done:**
> 1. Inventory: item assets, Unarmed item, catalog, Asset Manager `Item` type, starting kit. Then do **Step 5.5** (weapon fields) from the table in Step 5.5.
> 2. Cosmetic: create `DT_CosmeticEvents`, then do **Step 1.5** (seven rows).
> 3. (Step 5.4 is already done.)
> 4. Re-run `Automation RunTests Awaken.Combat` (**Step 6.4**) after the Difficulty profiles exist (B13). Expect six passing. Then `Automation RunTests Awaken` once.
> 5. **Step 6.5** (optional dummy), then **Step 7** from S0 (`Awaken.Combat.SelfTest`), with `Log LogAwakenCombat Verbose` on first.
> 6. The owner does not use git: no commit step. Keep `Config/DefaultGame.ini` in the owner's own backups.
>
> **Test dependencies on other frameworks (found in the Dec 19 run):**
> * Four Combat tests need only Combat data and already pass: `Math`, `HitZones`, `DamageEventShape`, `DamageTypeTable`.
> * **`SelfTest.DamageOrder` and `ThrowImpact` need the other frameworks' editor data.** Both use `FInventoryTestFixture`, which starts a full game instance (all subsystems). Any other framework that logs an Error or raises an ensure at startup makes these two tests fail, even when every Combat check passes. Seen so far: **Difficulty (B13): the four profile assets are missing.** Expected next, as those frameworks are set up: Audio, VFX, Survival, Cosmetic tuning/rules, Environment settings (the fixture whitelists only the `DA_EnvironmentSettings_Default is missing` error). Read the failure lines, not just the Fail mark: if the Combat lines say passed, the cause is another framework.
> * Re-run `Awaken.Combat` after each framework's editor setup, and once more when all are done.
>
> **Note for the next agent:** do not re-explain Steps 1 to 4 or the C++; they are finished. Ask the owner which other frameworks' editor steps are done, then continue from the first NOT DONE row above.


**What this builds.** Doc R03 for TheAwaken: the nine-step damage order, melee, bow and crossbow, firearm, weapon wear, the death hand-off, blood on the player, hit zones, and a bomb helper. It replaces the temporary `UCombatComponent` that the Stats (R08) and Ability & Action (R04) frameworks were built against.

**Sources.** `Framework_v12.zip` (Doc R03 Rework Spec is the source of truth, with Doc02 Conventions, the Tag Registry, B21 and B22) and `TheAwaken.zip` (your code as it is now). Every project function this guide calls was checked against a header in `TheAwaken.zip`.

**Amended Dec 18, 2026 to match the code (the code is the source of truth).** Projectiles no longer replicate (optimization decision D9, card FIX-18). What changed in this guide, and nothing else:

1. **Arrows are launch data, not replicated actors.** The host's `AAwakenProjectile` is the only one that hits. It is hidden and raises `Cosmetic.Event.Combat.ArrowLaunched` (start point, velocity, gravity, ammo id). Every machine, the host's own player included, draws a local copy with `AAwakenProjectile::spawnCosmetic`. A bullet was already host-only.
2. **Projectiles are pooled** per class by the new `UProjectilePoolSubsystem` (`UCombatSettings::projectilePoolSize`, 32). A finished projectile goes back to the pool instead of `Destroy`. `BeginPlay` runs once, so a Blueprint child that shows something per shot uses the new `onLaunched` event.
3. **New `UCombatVisualSubsystem`** draws the arrow copy and the broken arrow (`Cosmetic.Event.Combat.ArrowBroken`, shown for `brokenArrowLifetimeSeconds`, 10 s, local only, never picked up).
4. **Arrows have no range limit.** They fly until they hit something. `DA_CombatTuning::arrowLongestRange` is **gone**, replaced by `arrowMaxFlightSeconds` (600, a safety net only). `FS_ProjectileSetup` gets `maxFlightSeconds` and `isCosmetic`. `arrowBreakChance` is now 0.10 (was 0.15).
5. `AAwakenProjectile` no longer has `ammoItemId` replication, `OnRep_ammoItemId` or `GetLifetimeReplicatedProps`. Step 1.1 (the setup struct), Step 2.1 (tuning and settings), Steps 4.4, 4.4a and 4.4b, and the `spawnProjectileFor` block in the Step 4 component are rewritten from the code.
6. **Not changed:** the nine-step damage order, melee, firearm, weapon wear, hit zones, bombs. The items this line once listed as "not yet written into this guide" (`CombatThrowImpactTests`, `CombatSelfTestSpec`, the `ensureMsgf` for a missing attack row, the K18 throw-impact sink) are written in v1.3 below. The preload entry (OPT-CMB-001) is explained in Section 4.3b (v1.4).

**Amended Dec 19, 2026 to match the code again (v1.3; the code is the source of truth).** `TheAwaken.zip` has moved on since Dec 18: other frameworks were built against Combat and Combat was edited to meet them. Every code block in this guide is now identical to the file in the project (checked by script, line by line), and the prose that described the old state was changed. What changed in this guide:

1. **Six new cosmetic leaves, not four.** `ArrowLaunched` and `ArrowBroken` were already in the code (Dec 18) but Steps 1.3 and 1.5 still listed four. Both steps now list six leaves and six `DT_CosmeticEvents` rows. Without the two extra rows the Cosmetic data check fails with `Declared cosmetic tag ... has no row in DT_CosmeticEvents`.
2. **`DT_DamageTypes` is read through a cache, and a missing attack row is loud.** `UCombatLibrary` reads the rows once into a map keyed by tag (OPT-CMB-003). A missing row for `Melee`, `Projectile` or `Explosion` is treated as an **attack** (it fails closed), logs an Error and raises an `ensureMsgf` outside shipping builds (SIM-COMBAT-001). Any other missing row is still environment damage.
3. **K18: `UCombatServices` is the real throw-impact sink** (`IBPI_ThrowImpactSink`). A thrown item that hits goes through the damage order as `DamageType.Projectile` with the thrower as instigator; a thrown weapon uses its own `damage` and loses one use; if that use was its last, it breaks and does not land. New automated test `Awaken.Combat.ThrowImpact` (Section 6.1a).
4. **Doc B12 (AI and NPC) is built and wired in.** The victim's NPC profile `hitZoneMap` is read before the shared bone table (`UAINPCLibrary::findHitZoneFor`); an NPC's weapon comes from `UWeaponSelectionComponent` before it falls back to Unarmed; a melee hit reports `Noise.Fight` through the noise seam. B12 registers the real faction and noise seams, so `UStubCombatFaction` and `UStubCombatNoise` answer only when B12 did not register.
5. **Hit routing is wired.** `routeHitToObject` now sends a hit to a harvestable (`IBPI_HarvestHittable`, Doc B08, with the hit direction for a felled tree) and to a building piece (`IBPI_Buildable::applyDamage`, Doc B01 6.1). The v1.2 text said it returned false for everything.
6. **Doc R07 touched Combat.** `getStance` reads the locomotion state through the camera's `stanceByLocomotionState`, and the attack gate also refuses while **Climb** or **RopeRide** is active (`Combat.FailReason.NotAllowed`).
7. **Doc B13 (Difficulty) is built.** `getEnemyDamageMultiplier` is a real function that reads the profile. The Step 3.2 edit is no longer needed and the section now says so.
8. **Log levels.** The lines `damage ...`, `hit dodged`, `damage refused at step 1` and `Combat.DamageApplied sent` are **Verbose** in the code. Step 7 now says to turn Verbose on before reading them.
9. **Self-test refactor (SIM-COMBAT-002).** `runSelfTest` returns its result, `CombatSelfTest.h` and `CombatCheatCommands::` namespace were added, and the self-test swaps in the actor-tag faction stub for its run (B12's real faction does not know `ACombatTestDummy`). The same checks now also run as the automation test `Awaken.Combat.SelfTest.DamageOrder`. `Awaken.Combat.DamageTypeTable` now **fails** when `DT_DamageTypes` is not set, instead of skipping.
10. Small comment and log-text changes in `S_CombatFramework.h`, `DA_HitZoneMultipliers.h`, `CombatStubs`, and `CombatTestDummy.h`.

**Amended Dec 19, 2026 (v1.4): the four open items of v1.3 are closed or narrowed.** Two were gaps in this guide's text, two needed code. All code changes below are in the project copy that comes with this guide (`TheAwaken_v1.4_changed_files.zip`, and the diff in `TheAwaken_v1.4_changes.patch`). What changed:

1. **Other players now see a melee swing (new).** v1.3 could not confirm this, and it was not true: `onAttackStarted` is a local delegate, and only `Combat.Shot` and `Combat.WeaponBroke` reached other machines. New cosmetic leaf **`Cosmetic.Event.Combat.Swing`** (Step 1.3), raised in `requestAttack` after the attack window is spent (Step 4.8), and played by `UAwakenAnimInstance` on every machine except the owner's (new Step 5.2a). Step 1.3 and 1.5 now list **seven** leaves and **seven** `DT_CosmeticEvents` rows. Without the seventh row the Cosmetic data check fails.
2. **A thrown bomb now explodes (OI-14 narrowed).** `UDA_ItemDefinition` gets `explosionRadius` and `explosionDamage` (new Step 4.3a). `UCombatServices::applyThrowImpact_Implementation` calls `UCombatLibrary::applyExplosion` where the bomb lands and returns false, so the bomb is spent (Step 4.3). The **fuse** is still B07's, and three limits are listed in OI-14.
3. **B02 listens for `Combat.HPDepleted` (verified in code).** `UCheckpointSubsystem::registerCombatListeners` registers on `T_Combat_HPDepleted` and `T_Combat_Death` on the server (`CheckpointSubsystem.cpp:24`). OI-12 and Section 0.4 now say so.
4. **OPT-CMB-001 (preload) needs no Combat file.** `UAwakenPreloadSubsystem` walks every `UDeveloperSettings` class of the module and every primary data asset, so Combat's settings and item data are covered. Section 4.3b says what it covers and what to check.
5. **Editor paths (v1.4b):** the data folder is `/Game/03Blueprints/CombatFramework/Data/`, and Step 2.3 now gives the `DT_DamageTypes.csv` import one click at a time.
6. **New and changed checks:** `Awaken.Combat.ThrowImpact` now also tests a bomb (Section 6.1a). New check rows S32 to S34 and M11 in Step 7.

Not checked by me: whether the project compiles (I cannot build it), and the behavior of other frameworks beyond the lines of code that call Combat. Section 0.4 and the open items say which is which.

**Revision v1.1.** Three fixes from a code review of v1, all small and all in the code blocks below: (1) `AAwakenProjectile` sets its root mesh **Movable** (a static mesh component is Static by default, and a Static root cannot move or take a new mesh after `BeginPlay`, so v1 arrows and bullets would not have flown); (2) hit zones now walk **up the skeleton** to the nearest mapped bone, so a finger, twist or corrective bone counts as its arm or leg (`getZoneForBone` takes the victim mesh, and the IK hand and foot bones were added to the map); (3) a wielded check in `getResolvedWeapon` (**reverted in v1.2**, see below). Tests S25 and S26 and open item OI-23 were added; `Noise.Firearm` was already in the Tag Registry, so OI-10 and Section 8.3 were corrected.

**Revision v1.2.** Nine changes, all in the code blocks below. The first is your approval; the other eight are fixes and additions.

1. **Hit-zone parent walk: approved by you.** An unlisted bone takes the zone of its nearest mapped parent, and Torso when there is none. This amends spec 3.13 ("a bone with no entry counts as Torso"). It is recorded as D14 and OI-26, and the spec needs the amendment written into it.
2. **`Combat.Hit` per damage type.** `DT_DamageTypes` has a new column **`raisesHitEvent`** (default true). The shipped CSV sets it false for the ticking drains (Drowning, Burning, Poison, Starvation, Dehydration, Illness) so they do not shake the camera every tick. **If you already created `DT_DamageTypes`, re-import the new CSV** (Step 2.3). D15.
3. **The v1.1 wielded check is reverted.** `UHeldItemComponent::getHeldDefinition()` already answers Unarmed unless the held item is wielded, and `isWielded` is only set for a weapon when the player has a bag, so a Bagless player already fought Unarmed. The check changed nothing. S25 stays as a check of that existing behavior.
4. **Melee prefers the mesh-body hit.** A swing now keeps the hit that carries a bone name over the capsule hit on the same actor, so a physics-asset bone reaches the zone lookup. This reduces OI-23 for melee. Projectiles still use the nearest-bone fallback.
5. **`resetLifeState` clears the draw**, so a respawned character cannot come back mid-draw (S27).
6. **A firearm checks the shot window, spends the round, then starts the wait**, so a refused spend never costs a window (`isAttackWindowOpen` and `commitAttackWindow`).
7. **A bot is not a player.** An AI controller can carry a PlayerState; `UCombatLibrary::getPlayerState` now returns null for it (`IsABot()`), so it takes the NPC armor path and is not a player for blood or friendly fire.
8. **The three data assets are loaded once by `UCombatServices` and held**, so the first hit of a session does not stall on a synchronous load, and the garbage collector cannot drop an asset that only a soft reference points at.
9. **New command `Awaken.Combat.SelfTest`** runs the damage order against six dummies and logs PASS or FAIL per check (Section 7.2, S0). It turns the manual checks of the order into one command. It does not replace the checks that need a swing, a projectile or a second player.

**Honest status.** The code was written against your real headers, checked against the Doc02 section 20.4 style rules with a script, and cross-checked so that every function the header declares has exactly one definition. It was **not compiled**: there is no Unreal Engine where this was written. Step 4 is the first large compile, so expect a few small errors. Section 8.2 lists the Unreal API points most likely to differ in 5.8. When one fails, send me the error and I will give you the one line to change, not a new file. **v1.3:** the code blocks are now copied from the project as it is today. I still did not compile it; the project owner reports the C++ is finished.

---

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `AAwakenProjectile` | Never replicates. The host arrow is hidden and raises `Cosmetic.Event.Combat.ArrowLaunched` (start, velocity, gravity, ammo id); every machine draws a local copy (`spawnCosmetic`) that stops at its first hit and never damages. Bullets are unchanged (host-only). | D9, FIX-18 |
| Arrow range | `arrowLongestRange` is removed. Arrows have no range limit; `arrowMaxFlightSeconds` (600) is only a safety net. `FS_ProjectileSetup` gained `maxFlightSeconds` and `isCosmetic`; `longestRange` 0 = no range. | D9 rules 3, 5 |
| Break chance and broken arrow | `arrowBreakChance` default 0.10. A broken arrow raises `Cosmetic.Event.Combat.ArrowBroken`; each machine shows the ammo mesh for `brokenArrowLifetimeSeconds` (10), no collision, not replicated, not pickable. | D9 rules 6, 7 |
| `UCombatVisualSubsystem` (new) | World subsystem that listens to `Cosmetic.Received` and draws the arrow copies and broken arrows. Not created on a dedicated server. | D9 |
| `CombatLibrary` damage-type lookup | Tag-keyed row cache, rebuilt when the table changes (editor `OnDataTableChanged`). A missing row for Melee, Projectile or Explosion counts as an attack and logs an Error (and an ensure outside shipping). | SIM-COMBAT-001, OPT-CMB-003 |
| `CombatFrameworkTests.cpp` | The table test fails (AddError) when `DT_DamageTypes` is missing. | SIM-COMBAT-002 |
| `CombatSelfTest.h` (new, Private), `CombatCheatCommands.cpp`, `Tests/CombatSelfTestSpec.cpp` (new) | The damage-order checks of `Awaken.Combat.SelfTest` now also run as the automation test `Awaken.Combat.SelfTest.DamageOrder` in the inventory fixture world. Both call the same `runSelfTest`, which now returns the passed, failed and skipped checks. D1 (needs a player pawn) is reported as skipped in the fixture; the console command in PIE still covers it. | SIM-COMBAT-002 |
| `CombatComponentDamage.cpp` | Per-hit and dodge logs at Verbose. | FIX-20 |
| `UProjectilePoolSubsystem` (new), `AAwakenProjectile` | Projectiles are pooled per class on every machine (host arrows and bullets, and the arrow copies). A finished one is hidden and reused; `launch()` replaces the old BeginPlay setup, `finish()` replaces `Destroy`, the life span is a flight timer, and the kill height returns it to the pool. `UCombatSettings::projectilePoolSize` (32). A Blueprint child gets `onLaunched` for each shot. | D9 rule 1 |
| `UCombatServices` is `IBPI_ThrowImpactSink` | A thrown item that hits goes through the damage order as attack damage (`DamageType.Projectile`), thrower as instigator; a thrown weapon hits with its own `damage` and loses `durabilityLossPerUse` (it breaks and does not land at 0). Hits on objects use `routeHitToObject`. Test `Awaken.Combat.ThrowImpact`. | K18 |

---

## 0. Read this first

### 0.1 What your project already has (verified in `TheAwaken.zip`)

| Piece | Where | What Combat does with it |
|---|---|---|
| Health write and floor | `AS_CoreVitals.cpp`, `UStatsLibrary::modifyHP` | Spec steps 7 (floor) and 8 (depletion hook) **already run inside the health write**. Combat runs steps 1 to 5, calls `modifyHP` for step 6, then sends the events (step 9). |
| Stats refusals | `AS_CoreVitals::PreGameplayEffectExecute` | Already refuses health loss for dialogue, Incapacitated, God and zero health. Combat checks the same conditions first (step 1) so nothing is spent or announced for a refused hit. |
| Dodge and Block | `GA_Dodge`, `GA_Block`, `T_Action_State_DodgeInvulnerable`, `T_Action_Block`, `UAbilityLibrary::isBlocking` | Read at steps 2 and 3. |
| Bow draw | `GA_WeaponCharge` | Already calls `beginWeaponCharge`, `releaseWeaponCharge`, `cancelWeaponCharge` and `isAttackAllowed`. Keeps working unchanged except for the one edit in Step 5.1. |
| Weapon numbers | `UDA_ItemDefinition` | `weaponType`, `damage`, `attackSpeed`, `armorPenetrationPercent`, `ammoItemId`, `bulletSpeed`, `bulletDrop`, `bulletLongestRange`, `recoilPitch`, `recoilYaw`, `explosionRadius`, `explosionDamage` (v1.4, added by Step 4.3a), `durabilityLossPerUse`, `worldMesh`. |
| **`E_WeaponType`** | `ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h` | **Already exists. This guide does NOT declare it again** (the spec lists it under R03, the project put it in R01). |
| Held weapon, wear, ammo | `UHeldItemComponent`, `UBFL_Inventory::applyDurabilityLoss`, `spendLoadedShot`, `UInventoryData::removeStack`, `UItemCatalogSubsystem::getUnarmedDefinition` | Combat reads and spends through these. |
| Armor and clothes | `UBFL_Equipment::applyAttackToGear` | Step 4 for a player target. |
| Aim, recoil, origin check | `UFirstPersonCameraComponent::getAimTraceOrigin`, `getAimTraceDirection`, `applyRecoil`, `validateAimOrigin` | Melee and shot requests. |
| Cosmetic channel | `UCosmeticEventSubsystem` | Only `Combat.Hit` and `Combat.ArmorBroken` are declared. Step 1.3 adds the rest. |
| Health service seam | `UInventoryServices` registry with `UStubHealthService` | **Replaced** by `UCombatServices` (Step 4.3). |
| `T_DamageType_Illness` | Temporary duplicate in `T_ItemInventoryFramework` | **Moved** to Combat's tag header (Step 1.2). |
| Difficulty | `UDifficultySubsystem` (Doc B13, real) | `getEnemyDamageMultiplier(worldContext)` exists and reads the profile. Step 3.2 has nothing to edit. |
| NPC character | `ABaseAICharacter` (Doc B12), plus `UWeaponSelectionComponent` | Combat reads the NPC's weapon selection and profile `hitZoneMap`. `ACombatTestDummy` (Step 6.2) is still used by the self-test until it runs on `BP_AI_CombatTarget`. |
| Faction, noise hearing, building damage, harvest, Checkpoint/Downed | built (Docs B12, B01, B08, B02) | Reached through the two seams, `routeHitToObject`, and Gameplay Tags (Section 0.4). |

### 0.2 Existing files this guide edits

| File | Step | Change |
|---|---|---|
| `Public/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h` | 1.2 | remove one declaration, add one include |
| `Private/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.cpp` | 1.2 | remove one definition |
| `Public/.../T_CosmeticEventsEnvironmentPresentationFramework.h` and its `.cpp` | 1.3 | seven new leaves and seven list entries |
| `Public/ItemInventoryFramework/UDA_ItemDefinition.h` | 4.3a | two new fields for a thrown bomb (v1.4) |
| `Private/CharacterAnimationFramework/AwakenAnimInstance.cpp` | 5.2a | one new branch: other players play the melee swing (v1.4) |
| `Public/DifficultyFramework/DifficultySubsystem.h` and `.cpp` | 3.2 | **none**: Doc B13 already provides `getEnemyDamageMultiplier` |
| `Private/AbilityActionFramework/GA_WeaponCharge.cpp` | 5.1 | `CanActivateAbility` asks Combat whether a bow or crossbow can be drawn |
| `Private/GameFrameworkClassTable/AwakenCharacter.cpp` | 5.2 | one line: bind the attack input |
| `Public/CombatFramework/CombatComponent.h` and `Private/.../CombatComponent.cpp` | 4.5, 4.6 | **replaced** (the temporary component) |

### 0.3 Decisions this guide makes

"Spec" means Doc R03. **PROPOSED** means the spec does not decide it and this guide chose, so it needs your yes or no (Doc00 2.6). Numbers are data, never code (Doc00 2.7).

| # | Decision | Status |
|---|---|---|
| D1 | `E_WeaponType` is not redeclared. `E_CombatFramework.h` holds only `E_DamageGroup` and `E_HitZone`. | Name collision avoided |
| D2 | **One entry for every damage source:** `UCombatLibrary::applyDamage(victim, event)`. Weapons, falls, debris, survival drains, traps and bombs all call it. | Spec 3.7 |
| D3 | A depletion that happens **inside** `applyDamage` is sent after `Combat.DamageApplied`. A depletion from a periodic effect (poison) is sent at once, because nothing is waiting. | Spec 3.7 step 9, 3.10 |
| D4 | `FS_DamageEvent` has the spec fields plus **`hitBone`** (the zone is read from it). | PROPOSED: spec A100 says the struct is enough as written |
| D5 | The damage type to group table is a **DataTable `DT_DamageTypes`** (row struct `FS_DamageTypeRow`: `group`, `inheritsEnemyInstigator`, `raisesHitEvent`). It is required: a missing row logs an Error, and a missing row for `Melee`, `Projectile` or `Explosion` is treated as an attack and raises an `ensureMsgf` outside shipping builds (SIM-COMBAT-001). The rows are read once into a map keyed by tag (OPT-CMB-003). | Spec 3.9 ("a column of the table, not code") |
| D6 | Every number lives in one data asset, **`DA_CombatTuning`**. Every value in it is a placeholder. A missing asset falls back to the built-in defaults with one Warning. | Spec 3.9, 11 |
| D7 | Hit zones: **`DA_HitZoneMultipliers`** (approved name) with Head 2.0, Arm 0.75, Torso 1.0, Leg 1.0. It also holds a bone-to-zone map used for every target until B12 adds `HitZoneMap`. | Values confirmed; the bone map is PROPOSED; the parent walk is D14 |
| D8 | A new input action **`IA_Attack`** swings a melee weapon and fires a firearm. A bow or crossbow keeps using the WeaponCharge input. The press is ignored for a bow, and `GA_WeaponCharge` refuses for everything else (Step 5.1). | PROPOSED |
| D9 | **The owning client asks, the host decides.** The client sends `FS_HitReport` (aim origin and direction). The host validates the origin with the Camera framework, then does **its own** sweep. `claimedTargetIds` is stored only. | Spec 3.3 (hit check shape PROPOSED) |
| D10 | Projectiles are `AAwakenProjectile`: the host moves them in steps, each step sweeps from the old position to the new one. Neither an arrow nor a bullet replicates (D9 of the optimization pass, FIX-18): the host's arrow is hidden and every machine draws a local copy from `Cosmetic.Event.Combat.ArrowLaunched`. `bulletDrop` is read as a **downward acceleration in cm/s squared**. | Spec 3.4, 3.4a; the reading of `bulletDrop` is PROPOSED |
| D11 | Faction and noise are reached through two seams (`BPI_CombatFaction`, `BPI_CombatNoise`) registered in the existing `UInventoryServices` registry, each with a stub. | Doc00 4.2 |
| D12 | New tags. Spec-approved names awaiting registry entry: `Cosmetic.Event.Combat.Blood`, `.Death`, `.WeaponBroke`. **PROPOSED:** `Cosmetic.Event.Combat.Shot`, `Noise.Firearm`, and the fail reasons `NotServer`, `NotAllowed`, `TargetProtected`, `InvalidRequest`. | See Section 8.3 |
| D13 | Only the **kill credit** inherits the most recent enemy (spec 3.10). The difficulty multiplier at step 5 looks at the direct instigator only, so a fall after an enemy knockback is not scaled as if the enemy hit you. | Spec 3.10, 3.7 |
| D14 | **Hit-zone parent walk (approved by you).** A bone with no entry takes the zone of its nearest mapped parent; Torso when none. | Amends spec 3.13, which says an unlisted bone counts as Torso. The spec text must be updated (OI-26) |
| D15 | **`raisesHitEvent` column** in `DT_DamageTypes`. `Cosmetic.Event.Combat.Hit` is raised only for a type whose row says true. The spec says the event follows applied damage and names no type, so the default is true; the shipped CSV sets it false for the ticking drains. | PROPOSED values, one CSV edit flips them |
| D16 | A PlayerState with `IsABot()` is an NPC for Combat. | PROPOSED |
| D17 | **Hit-zone lookup order (Doc B12).** The victim's NPC profile `hitZoneMap` first (`UAINPCLibrary::findHitZoneFor`, listed bone or nearest listed ancestor), then `DA_HitZoneMultipliers::fallbackBoneZones` (players, and profiles with no map). | Added to match the code |
| D18 | **Thrown impacts (K18).** `UCombatServices` implements `IBPI_ThrowImpactSink` and registers it. A thrown item that hits uses `DamageType.Projectile`; a thrown weapon uses its own `damage` and loses one use; a broken one does not land. | Added to match the code |
| D19 | **`routeHitToObject` is wired.** A harvestable (`IBPI_HarvestHittable`, B08) first, then a building piece (`IBPI_Buildable::applyDamage`, B01). | Added to match the code |
| D20 | **R07 touches.** `getStance` maps the locomotion state through the camera's `stanceByLocomotionState`; the attack gate refuses in Climb and RopeRide (`NotAllowed`). | Added to match the code (marked PROPOSED in the code comment) |
| D21 | **A melee hit is noise.** It reports `Noise.Fight` (loudness 1.0) through the noise seam, like a firearm shot reports `Noise.Firearm`. | Added to match the code |

### 0.4 Left to other docs (state as of v1.4)

| Piece | Owner and state | What Combat does about it |
|---|---|---|
| Thrown weapons (aim, release, bomb fuse) | Doc B07 owns aim, release and the fuse; they are not in this guide. | `UCombatServices` is the real throw-impact sink (K18, Step 4.3). `UCombatLibrary::applyExplosion` resolves a blast through the normal order, and since v1.4 the sink calls it for an item with `explosionRadius` above 0, where the bomb lands (Step 4.3). The **fuse** is not built (OI-14). `onAttackPressed` logs and returns for `Thrown`. |
| Damage to building pieces and harvestables | Docs B01 and B08, both in the project. | `UCombatComponent::routeHitToObject` sends the hit to `IBPI_HarvestHittable` (B08) first, then `IBPI_Buildable::applyDamage` (B01 6.1). It returns true when one took it. |
| Downed, bleed-out, respawn | Doc B02 (`CheckpointRespawnFramework`), in the project. | Combat sends `Combat.HPDepleted` for a player and **waits**. B02 listens for it (`UCheckpointSubsystem::registerCombatListeners`, server only, verified in v1.4) and calls `UCombatLibrary::confirmDeath` and `resetLifeState` (`DownedComponent`, `CheckpointSubsystemDeath`). |
| Faction system, enemy weapon choice, hearing | Doc B12 (`AINPCFramework`), in the project. | The two seams (B12 registers the real ones), `UWeaponSelectionComponent` for an NPC's weapon, the profile `hitZoneMap`, and `Noise.Fight` / `Noise.Firearm` reports. The stubs answer only when B12 did not register. |
| Fall landing damage | Doc R07 (`AwakenMovementComponent`), in the project. | On a landing it builds an `FS_DamageEvent` with `DamageType.Fall` and calls the victim's `applyDamage`. The dev command `Awaken.Combat.Hit` still proves the path. |
| Real difficulty (Peaceful floor retest) | Doc B13, in the project. | `getEnemyDamageMultiplier` reads the profile. The **Peaceful floor retest** (OI-15) is still yours to do. |

### 0.5 How to work

* One step at a time. Each step ends with a **compile point**. Step 4 is one big compile: add all of 4.1 to 4.8 first, then build once.
* New files are given in full. Existing files are changed with **Find / Replace**, never rewritten.
* All paths are under `Source/TheAwaken/`. If Rider does not show new files, regenerate the project files.
* The same files are in `Combat_Framework_Code_v1.2.zip`, with the same folder layout, ready to copy in. The code in this guide is generated from those files, so the two are identical.

---

## Step 1: Tags, enums and structs

This step adds no behavior. It gives every later file its names.

### 1.1 New files

**New file** `Source/TheAwaken/Public/CombatFramework/00Enums/E_CombatFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_CombatFramework.generated.h"

// Doc R03 3.9: the two groups of damage. Which group a DamageType.* tag belongs to is a column of DT_DamageTypes, not code.
// E_WeaponType is NOT declared here: Doc R01 already declares it in ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h.
UENUM(BlueprintType)
enum class E_DamageGroup : uint8{
    Attack,
    BodyAndEnvironment
};

// Doc R03 3.13: the four hit zones. A bone with no entry counts as Torso.
UENUM(BlueprintType)
enum class E_HitZone : uint8{
    Head,
    Torso,
    Arm,
    Leg
};
```

**New file** `Source/TheAwaken/Public/CombatFramework/02Tags/T_CombatFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Messages (Doc R03 section 7). Tag strings are Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_DamageApplied);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_HPDepleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_Death);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_BloodSplashed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_WeaponBroke);

// ---- Refusal reasons (Doc02 6). The first five are in the Tag Registry (A75); the last four are NEW and PROPOSED ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_CarryActive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_OutOfRange);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NoLineOfSight);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotLoaded);
// PROPOSED: a command was called on a client.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotServer);
// PROPOSED: the attacker is Incapacitated, in a dialogue, mid-dodge, holding Block or dead (R03 3.6).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotAllowed);
// PROPOSED: damage refused at step 1 of the order (R03 3.7).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_TargetProtected);
// PROPOSED: a malformed request (no victim, no damage type, a zero aim direction).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_InvalidRequest);

// ---- The one damage vocabulary (Doc R03 3.9) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Melee);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Projectile);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Explosion);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Drowning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Burning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Poison);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Starvation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Dehydration);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Illness);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Fall);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Debris);

// ---- PROPOSED (Doc R03 3.4a): the name of the firearm entry in Doc B12's data list of player noises ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Firearm);

namespace CombatTags{
    // Every DamageType.* tag above. The data check compares DT_DamageTypes against this list.
    THEAWAKEN_API const TArray<FGameplayTag>& getDamageTypeTags();
}
```

**New file** `Source/TheAwaken/Private/CombatFramework/02Tags/T_CombatFramework.cpp`

```cpp
#include "CombatFramework/02Tags/T_CombatFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Combat_DamageApplied, "Combat.DamageApplied");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_HPDepleted, "Combat.HPDepleted");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_Death, "Combat.Death");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_BloodSplashed, "Combat.BloodSplashed");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_WeaponBroke, "Combat.WeaponBroke");

UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_CarryActive, "Combat.FailReason.CarryActive");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_OutOfRange, "Combat.FailReason.OutOfRange");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NoLineOfSight, "Combat.FailReason.NoLineOfSight");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotReady, "Combat.FailReason.NotReady");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotLoaded, "Combat.FailReason.NotLoaded");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotServer, "Combat.FailReason.NotServer");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotAllowed, "Combat.FailReason.NotAllowed");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_TargetProtected, "Combat.FailReason.TargetProtected");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_InvalidRequest, "Combat.FailReason.InvalidRequest");

UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Melee, "DamageType.Melee");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Projectile, "DamageType.Projectile");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Explosion, "DamageType.Explosion");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Drowning, "DamageType.Drowning");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Burning, "DamageType.Burning");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Poison, "DamageType.Poison");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Starvation, "DamageType.Starvation");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Dehydration, "DamageType.Dehydration");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Illness, "DamageType.Illness");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Fall, "DamageType.Fall");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Debris, "DamageType.Debris");

UE_DEFINE_GAMEPLAY_TAG(T_Noise_Firearm, "Noise.Firearm");

namespace CombatTags{

    // Built on first use, because a native tag has no value before the tag manager has finished adding native tags.
    const TArray<FGameplayTag>& getDamageTypeTags(){
        static TArray<FGameplayTag> tags;
        if(tags.Num() == 0){
            tags.Add(T_DamageType_Melee.GetTag());
            tags.Add(T_DamageType_Projectile.GetTag());
            tags.Add(T_DamageType_Explosion.GetTag());
            tags.Add(T_DamageType_Drowning.GetTag());
            tags.Add(T_DamageType_Burning.GetTag());
            tags.Add(T_DamageType_Poison.GetTag());
            tags.Add(T_DamageType_Starvation.GetTag());
            tags.Add(T_DamageType_Dehydration.GetTag());
            tags.Add(T_DamageType_Illness.GetTag());
            tags.Add(T_DamageType_Fall.GetTag());
            tags.Add(T_DamageType_Debris.GetTag());
        }
        return tags;
    }
}
```

**New file** `Source/TheAwaken/Public/CombatFramework/01Structs/S_CombatFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h"
#include "S_CombatFramework.generated.h"

class AActor;

// Raised locally on the machine whose player started an attack, so Animation (Doc R07) can play the swing at once (R03 3.3).
// The delegate sits here and not in 04Delegates: UHT needs a UCLASS or USTRUCT in the same header (same decision as the Inventory framework).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_CombatAttackStarted, E_WeaponType, weaponType);

// R03 6. The payload of Combat.DamageApplied, and the input of the damage order (3.7).
// amountBefore is what the source asks for. The order fills amount (after mitigation) and isBlocked.
// hitBone is a PROPOSED addition to the spec struct: the zone of 3.13 is read from it. Non-attack damage leaves it empty.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageEvent{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    // After mitigation.
    UPROPERTY(BlueprintReadWrite)
    float amount = 0.0f;
    UPROPERTY(BlueprintReadWrite)
    float amountBefore = 0.0f;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
    // The item id of the weapon (R03 "WeaponItem"). None for environment and survival damage.
    UPROPERTY(BlueprintReadWrite)
    FName weaponItemId;
    UPROPERTY(BlueprintReadWrite)
    FVector hitLocation = FVector::ZeroVector;
    // Unit vector from the attacker toward the victim. Zero when unknown (Block then does not apply: there is no front arc to test).
    UPROPERTY(BlueprintReadWrite)
    FVector hitDirection = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite)
    FName hitBone;
    UPROPERTY(BlueprintReadWrite)
    bool isBlocked = false;
};

// R03 6 (PROPOSED). Sent by the owning client. claimedTargetIds is stored and logged only in version one:
// the host does its own sweep (3.3). An NPC's stable id is ABaseAICharacter::npcId (Doc R16 3.3).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HitReport{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FVector aimOrigin = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite)
    FVector aimDirection = FVector::ForwardVector;
    UPROPERTY(BlueprintReadWrite)
    TArray<FGuid> claimedTargetIds;
    UPROPERTY(BlueprintReadWrite)
    double clientTime = 0.0;
};

// What applyDamage answers. isRefused is true only for step 1 or a malformed event. A dodged or blocked hit is NOT refused:
// it reached the damage order, so the weapon still wears (R03 3.5).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    bool isRefused = false;
    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
    UPROPERTY(BlueprintReadOnly)
    bool isDodged = false;
    UPROPERTY(BlueprintReadOnly)
    bool isBlocked = false;
    UPROPERTY(BlueprintReadOnly)
    bool isDepleted = false;
    UPROPERTY(BlueprintReadOnly)
    float amountApplied = 0.0f;
    UPROPERTY(BlueprintReadOnly)
    float healthBefore = 0.0f;
    UPROPERTY(BlueprintReadOnly)
    float healthAfter = 0.0f;
};

// ---- Message payloads (R03 7). Combat.DamageApplied carries FS_DamageEvent ----
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HPDepletedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BloodSplashedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> player = nullptr;
    UPROPERTY(BlueprintReadWrite)
    float amount = 0.0f;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WeaponBrokeMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> owner = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FName itemId;
    UPROPERTY(BlueprintReadWrite)
    FGuid instanceId;
};

// ---- Data ----

// One row of DT_DamageTypes. The row name is the full tag string, for example DamageType.Melee (same rule as DT_CosmeticEvents).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageTypeRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_DamageGroup group = E_DamageGroup::BodyAndEnvironment;
    // 3.10: lethal damage with no direct instigator inherits the most recent enemy instigator inside the attribution window.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool inheritsEnemyInstigator = false;
    // PROPOSED column. R03 7 says Cosmetic.Event.Combat.Hit is raised "after damage is applied" and names no damage type, and the camera reacts to it.
    // true (the default) keeps that literal reading. Set false for a ticking drain (poison, starvation) so it does not shake the camera every tick.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool raisesHitEvent = true;
};

// ---- Runtime state ----

// The replicated draw state of a bow or crossbow (R03 3.4, 8). Progress is computed from the start time, never replicated per tick (Doc02 8).
USTRUCT()
struct THEAWAKEN_API FS_ChargeState{
    GENERATED_BODY()

    UPROPERTY()
    bool isCharging = false;
    UPROPERTY()
    double startServerTime = 0.0;
};

// A plain struct (not reflected): everything the server needs to fly one arrow or bullet (R03 3.4, 3.4a).
struct FS_ProjectileSetup{
    TWeakObjectPtr<AActor> shooter;
    FName weaponItemId;
    FGuid weaponInstanceId;
    FName ammoItemId;
    FVector location = FVector::ZeroVector;
    FVector direction = FVector::ForwardVector;
    float speed = 0.0f;
    // Downward acceleration in cm/s squared. 0 = a flat flight.
    float gravity = 0.0f;
    // 0 = no range limit (an arrow, D9): maxFlightSeconds ends the flight instead.
    float longestRange = 0.0f;
    float maxFlightSeconds = 0.0f;
    float hitRadius = 0.0f;
    float damage = 0.0f;
    float breakChance = 0.0f;
    bool isBullet = false;
    // D9: a local copy drawn from the launch event. It never hits, damages or drops anything.
    bool isCosmetic = false;
};
```

### 1.2 Move `T_DamageType_Illness` out of the Inventory framework

The Inventory tag file holds a TEMPORARY copy marked "Doc R03". Its own comment says to remove it when the owner's header exists. Leaving it would be a duplicate definition.

**Edit** `Public/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h`

Find the line that **starts with** the text below (it ends with a `// Doc R03` comment) and **delete the whole line**:

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Illness);
```

Then find the include line that starts with this text (near the top of the file):

```cpp
#include "StatsFramework/02Tags/T_StatsFramework.h"
```

and **add this line directly under it**:

```cpp
#include "CombatFramework/02Tags/T_CombatFramework.h"   // T_DamageType_Illness (Doc R03)
```

**Edit** `Private/ItemInventoryFramework/02Tags/T_ItemInventoryFramework.cpp`

Find this line (about line 53) and **delete it**:

```cpp
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Illness, "DamageType.Illness");
```

### 1.3 Seven new cosmetic leaves

The spec raises `Cosmetic.Event.Combat.Hit`, `.Blood`, `.Death` and `.WeaponBroke` after damage (R03 7, B21 A.4). The Dec 18 amendment (D9, FIX-18) added two more leaves, `ArrowLaunched` and `ArrowBroken`, so that no arrow has to replicate. The cosmetic tag file declares only the leaves the Tag Registry names, and the registry names only `Hit` and `ArmorBroken`. So `Blood`, `Death` and `WeaponBroke` are spec-approved names that are not declared yet. `Shot` is **PROPOSED** (the spec says other players hear a firearm shot "through the cosmetic channel" but names no leaf for it). `ArrowLaunched` (start point, velocity, gravity and ammo id of the host's arrow, so every machine draws its own copy) and `ArrowBroken` (a broken arrow shown for a short time, locally) are **PROPOSED** (D9).

**Edit** `Public/CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h`

Find:

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_ArmorBroken);
```

Add directly under it:

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_Blood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_Death);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_WeaponBroke);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_Shot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_Swing);   // R03 v1.4: a melee swing, so other machines can play it (the owner plays its own)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_ArrowLaunched);   // D9: every machine draws its own arrow from this
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_ArrowBroken);     // D9: a broken arrow shown for a short time, locally
```

**Edit** `Private/CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.cpp`

Find:

```cpp
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_ArmorBroken, "Cosmetic.Event.Combat.ArmorBroken");
```

Add directly under it:

```cpp
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_Blood, "Cosmetic.Event.Combat.Blood");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_Death, "Cosmetic.Event.Combat.Death");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_WeaponBroke, "Cosmetic.Event.Combat.WeaponBroke");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_Shot, "Cosmetic.Event.Combat.Shot");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_Swing, "Cosmetic.Event.Combat.Swing");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_ArrowLaunched, "Cosmetic.Event.Combat.ArrowLaunched");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_ArrowBroken, "Cosmetic.Event.Combat.ArrowBroken");
```

In the same file, in `getCosmeticEventTags()`, find:

```cpp
            tags.Add(T_Cosmetic_Event_Combat_ArmorBroken.GetTag());
```

Add directly under it:

```cpp
            tags.Add(T_Cosmetic_Event_Combat_Blood.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_Death.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_WeaponBroke.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_Shot.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_Swing.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_ArrowLaunched.GetTag());
            tags.Add(T_Cosmetic_Event_Combat_ArrowBroken.GetTag());
```

### 1.4 Compile point 1

Build. Expect no errors.

* `redefinition of T_DamageType_Illness` or a duplicate symbol: the delete in `T_ItemInventoryFramework.cpp` (1.2) was missed.
* `E_WeaponType` unknown in `S_CombatFramework.h`: check the include path `ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h`.

### 1.5 Editor: seven rows in `DT_CosmeticEvents`

The Cosmetic framework's data check compares `DT_CosmeticEvents` against the tag list, so it will report seven missing rows (`Declared cosmetic tag ... has no row in DT_CosmeticEvents`) until you add them. Open `DT_CosmeticEvents` and add seven rows. **The row name is the full tag string.** Copy the numbers of the existing `Cosmetic.Event.Combat.Hit` row (all of them are placeholders):

| Row name | relevanceRadius | maxPerSecondPerArea | readsHearingDistance |
|---|---|---|---|
| `Cosmetic.Event.Combat.Blood` | same as Hit | same as Hit | false |
| `Cosmetic.Event.Combat.Death` | same as Hit | same as Hit | false |
| `Cosmetic.Event.Combat.WeaponBroke` | same as Hit | same as Hit | false |
| `Cosmetic.Event.Combat.Shot` | larger than Hit (a shot is loud), for example 6000 | same as Hit | false |
| `Cosmetic.Event.Combat.Swing` | about the hearing of a swing, for example the same as Hit (v1.4) | same as Hit | false |
| `Cosmetic.Event.Combat.ArrowLaunched` | at least as large as Shot, so every machine that can see the arrow receives it | same as Hit | false |
| `Cosmetic.Event.Combat.ArrowBroken` | same as Hit | same as Hit | false |

The check also rejects a row whose `relevanceRadius` is 0 unless `readsHearingDistance` is true, and a row whose name is not a declared tag. A row name written with underscores (`Cosmetic_Event_Combat_ArrowLaunched`) is accepted too.

---

## Step 2: Data and math

Every number of the framework is data. This step creates the data classes, the project settings page, and the pure arithmetic (no world, so the tests of Step 6 can run it).

### 2.1 New files

**New file** `Source/TheAwaken/Public/CombatFramework/DA_CombatTuning.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_CombatTuning.generated.h"

// Doc R03 3.9 and 11: every number of the combat framework is data (Doc00 2.7). Every value below is a PLACEHOLDER to tune in testing.
// A missing asset is not fatal: the framework falls back to these defaults and logs one Warning (UCombatLibrary::getTuning).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CombatTuning : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // ---- Damage order (3.7, 3.9, 3.10) ----
    // The least an attack does after step 4. Not decided by the designer (PROPOSED DEFAULT); does not undo a dodge or a full block.
    UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0"))
    float minimumAttackDamage = 1.0f;
    // How long the most recent enemy instigator is remembered for damage with no instigator of its own (3.10).
    UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0"))
    float attributionWindowSeconds = 10.0f;

    // ---- Block (3.8). Block is an enemy ability in version one ----
    // 1 negates the hit, 0.75 lets a quarter through. The spec says "reduces or negates" and gives no number.
    UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0", ClampMax = "1"))
    float blockMitigationFraction = 0.75f;
    // Block only works against attacks from inside this half angle in front of the holder (3.8: the angle is data).
    UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0", ClampMax = "180"))
    float blockArcHalfAngleDegrees = 60.0f;

    // ---- Melee (3.2, 3.3) ----
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "1"))
    float meleeReach = 200.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0", ClampMax = "360"))
    float meleeArcDegrees = 90.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "1"))
    int32 meleeArcRays = 5;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0"))
    float meleeSweepRadius = 15.0f;
    // One swing or shot takes baseSwingSeconds divided by the weapon's attackSpeed (PROPOSED reading of AttackSpeed).
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0.01"))
    float baseSwingSeconds = 0.8f;
    // The host accepts a request that arrives this share early, so network jitter never refuses an honest swing.
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0", ClampMax = "1"))
    float swingEarlyToleranceFraction = 0.2f;

    // ---- Bow and crossbow (3.4) ----
    // Time to full draw is baseFullDrawSeconds divided by attackSpeed (PROPOSED).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0.01"))
    float baseFullDrawSeconds = 1.0f;
    // Damage at charge 0 as a share of full damage. Charge 1 does full damage.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0", ClampMax = "1"))
    float minChargeDamageFraction = 0.25f;
    // Cone half angle at charge 0. Charge 1 is perfectly accurate.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float maxSpreadDegrees = 3.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowSpeed = 6000.0f;
    // Downward acceleration in cm/s squared.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowGravity = 980.0f;
    // D9: an arrow has no range limit; it flies until it hits something or this time runs out (a safety net only).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "1"))
    float arrowMaxFlightSeconds = 600.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowHitRadius = 4.0f;
    // The data chance that an arrow that landed is gone instead of dropping as a loose arrow (3.4, Index A111).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0", ClampMax = "1"))
    float arrowBreakChance = 0.10f;   // D9
    // D9: how long a broken arrow stays visible where it landed. Local only, never replicated, never picked up.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float brokenArrowLifetimeSeconds = 10.0f;

    // ---- Firearm (3.4a). Speed, drop and range are on the firearm item; these are the rest ----
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float bulletHitRadius = 5.0f;
    // How far in front of the aim origin a projectile starts.
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float muzzleOffset = 40.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float firearmNoiseLoudness = 1.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float recoilRecoverySpeed = 8.0f;

    // ---- Blood on the player (3.12) ----
    // BloodSplashFactor is meant to sit on the weapon or enemy definition. Neither has the field yet, so this default is used.
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float defaultBloodSplashFactor = 0.1f;
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodSplashMaxDistance = 250.0f;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/DA_CombatTuning.cpp`

```cpp
#include "CombatFramework/DA_CombatTuning.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

// R03 3.9 and Doc02 19.8: the data check fails on a value that would make a rule meaningless.
EDataValidationResult UDA_CombatTuning::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    if(meleeArcRays < 1){
        context.AddError(FText::FromString(TEXT("meleeArcRays must be at least 1")));
        result = EDataValidationResult::Invalid;
    }
    if(baseSwingSeconds <= 0.0f || baseFullDrawSeconds <= 0.0f){
        context.AddError(FText::FromString(TEXT("baseSwingSeconds and baseFullDrawSeconds must be above 0")));
        result = EDataValidationResult::Invalid;
    }
    if(blockMitigationFraction < 0.0f || blockMitigationFraction > 1.0f){
        context.AddError(FText::FromString(TEXT("blockMitigationFraction must be between 0 and 1")));
        result = EDataValidationResult::Invalid;
    }
    if(arrowBreakChance < 0.0f || arrowBreakChance > 1.0f){
        context.AddError(FText::FromString(TEXT("arrowBreakChance must be between 0 and 1")));
        result = EDataValidationResult::Invalid;
    }
    if(minimumAttackDamage < 0.0f){
        context.AddError(FText::FromString(TEXT("minimumAttackDamage cannot be negative")));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif
```

**New file** `Source/TheAwaken/Public/CombatFramework/DA_HitZoneMultipliers.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "DA_HitZoneMultipliers.generated.h"

class USkeletalMeshComponent;

// Doc R03 3.13: the one shared table of zone multipliers (approved name DA_HitZoneMultipliers, Index A112).
// The same table applies to every target, enemies and players alike. Values are confirmed data: Head 2.0, Arm 0.75, Torso 1.0, Leg 1.0.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HitZoneMultipliers : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UDA_HitZoneMultipliers();

    // One row per zone.
    UPROPERTY(EditDefaultsOnly, Category = "Zones")
    TMap<E_HitZone, float> multipliers;

    // PROPOSED: the bone to zone table used for EVERY target until Doc B12 adds HitZoneMap to DA_NPCProfile and the player mesh gets its own table.
    // The defaults name the UE5 mannequin bones. A bone with no entry counts as Torso (3.13).
    UPROPERTY(EditDefaultsOnly, Category = "Zones")
    TMap<FName, E_HitZone> fallbackBoneZones;   // Doc B12: the table for players and for NPC profiles with no hitZoneMap (read after the profile's)

    float getMultiplier(E_HitZone zone) const;
    // With a mesh, a bone that has no entry takes the zone of its nearest ancestor that has one (a finger or a twist bone counts as its arm or leg).
    // Without a mesh, only the bone itself is looked up. No entry anywhere, or no bone, counts as Torso (3.13).
    E_HitZone getZoneForBone(FName bone, const USkeletalMeshComponent* mesh = nullptr) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/DA_HitZoneMultipliers.cpp`

```cpp
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "Components/SkeletalMeshComponent.h"

UDA_HitZoneMultipliers::UDA_HitZoneMultipliers(){
    multipliers.Add(E_HitZone::Head, 2.0f);
    multipliers.Add(E_HitZone::Arm, 0.75f);
    multipliers.Add(E_HitZone::Torso, 1.0f);
    multipliers.Add(E_HitZone::Leg, 1.0f);

    for(const TCHAR* bone : {TEXT("head"), TEXT("neck_01"), TEXT("neck_02")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Head);
    }
    // Only the main bones are listed. Fingers, twist and corrective bones are not: they reach their zone through the parent walk in getZoneForBone.
    // The IK bones sit at the hands and feet in the reference pose but hang off the skeleton root, so the walk cannot reach them and they are listed.
    for(const TCHAR* bone : {TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r"), TEXT("ik_hand_l"), TEXT("ik_hand_r")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Arm);
    }
    for(const TCHAR* bone : {TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r"), TEXT("ball_l"), TEXT("ball_r"), TEXT("ik_foot_l"), TEXT("ik_foot_r")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Leg);
    }
}

float UDA_HitZoneMultipliers::getMultiplier(E_HitZone zone) const{
    const float* found = multipliers.Find(zone);
    return found != nullptr ? *found : 1.0f;
}

E_HitZone UDA_HitZoneMultipliers::getZoneForBone(FName bone, const USkeletalMeshComponent* mesh) const{
    // Walk up the skeleton until a bone with an entry is found. The cap stops a malformed skeleton from looping.
    FName current = bone;
    for(int32 depth = 0; depth < 32 && !current.IsNone(); depth++){
        const E_HitZone* found = fallbackBoneZones.Find(current);
        if(found != nullptr){
            return *found;
        }
        current = mesh != nullptr ? mesh->GetParentBone(current) : FName();
    }
    return E_HitZone::Torso;
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

// R03 3.13: one row per zone, no negative multiplier.
EDataValidationResult UDA_HitZoneMultipliers::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    for(E_HitZone zone : {E_HitZone::Head, E_HitZone::Torso, E_HitZone::Arm, E_HitZone::Leg}){
        const float* found = multipliers.Find(zone);
        if(found == nullptr){
            context.AddError(FText::FromString(TEXT("multipliers has no row for one of the four zones")));
            result = EDataValidationResult::Invalid;
        }else if(*found < 0.0f){
            context.AddError(FText::FromString(TEXT("a zone multiplier cannot be negative")));
            result = EDataValidationResult::Invalid;
        }
    }
    return result;
}
#endif
```

**New file** `Source/TheAwaken/Public/CombatFramework/UCombatSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UCombatSettings.generated.h"

class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UInputAction;
class AAwakenProjectile;

// Project Settings -> Game -> Awaken Combat. Points at the data of Doc R03 and at the attack input (Doc00 2.7: numbers are data).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Combat"))
class THEAWAKEN_API UCombatSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UCombatSettings();

    static const UCombatSettings* get(){
        return GetDefault<UCombatSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_CombatTuning> tuning;
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_HitZoneMultipliers> hitZones;
    // Row struct FS_DamageTypeRow. One row per DamageType.* tag; the row name is the full tag string.
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDataTable> damageTypeTable;

    // The press that swings a melee weapon or fires a firearm. A bow or crossbow is drawn by the WeaponCharge input of Doc R04 instead.
    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> attackAction;

    // Optional Blueprint child of AAwakenProjectile (a mesh, a trail). Empty = the C++ class.
    UPROPERTY(Config, EditAnywhere, Category = "Projectiles")
    TSoftClassPtr<AAwakenProjectile> projectileClass;

    // D9 rule 1: finished projectiles kept for reuse, per class and per machine (host arrows and bullets, and the local arrow copies).
    // Past this number a finished one is destroyed. A starting value: about the arrows in the air at once in a big fight.
    UPROPERTY(Config, EditAnywhere, Category = "Projectiles", meta = (ClampMin = "0"))
    int32 projectilePoolSize = 32;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/UCombatSettings.cpp`

```cpp
#include "CombatFramework/UCombatSettings.h"

UCombatSettings::UCombatSettings(){
    CategoryName = TEXT("Game");
}
```

**New file** `Source/TheAwaken/Public/CombatFramework/CombatMath.h`

```cpp
#pragma once

#include "CoreMinimal.h"

// Doc R03: the pure arithmetic of the damage order and of the weapon actions. Numbers in, numbers out, no world, so Tier 1 tests can run it (Doc B22).
namespace CombatMath{
    // 3.13: the zone multiplier scales attack damage before Block and armor.
    THEAWAKEN_API float applyZone(float damage, float zoneMultiplier);

    // 3.8, step 3: the share of the hit that Block lets through. mitigationFraction 1 negates it.
    THEAWAKEN_API float applyBlock(float damage, float mitigationFraction);

    // 3.8: true when the attack comes from inside the holder's front arc. hitDirection runs from the attacker toward the holder.
    // An unknown direction (zero length) is never inside the arc.
    THEAWAKEN_API bool isInsideFrontArc(const FVector& holderForward, const FVector& hitDirection, float halfAngleDegrees);

    // 3.7: Damage minus (armor times (1 minus ArmorPenetrationPercent)), never below zero.
    THEAWAKEN_API float applyWeaponArithmetic(float damage, float armor, float armorPenetrationPercent);

    // 3.9: an attack that was not dodged or fully blocked does at least the minimum. A hit already at zero (dodged, fully blocked) stays zero.
    THEAWAKEN_API float applyMinimumAttackDamage(float damageBeforeArmor, float damageAfterArmor, float minimumAttackDamage);

    // 3.4: progress of a draw from 0 to 1.
    THEAWAKEN_API float getChargeFraction(double elapsedSeconds, float fullDrawSeconds);
    THEAWAKEN_API float getChargedDamage(float damage, float charge, float minChargeDamageFraction);
    THEAWAKEN_API float getSpreadHalfAngleDegrees(float charge, float maxSpreadDegrees);

    // 3.2: one swing or one shot takes this long. attackSpeed 0 or below counts as a very slow weapon, never a division by zero.
    THEAWAKEN_API float getAttackIntervalSeconds(float baseSeconds, float attackSpeed);

    // 3.12: the blood a hit splashes on the player.
    THEAWAKEN_API float getBloodAmount(float splashFactor, float damageDealt);
}
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatMath.cpp`

```cpp
#include "CombatFramework/CombatMath.h"

namespace CombatMath{

    float applyZone(float damage, float zoneMultiplier){
        return FMath::Max(0.0f, damage) * FMath::Max(0.0f, zoneMultiplier);
    }

    float applyBlock(float damage, float mitigationFraction){
        return FMath::Max(0.0f, damage) * (1.0f - FMath::Clamp(mitigationFraction, 0.0f, 1.0f));
    }

    bool isInsideFrontArc(const FVector& holderForward, const FVector& hitDirection, float halfAngleDegrees){
        const FVector forward = holderForward.GetSafeNormal2D();
        const FVector toAttacker = (-hitDirection).GetSafeNormal2D();
        if(forward.IsNearlyZero() || toAttacker.IsNearlyZero()){
            return false;
        }
        const float limit = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(halfAngleDegrees, 0.0f, 180.0f)));
        return FVector::DotProduct(forward, toAttacker) >= limit;
    }

    float applyWeaponArithmetic(float damage, float armor, float armorPenetrationPercent){
        const float penetration = FMath::Clamp(armorPenetrationPercent, 0.0f, 1.0f);
        return FMath::Max(0.0f, damage - FMath::Max(0.0f, armor) * (1.0f - penetration));
    }

    float applyMinimumAttackDamage(float damageBeforeArmor, float damageAfterArmor, float minimumAttackDamage){
        if(damageBeforeArmor <= 0.0f){
            return 0.0f;
        }
        return FMath::Max(damageAfterArmor, FMath::Max(0.0f, minimumAttackDamage));
    }

    float getChargeFraction(double elapsedSeconds, float fullDrawSeconds){
        if(fullDrawSeconds <= 0.0f){
            return 1.0f;
        }
        return FMath::Clamp(static_cast<float>(elapsedSeconds / fullDrawSeconds), 0.0f, 1.0f);
    }

    float getChargedDamage(float damage, float charge, float minChargeDamageFraction){
        const float fraction = FMath::Clamp(minChargeDamageFraction, 0.0f, 1.0f);
        return FMath::Max(0.0f, damage) * FMath::Lerp(fraction, 1.0f, FMath::Clamp(charge, 0.0f, 1.0f));
    }

    float getSpreadHalfAngleDegrees(float charge, float maxSpreadDegrees){
        return FMath::Max(0.0f, maxSpreadDegrees) * (1.0f - FMath::Clamp(charge, 0.0f, 1.0f));
    }

    float getAttackIntervalSeconds(float baseSeconds, float attackSpeed){
        return FMath::Max(0.0f, baseSeconds) / FMath::Max(attackSpeed, 0.01f);
    }

    float getBloodAmount(float splashFactor, float damageDealt){
        return FMath::Max(0.0f, splashFactor) * FMath::Max(0.0f, damageDealt);
    }
}
```

### 2.2 Compile point 2

Build. Expect no errors. `UCombatSettings` references `AAwakenProjectile` and `UInputAction` only by forward declaration, so it compiles before those exist.

### 2.3 Editor: the three data pieces

In the Content Browser create a folder for the data. **In this project it is `/Game/03Blueprints/CombatFramework/Data/`** (the guide used `/Game/Combat/Data/` before v1.4; the code finds the data through Project Settings, Step 2.4, so any folder works). Open that folder before you start, because everything below is created inside it.

1. **`DA_CombatTuning`**: right-click in the folder, **Data**, **Data Asset** (the entry under the heading DATA ASSET). A window asks you to pick the class: choose `DA_CombatTuning` (type the name in its search box), press **Select**, and name the asset `DA_CombatTuning`. Leave every default for now. They are placeholders to tune in testing. Run its data check (right-click, Asset Actions, Validate).
2. **`DA_HitZoneMultipliers`**: the same way, class `DA_HitZoneMultipliers`. The defaults are the confirmed values (Head 2.0, Arm 0.75, Torso 1.0, Leg 1.0).
3. **`DT_DamageTypes`**: import it from the file `DT_DamageTypes.csv` (delivered with this guide from v1.4). The **row name is the full tag string** and the table has eleven rows (listed below). Do it in this order:
    1. **Put the file where you can reach it**, for example the Desktop. Do not edit it.
    2. **Open the data folder** in the Content Browser (`/Game/03Blueprints/CombatFramework/Data/`).
    3. **Drag `DT_DamageTypes.csv` from Windows Explorer into the Content Browser**, onto the empty area of that folder. (Or right-click in the folder, **Import to /Game/...**, and pick the file.)
    4. A window opens named **Choose DataTable Row Type**. Open the drop-down and pick **`FS_DamageTypeRow`**. If the drop-down is empty or does not list it, the project has not compiled with the Combat code yet: build in Rider and restart the editor. Then press **Apply**.
    5. An asset named **`DT_DamageTypes`** appears in the folder. If it has another name, rename it to `DT_DamageTypes` (F2).
    6. **Double-click it to check.** The table shows **eleven rows**. The first column is the row name (`DamageType.Melee` and so on) and the other columns are `group`, `inheritsEnemyInstigator` and `raisesHitEvent`. The values must match the table below. If a row is missing or the columns are empty, delete the asset and import again.
    7. **Save it** (Ctrl+S).

    If you cannot use the CSV, create it by hand instead: right-click, **Data**, **Data Table** (under the heading DATA TABLE), row structure `FS_DamageTypeRow`, and add the eleven rows. The row name must be the exact tag string.

| Row name | group | inheritsEnemyInstigator | raisesHitEvent |
|---|---|---|---|
| `DamageType.Melee` | Attack | false | true |
| `DamageType.Projectile` | Attack | false | true |
| `DamageType.Explosion` | Attack | false | true |
| `DamageType.Drowning` | BodyAndEnvironment | **true** | false |
| `DamageType.Burning` | BodyAndEnvironment | false | false |
| `DamageType.Poison` | BodyAndEnvironment | false | false |
| `DamageType.Starvation` | BodyAndEnvironment | false | false |
| `DamageType.Dehydration` | BodyAndEnvironment | false | false |
| `DamageType.Illness` | BodyAndEnvironment | false | false |
| `DamageType.Fall` | BodyAndEnvironment | **true** | true |
| `DamageType.Debris` | BodyAndEnvironment | **true** | true |

The groups are spec 3.9: attack damage is Melee, Projectile and Explosion. Everything else is body and environment damage and skips Dodge, Block and armor. The three `true` values are the spec's own examples of damage with no instigator that inherits the most recent enemy (3.10: "a fall, debris or drowning"). `raisesHitEvent` decides whether a hit of that type raises `Cosmetic.Event.Combat.Hit`, which the camera reacts to: it is **true** for every attack and for the one-off impacts (a fall, debris), and **false** for the drains that tick, so poison does not shake the camera every second. These values are PROPOSED (D15). To change one, edit the table; no code changes. **If you created the table from the v1 or v1.1 CSV, delete it and re-import `DT_DamageTypes.csv`** (the row struct gained a column). To change a value later, open the table and edit the cell, or edit the CSV and use right-click, **Reimport** on the asset.

### 2.4 Editor: point the framework at the data

1. Open **Project Settings** (Edit, Project Settings).
2. In the list on the left, under **GAME**, click **Awaken Combat**. The page is titled "Game - Awaken Combat". (Type "Awaken Combat" in the search box at the top if you cannot find it.)
3. Fill the fields in the three sections below. Click the drop-down of each field and pick the asset by name.

| Section | Field | Set it to | Made in |
|---|---|---|---|
| **Data** | Tuning | `DA_CombatTuning` | Step 2.3, item 1 |
| **Data** | Hit Zones | `DA_HitZoneMultipliers` | Step 2.3, item 2 |
| **Data** | Damage Type Table | `DT_DamageTypes` | Step 2.3, item 3 |
| **Input** | Attack Action | `IA_Attack` | Step 5.4. Leave it empty until you have made `IA_Attack`. |
| **Projectiles** | Projectile Class | `AwakenProjectile` (the C++ class, no icon), or empty. It is only for an optional Blueprint child of `AAwakenProjectile` with a mesh or a trail: an empty field uses the C++ class. | Step 4.4 (C++) |
| **Projectiles** | Projectile Pool Size | `32` (the default) | not an asset |

4. The page shows "These settings are saved in DefaultGame.ini, which is currently writable." When you change a field, a small reset arrow appears at the right end of its row. Nothing else needs saving by hand.
5. **Commit `Config/DefaultGame.ini`.** That is where the settings are written.

Check: all three **Data** fields show an asset name. If one is empty, the matching test fails (the damage-type table test now fails instead of skipping when `DT_DamageTypes` is not assigned).

---

## Step 3: The two seams (and the Difficulty multiplier)

### 3.1 New files

**New file** `Source/TheAwaken/Public/CombatFramework/03Interfaces/BPI_CombatFaction.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_CombatFaction.generated.h"

class AActor;

// The seam Combat uses to ask the faction system (Doc B12) two questions (R03 3.7 steps 1 and 5, 3.12). Doc00 4.2: no direct reference to a framework that is not built.
// Doc B12 registers the real implementation with UInventoryServices::registerSeam; until then UStubCombatFaction answers.
UINTERFACE(BlueprintType)
class UBPI_CombatFaction : public UInterface{
    GENERATED_BODY()
};

class IBPI_CombatFaction{
    GENERATED_BODY()

public:
    // A friendly NPC cannot be damaged by a player (step 1).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isFriendlyNpc(AActor* actor);

    // An enemy source gets the difficulty damage multiplier (step 5), and a hit between a player and an enemy can splash blood (3.12).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isEnemy(AActor* actor);
};
```

**New file** `Source/TheAwaken/Public/CombatFramework/03Interfaces/BPI_CombatNoise.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BPI_CombatNoise.generated.h"

class AActor;

// The seam for the hearing stimulus of a firearm shot (R03 3.4a). Doc B12 owns the hearing entry point.
// The Interaction framework still logs a PLACEHOLDER line for the same hook, so this one is a seam too, not a call into B12.
UINTERFACE(BlueprintType)
class UBPI_CombatNoise : public UInterface{
    GENERATED_BODY()
};

class IBPI_CombatNoise{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void reportNoise(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator);
};
```

### 3.2 Difficulty: nothing to edit (Doc B13 is built)

Step 5 of the damage order needs an enemy damage multiplier. Earlier versions of this guide added a TEMPORARY `getEnemyDamageMultiplier` that returned 1.0 to the temporary `UDifficultySubsystem`. Doc B13 has since replaced that subsystem. `UDifficultySubsystem::getEnemyDamageMultiplier(const UObject* worldContext)` now exists in `DifficultySubsystem.h` and `.cpp`, reads `enemyDamageMultiplier` from the active profile, and returns 1.0 when there is no subsystem or no profile. `CombatComponentDamage.cpp` calls it once at step 5. **Do not add the old stub function: it would be a duplicate definition.**

### 3.3 Compile point 3

Build. Expect no errors. This is where UHT generates the two interface classes.

---

## Step 4: The Combat component, the library, the services and the projectile

This is the heart of the framework, and the only step that is one large compile. **Add all of 4.1 to 4.8, then build once (4.9).** The files depend on each other, so a build in the middle would fail for reasons that are not errors.

### 4.0 How a hit flows

```
owning client                         host
-------------                         ----
IA_Attack press
  canAttack? swing timer?
  onAttackStarted  (swing plays now)
  FS_HitReport(aim origin, direction) ----> serverRequestAttack
                                              requestAttack
                                                weapon is Melee? canAttack? aim origin near the eye? rate ok?
                                                sweepMelee (host's own sweep, a fan of rays across the arc)
                                                  strikeTarget -> UCombatLibrary::applyDamage -> victim's applyDamage
                                                  wear on the weapon (applyDurabilityLoss)
                                                  melee noise (Noise.Fight) through the noise seam
bow: GA_WeaponCharge ------------------>  beginWeaponCharge (host owns the draw, replicated)
     release ---- FS_HitReport --------->  requestReleaseCharge -> spend arrow -> AAwakenProjectile
firearm: IA_Attack --------------------->  requestFireShot -> spend round -> bullet, recoil, noise
```

The damage order (spec 3.7) is shared between Combat and Stats:

| Step | What | Where it runs |
|---|---|---|
| 1 | Refuse: dead, Incapacitated, dialogue, dev God, friendly NPC hit by a player | `UCombatComponent::isTargetProtected` (Stats refuses the same things again as a safety net) |
| 2 | Dodge: attack damage only | `applyDamage` |
| zone | Hit zone multiplier (after 2, before 3) | `applyDamage`: the victim's NPC profile `hitZoneMap` first (`UAINPCLibrary::findHitZoneFor`, Doc B12), else `DA_HitZoneMultipliers::getZoneForBone`; then `CombatMath::applyZone` |
| 3 | Block: attack damage only, front arc only | `applyDamage`, `CombatMath::applyBlock` |
| 4 | Weapon arithmetic and the minimum: attack damage only | `applyDamage`; a player target goes through `UBFL_Equipment::applyAttackToGear` |
| 5 | Difficulty multiplier for an enemy source | `applyDamage` |
| 6 | Write health | `UStatsLibrary::modifyHP` |
| 7 | Floor (Peaceful) | **Stats**, inside the write |
| 8 | Depletion hook | **Stats** calls `onHealthDepleted`, inside the write |
| 9 | Events: `Combat.DamageApplied`, then `Combat.HPDepleted` | `applyDamage` |

### 4.1 `UCombatLibrary`: the public entry points

**New file** `Source/TheAwaken/Public/CombatFramework/CombatLibrary.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatLibrary.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCombat, Log, All);   // Doc B22 assigns this category to Doc R03

class AActor;
class APlayerState;
class UCombatComponent;
class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UGameplayMessageSubsystem;
struct FHitResult;

// Doc R03 entry points for the other frameworks. Everything that changes state is server only.
UCLASS()
class THEAWAKEN_API UCombatLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // ---- data. A missing asset falls back to the built-in defaults and logs one Warning (Doc00 2.7) ----
    static const UDA_CombatTuning* getTuning();
    static const UDA_HitZoneMultipliers* getHitZones();
    static const UDataTable* getDamageTypeTable();
    // True when DT_DamageTypes has a row for the tag. Used by the data check.
    static bool hasDamageTypeRow(const FGameplayTag& damageTypeTag);
    // Never fails: a tag with no row answers the default row (BodyAndEnvironment) and logs one Error per tag.
    static FS_DamageTypeRow getDamageTypeRow(const FGameplayTag& damageTypeTag);

    // ---- damage ----
    // R03 3.7. The one entry for every damage source: weapons, falls, debris, survival drains, traps. Server only.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Combat")
    static FS_DamageResult applyDamage(AActor* victim, const FS_DamageEvent& damageEvent);

    // R03 3.2: a bomb. Every character in the radius goes through the normal damage order as DamageType.Explosion (flat damage, no falloff: PROPOSED).
    // Returns how many targets took the hit. Damage to building pieces goes to Doc B01 (not built).
    static int32 applyExplosion(const UObject* worldContext, const FVector& center, float radius, float damage, AActor* instigator, FName weaponItemId);

    // R03 3.10. Called by Doc B02 for a player: at the end of the bleed-out in co-op, at once in single-player.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Combat")
    static void confirmDeath(AActor* victim, AActor* instigator, FGameplayTag damageTypeTag);

    // ---- helpers ----
    // The Combat component of a pawn, or of the pawn of a PlayerState. Null for anything that is not a character.
    static UCombatComponent* findCombat(AActor* actor);
    // The PlayerState of a pawn, a controller or a PlayerState. Null for an NPC.
    static APlayerState* getPlayerState(const AActor* actor);
    static bool isPlayerActor(const AActor* actor);
    // The bone a hit landed on: the one the trace reported, or else the bone nearest to the impact point.
    static FName findHitBone(const AActor* victim, const FHitResult& hit);
    static UGameplayMessageSubsystem* getMessages(const UObject* worldContext);
    // Raises one event on the cosmetic channel (Doc B21). ownerActor is exempt from the distance limit (the victim of a hit).
    static void raiseCosmetic(const UObject* worldContext, const FGameplayTag& eventTag, const FVector& location, AActor* instigator, float magnitude, AActor* ownerActor);
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatLibrary.cpp`

```cpp
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "StatsFramework/StatsLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

DEFINE_LOG_CATEGORY(LogAwakenCombat);

const UDA_CombatTuning* UCombatLibrary::getTuning(){
    static bool warned = false;
    const UCombatSettings* settings = UCombatSettings::get();
    const UDA_CombatTuning* loaded = settings != nullptr ? settings->tuning.LoadSynchronous() : nullptr;
    if(loaded != nullptr){
        return loaded;
    }
    if(!warned){
        warned = true;
        UE_LOG(LogAwakenCombat, Warning, TEXT("No DA_CombatTuning is set in Project Settings -> Game -> Awaken Combat. The built-in defaults are used."));
    }
    return GetDefault<UDA_CombatTuning>();
}

const UDA_HitZoneMultipliers* UCombatLibrary::getHitZones(){
    static bool warned = false;
    const UCombatSettings* settings = UCombatSettings::get();
    const UDA_HitZoneMultipliers* loaded = settings != nullptr ? settings->hitZones.LoadSynchronous() : nullptr;
    if(loaded != nullptr){
        return loaded;
    }
    if(!warned){
        warned = true;
        UE_LOG(LogAwakenCombat, Warning, TEXT("No DA_HitZoneMultipliers is set in Project Settings -> Game -> Awaken Combat. The built-in defaults are used."));
    }
    return GetDefault<UDA_HitZoneMultipliers>();
}

const UDataTable* UCombatLibrary::getDamageTypeTable(){
    const UCombatSettings* settings = UCombatSettings::get();
    return settings != nullptr ? settings->damageTypeTable.LoadSynchronous() : nullptr;
}

namespace{
    // OPT-CMB-003: the rows are read into a tag-keyed map once per table, instead of building an FName from a string and searching the
    // table 2 to 3 times per hit. Rebuilt when the table object changes (and, in the editor, when its rows are edited).
    struct FDamageTypeCache{
        TWeakObjectPtr<const UDataTable> table;
        bool built = false;
        bool boundChange = false;
        TMap<FGameplayTag, FS_DamageTypeRow> rows;
    };

    FDamageTypeCache& damageTypeCache(){
        static FDamageTypeCache cache;
        return cache;
    }

    const TMap<FGameplayTag, FS_DamageTypeRow>& cachedDamageTypeRows(){
        FDamageTypeCache& cache = damageTypeCache();
        const UDataTable* table = UCombatLibrary::getDamageTypeTable();
        if(!cache.built || cache.table.Get() != table){
            cache.rows.Reset();
            cache.table = table;
            cache.built = true;
            cache.boundChange = false;
            if(table != nullptr){
                table->ForeachRow<FS_DamageTypeRow>(TEXT("DamageTypeCache"), [&cache](const FName& rowName, const FS_DamageTypeRow& row){
                    const FGameplayTag tag = FGameplayTag::RequestGameplayTag(rowName, false);
                    if(tag.IsValid()){
                        cache.rows.Add(tag, row);
                    }
                });
            }
        }
#if WITH_EDITOR
        if(table != nullptr && !cache.boundChange){
            const_cast<UDataTable*>(table)->OnDataTableChanged().AddLambda([](){
                damageTypeCache().built = false;
            });
            cache.boundChange = true;
        }
#endif
        return cache.rows;
    }

    // R03 3.9 fixes these three as attacks. A missing row must not quietly turn an attack into environment damage (SIM-COMBAT-001).
    bool isFixedAttackTag(const FGameplayTag& tag){
        return tag.MatchesTag(T_DamageType_Melee) || tag.MatchesTag(T_DamageType_Projectile) || tag.MatchesTag(T_DamageType_Explosion);
    }
}

bool UCombatLibrary::hasDamageTypeRow(const FGameplayTag& damageTypeTag){
    return damageTypeTag.IsValid() && cachedDamageTypeRows().Contains(damageTypeTag);
}

FS_DamageTypeRow UCombatLibrary::getDamageTypeRow(const FGameplayTag& damageTypeTag){
    static TSet<FGameplayTag> reported;
    if(const FS_DamageTypeRow* row = damageTypeTag.IsValid() ? cachedDamageTypeRows().Find(damageTypeTag) : nullptr){
        return *row;
    }
    FS_DamageTypeRow fallback;
    const bool fixedAttack = isFixedAttackTag(damageTypeTag);
    if(fixedAttack){
        fallback.group = E_DamageGroup::Attack;   // fail closed: the attack steps of the damage order still run
    }
    if(!reported.Contains(damageTypeTag)){
        reported.Add(damageTypeTag);
        if(fixedAttack){
            UE_LOG(LogAwakenCombat, Error, TEXT("DT_DamageTypes has no row for the attack tag '%s' (or the table is not set in Project Settings). It is treated as an attack."), *damageTypeTag.ToString());
#if !UE_BUILD_SHIPPING
            ensureMsgf(false, TEXT("DT_DamageTypes is missing the row for %s, which R03 3.9 fixes as an attack. See LogAwakenCombat."), *damageTypeTag.ToString());
#endif
        }else{
            UE_LOG(LogAwakenCombat, Error, TEXT("DT_DamageTypes has no row for '%s' (or the table is not set in Project Settings). It is treated as body and environment damage."), *damageTypeTag.ToString());
        }
    }
    return fallback;
}

FS_DamageResult UCombatLibrary::applyDamage(AActor* victim, const FS_DamageEvent& damageEvent){
    UCombatComponent* combat = findCombat(victim);
    if(combat == nullptr){
        FS_DamageResult result;
        result.isRefused = true;
        result.failReason = T_Combat_FailReason_InvalidRequest.GetTag();
        UE_LOG(LogAwakenCombat, Warning, TEXT("applyDamage refused: %s has no Combat component"), *GetNameSafe(victim));
        return result;
    }
    return combat->applyDamage(damageEvent);
}

int32 UCombatLibrary::applyExplosion(const UObject* worldContext, const FVector& center, float radius, float damage, AActor* instigator, FName weaponItemId){
    UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    if(world == nullptr || world->GetNetMode() == NM_Client || radius <= 0.0f){
        return 0;
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, center, FQuat::Identity, objects, FCollisionShape::MakeSphere(radius));

    TSet<AActor*> done;
    int32 hits = 0;
    for(const FOverlapResult& overlap : overlaps){
        AActor* target = overlap.GetActor();
        if(target == nullptr || done.Contains(target) || findCombat(target) == nullptr){
            continue;
        }
        done.Add(target);
        FS_DamageEvent damageEvent;
        damageEvent.instigator = instigator;
        damageEvent.victim = target;
        damageEvent.amountBefore = damage;
        damageEvent.damageTypeTag = T_DamageType_Explosion.GetTag();
        damageEvent.weaponItemId = weaponItemId;
        damageEvent.hitLocation = target->GetActorLocation();
        damageEvent.hitDirection = (target->GetActorLocation() - center).GetSafeNormal();
        if(!applyDamage(target, damageEvent).isRefused){
            hits++;
        }
    }
    return hits;
}

void UCombatLibrary::confirmDeath(AActor* victim, AActor* instigator, FGameplayTag damageTypeTag){
    UCombatComponent* combat = findCombat(victim);
    if(combat != nullptr){
        combat->confirmDeath(victim, instigator, damageTypeTag);
    }
}

UCombatComponent* UCombatLibrary::findCombat(AActor* actor){
    return UStatsLibrary::findCombatComponent(actor);
}

APlayerState* UCombatLibrary::getPlayerState(const AActor* actor){
    APlayerState* playerState = nullptr;
    if(const APlayerState* direct = Cast<APlayerState>(actor)){
        playerState = const_cast<APlayerState*>(direct);
    }else if(const APawn* pawn = Cast<APawn>(actor)){
        playerState = pawn->GetPlayerState();
    }else if(const AController* controller = Cast<AController>(actor)){
        playerState = controller->PlayerState;
    }
    // An AI controller can be given a PlayerState too (a bot). It is an NPC: it takes the NPC armor path and is not a player for blood or friendly fire.
    return (playerState != nullptr && !playerState->IsABot()) ? playerState : nullptr;
}

bool UCombatLibrary::isPlayerActor(const AActor* actor){
    return getPlayerState(actor) != nullptr;
}

FName UCombatLibrary::findHitBone(const AActor* victim, const FHitResult& hit){
    if(!hit.BoneName.IsNone()){
        return hit.BoneName;
    }
    const ACharacter* character = Cast<ACharacter>(victim);
    const USkeletalMeshComponent* mesh = character != nullptr ? character->GetMesh() : nullptr;
    // A character with no skeletal mesh asset (a bare capsule) has no bones: the hit counts as Torso.
    return (mesh != nullptr && mesh->GetNumBones() > 0) ? mesh->FindClosestBone(hit.ImpactPoint) : FName();
}

UGameplayMessageSubsystem* UCombatLibrary::getMessages(const UObject* worldContext){
    // Not UGameplayMessageSubsystem::Get(...): it asserts when the game instance is already gone (world teardown).
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

void UCombatLibrary::raiseCosmetic(const UObject* worldContext, const FGameplayTag& eventTag, const FVector& location, AActor* instigator, float magnitude, AActor* ownerActor){
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(worldContext);
    if(cosmetics == nullptr){
        return;
    }
    FS_CosmeticEvent cosmeticEvent;
    cosmeticEvent.eventTag = eventTag;
    cosmeticEvent.location = location;
    cosmeticEvent.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    cosmeticEvent.magnitude = magnitude;
    const APawn* ownerPawn = Cast<APawn>(ownerActor);
    cosmetics->raiseCosmeticEvent(cosmeticEvent, ownerPawn != nullptr ? ownerPawn->GetController() : nullptr);
}
```

### 4.2 The two stubs (fallbacks that Doc B12 replaces)

**New file** `Source/TheAwaken/Private/CombatFramework/Stubs/CombatStubs.h`

```cpp
// Private/CombatFramework/Stubs/CombatStubs.h (TEMPORARY)
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CombatStubs.generated.h"

// Answers only when Doc B12 did not register (UAIServices replaces it when Doc B12 is initialized). A pawn tagged "Awaken.FriendlyNpc"
// (an Actor Tag) counts as a friendly NPC; any other pawn with no PlayerState counts as an enemy. Combat's self-test swaps it in for its run.
UCLASS()
class UStubCombatFaction : public UObject, public IBPI_CombatFaction{
    GENERATED_BODY()

public:
    virtual bool isFriendlyNpc_Implementation(AActor* actor) override;
    virtual bool isEnemy_Implementation(AActor* actor) override;
};

// Answers only when Doc B12 did not register (UAIServices replaces it when Doc B12 is initialized). Logs the stimulus and does nothing else.
UCLASS()
class UStubCombatNoise : public UObject, public IBPI_CombatNoise{
    GENERATED_BODY()

public:
    virtual void reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator) override;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/Stubs/CombatStubs.cpp`

```cpp
// TEMPORARY STUBS: see CombatStubs.h for the owner of each.
#include "CombatFramework/Stubs/CombatStubs.h"
#include "CombatFramework/CombatLibrary.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

bool UStubCombatFaction::isFriendlyNpc_Implementation(AActor* actor){
    return actor != nullptr && actor->ActorHasTag(FName(TEXT("Awaken.FriendlyNpc")));
}

bool UStubCombatFaction::isEnemy_Implementation(AActor* actor){
    const APawn* pawn = Cast<APawn>(actor);
    return pawn != nullptr && pawn->GetPlayerState() == nullptr && !actor->ActorHasTag(FName(TEXT("Awaken.FriendlyNpc")));
}

void UStubCombatNoise::reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator){
    UE_LOG(LogAwakenCombat, Log, TEXT("hearing stimulus (stub, Doc B12 not registered): %s at %s, loudness %.2f, tag %s"), *GetNameSafe(instigator), *location.ToCompactString(), loudness, *noiseTag.ToString());
}
```

### 4.3 `UCombatServices`: replaces the Inventory health stub (and is the throw-impact sink)

Since v1.3 this class also implements `IBPI_ThrowImpactSink` (K18) and registers itself for it, replacing B07's stub sink. A thrown item that hits goes through `UCombatLibrary::applyDamage` as `DamageType.Projectile`; if the target has no Combat component the hit is routed like a melee hit (`routeHitToObject`); a thrown weapon uses its own `damage` and loses `durabilityLossPerUse`, and one that reaches 0 durability returns false (it does not land). **Since v1.4 a bomb** (an item whose `explosionRadius` is above 0, Step 4.3a) is handled first: the sink calls `UCombatLibrary::applyExplosion` at the landing point with the item's `explosionRadius` and `explosionDamage`, skips the plain impact (no double damage), and returns false because the bomb is spent.

**New file** `Source/TheAwaken/Public/CombatFramework/CombatServices.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CarryEncumbranceFramework/03Interfaces/BPI_ThrowImpactSink.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_HealthService.h"
#include "CombatServices.generated.h"

class APlayerState;
class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UInventoryServices;

// Doc R03 as a service provider, in the same pattern as UEquipmentServices:
//  - it REPLACES Doc R01's UStubHealthService, so a medicine heals through Stats and spoiled food hurts through the damage order (R01 3.2a, 3.9);
//  - it registers the two outgoing seams of Combat (faction and noise) with a stub each, unless Doc B12 registered first.
UCLASS()
class THEAWAKEN_API UCombatServices : public UGameInstanceSubsystem, public IBPI_HealthService, public IBPI_ThrowImpactSink{
    GENERATED_BODY()

public:
    // K18 (PROBLEMS_AND_ACTIONS row 32): Doc R03's real IBPI_ThrowImpactSink. A thrown item that hits goes through the normal damage
    // order as ATTACK damage (R03 3.9; DamageType.Projectile, a body in flight) with the thrower as instigator; a thrown weapon uses its
    // own damage (R03 3.2) and loses one use (R03 3.5). False = it broke and must not land.
    virtual bool applyThrowImpact_Implementation(AActor* target, AActor* thrower, FS_InventoryEntry& entry, float damage, FVector location) override;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UCombatServices* get(const UObject* worldContext);

    // ---- IBPI_HealthService: the seam Doc R01 calls ----
    virtual void healPlayer_Implementation(APlayerState* player, float amount, FGameplayTag sourceTag) override;
    virtual void damagePlayer_Implementation(APlayerState* player, float amount, FGameplayTag damageTypeTag) override;

    // ---- facade over the outgoing seams (Query / Command) ----
    bool isFriendlyNpc(AActor* actor) const;
    bool isEnemy(AActor* actor) const;
    void reportNoise(const FVector& location, float loudness, const FGameplayTag& noiseTag, AActor* instigator) const;

private:
    UInventoryServices* getRegistry() const;

    // The three data assets are loaded once here and held, so the first hit of a session does not stall on a synchronous load,
    // and the garbage collector cannot drop an asset that only a soft reference in the settings points at (UCombatLibrary reads them through the settings).
    UPROPERTY()
    TObjectPtr<UDA_CombatTuning> tuningAsset;
    UPROPERTY()
    TObjectPtr<UDA_HitZoneMultipliers> hitZonesAsset;
    UPROPERTY()
    TObjectPtr<UDataTable> damageTypeTableAsset;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatServices.cpp`

```cpp
#include "CombatFramework/CombatServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CombatFramework/Stubs/CombatStubs.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void UCombatServices::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // R01's services must exist first: its Initialize registers its own stubs, and this one replaces one of them.
    Collection.InitializeDependency<UInventoryServices>();

    UInventoryServices* registry = getRegistry();
    if(registry == nullptr){
        UE_LOG(LogAwakenCombat, Error, TEXT("Combat framework: UInventoryServices is missing"));
        return;
    }
    // Default each outgoing seam to its stub, unless a real framework registered first.
    if(registry->getSeam(UBPI_CombatFaction::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CombatFaction::StaticClass(), NewObject<UStubCombatFaction>(this));
    }
    if(registry->getSeam(UBPI_CombatNoise::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CombatNoise::StaticClass(), NewObject<UStubCombatNoise>(this));
    }
    // Replace R01's UStubHealthService with the real implementation.
    registry->registerSeam(UBPI_HealthService::StaticClass(), this);
    // K18: replace B07's UStubThrowImpactSink (B07 registers it only when nobody registered first).
    registry->registerSeam(UBPI_ThrowImpactSink::StaticClass(), this);

    // Load the data once and hold it. An asset that is not set stays null here, and UCombatLibrary then warns once and uses the built-in defaults.
    const UCombatSettings* settings = UCombatSettings::get();
    if(settings != nullptr){
        tuningAsset = settings->tuning.LoadSynchronous();
        hitZonesAsset = settings->hitZones.LoadSynchronous();
        damageTypeTableAsset = settings->damageTypeTable.LoadSynchronous();
    }
    UE_LOG(LogAwakenCombat, Log, TEXT("Combat framework started"));
}

UCombatServices* UCombatServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    if(gameInstance == nullptr){
        return nullptr;
    }
    return gameInstance->GetSubsystem<UCombatServices>();
}

UInventoryServices* UCombatServices::getRegistry() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UInventoryServices>() : nullptr;
}

void UCombatServices::healPlayer_Implementation(APlayerState* player, float amount, FGameplayTag sourceTag){
    if(player == nullptr || amount <= 0.0f){
        return;
    }
    // Positive delta is healing (R08 S2). The Ability System Component lives on the PlayerState.
    UStatsLibrary::modifyHP(player, amount, sourceTag, nullptr);
}

void UCombatServices::damagePlayer_Implementation(APlayerState* player, float amount, FGameplayTag damageTypeTag){
    AActor* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr || amount <= 0.0f){
        return;
    }
    // R01 3.2a: the normal damage path of R03 3.7, so the dialogue refusal and the Peaceful floor apply.
    FS_DamageEvent damageEvent;
    damageEvent.victim = pawn;
    damageEvent.amountBefore = amount;
    damageEvent.damageTypeTag = damageTypeTag;
    damageEvent.hitLocation = pawn->GetActorLocation();
    UCombatLibrary::applyDamage(pawn, damageEvent);
}

bool UCombatServices::isFriendlyNpc(AActor* actor) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
    return seam != nullptr && IBPI_CombatFaction::Execute_isFriendlyNpc(seam, actor);
}

bool UCombatServices::isEnemy(AActor* actor) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
    return seam != nullptr && IBPI_CombatFaction::Execute_isEnemy(seam, actor);
}

void UCombatServices::reportNoise(const FVector& location, float loudness, const FGameplayTag& noiseTag, AActor* instigator) const{
    const UInventoryServices* registry = getRegistry();
    UObject* seam = registry != nullptr ? registry->getSeam(UBPI_CombatNoise::StaticClass()) : nullptr;
    if(seam != nullptr){
        IBPI_CombatNoise::Execute_reportNoise(seam, location, loudness, noiseTag, instigator);
    }
}

bool UCombatServices::applyThrowImpact_Implementation(AActor* target, AActor* thrower, FS_InventoryEntry& entry, float damage, FVector location){
    if(target == nullptr || !target->HasAuthority()){
        return true;   // nothing to hit, or not the host: the item lands
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(entry.itemId) : nullptr;
    const bool isWeapon = definition != nullptr && definition->weaponType == E_WeaponType::Thrown;

    // R03 v1.4 (OI-14): a bomb explodes where it lands. The blast hits everyone in the radius through the normal damage order
    // (DamageType.Explosion), so the plain impact below is skipped (no double damage) and the bomb is spent.
    if(definition != nullptr && definition->explosionRadius > 0.0f){
        UCombatLibrary::applyExplosion(target, location, definition->explosionRadius, definition->explosionDamage, thrower, entry.itemId);
        return false;
    }

    FS_DamageEvent damageEvent;
    damageEvent.instigator = thrower;
    damageEvent.victim = target;
    damageEvent.amountBefore = isWeapon ? definition->damage : damage;   // R03 3.2: a thrown weapon hits with its own damage
    damageEvent.damageTypeTag = T_DamageType_Projectile.GetTag();     // R03 3.9: attack damage; a thrown body in flight
    damageEvent.weaponItemId = entry.itemId;
    damageEvent.hitLocation = location;
    damageEvent.hitDirection = thrower != nullptr ? (location - thrower->GetActorLocation()).GetSafeNormal() : FVector::ZeroVector;
    if(damageEvent.amountBefore > 0.0f){
        if(UCombatLibrary::findCombat(target) != nullptr){
            UCombatLibrary::applyDamage(target, damageEvent);
        }else if(UCombatComponent* throwerCombat = UCombatLibrary::findCombat(thrower)){
            throwerCombat->routeHitToObject(target, damageEvent);   // a tree, a piece, a corpse: the same routing as a melee hit
        }
    }
    // R03 3.5: a thrown weapon loses one use. An unbreakable one (-1) or one with no durability (0) is skipped.
    if(isWeapon && definition->hasDurability() && definition->durabilityLossPerUse > 0.0f && entry.state.durability > 0.0f){
        entry.state.durability = FMath::Max(0.0f, entry.state.durability - definition->durabilityLossPerUse);
        if(entry.state.durability <= 0.0f){
            UE_LOG(LogAwakenCombat, Log, TEXT("Thrown weapon %s broke on impact"), *entry.itemId.ToString());
            return false;   // broken: it does not land
        }
    }
    return true;
}
```

### 4.3a Edit `UDA_ItemDefinition.h`: two fields for a thrown bomb (v1.4)

The bomb check in 4.3 reads two new fields, so this edit has to be in before Compile point 4. **The item definition belongs to Doc R01, so add the same two fields to the R01 guide** (it lists them from v1.1 on). **Edit** `Public/ItemInventoryFramework/UDA_ItemDefinition.h`. Find:

```cpp
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Firearm") float recoilYaw = 0.0f;
```

Add directly under it:

```cpp
    // Thrown bomb (R03 v1.4, names PROPOSED). 0 = not a bomb. Above 0 = the blast radius in cm: on impact Doc R03 runs
    // UCombatLibrary::applyExplosion there (flat damage, no falloff) and the thrown item is spent (it does not land as a loose item).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Thrown", meta = (ClampMin = "0")) float explosionRadius = 0.0f;
    // Damage of the blast to every character inside explosionRadius. Only read when explosionRadius is above 0.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Thrown", meta = (ClampMin = "0", EditCondition = "explosionRadius > 0")) float explosionDamage = 0.0f;
```

Both default to 0, so no existing item changes. To make a bomb, give an item `weaponType` Thrown (or any throwable item), `explosionRadius` 300 and `explosionDamage` 40 as a first test.

### 4.3b OPT-CMB-001: what the preload covers (v1.4)

There is **no Combat file for this**. `UAwakenPreloadSubsystem` (LoadingScreenFramework, started by B16 behind the loading cover) does two things, and both reach Combat:

* **Phase 1b** walks every `UDeveloperSettings` class of the module. `UCombatSettings` is one, so `tuning`, `hitZones`, `damageTypeTable`, `attackAction` and `projectileClass` are loaded before play. These are the `LoadSynchronous` calls in `CombatLibrary.cpp` (the tuning, hit-zone and damage-table getters), `CombatServices.cpp`, `CombatComponent.cpp` (the attack action) and `AwakenProjectile.cpp` (the projectile class). A `LoadSynchronous` on an asset that is already loaded returns at once.
* **Phases 1a and 2** load every primary data asset of the module (the item definitions) and then the assets they name, so an ammo `worldMesh` (`CombatVisualSubsystem.cpp`, `AwakenProjectile.cpp`) is loaded too.

Two things to check in your project, because the preload cannot know them: that your item definitions are registered as a **primary asset type** in Project Settings, Asset Manager (otherwise ammo meshes are not preloaded), and that the log shows `Preload phase 1: N data asset(s) and setting reference(s)` at startup. I did not check whether the rows of `DT_DamageTypes` hold soft references (the walker reads object properties, not DataTable rows).

### 4.4 `AAwakenProjectile`: arrows and bullets (amended Dec 18, 2026: pooled, no replication)

The text below is the file as it is in the project. It replaces the v1 to v1.2 version, which replicated `ammoItemId` and set `bReplicates` for arrows.

**Replace the whole file** `Source/TheAwaken/Public/CombatFramework/AwakenProjectile.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AwakenProjectile.generated.h"

class UStaticMeshComponent;
struct FHitResult;

// Doc R03 3.4 and 3.4a: one arrow or one bullet in flight. The server moves it in steps and each step sweeps from the previous position to the new one,
// so a fast bullet cannot pass through a thin target. The hit goes through the same damage order as a melee hit (DamageType.Projectile).
// D9 (FIX-18): no projectile replicates. The host's arrow is the only one that hits; it is hidden, and every machine (the host's own player
// included) draws a local copy from the Cosmetic.Event.Combat.ArrowLaunched event (start point, velocity, gravity, ammo id). A bullet was
// already host-only: other players see and hear the shot through the cosmetic channel (3.4a).
UCLASS()
class THEAWAKEN_API AAwakenProjectile : public AActor{
    GENERATED_BODY()

public:
    AAwakenProjectile();

    // Server. Returns null when the data cannot make a flight (no speed or no range).
    static AAwakenProjectile* spawn(UWorld* world, const FS_ProjectileSetup& newSetup);
    // Any machine (D9). A visual copy of an arrow from its launch event: it flies the same path and vanishes on the first hit.
    static AAwakenProjectile* spawnCosmetic(UWorld* world, const struct FS_CosmeticEvent& event, AActor* shooter);
    static AAwakenProjectile* acquireFromPool(UWorld* world, TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner);

    virtual void Tick(float deltaTime) override;
    // The world kill height ends a pooled projectile like any other finish (D9 rule 5), instead of destroying it.
    virtual void FellOutOfWorld(const class UDamageType& damageType) override;

    // D9: a pooled projectile runs BeginPlay once only. A Blueprint child that shows something per shot (a trail) does it here.
    UFUNCTION(BlueprintImplementableEvent, Category = "Projectile")
    void onLaunched();

    bool isInFlight() const{
        return isLaunched && !isFinished;
    }

private:
    // Starts one flight (what BeginPlay did before pooling): state reset, tick, hidden host arrow and its launch event, or the visual.
    void launch(const FS_ProjectileSetup& newSetup, const FVector& launchVelocity);
    // Ends the flight and goes back to the pool (D9) instead of Destroy.
    void finish();
    void stepFlight(float deltaTime);
    void impact(const FHitResult& hit);
    void dropArrow(const FVector& location);
    void applyVisual();
    void raiseLaunched() const;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> visual;
    // The ammo item; its worldMesh is the visual.
    FName ammoItemId;

    FS_ProjectileSetup setup;
    FVector velocity = FVector::ZeroVector;
    float travelled = 0.0f;
    float flightSeconds = 0.0f;
    float lifeSecondsLeft = 0.0f;   // the safety net that SetLifeSpan was (a pooled actor must not be destroyed by a life span)
    bool isFinished = false;
    bool isLaunched = false;
};
```

**Replace the whole file** `Source/TheAwaken/Private/CombatFramework/AwakenProjectile.cpp`

```cpp
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/ProjectilePoolSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AAwakenProjectile::AAwakenProjectile(){
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = false;   // D9: launch data, not a replicated actor
    visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    // A static mesh component is Static by default, and a Static root cannot be moved or given a new mesh after BeginPlay.
    // The host moves this actor every tick and applyVisual sets the mesh at runtime, so it must be Movable.
    visual->SetMobility(EComponentMobility::Movable);
    visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetRootComponent(visual);
}

AAwakenProjectile* AAwakenProjectile::spawn(UWorld* world, const FS_ProjectileSetup& newSetup){
    if(world == nullptr || newSetup.speed <= 0.0f || (newSetup.longestRange <= 0.0f && newSetup.maxFlightSeconds <= 0.0f)){
        UE_LOG(LogAwakenCombat, Warning, TEXT("projectile not spawned: no speed or no range in the data"));
        return nullptr;
    }
    // An optional Blueprint child (a mesh, a trail) from the settings; otherwise the C++ class.
    TSubclassOf<AAwakenProjectile> projectileClass = AAwakenProjectile::StaticClass();
    const UCombatSettings* settings = UCombatSettings::get();
    if(settings != nullptr && !settings->projectileClass.IsNull()){
        UClass* loaded = settings->projectileClass.LoadSynchronous();
        if(loaded != nullptr){
            projectileClass = loaded;
        }
    }
    const FTransform transform(newSetup.direction.Rotation(), newSetup.location);
    AAwakenProjectile* projectile = acquireFromPool(world, projectileClass, transform, newSetup.shooter.Get());
    if(projectile == nullptr){
        return nullptr;
    }
    projectile->launch(newSetup, newSetup.direction.GetSafeNormal() * newSetup.speed);
    return projectile;
}

AAwakenProjectile* AAwakenProjectile::acquireFromPool(UWorld* world, TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner){
    // D9 rule 1: pooled. Without the pool (a world type it does not run in) a plain spawn.
    if(UProjectilePoolSubsystem* pool = UProjectilePoolSubsystem::get(world)){
        return pool->acquire(projectileClass, transform, owner);
    }
    FActorSpawnParameters parameters;
    parameters.Owner = owner;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return world->SpawnActor<AAwakenProjectile>(projectileClass, transform, parameters);
}

void AAwakenProjectile::launch(const FS_ProjectileSetup& newSetup, const FVector& launchVelocity){
    setup = newSetup;
    velocity = launchVelocity;
    ammoItemId = newSetup.ammoItemId;
    travelled = 0.0f;
    flightSeconds = 0.0f;
    isFinished = false;
    isLaunched = true;
    // A safety net: it can never outlive its range, or its flight time when it has no range limit.
    lifeSecondsLeft = setup.longestRange > 0.0f ? setup.longestRange / setup.speed + 5.0f : setup.maxFlightSeconds + 1.0f;
    // The host's real projectile, or a local cosmetic copy on any machine. Nothing else exists (D9).
    SetActorTickEnabled(HasAuthority() || setup.isCosmetic);
    if(!setup.isBullet && !setup.isCosmetic){
        // An arrow: the host's copy is never drawn. Every machine draws the copy made from the launch event.
        SetActorHiddenInGame(true);
        raiseLaunched();
    }else{
        applyVisual();
        SetActorHiddenInGame(false);
    }
    onLaunched();
}

void AAwakenProjectile::finish(){
    isFinished = true;
    isLaunched = false;
    if(UProjectilePoolSubsystem* pool = UProjectilePoolSubsystem::get(this)){
        pool->release(this);
        return;
    }
    Destroy();
}

void AAwakenProjectile::FellOutOfWorld(const UDamageType& damageType){
    finish();   // D9 rule 5: the kill height ends an arrow that fell out of the world
}

void AAwakenProjectile::raiseLaunched() const{
    UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this);
    if(cosmetic == nullptr){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = T_Cosmetic_Event_Combat_ArrowLaunched.GetTag();
    event.location = setup.location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(setup.shooter.Get());
    event.magnitude = setup.gravity;
    event.detailId = setup.ammoItemId;
    event.detailVector = velocity;
    cosmetic->raiseCosmeticEvent(event);
}

AAwakenProjectile* AAwakenProjectile::spawnCosmetic(UWorld* world, const FS_CosmeticEvent& event, AActor* shooter){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const FVector launchVelocity = event.detailVector;
    if(world == nullptr || tuning == nullptr || launchVelocity.IsNearlyZero()){
        return nullptr;
    }
    FS_ProjectileSetup copy;
    copy.shooter = shooter;
    copy.ammoItemId = event.detailId;
    copy.location = event.location;
    copy.direction = launchVelocity.GetSafeNormal();
    copy.speed = launchVelocity.Size();
    copy.gravity = event.magnitude;
    copy.maxFlightSeconds = tuning->arrowMaxFlightSeconds;
    copy.hitRadius = tuning->arrowHitRadius;
    copy.isCosmetic = true;
    // Always the C++ class here: a Blueprint child may carry gameplay logic, and a copy must stay visual only.
    const FTransform transform(copy.direction.Rotation(), copy.location);
    AAwakenProjectile* projectile = acquireFromPool(world, AAwakenProjectile::StaticClass(), transform, nullptr);
    if(projectile == nullptr){
        return nullptr;
    }
    projectile->launch(copy, launchVelocity);
    return projectile;
}

void AAwakenProjectile::applyVisual(){
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* ammo = (catalog != nullptr && !ammoItemId.IsNone()) ? catalog->getDefinition(ammoItemId) : nullptr;
    if(ammo == nullptr || visual == nullptr){
        return;
    }
    UStaticMesh* mesh = ammo->worldMesh.LoadSynchronous();
    if(mesh != nullptr){
        visual->SetStaticMesh(mesh);
    }
}

void AAwakenProjectile::Tick(float deltaTime){
    Super::Tick(deltaTime);
    if((HasAuthority() || setup.isCosmetic) && isLaunched && !isFinished){
        stepFlight(deltaTime);
    }
}

void AAwakenProjectile::stepFlight(float deltaTime){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    flightSeconds += deltaTime;
    lifeSecondsLeft -= deltaTime;
    if(lifeSecondsLeft <= 0.0f){
        finish();
        return;
    }
    const bool hasRange = setup.longestRange > 0.0f;
    const float remaining = hasRange ? setup.longestRange - travelled : TNumericLimits<float>::Max();
    if(remaining <= 0.0f || (!hasRange && flightSeconds > setup.maxFlightSeconds)){
        finish();
        return;
    }
    const FVector start = GetActorLocation();
    velocity.Z -= setup.gravity * deltaTime;
    FVector end = start + velocity * deltaTime;
    float stepLength = FVector::Dist(start, end);
    if(stepLength > remaining){
        end = start + velocity.GetSafeNormal() * remaining;
        stepLength = remaining;
    }

    FCollisionQueryParams params(SCENE_QUERY_STAT(CombatProjectile), false, this);
    params.AddIgnoredActor(setup.shooter.Get());
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);

    // R03 3.4a: the step sweeps from the previous position to the new one.
    FHitResult hit;
    if(world->SweepSingleByObjectType(hit, start, end, FQuat::Identity, objects, FCollisionShape::MakeSphere(setup.hitRadius), params)){
        SetActorLocation(hit.Location);
        if(setup.isCosmetic){
            // A copy only shows the flight. The host's arrow decides the hit, and what is left (a loose arrow, a broken one) comes from the host.
            finish();
            return;
        }
        impact(hit);
        return;
    }
    SetActorLocation(end);
    SetActorRotation(velocity.Rotation());
    travelled += stepLength;
}

void AAwakenProjectile::impact(const FHitResult& hit){
    if(isFinished){
        return;
    }
    isFinished = true;
    AActor* hitActor = hit.GetActor();
    AActor* shooter = setup.shooter.Get();
    UCombatComponent* shooterCombat = UCombatLibrary::findCombat(shooter);

    FS_DamageEvent damageEvent;
    damageEvent.instigator = shooter;
    damageEvent.victim = hitActor;
    damageEvent.amountBefore = setup.damage;
    damageEvent.damageTypeTag = T_DamageType_Projectile.GetTag();
    damageEvent.weaponItemId = setup.weaponItemId;
    damageEvent.hitLocation = hit.ImpactPoint;
    damageEvent.hitDirection = velocity.GetSafeNormal();
    damageEvent.hitBone = UCombatLibrary::findHitBone(hitActor, hit);

    if(hitActor != nullptr && UCombatLibrary::findCombat(hitActor) != nullptr){
        const FS_DamageResult result = UCombatLibrary::applyDamage(hitActor, damageEvent);
        // The weapon wears when the hit reached the damage order (R03 3.5). The shooter may have changed weapon since: the instance id still finds it.
        if(!result.isRefused && shooterCombat != nullptr){
            shooterCombat->applyDurabilityLoss(setup.weaponInstanceId, setup.weaponItemId);
        }
    }else if(hitActor != nullptr && shooterCombat != nullptr){
        shooterCombat->routeHitToObject(hitActor, damageEvent);
    }
    if(!setup.isBullet){
        dropArrow(hit.ImpactPoint);
    }
    finish();
}

// R03 3.4: an arrow that landed drops as a loose arrow, unless the data break chance took it. A bullet is never retrieved.
// D9: a broken arrow is shown for a short time on each machine from a cosmetic event; nothing replicates and nothing can be picked up.
void AAwakenProjectile::dropArrow(const FVector& location){
    if(!HasAuthority() || setup.ammoItemId.IsNone()){
        return;
    }
    if(FMath::FRand() < setup.breakChance){
        if(UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this)){
            FS_CosmeticEvent event;
            event.eventTag = T_Cosmetic_Event_Combat_ArrowBroken.GetTag();
            event.location = location;
            event.detailId = setup.ammoItemId;
            event.detailVector = velocity.GetSafeNormal() * 100.0f;
            event.detailYaw = velocity.Rotation().Yaw;
            cosmetic->raiseCosmeticEvent(event);
        }
        return;
    }
    APlayerState* shooterPlayer = UCombatLibrary::getPlayerState(setup.shooter.Get());
    UInventoryServices* services = UInventoryServices::get(this);
    if(shooterPlayer == nullptr || services == nullptr){
        return;
    }
    FS_InventoryEntry entry;
    entry.itemId = setup.ammoItemId;
    entry.totalQuantity = 1;
    services->spawnLooseItem(shooterPlayer, entry, location);
}
```

How a shot now works:

1. `UCombatComponent::spawnProjectileFor` (Step 4, the component) builds an `FS_ProjectileSetup` and calls `AAwakenProjectile::spawn` on the host. `spawn` takes a projectile from the pool (`acquireFromPool`) and calls `launch`.
2. An **arrow** on the host: the actor is hidden, ticks, sweeps from step to step and decides the hit. `launch` calls `raiseLaunched`, which raises `Cosmetic.Event.Combat.ArrowLaunched`. The event carries the start point, the velocity, the gravity (`magnitude`) and the ammo id (`detailId`).
3. On **every machine**, `UCombatVisualSubsystem` (4.4b) receives that event and calls `spawnCosmetic`. The copy flies the same path with `isCosmetic` set, vanishes on its first hit, and never damages or drops anything.
4. A **bullet** is host-only. `applyVisual` shows it on the host. Other players see and hear the shot through the cosmetic channel (R03 3.4a).
5. At the end of a flight `finish` returns the actor to the pool. The kill height (`FellOutOfWorld`) and the safety timer end a flight the same way.
6. A landed arrow drops as a loose arrow unless `breakChance` takes it. A broken arrow raises `Cosmetic.Event.Combat.ArrowBroken` instead (`dropArrow`).

### 4.4a `UProjectilePoolSubsystem` (new, D9 rule 1)

**New file** `Source/TheAwaken/Public/CombatFramework/ProjectilePoolSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProjectilePoolSubsystem.generated.h"

class AAwakenProjectile;

// D9 rule 1: "The host's arrow stops replicating and is pooled." One pool per projectile class, per world, on every machine
// (the host's arrows and bullets, and the local arrow copies of D9). A finished projectile is hidden, stops ticking and waits
// here instead of being destroyed; the next shot of that class reuses it. Size: UCombatSettings::projectilePoolSize per class.
UCLASS()
class THEAWAKEN_API UProjectilePoolSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UProjectilePoolSubsystem* get(const UObject* worldContext);

    virtual void Deinitialize() override;

    // A projectile of exactly this class: a pooled one placed at `transform`, or a new one (spawned, BeginPlay done). Not launched yet.
    AAwakenProjectile* acquire(TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner);
    // Takes a finished projectile back (hidden, no tick, no owner). Destroys it instead when its class pool is full.
    void release(AAwakenProjectile* projectile);

    // Tests and the dev view.
    int32 countPooled(TSubclassOf<AAwakenProjectile> projectileClass) const;
    int32 getSpawnedCount() const{
        return spawnedCount;
    }

private:
    TMap<TObjectPtr<UClass>, TArray<TWeakObjectPtr<AAwakenProjectile>>> pools;
    int32 spawnedCount = 0;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/ProjectilePoolSubsystem.cpp`

```cpp
#include "CombatFramework/ProjectilePoolSubsystem.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/UCombatSettings.h"
#include "Engine/World.h"

UProjectilePoolSubsystem* UProjectilePoolSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UProjectilePoolSubsystem>() : nullptr;
}

void UProjectilePoolSubsystem::Deinitialize(){
    pools.Reset();   // the actors go with the world
    Super::Deinitialize();
}

AAwakenProjectile* UProjectilePoolSubsystem::acquire(TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner){
    UWorld* world = GetWorld();
    if(world == nullptr || projectileClass == nullptr){
        return nullptr;
    }
    if(TArray<TWeakObjectPtr<AAwakenProjectile>>* pool = pools.Find(projectileClass.Get())){
        while(pool->Num() > 0){
            AAwakenProjectile* pooled = pool->Pop(EAllowShrinking::No).Get();
            if(pooled != nullptr && IsValid(pooled)){
                pooled->SetOwner(owner);
                pooled->SetActorTransform(transform, false, nullptr, ETeleportType::TeleportPhysics);
                return pooled;
            }
        }
    }
    FActorSpawnParameters parameters;
    parameters.Owner = owner;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AAwakenProjectile* spawned = world->SpawnActor<AAwakenProjectile>(projectileClass, transform, parameters);
    if(spawned != nullptr){
        spawnedCount++;
    }
    return spawned;
}

void UProjectilePoolSubsystem::release(AAwakenProjectile* projectile){
    if(projectile == nullptr || !IsValid(projectile)){
        return;
    }
    const UWorld* world = GetWorld();
    const UCombatSettings* settings = UCombatSettings::get();
    const int32 limit = settings != nullptr ? settings->projectilePoolSize : 32;
    TArray<TWeakObjectPtr<AAwakenProjectile>>& pool = pools.FindOrAdd(projectile->GetClass());
    if(world == nullptr || world->bIsTearingDown || pool.Num() >= limit){
        projectile->Destroy();
        return;
    }
    projectile->SetActorHiddenInGame(true);
    projectile->SetActorTickEnabled(false);
    projectile->SetOwner(nullptr);
    pool.Add(projectile);
}

int32 UProjectilePoolSubsystem::countPooled(TSubclassOf<AAwakenProjectile> projectileClass) const{
    const TArray<TWeakObjectPtr<AAwakenProjectile>>* pool = pools.Find(projectileClass.Get());
    return pool != nullptr ? pool->Num() : 0;
}
```

### 4.4b `UCombatVisualSubsystem` (new, D9)

**New file** `Source/TheAwaken/Public/CombatFramework/CombatVisualSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CombatVisualSubsystem.generated.h"

struct FS_CosmeticEvent;

// D9 (FIX-18): draws arrows on each machine from cosmetic events, so no projectile actor replicates.
//  - Cosmetic.Event.Combat.ArrowLaunched: a local copy of the arrow flies the host's path (AAwakenProjectile::spawnCosmetic).
//  - Cosmetic.Event.Combat.ArrowBroken: the ammo mesh lies where it landed for brokenArrowLifetimeSeconds, then is gone.
// A dedicated server draws nothing.
UCLASS()
class THEAWAKEN_API UCombatVisualSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

private:
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event);
    void showBrokenArrow(const FS_CosmeticEvent& event);

    FGameplayMessageListenerHandle cosmeticListener;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatVisualSubsystem.cpp`

```cpp
#include "CombatFramework/CombatVisualSubsystem.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

bool UCombatVisualSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCombatVisualSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    if(inWorld.GetNetMode() == NM_DedicatedServer){
        return;
    }
    if(UGameInstance* gameInstance = inWorld.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            cosmeticListener = router->RegisterListener(T_Cosmetic_Received.GetTag(), this, &UCombatVisualSubsystem::onCosmeticReceived);
        }
    }
}

void UCombatVisualSubsystem::Deinitialize(){
    cosmeticListener.Unregister();
    Super::Deinitialize();
}

void UCombatVisualSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    UWorld* world = GetWorld();
    if(world == nullptr || world->bIsTearingDown){
        return;
    }
    if(event.eventTag == T_Cosmetic_Event_Combat_ArrowLaunched){
        const UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this);
        AActor* shooter = cosmetic != nullptr ? cosmetic->findInstigatorActor(event) : nullptr;
        AAwakenProjectile::spawnCosmetic(world, event, shooter);
    }else if(event.eventTag == T_Cosmetic_Event_Combat_ArrowBroken){
        showBrokenArrow(event);
    }
}

void UCombatVisualSubsystem::showBrokenArrow(const FS_CosmeticEvent& event){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* ammo = (catalog != nullptr && !event.detailId.IsNone()) ? catalog->getDefinition(event.detailId) : nullptr;
    if(tuning == nullptr || ammo == nullptr || tuning->brokenArrowLifetimeSeconds <= 0.0f){
        return;
    }
    UStaticMesh* mesh = ammo->worldMesh.LoadSynchronous();
    if(mesh == nullptr){
        return;
    }
    // Stuck along its flight direction, a little into the surface.
    const FVector direction = FVector(event.detailVector).GetSafeNormal();
    const FRotator rotation = direction.IsNearlyZero() ? FRotator(0.0f, event.detailYaw, 0.0f) : direction.Rotation();
    FActorSpawnParameters parameters;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AStaticMeshActor* brokenArrow = GetWorld()->SpawnActor<AStaticMeshActor>(event.location, rotation, parameters);
    if(brokenArrow == nullptr){
        return;
    }
    brokenArrow->SetReplicates(false);
    UStaticMeshComponent* meshComponent = brokenArrow->GetStaticMeshComponent();
    meshComponent->SetMobility(EComponentMobility::Movable);
    meshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    meshComponent->SetCanEverAffectNavigation(false);
    meshComponent->SetStaticMesh(mesh);
    brokenArrow->SetLifeSpan(tuning->brokenArrowLifetimeSeconds);
}
```

The two cosmetic tags (`T_Cosmetic_Event_Combat_ArrowLaunched`, `T_Cosmetic_Event_Combat_ArrowBroken`) are defined in the Cosmetic framework's tag file (`CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h`), not in the Combat tag file.

### 4.5 `UCombatComponent.h`: the final header

**Replace the whole file** `Public/CombatFramework/CombatComponent.h`. Stats and Ability & Action keep working: the five functions they call keep their names and signatures.

**Replace the whole file** `Source/TheAwaken/Public/CombatFramework/CombatComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatComponent.generated.h"

class APawn;
class APlayerState;
class UAbilitySystemComponent;
class UAS_CoreVitals;
class UDA_ItemDefinition;
class UInputComponent;
struct FHitResult;
struct FS_ItemInstanceState;

// Doc R03 4.1. One Combat component on every character (players and NPCs): it resolves that character's attacks and runs the damage order for hits that land on it.
// This is the final version. It replaces the temporary component that Stats (S2) and Ability & Action (A10) were built against.
// The five functions in the first block keep their names and signatures, because those two frameworks already call them.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCombatComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UCombatComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Kept from the temporary component ----
    // Stats calls this from the health attribute's post-effect hook, once, when health reaches zero (R03 3.10). Detecting it there means a
    // periodic effect cannot bypass it. The context carries the instigator, the tags carry the DamageType.* of the effect.
    virtual void onHealthDepleted(const FGameplayEffectContextHandle& context, const FGameplayTagContainer& damageTags);
    // Doc R04 reads this from the abilities that start an attack (R03 3.6, one check for both frameworks).
    virtual bool isAttackAllowed() const;
    // Doc R04 GA_WeaponCharge calls these three (R03 3.4). The server owns the charge; the release is what fires.
    virtual void beginWeaponCharge();
    virtual void releaseWeaponCharge();
    virtual void cancelWeaponCharge();

    // ---- Queries ----
    FVector getAimTraceOrigin() const;
    FVector getAimTraceDirection() const;
    // The weapon every action of this component uses: the held item, or the Unarmed entry when the hand is empty (R03 3.1).
    const UDA_ItemDefinition* getResolvedWeapon() const;
    // R03 3.6: carry lockout, Incapacitated, dialogue, mid-dodge, holding Block, dead. failReason says which.
    bool canAttack(FGameplayTag& failReason) const;
    // GA_WeaponCharge asks this before it starts: a bow or crossbow is wielded and has something to shoot (R03 3.4).
    bool canBeginWeaponCharge(FGameplayTag& failReason) const;
    bool isCharging() const;
    // 0 to 1, computed from the replicated start time on every machine.
    float getChargeFraction() const;
    bool isDeathConfirmed() const;

    // ---- Commands ----
    // Local. Binds the attack press of the owning player (called from AAwakenCharacter::SetupPlayerInputComponent).
    void bindInput(UInputComponent* playerInputComponent);
    // Server. Each returns an empty tag when accepted and the reason tag when refused (Doc02 6).
    FGameplayTag requestAttack(const FS_HitReport& report);
    FGameplayTag requestFireShot(const FS_HitReport& report);
    FGameplayTag requestReleaseCharge(const FS_HitReport& report);
    // Server. R03 3.7: the damage order, steps 1 to 9, for a hit that lands on this character.
    FS_DamageResult applyDamage(const FS_DamageEvent& damageEvent);
    // Server. R03 3.5: wear on the weapon after a successful attack. Raises Combat.WeaponBroke when it breaks.
    void applyDurabilityLoss(const FGuid& weaponInstanceId, FName weaponItemId);
    // Server. R03 3.10: called by this component at once for an NPC, and by Doc B02 for a player.
    void confirmDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag);
    // Server. Doc B02 calls this on a respawn or revive so the next death can be confirmed.
    void resetLifeState();
    // Server. A hit on something that is not a character (a building piece, a harvestable). Returns false until Doc B01 and B08 are built.
    bool routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent);

    // Local. Raised when this machine's player starts a swing or a shot, so Animation (Doc R07) can play it at once.
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Combat")
    FD_CombatAttackStarted onAttackStarted;

protected:
    // ---- The owning client asks, the host decides (R03 3.3) ----
    UFUNCTION(Server, Reliable)
    void serverRequestAttack(const FS_HitReport& report);
    UFUNCTION(Server, Reliable)
    void serverRequestFireShot(const FS_HitReport& report);
    UFUNCTION(Server, Reliable)
    void serverReleaseCharge(const FS_HitReport& report);
    // The recoil of the accepted shot, applied to the camera of the shooter only.
    UFUNCTION(Client, Reliable)
    void clientShotFired(float recoilPitch, float recoilYaw);
    // Combat.WeaponBroke, local to the owning player (UI, Audio).
    UFUNCTION(Client, Reliable)
    void clientWeaponBroke(FName itemId, FGuid instanceId);

private:
    // ---- CombatComponent.cpp ----
    APawn* getPawn() const;
    APlayerState* getPlayerState() const;
    bool isLocallyControlledPawn() const;
    double getServerTime() const;
    FRotator getAimRotationFallback() const;
    FGameplayTag getStance() const;
    FGameplayTag validateAim(const FS_HitReport& report) const;
    FS_HitReport buildLocalReport() const;
    bool getWieldedInstance(FGuid& instanceId, FS_ItemInstanceState& state) const;
    int32 getAmmoCount(FName ammoItemId) const;
    // The swing or shot rate (R03 3.2). isAttackWindowOpen only looks; commitAttackWindow starts the wait. A firearm checks first, spends the
    // round, and commits last, so a refused spend never costs the player a window. consumeAttackWindow does both for a melee swing.
    bool isAttackWindowOpen(const UDA_ItemDefinition& weapon) const;
    void commitAttackWindow(const UDA_ItemDefinition& weapon);
    bool consumeAttackWindow(const UDA_ItemDefinition& weapon);
    void clearCharge();
    void onAttackPressed();
    void startLocalAttack(const UDA_ItemDefinition& weapon);

    // ---- CombatComponentWeapons.cpp ----
    void sweepMelee(const FVector& origin, const FVector& direction, const UDA_ItemDefinition& weapon, const FGuid& instanceId);
    void strikeTarget(AActor* target, const FHitResult& hit, const FVector& origin, const UDA_ItemDefinition& weapon, const FGuid& instanceId);
    bool isProjectileDataValid(const UDA_ItemDefinition& weapon, bool isBullet) const;
    void spawnProjectileFor(const FS_HitReport& report, const UDA_ItemDefinition& weapon, const FGuid& instanceId, float damage, float spreadDegrees, bool isBullet);

    // ---- CombatComponentDamage.cpp ----
    bool isTargetProtected(const UAbilitySystemComponent& asc, const UAS_CoreVitals& vitals, const FS_DamageEvent& damageEvent, FName& reason) const;
    void dispatchDepletion();
    void raiseBloodSplash(const FS_DamageEvent& damageEvent);
    void raiseWeaponBroke(FName itemId, const FGuid& instanceId);

    // The draw of a bow or crossbow. Replicated so other players see it (R03 8).
    UPROPERTY(Replicated)
    FS_ChargeState charge;

    // Cooldowns. The local one only stops the owning player from spamming requests; the server one is the real limit.
    double nextAttackLocalTime = 0.0;
    double nextAttackServerTime = 0.0;

    // R03 3.10: the most recent enemy that hurt this character, for damage with no instigator of its own.
    TWeakObjectPtr<AActor> lastEnemyInstigator;
    double lastEnemyHitTime = -1000000.0;

    // R03 3.7 step 9: a depletion that happens inside applyDamage is sent AFTER Combat.DamageApplied.
    bool isResolvingDamage = false;
    bool hasPendingDepletion = false;
    TWeakObjectPtr<AActor> lethalInstigator;
    FGameplayTag lethalDamageType;
    bool deathConfirmed = false;
};
```

### 4.6 `CombatComponent.cpp`: gates, charge, input, network entry points

**Replace the whole file** `Private/CombatFramework/CombatComponent.cpp`.

**Replace the whole file** `Source/TheAwaken/Private/CombatFramework/CombatComponent.cpp`

```cpp
#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_HarvestHittable.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"   // Doc B01 guide BU6.5
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "CameraFramework/DA_FirstPersonCameraConfig.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CameraFramework/ScreenEffectComponent.h"
#include "CameraFramework/02Tags/T_CameraFramework.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UHeldItemComponent.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

UCombatComponent::UCombatComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UCombatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCombatComponent, charge);
}

// ---------------- small helpers ----------------

APawn* UCombatComponent::getPawn() const{
    return Cast<APawn>(GetOwner());
}

APlayerState* UCombatComponent::getPlayerState() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr ? pawn->GetPlayerState() : nullptr;
}

bool UCombatComponent::isLocallyControlledPawn() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr && pawn->IsLocallyControlled();
}

double UCombatComponent::getServerTime() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return 0.0;
    }
    const AGameStateBase* gameState = world->GetGameState();
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
}

FRotator UCombatComponent::getAimRotationFallback() const{
    const APawn* pawn = getPawn();
    return pawn != nullptr ? pawn->GetBaseAimRotation() : FRotator::ZeroRotator;
}

FVector UCombatComponent::getAimTraceOrigin() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera != nullptr){
        return camera->getAimTraceOrigin();
    }
    return owner != nullptr ? owner->GetActorLocation() : FVector::ZeroVector;
}

FVector UCombatComponent::getAimTraceDirection() const{
    const AActor* owner = GetOwner();
    const UFirstPersonCameraComponent* camera = owner != nullptr ? owner->FindComponentByClass<UFirstPersonCameraComponent>() : nullptr;
    if(camera != nullptr){
        return camera->getAimTraceDirection();
    }
    return getAimRotationFallback().Vector();
}

FGameplayTag UCombatComponent::getStance() const{
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    if(character == nullptr){
        return T_Camera_Stance_Standing.GetTag();
    }
    // Doc R07 guide Step 5 item 10 (PROPOSED Combat edit): the locomotion state, true on every machine, mapped to a stance through the
    // Camera's stanceByLocomotionState (its keys are the entry names of E_LocomotionState).
    if(const UAwakenMovementComponent* awakenMovement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement())){
        const UFirstPersonCameraComponent* camera = character->FindComponentByClass<UFirstPersonCameraComponent>();
        const UDA_FirstPersonCameraConfig* config = camera != nullptr ? camera->getConfig() : nullptr;
        if(config != nullptr){
            const FName stateName(*StaticEnum<E_LocomotionState>()->GetNameStringByValue(static_cast<int64>(awakenMovement->getLocomotionState())));
            if(const FGameplayTag* stance = config->stanceByLocomotionState.Find(stateName)){
                return *stance;
            }
        }
    }
    const UCharacterMovementComponent* movement = character->GetCharacterMovement();
    if(movement != nullptr && movement->IsSwimming()){
        return T_Camera_Stance_Swimming.GetTag();
    }
    return character->IsCrouched() ? T_Camera_Stance_Crouched.GetTag() : T_Camera_Stance_Standing.GetTag();
}

const UDA_ItemDefinition* UCombatComponent::getResolvedWeapon() const{
    const AActor* owner = GetOwner();
    const UHeldItemComponent* held = owner != nullptr ? owner->FindComponentByClass<UHeldItemComponent>() : nullptr;
    // getHeldDefinition already answers the wielded weapon, or the Unarmed entry when the held item is carried but not wielded (a Bagless player, R01 3.8).
    if(held != nullptr){
        const UDA_ItemDefinition* heldDefinition = held->getHeldDefinition();
        if(heldDefinition != nullptr){
            return heldDefinition;
        }
    }
    // An NPC (no held component): Doc B12's selection (guide problem 18), which itself falls back to the Unarmed entry (R03 3.1).
    if(const UWeaponSelectionComponent* selection = owner != nullptr ? owner->FindComponentByClass<UWeaponSelectionComponent>() : nullptr){
        if(const UDA_ItemDefinition* selected = selection->getSelectedDefinition()){
            return selected;
        }
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    return catalog != nullptr ? catalog->getUnarmedDefinition() : nullptr;
}

bool UCombatComponent::getWieldedInstance(FGuid& instanceId, FS_ItemInstanceState& state) const{
    const AActor* owner = GetOwner();
    const UHeldItemComponent* held = owner != nullptr ? owner->FindComponentByClass<UHeldItemComponent>() : nullptr;
    if(held == nullptr){
        return false;
    }
    const FS_HeldItem heldState = held->getHeldState();
    if(!heldState.isWielded || !heldState.instanceId.IsValid()){
        return false;
    }
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(getPlayerState());
    const UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    const FS_InventoryEntry* entry = personal != nullptr ? personal->findInstance(heldState.instanceId) : nullptr;
    if(entry == nullptr){
        return false;
    }
    instanceId = heldState.instanceId;
    state = entry->state;
    return true;
}

int32 UCombatComponent::getAmmoCount(FName ammoItemId) const{
    if(ammoItemId.IsNone()){
        return 0;
    }
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(getPlayerState());
    const UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    return personal != nullptr ? personal->getAvailableQuantity(ammoItemId) : 0;
}

// ---------------- gates (R03 3.6) ----------------

bool UCombatComponent::canAttack(FGameplayTag& failReason) const{
    UAbilitySystemComponent* asc = UStatsLibrary::getAbilitySystem(GetOwner());
    if(asc == nullptr){
        return true;
    }
    // The carry lockout is the one reason the spec names, so it keeps its own tag.
    if(asc->HasMatchingGameplayTag(T_Carry_State_Active)){
        failReason = T_Combat_FailReason_CarryActive.GetTag();
        return false;
    }
    const UAS_CoreVitals* vitals = asc->GetSet<UAS_CoreVitals>();
    const bool isDead = vitals != nullptr && vitals->getCurrentHP() <= 0.0f;
    if(isDead
        || asc->HasMatchingGameplayTag(T_Player_State_Incapacitated)
        || asc->HasMatchingGameplayTag(T_Dialogue_State_Active)
        || asc->HasMatchingGameplayTag(T_Action_Dodge)
        || asc->HasMatchingGameplayTag(T_Action_Block)
        || asc->HasMatchingGameplayTag(T_Locomotion_State_Climb)       // Doc R07 guide Step 5 item 9b
        || asc->HasMatchingGameplayTag(T_Locomotion_State_RopeRide)){
        failReason = T_Combat_FailReason_NotAllowed.GetTag();
        return false;
    }
    return true;
}

bool UCombatComponent::isAttackAllowed() const{
    FGameplayTag failReason;
    return canAttack(failReason);
}

bool UCombatComponent::canBeginWeaponCharge(FGameplayTag& failReason) const{
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || (weapon->weaponType != E_WeaponType::Bow && weapon->weaponType != E_WeaponType::Crossbow)){
        // A firearm never uses this ability (Doc R04 A10), and neither does a melee weapon.
        failReason = T_Combat_FailReason_NotReady.GetTag();
        return false;
    }
    if(!canAttack(failReason)){
        return false;
    }
    FGuid instanceId;
    FS_ItemInstanceState state;
    const bool hasInstance = getWieldedInstance(instanceId, state);
    if(weapon->weaponType == E_WeaponType::Crossbow){
        // A crossbow is drawn only when it is loaded. The arrow was spent at the reload (R03 3.4).
        if(!hasInstance || !state.isLoaded){
            failReason = T_Combat_FailReason_NotLoaded.GetTag();
            return false;
        }
    }else if(getAmmoCount(weapon->ammoItemId) < 1){
        // A bow spends one arrow from the Personal Inventory at the release, so it needs one to start.
        failReason = T_Combat_FailReason_NotLoaded.GetTag();
        return false;
    }
    return true;
}

// ---------------- charge (R03 3.4, 8) ----------------

bool UCombatComponent::isCharging() const{
    return charge.isCharging;
}

float UCombatComponent::getChargeFraction() const{
    if(!charge.isCharging){
        return 0.0f;
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float attackSpeed = weapon != nullptr ? weapon->attackSpeed : 1.0f;
    const float fullDrawSeconds = CombatMath::getAttackIntervalSeconds(tuning->baseFullDrawSeconds, attackSpeed);
    return CombatMath::getChargeFraction(getServerTime() - charge.startServerTime, fullDrawSeconds);
}

void UCombatComponent::clearCharge(){
    charge = FS_ChargeState();
}

void UCombatComponent::beginWeaponCharge(){
    const AActor* owner = GetOwner();
    // The ability runs on the owning client (predicted) and on the host. Only the host owns the charge.
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    FGameplayTag failReason;
    if(!canBeginWeaponCharge(failReason)){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] draw refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *failReason.ToString());
        return;
    }
    charge.isCharging = true;
    charge.startServerTime = getServerTime();
}

void UCombatComponent::cancelWeaponCharge(){
    const AActor* owner = GetOwner();
    if(owner != nullptr && owner->HasAuthority()){
        clearCharge();
    }
}

void UCombatComponent::releaseWeaponCharge(){
    // The release carries the aim, and only the owning player has it. The ability also runs this on the host for a remote player: nothing to do there,
    // the server RPC below is what fires (R03 3.3).
    if(!isLocallyControlledPawn()){
        return;
    }
    const FS_HitReport report = buildLocalReport();
    if(GetOwner()->HasAuthority()){
        requestReleaseCharge(report);
    }else{
        serverReleaseCharge(report);
    }
}

// ---------------- the attack press (R03 3.3) ----------------

void UCombatComponent::bindInput(UInputComponent* playerInputComponent){
    UEnhancedInputComponent* input = Cast<UEnhancedInputComponent>(playerInputComponent);
    const UCombatSettings* settings = UCombatSettings::get();
    const UInputAction* attackAction = settings != nullptr ? settings->attackAction.LoadSynchronous() : nullptr;
    if(input == nullptr || attackAction == nullptr){
        UE_LOG(LogAwakenCombat, Warning, TEXT("Attack input not bound: set Attack Action in Project Settings -> Game -> Awaken Combat"));
        return;
    }
    input->BindAction(attackAction, ETriggerEvent::Started, this, &UCombatComponent::onAttackPressed);
}

void UCombatComponent::onAttackPressed(){
    if(!isLocallyControlledPawn()){
        return;
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr){
        return;
    }
    switch(weapon->weaponType){
        case E_WeaponType::Melee:
        case E_WeaponType::Firearm:
            startLocalAttack(*weapon);
            break;
        case E_WeaponType::Thrown:
            // The throw pipeline (aim, release, a bomb's fuse and radius) belongs to Doc B07, which is not built.
            UE_LOG(LogAwakenCombat, Verbose, TEXT("Thrown weapon: left to Doc B07"));
            break;
        default:
            // Bow and Crossbow are drawn by the WeaponCharge input of Doc R04. None: nothing to do.
            break;
    }
}

FS_HitReport UCombatComponent::buildLocalReport() const{
    FS_HitReport report;
    report.aimOrigin = getAimTraceOrigin();
    report.aimDirection = getAimTraceDirection();
    const UWorld* world = GetWorld();
    report.clientTime = world != nullptr ? world->GetTimeSeconds() : 0.0;
    return report;
}

void UCombatComponent::startLocalAttack(const UDA_ItemDefinition& weapon){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    // The owning client checks first so a refused press costs no round trip. The host checks again (R03 3.3).
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return;
    }
    const double now = world->GetTimeSeconds();
    if(now < nextAttackLocalTime){
        return;
    }
    const bool isShot = weapon.weaponType == E_WeaponType::Firearm;
    if(isShot){
        FGuid instanceId;
        FS_ItemInstanceState state;
        if(!getWieldedInstance(instanceId, state) || state.loadedRounds < 1){
            UE_LOG(LogAwakenCombat, Verbose, TEXT("Firearm is empty: reload first"));
            return;
        }
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    nextAttackLocalTime = now + CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);

    // The swing plays at once on the owning client. The hit itself waits for the host (R03 3.3).
    onAttackStarted.Broadcast(weapon.weaponType);

    const FS_HitReport report = buildLocalReport();
    if(GetOwner()->HasAuthority()){
        if(isShot){
            requestFireShot(report);
        }else{
            requestAttack(report);
        }
    }else if(isShot){
        serverRequestFireShot(report);
    }else{
        serverRequestAttack(report);
    }
}

// ---------------- the host side of a request (R03 3.3) ----------------

FGameplayTag UCombatComponent::validateAim(const FS_HitReport& report) const{
    if(report.aimDirection.IsNearlyZero() || report.aimDirection.ContainsNaN() || report.aimOrigin.ContainsNaN()){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    // An NPC, or the player who hosts the game: the host's own machine is trusted (Doc00 5.1).
    if(character == nullptr || character->IsLocallyControlled()){
        return FGameplayTag();
    }
    // A remote player: the claimed origin must sit near the eye the host knows (Camera framework, R03 3.3).
    const AController* controller = character->GetController();
    const UScreenEffectComponent* effects = controller != nullptr ? controller->FindComponentByClass<UScreenEffectComponent>() : nullptr;
    const UDA_FirstPersonCameraConfig* config = effects != nullptr ? effects->getCameraConfig() : nullptr;
    return UFirstPersonCameraComponent::validateAimOrigin(character, getStance(), report.aimOrigin, config);
}

bool UCombatComponent::isAttackWindowOpen(const UDA_ItemDefinition& weapon) const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return false;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float interval = CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);
    // A request that arrives a little early is honest network jitter. A faster rate than that is refused.
    return world->GetTimeSeconds() >= nextAttackServerTime - interval * tuning->swingEarlyToleranceFraction;
}

void UCombatComponent::commitAttackWindow(const UDA_ItemDefinition& weapon){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float interval = CombatMath::getAttackIntervalSeconds(tuning->baseSwingSeconds, weapon.attackSpeed);
    nextAttackServerTime = FMath::Max(world->GetTimeSeconds(), nextAttackServerTime) + interval;
}

bool UCombatComponent::consumeAttackWindow(const UDA_ItemDefinition& weapon){
    if(!isAttackWindowOpen(weapon)){
        return false;
    }
    commitAttackWindow(weapon);
    return true;
}

void UCombatComponent::serverRequestAttack_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestAttack(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] attack refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

void UCombatComponent::serverRequestFireShot_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestFireShot(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] shot refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

void UCombatComponent::serverReleaseCharge_Implementation(const FS_HitReport& report){
    const FGameplayTag failReason = requestReleaseCharge(report);
    if(failReason.IsValid()){
        UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] release refused: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(GetOwner()), *failReason.ToString());
    }
}

bool UCombatComponent::isDeathConfirmed() const{
    return deathConfirmed;
}

void UCombatComponent::resetLifeState(){
    // A respawned or revived character must not come back mid-draw.
    clearCharge();
    deathConfirmed = false;
    hasPendingDepletion = false;
    lethalInstigator.Reset();
    lethalDamageType = FGameplayTag();
    lastEnemyInstigator.Reset();
}

bool UCombatComponent::routeHitToObject(AActor* hitActor, const FS_DamageEvent& damageEvent){
    // Doc B08 (HD17): a harvestable (a standing tree) takes the hit. It decides itself whether the weapon can fell it.
    if(hitActor != nullptr && hitActor->Implements<UBPI_HarvestHittable>()){
        return IBPI_HarvestHittable::Execute_receiveHarvestHit(hitActor, damageEvent);
    }
    // Doc B01 6.1: a building piece turns the hit into durability loss.
    if(hitActor != nullptr && hitActor->Implements<UBPI_Buildable>()){
        IBPI_Buildable::Execute_applyDamage(hitActor, damageEvent.amount, damageEvent.damageTypeTag);
        return true;
    }
    return false;
}
```

### 4.7 `CombatComponentDamage.cpp`: the damage order, death, blood

New file. The component is split over three `.cpp` files, the same way the Weather subsystem is.

**New file** `Source/TheAwaken/Private/CombatFramework/CombatComponentDamage.cpp`

```cpp
#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "AbilityActionFramework/AbilityLibrary.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "EquipmentFramework/UBFL_Equipment.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace{

    // The effect carries its DamageType.* among its asset tags. Returns the first one, or an empty tag.
    FGameplayTag pickDamageTag(const FGameplayTagContainer& tags){
        const FGameplayTag root = FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType")), false);
        if(root.IsValid()){
            for(const FGameplayTag& tag : tags){
                if(tag.MatchesTag(root)){
                    return tag;
                }
            }
        }
        return FGameplayTag();
    }
}

// R03 3.7 step 1. Refuses before anything is spent: no armor wear, no durability, no event.
bool UCombatComponent::isTargetProtected(const UAbilitySystemComponent& asc, const UAS_CoreVitals& vitals, const FS_DamageEvent& damageEvent, FName& reason) const{
    if(vitals.getCurrentHP() <= 0.0f){
        reason = FName(TEXT("AlreadyDead"));
        return true;
    }
    // Downed, Restrained, Arriving and a scene lock all carry Player.State.Incapacitated (R03 3.7).
    if(asc.HasMatchingGameplayTag(T_Player_State_Incapacitated)){
        reason = FName(TEXT("Incapacitated"));
        return true;
    }
    // No exceptions: no source damages a player in a dialogue (R03 3.7).
    if(asc.HasMatchingGameplayTag(T_Dialogue_State_Active)){
        reason = FName(TEXT("DialogueActive"));
        return true;
    }
    // The dev God flag. Refusing here, before the write, keeps Combat from announcing damage that Stats would then ignore.
    if(asc.HasMatchingGameplayTag(T_Stats_Dev_God)){
        reason = FName(TEXT("DevGod"));
        return true;
    }
    if(UCombatLibrary::isPlayerActor(damageEvent.instigator)){
        const UCombatServices* services = UCombatServices::get(this);
        if(services != nullptr && services->isFriendlyNpc(GetOwner())){
            reason = FName(TEXT("FriendlyNpc"));
            return true;
        }
    }
    return false;
}

// R03 3.7: the damage order. The caller is the one entry every source goes through.
FS_DamageResult UCombatComponent::applyDamage(const FS_DamageEvent& damageEvent){
    FS_DamageResult result;
    auto refuse = [&result](const FGameplayTag& reason){
        result.isRefused = true;
        result.failReason = reason;
        return result;
    };

    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return refuse(T_Combat_FailReason_NotServer.GetTag());
    }
    UAbilitySystemComponent* asc = UStatsLibrary::getAbilitySystem(owner);
    const UAS_CoreVitals* vitals = asc != nullptr ? asc->GetSet<UAS_CoreVitals>() : nullptr;
    if(asc == nullptr || vitals == nullptr || !damageEvent.damageTypeTag.IsValid() || damageEvent.amountBefore < 0.0f){
        UE_LOG(LogAwakenCombat, Warning, TEXT("[%s][%s] damage refused: no vitals, no damage type or a negative amount"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        return refuse(T_Combat_FailReason_InvalidRequest.GetTag());
    }

    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const FS_DamageTypeRow row = UCombatLibrary::getDamageTypeRow(damageEvent.damageTypeTag);
    const bool isAttack = row.group == E_DamageGroup::Attack;

    FS_DamageEvent working = damageEvent;
    working.victim = owner;
    result.healthBefore = vitals->getCurrentHP();
    result.healthAfter = result.healthBefore;

    // ---- Step 1: refuse ----
    FName protectedReason;
    if(isTargetProtected(*asc, *vitals, working, protectedReason)){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] damage refused at step 1: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *protectedReason.ToString());
        return refuse(T_Combat_FailReason_TargetProtected.GetTag());
    }

    // The direct instigator decides step 5 and is what the events carry. R03 3.10: damage with none of its own may still be CREDITED to the most
    // recent enemy inside the window, so that enemy goes into the health write (and from there into onHealthDepleted), but not into step 5.
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    AActor* instigator = working.instigator;
    AActor* attributedInstigator = instigator;
    if(attributedInstigator == nullptr && row.inheritsEnemyInstigator && lastEnemyInstigator.IsValid() && now - lastEnemyHitTime <= tuning->attributionWindowSeconds){
        attributedInstigator = lastEnemyInstigator.Get();
    }

    // ---- Step 2: dodge. Attack damage only. The hit still reached the order, so it is not refused ----
    if(isAttack && asc->HasMatchingGameplayTag(T_Action_State_DodgeInvulnerable)){
        result.isDodged = true;
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] hit dodged: %s from %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *working.damageTypeTag.ToString(), *GetNameSafe(instigator));
        return result;
    }

    // ---- Hit zone (R03 3.13): after step 2, before step 3. A bone with no entry, and every non-attack hit, is Torso x1 ----
    float damage = working.amountBefore;
    if(isAttack){
        const UDA_HitZoneMultipliers* zones = UCombatLibrary::getHitZones();
        // The victim's mesh lets a finger, twist or corrective bone take the zone of the arm or leg it belongs to.
        const ACharacter* victimCharacter = Cast<ACharacter>(owner);
        const USkeletalMeshComponent* victimMesh = victimCharacter != nullptr ? victimCharacter->GetMesh() : nullptr;
        // Doc B12 (guide problem 17): the victim's profile hitZoneMap first; R03's shared table for players and profiles with no map.
        E_HitZone zone = E_HitZone::Torso;
        if(!UAINPCLibrary::findHitZoneFor(owner, working.hitBone, victimMesh, zone)){
            zone = zones->getZoneForBone(working.hitBone, victimMesh);
        }
        damage = CombatMath::applyZone(damage, zones->getMultiplier(zone));
    }

    // ---- Step 3: block. Attack damage only, and only from inside the front arc ----
    if(isAttack && UAbilityLibrary::isBlocking(owner) && CombatMath::isInsideFrontArc(owner->GetActorForwardVector(), working.hitDirection, tuning->blockArcHalfAngleDegrees)){
        damage = CombatMath::applyBlock(damage, tuning->blockMitigationFraction);
        working.isBlocked = true;
        result.isBlocked = true;
    }

    // ---- Step 4: the weapon's arithmetic and the minimum. Attack damage only. A full block (damage 0) skips it ----
    if(isAttack && damage > 0.0f){
        const float damageBeforeArmor = damage;
        const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
        const UDA_ItemDefinition* weapon = (catalog != nullptr && !working.weaponItemId.IsNone()) ? catalog->getDefinition(working.weaponItemId) : nullptr;
        const float penetration = weapon != nullptr ? weapon->armorPenetrationPercent : 0.0f;
        APlayerState* victimPlayer = UCombatLibrary::getPlayerState(owner);
        if(victimPlayer != nullptr){
            // A player target: clothes protection first, then armor, and both wear (Doc R05 E5). Equipment returns what reaches health.
            damage = UBFL_Equipment::applyAttackToGear(victimPlayer, damage, penetration).damageToHealth;
        }else{
            // An NPC target: its armor is the aggregated armor attribute that Stats set from the profile.
            damage = CombatMath::applyWeaponArithmetic(damage, vitals->getAggregatedArmor(), penetration);
        }
        damage = CombatMath::applyMinimumAttackDamage(damageBeforeArmor, damage, tuning->minimumAttackDamage);
    }

    // ---- Step 5: difficulty. Only an enemy source is scaled ----
    const UCombatServices* services = UCombatServices::get(this);
    if(instigator != nullptr && services != nullptr && services->isEnemy(instigator)){
        damage *= UDifficultySubsystem::getEnemyDamageMultiplier(this);
        lastEnemyInstigator = instigator;
        lastEnemyHitTime = now;
    }

    // ---- Step 6 to 8: write health. Stats applies the floor (7) and calls onHealthDepleted (8) from the same write ----
    working.amount = damage;
    isResolvingDamage = true;
    hasPendingDepletion = false;
    if(damage > 0.0f){
        UStatsLibrary::modifyHP(owner, -damage, working.damageTypeTag, attributedInstigator);
    }
    isResolvingDamage = false;
    result.healthAfter = vitals->getCurrentHP();
    result.amountApplied = FMath::Max(0.0f, result.healthBefore - result.healthAfter);
    result.isDepleted = hasPendingDepletion;
    UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] damage %s: %.2f (asked %.2f) from %s, bone %s, health %.2f -> %.2f, blocked=%d"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner),
        *working.damageTypeTag.ToString(), damage, working.amountBefore, *GetNameSafe(instigator), *working.hitBone.ToString(), result.healthBefore, result.healthAfter, working.isBlocked);

    // ---- Step 9: events. Combat.DamageApplied first, then Combat.HPDepleted if health reached zero ----
    if(damage > 0.0f || working.isBlocked){
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
        if(messages != nullptr){
            messages->BroadcastMessage(T_Combat_DamageApplied, working);
            UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] Combat.DamageApplied sent"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        }
        // The victim of a hit is exempt from the distance limit of the cosmetic channel (R03 7, Doc B21 owner exemption).
        // DT_DamageTypes decides per damage type whether it raises the event at all (a ticking drain should not shake the camera).
        if(row.raisesHitEvent){
            UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Hit.GetTag(), working.hitLocation, instigator, damage, owner);
        }
        raiseBloodSplash(working);
    }
    if(hasPendingDepletion){
        dispatchDepletion();
    }
    return result;
}

// R03 3.10 and 3.7 step 8. Stats calls this once, when health reaches zero.
void UCombatComponent::onHealthDepleted(const FGameplayEffectContextHandle& context, const FGameplayTagContainer& damageTags){
    lethalInstigator = context.GetOriginalInstigator();
    lethalDamageType = pickDamageTag(damageTags);
    hasPendingDepletion = true;
    // Inside applyDamage the events are sent in order afterwards. Outside it (a periodic effect such as poison) nothing waits, so send now.
    if(!isResolvingDamage){
        dispatchDepletion();
    }
}

void UCombatComponent::dispatchDepletion(){
    hasPendingDepletion = false;
    AActor* owner = GetOwner();
    AActor* instigator = lethalInstigator.Get();

    FS_HPDepletedMessage message;
    message.victim = owner;
    message.instigator = instigator;
    message.damageTypeTag = lethalDamageType;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_HPDepleted, message);
    }
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] health depleted by %s (%s)"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *GetNameSafe(instigator), *lethalDamageType.ToString());

    // An enemy or any NPC dies at once. A player waits for Doc B02, which calls confirmDeath (R03 3.10).
    if(!UCombatLibrary::isPlayerActor(owner)){
        confirmDeath(owner, instigator, lethalDamageType);
    }
}

void UCombatComponent::confirmDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag){
    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    if(victim != owner){
        UE_LOG(LogAwakenCombat, Warning, TEXT("confirmDeath: victim %s is not the owner %s of this component"), *GetNameSafe(victim), *GetNameSafe(owner));
        return;
    }
    if(deathConfirmed){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] death already confirmed"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        return;
    }
    deathConfirmed = true;

    // For a periodic effect the source is the one recorded at the lethal write (R03 3.10).
    AActor* source = instigator != nullptr ? instigator : lethalInstigator.Get();
    FS_DeathMessage message;
    message.instigator = source;
    message.victim = owner;
    message.damageTypeTag = damageTypeTag.IsValid() ? damageTypeTag : lethalDamageType;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_Death, message);
    }
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Death.GetTag(), owner->GetActorLocation(), source, 1.0f, owner);
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] death confirmed (%s)"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *message.damageTypeTag.ToString());
}

// R03 3.12: a hit between a player and an enemy, at short range, can splash blood on the player.
void UCombatComponent::raiseBloodSplash(const FS_DamageEvent& damageEvent){
    if(damageEvent.amount <= 0.0f || UCombatLibrary::getDamageTypeRow(damageEvent.damageTypeTag).group != E_DamageGroup::Attack){
        return;
    }
    AActor* victim = damageEvent.victim;
    AActor* attacker = damageEvent.instigator;
    if(victim == nullptr || attacker == nullptr){
        return;
    }
    const bool victimIsPlayer = UCombatLibrary::isPlayerActor(victim);
    const bool attackerIsPlayer = UCombatLibrary::isPlayerActor(attacker);
    const UCombatServices* services = UCombatServices::get(this);

    AActor* splashed = nullptr;
    if(attackerIsPlayer && !victimIsPlayer){
        splashed = attacker;
    }else if(victimIsPlayer && !attackerIsPlayer && services != nullptr && services->isEnemy(attacker)){
        splashed = victim;
    }
    if(splashed == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    if(FVector::Dist(attacker->GetActorLocation(), victim->GetActorLocation()) > tuning->bloodSplashMaxDistance){
        return;
    }
    const float amount = CombatMath::getBloodAmount(tuning->defaultBloodSplashFactor, damageEvent.amount);
    if(amount <= 0.0f){
        return;
    }
    FS_BloodSplashedMessage message;
    message.player = splashed;
    message.amount = amount;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_BloodSplashed, message);
    }
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Blood.GetTag(), damageEvent.hitLocation, attacker, amount, splashed);
}

// R03 3.5: the weapon broke. The message is local to the owning player (UI, Audio); everyone near hears it through the cosmetic channel.
void UCombatComponent::raiseWeaponBroke(FName itemId, const FGuid& instanceId){
    AActor* owner = GetOwner();
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] weapon broke: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *itemId.ToString());
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_WeaponBroke.GetTag(), owner->GetActorLocation(), owner, 1.0f, owner);
    if(isLocallyControlledPawn()){
        FS_WeaponBrokeMessage message;
        message.owner = owner;
        message.itemId = itemId;
        message.instanceId = instanceId;
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
        if(messages != nullptr){
            messages->BroadcastMessage(T_Combat_WeaponBroke, message);
        }
    }else{
        clientWeaponBroke(itemId, instanceId);
    }
}

void UCombatComponent::clientWeaponBroke_Implementation(FName itemId, FGuid instanceId){
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s] weapon broke (local message to the owning player): %s"), *UStatsLibrary::getRoleName(this), *itemId.ToString());
    FS_WeaponBrokeMessage message;
    message.owner = GetOwner();
    message.itemId = itemId;
    message.instanceId = instanceId;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_WeaponBroke, message);
    }
}
```

### 4.8 `CombatComponentWeapons.cpp`: melee, bow, crossbow, firearm, wear

**New file** `Source/TheAwaken/Private/CombatFramework/CombatComponentWeapons.cpp`

```cpp
#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

// ---------------- melee (R03 3.2, 3.3) ----------------

FGameplayTag UCombatComponent::requestAttack(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || weapon->weaponType != E_WeaponType::Melee){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    if(!consumeAttackWindow(*weapon)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    // R03 v1.4: other machines play the swing from this (the owner already played its own from onAttackStarted).
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Swing.GetTag(), report.aimOrigin, GetOwner(), 1.0f, GetOwner());
    FGuid instanceId;
    FS_ItemInstanceState state;
    getWieldedInstance(instanceId, state);
    sweepMelee(report.aimOrigin, report.aimDirection.GetSafeNormal(), *weapon, instanceId);
    return FGameplayTag();
}

// The host does its own sweep from the validated origin along the claimed direction: a fan of rays across the arc.
// claimedTargetIds is not used to decide anything in version one (see FS_HitReport).
void UCombatComponent::sweepMelee(const FVector& origin, const FVector& direction, const UDA_ItemDefinition& weapon, const FGuid& instanceId){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const int32 rayCount = FMath::Max(1, tuning->meleeArcRays);

    FCollisionQueryParams params(SCENE_QUERY_STAT(CombatMelee), false, GetOwner());
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    const FCollisionShape shape = FCollisionShape::MakeSphere(tuning->meleeSweepRadius);

    // One entry per character, the hit that is nearest to the attacker (a swing hits each target once).
    TMap<AActor*, FHitResult> victims;
    for(int32 index = 0; index < rayCount; index++){
        const float alpha = rayCount == 1 ? 0.0f : (static_cast<float>(index) / static_cast<float>(rayCount - 1)) - 0.5f;
        const FVector rayDirection = direction.RotateAngleAxis(alpha * tuning->meleeArcDegrees, FVector::UpVector);
        const FVector end = origin + rayDirection * tuning->meleeReach;

        TArray<FHitResult> hits;
        world->SweepMultiByObjectType(hits, origin, end, FQuat::Identity, objects, shape, params);
        hits.Sort([](const FHitResult& first, const FHitResult& second){
            return first.Distance < second.Distance;
        });
        for(const FHitResult& hit : hits){
            AActor* hitActor = hit.GetActor();
            if(hitActor == nullptr){
                continue;
            }
            if(UCombatLibrary::findCombat(hitActor) == nullptr){
                // Not a character: it blocks the ray (a clear line, R03 3.3). A building piece would take the hit here.
                FS_DamageEvent objectEvent;
                objectEvent.instigator = GetOwner();
                objectEvent.victim = hitActor;
                objectEvent.amountBefore = weapon.damage;
                objectEvent.damageTypeTag = T_DamageType_Melee.GetTag();
                objectEvent.weaponItemId = weapon.itemId;
                objectEvent.hitLocation = hit.ImpactPoint;
                objectEvent.hitDirection = rayDirection;   // Doc B08 HD18: the direction a felled tree falls
                routeHitToObject(hitActor, objectEvent);
                break;
            }
            // The capsule is nearest, but it carries no bone. A mesh body of the same actor does, so prefer that hit (R03 3.13: the bone hit by the sweep).
            FHitResult* known = victims.Find(hitActor);
            if(known == nullptr){
                victims.Add(hitActor, hit);
            }else if(known->BoneName.IsNone() && !hit.BoneName.IsNone()){
                *known = hit;
            }
        }
    }
    for(const TPair<AActor*, FHitResult>& pair : victims){
        strikeTarget(pair.Key, pair.Value, origin, weapon, instanceId);
    }
}

void UCombatComponent::strikeTarget(AActor* target, const FHitResult& hit, const FVector& origin, const UDA_ItemDefinition& weapon, const FGuid& instanceId){
    FS_DamageEvent damageEvent;
    damageEvent.instigator = GetOwner();
    damageEvent.victim = target;
    damageEvent.amountBefore = weapon.damage;
    damageEvent.damageTypeTag = T_DamageType_Melee.GetTag();
    damageEvent.weaponItemId = weapon.itemId;
    damageEvent.hitLocation = hit.ImpactPoint;
    damageEvent.hitDirection = (hit.ImpactPoint - origin).GetSafeNormal();
    damageEvent.hitBone = UCombatLibrary::findHitBone(target, hit);

    const FS_DamageResult result = UCombatLibrary::applyDamage(target, damageEvent);
    // R03 3.5: every hit that reached the damage order and was not refused at step 1 wears the weapon, dodged and blocked hits included.
    if(!result.isRefused){
        applyDurabilityLoss(instanceId, weapon.itemId);
        // Doc B12 (A87 item 82): a melee hit is a loud action, heard through the same seam as the firearm shot.
        if(const UCombatServices* services = UCombatServices::get(this)){
            services->reportNoise(damageEvent.hitLocation, 1.0f, T_Noise_Fight.GetTag(), GetOwner());
        }
    }
}

// R03 3.5. Also called by a projectile when it lands.
void UCombatComponent::applyDurabilityLoss(const FGuid& weaponInstanceId, FName weaponItemId){
    const AActor* owner = GetOwner();
    APlayerState* player = getPlayerState();
    if(owner == nullptr || !owner->HasAuthority() || player == nullptr || !weaponInstanceId.IsValid()){
        return;
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* weapon = catalog != nullptr ? catalog->getDefinition(weaponItemId) : nullptr;
    // The starter Axe is unbreakable and Unarmed has no instance: both are skipped by these two checks.
    if(weapon == nullptr || !weapon->hasDurability() || weapon->durabilityLossPerUse <= 0.0f){
        return;
    }
    const FS_InventoryResult result = UBFL_Inventory::applyDurabilityLoss(player, weaponInstanceId, weapon->durabilityLossPerUse);
    // quantity 1 means the weapon reached zero and was removed from the inventory (R01 3.5).
    if(result.succeeded() && result.quantity > 0){
        raiseWeaponBroke(weapon->itemId, weaponInstanceId);
    }
}

// ---------------- bow and crossbow (R03 3.4) ----------------

bool UCombatComponent::isProjectileDataValid(const UDA_ItemDefinition& weapon, bool isBullet) const{
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    if(isBullet){
        return weapon.bulletSpeed > 0.0f && weapon.bulletLongestRange > 0.0f;
    }
    return tuning->arrowSpeed > 0.0f && tuning->arrowMaxFlightSeconds > 0.0f;
}

void UCombatComponent::spawnProjectileFor(const FS_HitReport& report, const UDA_ItemDefinition& weapon, const FGuid& instanceId, float damage, float spreadDegrees, bool isBullet){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    FVector direction = report.aimDirection.GetSafeNormal();
    if(spreadDegrees > 0.0f){
        direction = FMath::VRandCone(direction, FMath::DegreesToRadians(spreadDegrees));
    }
    FS_ProjectileSetup setup;
    setup.shooter = GetOwner();
    setup.weaponItemId = weapon.itemId;
    setup.weaponInstanceId = instanceId;
    setup.ammoItemId = weapon.ammoItemId;
    setup.location = report.aimOrigin + direction * tuning->muzzleOffset;
    setup.direction = direction;
    setup.damage = damage;
    setup.isBullet = isBullet;
    if(isBullet){
        setup.speed = weapon.bulletSpeed;
        setup.gravity = weapon.bulletDrop;
        setup.longestRange = weapon.bulletLongestRange;
        setup.hitRadius = tuning->bulletHitRadius;
        setup.breakChance = 1.0f;
    }else{
        setup.speed = tuning->arrowSpeed;
        setup.gravity = tuning->arrowGravity;
        setup.longestRange = 0.0f;   // D9: no range limit
        setup.maxFlightSeconds = tuning->arrowMaxFlightSeconds;
        setup.hitRadius = tuning->arrowHitRadius;
        setup.breakChance = tuning->arrowBreakChance;
    }
    AAwakenProjectile::spawn(GetWorld(), setup);
}

// The release is what fires. The charge value is the host's own (from the replicated start time), never the client's.
FGameplayTag UCombatComponent::requestReleaseCharge(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    if(!charge.isCharging){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    // Read the charge, then end the draw whatever happens next: a refused release must not leave a draw hanging.
    const float fraction = getChargeFraction();
    clearCharge();

    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || (weapon->weaponType != E_WeaponType::Bow && weapon->weaponType != E_WeaponType::Crossbow)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    APlayerState* player = getPlayerState();
    if(player == nullptr || !isProjectileDataValid(*weapon, false)){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }

    // All checks passed: now change state (Doc02 6). Spend the arrow, then fly it.
    FGuid instanceId;
    FS_ItemInstanceState state;
    const bool hasInstance = getWieldedInstance(instanceId, state);
    if(weapon->weaponType == E_WeaponType::Crossbow){
        if(!hasInstance || !state.isLoaded || !UBFL_Inventory::spendLoadedShot(player, instanceId).succeeded()){
            return T_Combat_FailReason_NotLoaded.GetTag();
        }
    }else{
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        if(personal == nullptr || weapon->ammoItemId.IsNone() || !personal->removeStack(weapon->ammoItemId, 1).succeeded()){
            return T_Combat_FailReason_NotLoaded.GetTag();
        }
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float damage = CombatMath::getChargedDamage(weapon->damage, fraction, tuning->minChargeDamageFraction);
    const float spread = CombatMath::getSpreadHalfAngleDegrees(fraction, tuning->maxSpreadDegrees);
    spawnProjectileFor(report, *weapon, instanceId, damage, spread, false);
    return FGameplayTag();
}

// ---------------- firearm (R03 3.4a) ----------------

FGameplayTag UCombatComponent::requestFireShot(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || weapon->weaponType != E_WeaponType::Firearm){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    APlayerState* player = getPlayerState();
    FGuid instanceId;
    FS_ItemInstanceState state;
    if(player == nullptr || !getWieldedInstance(instanceId, state) || state.loadedRounds < 1){
        return T_Combat_FailReason_NotLoaded.GetTag();
    }
    if(!isProjectileDataValid(*weapon, true)){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }
    // The rate of fire is the same window as a melee swing (AttackSpeed). Look first, spend the round, and start the wait last,
    // so a refused spend never costs the player a window.
    if(!isAttackWindowOpen(*weapon)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    if(!UBFL_Inventory::spendLoadedShot(player, instanceId).succeeded()){
        return T_Combat_FailReason_NotLoaded.GetTag();
    }
    commitAttackWindow(*weapon);

    // A bullet flies along the aim with no spread in version one (spread is not in the weapon block of Doc R01).
    spawnProjectileFor(report, *weapon, instanceId, weapon->damage, 0.0f, true);

    // Recoil goes to the shooter's own camera. The camera exists only on that machine (Camera framework).
    clientShotFired(weapon->recoilPitch, weapon->recoilYaw);

    // The shot is heard: by players through the cosmetic channel, by NPCs through the hearing hook of Doc B12 (a seam, with a stub for now).
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Shot.GetTag(), report.aimOrigin, GetOwner(), 1.0f, GetOwner());
    const UCombatServices* services = UCombatServices::get(this);
    if(services != nullptr){
        services->reportNoise(report.aimOrigin, tuning->firearmNoiseLoudness, T_Noise_Firearm.GetTag(), GetOwner());
    }
    return FGameplayTag();
}

void UCombatComponent::clientShotFired_Implementation(float recoilPitch, float recoilYaw){
    if(!isLocallyControlledPawn()){
        return;
    }
    UFirstPersonCameraComponent* camera = GetOwner()->FindComponentByClass<UFirstPersonCameraComponent>();
    if(camera != nullptr){
        camera->applyRecoil(FRotator(recoilPitch, recoilYaw, 0.0f), UCombatLibrary::getTuning()->recoilRecoverySpeed);
    }
}
```

### 4.9 Compile point 4

Build once. Things that can go wrong, in the order they usually appear:

* Link errors on the RPC functions (`serverRequestAttack_Implementation` or `clientShotFired_Implementation` unresolved): all three `CombatComponent*.cpp` files must be in `Private/CombatFramework/`. Regenerate the project files if Rider did not pick up the two new ones.
* A missing include for an Unreal type: add it to the `.cpp` named in the error. The include lists are generous, but 5.8 moves headers now and then (Section 8.2).
* Unresolved external on a `UStatsLibrary::` or `UBFL_Equipment::` function: the signature in your copy differs from what this guide checked. Send me the line.

When it builds, start the editor: the Output Log shows `Combat framework started`.

---

## Step 5: Wire it into the project

### 5.1 `GA_WeaponCharge` asks Combat

The input map of Doc R04 starts `GA_WeaponCharge` for **any** weapon, and the ability only checked `isAttackAllowed()`. A melee press would start a draw. Combat now knows the weapon, so the ability asks it.

**Edit** `Private/AbilityActionFramework/GA_WeaponCharge.cpp`, function `UGA_WeaponCharge::CanActivateAbility`. Find the last line of the function:

```cpp
    return combat != nullptr && combat->isAttackAllowed();
```

Replace it with:

```cpp
    // A bow with an arrow, or a loaded crossbow. canBeginWeaponCharge includes the attack gate (isAttackAllowed).
    // A melee weapon or a firearm never starts a draw (Doc R04 A10).
    FGameplayTag failReason;
    return combat != nullptr && combat->canBeginWeaponCharge(failReason);
```

Nothing else in that file changes: `findCombat`, `ActivateAbility` and the release code stay as they are. This change belongs in the Doc R04 guide as well: **record it there.**

### 5.2 Bind the attack input

**Edit** `Private/GameFrameworkClassTable/AwakenCharacter.cpp`, function `AAwakenCharacter::SetupPlayerInputComponent`. Find:

```cpp
    interaction->bindInput(playerInputComponent);
```

Add directly under it:

```cpp
    combat->bindInput(playerInputComponent);
```

`combat` is the member the Character already creates, and `CombatComponent.h` is already included there.

### 5.2a Other players play the melee swing (R07 file, v1.4)

Before v1.4 only the owner saw its own swing: `onAttackStarted` is a local delegate and `UAwakenAnimInstance` listens to it for the owner only. **Edit** `Private/CharacterAnimationFramework/AwakenAnimInstance.cpp`, function `UAwakenAnimInstance::onCosmeticReceived`. Find:

```cpp
        }else if(event.eventTag == T_Cosmetic_Event_Combat_WeaponBroke){
            playMontage(weaponSet->breakMontage.LoadSynchronous());
        }
```

Replace it with:

```cpp
        }else if(event.eventTag == T_Cosmetic_Event_Combat_WeaponBroke){
            playMontage(weaponSet->breakMontage.LoadSynchronous());
        }else if(event.eventTag == T_Cosmetic_Event_Combat_Swing){
            onAttackStarted(E_WeaponType::Melee);   // R03 v1.4: the same random attack montage the owner played
        }
```

The branch sits inside the existing `!pawn->IsLocallyControlled()` test, so the owner does not play its swing twice. `T_CosmeticEventsEnvironmentPresentationFramework.h` is already included in that file. This is the R07 guide's file: note the change there too.

### 5.3 Compile point 5

Build. Expect no errors.

### 5.4 Editor: the attack input

1. Create an Input Action **`IA_Attack`** (Value Type: Digital (bool)) wherever you keep your Input Actions.
2. Add it to your gameplay Input Mapping Context on **Left Mouse Button**. Leave the triggers empty: the code listens for the press (`Started`).
3. **Project Settings, Game, Awaken Combat, Input**: set **Attack Action** to `IA_Attack`.

If your WeaponCharge input action is also on Left Mouse Button, that is correct and intended: both actions fire, Combat ignores the press for a bow or crossbow, and `GA_WeaponCharge` refuses for anything else (5.1).

### 5.5 Editor: weapon data for testing

Combat reads these fields of the weapon definition. Set them on the items you test with (all values are placeholders). Two things the spec does not state are worth knowing:

* Combat uses **`damage`**. The weapon block also has an `attack` field; the spec does not say what it is for, and Combat does not read it (open item OI-1).
* A **bow needs `ammoItemId` too** (the arrow item). The field's comment mentions only the crossbow and the firearm (open item OI-2).

| Item | Fields to set |
|---|---|
| **Unarmed** | `weaponType` = **Melee** (otherwise every empty-handed swing is refused), `damage` 5, `attackSpeed` 1 |
| A melee weapon (the Axe) | `weaponType` Melee, `damage` 20, `attackSpeed` 1, `armorPenetrationPercent` 0.25, `durabilityLossPerUse` above 0 on a **non-starter** weapon to see wear (the starter Axe is unbreakable) |
| A bow | `weaponType` Bow, `damage` 30, `attackSpeed` 1, `ammoItemId` the arrow item |
| A crossbow | `weaponType` Crossbow, `damage` 40, `ammoItemId` the arrow item |
| A firearm | `weaponType` Firearm, `damage` 35, `attackSpeed` 1, `ammoItemId`, `bulletSpeed` 60000, `bulletDrop` 0, `bulletLongestRange` 20000, `recoilPitch` 2, `recoilYaw` 0.5 |
| The arrow item | a `worldMesh` (the projectile shows it) |

---

## Step 6: Tests and dev commands

### 6.1 The automated tests

Three files: `CombatFrameworkTests.cpp` (below), `CombatThrowImpactTests.cpp` (6.1a) and `CombatSelfTestSpec.cpp` (6.1b, which needs `CombatSelfTest.h` from 6.3). Six tests in all.

**New file** `Source/TheAwaken/Private/CombatFramework/Tests/CombatFrameworkTests.cpp`

```cpp
// Combat guide, Step 6: the tests that need no world (Doc B22 Tier 1: numbers in, numbers out).
// Run in the editor: Automation RunTests Awaken.Combat
//
// Covered here:   the damage arithmetic (zone, block, front arc, weapon arithmetic, minimum rule), the draw (charge, damage, spread), the swing interval,
//                 the blood amount, the hit zone defaults, that every damage type fits one FS_DamageEvent (Doc R03 A100), and that DT_DamageTypes
//                 has one row per damage type in the right group.
// NOT covered:    the damage ORDER itself, the melee sweep, projectiles, the events and the two-process cases. They need a running world:
//                 do them with the dev commands and the checklist of Step 7.
//
// A test whose content is missing skips itself with a warning, it does not fail:
//   Step 2.3: DT_DamageTypes, assigned in Project Settings -> Game -> Awaken Combat
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"

namespace{
    // A hit that comes from the front: the attacker stands in front of a holder who faces +X, the hit runs from the attacker toward the holder.
    FVector hitFromAngle(float degreesFromFront){
        const float radians = FMath::DegreesToRadians(degreesFromFront);
        return -FVector(FMath::Cos(radians), FMath::Sin(radians), 0.0f);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMathTest, "Awaken.Combat.Math", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatMathTest::RunTest(const FString& parameters){
    // Zones (3.13): the multiplier scales the attack.
    TestEqual(TEXT("head hit doubles the damage"), CombatMath::applyZone(10.0f, 2.0f), 20.0f);
    TestEqual(TEXT("arm hit takes a quarter off"), CombatMath::applyZone(10.0f, 0.75f), 7.5f);
    TestEqual(TEXT("a negative amount counts as zero"), CombatMath::applyZone(-5.0f, 2.0f), 0.0f);

    // Block (3.8): the share that gets through.
    TestEqual(TEXT("block 0.75 lets a quarter through"), CombatMath::applyBlock(20.0f, 0.75f), 5.0f);
    TestEqual(TEXT("block 1 negates the hit"), CombatMath::applyBlock(20.0f, 1.0f), 0.0f);
    TestEqual(TEXT("block 0 changes nothing"), CombatMath::applyBlock(20.0f, 0.0f), 20.0f);
    TestEqual(TEXT("block above 1 is clamped, never negative damage"), CombatMath::applyBlock(20.0f, 2.0f), 0.0f);

    // The front arc (3.8): the holder faces +X, half angle 60.
    const FVector forward(1.0f, 0.0f, 0.0f);
    TestTrue(TEXT("an attacker straight ahead is inside the arc"), CombatMath::isInsideFrontArc(forward, hitFromAngle(0.0f), 60.0f));
    TestTrue(TEXT("59 degrees is inside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(59.0f), 60.0f));
    TestFalse(TEXT("61 degrees is outside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(61.0f), 60.0f));
    TestFalse(TEXT("an attacker behind is outside"), CombatMath::isInsideFrontArc(forward, hitFromAngle(180.0f), 60.0f));
    TestFalse(TEXT("an unknown direction is never inside the arc"), CombatMath::isInsideFrontArc(forward, FVector::ZeroVector, 60.0f));

    // The weapon arithmetic (3.7 step 4): Damage minus (armor times (1 minus penetration)).
    TestEqual(TEXT("armor 6, penetration 50 percent: 10 - 3"), CombatMath::applyWeaponArithmetic(10.0f, 6.0f, 0.5f), 7.0f);
    TestEqual(TEXT("full penetration ignores armor"), CombatMath::applyWeaponArithmetic(10.0f, 6.0f, 1.0f), 10.0f);
    TestEqual(TEXT("armor above the damage gives zero, never below"), CombatMath::applyWeaponArithmetic(10.0f, 20.0f, 0.0f), 0.0f);

    // The minimum rule (3.9): does not undo a dodge or a full block.
    TestEqual(TEXT("stacked armor cannot make a hit do nothing"), CombatMath::applyMinimumAttackDamage(10.0f, 0.0f, 1.0f), 1.0f);
    TestEqual(TEXT("a hit already at zero stays zero (full block)"), CombatMath::applyMinimumAttackDamage(0.0f, 0.0f, 1.0f), 0.0f);
    TestEqual(TEXT("a hit above the minimum is unchanged"), CombatMath::applyMinimumAttackDamage(10.0f, 4.0f, 1.0f), 4.0f);

    // The draw (3.4).
    TestEqual(TEXT("half way through the draw"), CombatMath::getChargeFraction(0.5, 1.0f), 0.5f);
    TestEqual(TEXT("past full draw is clamped to 1"), CombatMath::getChargeFraction(2.0, 1.0f), 1.0f);
    TestEqual(TEXT("a negative elapsed time is 0"), CombatMath::getChargeFraction(-1.0, 1.0f), 0.0f);
    TestEqual(TEXT("a zero draw time is a full draw, never a division by zero"), CombatMath::getChargeFraction(0.1, 0.0f), 1.0f);
    TestEqual(TEXT("charge 0 does the minimum share"), CombatMath::getChargedDamage(20.0f, 0.0f, 0.25f), 5.0f);
    TestEqual(TEXT("charge 1 does full damage"), CombatMath::getChargedDamage(20.0f, 1.0f, 0.25f), 20.0f);
    TestEqual(TEXT("charge 0.5 is half way"), CombatMath::getChargedDamage(20.0f, 0.5f, 0.25f), 12.5f);
    TestEqual(TEXT("charge 0 has the widest cone"), CombatMath::getSpreadHalfAngleDegrees(0.0f, 3.0f), 3.0f);
    TestEqual(TEXT("charge 1 is perfectly accurate"), CombatMath::getSpreadHalfAngleDegrees(1.0f, 3.0f), 0.0f);

    // The swing interval (3.2) and the blood amount (3.12).
    TestEqual(TEXT("attack speed 2 halves the interval"), CombatMath::getAttackIntervalSeconds(0.8f, 2.0f), 0.4f);
    TestTrue(TEXT("attack speed 0 is a very slow weapon, not a division by zero"), CombatMath::getAttackIntervalSeconds(0.8f, 0.0f) > 10.0f);
    TestEqual(TEXT("blood is factor times damage"), CombatMath::getBloodAmount(0.1f, 20.0f), 2.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatHitZonesTest, "Awaken.Combat.HitZones", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatHitZonesTest::RunTest(const FString& parameters){
    // The built-in defaults are the confirmed values of 3.13. The shipped DA_HitZoneMultipliers must start from the same numbers.
    const UDA_HitZoneMultipliers* zones = GetDefault<UDA_HitZoneMultipliers>();
    TestEqual(TEXT("Head is 2.0"), zones->getMultiplier(E_HitZone::Head), 2.0f);
    TestEqual(TEXT("Arm is 0.75"), zones->getMultiplier(E_HitZone::Arm), 0.75f);
    TestEqual(TEXT("Torso is 1.0"), zones->getMultiplier(E_HitZone::Torso), 1.0f);
    TestEqual(TEXT("Leg is 1.0"), zones->getMultiplier(E_HitZone::Leg), 1.0f);

    TestTrue(TEXT("head is a Head bone"), zones->getZoneForBone(FName(TEXT("head"))) == E_HitZone::Head);
    TestTrue(TEXT("upperarm_l is an Arm bone"), zones->getZoneForBone(FName(TEXT("upperarm_l"))) == E_HitZone::Arm);
    TestTrue(TEXT("hand_r is an Arm bone (arm and hand)"), zones->getZoneForBone(FName(TEXT("hand_r"))) == E_HitZone::Arm);
    TestTrue(TEXT("calf_r is a Leg bone"), zones->getZoneForBone(FName(TEXT("calf_r"))) == E_HitZone::Leg);
    TestTrue(TEXT("ik_hand_l is an Arm bone"), zones->getZoneForBone(FName(TEXT("ik_hand_l"))) == E_HitZone::Arm);
    TestTrue(TEXT("ik_foot_r is a Leg bone"), zones->getZoneForBone(FName(TEXT("ik_foot_r"))) == E_HitZone::Leg);
    // Without a mesh there is no parent to walk to, so a finger bone with no entry counts as Torso. With a mesh it takes the zone of its hand.
    TestTrue(TEXT("a bone with no entry and no mesh counts as Torso"), zones->getZoneForBone(FName(TEXT("index_01_l"))) == E_HitZone::Torso);
    TestTrue(TEXT("a bone with no entry counts as Torso"), zones->getZoneForBone(FName(TEXT("spine_03"))) == E_HitZone::Torso);
    TestTrue(TEXT("no bone counts as Torso"), zones->getZoneForBone(NAME_None) == E_HitZone::Torso);

#if WITH_EDITOR
    // The data check passes on the defaults.
    FDataValidationContext context;
    TestTrue(TEXT("the default zone table passes its data check"), zones->IsDataValid(context) != EDataValidationResult::Invalid);
    FDataValidationContext tuningContext;
    TestTrue(TEXT("the default tuning passes its data check"), GetDefault<UDA_CombatTuning>()->IsDataValid(tuningContext) != EDataValidationResult::Invalid);
#endif
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageEventShapeTest, "Awaken.Combat.DamageEventShape", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageEventShapeTest::RunTest(const FString& parameters){
    // Doc R03 A100: every damage type can be written as one FS_DamageEvent, so no downstream framework needs a separate path.
    const TArray<FGameplayTag>& tags = CombatTags::getDamageTypeTags();
    TestEqual(TEXT("eleven damage types"), tags.Num(), 11);
    for(const FGameplayTag& tag : tags){
        FS_DamageEvent damageEvent;
        damageEvent.damageTypeTag = tag;
        damageEvent.amountBefore = 7.0f;
        TestTrue(*FString::Printf(TEXT("%s is a registered tag"), *tag.ToString()), tag.IsValid());
        TestTrue(*FString::Printf(TEXT("%s sits under DamageType"), *tag.ToString()), tag.MatchesTag(FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType")))));
        TestEqual(TEXT("the amount survives"), damageEvent.amountBefore, 7.0f);
        TestTrue(TEXT("the tag survives"), damageEvent.damageTypeTag == tag);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageTypeTableTest, "Awaken.Combat.DamageTypeTable", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageTypeTableTest::RunTest(const FString& parameters){
    const UDataTable* table = UCombatLibrary::getDamageTypeTable();
    if(table == nullptr){
        // SIM-COMBAT-002: a missing table turns every attack into environment damage, so the test fails instead of passing with a warning.
        AddError(TEXT("DT_DamageTypes is not set: create it and assign it in Project Settings -> Game -> Awaken Combat (guide Step 2.3)."));
        return false;
    }
    const TArray<FGameplayTag>& tags = CombatTags::getDamageTypeTags();
    for(const FGameplayTag& tag : tags){
        const bool hasRow = UCombatLibrary::hasDamageTypeRow(tag);
        TestTrue(*FString::Printf(TEXT("DT_DamageTypes has a row for %s"), *tag.ToString()), hasRow);
        if(!hasRow){
            continue;
        }
        const E_DamageGroup expected = (tag == T_DamageType_Melee.GetTag() || tag == T_DamageType_Projectile.GetTag() || tag == T_DamageType_Explosion.GetTag())
            ? E_DamageGroup::Attack : E_DamageGroup::BodyAndEnvironment;
        TestTrue(*FString::Printf(TEXT("%s is in the group the spec gives it (3.9)"), *tag.ToString()), UCombatLibrary::getDamageTypeRow(tag).group == expected);
        // An attack always raises Cosmetic.Event.Combat.Hit (R03 7). Only a ticking drain may turn the event off in the table.
        if(expected == E_DamageGroup::Attack){
            TestTrue(*FString::Printf(TEXT("%s raises the Hit event"), *tag.ToString()), UCombatLibrary::getDamageTypeRow(tag).raisesHitEvent);
        }
    }
    // No stray rows: every row name is one of the eleven tags.
    for(const FName& rowName : table->GetRowNames()){
        bool isKnown = false;
        for(const FGameplayTag& tag : tags){
            if(tag.GetTagName() == rowName){
                isKnown = true;
            }
        }
        TestTrue(*FString::Printf(TEXT("row %s is a known damage type"), *rowName.ToString()), isKnown);
    }
    return true;
}

#endif
```

### 6.1a `CombatThrowImpactTests.cpp` (K18)

**New file** `Source/TheAwaken/Private/CombatFramework/Tests/CombatThrowImpactTests.cpp`

```cpp
// K18 (PROBLEMS_AND_ACTIONS row 32): Combat's real throw-impact sink. A thrown item hurts what it hits; a thrown weapon loses one use.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CombatFramework/CombatServices.h"
#include "CombatFramework/CombatTestDummy.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatThrowImpactTest, "Awaken.Combat.ThrowImpact", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatThrowImpactTest::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    UCombatServices* combat = UCombatServices::get(fixture.world());
    if(!TestNotNull(TEXT("Combat services"), combat)){
        return false;
    }
    UDA_ItemDefinition* stone = fixture.addHeavy(TEXT("ThrowStone"), 1, 15.0f);
    UDA_ItemDefinition* knife = fixture.addInstanced(TEXT("ThrowKnife"), 5, 2.0f);
    knife->weaponType = E_WeaponType::Thrown;
    knife->damage = 25.0f;
    knife->durabilityLossPerUse = 1.0f;

    ACombatTestDummy* target = fixture.world()->SpawnActorDeferred<ACombatTestDummy>(ACombatTestDummy::StaticClass(), FTransform(FVector(400.0f, 0.0f, 100.0f)));
    target->maxHP = 1000.0f;
    target->FinishSpawning(FTransform(FVector(400.0f, 0.0f, 100.0f)));
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(target);
    if(!TestNotNull(TEXT("the target has vitals"), vitals)){
        return false;
    }

    FS_InventoryEntry stoneEntry;
    stoneEntry.itemId = stone->itemId;
    stoneEntry.totalQuantity = 1;
    const float before = vitals->getCurrentHP();
    TestTrue(TEXT("a thrown stone lands"), combat->applyThrowImpact_Implementation(target, nullptr, stoneEntry, 15.0f, target->GetActorLocation()));
    TestTrue(TEXT("and hurt the target (no longer a stub)"), vitals->getCurrentHP() < before);

    FS_InventoryEntry knifeEntry;
    knifeEntry.itemId = knife->itemId;
    knifeEntry.totalQuantity = 1;
    knifeEntry.instanceId = FGuid::NewGuid();
    knifeEntry.state.durability = 2.0f;
    TestTrue(TEXT("a thrown knife with uses left lands"), combat->applyThrowImpact_Implementation(target, nullptr, knifeEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("and lost one use"), FMath::IsNearlyEqual(knifeEntry.state.durability, 1.0f));
    TestFalse(TEXT("its last use breaks it: it does not land"), combat->applyThrowImpact_Implementation(target, nullptr, knifeEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("a missing target lands without a hit"), combat->applyThrowImpact_Implementation(nullptr, nullptr, stoneEntry, 15.0f, FVector::ZeroVector));

    // R03 v1.4 (OI-14): a bomb explodes where it lands, hurts the target through the blast, and is spent.
    UDA_ItemDefinition* bomb = fixture.addHeavy(TEXT("ThrowBomb"), 1, 5.0f);
    bomb->explosionRadius = 300.0f;
    bomb->explosionDamage = 40.0f;
    FS_InventoryEntry bombEntry;
    bombEntry.itemId = bomb->itemId;
    bombEntry.totalQuantity = 1;
    const float beforeBlast = vitals->getCurrentHP();
    TestFalse(TEXT("a bomb is spent: it does not land as a loose item"), combat->applyThrowImpact_Implementation(target, nullptr, bombEntry, 0.0f, target->GetActorLocation()));
    TestTrue(TEXT("and its blast hurt the target"), vitals->getCurrentHP() < beforeBlast);
    return true;
}

#endif
```

### 6.1b `CombatSelfTestSpec.cpp` (SIM-COMBAT-002)

**New file** `Source/TheAwaken/Private/CombatFramework/Tests/CombatSelfTestSpec.cpp`

```cpp
// SIM-COMBAT-002: the damage-order checks of Awaken.Combat.SelfTest as an automation test, so a run of Awaken.Combat. executes them.
// It runs in R01's fixture world (a private game world). D1 needs a player pawn and is reported as skipped here; the console command
// in a PIE session still covers it. With today's content the checks that need DT_DamageTypes fail, as Awaken.Combat.DamageTypeTable does.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CombatFramework/CombatSelfTest.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatSelfTestDamageOrder, "Awaken.Combat.SelfTest.DamageOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatSelfTestDamageOrder::RunTest(const FString& parameters){
    FInventoryTestFixture::expectForeignStartupErrors(*this);
    FInventoryTestFixture fixture;
    const FS_CombatSelfTestResult result = CombatSelfTest::run(fixture.world());
    for(const FString& failure : result.failures){
        AddError(FString::Printf(TEXT("Damage order check failed: %s"), *failure));
    }
    for(const FString& skip : result.skipped){
        AddInfo(FString::Printf(TEXT("Skipped in the fixture world: %s"), *skip));
    }
    AddInfo(FString::Printf(TEXT("%d passed, %d failed"), result.passed, result.failed));
    TestTrue(TEXT("at least one damage-order check ran"), result.passed + result.failed > 0);
    return result.failed == 0;
}

#endif
```

### 6.2 The temporary test dummy

The project has no NPC character. Without something to hit, NPC armor, hit zones, instant enemy death and the friendly-NPC refusal cannot be tested. This is the smallest NPC the damage order can run against. It is **TEMPORARY**: delete it and the `SpawnDummy` command once the Combat self-test runs on a Blueprint child of `ABaseAICharacter` (`BP_AI_CombatTarget`, Doc B12 guide problem 22). The real NPC class exists now; the self-test still uses this dummy.

**New file** `Source/TheAwaken/Public/CombatFramework/CombatTestDummy.h`

```cpp
// Public/CombatFramework/CombatTestDummy.h (TEMPORARY, test only)
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "CombatTestDummy.generated.h"

class UAbilitySystemComponent;
class UAS_CoreVitals;
class UCombatComponent;

// TEMPORARY (Doc B12 guide problem 22): delete once the Combat self-test runs on a Blueprint child of ABaseAICharacter (BP_AI_CombatTarget). The project has no NPC character yet, so there is nothing for the Combat framework to hit
// except another player. This is the smallest NPC that the damage order can run against: its own Ability System Component, the core vitals set, and a Combat
// component. It is spawned by Awaken.Combat.SpawnDummy. Make a Blueprint child (BP_CombatDummy) and give it a skeletal mesh with a physics asset to test hit zones.
// Delete this class and the SpawnDummy command when the real NPC exists.
UCLASS(Blueprintable)
class THEAWAKEN_API ACombatTestDummy : public ACharacter, public IAbilitySystemInterface{
    GENERATED_BODY()

public:
    ACombatTestDummy();

    virtual void BeginPlay() override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Combat|Test")
    float maxHP = 100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Combat|Test")
    float armor = 0.0f;

private:
    UPROPERTY()
    TObjectPtr<UAbilitySystemComponent> abilitySystem;
    UPROPERTY()
    TObjectPtr<UAS_CoreVitals> coreVitals;
    UPROPERTY()
    TObjectPtr<UCombatComponent> combat;
};
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatTestDummy.cpp`

```cpp
// TEMPORARY, test only: see CombatTestDummy.h.
#include "CombatFramework/CombatTestDummy.h"
#include "CombatFramework/CombatComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "AbilitySystemComponent.h"

ACombatTestDummy::ACombatTestDummy(){
    abilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    abilitySystem->SetIsReplicated(true);
    abilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
    // An attribute set that is a default subobject of the owner is added to its Ability System Component automatically.
    coreVitals = CreateDefaultSubobject<UAS_CoreVitals>(TEXT("CoreVitals"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
}

UAbilitySystemComponent* ACombatTestDummy::GetAbilitySystemComponent() const{
    return abilitySystem;
}

void ACombatTestDummy::BeginPlay(){
    Super::BeginPlay();
    abilitySystem->InitAbilityActorInfo(this, this);
    if(HasAuthority()){
        // The same call Stats makes for a real NPC (R08 S1): maximum and current health, armor, no stamina, not essential.
        coreVitals->initializeNpc(nullptr, maxHP, armor, false, false);
    }
}
```

### 6.3 The dev commands (non-shipping)

Same pattern as `ProgressionCheatCommands.cpp`: registered straight with the console, host only for anything that changes state, one log line per command. When Doc B22's cheat manager exists, move the registrations there.

**New file** `Source/TheAwaken/Private/CombatFramework/CombatSelfTest.h`

```cpp
#pragma once

#include "CoreMinimal.h"

class UWorld;

#if !UE_BUILD_SHIPPING

// SIM-COMBAT-002: what one run of the damage-order self-test found. The checks live in CombatCheatCommands.cpp (Awaken.Combat.SelfTest);
// the automation spec Awaken.Combat.SelfTest.DamageOrder runs the same function, so the two never drift apart.
struct FS_CombatSelfTestResult{
    int32 passed = 0;
    int32 failed = 0;
    TArray<FString> failures;   // "<check name> (<got / expected>)"
    TArray<FString> skipped;    // checks that need something the world does not have (a player pawn, the message subsystem)
};

namespace CombatSelfTest{
    // Host or standalone world. Spawns six ACombatTestDummy actors, runs the damage order against them, and destroys them.
    FS_CombatSelfTestResult run(UWorld* world);
}

#endif
```

**New file** `Source/TheAwaken/Private/CombatFramework/CombatCheatCommands.cpp`

```cpp
// Non-shipping dev commands of the Combat guide (Doc B22 3.2): a command runs on the host, goes through the public functions of the framework,
// logs one line with its result, and never saves. Registered straight with the console, in the pattern of ProgressionCheatCommands.cpp.
// When Doc B22's cheat manager exists, move the registration there. Delete this file to remove the commands.
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatSelfTest.h"
#include "CombatFramework/CombatLibrary.h"

#if !UE_BUILD_SHIPPING

#include "CombatFramework/CombatMath.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"

#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/CombatTestDummy.h"
#include "CombatFramework/Stubs/CombatStubs.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "Misc/ScopeExit.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

// Named so that a unity build never merges these helpers with another file's anonymous namespace (integration fix, see INTEGRATION_CHANGES_Mohamed.md).
namespace CombatCheatCommands{
namespace{
    const TCHAR* roleOf(const UWorld* world){
        const ENetMode netMode = world->GetNetMode();
        if(netMode == NM_Standalone){
            return TEXT("Offline");
        }
        return netMode == NM_Client ? TEXT("Client") : TEXT("Host");
    }

    // The pawn of player number index (0 = the first, the host's own player).
    APawn* playerPawnOf(UWorld* world, int32 index){
        if(world == nullptr){
            return nullptr;
        }
        int32 counter = 0;
        for(FConstPlayerControllerIterator iterator = world->GetPlayerControllerIterator(); iterator; ++iterator){
            if(counter == index){
                return iterator->Get() != nullptr ? iterator->Get()->GetPawn() : nullptr;
            }
            counter++;
        }
        return nullptr;
    }

    bool isHost(UWorld* world, const TCHAR* command){
        if(world == nullptr || world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenCombat, Warning, TEXT("[Client] %s ignored: run it on the host."), command);
            return false;
        }
        return true;
    }

    FString describe(const FS_DamageResult& result){
        if(result.isRefused){
            return FString::Printf(TEXT("REFUSED (%s)"), *result.failReason.ToString());
        }
        return FString::Printf(TEXT("dodged=%d blocked=%d depleted=%d applied=%.2f health %.2f -> %.2f"), result.isDodged, result.isBlocked, result.isDepleted, result.amountApplied, result.healthBefore, result.healthAfter);
    }

    // ---------------- Awaken.Combat.SelfTest ----------------

    // One line per check: PASS or FAIL with the numbers, and a running count.
    struct FS_CombatSelfTest{
        int32 passed = 0;
        int32 failed = 0;
        TArray<FString> failures;   // SIM-COMBAT-002: the automation spec reports each one
        TArray<FString> skipped;

        void expect(const TCHAR* name, bool isOk, const FString& detail){
            if(isOk){
                passed++;
            }else{
                failed++;
                failures.Add(FString::Printf(TEXT("%s (%s)"), name, *detail));
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest %s: %s (%s)"), isOk ? TEXT("PASS") : TEXT("FAIL"), name, *detail);
        }

        void checkNumber(const TCHAR* name, float actual, float expected){
            expect(name, FMath::IsNearlyEqual(actual, expected, 0.01f), FString::Printf(TEXT("got %.2f, expected %.2f"), actual, expected));
        }
    };

    ACombatTestDummy* spawnSelfTestDummy(UWorld* world, const FVector& location, float maxHP, float armor, bool isFriendly){
        const FTransform transform(FRotator::ZeroRotator, location);
        ACombatTestDummy* dummy = world->SpawnActorDeferred<ACombatTestDummy>(ACombatTestDummy::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
        if(dummy == nullptr){
            return nullptr;
        }
        dummy->maxHP = maxHP;
        dummy->armor = armor;
        if(isFriendly){
            dummy->Tags.Add(FName(TEXT("Awaken.FriendlyNpc")));
        }
        dummy->FinishSpawning(transform);
        return dummy;
    }

    FS_DamageEvent makeSelfTestEvent(AActor* victim, AActor* instigator, const FGameplayTag& type, float amount, FName bone, const FVector& hitDirection){
        FS_DamageEvent damageEvent;
        damageEvent.victim = victim;
        damageEvent.instigator = instigator;
        damageEvent.damageTypeTag = type;
        damageEvent.amountBefore = amount;
        damageEvent.hitBone = bone;
        damageEvent.hitLocation = victim->GetActorLocation();
        damageEvent.hitDirection = hitDirection;
        return damageEvent;
    }

    // What the order should answer for an attack on an NPC: zone, then block, then armor and the minimum. The arithmetic itself is proved by
    // Awaken.Combat.Math, so this proves the ORDER and the wiring around it.
    float expectedAttack(float amount, float zoneMultiplier, float armor, float blockMitigation, const UDA_CombatTuning& tuning){
        float damage = CombatMath::applyZone(amount, zoneMultiplier);
        damage = CombatMath::applyBlock(damage, blockMitigation);
        if(damage > 0.0f){
            const float afterArmor = CombatMath::applyWeaponArithmetic(damage, armor, 0.0f);
            damage = CombatMath::applyMinimumAttackDamage(damage, afterArmor, tuning.minimumAttackDamage);
        }
        return damage;
    }

    float healthOf(AActor* actor){
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(actor);
        return vitals != nullptr ? vitals->getCurrentHP() : -1.0f;
    }

    FS_CombatSelfTest runSelfTest(UWorld* world){
        FS_CombatSelfTest run;
        const UDA_CombatTuning& tuning = *UCombatLibrary::getTuning();
        const UDA_HitZoneMultipliers& zones = *UCombatLibrary::getHitZones();
        const float torso = zones.getMultiplier(E_HitZone::Torso);
        APawn* player = playerPawnOf(world, 0);
        const FVector origin = (player != nullptr ? player->GetActorLocation() : FVector::ZeroVector) + FVector(600.0f, 0.0f, 150.0f);
        const FGameplayTag melee = T_DamageType_Melee.GetTag();
        const FGameplayTag fall = T_DamageType_Fall.GetTag();

        // Doc B12 registers the real faction seam, and ACombatTestDummy is not an AI character: the actor-tag stub answers for this run only.
        UInventoryServices* registry = UInventoryServices::get(world);
        UObject* realFaction = registry != nullptr ? registry->getSeam(UBPI_CombatFaction::StaticClass()) : nullptr;
        if(registry != nullptr){
            registry->registerSeam(UBPI_CombatFaction::StaticClass(), NewObject<UStubCombatFaction>(registry));
        }
        ON_SCOPE_EXIT{
            if(registry != nullptr && realFaction != nullptr){
                registry->registerSeam(UBPI_CombatFaction::StaticClass(), realFaction);
            }
        };

        // Six dummies, 250 cm apart so that the bomb of check F reaches only one of them.
        TArray<ACombatTestDummy*> spawned;
        for(int32 slot = 0; slot < 6; slot++){
            // Slot 2 dies in one hit (check C), slot 3 is for the depletion outside the order (check E), the rest take a beating.
            const float maxHP = slot == 2 ? 30.0f : (slot == 3 ? 20.0f : 10000.0f);
            const float armor = slot == 1 ? 50.0f : 0.0f;
            ACombatTestDummy* dummy = spawnSelfTestDummy(world, origin + FVector(0.0f, 250.0f * slot, 0.0f), maxHP, armor, slot == 4);
            if(dummy == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("SelfTest stopped: a dummy could not be spawned."));
                for(ACombatTestDummy* made : spawned){
                    made->Destroy();
                }
                run.expect(TEXT("setup: six dummies spawn"), false, TEXT("a dummy could not be spawned"));
                return run;
            }
            spawned.Add(dummy);
        }
        ACombatTestDummy* dummyA = spawned[0];
        ACombatTestDummy* dummyB = spawned[1];
        ACombatTestDummy* dummyC = spawned[2];
        ACombatTestDummy* dummyE = spawned[3];
        ACombatTestDummy* dummyD = spawned[4];
        ACombatTestDummy* dummyF = spawned[5];

        // ---- A: no armor, 10000 health: zones, dodge, block, refusals ----
        const FVector fromFront = -dummyA->GetActorForwardVector();
        const FVector fromBehind = dummyA->GetActorForwardVector();
        UAbilitySystemComponent* ascA = dummyA->GetAbilitySystemComponent();
        auto hitA = [&](const FGameplayTag& type, float amount, FName bone, const FVector& direction){
            return UCombatLibrary::applyDamage(dummyA, makeSelfTestEvent(dummyA, nullptr, type, amount, bone, direction));
        };

        run.checkNumber(TEXT("A1 no bone counts as torso"), hitA(melee, 10.0f, NAME_None, fromFront).amountApplied, expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A2 head zone"), hitA(melee, 10.0f, FName(TEXT("head")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Head), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A3 arm zone"), hitA(melee, 10.0f, FName(TEXT("upperarm_l")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Arm), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A4 leg zone"), hitA(melee, 10.0f, FName(TEXT("calf_r")), fromFront).amountApplied, expectedAttack(10.0f, zones.getMultiplier(E_HitZone::Leg), 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A5 an unlisted bone with no skeleton counts as torso"), hitA(melee, 10.0f, FName(TEXT("index_01_l")), fromFront).amountApplied, expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning));
        run.checkNumber(TEXT("A6 body and environment damage ignores zones"), hitA(fall, 10.0f, FName(TEXT("head")), fromFront).amountApplied, 10.0f);

        const FS_DamageResult invalid = UCombatLibrary::applyDamage(dummyA, makeSelfTestEvent(dummyA, nullptr, FGameplayTag(), 10.0f, NAME_None, fromFront));
        run.expect(TEXT("A7 no damage type is refused"), invalid.isRefused && invalid.failReason == T_Combat_FailReason_InvalidRequest.GetTag(), invalid.failReason.ToString());

        ascA->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 1);
        const FS_DamageResult dodged = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A8 a dodged attack is not refused and does nothing"), dodged.isDodged && !dodged.isRefused && dodged.amountApplied == 0.0f, FString::Printf(TEXT("dodged=%d refused=%d applied=%.2f"), dodged.isDodged, dodged.isRefused, dodged.amountApplied));
        run.checkNumber(TEXT("A9 body and environment damage ignores a dodge"), hitA(fall, 10.0f, NAME_None, fromFront).amountApplied, 10.0f);
        ascA->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 0);

        ascA->SetLooseGameplayTagCount(T_Action_Block, 1);
        const FS_DamageResult blockedFront = hitA(melee, 20.0f, NAME_None, fromFront);
        run.expect(TEXT("A10 block from the front"), blockedFront.isBlocked && FMath::IsNearlyEqual(blockedFront.amountApplied, expectedAttack(20.0f, torso, 0.0f, tuning.blockMitigationFraction, tuning), 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), blockedFront.isBlocked, blockedFront.amountApplied));
        const FS_DamageResult blockedBehind = hitA(melee, 20.0f, NAME_None, fromBehind);
        run.expect(TEXT("A11 block does not work from behind"), !blockedBehind.isBlocked && FMath::IsNearlyEqual(blockedBehind.amountApplied, expectedAttack(20.0f, torso, 0.0f, 0.0f, tuning), 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), blockedBehind.isBlocked, blockedBehind.amountApplied));
        const FS_DamageResult fallWhileBlocking = hitA(fall, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A12 block does not touch body and environment damage"), !fallWhileBlocking.isBlocked && FMath::IsNearlyEqual(fallWhileBlocking.amountApplied, 10.0f, 0.01f), FString::Printf(TEXT("blocked=%d applied=%.2f"), fallWhileBlocking.isBlocked, fallWhileBlocking.amountApplied));
        ascA->SetLooseGameplayTagCount(T_Action_Block, 0);

        ascA->SetLooseGameplayTagCount(T_Player_State_Incapacitated, 1);
        const FS_DamageResult incapacitated = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A13 an Incapacitated target is refused"), incapacitated.isRefused && incapacitated.failReason == T_Combat_FailReason_TargetProtected.GetTag(), incapacitated.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Player_State_Incapacitated, 0);
        ascA->SetLooseGameplayTagCount(T_Dialogue_State_Active, 1);
        const FS_DamageResult inDialogue = hitA(fall, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A14 a target in a dialogue is refused, whatever the source"), inDialogue.isRefused && inDialogue.failReason == T_Combat_FailReason_TargetProtected.GetTag(), inDialogue.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Dialogue_State_Active, 0);
        ascA->SetLooseGameplayTagCount(T_Stats_Dev_God, 1);
        const FS_DamageResult god = hitA(melee, 10.0f, NAME_None, fromFront);
        run.expect(TEXT("A15 the dev God flag is refused before anything is spent"), god.isRefused && god.failReason == T_Combat_FailReason_TargetProtected.GetTag(), god.failReason.ToString());
        ascA->SetLooseGameplayTagCount(T_Stats_Dev_God, 0);

        // ---- B: armor 50: the arithmetic and the minimum ----
        auto hitB = [&](float amount){
            return UCombatLibrary::applyDamage(dummyB, makeSelfTestEvent(dummyB, nullptr, melee, amount, NAME_None, fromFront)).amountApplied;
        };
        run.checkNumber(TEXT("B1 armor above the damage leaves the minimum"), hitB(10.0f), expectedAttack(10.0f, torso, 50.0f, 0.0f, tuning));
        run.checkNumber(TEXT("B2 armor takes its share off a big hit"), hitB(100.0f), expectedAttack(100.0f, torso, 50.0f, 0.0f, tuning));

        // ---- C, E: the order of the events on a death, and a depletion that does not come through the order ----
        TArray<FString> order;
        AActor* watched = nullptr;
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(world);
        FGameplayMessageListenerHandle appliedHandle;
        FGameplayMessageListenerHandle depletedHandle;
        FGameplayMessageListenerHandle deathHandle;
        if(messages != nullptr){
            appliedHandle = messages->RegisterListener<FS_DamageEvent>(T_Combat_DamageApplied.GetTag(), [&order, &watched](FGameplayTag channel, const FS_DamageEvent& message){
                if(message.victim == watched){
                    order.Add(TEXT("DamageApplied"));
                }
            });
            depletedHandle = messages->RegisterListener<FS_HPDepletedMessage>(T_Combat_HPDepleted.GetTag(), [&order, &watched](FGameplayTag channel, const FS_HPDepletedMessage& message){
                if(message.victim == watched){
                    order.Add(TEXT("HPDepleted"));
                }
            });
            deathHandle = messages->RegisterListener<FS_DeathMessage>(T_Combat_Death.GetTag(), [&order, &watched](FGameplayTag channel, const FS_DeathMessage& message){
                if(message.victim == watched){
                    order.Add(TEXT("Death"));
                }
            });

            watched = dummyC;
            const FS_DamageResult lethal = UCombatLibrary::applyDamage(dummyC, makeSelfTestEvent(dummyC, nullptr, melee, 40.0f, NAME_None, fromFront));
            run.expect(TEXT("C1 a lethal hit depletes health"), lethal.isDepleted && healthOf(dummyC) <= 0.0f, FString::Printf(TEXT("depleted=%d health=%.2f"), lethal.isDepleted, healthOf(dummyC)));
            run.expect(TEXT("C2 DamageApplied, then HPDepleted, then Death"), FString::Join(order, TEXT(",")) == TEXT("DamageApplied,HPDepleted,Death"), FString::Join(order, TEXT(",")));
            const UCombatComponent* combatC = UCombatLibrary::findCombat(dummyC);
            run.expect(TEXT("C3 an NPC death is confirmed at once"), combatC != nullptr && combatC->isDeathConfirmed(), TEXT("isDeathConfirmed"));
            const FS_DamageResult corpse = UCombatLibrary::applyDamage(dummyC, makeSelfTestEvent(dummyC, nullptr, melee, 10.0f, NAME_None, fromFront));
            run.expect(TEXT("C4 a dead target is refused"), corpse.isRefused && corpse.failReason == T_Combat_FailReason_TargetProtected.GetTag(), corpse.failReason.ToString());

            order.Reset();
            watched = dummyE;
            UStatsLibrary::modifyHP(dummyE, -9999.0f, T_DamageType_Poison.GetTag(), nullptr);
            run.expect(TEXT("E1 a depletion outside the order still sends HPDepleted and Death, and no DamageApplied"), FString::Join(order, TEXT(",")) == TEXT("HPDepleted,Death"), FString::Join(order, TEXT(",")));

            appliedHandle.Unregister();
            depletedHandle.Unregister();
            deathHandle.Unregister();
        }else{
            UE_LOG(LogAwakenCombat, Warning, TEXT("SelfTest C and E skipped: no message subsystem."));
            run.skipped.Add(TEXT("C and E: no message subsystem"));
        }

        // ---- D: a friendly NPC ----
        if(player != nullptr){
            const FS_DamageResult byPlayer = UCombatLibrary::applyDamage(dummyD, makeSelfTestEvent(dummyD, player, melee, 10.0f, NAME_None, fromFront));
            run.expect(TEXT("D1 a player cannot damage a friendly NPC"), byPlayer.isRefused && byPlayer.failReason == T_Combat_FailReason_TargetProtected.GetTag(), byPlayer.failReason.ToString());
        }else{
            UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest D1 SKIPPED: no player 0 pawn to act as the attacker"));
            run.skipped.Add(TEXT("D1: no player 0 pawn"));
        }
        const FS_DamageResult byWorld = UCombatLibrary::applyDamage(dummyD, makeSelfTestEvent(dummyD, nullptr, fall, 10.0f, NAME_None, fromFront));
        run.expect(TEXT("D2 the environment can still hurt a friendly NPC"), !byWorld.isRefused && FMath::IsNearlyEqual(byWorld.amountApplied, 10.0f, 0.01f), FString::Printf(TEXT("refused=%d applied=%.2f"), byWorld.isRefused, byWorld.amountApplied));

        // ---- F: a bomb ----
        const float healthBeforeBomb = healthOf(dummyF);
        const int32 bombHits = UCombatLibrary::applyExplosion(world, dummyF->GetActorLocation(), 100.0f, 10.0f, nullptr, NAME_None);
        run.expect(TEXT("F1 a bomb hits the one character in its radius, as an attack with no zone"), bombHits == 1 && FMath::IsNearlyEqual(healthBeforeBomb - healthOf(dummyF), expectedAttack(10.0f, torso, 0.0f, 0.0f, tuning), 0.01f), FString::Printf(TEXT("hits=%d lost=%.2f"), bombHits, healthBeforeBomb - healthOf(dummyF)));

        for(ACombatTestDummy* dummy : spawned){
            dummy->Destroy();
        }
        UE_LOG(LogAwakenCombat, Log, TEXT("SelfTest finished: %d passed, %d failed"), run.passed, run.failed);
        return run;
    }

    FAutoConsoleCommandWithWorldAndArgs cmdHit(TEXT("Awaken.Combat.Hit"), TEXT("Awaken.Combat.Hit <DamageType> <amount> [bone] [playerIndex]. Host. Damage with NO instigator on a player (default player 0), through the full damage order. Example: Awaken.Combat.Hit DamageType.Fall 10"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.Hit"))){
                return;
            }
            if(args.Num() < 2){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.Hit <DamageType> <amount> [bone] [playerIndex]"));
                return;
            }
            APawn* pawn = playerPawnOf(world, args.Num() > 3 ? FCString::Atoi(*args[3]) : 0);
            if(pawn == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.Hit: that player has no pawn."));
                return;
            }
            FS_DamageEvent damageEvent;
            damageEvent.victim = pawn;
            damageEvent.amountBefore = FCString::Atof(*args[1]);
            damageEvent.damageTypeTag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
            damageEvent.hitBone = args.Num() > 2 ? FName(*args[2]) : NAME_None;
            damageEvent.hitLocation = pawn->GetActorLocation();
            // A hit from the front, so Block can be tried: the hit runs against the way the victim faces.
            damageEvent.hitDirection = -pawn->GetActorForwardVector();
            const FS_DamageResult result = UCombatLibrary::applyDamage(pawn, damageEvent);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Hit %s %s: %s"), roleOf(world), *args[0], *args[1], *describe(result));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdHitNearest(TEXT("Awaken.Combat.HitNearest"), TEXT("Awaken.Combat.HitNearest <amount> [bone] [DamageType]. Host. Player 0 hits the nearest character that is not a player, as an attack with the held weapon's penetration. Default type DamageType.Melee."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.HitNearest"))){
                return;
            }
            APawn* attacker = playerPawnOf(world, 0);
            if(attacker == nullptr || args.Num() < 1){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.HitNearest <amount> [bone] [DamageType] (needs a player 0 pawn)"));
                return;
            }
            APawn* nearest = nullptr;
            float nearestDistance = TNumericLimits<float>::Max();
            for(TActorIterator<APawn> iterator(world); iterator; ++iterator){
                APawn* candidate = *iterator;
                if(candidate == attacker || UCombatLibrary::isPlayerActor(candidate) || UCombatLibrary::findCombat(candidate) == nullptr){
                    continue;
                }
                const float distance = FVector::Dist(candidate->GetActorLocation(), attacker->GetActorLocation());
                if(distance < nearestDistance){
                    nearestDistance = distance;
                    nearest = candidate;
                }
            }
            if(nearest == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.HitNearest: no NPC with a Combat component in the level."));
                return;
            }
            const UCombatComponent* combat = UCombatLibrary::findCombat(attacker);
            const UDA_ItemDefinition* weapon = combat != nullptr ? combat->getResolvedWeapon() : nullptr;
            FS_DamageEvent damageEvent;
            damageEvent.instigator = attacker;
            damageEvent.victim = nearest;
            damageEvent.amountBefore = FCString::Atof(*args[0]);
            damageEvent.damageTypeTag = FGameplayTag::RequestGameplayTag(FName(args.Num() > 2 ? *args[2] : TEXT("DamageType.Melee")), false);
            damageEvent.weaponItemId = weapon != nullptr ? weapon->itemId : NAME_None;
            damageEvent.hitBone = args.Num() > 1 ? FName(*args[1]) : NAME_None;
            damageEvent.hitLocation = nearest->GetActorLocation();
            damageEvent.hitDirection = (nearest->GetActorLocation() - attacker->GetActorLocation()).GetSafeNormal();
            const FS_DamageResult result = UCombatLibrary::applyDamage(nearest, damageEvent);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.HitNearest on %s (%.0f cm): %s"), roleOf(world), *nearest->GetName(), nearestDistance, *describe(result));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdExplode(TEXT("Awaken.Combat.Explode"), TEXT("Awaken.Combat.Explode <radius> <damage>. Host. A bomb 300 cm in front of player 0, thrown by player 0. Every character in the radius is hit as DamageType.Explosion."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.Explode"))){
                return;
            }
            APawn* pawn = playerPawnOf(world, 0);
            if(pawn == nullptr || args.Num() < 2){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.Explode <radius> <damage> (needs a player 0 pawn)"));
                return;
            }
            const FVector center = pawn->GetActorLocation() + pawn->GetActorForwardVector() * 300.0f;
            const int32 hits = UCombatLibrary::applyExplosion(world, center, FCString::Atof(*args[0]), FCString::Atof(*args[1]), pawn, NAME_None);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Explode radius %s damage %s: %d target(s) hit"), roleOf(world), *args[0], *args[1], hits);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSpawnDummy(TEXT("Awaken.Combat.SpawnDummy"), TEXT("Awaken.Combat.SpawnDummy [maxHP] [armor] [friendly|enemy] [blueprintClassPath]. Host. Spawns a test NPC 400 cm in front of player 0 (default 100 HP, armor 0, enemy). 'friendly' tags it so a player cannot damage it. A Blueprint child with a mesh: /Game/Combat/BP_CombatDummy.BP_CombatDummy_C"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SpawnDummy"))){
                return;
            }
            APawn* pawn = playerPawnOf(world, 0);
            if(pawn == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: player 0 has no pawn."));
                return;
            }
            UClass* dummyClass = ACombatTestDummy::StaticClass();
            if(args.Num() > 3){
                UClass* loaded = StaticLoadClass(ACombatTestDummy::StaticClass(), nullptr, *args[3]);
                if(loaded == nullptr){
                    UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: no ACombatTestDummy class at '%s'."), *args[3]);
                    return;
                }
                dummyClass = loaded;
            }
            const FVector location = pawn->GetActorLocation() + pawn->GetActorForwardVector() * 400.0f;
            const FRotator rotation = (-pawn->GetActorForwardVector()).Rotation();
            FActorSpawnParameters spawnParameters;
            spawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
            ACombatTestDummy* dummy = world->SpawnActorDeferred<ACombatTestDummy>(dummyClass, FTransform(rotation, location), nullptr, nullptr, spawnParameters.SpawnCollisionHandlingOverride);
            if(dummy == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.SpawnDummy: the spawn failed."));
                return;
            }
            dummy->maxHP = args.Num() > 0 ? FCString::Atof(*args[0]) : 100.0f;
            dummy->armor = args.Num() > 1 ? FCString::Atof(*args[1]) : 0.0f;
            if(args.Num() > 2 && args[2].Equals(TEXT("friendly"), ESearchCase::IgnoreCase)){
                dummy->Tags.Add(FName(TEXT("Awaken.FriendlyNpc")));
            }
            dummy->FinishSpawning(FTransform(rotation, location));
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.SpawnDummy: %s, maxHP %.0f armor %.0f"), roleOf(world), *dummy->GetName(), dummy->maxHP, dummy->armor);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClearDummies(TEXT("Awaken.Combat.ClearDummies"), TEXT("Awaken.Combat.ClearDummies. Host. Destroys every test dummy, so Awaken.Combat.HitNearest cannot pick an older one."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.ClearDummies"))){
                return;
            }
            TArray<ACombatTestDummy*> dummies;
            for(TActorIterator<ACombatTestDummy> iterator(world); iterator; ++iterator){
                dummies.Add(*iterator);
            }
            for(ACombatTestDummy* dummy : dummies){
                dummy->Destroy();
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.ClearDummies: %d destroyed"), roleOf(world), dummies.Num());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSetState(TEXT("Awaken.Combat.SetState"), TEXT("Awaken.Combat.SetState <block|dodge|clear>. Host. Puts every test dummy into Block (Action.Block), into the dodge window (Action.State.DodgeInvulnerable), or clears both. A dummy has no abilities, so this adds the loose tag the real ability would add."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SetState"))){
                return;
            }
            if(args.Num() < 1){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Usage: Awaken.Combat.SetState <block|dodge|clear>"));
                return;
            }
            int32 changed = 0;
            for(TActorIterator<ACombatTestDummy> iterator(world); iterator; ++iterator){
                UAbilitySystemComponent* asc = iterator->GetAbilitySystemComponent();
                if(asc == nullptr){
                    continue;
                }
                // Clear first, so the command can be repeated and never stacks a tag.
                asc->SetLooseGameplayTagCount(T_Action_Block, 0);
                asc->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 0);
                if(args[0].Equals(TEXT("block"), ESearchCase::IgnoreCase)){
                    asc->SetLooseGameplayTagCount(T_Action_Block, 1);
                }else if(args[0].Equals(TEXT("dodge"), ESearchCase::IgnoreCase)){
                    asc->SetLooseGameplayTagCount(T_Action_State_DodgeInvulnerable, 1);
                }
                changed++;
            }
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.SetState %s: %d dummy(ies)"), roleOf(world), *args[0], changed);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdWeapon(TEXT("Awaken.Combat.Weapon"), TEXT("Awaken.Combat.Weapon [playerIndex]. Logs the weapon the Combat component resolves for that player (default 0), and whether an attack is allowed now."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            APawn* pawn = playerPawnOf(world, args.Num() > 0 ? FCString::Atoi(*args[0]) : 0);
            UCombatComponent* combat = UCombatLibrary::findCombat(pawn);
            if(combat == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.Weapon: no pawn with a Combat component."));
                return;
            }
            const UDA_ItemDefinition* weapon = combat->getResolvedWeapon();
            FGameplayTag failReason;
            const bool canAttack = combat->canAttack(failReason);
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.Weapon: item=%s type=%s damage=%.2f attackSpeed=%.2f penetration=%.2f ammo=%s | canAttack=%d (%s) charging=%d charge=%.2f"),
                roleOf(world), weapon != nullptr ? *weapon->itemId.ToString() : TEXT("none"), weapon != nullptr ? *StaticEnum<E_WeaponType>()->GetNameStringByValue(static_cast<int64>(weapon->weaponType)) : TEXT("none"),
                weapon != nullptr ? weapon->damage : 0.0f, weapon != nullptr ? weapon->attackSpeed : 0.0f, weapon != nullptr ? weapon->armorPenetrationPercent : 0.0f,
                weapon != nullptr ? *weapon->ammoItemId.ToString() : TEXT("none"), canAttack, *failReason.ToString(), combat->isCharging(), combat->getChargeFraction());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdZones(TEXT("Awaken.Combat.Zones"), TEXT("Awaken.Combat.Zones. Logs the four zone multipliers and the tuning numbers in use (the assets, or the built-in defaults)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            const UDA_HitZoneMultipliers* zones = UCombatLibrary::getHitZones();
            const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
            UE_LOG(LogAwakenCombat, Log, TEXT("Awaken.Combat.Zones: Head %.2f Torso %.2f Arm %.2f Leg %.2f | minimumAttackDamage %.2f blockMitigation %.2f blockArc %.0f reach %.0f"),
                zones->getMultiplier(E_HitZone::Head), zones->getMultiplier(E_HitZone::Torso), zones->getMultiplier(E_HitZone::Arm), zones->getMultiplier(E_HitZone::Leg),
                tuning->minimumAttackDamage, tuning->blockMitigationFraction, tuning->blockArcHalfAngleDegrees, tuning->meleeReach);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdResetLife(TEXT("Awaken.Combat.ResetLife"), TEXT("Awaken.Combat.ResetLife [playerIndex]. Host. Clears the confirmed death of that player so the next one can be confirmed (Doc B02 will do this on a respawn)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.ResetLife"))){
                return;
            }
            UCombatComponent* combat = UCombatLibrary::findCombat(playerPawnOf(world, args.Num() > 0 ? FCString::Atoi(*args[0]) : 0));
            if(combat == nullptr){
                UE_LOG(LogAwakenCombat, Warning, TEXT("Awaken.Combat.ResetLife: no pawn with a Combat component."));
                return;
            }
            combat->resetLifeState();
            UE_LOG(LogAwakenCombat, Log, TEXT("[%s] Awaken.Combat.ResetLife: done"), roleOf(world));
        }));
    FAutoConsoleCommandWithWorldAndArgs cmdSelfTest(TEXT("Awaken.Combat.SelfTest"), TEXT("Awaken.Combat.SelfTest. Host. Spawns six test dummies near player 0 and runs the damage order against them: zones, dodge, block, armor and the minimum, every refusal of step 1, the order of the events on a death, a depletion outside the order, a friendly NPC and a bomb. Logs PASS or FAIL for each check and a summary, then removes the dummies."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(!isHost(world, TEXT("Awaken.Combat.SelfTest"))){
                return;
            }
            runSelfTest(world);
        }));
}
}

// SIM-COMBAT-002: the same checks as Awaken.Combat.SelfTest, for the automation spec (Tests/CombatSelfTestSpec.cpp).
FS_CombatSelfTestResult CombatSelfTest::run(UWorld* world){
    FS_CombatSelfTestResult result;
    if(world == nullptr || UCombatLibrary::getTuning() == nullptr || UCombatLibrary::getHitZones() == nullptr){
        result.failures.Add(TEXT("setup: no world, or no combat tuning or hit zone asset"));
        result.failed = 1;
        return result;
    }
    const CombatCheatCommands::FS_CombatSelfTest checks = CombatCheatCommands::runSelfTest(world);
    result.passed = checks.passed;
    result.failed = checks.failed;
    result.failures = checks.failures;
    result.skipped = checks.skipped;
    return result;
}

#endif
```

### 6.4 Compile point 6

Build. Then in the editor open **Window, Developer Tools, Session Frontend, Automation** (or the console) and run:

```
Automation RunTests Awaken.Combat
```

Expect **six tests, all passing**: `Math`, `HitZones`, `DamageEventShape`, `DamageTypeTable`, `ThrowImpact` and `SelfTest.DamageOrder`. `DamageTypeTable` **fails** (it no longer skips) if `DT_DamageTypes` is not assigned (Step 2.4), and `SelfTest.DamageOrder` fails the checks that need the table for the same reason. `SelfTest.DamageOrder` runs in a fixture world with no player pawn, so check D1 is reported as skipped there (the console command in PIE still covers it). Also run `Automation RunTests Awaken` once, to see that nothing else broke (the Cosmetic data check should now pass after Step 1.5). The damage order itself is checked by `Awaken.Combat.SelfTest` in a running world (Section 7.2, S0).

### 6.5 Editor: a dummy with a body (for hit zones)

The C++ dummy is a bare capsule: a hit on it has no bone, so it counts as Torso. To test the head and arm multipliers on a real hit, make a Blueprint child (the capsule is still hit first, so the bone is the one closest to the capsule surface; see OI-23):

1. Right-click, **Blueprint Class**, parent `CombatTestDummy`, name it `BP_CombatDummy` in `/Game/03Blueprints/CombatFramework/`.
2. Select the **Mesh** component, give it your character skeletal mesh **with its physics asset**. Set the mesh's collision to **Query Only** with Object Type **Pawn**.
3. Spawn it with the full class path: `Awaken.Combat.SpawnDummy 100 0 enemy /Game/03Blueprints/CombatFramework/BP_CombatDummy.BP_CombatDummy_C` (use the folder where you saved it).

---

## Step 7: Verify it in the editor

The automated tests of Step 6 cover the arithmetic. The **order** of the damage steps, the sweep, the projectiles, the events and the network cases need a running world, so they are checked by hand with the dev commands. Record every result (Section 7.4).

### 7.1 Dev commands

Run them in the editor console. The host is the editor window that is Play As Listen Server, or the only window in single player. Turn on the quiet log lines with `Log LogAwakenCombat Verbose`. **Do this before every check below that reads a `damage`, `hit dodged`, `refused at step 1` or `Combat.DamageApplied sent` line: since v1.3 those four are Verbose in the code.** `health depleted`, `death confirmed` and `weapon broke` are normal Log lines.

| Command | What it does |
|---|---|
| `Awaken.Combat.Zones` | Logs the four zone multipliers and the main tuning numbers in use (the assets, or the built-in defaults). |
| `Awaken.Combat.Weapon [playerIndex]` | Logs the weapon Combat resolves, whether an attack is allowed now (and why not), and the draw state. |
| `Awaken.Combat.Hit <DamageType> <amount> [bone] [playerIndex]` | Host. Damage with **no instigator** on a player, through the full order. |
| `Awaken.Combat.SpawnDummy [maxHP] [armor] [friendly\|enemy] [classPath]` | Host. Spawns a test NPC 400 cm in front of player 0, facing them. |
| `Awaken.Combat.HitNearest <amount> [bone] [DamageType]` | Host. Player 0 hits the nearest NPC as an attack with the held weapon's penetration. Use `None` for "no bone". |
| `Awaken.Combat.SelfTest` | Host. **Start here.** Swaps in the actor-tag faction stub for the run (B12's real faction does not know `ACombatTestDummy`) and puts B12's back afterwards. Spawns six dummies near player 0, runs the damage order against them (zones, dodge, block, armor and the minimum, every step-1 refusal, the order of the events on a death, a depletion outside the order, a friendly NPC, a bomb), logs `SelfTest PASS` or `SelfTest FAIL` with the numbers for each check and a summary, then removes the dummies. |
| `Awaken.Combat.ClearDummies` | Host. Destroys every test dummy. **Run it before each new `SpawnDummy`**, because `HitNearest` picks the nearest NPC and all dummies spawn in the same place. |
| `Awaken.Combat.SetState <block\|dodge\|clear>` | Host. Puts every test dummy into Block or the dodge window. |
| `Awaken.Combat.Explode <radius> <damage>` | Host. A bomb 300 cm in front of player 0. |
| `Awaken.Combat.ResetLife [playerIndex]` | Host. Clears a confirmed death so the next one can be confirmed (B02 will do this on a respawn). |

Every state-changing command run on a client logs `[Client] ... ignored: run it on the host.`

### 7.2 Single player (standalone or one-window PIE)

Assume no clothes or armor on the player for the numbers below. Run `Log LogAwakenCombat Verbose` first (the damage line is Verbose since v1.3). Every hit then logs a line like `[Offline][id] damage DamageType.Melee: 20.00 (asked 10.00) from ... bone head, health 100.00 -> 80.00, blocked=0`.

| # | Do | Expect |
|---|---|---|
| S0 | In PIE, with the player spawned: `Awaken.Combat.SelfTest` | 25 lines `SelfTest PASS` (A1 to A15, B1, B2, C1 to C4, E1, D1, D2, F1) and the summary `SelfTest finished: 25 passed, 0 failed`. D1 is skipped, not failed, if there is no player pawn (24 passed). A FAIL line shows `got` and `expected`, or the event order that was seen. The same checks also run as the automation test `Awaken.Combat.SelfTest.DamageOrder` (D1 is skipped there). It covers the order of Section 7.2 rows S5 to S11, S13, S14 and S15 for an NPC target; S4, S12 and S16 to S27 still need to be done by hand. |
| S1 | Start PIE. | Log: `Combat framework started`. No Warning `Attack input not bound`. No Error `DT_DamageTypes has no row`. |
| S2 | `Awaken.Combat.Zones` | `Head 2.00 Torso 1.00 Arm 0.75 Leg 1.00`, `minimumAttackDamage 1.00`, `blockMitigation 0.75`, `blockArc 60`, `reach 200` (or your edited numbers). |
| S3 | `Awaken.Combat.Weapon` | `type=Melee` for Unarmed, `canAttack=1`, `charging=0`. |
| S4 | `Awaken.Combat.Hit DamageType.Fall 10` | `applied=10.00`, health down by 10. |
| S5 | `Awaken.Combat.Hit DamageType.Melee 10 head`, then `... 10 upperarm_l`, then `... 10 spine_03` | applied **20**, **7.5**, **10**. A bone with no entry counts as Torso. |
| S6 | `Awaken.Combat.Hit DamageType.Nope 10` | `REFUSED (Combat.FailReason.InvalidRequest)`. |
| S7 | `Awaken.Combat.ClearDummies`, `Awaken.Combat.SpawnDummy 100 0`, then `Awaken.Combat.SetState dodge`, then `Awaken.Combat.HitNearest 10` | Log `hit dodged`, result `dodged=1 applied=0.00`. Then `Awaken.Combat.HitNearest 10 None DamageType.Fall`: **applied 10** (body and environment damage ignores a dodge). |
| S8 | `Awaken.Combat.SetState block`, then `Awaken.Combat.HitNearest 20` | `blocked=1 applied=5.00` (a quarter gets through). Now set `blockMitigationFraction` to 1 in `DA_CombatTuning`, restart PIE and repeat: `blocked=1 applied=0.00`, and the **minimum damage does not lift a full block**. Walk behind the dummy and hit again: not blocked, full damage (the attack comes from outside the front arc). |
| S9 | `Awaken.Combat.ClearDummies`, `Awaken.Combat.SpawnDummy 100 50`, then `Awaken.Combat.HitNearest 10` | **applied 1.00**: armor 50 against 10 damage would give 0, and the minimum attack damage lifts it to 1. `Awaken.Combat.HitNearest 100` then gives 100 minus 50 times (1 minus the held weapon's penetration): exactly **50** when the penetration is 0. |
| S10 | `Awaken.Combat.ClearDummies`, `Awaken.Combat.SpawnDummy 30 0`, then `Awaken.Combat.HitNearest 40` | In this order: the `damage` line, then `health depleted by ... (DamageType.Melee)`, then `death confirmed (DamageType.Melee)`. With Verbose on, `Combat.DamageApplied sent` appears **before** `health depleted`. A further `HitNearest` on the corpse: `REFUSED`, Verbose reason `AlreadyDead`. |
| S11 | `Awaken.Combat.ClearDummies`, `Awaken.Combat.SpawnDummy 100 0 friendly`, then `Awaken.Combat.HitNearest 10` | `REFUSED (Combat.FailReason.TargetProtected)`, Verbose reason `FriendlyNpc`. `Awaken.Combat.Hit` on the player still works. |
| S12 | Kill the player with `Awaken.Player.Kill` (Doc B22, if your build has it), or `Awaken.Combat.Hit DamageType.Fall 9999`. | `health depleted by ...` is logged. For a **player** there is **no** `death confirmed` line: Doc B02 owns that. Then `Awaken.Combat.ResetLife`. |
| S13 | `Awaken.Player.God`, then `Awaken.Combat.Hit DamageType.Fall 10` | `REFUSED (TargetProtected)`, Verbose reason `DevGod`. |
| S14 | Put a health write to zero that does not go through Combat (for example a periodic poison, or `Awaken.Player.Kill`). | `health depleted by None (None)` still appears, with **no** `damage` line before it: a periodic effect cannot bypass the depletion events. |
| S15 | `Awaken.Combat.ClearDummies`, then `Awaken.Combat.SpawnDummy 100 0` twice, then `Awaken.Combat.Explode 500 40` | Each target in the radius, **the thrower included**, gets one `damage DamageType.Explosion: 40.00` line. The command logs the count. No zone multiplier. |
| S16 | Unarmed, dummy 200 cm in front: press Left Mouse. | One `damage DamageType.Melee` line on the dummy. Pressing again at once does nothing until about 0.8 s have passed. Facing away: no line. |
| S17 | Stand 300 cm from the dummy: swing. | No hit (reach 200). |
| S18 | Use a non-starter melee weapon with `durabilityLossPerUse` above 0. Swing at the dummy until it breaks. | Its durability falls on every hit. At zero: `weapon broke: <id>`, then `weapon broke (local message to the owning player)`, the item leaves the inventory, and the hand falls back to Unarmed. A **dodged or blocked** hit still wears the weapon. A hit refused at step 1 (friendly NPC) does not. |
| S19 | Pick up a carried object (Carry active), then `Awaken.Combat.Weapon` | `canAttack=0 (Combat.FailReason.CarryActive)`. Left Mouse does nothing. While in a dialogue, mid-dodge, holding Block, climbing or riding a rope the reason is `Combat.FailReason.NotAllowed`. |
| S20 | Equip the bow with arrows. Hold the WeaponCharge input about one second and run `Awaken.Combat.Weapon` while holding. | `charging=1 charge` near 1.00. Release: an arrow flies and hits the dummy for about **30** (full damage). A quick tap gives about **7.5** (25 percent). One arrow leaves the inventory. About 85 percent of the time a loose arrow lies where it landed. |
| S21 | Bow with **no** arrows. | No draw starts. A melee weapon: pressing the WeaponCharge input starts **no** draw (5.1). |
| S22 | Crossbow, unloaded: try to draw. | Refused. Reload it (Doc R04), then draw and release: one arrow, the crossbow is unloaded again. |
| S23 | Loaded firearm: Left Mouse. | The bullet lands at once, a camera kick on you, the shot reported as noise, one round spent. If B12 is **not** registered, the stub logs `hearing stimulus (stub, Doc B12 not registered)`; with B12 registered that line does not appear and B12's hearing system receives it. Empty firearm: nothing happens. |
| S24 | `BP_CombatDummy` with a mesh (6.5): swing at its head, then its legs, then its forearm or hand. | The `damage` line shows `bone head` (about double), a leg bone (normal), and an arm, hand, finger or twist bone with the **arm** multiplier (0.75). A twist or finger bone must not count as Torso. |
| S25 | Bagless (no bag), a weapon in a hold slot 1 to 3. Press Left Mouse at the dummy. | The hit does **Unarmed** damage, not the weapon's, and the weapon's durability does not move (R01 3.8). `Awaken.Combat.Weapon` shows Unarmed numbers. Equip a bag, wield the weapon, repeat: the weapon's numbers. |
| S26 | Bow with arrows, dummy 400 cm away. Draw and release. | The arrow **visibly flies** along an arc and hits the dummy. If it stays at your feet or hangs in the air, check the log for `has to be 'Movable'`. |
| S27 | Hold a bow draw, then run `Awaken.Combat.ResetLife` and `Awaken.Combat.Weapon`. | `charging=0 charge=0.00`: a respawned character does not come back mid-draw. |
| S28 | Swing a melee weapon at a building piece (Doc B01). | The piece loses durability through `IBPI_Buildable::applyDamage`. Combat only routes the hit; the numbers are B01's. |
| S29 | Swing a weapon at a standing tree or other harvestable (Doc B08). | The hit reaches `IBPI_HarvestHittable::receiveHarvestHit` with the hit direction; B08 decides whether this weapon can fell it. |
| S30 | `Awaken.Combat.Hit DamageType.Melee 10` with `DT_DamageTypes` **not** assigned (clear the setting for this check). | Error `DT_DamageTypes has no row for the attack tag ... It is treated as an attack.` and, in a non-shipping build, an ensure. The hit is still an attack (it is not downgraded to environment damage). |
| S31 | Run `Automation RunTests Awaken.Combat.ThrowImpact`. | Passes: a thrown stone lands and hurts the target, a thrown knife loses one use, its last use breaks it, a missing target lands without a hit, and a bomb hurts the target through its blast and does not land. |
| S32 | Give an item `explosionRadius` 300 and `explosionDamage` 40 (Step 4.3a), throw it at a dummy on the host. | The log shows `Thrown ... landed ... (the impact sink kept it from landing)`, the dummy loses 40 HP through the normal order (`DamageType.Explosion`), and **no** loose item appears where it landed. |
| S33 | Throw the same bomb at open ground, or let it time out in the air. | On a hit on the ground (a valid actor) it explodes. On a timeout in the air (no hit actor) it does **not** explode and lands as a loose item: known limit, OI-14. |
| S34 | Start the game with logging on and open the first loading cover. | `Preload phase 1: N data asset(s) and setting reference(s)` appears, and the first sword swing, first shot and first arrow cause no hitch from a synchronous load (OPT-CMB-001, Section 4.3b). |

### 7.3 Two players (Play As Listen Server, 2 players)

Player 0 is the host, player 1 the remote client.

| # | Do | Expect |
|---|---|---|
| M1 | On the host: `Awaken.Combat.SpawnDummy 100 0`. On the **client**, swing at it. | The `[Host]` log shows the `damage` lines. The client log shows **none** of them. |
| M2 | The client swings as fast as it can click. | Never faster than the swing time. At most an occasional `[Host] attack refused: Combat.FailReason.NotReady` for a press that came too early. |
| M3 | The client holds a bow draw. On the host: `Awaken.Combat.Weapon 1`. | `charging=1` and a growing charge: the draw is **replicated**. The client's own `Awaken.Combat.Weapon` shows the same. |
| M4 | The client releases. | The arrow is visible on **both** screens. A bullet from the client's firearm is not drawn as an actor. |
| M5 | The client fires a firearm. | The camera kick happens on the **client only**. The host hears the cosmetic shot. |
| M6 | The client breaks a weapon. | Host log: `[Host][...] weapon broke`. Client log: `weapon broke (local message to the owning player)`. |
| M7 | The client swings at the **host's** player. | The host takes damage (armor and clothes wear if worn). **No** blood message (blood is for a player and an enemy, not two players). |
| M8 | Put the client in a dialogue, then on the host `Awaken.Combat.Hit DamageType.Melee 10 None 1`. | `REFUSED (TargetProtected)`: nothing damages a player in a dialogue. |
| M9 | On the host: `Awaken.Combat.Hit DamageType.Fall 9999 None 1`. | `[Host] ... health depleted`, and **no** `death confirmed` for a player (B02). |
| M10 | On the client console: `Awaken.Combat.Hit DamageType.Fall 5`. | `[Client] Awaken.Combat.Hit ignored: run it on the host.` |
| M11 | The client swings a melee weapon in view of the host, and then the host swings in view of the client (use a second window). | **Each player sees the other swing** (an attack montage plays on the other player's character), and the swinger sees its own swing once, not twice (Step 5.2a). If nothing plays, check that `Cosmetic.Event.Combat.Swing` has a row (Step 1.5) and that the weapon type has an attack montage in its `DA_WeaponAnimSet`. |

**Known limit:** a press and release of the bow within a few milliseconds can reach the host before the draw has started there, and the release is then refused as `NotReady`. A draw that short would do the minimum damage anyway.

### 7.4 What to record, and how it maps to Doc B22

For each row above write: **ID, check, where it ran (Offline, Host or Client), expected, result, date**. Your Framework Validation tab is the place.

| B22 row for R03 | Covered by |
|---|---|
| Damage pipeline order (Tier 1) | The **arithmetic** is automated (`Awaken.Combat.Math`). The **order** is checked in a running world by `Awaken.Combat.SelfTest` (S0), plus S4 and S12 by hand for a player target. It also runs as the automation test `Awaken.Combat.SelfTest.DamageOrder` (OI-21). |
| Hit zones (Tier 1) | `Awaken.Combat.HitZones` and S5, S24. |
| Firearm shot, firearm reload and rounds | S22, S23, M5. |
| Dialogue accepts no attack (Tier 2) | M8 and S13. |
| Every damage type fits one `FS_DamageEvent` (spec A100) | `Awaken.Combat.DamageEventShape`. |
| `Awaken.Player.Kill` with a chosen cause (B22 command) | Owned by B22. S12 and S14 show Combat reacts to it. |

---

## Step 8: Open items, API risks and Tag Registry additions

### 8.1 Open items

"Owner" is who must act. **Blocking** means something you wrote or will write waits on it.

| ID | Item | Owner | Blocking |
|---|---|---|---|
| OI-1 | The weapon block has both `attack` and `damage`. Combat uses `damage` (spec 3.7). Spec R01 says Unarmed has a "low baseline Attack". What is `attack` for? If Unarmed has only `attack` set, empty-handed hits do nothing. | You / R01 | Unarmed damage |
| OI-2 | A bow needs `ammoItemId` (the arrow), but the field's comment names only the crossbow and firearm. | R01 | No (set the field) |
| OI-3 | `blockMitigationFraction` (0.75), `blockArcHalfAngleDegrees` (60) and `minimumAttackDamage` (1) are placeholders. The spec says Block "reduces or negates" and gives no numbers. | You | Tuning |
| OI-4 | `hitBone` was added to `FS_DamageEvent`. Spec A100 says the struct is enough as written. Keep it, or derive the zone from `hitLocation` inside the order. | You | No |
| OI-5 | Melee **reach, arc and swing time** are global tuning numbers. The weapon block has no reach field. A per-weapon reach needs a field on `UDA_ItemDefinition`. | R01 | Per-weapon feel |
| OI-6 | `claimedTargetIds` is stored and not used; the host decides alone. **v1.3:** an NPC's stable id is now `ABaseAICharacter::npcId` (Doc R16 3.3), so the field can be filled; still not used. | R16 | No |
| OI-7 | `bulletDrop` is read as a downward acceleration in cm/s squared. Bullets have no spread. Confirm both. | You | No |
| OI-8 | `BloodSplashFactor` belongs on the weapon or enemy definition (spec 3.12). Neither has the field, so one default in `DA_CombatTuning` is used for all. | R01 / B12 | Blood tuning |
| OI-9 | Hit zones per species: **v1.3:** `DA_NPCProfile` now has `hitZoneMap` and Combat reads it first (`UAINPCLibrary::findHitZoneFor`). The player mesh still has no table, so players and profiles with no map use `fallbackBoneZones` in `DA_HitZoneMultipliers` (UE mannequin names), with unlisted bones taking the zone of their nearest mapped parent. Fill `hitZoneMap` in each non-humanoid profile. | B12 | Non-humanoid NPCs |
| OI-10 | Add to the Tag Registry: `Cosmetic.Event.Combat.Blood`, `.Death`, `.WeaponBroke`, `.Shot`, `.ArrowLaunched`, `.ArrowBroken`, and the fail reasons `NotServer`, `NotAllowed`, `TargetProtected`, `InvalidRequest` (Section 8.3). | You | Registry |
| OI-11 | **Done in code (v1.3):** B12 registers the real `UBPI_CombatFaction` and `UBPI_CombatNoise` (`AIServices.cpp`) and provides `UWeaponSelectionComponent`, which Combat reads for an NPC's weapon. What is left is B12's content: which weapon each profile selects. | B12 | Enemy attacks |
| OI-12 | **Done in code and verified (v1.4):** B02 listens for `Combat.HPDepleted` (`UCheckpointSubsystem::registerCombatListeners`, server only) and calls `UCombatLibrary::confirmDeath` and `resetLifeState` (`DownedComponent`, `CheckpointSubsystemDeath`). Tests M9 and S12 still show it at run time. | B02 | Player death |
| OI-13 | **Done in code (v1.3):** `routeHitToObject` sends a hit to a harvestable (B08) and then a building piece (B01 `IBPI_Buildable::applyDamage`). Check S28 and S29. | B01 | Building damage |
| OI-14 | **Impact bomb done in code (v1.4); the fuse is not.** A bomb (`explosionRadius` above 0) explodes where it lands through `UCombatLibrary::applyExplosion` (flat damage, no falloff: PROPOSED). Still open, all in B07 or later: (1) **the fuse** (a timed bomb) belongs to `AThrownItemActor`, which lands on first contact; (2) `land()` calls the sink only when it has a hit actor, so a bomb that times out in the air (`forceLand`) does not explode; (3) `applyExplosion` damages **characters only** (no building pieces or harvestables) and **also hurts the thrower** if they stand inside the radius: decide whether that is wanted. | B07 | Bombs |
| OI-15 | **B13 is built** and provides `UDifficultySubsystem::getEnemyDamageMultiplier(worldContext)`. **Retest the Peaceful floor** (hit to zero stays at 1, no `HPDepleted`). | You | Peaceful |
| OI-16 | R07: **done in code (v1.3):** `AwakenAnimInstance` binds `onAttackStarted` for the owner's swing and plays the shot and break montages for other players from the cosmetic channel; the movement component calls the victim's `applyDamage` with `DamageType.Fall` on a landing. **v1.4:** the swing now reaches other players too (`Cosmetic.Event.Combat.Swing`, Steps 1.3, 4.8 and 5.2a; check M11). Not checked by me: the weapon-break montage for the owner. | R07 | Presentation |
| OI-17 | B03 survival drains and Fall/Debris sources must call `UCombatLibrary::applyDamage`. A **direct** `modifyHP` skips steps 1 and 5 and sends no `Combat.DamageApplied` (the depletion events still fire). | B03 | Survival |
| OI-18 | An arrow lost in deep water should be gone (spec 3.4, A111). Needs the water query from B21 Part C; not implemented. | B21 | No |
| OI-19 | The host decides at host time. There is no lag compensation. Fine for co-op; revisit if hit feel on a high ping is poor. | You | No |
| OI-20 | The Doc R04 guide must record the `GA_WeaponCharge::CanActivateAbility` edit (Step 5.1). | R04 | Docs |
| OI-21 | **Done (v1.3):** the damage-order checks also run headless as the automation test `Awaken.Combat.SelfTest.DamageOrder` (Section 6.1b), in R01's fixture world. Check D1 needs a player pawn, so it is skipped there; the console command in PIE still covers it. The checks that need a swing, a projectile or a second player stay manual (S16 onward, M1 to M10). | You | Tests |
| OI-22 | **Done in code (v1.3):** a harvest hit is routed (`IBPI_HarvestHittable`, B08 HD17). Which tools may fell what is B08's. | B08 | Harvest |
| OI-23 | A character's capsule is hit before its mesh bodies, so a physics-asset bone name never reaches Combat; the zone comes from `FindClosestBone` at the point where the sweep touched the capsule (then the parent walk). Good enough for a standing humanoid; a crouched, prone or ragdolled target will be less exact. **v1.2:** a melee swing now keeps the mesh-body hit (the one with a bone name) over the capsule hit on the same actor, so melee is more exact. A projectile still takes the first hit, the capsule. A full fix for projectiles needs a dedicated hit channel for the mesh, or a follow-up query on the same actor. | You | Projectile hit-zone accuracy |
| OI-24 | The `raisesHitEvent` values in `DT_DamageTypes.csv` are PROPOSED (D15): true for attacks, falls and debris, false for the ticking drains. Confirm, or flip a row. | You | Camera feel |
| OI-25 | Reviewed and **left as designed**: the hit-report trust model (D9: the host trusts the aim direction of the owning client, bounded by the validated origin and the weapon reach), the weak shooter pointer in `FS_ProjectileSetup` (if the shooter leaves, the hit has no instigator and the arrow is not retrievable; acceptable), and the per-call `LoadSynchronous` reads in `UCombatLibrary` (cheap once the services hold the assets, change 8). | You | No |
| OI-26 | **Write the two amendments into Doc R03:** 3.13 (an unlisted bone takes the zone of its nearest mapped parent, D14) and 7 (`Cosmetic.Event.Combat.Hit` follows the `raisesHitEvent` column of the damage-type table, D15). | You | Spec |
| OI-27 | **Cosmetic data rows (v1.4):** `DT_CosmeticEvents` needs **seven** combat rows (Step 1.5): the four of the first version, `ArrowLaunched` and `ArrowBroken` (Dec 18), and `Swing` (v1.4). A project with fewer rows fails the Cosmetic data check. | You | Data check |
| OI-28 | **DT_DamageTypes is now enforced:** `Awaken.Combat.DamageTypeTable` fails (it used to skip) and the self-test checks fail when the table is not assigned. Assign it in Project Settings before running the tests (Step 2.4). | You | Tests |
| OI-29 | `UCombatStubs` (faction, noise) now answer only when B12 did not register. If a test world has no B12, the actor-tag stub is used (`Awaken.FriendlyNpc` actor tag). | You | Tests |

### 8.2 Unreal API points to verify while compiling in 5.8

These are the calls written from knowledge of the engine rather than from your headers. If one fails, the fix is one line.

| Where | Call | If it fails |
|---|---|---|
| `CombatLibrary.cpp` `findHitBone` | `USkinnedMeshComponent::FindClosestBone(FVector)` | Use `GetClosestPointOnPhysicsAsset`, or skip the fallback and return `NAME_None` (the hit counts as Torso). |
| `DA_HitZoneMultipliers.cpp` `getZoneForBone` | `USkinnedMeshComponent::GetParentBone(FName)` called on a `USkeletalMeshComponent` | If the name or constness differs, use `GetBoneName(GetBoneIndex(name))` with `GetReferenceSkeleton().GetParentIndex`, or return Torso for an unlisted bone as v1 did. |
| `AwakenProjectile.cpp` constructor | `USceneComponent::SetMobility(EComponentMobility::Movable)` | If a Blueprint child resets the root to Static, set it back; the log warns `has to be 'Movable'` when an arrow cannot move. |
| `CombatLibrary.cpp` `getPlayerState` | `APlayerState::IsABot()` | If it is deprecated or private in 5.8, read the `bIsABot` property or drop the bot check (D16). |
| `CombatCheatCommands.cpp` `runSelfTest` | `UGameplayMessageSubsystem::RegisterListener<T>(tag, lambda)` and `FGameplayMessageListenerHandle::Unregister()` | Copied from the pattern in your Equipment tests (`EquipmentSectionSpec.cpp`). If it differs, copy that call. |
| `AwakenProjectile.cpp` constructor | `bReplicates = false` | None: no projectile replicates (D9). `SetReplicates(bool)` is no longer called. |
| `AwakenProjectile.cpp` | `UWorld::SpawnActorDeferred<T>(UClass*, ...)` with a `TSubclassOf` | Pass `projectileClass.Get()`. |
| `CombatComponent.cpp` `getServerTime` | `AGameStateBase::GetServerWorldTimeSeconds()` returns `double` | Change the local type. |
| `CombatComponent.cpp` `bindInput` | `UEnhancedInputComponent::BindAction(const UInputAction*, ETriggerEvent, UObject*, MethodPtr)` | The Interaction component binds the same way; copy its call. |
| `DA_*.cpp`, `CombatFrameworkTests.cpp` | `FDataValidationContext`, `Misc/DataValidation.h` | The Ability data asset (`DA_ActionDefinition.cpp`) uses the same type; copy its include. |
| `CombatTestDummy.cpp` | `UAS_CoreVitals::initializeNpc(nullptr, ...)` | Check that your copy accepts a null vitals definition (the Stats guide's own code passes a profile). |
| Any file | A missing `#include` for an engine type | Add the include named by the compiler to that `.cpp`. |

### 8.3 Tag Registry additions (for Doc02 20.2 and the registry)

| Tag | Status | Used by |
|---|---|---|
| `Cosmetic.Event.Combat.Blood` | Named in spec R03 7 and B21 A.4, **declared in code (Step 1.3), not yet in the registry** | Combat, after a blood splash |
| `Cosmetic.Event.Combat.Death` | same | Combat, on `confirmDeath` |
| `Cosmetic.Event.Combat.WeaponBroke` | same | Combat, on a break |
| `Cosmetic.Event.Combat.Shot` | **PROPOSED** | Combat, a firearm shot |
| `Cosmetic.Event.Combat.Swing` | **PROPOSED** (v1.4) | Combat, a melee swing, so other players see it |
| `Cosmetic.Event.Combat.ArrowLaunched` | **PROPOSED** (D9, FIX-18) | The host's arrow, so every machine draws its own copy |
| `Cosmetic.Event.Combat.ArrowBroken` | **PROPOSED** (D9, FIX-18) | A broken arrow shown locally for a short time |
| `Noise.Firearm` | **Already in the registry** as NEW, PROPOSED (spec 3.4a); nothing to add | The noise seam |
| `Combat.FailReason.NotServer` | **PROPOSED** | A command called on a client |
| `Combat.FailReason.NotAllowed` | **PROPOSED** | Attack gate (Incapacitated, dialogue, dodge, Block, dead) |
| `Combat.FailReason.TargetProtected` | **PROPOSED** | Refused at step 1 |
| `Combat.FailReason.InvalidRequest` | **PROPOSED** | A malformed request |

Already in the registry and used as is: `Combat.DamageApplied`, `Combat.HPDepleted`, `Combat.Death`, `Combat.BloodSplashed`, `Combat.WeaponBroke`, `Combat.FailReason.CarryActive`, `.OutOfRange`, `.NoLineOfSight`, `.NotReady`, `.NotLoaded`, and the eleven `DamageType.*` tags. `OutOfRange` and `NoLineOfSight` are declared but not used in version one: the host's own sweep replaces a range check on the client's claim.

### 8.4 Files

* `Combat_R03_StepByStepImplementationGuide_TheAwaken.md`: this guide (v1.4).
* `TheAwaken_v1.4_changes.patch`: the seven source files this version changes (diff against the project of v1.3). `Combat_R03_Guide_v1.4_ChangeReport.md`: every change with old and new text.
* `TheAwaken.zip`: the code (your project; the seven files v1.4 changes are in `TheAwaken_v1.4_changed_files.zip`). **The code is the source of truth**: every code block above is identical to the file of the same path in it. The v1.2 delivery files (`Combat_Framework_Code_v1.2.zip`, `Combat_Framework_UE5_8_Implementation_Guide_v1.2.md`) are superseded; do not copy from them.
* `DT_DamageTypes.csv`: the eleven rows of Step 2.3 with the `raisesHitEvent` column (in the outputs from v1.4).
