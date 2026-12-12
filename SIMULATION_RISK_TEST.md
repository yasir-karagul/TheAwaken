# TheAwaken: Simulation and Risk Test (Report Only)

**For:** a Claude Code agent (Opus, high effort) working directly on the TheAwaken project folder.
**Goal:** find as many ways as possible that the C++ code can break, before they happen in play. Break = crash, hang, desync, data loss, silent wrong behaviour, or a feature that does not do what its guide says.
**Mode:** REPORT ONLY. You do not fix anything in this run. A second run (the optimization file) and a later fix pass come after.
**Scope: BACKEND ONLY.** The user wants the C++ backend clean *before* any editor work. So: concentrate on the C++ (desk passes, automation tests, console-command scenarios). Do not spend time getting content to work, and do not ask the user to open the editor. Anything that needs a map, Blueprint class, data asset or other editor-made content that you cannot reach goes in the report as `Not run: needs content` (do the desk trace instead), and the matching finding is tagged `DATA, Suspected` unless you can read the asset or config yourself. The only exception is a test map or content that already exists in the project folder and works headless: use it.

---

## 0. Rules of engagement (read first, they override everything below)

1. **Do not edit anything under `Source/` or `Config/` or `Content/`.** No fixes, no "small cleanups", no formatting. Your only writes are: build output (`Intermediate/`, `Binaries/`, `Saved/`) and your report files in `SimTestReports/` (create it at the project root), plus the one line in `.git/info/exclude` described in rule 2.
2. **Work on a branch.** Before anything else run `git status`. If the tree is dirty, stop and tell the user. Then:
   - Write the base commit (`git rev-parse HEAD`) into `SimTestReports/BASE_COMMIT.txt` (one line, nothing else). The optimization run checks that it starts from the same commit and may read this one file.
   - Add `SimTestReports/` to `.git/info/exclude` (a local file that is not tracked, so it is not a source change). This keeps `git status` clean for the next run and keeps your reports in place when branches are switched. Do not commit the reports.
   - Create the branch `simtest/<today's date>`.
   - If the project is not under git: copy the project folder (without `Intermediate`, `Binaries`, `Saved`, `DerivedDataCache`) to a sibling folder and work there. Before your first step, write a checksum manifest of every file under `Source/`, `Config/` and `Content/` into `SimTestReports/MANIFEST_START.txt`; at the end write `MANIFEST_END.txt` and diff the two. That diff is your "nothing changed" proof (see section 9).
   - Report which route you took.
3. **Back up save data** before any run that can write saves: copy `Saved/SaveGames` to `SimTestReports/_savebackup/`. Restore it when you finish a session.
4. **Evidence for every finding.** File path, line number, and a short quote (max 3 lines) of the code. No evidence, no finding. If you only suspect something, say so with the tag `Suspected`.
5. **Never invent engine behaviour.** If you are not sure an API, flag, or console command works the way you think in UE 5.8, mark it `VERIFY` and say how you checked or why you could not. Command-line flags and console commands change between engine versions.
6. **The guides are the spec, not the truth.** The step-by-step guides in `00Notes/` say what each framework should do. Code that differs from its guide is a finding (type `SPEC-DRIFT`), but say which one you think is right.
7. **Known open items are not new bugs.** Several guides have sections such as "Project status", "Not done yet", "Temporary code: current state", "Test results", and "Deviations". Read them first. Anything listed there goes in the **Known** table (section 8) and is not scored again as a new finding. Report it as new only if the code is worse than the guide says.
8. **Do not stop at the first problem.** Keep going and collect everything. Depth and breadth both matter: a long list of real, distinct, well-evidenced risks is the product.
9. **Do not pad.** A style complaint is not a risk. If it cannot cause a wrong result, crash, desync, lost data, or a missed spec requirement, it goes in the Hygiene table at most (one line each, no ranking).
10. If something blocks you (cannot build, cannot launch, missing assets), write it down in the session report and continue with whatever pass still works. Do not silently skip.

---

## 1. Inputs and layout

- **Project root:** the folder that holds the `.uproject` file. Find it; do not assume.
- **Game module:** `TheAwaken` (`Source/TheAwaken/`, with `Public/` and `Private/` folders, one sub-folder per framework, 39 framework folders and about 120,000 lines in a pre-scan; recount and use the real list).
- **Specs:** the `00Notes/` folder holds one `*_StepByStepImplementationGuide_TheAwaken.md` per framework (names carry a code such as `R03` or `B12`). Each guide names the specs it came from (Doc00, Doc02, and so on). Those source docs may not be present. Work from the guides. If `00Notes/` does not exist, search the project root for `*_StepByStepImplementationGuide_TheAwaken.md`; `TheAwaken.Build.cs` also points at an `Implementation Guide/` folder with `INTEGRATION_CHANGES_Mohamed.md`. Read that file too and treat what it lists as **Known** deviations (section 8).
- **Style and rules the guides keep citing** (so you can check code against them): Doc02 section 19, which includes one carrier per shared state, local messages for local events, stable ids, one clock, GrantOrDrop, and the host validates everything; Doc02 section 20, which covers naming and prefixes (`E_`, `FS_`, `UBPI_`, `FD_`, `T_`). If the guides quote the exact rule text, use it. If they do not, say "rule as summarised in guide X".
- **Existing automated tests** mostly live in `Private/<Framework>/Tests/`, but not only there (for example `Private/SaveFramework/SaveFrameworkTests.cpp`). Find all of them with the macro search in 2.3. Names look like `Awaken.<Area>.*`. A pre-scan found about 140 test definitions, all flagged `EditorContext` and `ProductFilter` (so they need the editor binary, not a packaged game). Several frameworks have no tests (see the session table). Missing tests are a finding of type `TEST-GAP`, not a blocker.
- **Dev tools and cheat commands:** the DevTools framework (B22) is mostly a guide, and there is only one `UFUNCTION(Exec)` (`AwakenPlayerController.h`). **But the project has a large set of console commands** registered with `FAutoConsoleCommand*` (a pre-scan counted about 240 registrations in about 36 files: `Awaken.GameFlow.*`, `Awaken.Time.*`, `Awaken.Survival.*`, `Awaken.Spawn.*`, `Awaken.AI.*`, `Awaken.Harvest.*`, `Awaken.Inventory.*`, building, checkpoint and more, many in `*CheatCommands.cpp` or `DevTools/` folders). A search for `Exec` alone misses them. They are your main way to drive the game, so inventory them in step 2.5 and use them. Many are guarded by `UE_BUILD_SHIPPING`; check the guard before relying on one. These numbers are a snapshot: recount.
- **Pre-scan facts (a quick text search made before this run; treat as hints and verify, do not copy into findings without evidence):** about 57 `Server` and 31 `Client` RPC declarations and no `NetMulticast`; no `WithValidation` and no `_Validate` anywhere (so server-side validation, if any, is inside the function bodies); `SaveFramework` writes files with its own code (`SaveFileIO`, `SaveSlotStore`, a write job in `SaveSubsystem`) and does not call `SaveGameToSlot`; gameplay tags are mostly declared in C++ (about 76 files use native tag macros), so the tag audit must read C++ first and `Config/` second.
- **Target game shape:** listen-server co-op is the main mode (host also plays). Single player is the same code with one machine. There is no dedicated server target to test, but the code must not assume the host is the local player.

---

## 2. Step 0: capability check and baseline (do this once, before session 1)

Write the answers into `SimTestReports/00_BASELINE.md`.

**2.1 What can you actually do here?** Test each, and record Yes / No / Partly:

| Capability | How to test |
|---|---|
| Run shell commands | `echo ok` |
| Find the engine | locate `UnrealEditor-Cmd.exe` and `Build.bat` for UE 5.8 (check the `.uproject` `EngineAssociation`, the registry, or ask the user for the path if not found) |
| Build the project | build the Development Editor target, see 2.2 |
| Compile the Development Game target (compile only, no cook, no package) | see 2.2 |
| Run automation tests headless | see 2.3 |
| Launch a game process with logging | see 5.2 |
| Drive the game with console commands (`-ExecCmds`, or typed in the console) | see 2.5 |
| Read the log files | `Saved/Logs/*.log` |

If a capability is "No", use the desk method for that pass (read the code and trace by hand). Say so in the report, and lower the confidence tag of any finding that would normally have been run.

**2.2 Build baseline.** Build the Development Editor target once (the user says it compiles today). Record:
- the exact command you used (`VERIFY` the target names against `Source/*.Target.cs`)
- build result, time taken
- **every warning**, grouped by warning type and file. Warnings are findings if they can change behaviour (shadowed variables, narrowing conversions, unused-but-suspicious parameters, deprecated API in 5.8, missing `override`, uninitialised members). Pure noise goes in the Hygiene table.
- **A second compile, the Development Game target** (not the editor): the module has about 175 `WITH_EDITOR` guards and `TheAwaken.Build.cs` adds `UnrealEd` only in editor builds, so editor-only code used outside a guard compiles in the editor and breaks the game build later. Compile only, no cook and no package. A failure is a `BUILD` finding (S1 if the game target cannot build). `VERIFY` the target name against `Source/*.Target.cs`.
- Optional, if time allows: one compile with unity builds off (`-DisableUnity`, `VERIFY` the flag in 5.8). It exposes missing `#include`s that unity builds hide. Report the count of errors and files; this is a `BUILD` finding of type "hidden include dependency".
- the base commit (`git rev-parse HEAD`) or, without git, the manifest file from rule 2.
- if a packaged Test build is possible, note how long it takes and whether it succeeds, but do not do it now. Packaging is slow and belongs to the optimization run.

**2.3 Test baseline.** Run the existing automation tests once, all at once, headless. A starting point (check each flag against 5.8, `VERIFY`):

```
UnrealEditor-Cmd.exe "<path>\TheAwaken.uproject" -ExecCmds="Automation RunTests Awaken; Quit" -unattended -nullrhi -nosplash -NoSound -log -ReportExportPath="<root>\SimTestReports\autotest"
```

Record: number of tests found, passed, failed, skipped, and any that crashed or hung. Save the log. Failing tests are findings (type `TEST-FAIL`, severity by what the test covers). If a test is flaky, run it three times and report the rate.

Also do these two things:
- **Expected versus found.** Count the test definitions in the source (search `IMPLEMENT_.*AUTOMATION_TEST|BEGIN_DEFINE_SPEC` over `Source/`, not only inside `Tests/` folders) and compare with the number the engine lists (`Automation List`, `VERIFY`). A test that exists in source but is not listed is a finding (it never runs).
- **Classify every test** in a table in `00_BASELINE.md`: pure C++ (no world), needs a world, needs data assets or content, needs a network or a second machine. This tells you which hard cases (client, late join, failure) no test covers; those are `TEST-GAP` findings, grouped by framework.

**2.4 Coverage ledger.** Create `SimTestReports/LEDGER.md` from the session table in section 4, with a column for status (Not started / In progress / Done / Partial) and a column for what was skipped and why. Update it at the end of every session.

**2.5 Driver inventory (the console commands you can use to play the game).** Search `Source/` for `FAutoConsoleCommand`, `FAutoConsoleCommandWithWorldAndArgs`, `RegisterConsoleCommand` and `UFUNCTION(Exec)`. Write `SimTestReports/DRIVERS.md`, one row per command: name, file:line, what it does (read the code), who may run it (host only, local, any), what shared state it changes, and its build guard (`UE_BUILD_SHIPPING`, `WITH_EDITOR`). Then prove the ones you plan to use work: run each once in a log-only run (for example `-ExecCmds="<command>; Quit"`, `VERIFY` that a command that needs a world runs after the map has loaded and not at startup) and record the log line that shows it ran. A command you could not run is marked `Not proven`.
- These commands are not part of the shipped game, so a bug in a command is a `Hygiene` item unless it hides a real bug in the code underneath.
- A command that changes state while bypassing the rules of the feature (for example `Awaken.Player.SetMeter` "sets the value without the rules of the meter") is fine for driving a scenario, but say in the finding which commands you used, because a result that only appears after a rule-bypassing command is weaker evidence.
- The commands are also a map of what the authors consider risky: look for `Starve`, `FailStep`, `FailBagStep`, `DevBlockSavedSpot`, `KillZone` and similar, and make sure each of those cases is covered by a scenario or a test.

---

## 3. How to record findings

One file per session: `SimTestReports/S<number>_<name>_FINDINGS.md`. Each file holds one table:

| ID | Type | Severity | Likelihood | Confidence | Where (file:line) | What happens | Trigger (steps to reach it) | Evidence | Suggested direction |
|---|---|---|---|---|---|---|---|---|---|

- **ID:** `SIM-<FrameworkShort>-<three digits>`, for example `SIM-SAVE-007`. IDs never get reused.
- **Type:** `BUILD`, `LIFECYCLE`, `NULL`, `NET`, `SAVE`, `ORDER` (initialisation or event order), `CONTRACT` (one framework breaks a promise another relies on), `TIMING` (races, tick order, async), `DATA` (code assumes a data asset, tag, or table row that may not exist), `SPEC-DRIFT`, `TEST-FAIL`, `TEST-GAP`, `RESOURCE` (leaks, unbounded growth).
- **Severity:**
  - **S1:** crash, hang, corrupted or lost save data, desync of core shared state, or a path that makes the game unfinishable.
  - **S2:** a whole feature does not work or works wrongly in a normal situation.
  - **S3:** wrong only in an unusual situation, or degraded rather than broken.
  - **S4:** cosmetic or very low impact (put in the Hygiene table, not here).
- **Likelihood:** `Likely` (normal play reaches it), `Possible` (needs an unusual but realistic sequence), `Rare` (needs bad luck or a very odd sequence).
- **Confidence:**
  - **Confirmed:** you reproduced it in a run and have the log lines.
  - **Code-proven:** certain from reading, with the exact path through the code written out.
  - **Suspected:** plausible but you could not prove it. Say what would settle it.
- **Trigger:** numbered steps that someone else can follow. "Host saves while a client is mid-craft" is a trigger. "Might fail sometimes" is not.
- **Suggested direction:** one line. Not a patch.

Below each table, add three short lists: **Hygiene** (S4 items, one line each), **Known** (items the guide already lists, with the guide section), **Not checked** (what you did not get to in this session and why).

---

## 4. Session plan

Work one session at a time. A session is one fresh conversation or one clearly separated block of work. Do not mix sessions, because context fills up and quality drops. Finish and save the report before starting the next. Sizes are lines of code including tests.

| # | Name | Frameworks (folders under `Public/` and `Private/`) | Lines | Existing tests |
|---|---|---|---|---|
| S0 | Baseline | (section 2) | n/a | n/a |
| S1 | Foundations | GameFrameworkClassTable, GameFlowSaveSlotFramework, SaveFramework, SessionHandshakeFramework, SessionLobbyFramework, TimeFramework | ~17k | GameFlow, Save, SessionHandshake, SessionLobby, Time |
| S2 | Character core | AbilityActionFramework, StatsFramework, CombatFramework, EquipmentFramework, ProgressionFramework, SurvivalTickFramework, DifficultyFramework, CarryEncumbranceFramework | ~15k | Combat, Equipment, Progression, Survival, Carry |
| S3 | Items and economy | ItemInventoryFramework, CraftingFramework, ProcessingFramework, ItemTransportFramework, HarvestCorpseFramework | ~21k (split in two if needed) | Inventory, Processing, Transport, Harvest, Crafting |
| S4 | World | BuildingFramework, SpawnFramework, AreaTriggerVolumeFramework, CheckpointRespawnFramework, WeatherFramework | ~19k | Building, Spawn, Checkpoint, Weather |
| S5 | AI and interaction | AINPCFramework, NPCFramework, DialogueFramework, InteractionCoreFramework, InteractionFrameworkExtension | ~17k | AI, NPC, Dialogue, Interaction |
| S6 | Presentation | CharacterAnimationFramework, CameraFramework, VFXFramework, AudioFramework, CosmeticEventsEnvironmentPresentationFramework, CinematicFramework | ~20k | Character, Audio, Cosmetic, Environment, Cinematic |
| S7 | UI and shell | UIHUDSettingsFramework, LoadingScreenFramework, LocalizationFramework, DevToolsTestingFramework | ~9k | UI, Settings, Loading, Localization |
| S8 | Whole-game integration | all of the above, as one system (section 6) | n/a | n/a |
| S9 | Consolidation | merge, dedupe, rank (section 7) | n/a | n/a |

Order matters. S1 comes first because everything else depends on the class table, the save and restore order, and the session flow. Report S1 findings that affect other sessions in a section called **Affects later sessions** so they are not rediscovered as noise.

---

## 5. What to do inside each framework session (S1 to S7)

For each framework in the session, in this order:

1. **Read the guide first.** Note what it promises: classes, replication, save data, events, tags, data assets, test list, "Done when" checks.
2. **Read the code** folder by folder. For headers, note every replicated property, RPC, delegate, subsystem, component, and tag. For `.cpp` files, read every function that is called from outside the framework or from a tick, timer, `OnRep_`, input, or `BeginPlay`.
3. **Run the passes in 5.1** (desk checks).
4. **Run the framework's runtime checks in 5.2** (real runs, where possible).
5. **Write the findings table, then update the ledger.**

### 5.1 Desk passes (the "simulate it by reading" part)

For each pass, trace the actual code path. Do not answer from general knowledge of Unreal.

**A. Lifecycle and null safety**
- Trace `Construct`, `PostInitializeComponents`, `BeginPlay`, `EndPlay`, `Destroyed`, and subsystem `Initialize` / `Deinitialize`. What does each assume already exists?
- Look for pointers used without a null check, `TWeakObjectPtr` not checked after `Get()`, raw `UObject*` members that are not `UPROPERTY` (garbage collection can free them), `Cast<>` results used without checks, array indexes without bounds checks, and iterator invalidation (removing from an array while looping over it).
- What happens when the owner is destroyed while a timer, async load, delegate, or latent action is still pending? Are timers cleared and delegates unbound on `EndPlay`?
- What happens on level travel, seamless travel, returning to the main menu, and loading a second save in the same session?

**B. Startup and event order**
- Which framework must be ready before this one? Is that guaranteed, or only usually true?
- Check subsystem dependencies (`Collection.InitializeDependency`), component add order, `PostLogin`, `HandleStartingNewPlayer`, and `OnRep_` arriving **before** `BeginPlay` on clients.
- Is there any "do X on the first tick" or "wait one frame" that depends on luck? Is there any delay, timer, or retry with no upper limit?

**C. Multiplayer and authority** (this is where most real bugs hide)
For every replicated property, RPC, and RepNotify, answer:
- Who is allowed to change it, and is that enforced (`HasAuthority`, `Server` RPC validation)? "The host validates everything" is a project rule. Look for any client-callable path that changes shared state without a server check.
- Does a `Server` RPC validate its input, and does the validation reject bad input (out of range, null, negative, stale ids, an id that belongs to another player's item or container)? A pre-scan found no `WithValidation` and no `_Validate` in the project, so check how each RPC validates **inside its `_Implementation` body** (early return, clamp, ownership check). Record every `Server` RPC in the authority audit table (section 6) with its guard. Where many RPCs share one root cause (for example "no ownership check on an id argument"), write **one** finding with the list of RPCs, not one row per RPC.
- Is replicated state registered in `GetLifetimeReplicatedProps` (`DOREPLIFETIME`)? Missing registration compiles fine and silently never replicates.
- Does the component or actor have `SetIsReplicatedByDefault(true)` / `bReplicates` where it needs it? Is the owner set so owner-only RPCs work?
- Does the code behave correctly on **all four machines types**: the host (listen server, also a player), a remote client, a late-joining client, and standalone single player? Write down each case for anything non-trivial.
- Is anything done twice on the host (once as server, once as local client), or never done on the host because the code only runs "on clients"?
- Multicast RPCs: reliable where they should be unreliable, called from a tick, or called before the actor is replicated.
- What does a client see if the value arrives late, arrives out of order, or never changes after a join (initial state)?

**D. Save and load**
- For every piece of state that should survive a save: is it in a save participant? Is it restored in the right order (`GameFlowRestoreOrder` exists, check against it)? Is the order documented in the guide actually what the code does?
- Round trip: what is saved, what is loaded, and what is **lost or changed** on the way (floats rounded, ids regenerated, pointers saved as raw values, transient flags saved, counters restarted)?
- Old save, new code: what happens if a field was added, renamed, or removed? Is there a version number, and is it checked? What happens with a corrupt or empty slot?
- Save during something in progress (crafting, combat, dialogue, a transport in flight, a building being placed). Is the state consistent, or half-written?
- Who is allowed to save and load in co-op, and what do clients see?
- The project writes its own save files (`SaveFileIO`, `SaveSlotStore`, a write job in `SaveSubsystem`) instead of calling `SaveGameToSlot`, so the usual engine safeguards do not apply. Trace the whole write: is the file written to a temporary name and then renamed, or overwritten in place? What is on disk if the game quits or crashes half way through a write? Is there a backup copy of the previous good save? Is there a checksum or a header that detects a truncated file, and is it checked on load? Is the write on the game thread, and what happens if a second save starts before the first finished?

**E. Data and content assumptions**
- Which `DataTable`, `DataAsset`, `GameplayTag`, input action, widget class, or Blueprint class does the C++ expect to exist? What happens if it is missing, empty, or has a duplicate row? (Check `Config/` for tags and `Content/` for assets if they are present in the folder. If they are not present, list the dependency as `DATA, Suspected`.)
- Are tags requested by name that are never defined anywhere (`RequestGameplayTag` with errors off, or `FGameplayTag::RequestGameplayTag` results that stay invalid)? Build a list of every tag name used in C++ and check that each is declared once, with no typos and no duplicates.
- Hard-coded numbers that the guide says must be data (budgets, rates, limits).

**F. Cross-framework contracts**
- When framework A calls, listens to, or reads state from framework B, does B actually promise it? Check message channels (`GameplayMessageRuntime`), interfaces (`UBPI_*`), delegates, and tags.
- Two frameworks writing the same shared state (breaks "one carrier per shared state").
- A circular dependency (A needs B at startup, B needs A).
- The class table (B19): are the classes the guide places on GameMode, GameState, PlayerState, PlayerController, and Character actually the ones used? Are carriers on `GameState` registered and replicated?

**G. Timing and concurrency**
- Tick order and tick groups where two systems read each other's result in the same frame.
- Async loads (`FStreamableHandle` held? callback safe if the owner died?), async saves, timers that capture `this`, lambdas that capture raw pointers or references to locals.
- Anything that uses `FPlatformTime`, `GetWorld()->TimeSeconds`, and the project's own clock in a mix. (The project rule is one clock.)

**H. Resources and growth**
- Containers that only grow (logs, histories, registries that never unregister, pending queues with no cap).
- Spawned actors or components that are never destroyed, and registrations with no matching unregistration.
- Work that scales with players, enemies, items, or placed pieces. Note only the risk here; the optimization file measures it.

### 5.2 Runtime checks (do these when the capability check says you can)

Prefer a real run over a guess. Always keep the log of every run in `SimTestReports/runs/<session>/` and quote log lines as evidence.

**Automation tests.** Re-run the tests that belong to this session's frameworks (names `Awaken.<Area>`). Read them too: a test that only checks "it did not crash" proves little. Note tests that always pass, or that skip the hard cases (client, late join, failure). Add `TEST-GAP` findings.

**Listen server plus client(s).** If you can launch processes, use a map that exists (check the class-table guide's test map, and `Config/DefaultEngine.ini` for `GameDefaultMap`). One possible pattern, `VERIFY` each flag in 5.8:

```
# host (listen server, also a player)
UnrealEditor.exe "<uproject>" <MapName>?listen -game -log -windowed -ResX=960 -ResY=540 -ForceLogFlush -abslog="<root>\SimTestReports\runs\host.log"
# client 1
UnrealEditor.exe "<uproject>" 127.0.0.1 -game -log -windowed -ResX=960 -ResY=540 -ForceLogFlush -abslog="<root>\SimTestReports\runs\client1.log"
```

You cannot press keys. Drive the game with the commands you listed in `DRIVERS.md` (step 2.5): console commands via `-ExecCmds` or typed in the console, plus existing automation tests, or a log-only run that just starts, connects, waits, and exits. For each scenario, write down which commands you used and the log line that proves each one ran. If a scenario needs input you cannot provide (no command exists for that step), record it as `Not run: needs input`, or `Not run: needs content` if it needs a map or asset you cannot reach, and do the desk version instead.

What to look for in the logs: `Error`, `Warning`, `Ensure`, `Fatal`, `Assertion`, `Accessed None`, `nullptr`, failed `check`, `LogNet` warnings (RPC dropped, property not replicated, actor channel failures), `LogGameplayTags` errors, `LogStreaming` load failures, `LogSave*` / project log categories (each framework has a `LogAwaken...` category) and anything the project itself logs as a refusal or failure reason.

**Do not trust a run that did not reach the thing you were testing.** Prove it reached it (a log line from the code you meant to exercise). If it did not, say so.

---

## 6. Session S8: whole-game scenarios

After S1 to S7, run these end to end (runtime if possible, otherwise by tracing across frameworks). Each scenario: say what you ran or traced, what happened, and what each framework did. Add findings with `Type = CONTRACT` or the best-fit type. Build each scenario from the commands in `DRIVERS.md` where they exist (for example save and load flow from `Awaken.GameFlow.*`, shared state from `Awaken.Time.*`, `Awaken.Spawn.*`, `Awaken.AI.*`, `Awaken.Inventory.*`; the failure cases from commands whose names say `Fail`, `Block`, `DeleteSlot`, `Starve`, `Kill`). The names here are examples seen in a pre-scan; use the real list. A scenario you could only trace is marked `Traced` in the S8 file, a scenario you ran is marked `Ran`, with the logs.

| ID | Scenario |
|---|---|
| R-01 | Cold start to main menu to new game to first control of the character, single player |
| R-02 | Same as R-01 as listen-server host with no clients |
| R-03 | Host plus one client joins at start. Both play 5 minutes of scripted or idle time |
| R-04 | Client joins **late**, after the host has changed shared state (time, weather, inventory, buildings, difficulty) |
| R-05 | Client **disconnects and rejoins** the same session |
| R-06 | Host saves while the client is mid-action (crafting, carrying, building, in dialogue) |
| R-07 | Save, quit to menu, load, and compare every shared state before and after |
| R-08 | Load a save, then load a **different** save in the same run without restarting |
| R-09 | Host **leaves** while the client is connected. What does the client do, and is anything left behind? |
| R-10 | Player dies, respawns at a checkpoint, and is restored (equipment, inventory, survival meters, progression) |
| R-11 | Day and night and weather cycle across a whole day while the survival meters tick, plus a save in the middle |
| R-12 | Many actors: spawn the largest number of placed pieces, items, and enemies the guides allow (or a sensible 10x), then save and load. Note what fails, not how fast it is |
| R-13 | Corrupt or missing save slot, missing data asset, missing tag. Does the game fail safely with a clear log line, or crash? |
| R-14 | Language switch and settings change during play, then save and load |
| R-15 | Loading screen, level travel, and return to menu with a client connected |

Also do these project-wide static audits and record the result of each:
- **Tag audit:** every gameplay tag in C++, declared or not, and any duplicates.
- **Log-category audit:** each framework has its own category, and nothing logs at `Log` level every frame.
- **Authority audit:** every `Server` RPC and every function that mutates shared state, listed with its guard. Mark each guarded, unguarded, or unclear.
- **Save-participant audit:** every framework with persistent state, and whether it has a participant, a version, and a place in the restore order.
- **Dependency graph:** which framework includes or calls which. Report cycles.
- **Class-table audit:** compare the actual GameMode / GameState / PlayerState / PlayerController / Character setup with the B19 guide.

---

## 7. Session S9: consolidation

1. Merge all session findings into `SimTestReports/SUMMARY.md`. Remove duplicates (same root cause, different symptoms: keep one finding and list the symptoms).
2. Rank. For each finding give a **risk score** = severity (S1=4, S2=3, S3=2) x likelihood (Likely=3, Possible=2, Rare=1), and list the top 25 by score. Break ties by confidence (Confirmed, then Code-proven, then Suspected).
3. Group the top findings by **root cause pattern** (for example "client RPC without validation", "state saved but not restored", "pointer outlives owner"). A pattern that appears in many frameworks is more valuable to fix than any single bug. Count occurrences.
4. List **cross-cutting risks**: things no single framework owns (restore order, startup order, shared clock, tag registry).
5. List **what you could not test** and what would be needed (a test map, input driving, a second machine, data assets that were missing).
6. Finish with the **coverage ledger** and an honest statement of confidence: what fraction of the code you actually read, what fraction you ran.

---

## 8. Known table

Keep one table across all sessions, `SimTestReports/KNOWN.md`: items the guides already list as not done, temporary, deviating, or failing. Columns: Guide, Section, Item, Does the code match what the guide says? (Yes / Worse / Better). Only "Worse" becomes a finding.

---

## 9. Final deliverables (check before you finish)

- [ ] `SimTestReports/00_BASELINE.md` (capabilities, Editor and Game build results and warnings, test baseline with the expected-versus-found count and the test classification, base commit)
- [ ] `SimTestReports/BASE_COMMIT.txt` (one line: the commit this run started from)
- [ ] `SimTestReports/DRIVERS.md` (every console command, with which ones were proven to run)
- [ ] `SimTestReports/LEDGER.md` (every session, status, skipped items)
- [ ] `SimTestReports/S1_...` to `S8_..._FINDINGS.md`
- [ ] `SimTestReports/KNOWN.md`
- [ ] `SimTestReports/SUMMARY.md` (top 25, patterns, cross-cutting risks, not-tested list)
- [ ] `SimTestReports/runs/` (logs that back every `Confirmed` finding)
- [ ] The branch or copy used, and a confirmation that nothing under `Source/`, `Config/`, `Content/` was changed: with git, `git diff --stat` and `git status` show none (the report folder is excluded, so it does not show); without git, `MANIFEST_START.txt` and `MANIFEST_END.txt` are identical
- [ ] Saves restored from backup
- [ ] `SimTestReports/` is still in place and untouched after you finish (the optimization run needs `SUMMARY.md` and `BASE_COMMIT.txt` from it)

**Tell the user at the end, in plain words:** how many findings per severity, the five most dangerous ones, what you could not test, and how long a full re-run would take.
