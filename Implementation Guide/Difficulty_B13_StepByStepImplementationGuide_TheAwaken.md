# Difficulty Framework: Step-by-Step Implementation Guide

Nov 5, 2026 · @Silver

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| Config only | The asset manager scans `DifficultyProfile` assets in `/Game/Awaken/Difficulty` (`DefaultGame.ini`). The four profiles are made in the editor (Doc B13 3.6 values, `LateGameSpawnDayShift` 0). | SIM-DIFF-001 |
| `Tests/DifficultyTests.cpp` (new) | First automated tests: `Awaken.Difficulty.ProfileSet` (`validateProfileSet`) and `Awaken.Difficulty.Tags`. | SIM-TEST-003 |

---

## Overview

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** The designer decided: **difficulty is chosen only when the server is created** (the main menu's New Game Setup, and the Continue screen before the world opens). It is **not** changed in game, and **nothing in game shows it** (no label, not even for a guest). What this means for this guide:
> - The tablet's old Difficulty page (`W_Difficulty`) is deleted. No in-game widget calls `requestChangeDifficulty`.
> - **`requestChangeDifficulty` stays.** Doc B06 still uses it for a difficulty picked on the Continue screen (Step 9), and the dev command uses it. Only its callers in the game UI are gone. Do not remove the function, the lock, or `Difficulty.Changed`; the consumers still listen to the message.
> - Step 8 item 1 (guest label), the UI row of Step 11, case 10 (guest label) and case 13 (Start Again) are changed below. The Dev Tools command text is changed too.
> - Peaceful options and the Peaceful lock are unchanged.

The Difficulty framework (Doc B13 of *The Awaken*, Unreal Engine 5.8) is built from four data assets and one subsystem that every other framework queries. This guide takes you from empty folder to a tested system in 12 steps. It is written from Doc B13 and from the specs that consume it (B06, B12, R14, R03, R08, B03, R06, R13, B17, B20, B22), under the rules of Doc00 and Doc02.

**PROPOSED** marks a point where the specs are silent and this guide chose a default (Doc00 §2.6 and §6). Each one should be logged in the Unresolved Items Index. Anything not marked comes from Doc B13 or the specs that consume it.

**What you build**

- `E_Difficulty`, `E_NPCRespawnRule` and `FS_PeacefulOptions`
- `UDifficultyProfile`, one Primary Data Asset per difficulty (four assets)
- `UDifficultySubsystem`, a GameInstanceSubsystem holding the current choice and answering queries
- A replicated Difficulty carrier on the GameState, so clients see the host's value
- The `Difficulty.*` gameplay tags and the `Difficulty.Changed` message

**Files to create** (Doc02 §20.3; the same tree under `Private/` holds the `.cpp` files)

```
Public/DifficultyFramework/
    00Enums/E_DifficultyFramework.h        (E_Difficulty, E_NPCRespawnRule)
    01Structs/S_DifficultyFramework.h      (FS_PeacefulOptions, FS_DifficultySaveRecord, FS_DifficultyChanged)
    02Tags/T_DifficultyFramework.h         (+ T_DifficultyFramework.cpp)
    03Interfaces/                          (none)
    04Delegates/                           (none)
    UDifficultyProfile.h
    UDifficultySubsystem.h
    UDifficultyCarrierComponent.h
Difficulty cheat extension                 (non-shipping builds only, Doc B22 3.1)
DA_Difficulty_Normal, _Hard, _Survival, _Peaceful (content)
```

**What you do not build.** Each of these has another owner; you only expose the data they read.

- Applying multipliers: B12 and R14 (enemy health, count, guards), R03 (damage), B03 (meters), R08 (health)
- Saving the choice: R13 stores it, B06 triggers it
- The difficulty menu and new-game flow: B17, B20 and B06 3.10
- Escalation by DaysPassed: R12 3.3 (separate from difficulty)

**The four difficulties** (all designer-confirmed; the numbers are starting values, tuned in playtest)

| Difficulty | Enemy health / damage / count | Guards at a clear base | Friendly NPC respawn | Death and other rules |
| --- | --- | --- | --- | --- |
| Normal | ×1.0 / ×1.0 / ×1.0 | 2 | Back after 1 sleep | Baseline |
| Hard | ×1.5 / ×1.25 / ×1.5 | 3 | Back after 3 sleeps | Late-game enemies may spawn earlier |
| Survival | ×2.0 / ×1.5 / ×2.0 | 4 | Never (Essential NPCs cannot die) | Late-game enemies may spawn earlier |
| Peaceful | No hostile enemies; harmless wildlife stays | None | All present at the start | Cannot die (health floor 1 of 100); everything unlocked; story parts off; hunger, thirst, tiredness and illness are player options |

## Prerequisites

Nothing blocks you from starting: every behavior and starting value is already designer-confirmed, and the one open number (`lateGameSpawnDayShift`) has a placeholder of 0. Check these five things first.

| Need | Why |
| --- | --- |
| Read Doc00 §2, §3, §5 and §9, and Doc02 §2, §6, §9, §11, §19.1, §19.2, §19.6, §19.8 and §20 | They set ownership, the authority model, explained refusals, the save contract, messaging, the replicated-carrier rule, host validation, data assets and code style |
| Unreal Engine 5.8 project with GameplayTags, the project's gameplay message system and the Asset Manager set up for Primary Data Assets | Tags, the `Difficulty.Changed` message and profile loading depend on them |
| A GameState that can hold replicated components (Doc B19 3.1) | The Difficulty carrier lives there |
| Doc B06 (Game Flow) and Doc R13 (Save) available, or stubbed behind interfaces | B06 calls into you; R13 stores your values. Doc00 4.2: a framework not yet built is reached only through tags or interfaces |
| The 3.6 starting values from Doc B13 | They go into the four assets and nowhere else (Doc00 2.7) |

**Code style differs from Doc B13's text.** Doc B13 sections 4 and 9 still spell fields with a `b` prefix (`bEnemiesExist`) and list one header per type (`E_Difficulty.h`). Doc02 §20 is designer-confirmed and says older samples are corrected, so this guide uses camelCase with no `b` prefix, `FS_` for structs, and one file per category.

## Implementation steps

The twelve steps run in dependency order: types and data first, then the subsystem and its network carrier, then the entry points other frameworks call, then wiring and tooling. Each step ends with a check you can run before moving on.

### Step 1. Create the enums and the struct

- `E_Difficulty`: Normal, Hard, Survival, Peaceful.
- `E_NPCRespawnRule`: AfterNSleeps, Never, AllAtStart.
- `FS_PeacefulOptions` (shown as `S_PeacefulOptions` in the editor): four booleans named `hunger`, `thirst`, `tiredness`, `illness`. True means that meter is active (PROPOSED polarity, matching Doc B13 3.4: a switched-off meter does not tick).
- Put both enums in `Public/DifficultyFramework/00Enums/E_DifficultyFramework.h` and the structs in `01Structs/S_DifficultyFramework.h`. They are public because other frameworks include them (Doc02 §20.3).
- The same struct file also holds `FS_DifficultySaveRecord` (`difficulty`, `peacefulOptions`; the snapshot of Doc02 §9 and Doc R13 3.7) and `FS_DifficultyChanged` (`oldDifficulty`, `newDifficulty`; the payload of `Difficulty.Changed`). Both names are PROPOSED.

**Done when** the module compiles and both enums and all three structs are visible in Blueprint. Doc B13 gives no defaults for the four switches; the menu sets all four explicitly at new game (step 11).

### Step 2. Declare the gameplay tags

- Tags: `Difficulty.Changed`, `Difficulty.Normal`, `Difficulty.Hard`, `Difficulty.Survival`, `Difficulty.Peaceful`, and the refusal reasons `Difficulty.FailReason.NotAuthority` and `Difficulty.FailReason.PeacefulLocked` (both PROPOSED, Doc02 §6; the UI turns them into text through a text key, Doc R10).
- Declare them in `02Tags/T_DifficultyFramework.h` and `.cpp` with `UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Changed)` and `UE_DEFINE_GAMEPLAY_TAG(T_Difficulty_Changed, "Difficulty.Changed")`. Repeat for the other tags.
- Add the missing three identifier tags to the Tag Registry: it lists only `Changed` and `Normal` today, and notes that Hard, Survival and Peaceful are defined as a group in Doc B13 §4. Add the two `Difficulty.FailReason.*` tags as well.

**Done when** all seven tags appear in the tag picker. The identifier tags are used for asset lookup and in the save header.

### Step 3. Build `UDifficultyProfile`

Make it a Primary Data Asset with a `PrimaryAssetId`, registered with the Asset Manager (Doc02 §19.8): the default asset type is the native class name (`DifficultyProfile`), so add that type under Project Settings, Asset Manager, Primary Asset Types to Scan, with the folder of the four assets. Check that all four appear in the Asset Manager list. The profile holds numbers and flags only, never runtime state. Field types below are PROPOSED: Doc B13 names the fields but not their types.

| Field | Suggested type | Meaning |
| --- | --- | --- |
| `difficultyTag` | Gameplay tag | Which difficulty this asset describes, for asset lookup (PROPOSED field) |
| `enemyHealthMultiplier` | float | Scales enemy maximum health, guards included |
| `enemyDamageMultiplier` | float | Scales damage enemies deal |
| `enemyCountMultiplier` | float | Scales enemy population and garrison counts |
| `guardCount` | int | Guards spawned when a player respawns at a clear enemy base |
| `friendlyNPCRespawnRule` | `E_NPCRespawnRule` | How dead friendly NPCs return |
| `sleepCount` | int | Sleeps before return, used with AfterNSleeps |
| `enemiesExist` | bool | False on Peaceful: no hostile spawns |
| `deathAllowed` | bool | False on Peaceful |
| `healthFloor` | float | Minimum health where death is not allowed: the player on Peaceful, and an Essential NPC on every difficulty (1 of 100) |
| `activeMeters` | Gameplay tag container | Survival meters that tick |
| `unlockEverything` | bool | Grants every Blueprint, Recipe and Ability unlock and all helper NPCs; never a `Progression.Story.*` tag |
| `directToInventory` | bool | Collected items skip hauling |
| `questsEnabled` | bool | Whether story parts are active |
| `lateGameSpawnDayShift` | int (days) | How many days earlier late-game enemies and bosses spawn |

**Done when** the class opens in the editor and a new instance shows every field.

### Step 4. Author the four assets

Create `DA_Difficulty_Normal`, `DA_Difficulty_Hard`, `DA_Difficulty_Survival` and `DA_Difficulty_Peaceful`. Enter the confirmed values; they are starting values for playtest tuning and live only here.

| Field | Normal | Hard | Survival | Peaceful |
| --- | --- | --- | --- | --- |
| `enemyHealthMultiplier` | 1.0 | 1.5 | 2.0 | 1.0 (unused) |
| `enemyDamageMultiplier` | 1.0 | 1.25 | 1.5 | 1.0 (unused) |
| `enemyCountMultiplier` | 1.0 | 1.5 | 2.0 | 1.0 (unused) |
| `guardCount` | 2 | 3 | 4 | 0 (unused) |
| `friendlyNPCRespawnRule` | AfterNSleeps | AfterNSleeps | Never | AllAtStart |
| `sleepCount` | 1 | 3 | unused | unused |
| `enemiesExist` | true | true | true | false |
| `deathAllowed` | true | true | true | false |
| `healthFloor` | 1 | 1 | 1 | 1 |
| `activeMeters` | all four | all four | all four | all four, filtered by the player's options |
| `unlockEverything` | false | false | false | true |
| `directToInventory` | false | false | false | false |
| `questsEnabled` | true | true | true | false |
| `lateGameSpawnDayShift` | 0 (placeholder) | 0 (placeholder) | 0 (placeholder) | 0 (placeholder) |

`activeMeters` holds the leaf tags `Survival.Meter.Hunger`, `.Thirst`, `.Fatigue` and `.Illness` (Doc B03 tag list). The Peaceful switches map hunger to Hunger, thirst to Thirst, tiredness to Fatigue and illness to Illness (PROPOSED: Doc B13 says tiredness, Doc B03 says Fatigue). `isMeterActive` takes the tag; Doc B03 converts its `E_SurvivalMeterType` to the tag when it calls.

Three choices are PROPOSED because Doc B13 is silent: the `difficultyTag` field, the neutral fillers in cells marked unused, and all four meters on the first three difficulties (this follows B13 3.4, where only Peaceful is optional). `healthFloor` is 1 on all four profiles because an Essential NPC uses it on every difficulty; it only takes effect where death is not allowed or the Essential flag is set. `directToInventory` is false on all four, including Peaceful (designer-confirmed).

**Done when** all four assets are saved and registered with the Asset Manager.

### Step 5. Add the data check

Doc02 §19.8 requires an automatic check at build or before release that fails on a missing or duplicate id, an empty required field, or a dangling reference. Add these rules for difficulty (PROPOSED; none is stated in Doc B13):

- Exactly one profile exists for each value of `E_Difficulty`.
- On Peaceful, `enemiesExist` and `deathAllowed` are false.
- `healthFloor` is at least 1 on every profile (Essential NPCs use it on every difficulty).
- Any profile using AfterNSleeps has `sleepCount` of at least 1.
- Multipliers are greater than zero on every difficulty that has enemies.

**Done when** deleting one asset, or duplicating one, fails the check.

### Step 6. Build `UDifficultySubsystem`

Make it a GameInstanceSubsystem. The Doc00 §3 ownership test puts it there: difficulty is world-wide and must survive the Main Menu to Game transition. Doc B19 3.5 lists it under the game instance for the same reason.

- State: `currentDifficulty` and `peacefulOptions`. Nothing else is stored.
- On initialize, load the four profiles through the Asset Manager and index them by `E_Difficulty`. Load them synchronously: they hold only numbers, and `applyChosenDifficulty` and restore step 2 run before anything else, so `getProfile()` must never return null. If you load asynchronously instead, keep a ready flag and make both apply functions wait for it.
- Add the read-only queries from Doc B13 3.3:

| Function | Returns |
| --- | --- |
| `getDifficulty()` | Current `E_Difficulty` |
| `getProfile()` | The active profile, read-only |
| `isMeterActive(meterTag)` | True if the profile lists the meter; on Peaceful the matching switch in `peacefulOptions` must also be on |
| `canPlayerDie()` | The profile's `deathAllowed` |
| `getFriendlyNPCRespawnRule()` | The profile's rule, read by Doc B12 and Doc R14. Doc R14 also needs `sleepCount` to write a respawn record, so it reads it through `getProfile()` (PROPOSED) |
| `getPeacefulOptions()` | Current `FS_PeacefulOptions` (PROPOSED; used by the save record and the UI) |

With the illness switch off, `isMeterActive` returns false for Illness. Every system that adds Illness reads that answer: the consume path of food and water (Doc R01 3.2a, Doc B03 3.4), blood (Doc B03 3.7) and weather cold and immersion (Doc B14). With it off, none of them applies an illness chance, an illness source or the HP loss from spoiled food and unclean water (designer-approved XQ-S3-13).

**Done when** a test with no world loaded sets each difficulty and gets the right row back. Rule for everyone else: no system keeps its own copy of the difficulty (Doc B13 3.3).

### Step 7. Add the replicated carrier on the GameState

Doc02 §19.1 says shared world state has one replicated carrier: the subsystem is the logic, the carrier is the state. Add a replicated component named `UDifficultyCarrierComponent` (PROPOSED; Doc B19 3.1 calls the carrier "Difficulty") to the GameState. Its replicated members are `difficulty` and `peacefulOptions`, with notifies `OnRep_difficulty` and `OnRep_peacefulOptions` (names Unreal forces, Doc02 §20.5), and it overrides `GetLifetimeReplicatedProps`.

- Replicate only `difficulty` (the enum) and `peacefulOptions`. Profiles are identical on every machine, so they never replicate.
- Doc02 §19.1 asks each framework to state its replication condition. PROPOSED: `COND_None` for both, because late joiners need them and they change rarely. Doc B13 leaves the mechanism PROPOSED.
- `OnRep_difficulty` updates the local subsystem. It raises `Difficulty.Changed` only when the client already held a value; the first replicated value is the initial one and raises nothing (PROPOSED, the same pattern as Doc R06). Messages are local (Doc02 §19.2), so the host raises it itself when it accepts a switch and each client raises its own from the carrier. The UI reads the label from the carrier when it opens (Doc B17).
- The GameState lives per level and the subsystem lives per session. PROPOSED: on the server, initialize the carrier from the subsystem at GameState begin play. This also covers `applyChosenDifficulty`, which runs before any GameState exists.

**Done when** a client joining a host on Hard reports Hard in its subsystem and raises no `Difficulty.Changed`; when the host then switches to Survival, the client raises exactly one.

### Step 8. Implement `requestChangeDifficulty`

This is the only way to change difficulty after the game has started. Apply these checks in order:

1. Authority only: the host, or the local player offline (Doc00 §5.1). No in-game screen shows or changes the difficulty (designer, Dec 2026), so no client request path is needed; if you add a Server RPC anyway, the host validates it (Doc02 §19.6). The callers of this function are Doc B06 (the Continue pick, Step 9) and the dev command only. A refusal returns `Difficulty.FailReason.NotAuthority`.
2. If the new value equals the current one, return. Nothing happens, no message is sent, and no failure is returned.
3. If the current or the new value is Peaceful, refuse with `Difficulty.FailReason.PeacefulLocked`. Peaceful is locked in both directions.
4. Otherwise set `currentDifficulty`, write the carrier and broadcast `Difficulty.Changed` with `oldDifficulty` and `newDifficulty` (the `FS_DifficultyChanged` payload).

`requestChangeDifficulty` therefore returns a gameplay tag: empty when the change is accepted or is a no-op, a reason tag when refused (PROPOSED).

Switching among Normal, Hard and Survival applies at once, including to enemies already alive, because consumers listen to the message and re-read the profile. The exceptions are owned by other frameworks: a respawn already scheduled keeps its time, guards already placed stay, and a Restrained player keeps that state. Only later respawns use the new rule.

**Done when** Normal to Hard broadcasts once, Normal to Normal broadcasts nothing, and any change to or from Peaceful is refused.

### Step 9. Add the two entry points for Doc B06

- `applyChosenDifficulty(difficulty, peacefulOptions)`: the function name is PROPOSED. Doc B06 calls it at a new game, and at Continue on a never-saved slot, as the first setup step before the level opens.
- `applyLoadedDifficulty(difficulty, peacefulOptions)`: Doc B06 calls it in restore step 2, right after level streaming and before Time, Spawn and everything else that reads difficulty.

Both set `currentDifficulty` and `peacefulOptions` in the subsystem. `applyLoadedDifficulty` also writes the carrier, which exists by then (Doc B06 3.6 step 1, Doc B19 3.1). `applyChosenDifficulty` runs before the level opens, when no GameState exists yet, so it writes only the subsystem and the carrier takes the value at GameState begin play (step 7). They bypass the Peaceful lock because they set the starting value rather than switch it, so only Doc B06 may call them. Doc B13 does not say whether they raise `Difficulty.Changed`; PROPOSED: they do not, since no consumer has run yet and each reads the value after this step.

A difficulty picked on the Continue screen is a switch, not a starting value (PROPOSED, a decision for you to confirm: Doc B20 3.2, Doc B06 and Doc R13 do not cover it). Doc B06 applies the saved value with `applyLoadedDifficulty` in restore step 2, then, if the pick differs, calls `requestChangeDifficulty(pick)`. The lock, the same-value rule and `Difficulty.Changed` then behave as in play, and consumers restore after step 2, so they read the final value. The Continue screen reads the saved difficulty from the world header, which Doc R13 says can be read without loading the file. A Peaceful world offers no choice, so the call is never refused in normal use. Never apply a Continue pick with an apply function: that would bypass the Peaceful lock.

**Done when** a save made on Peaceful with hunger off reloads as Peaceful with hunger off before the Time restore step runs.

### Step 10. Connect saving

You save almost nothing. Doc R13 stores `currentDifficulty` and `peacefulOptions` in the World save, and the difficulty also appears in the slot header, which is the first block of the World file (not a second copy). Doc B06 triggers the save and restore.

- `UDifficultySubsystem` implements `IBPI_SaveParticipant` (Doc R13 3.7) and registers with `USaveSubsystem` in `Initialize`: `SaveKey` Difficulty (PROPOSED), scope World, `GetSnapshotForSave` returns one `FS_DifficultySaveRecord`, snapshot version 1. Never write profile values to a save: they are data. Check the exact interface signature against your built Save module before coding.
- Doc B06 3.6 step 2 calls `applyLoadedDifficulty`, so `RestoreFromSnapshot` must not be a second path. PROPOSED: `RestoreFromSnapshot` only forwards its record to `applyLoadedDifficulty`.
- The Peaceful options are chosen before the server is created and cannot change afterwards, so only the difficulty ever changes in a saved world.
- A difficulty switch is kept only when someone next saves, because every co-op save writes the World file.
- A slot that was never saved has nothing stored, so the New Game choices (difficulty and Peaceful options) are asked again.

**Done when** the World snapshot holds one Difficulty record, save, quit and Continue returns the same difficulty and Peaceful options, the slot header shows the same difficulty, and a never-saved slot asks again.

### Step 11. Check that every consumer reads from you

You expose the data; the other frameworks apply it. Review each consumer once the subsystem works and confirm it calls your queries, listens to `Difficulty.Changed`, and keeps no copy or hard-coded number.

| Framework | Reads from you | What the owner does with it |
| --- | --- | --- |
| AI & NPC (Doc B12) | `enemyHealthMultiplier`, `getFriendlyNPCRespawnRule()` | Scales enemy health, guards included; applies friendly NPC rules. An Essential NPC cannot die, so no respawn rule applies to it |
| Spawn (Doc R14) | `enemyCountMultiplier`, `guardCount`, `enemiesExist`, `lateGameSpawnDayShift`, respawn rule | Garrison counts use the multiplier; guards use `guardCount` alone; no hostile spawns on Peaceful; late-game entries shift earlier. At a friendly NPC's death it writes a record using the rule active then; a later switch never changes that record |
| Combat (Doc R03) | `enemyDamageMultiplier`, `healthFloor` | Applies the damage multiplier once, in damage step 5, and no other framework does. In step 7 it holds a player at the floor on Peaceful, and an Essential NPC at the floor on every difficulty; wildlife can still die |
| Stats (Doc R08) | `canPlayerDie()`, `healthFloor` | Keeps health clamped consistently with R03 |
| Survival Tick (Doc B03) | `isMeterActive(meterTag)` | A switched-off meter does not tick and applies no tier effects |
| Progression (Doc R06) | `unlockEverything`, `questsEnabled` | Grants all Blueprint, Recipe and Ability unlocks and helper NPCs at the start of a Peaceful world, never a `Progression.Story.*` tag; story parts stay off |
| Item & Inventory (Doc R01), Carry (Doc B07) | `directToInventory`; Doc R01 also `isMeterActive(Illness)` | `directToInventory` is false on all four, so hauling works as normal on every difficulty. With Illness off, the consume path applies no illness chance and no HP loss |
| Weather (Doc B14) | `isMeterActive(Illness)` | Cold exposure and freezing-water immersion feed no Illness source when the meter is off |
| Area Trigger Volumes (Doc B15) | `questsEnabled` | Story volumes do nothing when false; Discovery volumes are unaffected |
| Dialogue (Doc R11 3.1), NPC (Doc R16) | `questsEnabled`, `unlockEverything` | On Peaceful story-only NPCs are not spawned and HostOnly story grants are ignored; helper NPCs are unchanged and all present at the start |
| UI (Doc B17), Lobby (Doc B20) | `Difficulty.Changed`, `getDifficulty()`, `requestChangeDifficulty()` | The new-game and lobby screens choose difficulty and Peaceful options before Create Server. **Dec 2026: there is no in-game change and no in-game label; the tablet's Settings page has no Difficulty entry (Doc B17 v5).** Continue offers Normal, Hard and Survival in a normal world and no choice in a Peaceful one |
| Session Handshake (Doc B05) | The carrier | Soft dependency: clients receive the host's difficulty through replication |

**Done when** a search of the codebase finds no hard-coded multiplier, guard count or respawn count outside the four assets, and no consumer compares against `E_Difficulty::Peaceful` (or any other value) where a profile field or query exists.

### Step 12. Dev tools and logging

Built from the closing section "Dev Tools and Testing" at the end of this guide (Doc B22 3.10). Declare `LogAwakenDifficulty` in the framework module now, so steps 6 to 10 can log from the start.

**Done when** the log category exists and steps 6 to 10 write their state-change lines.

## Validation and rollout

The system is done when the fourteen cases below pass, in a single-player world and in a co-op session with one client. Case 1 is the starter test Doc B22 already lists for B13; the other thirteen are PROPOSED, derived from the rules in Doc B13 and its consumers. The closing section, Dev Tools and Testing, turns the key ones into automated tests.

| # | Case | Expected result |
| --- | --- | --- |
| 1 | Query each difficulty | Each returns its own row; Peaceful has no hostile spawns and a health floor; guard count comes from data (2 on Normal) |
| 2 | Switch to or from Peaceful | Refused with `Difficulty.FailReason.PeacefulLocked` from the host menu and the console (Peaceful to Peaceful is the silent no-op of case 3) |
| 3 | Switch to the same difficulty | Nothing happens and no `Difficulty.Changed` is sent |
| 4 | Normal to Hard with enemies alive | Their health and damage update at once; a respawn already scheduled keeps its time; later respawns use the new rule |
| 5 | Friendly NPC dies, then the host switches difficulty | The record already written keeps its rule; a death after the switch uses the new one |
| 6 | Peaceful with illness off | No illness chance and no HP loss from spoiled food or unclean water; with hunger off the player never gets hungry |
| 7 | Peaceful damage | Player health stops at 1; an Essential NPC stops at 1 and recovers; wildlife can still die |
| 8 | Guards at a clear base | 2, 3 and 4 appear on Normal, Hard and Survival; `enemyCountMultiplier` is not applied to them, `enemyHealthMultiplier` is |
| 9 | Save, quit, Continue | Same difficulty and Peaceful options; restore step 2 runs before Time; a never-saved slot asks the New Game choices again |
| 10 | Client joins, then the host switches | Client shows the host's value and raises no `Difficulty.Changed` on join; after the host switches Hard to Survival the client raises exactly one; the client has no way to change difficulty and no screen shows it in game (Dec 2026, Doc B17 v5) |
| 11 | Continue a Normal world and pick Survival; continue a Peaceful world | The Normal world loads on Survival and the lock holds; the Peaceful world offers no choice |
| 12 | Essential NPC takes lethal damage on Normal or Survival | Health stops at 1; it recovers after about one in-game hour out of combat (data, Doc B12 3.21); no respawn record is written (Doc R14 3.6) |
| 13 | *Dormant (Dec 2026): Start Again is removed from the UI, Doc B17 v5.* If a reset of this kind is ever built again: the server keeps its difficulty and Peaceful options (Doc B20 3.12). Skip this case until then | none |
| 14 | Client reads a meter after the host picked Peaceful with illness off | The client's `isMeterActive(Illness)` is false (Doc B13 3.7, client-side prediction of meters) |

**Roll out in this order**, so a failure points at one layer:

1. Land steps 1 to 6 with the data check and case 1, before any consumer touches them.
2. Add the carrier, change request and entry points (steps 7 to 10); pass cases 2, 3, 9, 10, 11 and 13.
3. Hook consumers one at a time: Combat, Spawn, AI, Survival Tick, Item & Inventory, Weather, Progression, Area Trigger, Dialogue, then UI (step 11); pass cases 4 to 8, 12 and 14 as each lands.
4. Write the closing Dev Tools and Testing section (step 12) and playtest. Every number is a starting value, so tune the multipliers, guard counts and `lateGameSpawnDayShift` in the four assets only, never in code.

## Pitfalls and troubleshooting

Most failures come from a consumer breaking the single-owner rule. Check these first.

| Symptom or mistake | Cause | Fix |
| --- | --- | --- |
| A framework shows stale values after a switch | It cached the difficulty or a multiplier | Query the subsystem each time, or re-read on `Difficulty.Changed` |
| Enemy damage is applied twice | A framework other than Combat applies `enemyDamageMultiplier` | Only Doc R03 step 5 applies it |
| Guard counts scale with difficulty twice | `enemyCountMultiplier` applied to guards | Guards use `guardCount` alone |
| A Peaceful world switches to Hard | A path bypasses the lock (console, save edit) | Route every change through `requestChangeDifficulty`; only the two apply functions may set a starting value |
| Systems read the wrong difficulty after load | Restore ran Time or Spawn before step 2 | Call `applyLoadedDifficulty` first, straight after level streaming |
| A joining client sees a spurious switch | First replication raised `Difficulty.Changed` as a change | Treat the first replicated value as the initial one |
| Peaceful player gets the story unlocked | `unlockEverything` granted a `Progression.Story.*` tag | It never grants one, `Progression.Story.Complete` included |
| Peaceful wildlife is invulnerable | Floor applied to every actor | The floor covers players and Essential NPCs only |
| Late-game bosses appear early on every difficulty | `lateGameSpawnDayShift` confused with DaysPassed escalation | The shift only moves the minimum day; escalation stays in Doc R12 3.3 |
| Review rejects the code | `b`-prefixed booleans, PascalCase variables or one header per type | Follow Doc02 §20 |

**Sources.** Doc B13 (Difficulty Framework); Doc B06 3.6, 3.10; Doc B12 3.20, 3.21; Doc B03 3.6; Doc R03 3.7; Doc R14 3.3 to 3.6; Doc R06; Doc R13 3.9; Doc B17; Doc B20; Doc B22; Doc B19; Doc00 Constitution; Doc02 Conventions §19 and §20; the Tag Registry. All come from the Framework v9 archive you attached, read in full for B13 and by section for the rest.

## Open spec issues

These problems sit in the specs, not in this guide. Resolve them in the owning document (Doc00 §7.2) so code and specs stay in agreement.

| # | Issue | Where | Suggested resolution |
| --- | --- | --- | --- |
| 1 | `healthFloor` is defined as the floor "when death is not allowed", but Essential NPCs use "the same floor" on every difficulty and no spec says where that number comes from | Doc B13 3.2; Doc R03 3.7 step 7; Doc B12 3.21 | State in B13 3.2 that the floor also serves Essential NPCs, with 1 on all four profiles (as this guide does) |
| 2 | Two places clamp health at the Peaceful floor: R03 step 7 and R08 (ModifyHP). R03 also floors spoiled-food HP loss at 1 on Peaceful | Doc R03 3.7 and its dependency list; Doc R08 | Pick one owner for the clamp, which is a designer or architect decision, and make the other call it |
| 3 | A difficulty picked on the Continue screen has no defined path into the world. **Dec 2026: still needed and still open.** It is the only remaining caller of `requestChangeDifficulty` | Doc B20 3.2; Doc B06 3.4 and 3.6; Doc R13 | Adopt the flow in step 9 (apply the saved value, then `requestChangeDifficulty(pick)`) or choose another |
| 4 | A switch made but not yet saved: whether it survives a host handover is not stated. R13 3.9 implies it is lost | Doc B20 3.10; Doc R13 3.9 | Add one sentence to B20 3.10 |
| 5 | Peaceful options listed as three (no hunger) in one place and four in others; B03 3.6 still calls hunger "assumed (open)" | Doc B13 3.1 against 3.4; Doc B03 3.6 | Edit B13 3.1 and B03 3.6 to say four |
| 6 | Guard counts for Hard and Survival are called "proposed" although confirmed | Doc B12 3.20 against B13 3.6, R14 3.3 | Edit B12 3.20 to say confirmed |
| 7 | B05 never mentions difficulty, though B13 lists it as a soft dependency and Doc02 19.1 lists it as affected by the carrier rule | Doc B05; Doc B13 1; Doc02 19.1 | Add the carrier to B05, or drop the B13 dependency row |
| 8 | Doc00 is headed "RECONSTRUCTED, needs designer review" but is cited as authority | Doc00 | Have the designer review and confirm it |
| 9 | The guide's own PROPOSED choices need Index entries: the `FS_DifficultySaveRecord` and `FS_DifficultyChanged` names, `UDifficultyCarrierComponent`, `Difficulty.FailReason.*` tags, the Fatigue-to-tiredness mapping, switch polarity, `COND_None`, the silent first sync, `getPeacefulOptions()`, `Awaken.Difficulty.Dump` | This guide | Log each in the Unresolved Items Index (Doc00 §2.6), which was not in the archive |

## Dev Tools and Testing

Doc B22 3.10 requires every implementation guide to end with this section.

**Commands.** Put them in the Difficulty extension of `UAwakenCheatManager`, compiled only when the build is not Shipping (Doc B22 3.1). Each writes one line to `LogAwakenDifficulty` with the result and, if refused, the reason (Doc B22 3.2).

| Command | Runs | What it does |
| --- | --- | --- |
| `Awaken.Difficulty.Set <name>` | Host | Calls `requestChangeDifficulty` exactly as the Continue pick does (Step 9): same lock, same-value rule and message. There is no in-game host menu that calls it any more (Dec 2026). Running it twice gives the same result |
| `Awaken.Difficulty.Dump` (PROPOSED) | Local | Prints, on this machine, the subsystem difficulty, the carrier difficulty, `peacefulOptions` and the active profile's values. A subsystem and carrier that disagree are the quickest sign of a replication fault. Changes nothing |

The case most likely to break: `Awaken.Difficulty.Set Hard` while enemies are alive, then `Awaken.Difficulty.Set Peaceful` from a Normal world, which must be refused.

**Debug view.** None of its own: a profile is a few numbers and flags, and the Dump command prints them. The Doc B22 Spawn debug view shows the guard count from this framework; check that it shows 2, 3 or 4 for the current difficulty.

**Log category.** `LogAwakenDifficulty`, one Log-level line for each state change: profiles loaded; `applyChosenDifficulty`; `applyLoadedDifficulty`; switch accepted (old, new); switch refused (old, new, reason tag); client carrier first sync; client carrier change.

**Automated tests**

| # | Test | Tier | Sets up and checks |
| --- | --- | --- | --- |
| 1 | Difficulty query (Doc B22 starter test) | 1 | Each difficulty returns its own row; Peaceful has no hostile spawns and a floor; Normal guard count is 2, from data |
| 2 | Change rules | 1 | Peaceful locked both ways, same value is a silent no-op, a non-authority caller is refused, a refusal returns the right `Difficulty.FailReason` tag, exactly one message per accepted switch |
| 3 | Save round trip | 2 | Peaceful with hunger off: write, reload, `applyLoadedDifficulty` runs before the Time restore; a never-saved slot asks the New Game choices again |
| 4 | Guard counts | 2 | 2, 3 and 4 guards on Normal, Hard and Survival; the count multiplier is not applied to guards, the health multiplier is |
| 5 | Carrier on a client | 3 | Listen server plus one client: the client joins a Hard world with no `Difficulty.Changed`; the host switches to Survival; the client raises exactly one and its `isMeterActive` answers match the host |

**Two-player check** (listen server plus one client)

1. The host starts a Hard world; the client joins.
2. The client's label shows Hard.
3. The host opens Pause, Difficulty and picks Survival. The client's label changes once and enemies near the client change health.
4. The host tries Peaceful: it shows as locked.
5. The client's difficulty screen is read-only.
6. The host saves, quits and Continues: it is still Survival on both machines.

**Done when** both commands run, tests 1 to 5 pass, and the two-player check has been done.
