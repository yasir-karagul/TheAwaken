# TheAwaken: problems found, ranked, with recommended actions

Source: the simulation and risk test (sessions S0 to S9, branch `simtest/2026-12-05`, base commit `adc338ce3c9f5ee6f0a03ee021f10811e76d31bb`). Everything here comes from `SUMMARY.md`, `KNOWN.md`, `00_BASELINE.md` and the `S1` to `S8` findings files in `SimTestReports/`. Nothing was fixed in that run.

**How the order was made.** First by what it blocks (a crash or a missing save blocks testing everything else), then by the report's own score (severity x likelihood), then by confidence. Where I moved something up or down from the report's own ranking, the text says why.

**Effort (my estimate, not from the report):** S = a few lines in one place. M = a few files, or content plus a small code change. L = needs a design decision or touches several frameworks.

**"You decide" marks a choice only you can make** (design, scope or content), not something an agent should guess.

**Evidence.** Each row names the finding ID. The detailed trigger steps, file and line quotes and log lines are in the matching `S<n>_..._FINDINGS.md` file and in `runs/`. Known items (K1 to K70) are things your own guides or comments already list; they are marked `K`.

---

## Part 1. Blockers: fix these before anything else

These four stop real play or stop the rest of the code from being tested. Until they are fixed, the save, load and co-op findings stay "traced by reading" and the optimization run's save and many-actor scenes cannot run.

| # | ID | What goes wrong | Where | Recommended action | Effort |
|---|---|---|---|---|---|
| 1 | **SIM-AI-001** (+ SIM-SPAWN-001) | **Crash on level change.** The AI and Spawn subsystems register message listeners that hold a raw `this`. On a level change the cleanup cannot find the message router (the world is tearing down), so the listeners are forgotten but stay registered. The next message calls freed memory. Seen on the first level change in 3 of 5 tries, and on every single-player death reload. | `AINPCFramework/AISimulationSubsystem.cpp:47-120`, `SpawnFramework/SpawnSubsystem.cpp:87-147`, `AIMessages.h:13-20` | Register with the object form of `RegisterListener` (a weak pointer), as Weather and Checkpoint already do, or unregister through the game instance, which outlives the world. Fix both subsystems together. Also check `UCraftingComponent.cpp:481-496`, which your own notes say has the same pattern (K2, K30). Then search the rest of `Source/` for lambda listeners that capture `this`, because only the AI and Spawn code was checked listener by listener. | S to M |
| 2 | **K5 + K70** | **No real save can be written.** `AAwakenGameMode` never calls `UBFL_InventoryBag::startNewCharacter`, so every real player is "Bagless" and the save gate refuses every save. The only test game mode that gives a bag cannot finish a Game Flow load either, so no map can produce a real save today. The report lists this as Known, but it is the most important gap in the project. | `AwakenGameMode` (missing call); the only caller is `ItemInventoryFramework/Stubs/AInventoryTestGameMode.cpp:17`; the gate is `CheckpointServices.cpp:144-146` | Call `startNewCharacter` from the real game mode on the **new character** path, followed by the equipment reset that the comment in `AInventoryTestGameMode.cpp:18` describes (Doc R05 E7.4). Be careful to do this only for a new character and not when a saved character is restored, or a load would wipe the bag (check against the restore order). Retire or fix the test game mode afterwards. | M |
| 3 | **SIM-FLOW-002** (+ SIM-FLOW-001, SIM-FLOW-003) | **No normal way into the game.** `gameLevel` and `mainMenuLevel` are not set and `GameDefaultMap` is the engine's OpenWorld template. New Game, Continue and Reload fail with `LevelNotConfigured`. `ToMenu` says "accepted" but stays in the live world. A guest whose host leaves lands on the template map and quietly starts a new offline world. | `GameFlowSubsystem.cpp:371-378, 500-507, 811-848`; `Config/DefaultEngine.ini:4` | Set `gameLevel`, `mainMenuLevel` and `GameDefaultMap` (data). Make `ToMenu` refuse when no menu level is set. Let B20 own the guest fallback when the host leaves. **You decide:** which map is the game level, and whether a menu level exists yet. | S (config) + M (the two code changes) |
| 4 | **SIM-HAND-001** (+ K12) | **Co-op skips the real lobby checks.** The dev door (`Awaken.Handshake.DevAdmitAll`, default on in non-Shipping builds) admits guests before B20's checks, so bans, seat limits and a closed session are ignored. The guest also gets a new `dev-N` id on every join, so rejoin, held state and per-player Character files can never work or be tested in co-op. | `GameFrameworkClassTable/AwakenGameMode.cpp:42-50, 85-90, 125-135` | Default the cvar to 0, or run B20's door check first, and give the dev guest a stable id. **You decide:** whether you still want a quick-join dev door for everyday testing. | S |

---

## Part 2. Serious: a feature does not work in normal play

| # | ID | What goes wrong | Where | Recommended action | Effort |
|---|---|---|---|---|---|
| 5 | **SIM-SAVE-004** (+ K68) | **Saved, but never restored.** The seen-dialogue state and each player's "opening scene done" flag are written into every save, but no restore step asks for them. After any load the opening scene plays again and every NPC line counts as unseen. The dev check `CheckParticipants` cannot see this (it flags five keys wrongly as missing and misses the two that really are). | `GameFlowRestoreOrder.cpp:19-31, 92-95`; `DialogueSaveParticipant.cpp:9-10`; `CinematicSaveParticipant.h:13-14` | Add a world row for `DialogueSeen` and a player row for `Cinematic` to the restore order. Make `CheckParticipants` compare **every** registered key against the order, so a future participant cannot be forgotten. Add a round-trip test. | S to M |
| 6 | **K9** | **Health, stamina, stats and timed effects are not saved at all.** The restore order has a slot for them (P5b) but no participant writes them, so a loaded player comes back with default values. Known, but it is a core part of "save and load". | `GameFlowRestoreOrder.cpp:95` (TODO_R04_R08) | Build the participant on the R08 records that already exist and fill the P5b row. Add a round-trip test for health and stamina. | M |
| 7 | **SIM-LOAD-001** (+ SIM-LOAD-002, K8) | **The loading screen is never used.** Game Flow (B06) still has its three pre-B16 stubs, so no load shows a cover and the ground-ready hold never runs. Audio waits for a "loading finished" message that never comes, so world sounds and voices stay silent for up to 30 seconds after every load. A failed Game Flow load shows no failure dialogue, and a guest whose join fails stays behind the cover until the game is killed. | `GameFlowSubsystem.cpp:282-300`, `AudioSubsystem.cpp:906-944`, `LoadingScreenSubsystem.cpp:464-495`, `SessionSubsystem.cpp:1125-1128, 1430-1447` | Replace the three TODO_B16 stubs with the real B16 calls. Give B06 handlers for B16's Retry and Return buttons. End the cover when a join is abandoned. Make an unfinished load time out instead of waiting forever. | M |
| 8 | **SIM-COMBAT-001** | **Half of the damage rules are off.** There is no `DT_DamageTypes` table, so every hit, even melee, counts as environment damage. Hit zones, dodge, block, armor, armor wear and minimum damage never apply. It looks like it works because damage lands and deaths happen. | `CombatLibrary.cpp:62-71`, `CombatComponentDamage.cpp:96-151` | Create `DT_DamageTypes` with the 10 rows from R03 3.9 and set it in Project Settings (content). Also change the fallback: a missing row for the three attack tags the spec fixes should fail loudly (an `ensure`, as Difficulty does), not silently become environment damage. | S (content) + S (code) |
| 9 | **SIM-DIFF-001** (+ K1, K6, K37) | **No difficulty profiles.** Every start logs four errors and an `ensure` (one crash folder per process), and all difficulty multipliers fall back to 1.0. Spawn guard counts are 0. | `DifficultyFramework/DifficultySubsystem.cpp:105-111` | Create the four profiles (Normal, Hard, Survival, Peaceful). The S2 session found the callers of `getProfile()` null-safe, so nothing else needs to change. **You decide** the actual difficulty numbers. | S (content) |
| 10 | **SIM-TEST-001** (+ K1, K4) | **165 of 281 tests fail only because of missing setup**, which also hides any real failure in those tests. With logged errors suppressed, the sessions found almost all of them pass (S4 50 of 50, S5 36 of 36). | `DifficultySubsystem.cpp:111`, `SurvivalServices.cpp:51`, `SettingsStartupSubsystem.cpp:13`, `CosmeticEventSubsystem.cpp:38` | Deliver the missing setup: difficulty profiles (row 9), survival tuning asset, `GameUserSettingsClassName` in `DefaultEngine.ini`, `DA_EnvironmentSettings_Default`, `DA_SettingsConfig` with `DT_GraphicsPresets`, `DA_UIConfig`. Then re-run the test baseline and compare. Until then read each test's own errors in the JSON report, not its pass or fail flag. | M (content) |
| 11 | **SIM-UI-003** | **Common UI input routing is off in every run.** The game viewport client is not a `CommonGameViewportClient`, so menus may not get Back or Close, and the world may still get input under a menu or the loading cover. The effect is not yet proven (no screen exists to test it). This setting is not on your known-missing list. | `Config/DefaultEngine.ini` (setting missing); `ScreenBaseWidget.cpp:15-47` | Set `GameViewportClientClassName` to a `CommonGameViewportClient` (or a subclass) and add it to the known setup list. Settle it later by opening a screen and pressing Back. | S |
| 12 | **SIM-INV-001** (+ K24) | **Two clocks write the same field.** Inventory decides spoilage with a stub clock that is always 0, so nothing in a bag ever spoils. Processing writes spoil times from the real R12 clock. The day the real clock is wired, every old spoil time is already in the past and all such food spoils at once. | `InventoryServices.cpp:23, 73-74`; `ProcessingSubsystemJobs.cpp:301-302` | Register R12 as `IBPI_GameClock` so there is one clock. **You decide** how to treat spoil times already saved under the stub (convert, reset, or accept). | M |
| 13 | **SIM-GFC-001** (+ K14) | **Any client can respawn its own pawn at will.** A temporary Server RPC (`serverDebugRespawn`) has no build guard, so it exists in Shipping and skips every death, checkpoint, carry and inventory rule. It is the only one of 57 Server RPCs without a check. | `AwakenPlayerController.h:56-61`, `.cpp:230-246` | Remove it, or wrap both functions in `#if !UE_BUILD_SHIPPING`. | S |
| 14 | **SIM-TEST-002** | **No test covers a client, a host with a remote client, or a late joiner** (0 of 142 test definitions). Every multiplayer promise in the guides has no automated test. | all `Tests/` folders | After the blockers (rows 1 to 4) are fixed, turn the co-op run scripts from S1 to S8 (`runs/S*/scripts/coop*.ps1`) into repeatable tests, or add role-faking fixtures per framework. Start with Save, Time, Inventory and Checkpoint. | L |
| 15 | **SIM-COMBAT-002** | **The Combat tests stay green while half of the damage order is disabled.** The 25 real checks live in the console command `Awaken.Combat.SelfTest` (19 pass, 6 fail today), not in the test suite. | `CombatFrameworkTests.cpp:133-138` | Make the table test fail when the table is missing, and move the self-test into a spec so it runs with the others. | S |

---

## Part 3. Unusual situations, rare cases and test problems

| # | ID | What goes wrong | Where | Recommended action | Effort |
|---|---|---|---|---|---|
| 16 | **SIM-SAVE-003** | **Characters can be lost after a failed save, then another save.** The score is low (Rare), but the loss is permanent. If a commit fails at the worst moment (a file lock from antivirus or a sync client), the next save in the same session reuses the same staging name, deletes the good set, and drops every away player's Character file. | `SaveSlotStore.cpp:307, 319-360`; `SaveSubsystem.cpp:318` | Refuse new saves until `recoverSlot` has run, or advance the staging counter on failure. Add the case to the `CommitFaults` test. I would do this one early despite the rare trigger, because it destroys data. | S |
| 17 | **SIM-AI-003** | **Dead NPCs keep "seeing".** A dead NPC's perception and memory timer go on, so it re-acquires a target and its replicated state goes back from Idle to **Aware**. Clients show a dead NPC as aware, and any later listener (combat music, UI) will react to corpses. | `BaseAICharacter.cpp:313-337`; `AIMemoryComponent.cpp:129, 248-290` | Stop the memory timer and perception in `handleDeath`. | S |
| 18 | **SIM-BUILD-001** | **A moved building piece moves on the host only.** `movePiece` has no caller yet (furniture grab, Doc B11, will use it), but when it does, clients keep the piece and its collision at the old place. | `BuildingSubsystemIntegrity.cpp:230-288`; `BuildingPieceActor.cpp:25, 36` | Replicate the move (or respawn the view on clients) **before** B11 furniture is wired. Also update `attachedParentPieceId`. | M |
| 19 | **SIM-CARRY-001** (+ K2) | **Test run crashes after 77 tests.** `EndPlay(Destroyed)` on a carrying pawn raises a message after its world is gone and asserts. S2 found no real game teardown that reaches it (level change and quit use other `EndPlay` reasons), so it is a test and fixture problem today. | `CarryEncumbranceFramework/UCarryComponent.cpp:224, 469, 542, 573` | Check that the owner still has a world before raising messages in `EndPlay` paths, and make test fixtures end play before they destroy their worlds. Fix `UCraftingComponent` the same way (K30). | S |
| 20 | **SIM-SAVE-002** | **A second, weaker slot-name check** accepts `..`, `CON`, a trailing dot and over-long names. | `SaveSubsystem.cpp:755-760` | Call `FSaveSlotStore::isUsableSlotName` instead of the local check. | S |
| 21 | **SIM-AI-002** | **An NPC spawned outside R14 keeps the all-zero id.** After one such NPC dies, every later one is destroyed at once. | `BaseAICharacter.cpp:89-121, 213-219` | Give a new id in `BeginPlay`, and have `Validate` flag a zero id. | S |
| 22 | **SIM-SAVE-001** (+ K15) | **A destructive, out-of-date smoke-test command exists in every build.** `Awaken.Save.SmokeTest` deletes the `SmokeTest` slot and damages a save file on purpose, and fails 87 of 149 checks in `-game`. | `SaveSmokeTest.cpp:838-841` | Guard it with `!UE_BUILD_SHIPPING` and update it to the real gate, or retire it as its header says. | S |
| 23 | **SIM-ENV-001** (+ K3) | **`Awaken.Environment.NightMinimum` fails.** Either the test builds its curve wrongly or the 5.8 curve API behaves differently. The check it feeds would reject a valid dark night. | `DA_EnvironmentCurves.cpp:50-62`; test `CosmeticEnvironmentTests.cpp:280` | Settle which side is wrong (`VERIFY` `UCurveLinearColor::GetLinearColorValue` in 5.8) and fix that side. | S |
| 24 | **SIM-TEST-003** | **8 frameworks have no automated test:** AbilityAction, AreaTriggerVolume, Camera, DevToolsTesting, Difficulty, GameFrameworkClassTable, Stats and VFX. | those folders | Cover GameFrameworkClassTable and Difficulty first (the rest depend on them). | M |
| 25 | **SIM-UI-002** | **`Awaken.UI.NoticeQueue` always fails** because the test creates the UI manager in the transient package, but the class must live inside a `ULocalPlayer`. A test bug. The queue itself passes. | `UITests.cpp:116` | Create the manager inside a `ULocalPlayer`, or test the queue as a static function. | S |
| 26 | **SIM-CHK-001** | **`Awaken.Checkpoint.Data` always fails** because it provokes an error on purpose without declaring it expected. | `CheckpointSpec.cpp` ("Data (Section 2)") | Declare the expected error with `AddExpectedError`. | S |
| 27 | **SIM-CAM-001** | **Low-health screen effect is one change late** on the host and offline. `Stats.HPChanged` is raised before the low-health tag is set. | `AS_CoreVitals.cpp:263-267` | Re-evaluate the tag before raising the message. | S |

---

## Part 4. Known gaps that matter (your own guides already list them)

The report found 70 Known items (K1 to K70). Most are content or features not built yet and are not new bugs. These are the ones that matter most, in order, with what to do. The full list, with each item's source, is in `KNOWN.md`.

| # | Known item | Why it matters | Recommended action |
|---|---|---|---|
| 28 | **K34**: B20 held-life-state calls and `IBPI_AwayDeathResolver` are not wired | A client who leaves while Downed keeps the pawn, bleeds out while away, and the death is never resolved on return, so leaving while Downed **escapes the death and the bag loss**. A co-op exploit. | Wire the B20 calls (`captureHeldLifeState`, `restoreHeldLifeState`, `resolveReturnedPlayer`) and the resolver. |
| 29 | **K11**: Steam and EOS auth providers are stubs that fail closed | With a real provider class set, every co-op join is refused. With none set, Shipping refuses every join. Co-op works only with the Null provider in non-Shipping builds. A **release blocker** for co-op. | **You decide** the launch platform, then implement that provider. |
| 30 | **K25 / K49**: nothing re-checks range after a player opens a station | A player can walk away, or through a wall, and keep crafting and holding the station. | Have B18's lock release call `forceRelease(OutOfRange)`, and make crafting stations implement `IBPI_Interactable` so B18's lock watch sees them. |
| 31 | **K30**: `UCraftingComponent` has the same `EndPlay` message pattern as the Carry crash | Same teardown risk (code-proven, not seen at runtime). | Fix together with row 1 and row 19. |
| 32 | **K18 / K21**: throw impact sink and action service are stubs; drop and throw keys are not mapped | A thrown heavy item hits nothing for damage; thrown weapons and bombs have no input path. | Implement `IBPI_ThrowImpactSink` (R03) and map the keys to `serverDropCarried` and `serverThrowCarried`. |
| 33 | **K23**: items you are carrying are not saved | A save made while carrying loses the carried items (accepted in the guide, Index A102). | **You decide** whether this is acceptable for release. |
| 34 | **K7**: handover copy functions are stubs | The B20 host handover pipeline can never start a copy. | **You decide** whether host handover is in scope. If yes, build it; if not, remove the dead pipeline. |
| 35 | **K62**: dev tools (B22) are mostly not built | No client-to-host command forwarding, and no packet-loss tool, so the bad-network checks (K54) cannot be run. | Build `Awaken.Net.Emulate` and command forwarding before the network testing in the optimization run. |
| 36 | **K41, K45, K51**: no StateTrees, no `TestMap_AI`, no dialogue screen | AI NPCs initialize but never act, no conversation can be held at runtime, and AI and dialogue cannot be tested at runtime. | Content work: author the StateTrees, a test map, and the dialogue screen. |
| 37 | **K56, K64, K1**: presentation, UI and loading content were not delivered | Whole systems are inert (they log and refuse): cosmetic events are dropped on the host (`No rule for ...`), nothing is audible or visible, and no screen exists. | Content work, to be done when you start the editor phase. |
| 38 | **K16**: armor attribute stays 0 | Display only: Combat reads worn gear directly, so damage is not affected. | Register a real `IBPI_ArmorStatsSink` when convenient. |
| 39 | **K63**: text keys and reason rows missing | Missing at runtime: `UI.Notice.SaveFailed`, `Interaction.FailReason.Busy`, `UI.Loading.GameName`, others. Only one culture (`en`). | Add the keys; add a pseudo culture for localization tests. |

---

## Part 5. Hygiene (no risk, tidy up at the end)

57 small items are one-liners in the session files. The ones worth knowing:

- Git tracks `Plugins/GameplayMessageRouter/Intermediate/` and `Binaries/`, so every build dirties the tree. Stop tracking those two folders and add them to `.gitignore` (do it on your branch, not in the middle of a test run).
- Both targets use `IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6` on a 5.8 engine (an `[Upgrade]` notice in every build).
- Three `LogTemp` warnings in the restore gate (K13) and the `AwakenServerProbeSubsystem` that logs in every world (K69): remove them.
- The Toolset plugins enabled in the `.uproject` log 7 Python errors on every `-game` start.
- The two dev-only commands `Awaken.Save.SmokeTest` and `debugRespawn` (rows 13 and 22).

---

## Part 6. What the run could not test, and what unlocks it

| Not tested | Why | What unlocks it |
|---|---|---|
| Any real save, Continue, load, before and after comparison, damaged-slot recovery | No save can be written (row 2) | Fix row 2 |
| A second level change in one process, death reload, menu and back twice | Crash (row 1) | Fix row 1 |
| B20 lobby and transport join, rejoin as the same player, held state, a failed guest join | Dev door (row 4); no scripted transport flow | Fix row 4, then a two-process join script |
| A host New Game with `?listen` | No console path keeps `?listen` across `StartNew` | A menu level (row 3) or a host start command |
| Interaction by input, building placement on the ground, real attacks | No input in `-nullrhi`; console placement is mid-air | Console commands with a target position, or input injection |
| AI behaviour, spawn waves, garrisons, held conversations | No StateTrees, zones, spawn points or dialogue screen (K41, K45, K51) | Content |
| Everything visual or audible, menus, loading screens, Common UI input routing | No presentation or UI content (K56, K64) | Content |
| Movement under packet loss, a remote client's scene playback | One machine, no net emulation tool (K62) | A second machine or `Awaken.Net.Emulate` |
| Other languages | One culture set up | Translations or a pseudo culture |
| Shipping-only branches (dev door off, guards, menu fallback) | No Shipping build | A packaged Shipping or Test build |

The report's own confidence is **low for save and load round trips, co-op through the real lobby, and AI and presentation behaviour**, and about half of the non-test lines were read line by line (the rest was searched). A second pass after the blockers are fixed will probably find more in those areas.

---

## Recommended order of work

1. **Batch 1, blockers (rows 1 to 4).** AI and Spawn listeners, `startNewCharacter`, level and menu config, dev door. Commit each separately.
2. **Batch 2, content and config (rows 8 to 11).** Difficulty profiles, damage types table, `GameUserSettingsClassName`, `GameViewportClientClassName`, environment, settings and UI assets. Then re-run the test baseline and compare with `00_BASELINE.md`.
3. **Re-run the blocked scenarios** (R-06, R-07, R-08, R-10 and the save halves of R-11, R-12 and R-14). This turns the save findings from "traced" into "confirmed" or "cleared", and may find new ones.
4. **Batch 3, integration seams (rows 5, 6, 7, 12 and Known items 28 to 32).** Restore order, health and stamina save, loading screen wiring, the one clock, the held-life-state calls.
5. **Batch 4, small fixes (rows 13, 16 to 27).** Quick and independent.
6. **Batch 5, tests (rows 14, 15, 24).** Co-op tests and the missing test folders.
7. **Run the optimization file** on the new base commit after batch 3, so its save and many-actor scenes can run.

**After every batch:** build both targets (0 warnings is the baseline), run the tests one area per process, re-run the console command or script that reproduced the finding (they are in `SimTestReports/runs/S*/scripts/`), and record the new base commit in `BASE_COMMIT.txt` if you plan another test run.
