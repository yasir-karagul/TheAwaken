# Dev Tools & Testing Framework: Implementation Guide

> **AMENDED Dec 2026 for the field tablet.** New dev commands and tests from other guides join the milestone table (5.2): `Session.ResetLink` (B20 Step 21) is added to M4. The tablet's own tests `Awaken.UI.TabletPages` and `Awaken.UI.TabletVariants` live in Doc B17 v5 (test table, tests 9 and 9b), and the family and tier data checks run inside `Awaken.Build.Validate` (Doc B01 BU3.5). `Awaken.UI.StartAgainWhileDowned` and the Start Again two-player check are retired (Start Again is removed from the UI). B22's own rules do not change.

Nov 26, 2026 · @silver

Build the B22 toolbox in nine phases: module and build guard, logging, command core, debug views, starter commands, test framework, two-player rig, scenarios and dev menu, then rollout to every framework. Each phase ends with a check you can run. Section references in brackets, such as (B22 3.2), point to Doc B22 in the Framework v14 pack.

## Fix pass 2026-12: read before the steps

This section was added by the fix pass of 2026-12 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**.

| Where (class / file) | What is different now | From |
|---|---|---|
| `AwakenDevCommands.h/.cpp` (new) | Phase 3 command core: `FAwakenDevCommands::registerCommand` (once, at module load), scopes Local, Host, HostWithTarget, the five-step route. A Host command typed on a client goes to the host through `AAwakenPlayerController::serverRunDevCommand` (Server, Reliable) and is run only for the host's own player; otherwise `Dev.FailReason.NotAuthority` is logged. `player=` is resolved for HostWithTarget. | K62 |
| `AwakenDevSubsystem.h/.cpp` (were empty) | `UAwakenDevSubsystem` keeps the active network profile; `UAwakenDevSettings` (Project Settings, Awaken Dev Tools) holds `DT_DevNetProfiles` (row `FS_DevNetProfile`). | K62 |
| Commands | `Awaken.Net.Emulate <Off, a row, or lag= variance= loss= order= dup=>` (Local, this machine's net drivers) and `Awaken.Dev.Ping` (Host, the 3.8 smoke test). | K62 |
| `02Tags/T_DevToolsTestingFramework` (new) | `Dev.FailReason.NotAuthority`, `UnknownPlayer`, `BadArgument`, `UnknownCommand`. | K62 |
| `Tests/DevCommandTests.cpp` (new) | `Awaken.Dev.Router`, `Awaken.Dev.NetEmulateArguments`. | SIM-TEST-003 |


## Overview

Doc B22 defines the tools the team uses to build and check *The Awaken*: console commands, debug views, log categories, automated tests, and a rule that every feature is tried with two players. None of it is part of the game the player receives.

A survival game has days of play inside it, so nobody can check a change by playing for hours. These tools let the team jump to a situation, see what the systems are thinking, read what they did, and have the computer repeat the important checks after every change (B22 0.1).

**What you will have at the end**

- `UAwakenCheatManager` on every PlayerController and one cheat extension per framework, compiled only in non-shipping builds
- `UAwakenDevSubsystem` on every machine, holding the debug-view switches and the network emulation profile
- One `LogAwaken…` category per framework, declared in that framework's own module (a folder in the game module, under this guide's assumption)
- Automated tests in three tiers, at least three per framework, kept next to the code they check
- A listen-server-plus-client test rig with named network profiles (Good, Typical, Bad)
- `DT_DevNetProfiles`, `DT_DevScenarios` (optional), `WBP_DevMenu` (development builds only) and one command-line script that runs every test

**Where the work stops.** B22 owns the rules and the lists. Each owning framework implements the commands, debug views and tests that touch its own data; B22 never edits another framework's data and adds no gameplay rule. It also does not own the save format (Doc R13), the performance budget (set after the grey-box test of decision D1), or anti-cheat (the project has none) (B22 0.3).

**Decision status.** Everything in B22 is PROPOSED unless marked designer-confirmed. Questions 99 to 104 are all approved as recommended: no dev code in the shipping build, no flag on saves (a log line only), only the host runs commands that change the world, a Steam-class test machine (8 GB video memory, 16 GB memory, RTX 3060-class card), an on-screen dev menu, and one command on the development PC for now, with a separate build machine only if the team grows (B22 9).

## Before you start

Six things must be in place before step 1.1, and five gaps in the spec need a decision or a stand-in. Tick the list as you go.

- [ ] **Project:** Unreal Engine 5.8, one game module with a folder per framework (an assumption; see step 1.3) and the folder layout of Doc02 20.3
- [ ] **Style:** Doc02 section 20 applies to every code sample (camelCase names, `E_`, `FS_`, `UBPI_`, `FD_` and `T_` prefixes, `){` braces). Run the checklist of Doc02 20.7 before you deliver
- [ ] **Rules:** Doc02 section 19 (one carrier per shared state, local messages, stable ids, one clock, GrantOrDrop, the host validates everything)
- [ ] **Class placement:** Doc B19 puts `UAwakenCheatManager` on each PlayerController and `UAwakenDevSubsystem` on every machine as a world subsystem, both non-shipping only
- [ ] **Test machine:** a Steam-class PC with 8 GB video memory, 16 GB memory and an RTX 3060-class card (question 102)
- [ ] **Name check:** B22 asks that every new name is checked for collisions at implementation time

B22 cites four files that are not in the pack: the Game Design Source, the Unresolved Items Index, the Pending Designer Questions note and the Implementation Review (Part F). You do not need them to build. You do need the Index, because every PROPOSED name this guide adds must be logged there (Doc00 2.6 and 7.3).

**Gaps in the spec**

| Gap | Why it matters | What this guide does |
| --- | --- | --- |
| Four firearm test rows (R03 Firearm shot, R03 Firearm reload and rounds, B12 Gunshot noise, R02 No firearm recipe) sit in the log-category table of 3.6, with a tier in the log-category column and no checks | The tests have no pass criteria and are in the wrong table | Step 6.8 writes them from the owning documents and flags the spec for a fix |
| Tests Spoiled food and Unclean water need a fixed random seed (S7-F19), but 3.4 has no command for it | Without it the illness outcome is not repeatable | Step 5.5 adds `Awaken.Dev.SetSeed` as a PROPOSED name |
| No reason tag exists for refusals the router itself raises, such as a client typing a Host command. 3.6 says every refusal logs the tag the UI would use | The test cannot read a reason that does not exist | Step 3.6 proposes a `Dev.FailReason.*` root. Refusals that an owner raises keep the owner's tag |
| Console names contain dots (`Awaken.Time.Set`), which a C++ function name cannot | A cheat manager Exec function cannot carry the names B22 fixes | Step 3.2 registers each name as a console command that calls the owner's extension |

The fifth gap is in the milestone list: the M2 gate names a carry interrupts test that 3.7 does not contain. It is covered under Milestone gates.

## Implementation steps

Each phase has numbered steps and a Done when check. Phases run in order, with two exceptions: phase 4 needs only phase 1, so a second person can build it beside phases 2 and 3, and phase 6 can start after phase 1 but its functional and multiplayer tiers need phases 3 and 7.

&#91;embedded content: build order · 9 phases, 10 dependencies\]

Unit tests (tier 1) can start once phase 1 is done, functional tests need phase 3, and multiplayer tests need phase 7.

### Phase 1. Prepare

**1.1 Settle the engine classes.** B22 leaves the exact classes to you (B22 9) and fixes only names, owners and rules. Write a one-page note that picks five things: how a cheat extension attaches to `UAwakenCheatManager` (the engine has `UCheatManagerExtension` in `GameFramework/CheatManager.h`; read the 5.8 source for how one is added and found), the Gameplay Debugger category class for per-actor views, the automation spec style for tier 1, the functional test actor for tier 2, and the world-aware console command form for step 3.2.

**1.2 Check names for collisions.** Search the project and the engine for `UAwakenCheatManager`, `UAwakenCheatExtension`, `UAwakenDevSubsystem`, the `Awaken.` console prefix, the 39 `LogAwaken…` categories of 3.6, `DT_DevNetProfiles`, `DT_DevScenarios` and `WBP_DevMenu`. Write each clash and its new name in the note.

**1.3 Create the dev folder and the build guard.** This guide assumes one game module with a folder per framework, because Doc02 20.3 lays out `Public/<Framework>/`. Shared dev code then goes in a `DevToolsFramework` folder of that module. If the project uses separate modules per framework, add one more module for the shared dev code and read "the framework's folder" in steps 2.2, 5.1 and 6.1 as that framework's module. In one header define a project macro, `AWAKEN_WITH_DEV_TOOLS`, that is true unless the build is Shipping, and wrap every dev file in it. That includes Unreal's Test configuration, which B22 3.1 does not list; Test builds never reach players. The engine's own `UE_WITH_CHEAT_MANAGER` and `WITH_DEV_AUTOMATION_TESTS` guard their own areas; confirm both names in 5.8. One macro lets you check the rule "the shipping build holds no cheat code" (3.1) with one build and one search. A macro cannot wrap data, so dev content has its own route out of Shipping (step 8.5).

**1.4 Lay out the files** as Doc02 20.3 requires. Headers go under `Public/`, sources under `Private/`, in the same tree.

| Path | Holds |
| --- | --- |
| `DevToolsFramework/00Enums/E_DevToolsFramework.h` | `E_DevCommandScope`: Local, Host, HostWithTarget |
| `DevToolsFramework/01Structs/S_DevToolsFramework.h` | `FS_DevCommandContext`, `FS_DevNetProfileRow`, `FS_DevScenarioRow` |
| `DevToolsFramework/02Tags/T_DevToolsFramework.h` and `.cpp` | `Dev.FailReason.*` tag variables (step 3.6, PROPOSED) |
| `DevToolsFramework/03Interfaces`, `04Delegates` | Empty: B22 defines no interface, delegate or message (B22 5) |
| `DevToolsFramework/AwakenDevLog.h` | `LogAwakenDev` and the logging helper (phase 2) |
| `DevToolsFramework/AwakenCheatManager.h` | `UAwakenCheatManager` (phase 3) |
| `DevToolsFramework/AwakenCheatExtension.h` | `UAwakenCheatExtension`, the base of every per-framework extension (phase 3) |
| `DevToolsFramework/AwakenDevSubsystem.h` | `UAwakenDevSubsystem` (phase 4) |
| `Content/Dev/` | `DT_DevNetProfiles`, `DT_DevScenarios` (optional), `WBP_DevMenu` and the dev screen registry (phases 7 and 8) |
| `Content/Tests/` | One small map per functional test, plus the grey-box performance map (phase 6) |

**Done when:** the note exists, the name check is clean, and the module builds in the Editor and Development targets and in a Shipping target with the macro false.

### Phase 2. Logging

Logging comes before commands because every command must write one line saying what happened (3.2).

**2.1 Declare `LogAwakenDev`.** This is B22's own category (3.6). Declare it in `AwakenDevLog.h` and define it in one source file.

**2.2 Give every framework the pattern.** Each framework declares one category in its own framework folder, named `LogAwaken` plus its topic. The full list of 39 is in 3.6. B11 and B18 share `LogAwakenInteraction`, and B21 has two: `LogAwakenCosmetic` and `LogAwakenEnvironment`. B22 does not declare the owners' categories. Hand each owner its name, the header pattern and the helper from step 2.3.

**2.3 Write the logging helper.** One macro or function that puts two things on every line: the role of the machine and, where it applies, the stable id of the thing (Doc02 19.3). Take the role from the net mode of a world that the caller passes in, so the helper takes a world context: standalone is Offline, listen server is Host, client is Client. A call with no world context logs the role as Unknown. With two players in one editor session both machines write to one file, so the role is the only way to tell the lines apart (3.6).

**2.4 Apply the level rules** (3.6):

- Error: a contract was broken and the game cannot go on correctly
- Warning: something unexpected that the game recovered from, such as a refused request that should not have been sent
- Log: a state change a person would want to read, such as a save written or a zone cleared
- Verbose: anything that repeats. Nothing that happens on a tick is above Verbose

**2.5 Log refusals by reason tag.** A refusal logs the same reason tag the UI would use (3.6), so a test can read it. Give the helper a call that takes a gameplay tag and writes it in a fixed field, for example `reason=Time.FailReason.WindowClosed`.

**2.6 Set up the Shipping log.** Shipping keeps Warning and Error only, written to the player's log file for bug reports (3.6). Unreal normally strips logging from Shipping builds. To keep it, set `bUseLoggingInShipping` in the game's target file and choose the compile-time verbosity per configuration, Warning for Shipping only, so Editor, Development and Test builds keep every level. Confirm both names in 5.8. Player-facing text is never taken from a log line, and logs are not localized (Doc R10).

**Done when:** `LogAwakenDev` prints a line with the right role offline, on a listen-server host and on a client; the console command `Log LogAwakenDev Verbose` raises its verbosity; a Shipping build writes Warning and Error lines to the log file and nothing below them.

### Phase 3. Command core

**3.1 Create `UAwakenCheatManager`.** Subclass the engine's `UCheatManager`. Each PlayerController creates it only when `AWAKEN_WITH_DEV_TOOLS` is true (B19 3.4), and it holds no game state (B22 4). Set the controller's cheat class to it and make sure a manager exists on the host and on every client. The engine may create one only on demand, so confirm in 5.8 and call the engine's cheat-enabling function from the controller if needed.

**3.2 Register dotted console names once.** A C++ function name cannot contain dots, so register each command as an engine console command named `Awaken.<Domain>.<Verb>`. Use the form of console command that receives the world of the console that typed it (confirm the exact form in 5.8), and register all commands once, when the module starts, not when an extension is attached to a controller. A one-process editor session runs the host and the client in the same process with one console registry, so a registration per controller would collide, and removing one would delete the command for the other window. The command finds that world's local controller, then its cheat manager, which finds the owning extension. Do not use Exec functions for the public names, and never add a short alias in game code: aliases are a personal setting of each team member (3.2). A framework registers its own commands in its own startup code, so a framework that is removed or rewritten takes its commands with it (B22 2).

**3.3 Tag each command with where it runs.** Store a scope from `E_DevCommandScope` with every registered command, matching the "Where it runs" column of 3.4:

- Local: reads, drawing, `Language.Set` and `Net.Emulate`. It changes only this machine and never leaves it
- Host: changes the world and runs on the host
- HostWithTarget: runs on the host and takes an optional `player=<name or number>`

The same record gives the dev menu its button list in phase 8.

**3.4 Route every command** through the five steps of 3.3: type, route, check, run, report.

- Local commands run where they are typed
- Offline and on the host, a Host command goes straight to the check
- On a client, a Host command is sent as one reliable call to the host. A cheat manager is not an actor and cannot own a remote call, so put the call on the PlayerController and keep the logic in the manager. Confirm this in 5.8
- The host accepts the command only when the sender is the host's own player and the build allows it (3.2, question 101). Otherwise it logs a refusal

A client's Host command therefore always ends in a refusal, and the check is the host's log line with the refusal tag. B22 section 6 allows one on-screen line back to the client (3.3 step 5) but does not say how it travels. Confirm that with the spec owner, and until then have the client print its own local line when it forwards the command. This is a reading of 3.2, 3.3 and section 6.

**3.5 Resolve the target.** For HostWithTarget commands, read the optional `player=` argument and match it against the connected players (the engine's PlayerArray, Doc B20). With no argument the target is the sender. A name or number that matches no one is refused. Point at things by stable id or by the thing under the cursor, never by object name (Doc02 19.3, 3.2).

**3.6 Report and refuse.** Every command writes one line to its framework's log category with the result and, when refused, the reason (3.2, 3.3 step 5). A command with nothing to do says so. It may also print one line on screen on the machine that typed it. For refusals the router itself raises, add a `Dev.FailReason.*` root with `NotAuthority`, `UnknownPlayer` and `BadArgument` (PROPOSED). The registry already uses `Time.FailReason.NotAuthority` and `GameFlow.FailReason.NotAuthority` for the same meaning, so use that wording instead of a third one. Declare the variables as `T_Dev_FailReason_NotAuthority` and so on (Doc02 20.2) and add the root to the Tag Registry (Doc02 section 2). A refusal an owner raises, such as a time move backward, keeps the owner's own tag.

**3.7 Build the base class for extensions.** `UAwakenCheatExtension` gives each owner helpers to report, to refuse, to resolve the target and to check that the command may run here. It also carries the rules every command follows (3.2):

- Go through the owner's public function; never edit its data
- Never save as a side effect
- Use stable ids
- Be safe to repeat, except commands that add things (give, spawn), which say so
- Take every tuning value from data
- Break a rule on purpose, never change it: god mode takes no damage but leaves the Peaceful health floor alone

**3.8 Smoke-test with a throwaway extension.** In the test module, register one Local and one Host command that only write a log line. Run both offline, on a listen-server host and on a client. Do this once with both windows in one editor process and once with the client in its own process, because commands and switches behave differently in the two setups (step 7.1).

**Done when:** the Host command logs a result offline and on the host; on a client it is refused with `Dev.FailReason.NotAuthority` and the host log shows the refusal tag; the Local command never leaves the client; and a search of a Shipping build for the `Awaken.` console names finds none.

### Phase 4. Debug views

**4.1 Create `UAwakenDevSubsystem`.** A world subsystem that exists on every machine in non-shipping builds (B19 3.6). It keeps the on/off flag of each debug view and the active network emulation profile for its own world, and it draws nothing itself (B22 4). Keeping them per world matters because in a one-process editor session the host and the client are two worlds in one process.

**4.2 Declare one switch per view.** Each view is switched by `Awaken.Debug.<Name>` set to 0 or 1 (3.5). B22 calls it a console variable, but console variables are shared by the whole process, so a plain variable would switch the view in every window of a one-process editor session. Register the 15 names once at startup in the world-aware form of step 3.2, and have each call set the flag in the `UAwakenDevSubsystem` of the world that ran it. The typed form stays the same. The owner of the data draws the view. Names and owners are in 3.5.

**4.3 Draw only while the switch is on.** A view costs nothing when it is off (3.5). Add the draw when the world's flag changes to 1 and remove it when it changes to 0. The subsystem raises that change for its own world, so the callback has a world to work with and nothing checks every frame (Doc00 2.4).

**4.4 Draw locally, never replicate.** A view draws on the machine that switched it on, in lines, shapes and short text. Some data exists only on the server, such as the support graph on a client. When it is missing, the view says so on screen. It does not ask the server for it (3.5, B22 6).

**4.5 Choose the engine route.** The per-actor views (Perception, Zones, Interaction) may use the engine's Gameplay Debugger, because it already draws a selected actor. The other views can be drawn by the owner directly. The design fixes only the names, the owner and the local-only rule (3.5).

**4.6 Build the views in milestone order.** This order is a reading of what each milestone's manual check needs (3.9), not a rule of B22.

| Milestone | Views to have ready |
| --- | --- |
| M1 Walk around | Time, Net, Interaction |
| M2 Gather, craft, build | Support, Carry, Triggers |
| M3 Survive and fight | Perception, Navigation, Zones, Spawn, Abilities, Stats |
| M4 Together and death | Checkpoints |
| M5 Presentation | Water |
| Grey-box performance test | Streaming |

**Done when:** the console lists all 15 switches; a switch changes only the world that ran it, checked with the client in its own process as well as in one process; a view with its switch at 0 draws nothing; a view of server-only data on a client says so and sends no request.

### Phase 5. Starter commands

**5.1 One extension per owning framework.** Each owner adds one extension class in its own framework folder, compiled only when `AWAKEN_WITH_DEV_TOOLS` is true. It registers that framework's commands from 3.4 and implements each one by calling the owner's public functions. B22 lists the names so all guides agree. The owner may add arguments and further commands in its own guide (3.4).

**5.2 Build the commands in milestone order.** Names are shown without the `Awaken.` prefix. The order is a reading of the tests and manual checks of 3.9.

| Milestone | Commands | Owners |
| --- | --- | --- |
| M1 Walk around | Time.Set, Time.SetDay, Time.SetSeason, Item.Give, Item.SpawnLoose, Item.ClearBag, Difficulty.Set, Player.Teleport, Save.WriteNow, Save.RoundTrip, Net.Emulate (phase 7) | R12, R01, B13, R07, R13, B06, B20 |
| M2 Gather, craft, build | Build.CompleteBlueprint, Build.Collapse, Unlock.All, Unlock.Grant, Story.SetPart | B01, R06, B15 |
| M3 Survive and fight | Time.SkipToMorning, Weather.Set, Player.God, Player.SetMeter, Player.SetStamina, Player.Heal, Player.Kill, Player.Down, Action.Grant, Action.Activate, Action.Cancel, Action.List, Stats.Dump, AI.KillZone, AI.Spawn, AI.Regarrison, AI.Freeze | R12, B14, R08, R03, R07, R04, B12, R14 |
| M4 Together and death | Death.Force, Bag.DropHere, Bag.SetBagless, Session.SimulateLeave, Session.SimulateJoin (phase 7), Session.ResetLink | B02, R01, B20 |
| M5 Presentation | Language.Set, Language.Pseudo, Cosmetic.Fire, Scene.Play, Loading.Show | R10, B21, R17, B16 |

**5.3 Enforce the approved rules.** These are the designer-approved notes under 3.4 (Index A112):

- Time commands only move the clock forward. `Time.Set` means the next time of day that matches and may cross midnight. `Time.SetDay` and `Time.SetSeason` are refused with a log line when the target is earlier than now. A Snowy flag outside Winter is refused
- An accepted time command counts as a time skip, so meters do not tick for the skipped hours. It does not charge the fixed sleep cost (Doc R12 3.6)
- `Item.Give` grants through GrantOrDrop, so a full bag drops the item (Doc02 19.5)
- `Item.ClearBag` keeps the Axe and the map. `Bag.SetBagless` drops the bag the normal way, by the valid-spot rule
- `Save.WriteNow` and `Save.RoundTrip` write the active slot through the save queue and respect the save gates. A refusal prints its reason. They are the only commands that save
- `Player.Teleport` refuses water, lava and places outside the world, with a log line
- `Action.Activate` on a held ability keeps it active until `Action.Cancel`, because a command cannot send the input release

**5.4 Add the most-likely-to-break situation.** Every framework guide must carry at least one command that puts the framework in the situation most likely to break, such as a full bag, a cleared base or a night in winter (3.10). A night in winter takes two commands in one order: set the season to Winter (with the Snowy flag if the Snowy block is wanted), then set the time to night. The order matters because time only moves forward.

**5.5 Add the fixed-seed switch (PROPOSED).** The starter tests Spoiled food and Unclean water need the same illness outcome on every run (S7-F19), but 3.4 has no command for it. Add `Awaken.Dev.SetSeed value` with scope Host. To keep the dependency one way, the command calls a public `setRandomSeed(value)` that each owner of a chance roll exposes. Confirm which owners roll the illness chance; the two tests name R01 and B14. Log the new name in the Index.

**Done when:** this repeats for each milestone. Its commands exist before its manual check. Each runs offline and on the host, writes one line to its owner's log category, and is refused with the right reason when typed on a client. The refusals and forward-only rules of 5.3 are each checked by hand or by a test.

### Phase 6. Test framework

**6.1 Keep tests next to the code.** Each framework owns its tests and keeps them in its own framework folder, wrapped in `WITH_DEV_AUTOMATION_TESTS` (3.7; confirm the macro name in 5.8). Test maps live in the content `Tests` folder: one small map per functional test, plus the grey-box performance map (B22 4). Test maps and scenarios are content and never part of a player save (B22 7).

**6.2 Name tests by tier.** Automation tests are named by a dotted path, and the command line can run a whole prefix. Use `Awaken.Unit.<Framework>.<Test>`, `Awaken.Functional.<Framework>.<Test>` and `Awaken.Multiplayer.<Framework>.<Test>`, so one prefix runs one tier. This naming is a suggestion; B22 does not set it.

**6.3 Tier 1: unit tests.** Pure logic, numbers in and numbers out, no world. They run in seconds on every change, from the editor or the command line (3.7). Use them for support-graph math, damage order, reserve and consume, time arithmetic, and key and id building.

**6.4 Tier 2: functional tests.** A test map with a few actors that runs one situation and checks the result, in under a minute each, from the command line (3.7). Use them for a save round trip, a respawn, a time skip, a guard spawn and a trigger volume firing. Start every test from a fresh world, because time only moves forward and a test cannot rewind one.

**6.5 Tier 3: multiplayer tests.** The same functional tests run as a listen server plus one or more clients (3.8). They run at each milestone and before any change to replication, and they cover everything that has a Networking section. The harness is built in phase 7.

**6.6 Run the data checks in the same pass.** Five starter checks test data, not behavior: Blueprint materials obtainable (B01), Slot data check (R01), Key validator (R10), and two B01 checks added by the A103 amendment of B22. The first of those says a recipe ingredient and the manual cost of a piece may not name an item with a carry cost (Doc B07 3.1). The second says every first step of a blueprint passes the ground and support test of Doc B01 3.9 on its own. Register all five as tier 1 tests so one command runs them with the rest. B22 gives no tier for the two new checks, so tier 1 is this guide's suggestion. They sit beside the build-time data check of Doc02 19.8.

**6.7 Write the command-line runner.** B22 asks for one script that runs every test (B22 10), and question 104 approved one command on the development PC for now, with a separate build machine only if the team grows. This guide reads that as this script. Launch the Development editor in command-line mode with `-ExecCmds="Automation RunTest Awaken.Unit;Quit"`, then repeat for `Awaken.Functional` and `Awaken.Multiplayer`, and send results to a folder with `-ReportExportPath`. Have the script read the report and exit with an error code when a test fails. After a crash, `-ResumeRunTest` continues from the first test not run. Flags such as `-unattended` and `-nullrhi` are commonly added for headless runs, but a test that needs rendering cannot use `-nullrhi`. Confirm all flags in 5.8.

**6.8 Write the four firearm tests.** The Index A116 rows R03 Firearm shot, R03 Firearm reload and rounds, B12 Gunshot noise and R02 No firearm recipe sit in the log-category table of 3.6, each with a lone `1` and no checks. Read the `1` as the tier, then check it against 3.7, where tier 1 means no world. Write each test from its owning document and report the misplaced rows to the spec owner.

| Test | Tier | Check | Source |
| --- | --- | --- | --- |
| R03 Firearm shot | 1 | One press fires one shot and spends one loaded round. There is no auto-fire | Doc R03 3.4a |
| R03 Firearm reload and rounds | 1 | With no loaded rounds a firearm cannot fire until it is reloaded. The loaded count lives on the item instance (the name LoadedRounds is PROPOSED) | Doc R03 3.4a |
| B12 Gunshot noise | 1 and 2 | Tier 1: a shot builds one hearing stimulus record at the shooter, with the shooter as instigator, as one entry of the data list of player noises. Tier 2: B12's perception receives it in a test map | Doc R03 3.4a, Doc B12 amendment A116 |
| R02 No firearm recipe | 1 | No recipe produces a firearm, no blueprint unlocks one and a firearm has no upgrade recipe | Doc R02 amendment A116 |

**6.9 Meet the minimum for every framework.** A framework guide must ask for at least three automated tests, not all of one kind. A good set is one test of the normal case, one of a refusal or an edge, and one of save and restore or of replication, whichever the framework has (3.7). Start from the 58 starter tests of 3.7: 25 are tier 1, 22 are tier 2 and 11 are tier 3. Add what B22 gives outside that table: the four firearm tests of step 6.8, the two new data checks of step 6.6, and two PROPOSED transport tests from the A103 amendment (Doc B09 3.6). The transport tests are a packet and a rider in opposite directions on a two-way line, where the second is refused and the line is free again after arrival, and a rider at zero health ending the ride (HealthZero). That makes 66 starter tests in all. B22 gives no tier for the transport tests; tier 2 is the natural fit. If a test and its document disagree, check the document first and report the disagreement; never settle it silently in the test. One row, Bag page 3D cost, is a measured task with no pass mark until the budgets are set (phase 9).

**Done when:** one command on the development PC runs tiers 1 and 2 and writes a report, and exits with an error code when a test fails; the M1 starter tests pass (Clock arithmetic, Difficulty query, Reserve and consume); the four firearm tests have written checks.

### Phase 7. Two-player rig

**7.1 Set up the editor rig.** In the editor's Play settings choose Play As Listen Server with two players. The host is player one and the client is player two (3.8). From the first milestone every feature is run this way, and a feature is not finished until it has been seen working on the client, not only on the host. By default the editor runs all windows in one process, and console variables and commands are shared by the whole process. Run the checks that need a truly separate machine (debug view switches, `Awaken.Net.Emulate`, a command that must stay local) with the client in its own process. The Play settings have an option for that; confirm its name in 5.8.

**7.2 Add the offline and many-player runs.** Run every feature once in plain offline play too, because single player is the main way the game is played. Features that depend on how many players there are (the sleep counter n of N, guard and population counts, the 8-player limit of Doc B20) run with a listen server plus two clients, and once per milestone with all 8 players (3.8). The frequency of the 8-player run is data the team may change (B22 9).

**7.3 Build the network profiles.** Create `DT_DevNetProfiles`, a data table in non-shipping content with rows Good, Typical and Bad. The numbers are data and the team chooses them (B22 9). `Awaken.Net.Emulate profile` (scope Local) reads a row and applies it to this machine only, and `UAwakenDevSubsystem` remembers the active profile. The engine's emulation settings include `NetEmulation.PktLag`, `PktLoss`, `PktLagVariance`, `PktOrder` and `PktDup`, and the editor has an option that enables emulation. The engine page does not say whether emulation applies to a listen-server session inside one editor, so test that, and whether it affects only the window that ran it, in the first hour. If it does not, run two Development-build processes for the Bad profile.

**7.4 Add simulated join and leave.** `Awaken.Session.SimulateLeave playerIdx` and `Awaken.Session.SimulateJoin` (owner B20, scope Host) drop or admit a test player, so cleanup and join can be checked without a second machine (Doc B20 3.6 and 3.8). A simulated leave must raise `Session.PlayerLeft`, which triggers cleanup in every listed framework, and the host must keep the player's live Character state for the hold time (3.8).

**7.5 Build the multiplayer test harness.** A tier 3 test starts a listen server and one or more clients, runs the situation on the host, and checks the result on the host and on each client (3.7). The editor's Play settings (net mode and number of clients) are the likely route. I did not find a ready-made engine switch for "run this test with N clients", so confirm in 5.8 or launch separate processes.

**7.6 Write the six multiplayer cases** (3.8) as procedures someone else can follow:

| Case | What to check |
| --- | --- |
| Late join | A player who joins a world already in progress sees the same clock, weather, placed structures, cleared zones, lit fires and unlocks as everyone, without needing any past cosmetic event |
| Client leaves | The cleanup from `Session.PlayerLeft` runs in every listed framework, and the host keeps the player's live Character state for the hold time |
| Host leaves | The handover copies the World save and every Character save to the new host, and the session continues |
| Death of a client | The right checkpoint is chosen, the bag stays, the guards appear for the right number, and the client sees the same |
| Client edge | A client that does something the server refuses (a full bag, a locked object, too far) sees no wrong state afterwards |
| Cosmetic only | A missed cosmetic event changes nothing but a sound or a spark |

**Done when:** two windows run a host and a client; `Awaken.Net.Emulate Bad` changes only the machine that ran it; a simulated leave and join trigger B20's cleanup; and each of the six cases has a written procedure.

### Phase 8. Scenarios and dev menu

The scenario table is optional in B22 4. The dev menu was approved as recommended (question 103).

**8.1 Build `DT_DevScenarios`** (optional). A data table in non-shipping content. Each row is a named starting situation and holds a list of commands run in order, for example a cleared base at night in winter (B22 4). Functional tests and the dev menu both use it. Store each row as `FS_DevScenarioRow` with a `scenarioName` and a list of command strings.

**8.2 Run a scenario through the command path.** Send each command of a row through the same path as a typed command (phase 3), so every check and refusal still applies. Stop at the first refusal and log which row and command stopped it. Put time commands first and in forward order, and run scenarios in a fresh world, because time only moves forward and a scenario cannot rewind one.

**8.3 Build `WBP_DevMenu`.** A Common UI screen for development builds only (B22 4). It shows a button for each common command and each scenario, and it only calls commands (question 103). It exists so the designer, who is not a programmer, can check a change without typing. Build its button list from the command records of step 3.3 and from `DT_DevScenarios`, so a new command or scenario appears with no UI work.

**8.4 Register the screen.** Doc B17 registers every screen by a tag in `DA_UIScreenRegistry` (B17 3.14), and that asset ships with the game. A row in a data asset cannot be wrapped in a macro, and a soft reference from that row to `WBP_DevMenu` can pull the widget into the cook. So do not add the dev screen to the shipped registry. Put it in a second asset, a dev screen registry in `Content/Dev`, that the UI manager merges in under `AWAKEN_WITH_DEV_TOOLS`, or register the screen from code under the macro. The tag is `UI.Screen.DevMenu` (PROPOSED). It sits under B17's `UI.Screen.*` root, so name B17 as the owner of that root when you log it. The Screen stack is the suggested layer, because the menu needs a cursor and takes input. Set the screen's flag "allowed while Downed or Restrained" to true. An entry whose flag is false closes when the player becomes Downed, and a tester must be able to press `Player.Down` and then undo it. Open the menu with a key bound through Enhanced Input (decision D7); the key is your choice.

**8.5 Keep it out of Shipping.** The dev menu, its registry and the test maps must not be cooked into a Shipping build, while B22 3.1 says packaged Development builds keep them. The packaging setting for directories that are never cooked is likely project-wide, so it would strip them from Development builds too. Find a route that applies to Shipping only, for example keeping `Content/Dev` and `Content/Tests` in a content plugin that only non-Shipping targets enable, and confirm in 5.8 what the cook honors. Treat this as an open question until it is checked (see Risks). Wrap the code side in the dev macro.

**Done when:** the designer can press a button for each common command; a scenario row runs to its end or stops with the refusal; the menu stays open when the tester downs themselves; and a Shipping package contains neither `WBP_DevMenu` nor any test map, while a packaged Development build contains both.

### Phase 9. Rollout

**9.1 Put the closing section into the guide format.** Every framework guide ends with a section titled Dev Tools and Testing (3.10). The guide format itself is Part F.2 of the Implementation Review, which is not in the pack. The section holds six parts:

| Part | What the guide must state |
| --- | --- |
| Commands | The framework's commands, named by 3.2, with arguments and what each does. At least one command that puts the framework in the situation most likely to break |
| Debug view | The `Awaken.Debug` view the framework draws, or the statement that it has none and why |
| Log category | The category from 3.6, and at least one Log-level line for each state change the framework makes |
| Automated tests | At least three tests (3.7), each with its tier, what it sets up and what it checks, and at least one that is not tier 1 |
| Two-player check | The steps of the manual check on a listen server plus one client, and what the client must see |
| Done when | The commands run, the tests pass, and the two-player check has been done |

**9.2 Make it a delivery gate.** Each owner names its commands and log category in its own guide; B22 changes no other framework document (B22 9). A guide that lacks the section, or whose code fails the checklist of Doc02 20.7, is not delivered.

**9.3 Close milestones in order.** A milestone closes only when its automated tests pass and its manual two-player check has been done (3.9). The gates are in the next section.

**9.4 Prepare the grey-box performance test.** B22 supplies the tools; the test itself is decision D1. It is a measured task and sets no numbers now (Index A95). On the Steam-class machine, record frame time per system and these counts: placed pieces per base and per world, replicated actors, concurrent AI, loose items, corpses, active rope packets and the Niagara load. Also measure opening the bag with a full page of 3D slots drawn in one shared scene, and the same with pictures made from the same models (Index A115). Use the grey-box performance map and the Streaming view. Budgets are written from what was measured, aiming at 60 frames per second (Index A100), and checked at each milestone. The Index entry stays open until then.

**9.5 Close the paperwork.** Log every PROPOSED name this guide adds in the Index: `Dev.FailReason.*`, `Awaken.Dev.SetSeed`, `UI.Screen.DevMenu`, the test name prefixes and `AWAKEN_WITH_DEV_TOOLS` (Doc00 2.6 and 7.3). Add each new tag to the Tag Registry, naming B17 as the owner of the UI.Screen root. When B22 itself changes, edit B22, add an AMENDMENT NOTICE and keep the file name (Doc00 7.1 and 7.4). Report the misplaced firearm rows from step 6.8.

**Done when:** every framework's guide ends with the section, and milestones M1 to M5 have each closed in order.

## Milestone gates

A milestone closes only when its automated tests pass and its manual two-player check has been done (3.9).

| Milestone | Automated tests that must pass | Manual two-player check |
| --- | --- | --- |
| M1 Walk around | Clock arithmetic; difficulty query; reserve and consume; save round trip (skeleton) | Both players walk, pick up and hold items; a client joins and sees the same time; save and reload in offline play and on a listen server |
| M2 Gather, craft, build | Support graph math; carry interrupts; GrantOrDrop; trigger prerequisite | A client harvests, crafts and builds; the host sees the result; a piece collapses the same on both |
| M3 Survive and fight | Damage pipeline; time skip; guard spawn; cleared zone | Combat between a client and an enemy; PvP; sleep with the counter n of N; a weather change seen by both |
| M4 Together and death | ClassifyDeath; respawn and bag; join and leave; co-op save split | A client dies and returns; the bag is recovered; the host leaves and a client takes over; a removed and a banned player |
| M5 Presentation | Key validator; cosmetic rate and distance | Two players in two languages see the right text; effects and sounds on both; a missed effect is harmless |

**Missing test: carry interrupts.** The M2 gate names it, but 3.7 has no such row. Write it from the table of what interrupts a carry in Doc B07 3.6, and split it by tier. Tier 2, one player: events that force a drop end the carry with the reason `Interrupted` and leave a loose item. B07's A103 amendment resolves that reason and adds it to `E_EndCarryReason`. Events marked Keep leave the carry untouched. Refused actions (climb, squeeze, dialogue, bag, crafting) are refused and the item stays in hand. The rope row sends the item along the line with the reason Sent and the player does not ride. Tier 3, listen server: Downed in co-op drops the item at the player's feet, and a disconnect drops it at the last position, kept by the host. Do not assert that no row ever loses an item. The Final death row says that in single player the item is gone after the reload. The 3.6 table text still says Dropped and still labels the reason PROPOSED, which is stale; report it to the B07 owner.

## Risks and open items

| Risk or open item | Why it matters | What to do |
| --- | --- | --- |
| Engine class names are not fixed | B22 leaves the cheat extension, Gameplay Debugger, automation and remote-call choices to you. A wrong guess costs rework in phase 3 | Settle them in step 1.1 against the 5.8 source. The engine pages read for this guide are general or for 4.27 |
| Per-process editor state | Console variables and commands are shared by every window of a one-process editor session, so command registration, debug switches and network emulation can leak between host and client | Register commands once, keep per-world flags in the dev subsystem, and run locality checks with the client in its own process (steps 3.2, 4.2 and 7.1). Confirm the engine behavior in 5.8 |
| Multiplayer tooling is unverified | Network emulation may not apply inside one editor session, and no ready-made "N clients" test switch was found | Check emulation in the first hour of phase 7 and plan the harness of step 7.5. Fall back to two Development-build processes |
| Dev content must leave Shipping only | A project-wide never-cook setting would also strip packaged Development builds, and a row in the shipped screen registry can pull the dev widget into the cook | Use a separate dev screen registry and a Shipping-only exclusion route (steps 8.4 and 8.5), and confirm what the 5.8 cook honors |
| Module structure is an assumption | Doc02 does not say whether frameworks are separate modules. This guide assumes one game module with a folder per framework | Confirm it, and adjust steps 1.3, 2.2, 5.1 and 6.1 if the project uses separate modules |
| Test configuration is not covered | B22 3.1 lists only Editor, Development and Shipping | This guide treats Test like Development, with dev tools and every log level on. Confirm with the designer |
| Random outcomes are not repeatable | Spoiled food and Unclean water fail now and then | Add the seed switch (step 5.5) before writing those tests |
| Time only moves forward | A scenario or test cannot rewind the world | Start every functional test and scenario in a fresh world, and keep test maps small |
| A client's Host command always ends in a refusal | B22 does not say how the refusal line reaches the client | Check the host log line, and confirm how the client line travels (step 3.4) |
| Open numbers | Network profile numbers, the 8-player run frequency and every performance budget are undecided | Treat them as data. Set them when testing starts and after the grey-box test (step 9.4) |
| Spec defects in B22 and B07 | Misplaced firearm test rows (step 6.8), the missing carry interrupts test, B07 3.6 text that still says Dropped and PROPOSED although the A103 amendment resolves Interrupted, and four A103 tests that B22 adds in an amendment but not in its test table | Report them to the spec owners and write the stand-ins as described |
| Doc00 is reconstructed | The Constitution in this pack is marked RECONSTRUCTED and needs designer review. This guide cites its sections 2.4, 2.6, 7.1, 7.3 and 7.4 | Recheck those citations when the designer reviews it |
| Index and review are not in the pack | Index entries A86 to A117 and Part F of the Implementation Review could not be checked | Verify them against the Index before logging names (step 9.5) |

## Sources

- Doc B22 and the framework documents it cites (Doc00, Doc02, B07, B12, B17, B19, R02, R03), all from the Framework v14 pack
- [UCheatManagerExtension, Unreal Engine 4.27 API](https://docs.unrealengine.com/4.27/en-US/API/Runtime/Engine/GameFramework/UCheatManagerExtension/index.html)
- [Using Network Emulation in Unreal Engine](https://dev.epicgames.com/documentation/unreal-engine/using-network-emulation-in-unreal-engine)
- [Run Automation Tests in Unreal Engine](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine)
