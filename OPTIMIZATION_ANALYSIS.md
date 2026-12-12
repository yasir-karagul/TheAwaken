# TheAwaken: Optimization Analysis (Report Only)

**For:** a Claude Code agent (Opus, high effort) working directly on the TheAwaken project folder.
**Goal:** find where the C++ code, the network code, the character and animation code, and the shader and loading setup will cost frame time, bandwidth or hitches, and say what to change, what it would gain, and what the change would do to the rest of the code.
**Mode:** REPORT ONLY. You do not apply any fix. The user reads your report first and decides which fixes happen. A separate fix pass comes later.
**Order:** this is the **second** run. `SIMULATION_RISK_TEST.md` runs first, on its own. Never run both at the same time.
**Scope: BACKEND FIRST.** The user wants the C++ backend and the network code clean *before* any editor work. So: stages C and N get full depth. Stages A and P get the code and `Config/` part only; the asset checks go into `EDITOR_CHECKS_FOR_USER.md` as a short checklist the user will do later (do not wait for it and do not chase assets). Measure what you can set up with the project's console commands (section 2.6 and section 6). Anything that needs editor-made content you cannot reach goes into `MEASURE_REQUEST.md` for later; do not spend effort building maps or content. In the fix plan, backend batches (stage C and N) come first; batches that need the user to work in the editor are marked `NEEDS-EDITOR` and come last.

The method comes from the project's own guide (Project Guide, chapter IX, stages 1 to 4). Its loop is: **search, triage, measure, fix, re-measure.** You do search, triage and measure. You **write up** the fix and its effects. You do not do the fix or the re-measure.

> A search shows where a pattern is. Only a measurement shows whether it costs anything.

---

## 0. Rules of engagement (read first, they override everything below)

1. **Do not edit anything under `Source/`, `Config/` or `Content/`.** That includes temporary logging, stat scopes, profiling markers and "quick experiments". Your only writes are build output (`Intermediate/`, `Binaries/`, `Saved/`, and the packaged build folder) and your report files in `OptReports/` (create it at the project root), plus the one line in `.git/info/exclude` described in rule 3. To try a console variable or a flag, pass it on the command line or type it in the console. Do not write it into an `.ini`.
2. **Check the first run is finished.** `SimTestReports/SUMMARY.md` must exist. If it does not, stop and tell the user. Do not start this run in parallel with it. That is the only existence check you make there. The only files you may open in `SimTestReports/` before session O9 are `BASE_COMMIT.txt` and, if the project is not under git, `MANIFEST_START.txt` (they hold a hash and checksums, no judgements, so they cannot anchor you).
3. **Work on a branch.** Run `git status`. The simulation run excluded its report folder locally (`.git/info/exclude`), so reports do not count as changes; any other change means the tree is dirty, so stop and tell the user. Then:
   - Compare `git rev-parse HEAD` with `SimTestReports/BASE_COMMIT.txt`. Start from that **same base commit** (the simulation run changed no source). If they differ, stop and tell the user.
   - Add `OptReports/` to `.git/info/exclude` (a local file that is not tracked, so it is not a source change). Do not commit your reports.
   - Create the branch `opttest/<today's date>`.
   - If the project is not under git: copy the project folder (without `Intermediate`, `Binaries`, `Saved`, `DerivedDataCache`) to a sibling folder and work there. Before your first step write a checksum manifest of every file under `Source/`, `Config/` and `Content/` into `OptReports/MANIFEST_START.txt`, and check that it matches `SimTestReports/MANIFEST_START.txt` (same source as the first run). At the end write `MANIFEST_END.txt` and diff the two (see section 9).
   - Report which route you took.
4. **Back up save data** before any run that can write saves: copy `Saved/SaveGames` to `OptReports/_savebackup/`, and restore it at the end of each session.
5. **Evidence for every finding:** file path, line number, a short quote (max 3 lines), and the **path that reaches it** (for example `Tick -> UpdateAll -> GetAllActorsOfClass`). A hit with no reachability analysis is not a finding yet.
6. **Label how sure you are.** Never state a cost as fact unless you measured it. Use these tags:
   - **Measured:** you ran it and have numbers and the log or trace file.
   - **Code-proven:** certain from reading that the pattern runs on the hot path, and you can say what it multiplies by. The size of the cost is an estimate.
   - **Suspected:** plausible, not proven. Say what would settle it.
7. **Never invent engine behaviour.** Console commands, trace flags, property and setter names change between engine versions. Anything you have not confirmed in the UE 5.8 console or docs gets `VERIFY`, with how you checked or why you could not. Section 5.4 lists names the guide says not to trust.
8. **The guides are the spec.** The `00Notes/` guides and the promises in Appendix C say what the code should do. Code that breaks a promise is a finding, type `SPEC-DRIFT`. Say which side you think is right.
9. **Known open items are not new findings.** Read each guide's "Not done yet", "Temporary code", "Deviations" and "Test results" sections first. List what they say in `OptReports/KNOWN.md`. Report it as new only if the code is worse than the guide says.
10. **Do not judge against a budget.** The project has set no performance budgets yet (Doc B22 keeps them open until the grey-box performance test, D1). Record, rank by **relative cost and by how it scales**, and do not write pass or fail against a number. You may quote 16.6 ms (60 fps) and 33 ms (30 fps) as context only.
11. **Only hot paths and hitch paths get work.** Triage every hit as **hot** (steady cost), **hitch** (big, once, game thread) or **cold** (menus, setup, editor-only, rare). Cold hits are counted in the ledger and get no further work. Do not pad: a micro-saving in code that runs rarely goes in `DEFERRED.md`, one line each.
12. **Decide now versus leave until measured.** The guide splits problems in two. Mark every finding:
    - **DECIDE-NOW:** hard to change later: tick versus events, how world objects are stored, spawn and destroy versus pooling, what replicates and how often and to whom, soft references and when assets load, work that grows with players, enemies or placed pieces.
    - **MEASURE-FIRST:** easy to change later: caching one pointer, tweaking one loop, math tricks, container choice in rarely run code.
    DECIDE-NOW findings come first in the fix plan, because more frameworks get built on top of them.
13. **Every fix is a card, never a change.** Section 8 defines the card. A fix with no analysis of its effect on the rest of the code is not finished.
14. **Do not stop at the first problem.** Collect everything. A long list of real, distinct, well-evidenced costs is the product.
15. If something blocks you (cannot package, cannot launch, no input driving, missing assets), write it down and continue with whatever still works. Do not silently skip.

---

## 1. Inputs and layout

- **Project root:** the folder with the `.uproject`. Find it; do not assume.
- **Game module:** `TheAwaken` (`Source/TheAwaken/`, `Public/` and `Private/`, one sub-folder per framework, about 120,000 lines). The session table in section 4 lists 39 frameworks. The folders may hold more or fewer. **Session O8 adds any folder not in the table.**
- **Specs:** `00Notes/` holds one `*_StepByStepImplementationGuide_TheAwaken.md` per framework. The source documents (Doc00, Doc02, and so on) may not be present. Work from the guides. Rules the guides keep citing: Doc02 section 19 (one carrier per shared state, host validates everything, low-rate positions and fast sleep for loose bodies, per-viewer copies for containers), Doc02 section 18.1 (how world objects are stored, nav mesh limited to loaded areas), Doc00 2.7 (spawn rates are data), Doc B22 (no logging at Log level every frame).
- **Target game shape (use these numbers for every scale estimate):**
  - Listen-server co-op is the main mode: the host also plays and draws the game. One computer pays for game, picture and network together.
  - Up to **8 players**, about **5 NPCs**, about **20 enemies**: **33 animated characters** (the project's own estimate).
  - **Placed building pieces have no cap** (the designer removed the caps). Every piece must cost almost nothing to replicate. **Loose items and loose bodies have no cap either**, so their lifetimes and sleep behaviour matter.
  - A big open forest. Most characters are far from you most of the time.
  - The loading cover is shown only four times (main menu to world, reload, a guest joining, Start Again). There are no loading screens between areas.
- **Existing automation tests** mostly live in `Private/<Framework>/Tests/` but not only there (for example `Private/SaveFramework/SaveFrameworkTests.cpp`); names look like `Awaken.<Area>.*`. A pre-scan found about 140 test definitions, all flagged `EditorContext` and `ProductFilter`.
- **Dev tools and cheat commands:** only one `UFUNCTION(Exec)` exists, **but the project registers about 240 console commands with `FAutoConsoleCommand*` in about 36 files** (`Awaken.GameFlow.*`, `Awaken.Time.*`, `Awaken.Spawn.*`, `Awaken.AI.*`, `Awaken.Harvest.*`, `Awaken.Inventory.*`, building, transport, processing, weather and more; many in `*CheatCommands.cpp` or `DevTools/` folders). A search for `Exec` misses them. Inventory them in step 2.6: they are how you set up the section 6 scenes (spawn enemies, spawn corpses, place pieces, set the time) without adding any code. Many are behind `UE_BUILD_SHIPPING` guards, so a Development build keeps them and a Shipping build does not. These counts are a snapshot: recount.
- **Pre-scan facts (a quick text search made before this run; hints to verify, not findings):**
  - About 57 `Server` and 31 `Client` RPC declarations, and no `NetMulticast` anywhere in the module. No `WithValidation` or `_Validate` either.
  - No `Iris`, `MARK_PROPERTY_DIRTY`, `bIsPushBased` or `IsPushModelEnabled` in the C++ (the `Config/` side is not checked yet).
  - `SaveFramework` writes files with its own code (`SaveFileIO`, `SaveSlotStore`, a write job in `SaveSubsystem`) and does not call `SaveGameToSlot`, so search C9 as written finds nothing; use the extra search C9b in Appendix A.0 and check whether the write runs on the game thread.
  - Sanity counts for the Appendix A.0 searches over `Source/` (they should come out close to these; a search that returns 0 where this list says otherwise is broken, not empty): C1 162, C2 161, C3 33, C4 182, C5 250, C6 869, C7 92, C8 419, N1 514, N4 122, N6 226, A4 239, P1 371, P2 432.
- **Binary assets you cannot read:** Blueprints, Animation Blueprints, meshes, materials, Niagara systems, textures, data tables and landscape are `.uasset` files. You can read C++, `.cs`, `.ini` and Markdown only. Anything that needs an asset opened goes into `OptReports/EDITOR_CHECKS_FOR_USER.md` (section 5.3). If the Unreal Python commandlet works for you, you may use it to read asset properties read-only, but mark that as `VERIFY` and never rely on it.

---

## 2. Step 0: capability check and baseline (do once, before session O1)

Write the answers into `OptReports/00_BASELINE.md`.

**2.1 What can you actually do here?** Record Yes / No / Partly for each:

| Capability | How to test |
|---|---|
| Run shell commands | `echo ok` |
| Search with ripgrep | `rg --version`. If missing, use your own grep tool or PowerShell `Select-String`. Use the ready-to-run patterns in Appendix A.0. **The pattern cells in the Appendix A tables are Markdown-escaped: a backslash before the bar is only there to keep the table from breaking, and the patterns return nothing (or an error) if pasted as they are**; do not use them |
| Find the engine | `UnrealEditor-Cmd.exe`, `Build.bat`, `RunUAT.bat` for UE 5.8 (check `EngineAssociation` in the `.uproject`) |
| Build Development Editor | one build, record warnings that point at performance (for example per-frame work) |
| Package a Development build for Windows (DX12) | see 6.1. Slow. Do it once and keep the build |
| Launch the packaged game with logging and a trace | see 6.2 |
| Launch several instances (host plus clients) | see 6.2 |
| Drive the game (move, spawn, kill, place pieces) | you cannot press keys, but the project has about 240 console commands (see 2.6). Check `-ExecCmds`, the commands, and existing automation tests. Record exactly which scenes you can set up with them |
| Read `.utrace` or CSV profile output | CSV files are plain text and easy to read. Insights traces need Unreal Insights tools; check whether you can export from them |

If a capability is "No", use the desk method for that part, lower the tag to Code-proven or Suspected, and add the measurement to `MEASURE_REQUEST.md` (section 6.4) so the user can run it.

**2.2 Engine version.** Record it. The guide wants **5.8.4 or later** (5.8.0 changed shader hashing and broke the bundled-cache cook; a listen-server animation-event problem is tracked as UE-391029). Note it as a finding of type `VERSION` if the project uses something older.

**2.3 Raw search inventory (this saves every later session time).** Run **every** search in Appendix A.0 (not the table cells) over the **whole** project once. Save the raw hits, unfiltered, in `OptReports/raw/<SearchID>.txt` (file, line, text). Write the hit count per search, per framework folder, into `OptReports/00_BASELINE.md` as a table. Sessions O1 to O7 read their own framework's hits from here. Do not triage in this step.
**Check every search before you trust it.** Compare each count with the sanity counts in section 1. A search that errors or returns 0 in a 120,000-line project is a broken search until proven otherwise (for example a regex written for the wrong grep flavour); fix the way you run it and say so in `00_BASELINE.md`. Record the exact command line you used for each search.

**2.4 Build baseline.** Build once. Record the command, result, time, and any warning that suggests cost (for example a large by-value parameter in a tick, a missing `const&`). Pure noise goes to the Hygiene list.

**2.5 Coverage ledger.** Create `OptReports/LEDGER.md` from the session table in section 4, with columns: status (Not started / In progress / Done / Partial), hits found, hits triaged hot, hit, cold, and what was skipped and why. Update it at the end of every session.

**2.6 Driver inventory (the console commands you can use to set up scenes).** Search `Source/` for `FAutoConsoleCommand`, `FAutoConsoleCommandWithWorldAndArgs`, `RegisterConsoleCommand` and `UFUNCTION(Exec)`. Write `OptReports/DRIVERS.md`, one row per command: name, file:line, what it does (read the code), who may run it (host only, local, any), and its build guard (`UE_BUILD_SHIPPING`, `WITH_EDITOR`). Mark the ones that set up a section 6.3 scene: spawn or kill enemies (`Awaken.AI.*`, `Awaken.Spawn.*`), spawn corpses or loose items (`Awaken.Harvest.*`, `Awaken.Inventory.*`), place or damage building pieces (the building dev commands), set time and weather (`Awaken.Time.*`, weather commands), and save or load (`Awaken.GameFlow.*`). Names here are examples from a pre-scan; use the real list. Run each command you plan to use once in a log-only run (for example `-ExecCmds="<command>; Quit"`, `VERIFY` that a command needing a world runs after the map has loaded and not at startup) and record the log line that proves it ran. Do not read `SimTestReports/DRIVERS.md`; make your own.
A command that bypasses a feature's rules (for example one that "sets the value without the rules") still drives a scene, but say so in the report: a cost seen only after a rule-bypassing command may not happen in play.

---

## 3. How to record findings

One file per session: `OptReports/O<number>_<name>_FINDINGS.md`. It holds the tables below.

### 3.1 Main findings table (one row per distinct cost)

| ID | Stage | Where (file:line) | Pattern | Runs from (path) | Kind | Scales with | Impact | Certainty | Class | Spec rule | Evidence |
|---|---|---|---|---|---|---|---|---|---|---|---|

- **ID:** `OPT-<FrameworkShort>-<three digits>`, never reused.
- **Stage:** `C` (C++), `N` (network), `A` (animation and characters), `P` (shaders, PSO, loading), `V` (version or setting).
- **Pattern:** the number from Appendix B (for example `C2`, `N3`, `A9`, `P6`) or `NEW` with a name.
- **Runs from:** the actual path. For example `AActor::Tick -> UBuildSupport::Recalculate -> loop over all pieces`.
- **Kind:** `Steady` (small, every frame, multiplied by count), `Hitch` (big, once, game thread), `Scaling` (grows with players, enemies, pieces or items), `Bandwidth`, `Gameplay` (a gameplay result depends on an animation event or a frame).
- **Scales with:** what it multiplies by and the count at the target shape, for example "x pieces placed (no cap), per piece per frame" or "x 8 players x replicated actors".
- **Impact:** `High` (will dominate the frame or the packets at the target shape), `Medium`, `Low`. State your reasoning in one line. Give a rough estimate in ms or bytes only if you can defend it, and mark it `estimate`.
- **Certainty:** `Measured`, `Code-proven` or `Suspected` (rule 6).
- **Class:** `DECIDE-NOW` or `MEASURE-FIRST` (rule 12).
- **Spec rule:** the guide or Doc rule it breaks or relies on, or `none`.

### 3.2 Registers (these are the working tables; they also prove coverage)

- **Tick register** (stage 1). Every `Tick`, `TickComponent`, `PrimaryActorTick`, and every timer with a rate of 0 or a very short rate. Columns: class, actor or component, tick group, interval, enabled when, instances at target shape, what it does (read the whole function and everything it calls), could it be an event or a timer, verdict (`Remove`, `Gate` (enable only while active), `Slow down`, `Keep, reason: ...`). The guide's finish line is that every Tick is removed or has a written reason.
- **Replication register** (stage 2). One row per replicated property: class, property, condition (`COND_*` or none), how it is written (event, or Tick), who gets it now, who should get it (spec), match yes/no.
- **Net class table** (stage 2). One row per class that replicates: `NetUpdateFrequency`, `MinNetUpdateFrequency`, cull distance, always relevant, only relevant to owner, replicate movement, dormancy. A class that sets none of them uses engine defaults, which suit fast-moving actors like players, and is a finding when it is a still, slow or numerous actor.
- **RPC register** (stage 2). Every `Server`, `Client` and `NetMulticast` function: reliable or not, who calls it, how often, from Tick or not, payload (full vectors, `FName`, text, big structs).
- **Animation and character table** (stage 3, code part). Every skeletal mesh component: who it follows, own animation blueprint yes/no, update-rate setting, budgeted class yes/no, forced LOD, every montage and notify and whether host gameplay waits for it, every death and ragdoll path.
- **Late-load table** (stage 4, code part). Every class or asset the data would spawn or play for the first time during play (enemy types, weapons, effects, building pieces, items): how it is referenced (hard or soft), when it first loads (startup, loading screen, first spawn), whether it is created in code, whether it is in a loading gate.

Below each findings table add three lists: **Deferred** (MEASURE-FIRST items with no card, one line each), **Known** (from the guides, with section), **Not checked** (what you did not reach, and why).

---

## 4. Session plan

Work one session at a time, as in the simulation run: one fresh conversation or one clearly separated block of work. Finish and save the report and the ledger before starting the next. **Do not read `SimTestReports/` during O0 to O8** (it would anchor your judgement). You read it in O9 only.

| # | Name | Frameworks | Lines | Hot spots the guides promise (look here first) |
|---|---|---|---|---|
| O0 | Baseline | section 2 | n/a | n/a |
| O1 | Foundations | GameFrameworkClassTable, GameFlowSaveSlotFramework, SaveFramework, SessionHandshakeFramework, SessionLobbyFramework, TimeFramework | ~17k | Time: the clock replicates a sync time, time of day and a rate, clients work out the rest (no per-frame writes). Save: serializing and saving on the game thread (hitch), saving big worlds. Class Table: carriers on GameState and their net settings (always relevant only for the shared carriers) |
| O2 | Character core | AbilityActionFramework, StatsFramework, CombatFramework, EquipmentFramework, ProgressionFramework, SurvivalTickFramework, DifficultyFramework, CarryEncumbranceFramework | ~15k | Survival meters are owner-only. Carry pose goes to everyone, small replicated states, not replicated animations. Survival tick: one tick for everything or one per meter? Combat: traces and overlaps per frame, hit decided by host timer, not by animation |
| O3 | Items and economy | ItemInventoryFramework, CraftingFramework, ProcessingFramework, ItemTransportFramework, HarvestCorpseFramework | ~21k (split in two if needed) | Inventory is a fast array sent to its owner; a container reaches a viewer through a per-viewer copy. Transport and processing replicate a start time and a length, never moving progress. Loose bodies: host simulates, clients get a low-rate position, bodies sleep quickly |
| O4 | World | BuildingFramework, SpawnFramework, AreaTriggerVolumeFramework, CheckpointRespawnFramework, WeatherFramework | ~19k | **Building is the biggest scaling risk (no piece cap).** A placed piece replicates once, then goes dormant until durability or state changes (wake before write). The support calculation runs on the host only, over the connected group, not the whole base. Collapse debris is drawn locally, not replicated per piece. Spawn: bulk spawns through a per-frame budget that is data. Weather is drawn locally |
| O5 | AI and interaction | AINPCFramework, NPCFramework, DialogueFramework, InteractionCoreFramework, InteractionFrameworkExtension | ~17k | AI runs on the host only (authority guard); an enemy replicates one small field (Idle, Aware, Fighting); every enemy checking every player is the classic scaling trap. Interaction: a hold sends "started" and "finished", never a call every frame |
| O6 | Presentation | CharacterAnimationFramework, CameraFramework, VFXFramework, AudioFramework, CosmeticEventsEnvironmentPresentationFramework, CinematicFramework | ~20k | Animation stage (3) is mostly here. VFX and Niagara: effects chosen from data at run time (stage 4 pattern 8). Cosmetic events: a client call with a distance and a rate limit, **never a multicast** |
| O7 | UI and shell | UIHUDSettingsFramework, LoadingScreenFramework, LocalizationFramework, DevToolsTestingFramework | ~9k | Widgets that tick or bind every frame, `FText::Format` every frame. Loading screen: gates and the missing "shaders ready" gate. Dev tools: logging every frame |
| O8 | **All frameworks together** | every folder under `Public/` and `Private/` (including any not in the table) | n/a | section 7: project-wide audits, scaling model, measurements |
| O9 | Consolidation and fix plan | all reports (and, only now, `SimTestReports/`) | n/a | section 8 |

---

## 5. What to do inside each framework session (O1 to O7)

For each framework in the session, in this order:

1. **Read the guide first**, the parts that matter for cost: Networking section, tick notes, budgets, data rates, "Not done yet", "Temporary code". Note what it promises.
2. **Take this framework's hits** from `OptReports/raw/` and triage each one: hot, hitch or cold. Write the reachability path for every hot or hitch row. Cold gets one line in the ledger count, nothing more.
3. **Read every Tick and TickComponent top to bottom, and every function it calls.** Searches find the words; only reading finds the loops. Do the same for every `OnRep_` function, every short timer, every input handler and every per-actor `BeginPlay`. Fill the tick register.
4. **Run the four stage audits below** on this framework.
5. **Growth note.** For every container or loop you read, write what it grows with (players, enemies, items, pieces, saves, time played) and whether the cost per unit stays tiny.
6. **Write the findings, the registers and the ledger row.**

### 5.1 Stage C: C++ (the 10 patterns, Appendix B)

Look for the ten patterns. For each hit, decide: where does it run, how big is each run, how many things run it. Also check these, because the guide treats them as decisions to make now:
- Tick versus events and timers (a timer with a rate of 0 is a tick).
- How world objects are stored (registry in a subsystem versus searching the world).
- Spawn and destroy versus pooling for things that appear and vanish often.
- Hard references in widely used classes that pull in a chain of assets.
- Anything that rebuilds a whole structure when one item changes (a whole base, a whole inventory, a whole lookup).
- Heavy work on the game thread in one frame: saving or serializing, rebuilding nav mesh, parsing a big data table or building a lookup in `BeginPlay`.

### 5.2 Stage N: network and replication (Appendix B patterns N1 to N10)

For **every** replicated value, fill the replication register: who gets it now and who should (the guide's table: only the owner, every player, nobody but the host, only this computer). A difference is a finding. Then:
- Read the constructor of every class with a replicated value (net class table).
- Read every `Server`, `Client` and `NetMulticast` function (RPC register). A call made from Tick is almost always a finding.
- Find every write to a replicated value. A write inside Tick, or inside something Tick calls, is a finding unless the value truly changes every frame.
- Check dormancy: is a still actor dormant, and does the code **wake it first and change the value second** (`FlushNetDormancy` then write)? Writing while dormant can lose the change for other players. That is both a cost finding and a correctness risk, so flag it clearly.
- Check that lists that change are fast arrays (`FFastArraySerializer`), and that the code calls `MarkItemDirty` per entry.
- Check that Iris is **off** and that push model is not half turned on. Iris is Experimental in 5.8 and the project avoids Experimental features at launch.
- Check the cost model: work is roughly **replicated actors x players**, and the host also pays for the picture. Write the estimate for 1, 2, 4 and 8 players for every class with many instances.
- Walk through the nine promises about network behaviour in Appendix C, and mark each Pass, Fail or Unclear with evidence.

### 5.3 Stage A: animation and characters (code part, plus a list for the user)

You can read the code. You cannot read animation blueprints, meshes or textures.
- Run the animation searches (Appendix A, A1 to A7) and fill the animation and character table.
- For every montage and every notify, write whether **host gameplay waits for it** (a harvest hit, a melee hit window, a build step). The project rule is that the host decides from data and timers, and the notify only plays sound and effects. A gameplay result that depends on a notify firing is a finding (`Gameplay`), and note the 5.8 listen-server risk: an event near the start of a clip may not fire on a listen server (UE-391029, guide says do not touch `a.EnableQueuedAnimEventsOnServer`).
- Check every death and ragdoll path: is animation stopped, is there a limit on active ragdolls (as data), does the body go to sleep? Does it ever delay death or respawn?
- Check for forced LOD, `MinLOD` of 0, cloth simulation, per-part animation blueprints, `AlwaysTickPoseAndRefreshBones`, and any `GetAllActorsOfClass` or cast inside animation code.
- **Write `OptReports/EDITOR_CHECKS_FOR_USER.md`:** the list of things only the editor can answer. For each character mesh: number of LODs (1 means none), bones, triangles at LOD 0, material slots, morph targets, texture sizes (write down anything at 4096 or 8192). For each animation blueprint: Warn About Blueprint Usage, Blueprint Thread Safe Update Animation used or not, Fast Path on the pins. For each mesh component: Enable Update Rate Optimizations, Visibility Based Anim Tick Option, Component Use Fixed Skel Bounds, normal or budgeted class. The physics asset: body count, cloth on or off. For stage 4 (below), also the editor checks for materials and settings. Make it a short checklist with a column the user fills in.
- Hair and clothes are **not decided yet**. Do not report them. Note the cost rules (guide pattern 7 and 8) as a one-line reminder.

### 5.4 Stage P: shaders, PSO and loading (what the code and `Config/` can show)

A PSO is the finished set of GPU instructions for one thing. If it is not ready when the thing first appears, the game skips the object for a moment or freezes while it builds (100 ms or more, per Epic). This is a hitch at "first time" moments. The guide's fix order is: make fewer shader versions, let the loading screen wait for precaching, load late things early, and only then record a cache.

You cannot judge materials. You can check:
- **`Config/`:** run search P6 (Appendix A). Report what is set for `TargetedRHIs`, `DefaultGraphicsRHI`, sky and skylight and point-light permutation settings, shader pipeline cache, and `r.PSOPrecache*`.
- **Late-load table** (guide patterns 6, 7, 8, 10): fill it from searches P1 to P5. Which data-chosen classes first load at their first spawn? Which components are created with `NewObject` and `RegisterComponent` (can miss precaching)? Which Niagara effects are chosen at run time? Does the loading screen have a **shaders ready** gate (`NumPrecompilesRemaining`, `FShaderPipelineCache`)? Today the guide says it does not (the cover lifts when map, save, pawn and ground are ready).
- Any **synchronous load after the loading screen has finished** is a stage C finding too (pattern C4).
- Remember: each machine builds its own PSOs. The host and every guest need to do it. The loading cover shows only four times, so the shader wait has to fit in one of those.

**Names the guide says not to trust** (do not use them, do not report them as working): `stat PSO`, `LogPSOPrecache`, `r.PSOPrecache.ProxyMaterial`, `r.SkipDrawOnPSOPrecaching`. The guide's tags: `-clearPSODriverCache`, `r.PSOPrecache.Validation` (1 for timing, 2 for the full miss list) and the log text `PSO PRECACHING MISS` are documented; `stat PSOPrecache` is reported to work in Development builds only (not confirmed for Test or Shipping); `snapshothitches -start/-stop` is from one unconfirmed summary of the 5.8 notes. Treat all of them as `VERIFY`.

---

## 6. Measuring (the "measure" step, still report only)

Measurement turns Suspected into Measured. It is the slow part, so measure the **suspects**, not everything.

### 6.1 Build
Package a **Development** build for Windows, DirectX 12 (the editor adds its own cost, so never measure Play In Editor). One possible command, `VERIFY` every argument:

```
RunUAT.bat BuildCookRun -project="<uproject>" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="<dir>" -utf8output
```

Keep the same build, settings and screen size for every run. Write down engine and graphics driver versions. A packaged Test build is optional; `stat` commands are limited there.

### 6.2 What to capture (flags and commands: `VERIFY` each in the 5.8 console)

- **Frame split:** `stat unit` (Frame, Game, Draw, GPU). If Game is the biggest number, the limit is game-thread work, which includes your code. Then `stat game`.
- **Function level:** Unreal Insights trace, for example `-trace=cpu,frame,log,bookmark`. In the game thread, wide bars are the expensive functions. A hitch is one frame much taller than its neighbours; a steady cost is a function in every frame. If you can, use the CSV profiler instead (plain text, easier for you to read), for example `-csvCaptureFrames=<n>`.
- **Always keep the worst frame as well as the average.** The average hides hitches. Also count frames over 33 ms, 50 ms and 100 ms.
- **Network (listen server with real clients):** with players joining one at a time and idle, watch whether Game rises with each player (the cost of replicating an idle world). `net.ActorReport` (actors replicating now, count by class), `net.DebugDraw 1` (dormancy and relevancy). For bandwidth: `-trace=net -NetTrace=1 -tracehost=localhost` and the Packet Overview and Packet Content views (sizes are before compression). Bad network: `Net PktLag=100`, `Net PktLoss=5`, and check late join and dropped calls still work.
- **Animation:** the four scenes below, `stat anim`, `stat SkeletalMesh`, `r.ForceLOD 2` then `r.ForceLOD -1` (tells you how much LOD would save), `p.ClothPhysics 0`, `a.Budget.Debug.Enabled 1`, `memreport -full`. The guide could not confirm `stat anim`, `stat SkeletalMesh` and `p.ClothPhysics` in Epic's pages, so `VERIFY`.
- **Shaders and PSO:** a cold run, then the same route warm. Delete the game's `Saved` folder, start with `-clearPSODriverCache` (also clear the driver cache by hand if in doubt), set `r.PSOPrecache.Validation` to 1 for timing or 2 for the miss list, write down first-start loading time, walk one fixed route of 3 to 5 minutes through every place something new appears, and search the log for the exact text `PSO PRECACHING MISS`. A spike that disappears or shrinks on the second run was a compile. Simulate a smaller PC with `-corelimit=n` and `-processaffinity=n`. **Do not run several game windows on one PC for this test** (known crash, UE-288175). Test on a guest as well as the host.

### 6.3 Scenes (use the project's own numbers)

| Scene | What | Why |
|---|---|---|
| M0 | Empty test map, host only, idle | baseline |
| M1 | Host plus clients joining one at a time, idle (1, 2, 4, 8 if the machine can) | replication cost of an idle world, growth per player |
| A / B / C / D | The same **33 characters** (8 players, 5 NPCs, 20 enemies): close together (A), spread out like the forest (B), all far away (C), the 20 enemies all dead at once (D) | where animation cost comes from, whether distance saves work, ragdoll pile-up |
| P1 | Many placed pieces in steps (for example 100, 500, 2000), then idle, then one durability change | piece cost per player, dormancy, support-calculation cost, wake-before-write |
| P2 | Save and load of that big world | hitch from saving and bulk spawn on load |
| P3 | Many enemies in steps (20, 60, 200) near and far | AI and trace scaling |
| P4 | Many loose items and bodies, then wait | sleep behaviour, low-rate positions |
| P5 | Cold shader route (6.2) | first-appearance hitches |

Multiple instances on one PC share one CPU, so **the host numbers are indicative only**. Say so in the report. If it helps, run clients without rendering (for example `-nullrhi`, `VERIFY`) so the host's cost is less distorted.

### 6.4 If you cannot drive a scene
You cannot press keys, but the project has console commands (`OptReports/DRIVERS.md`, step 2.6). First try to set the scene up with them (spawn enemies, spawn corpses, place pieces, set the time, save and load) and write down which commands built it. For any scene that no command can set up, or that needs editor-made content you cannot reach, **do not guess and do not add test code** (rule 1). Instead write `OptReports/MEASURE_REQUEST.md`: for each scene, the exact setup, the exact commands and flags to run, what to write down, and a results table the user can fill in and hand back. Use the numbers above. Keep it short enough to run in one sitting.

### 6.5 Round 2 (when the user hands results back)
If `OptReports/MEASURE_RESULTS*.md` exists when you start any session, read it first. Upgrade the matching findings from Suspected or Code-proven to **Measured**, correct any estimate that was wrong, re-rank, and rewrite `FIX_PLAN.md` (section 8). Do not discard the earlier version; keep it as `FIX_PLAN_round1.md`.

---

## 7. Session O8: all frameworks together

Run after O1 to O7. This is the whole project as one running game, and it is where scaling failures show.

1. **Coverage check.** List every folder under `Public/` and `Private/`. Compare with the ledger. Any folder not covered is analysed now, with the same method as sections 5.1 to 5.4.
2. **Project-wide audits** (use the raw hits across all frameworks and record each result):
   - **Tick audit:** the complete tick register across the project, total instances at the target shape, and the worst ten by (instances x cost).
   - **World-search audit:** every `GetAllActorsOfClass`, iterator or component search on a hot path, and whether a registry exists that could replace it. List the registries that already exist.
   - **Trace and overlap audit:** every trace per frame, and whether two systems could share one result.
   - **Spawn and load audit:** every bulk spawn without a per-frame budget, every synchronous load after the loading screen, every class that loads at first spawn.
   - **Logging audit:** anything that logs at `Log` level per frame or per tick (Doc B22 forbids it), and every on-screen debug message.
   - **Replication audit:** the project-wide replication register. Every value sent to everyone that should go to the owner only, every value written per frame, every actor class on engine-default net settings, every `NetMulticast` where a distance-limited client call is the rule, every dormancy that is missing or has write-before-wake.
   - **Authority audit:** host-only work (AI, support calculation, spawn rules, saves) that also runs on clients because there is no authority guard.
   - **Animation audit:** the project-wide animation and character table, and the complete list of places where host gameplay waits for an animation event.
   - **Loading and PSO audit:** the complete late-load table, the loading gates, the `Config/` settings.
3. **Scaling model.** For each framework that has per-unit cost, make one row: what grows (players, enemies, pieces, items, time), cost per unit (from reading, measured if you have it), cost at 1x, 10x and 100x the target shape, and **where it breaks first**. Then rank the frameworks by "breaks first". Pay special attention to Building (no piece cap), AI and NPC (enemy x player checks), Processing and Transport (many jobs and packets), Harvest and Corpse (loose bodies), Save (world size), and the host paying for 8 players.
4. **Measure the suspects** with section 6, in this order: M0, M1, A to D, then the stress scenes (P1 to P4), then the cold shader route (P5). Anything you cannot drive goes to `MEASURE_REQUEST.md`.
5. **Whole-game scenarios** (reason about them, and measure what you can): host plus 7 clients in a built-up base with 20 enemies attacking; a large save and load with a client connected; a day and night cycle with weather and survival meters running; a late joiner arriving in a big base (initial replication of everything at once is a hitch and a bandwidth spike).

---

## 8. Session O9: consolidation and the fix plan

Only now read `SimTestReports/SUMMARY.md` and the session findings there. Purpose: find overlaps and conflicts (the same per-frame world search found by both runs; a performance fix that touches code the simulation run flagged as risky, especially anything near authority, dormancy, save order or lifetime).

### 8.1 Files to produce

- `OptReports/SUMMARY.md`: counts by stage, kind, impact and certainty; the **top 15 costs** ranked by priority; the scaling table (where each framework breaks first); what could not be measured and what would be needed; coverage (which share of the code you read, which share you ran).
- `OptReports/FIX_PLAN.md`: the fix cards, grouped into **batches** (8.3).
- `OptReports/DEFERRED.md`: MEASURE-FIRST items with no card, and things that look slow but are cold.
- `OptReports/MEASURE_REQUEST.md` and `OptReports/EDITOR_CHECKS_FOR_USER.md` (final versions).

### 8.2 Priority score

`Priority = Impact x Certainty / Effort`, with Impact High=3, Medium=2, Low=1; Certainty Measured=3, Code-proven=2, Suspected=1; Effort S=1, M=2, L=3. Show the numbers. DECIDE-NOW findings are listed before MEASURE-FIRST findings of the same score. Break ties by how many frameworks the pattern touches.

### 8.3 The fix card (one per fix; you write it, you do not apply it)

Several findings with the same root pattern (for example "world search in a tick" across five frameworks) become **one card** with a list of places, because a pattern that appears in many frameworks is worth more to fix than any single case.

```
FIX-<n>: <short name>
Covers:        OPT-... (all findings it solves)
Class:         DECIDE-NOW | MEASURE-FIRST          Stage: C | N | A | P
What to change: files and functions, as "replace X with Y" (short before/after
                snippets, 3 to 12 lines each). No whole-file rewrites.
Why it helps:  what cost goes away, and what it multiplies by. Expected gain:
               measured number, or an estimate marked "estimate" with the reasoning.
Effect on the code:
  - callers and dependents that must change too (names, files)
  - replication: conditions, dormancy, update rates, RPC signatures changed; who sees what now
  - save and load: does any saved data, version number or restore order change
  - spec rules touched (Doc02 19.x, guide sections) and whether the spec text needs an amendment
  - behaviour the player could notice (delay, popping, order of events)
  - other frameworks that depend on the changed behaviour
  - tests: which Awaken.* tests need updating, and which new tests are needed
Risks:         how this fix could introduce a bug and how (for example: owner-only
               replication hides a value another widget reads; dormancy with a
               write before the wake loses an update; turning a tick off misses a
               state change; an async load calls back after its owner was destroyed;
               a per-frame spawn budget changes the order things appear in)
Verify:        the scene, the numbers to compare (host worst frame, Game, packet
               size per player, shader count), and the test to run
Effort:        S (one file or less), M (a few files), L (touches several frameworks)
Depends on / conflicts with:  other FIX ids, and SIM-... ids from the first run
Needs a decision from the user: yes/no, and the exact question if yes
Reversible:    can it be one commit that is safe to revert alone? yes/no, why not
Priority:      Impact x Certainty / Effort = score
```

Group the cards into **batches** that can be applied and re-measured together. Each batch names one re-measure scene from section 6.3, the order inside the batch, and what to do first (shader permutation settings first if any, because changing them recompiles everything; DECIDE-NOW cards early). A batch must be small enough that the user can review it in one sitting.

**Order the batches backend first.** Stage C and N batches (C++ and replication) come first. Batches that need the user to work in the editor (stage A and P changes to assets, materials, animation blueprints, mesh LODs) are marked `NEEDS-EDITOR` and come last. The one exception: a batch that changes shader permutation settings in `Config/` still goes before any other batch that would be re-measured afterwards, because it recompiles everything.

Where the right answer is a **design choice for the user** (for example "should far enemies update every 3rd frame, accepting visible delay", "what is the relevancy distance of a placed piece", "how many ragdolls may be active", "cap or no cap on spawns per frame"), do not decide. Write the options, what each costs and gains, and your recommendation. Remember the user already decided there are **no caps** on pieces and loose items, so propose cost reductions that do not need a cap.

Optional: if a measurement is impossible without a scene spawner or a test-only tool, you may propose one as a card. Say what it would be, where it would live, and why it cannot be avoided. Do not write it.

---

## 9. Final deliverables (check before you finish)

- [ ] `OptReports/00_BASELINE.md` (capabilities, engine version, build warnings, hit counts per search and framework, the exact command line of each search, the base commit)
- [ ] `OptReports/raw/` (raw hits for every search in Appendix A.0)
- [ ] `OptReports/DRIVERS.md` (every console command, with which ones were proven to run and which scenes they set up)
- [ ] `OptReports/LEDGER.md` (every session, status, hits per class, skipped items; every framework covered, including any not in the session table)
- [ ] `OptReports/O1_...` to `O8_..._FINDINGS.md` (with the registers)
- [ ] `OptReports/KNOWN.md`
- [ ] `OptReports/SUMMARY.md`
- [ ] `OptReports/FIX_PLAN.md` (cards, batches, decisions needed)
- [ ] `OptReports/DEFERRED.md`
- [ ] `OptReports/MEASURE_REQUEST.md` and `OptReports/EDITOR_CHECKS_FOR_USER.md`
- [ ] `OptReports/runs/` (logs, CSV or trace files, flags used, behind every `Measured` finding)
- [ ] The branch or copy used, and confirmation that nothing under `Source/`, `Config/` or `Content/` changed: with git, `git diff --stat` and `git status` show none (the report folder is excluded, so it does not show); without git, `OptReports/MANIFEST_START.txt` and `MANIFEST_END.txt` are identical
- [ ] `OptReports/` is still in place after you finish
- [ ] Saves restored from backup

**Tell the user at the end, in plain words:** the five costs you believe are biggest and why; the first fix batch you recommend; the decisions you need from them; what you could not measure and what you need them to run; and how long a re-run would take.

---

## Appendix A: the searches (run all of them over the whole project in step 2.3)

Searches only find where something is. They do not say whether it is slow.

### A.0 Ready-to-run patterns (use these, not the table cells)

**Why this block exists.** In the tables below, every `|` inside a pattern is written as a backslash followed by a bar. That backslash is only there so the Markdown table does not break. If you paste a table cell into `rg`, the backslash makes the bar a literal bar character, so the search matches nothing; in `grep` without `-E` it can even fail with an "unmatched (" error. A test over this project returned 0 hits for search C1 as written and 162 hits with the patterns below. The patterns below are plain regular expressions for ripgrep (and `grep -E`, and PowerShell `Select-String`): a bar means "or", and a backslash before a parenthesis or a dot makes it a plain character.

Each line is the search ID, some spaces, then the pattern. Run from the project root:

```
rg -n --glob "*.cpp" --glob "*.h" --glob "*.cs" --glob "*.ini" -e "<pattern>" Source Config
```

Quoting: in PowerShell put the pattern in single quotes; in `cmd` use double quotes. Save the raw output of each search in `OptReports/raw/<SearchID>.txt`.

```
C1   Tick\(|PrimaryActorTick|SetActorTickEnabled|SetComponentTickEnabled|SetTimer\(|SetTimerForNextTick
C2   GetAllActorsOfClass|GetAllActorsWithTag|TActorIterator|TObjectIterator|FindComponentByClass|GetComponentsByClass
C3   LineTraceSingle|LineTraceMulti|SweepSingle|SweepMulti|OverlapMulti|OverlapAnyTest
C4   LoadSynchronous|StaticLoadObject|StaticLoadClass|LoadObject<|LoadClass<
C5   SpawnActor|NewObject<|->Destroy\(|DestroyActor
C6   UE_LOG|AddOnScreenDebugMessage
C7   NetUpdateFrequency|ForceNetUpdate|NetMulticast|ReplicatedUsing|SetNetDormancy|NetDormancy
C8   FString::Printf|FText::Format|FString::Format
C9   SaveGameToSlot|AsyncSaveGameToSlot
C9b  SaveFileIO|serializeSave|FS_SaveWriteJob|FFileHelper|IFileManager|IPlatformFile|FMemoryWriter|FArchive
X1   NativeTick|NativePaint|OnPaint|SynchronizeProperties
X2   FindRow|GetAllRows|ForeachRow|GetRowNames
X3   AsyncTask|ParallelFor|FRunnable|Async\(
N1   Replicated|ReplicatedUsing|GetLifetimeReplicatedProps|DOREPLIFETIME|COND_
N2   NetUpdateFrequency|MinNetUpdateFrequency|NetCullDistanceSquared|bAlwaysRelevant|bOnlyRelevantToOwner|NetPriority|bReplicates|SetReplicates|bReplicateMovement|SetReplicateMovement
N3   SetNetDormancy|NetDormancy|DORM_|FlushNetDormancy|ForceNetUpdate
N4   Server,|Client,|NetMulticast|Reliable|Unreliable|WithValidation
N5   FFastArraySerializer|MarkItemDirty|MarkArrayDirty|FastArrayDeltaSerialize
N6   HasAuthority|GetLocalRole|GetRemoteRole|ROLE_Authority|IsNetMode
N7   MARK_PROPERTY_DIRTY|bIsPushBased|IsPushModelEnabled|UseIris|bUseIris|IrisNetDriver
A1   USkeletalMeshComponent|USkinnedMeshComponent|SetLeaderPoseComponent|SetMasterPoseComponent|SetSkeletalMeshAsset|SetSkeletalMesh\b|SetAnimInstanceClass|SetAnimationMode|CreateDefaultSubobject<U(Skeletal|Groom)
A2   bEnableUpdateRateOptimizations|VisibilityBasedAnimTickOption|SkeletalMeshComponentBudgeted|AnimationBudget|bPauseAnims|SetComponentTickEnabled|bComponentUseFixedSkelBounds|a\.URO|a\.Budget
A3   Montage_Play|PlayAnimMontage|Montage_Stop|Montage_JumpToSection|UAnimNotify|UAnimNotifyState|NotifyBegin|NotifyEnd|OnMontageEnded|a\.EnableQueuedAnimEventsOnServer
A4   UAnimInstance|NativeUpdateAnimation|NativeThreadSafeUpdateAnimation|NativeInitializeAnimation|TryGetPawnOwner|GetAllActorsOfClass|GetAllActorsWithTag|Cast<A
A5   SetSimulatePhysics|SetAllBodiesSimulatePhysics|SetAllBodiesBelowSimulatePhysics|PutAllRigidBodiesToSleep|WakeAllRigidBodies|SetPhysicsAsset|Ragdoll|ClothingSimulation|bDisableClothSimulation|p\.ClothPhysics
A6   SetForcedLOD|ForcedLodModel|SetMinLOD|MinLOD|LODSettings|GroomComponent|SetGroomAsset|HairStrands|r\.SkeletalMeshLODBias|r\.ForceLOD
P1   NewObject<U|CreateDefaultSubobject|RegisterComponent|AddComponentByClass|SpawnActor|SpawnActorDeferred|SpawnSystemAtLocation|SpawnSystemAttached|SpawnEmitter
P2   TSoftObjectPtr|TSoftClassPtr|LoadSynchronous|RequestAsyncLoad|FStreamableManager|UAssetManager|LoadObject<|LoadClass<|StaticLoadObject
P3   CreateDynamicMaterialInstance|CreateAndSetMaterialInstanceDynamic|UMaterialInstanceDynamic|SetMaterial\(|SetMaterialByName
P4   UNiagaraComponent|UNiagaraFunctionLibrary|UNiagaraSystem|SetAsset\(
P5   PreLoadMap|PostLoadMap|MoviePlayer|Loading\.Gate|LoadingScreen|NumPrecompilesRemaining|FShaderPipelineCache
# N8, A7 and P6 need their own commands: see below
```

Searches that need a different command:

```
# N8  replicated lists that are not fast arrays: multi-line, header files only
rg -nU --glob "*.h" -e "UPROPERTY\([^)]*Replicated[^)]*\)\s*TArray" Source

# A7  animation and character files that tick (a file name must contain Anim or Character)
rg -n -g "*Anim*" -g "*Character*" -e "Tick" Source

# P6  settings already written down: search Config only
rg -n --glob "*.ini" -e "r\.PSOPrecach|r\.ShaderPipelineCache|NeedsShaderStableKeys|bShareMaterialShaderCode|bSharedMaterialNativeLibraries|TargetedRHIs|DefaultGraphicsRHI|SupportSkyAtmosphere|bForwardShading|bSupportStationarySkylight" Config
```

Notes on the changes from the original table:
- X3 had an unbalanced `(` (`Async(`); it is `Async\(` here.
- N8 used to require the property and the `TArray` on two separate lines; this project often writes both on one line, so the pattern now allows any whitespace, including a line break, between them (use `-U`). It stops at the first `)`, so a property with `meta=(...)` before `Replicated` can still be missed; read the headers of any class with replicated lists.
- C9b is new: `SaveFramework` writes files with its own code, so C9 alone finds nothing.
- After running everything, compare each count with the sanity counts in section 1.

**Stage C (C++)**
| ID | What | Regex (Markdown-escaped: do not paste, use A.0) |
|---|---|---|
| C1 | Tick and timers | `Tick\(\|PrimaryActorTick\|SetActorTickEnabled\|SetComponentTickEnabled\|SetTimer\(\|SetTimerForNextTick` |
| C2 | Searching the world | `GetAllActorsOfClass\|GetAllActorsWithTag\|TActorIterator\|TObjectIterator\|FindComponentByClass\|GetComponentsByClass` |
| C3 | Traces and overlaps | `LineTraceSingle\|LineTraceMulti\|SweepSingle\|SweepMulti\|OverlapMulti\|OverlapAnyTest` |
| C4 | Synchronous loading | `LoadSynchronous\|StaticLoadObject\|StaticLoadClass\|LoadObject<\|LoadClass<` |
| C5 | Spawn and destroy | `SpawnActor\|NewObject<\|->Destroy\(\|DestroyActor` |
| C6 | Logging | `UE_LOG\|AddOnScreenDebugMessage` |
| C7 | Replication basics | `NetUpdateFrequency\|ForceNetUpdate\|NetMulticast\|ReplicatedUsing\|SetNetDormancy\|NetDormancy` |
| C8 | Strings at run time | `FString::Printf\|FText::Format\|FString::Format` |
| C9 | Saving | `SaveGameToSlot\|AsyncSaveGameToSlot` |
| X1 | Widgets that tick (extra, not in the guide) | `NativeTick\|NativePaint\|OnPaint\|SynchronizeProperties` |
| X2 | Data table lookups on hot paths (extra) | `FindRow\|GetAllRows\|ForeachRow\|GetRowNames` |
| X3 | Threads and async work (extra) | `AsyncTask\|ParallelFor\|FRunnable\|Async(` |

**Stage N (network)**
| ID | What | Regex (Markdown-escaped: do not paste, use A.0) |
|---|---|---|
| N1 | What replicates, to whom | `Replicated\|ReplicatedUsing\|GetLifetimeReplicatedProps\|DOREPLIFETIME\|COND_` |
| N2 | How often, how far, how important | `NetUpdateFrequency\|MinNetUpdateFrequency\|NetCullDistanceSquared\|bAlwaysRelevant\|bOnlyRelevantToOwner\|NetPriority\|bReplicates\|SetReplicates\|bReplicateMovement\|SetReplicateMovement` |
| N3 | Sleeping and waking | `SetNetDormancy\|NetDormancy\|DORM_\|FlushNetDormancy\|ForceNetUpdate` |
| N4 | Calls across the network | `Server,\|Client,\|NetMulticast\|Reliable\|Unreliable\|WithValidation` |
| N5 | Fast arrays | `FFastArraySerializer\|MarkItemDirty\|MarkArrayDirty\|FastArrayDeltaSerialize` |
| N6 | Who does the work | `HasAuthority\|GetLocalRole\|GetRemoteRole\|ROLE_Authority\|IsNetMode` |
| N7 | Push model and Iris (not half on) | `MARK_PROPERTY_DIRTY\|bIsPushBased\|IsPushModelEnabled\|UseIris\|bUseIris\|IrisNetDriver` |
| N8 | Replicated lists that are not fast arrays (spans two lines: use `rg -nU`, header files only) | `UPROPERTY\([^)]*Replicated[^)]*\)\s*\n\s*TArray` |

**Stage A (animation and characters)**
| ID | What | Regex (Markdown-escaped: do not paste, use A.0) |
|---|---|---|
| A1 | Parts that exist, who follows whom | `USkeletalMeshComponent\|USkinnedMeshComponent\|SetLeaderPoseComponent\|SetMasterPoseComponent\|SetSkeletalMeshAsset\|SetSkeletalMesh\b\|SetAnimInstanceClass\|SetAnimationMode\|CreateDefaultSubobject<U(Skeletal\|Groom)` |
| A2 | How often poses update | `bEnableUpdateRateOptimizations\|VisibilityBasedAnimTickOption\|SkeletalMeshComponentBudgeted\|AnimationBudget\|bPauseAnims\|SetComponentTickEnabled\|bComponentUseFixedSkelBounds\|a\.URO\|a\.Budget` |
| A3 | Montages and notifies | `Montage_Play\|PlayAnimMontage\|Montage_Stop\|Montage_JumpToSection\|UAnimNotify\|UAnimNotifyState\|NotifyBegin\|NotifyEnd\|OnMontageEnded\|a\.EnableQueuedAnimEventsOnServer` |
| A4 | Heavy work in animation code | `UAnimInstance\|NativeUpdateAnimation\|NativeThreadSafeUpdateAnimation\|NativeInitializeAnimation\|TryGetPawnOwner\|GetAllActorsOfClass\|GetAllActorsWithTag\|Cast<A` |
| A5 | Ragdoll, physics, cloth | `SetSimulatePhysics\|SetAllBodiesSimulatePhysics\|SetAllBodiesBelowSimulatePhysics\|PutAllRigidBodiesToSleep\|WakeAllRigidBodies\|SetPhysicsAsset\|Ragdoll\|ClothingSimulation\|bDisableClothSimulation\|p\.ClothPhysics` |
| A6 | Detail level and hair | `SetForcedLOD\|ForcedLodModel\|SetMinLOD\|MinLOD\|LODSettings\|GroomComponent\|SetGroomAsset\|HairStrands\|r\.SkeletalMeshLODBias\|r\.ForceLOD` |
| A7 | Animation and character files that tick (file name must contain Anim or Character) | `Tick` with `--glob "*Anim*" --glob "*Character*"` over `Source` |

**Stage P (shaders, PSO, loading)**
| ID | What | Regex (Markdown-escaped: do not paste, use A.0) |
|---|---|---|
| P1 | Things made or spawned while playing | `NewObject<U\|CreateDefaultSubobject\|RegisterComponent\|AddComponentByClass\|SpawnActor\|SpawnActorDeferred\|SpawnSystemAtLocation\|SpawnSystemAttached\|SpawnEmitter` |
| P2 | Content loaded late | `TSoftObjectPtr\|TSoftClassPtr\|LoadSynchronous\|RequestAsyncLoad\|FStreamableManager\|UAssetManager\|LoadObject<\|LoadClass<\|StaticLoadObject` |
| P3 | Materials changed in code | `CreateDynamicMaterialInstance\|CreateAndSetMaterialInstanceDynamic\|UMaterialInstanceDynamic\|SetMaterial\(\|SetMaterialByName` |
| P4 | Niagara effects | `UNiagaraComponent\|UNiagaraFunctionLibrary\|UNiagaraSystem\|SetAsset\(` |
| P5 | Loading screen and its gates | `PreLoadMap\|PostLoadMap\|MoviePlayer\|Loading\.Gate\|LoadingScreen\|NumPrecompilesRemaining\|FShaderPipelineCache` |
| P6 | Settings already written down (search `Config/` only) | `r\.PSOPrecach\|r\.ShaderPipelineCache\|NeedsShaderStableKeys\|bShareMaterialShaderCode\|bSharedMaterialNativeLibraries\|TargetedRHIs\|DefaultGraphicsRHI\|SupportSkyAtmosphere\|bForwardShading\|bSupportStationarySkylight` |

---

## Appendix B: the patterns (what each hit is checked against)

**Stage C: ten patterns.** Kind in brackets.
- **C-1 Tick on many actors or components** [Steady]: fixed overhead plus work, times every instance. A timer with rate 0 counts. Fix: tick off (`bCanEverTick = false`) and react to events, or enable only while active.
- **C-2 Searching the world every frame** [Steady]: `GetAllActorsOfClass`, iterators, `FindComponentByClass`, `GetComponentsByClass`. Fix: registry in a subsystem (register in `BeginPlay`, unregister in `EndPlay`) or cache the pointer.
- **C-3 Traces and overlaps every frame** [Steady]: each is a physics query. Fix: on input or at a low rate, share one result.
- **C-4 Synchronous loading** [Hitch]: `LoadSynchronous`, `StaticLoadObject`, `LoadObject`; hard references that pull in chains. Fix: soft references, async load, load ahead of need.
- **C-5 Bursts of spawning and destroying** [Hitch]: `SpawnActor` or `NewObject` in a loop, for example when an area streams in. Garbage collection spikes later. Fix: queue and spawn a few per frame (the number is data, Doc00 2.7); pool things that appear and vanish often.
- **C-6 Allocation in hot paths** [Steady]: building `FString` or `FText`, growing arrays, temporary containers. Fix: reserve and reuse, `FName` and tags instead of strings, cache results.
- **C-7 Logging every frame** [Steady]: Fix: log on change or at Verbose.
- **C-8 Replicating too much, too often** [Steady]: large arrays or structs, high rates, `ForceNetUpdate`, multicast from a tick. Fix: change a value only when it really changes, RepNotify, lower update rates, dormancy.
- **C-9 Work that scales badly** [Steady, Hitch]: every enemy checking every player, item or piece; recalculating a whole base each time one piece is placed. Fix: check only what changed, only the connected group, only what is near; spread over frames.
- **C-10 Heavy work on the game thread in one frame** [Hitch]: saving or serializing, rebuilding nav mesh, parsing a big data table, building a lookup in `BeginPlay`. Fix: async or in slices, precompute, or do it behind the loading screen.

**Stage N: ten things.**
- **N-1** sent to players who do not need it (owner only: `COND_OwnerOnly`; host only: do not replicate; local only: keep local).
- **N-2** checked too often (lower the update rate for slow things; value from data).
- **N-3** a value that changes every frame (send the start time and the length once; each player works out the rest).
- **N-4** actors that never go to sleep (dormancy; wake before you change a value).
- **N-5** big lists sent as a whole (fast array, `MarkItemDirty`).
- **N-6** calls sent too often (send on change; unreliable for fast cosmetic data; a client call with a distance and a rate limit instead of a multicast).
- **N-7** wasteful data (quantized vectors, ids instead of `FName`, small structs).
- **N-8** told about things too far away (always relevant only for the few shared carriers on GameState; others get a cull distance).
- **N-9** movement sent for things that do not move (replicate movement off for static things; stop when a body sleeps).
- **N-10** host-only work done on every computer (`HasAuthority()` guard for AI, support calculation, spawn rules, saves).

**Stage A: twelve things.**
- **A-1** everyone updates every frame (budget allocator or update rate optimization).
- **A-2** parts that animate on their own (clothes follow the body by leader pose; armor on sockets).
- **A-3** heavy work in the animation blueprint (casts, searches, long math in the event graph).
- **A-4** one detail level only (a Blender mesh has LOD 0 only).
- **A-5** bones nobody uses.
- **A-6** too many materials and morph targets.
- **A-7** hair and clothes (not decided yet; do not report).
- **A-8** cloth simulation (the guide says avoid it).
- **A-9** ragdolls that never rest (stop animation on death, limit active ragdolls as data, sleep).
- **A-10** damage that waits for an animation event (the host decides with a timer and data; the notify only plays sound and effects).
- **A-11** huge textures.
- **A-12** forced LOD or Min LOD 0 that never changes.
(Items 4, 5, 6, 11 and 12 are asset checks for the user, not code.)

**Stage P: twelve things.** Code and `Config/` can show: **P-1** too many shader versions (permutation settings in `Config/`), **P-2** both DX11 and DX12 targeted, **P-6** things that appear late and are chosen from data, **P-7** parts created in code, **P-8** Niagara effects chosen at run time, **P-10** the loading screen ending too early (no shaders-ready gate), **P-12** the 5.8 cache problem and Experimental features on (version and plugin settings). The rest (P-3 one master material for everything, P-4 many static switches, P-5 landscape layer mixes, P-9 known precaching gaps, P-11 testing only on a warm PC) are asset or measurement checks: put them in the user checklists.

---

## Appendix C: promises the specs already make (check each; one that is not true in the code is a finding)

Mark each **Pass / Fail / Unclear** with evidence, in `O8` and in the framework's session file.

**Network**
1. The clock replicates a sync time, the time of day and a rate. Clients work out the time between syncs (Doc02, R12).
2. A transport packet or a processing job replicates a start time and a length, not a moving position or progress (B09 3.3, B10).
3. A placed building piece replicates once, then goes dormant until its durability or state changes (B01, review B01-07).
4. Collapse debris is drawn on each computer and is not replicated piece by piece (B01-05).
5. Loose bodies (items, logs, corpses): the host simulates, clients get a low-rate position, bodies go to sleep quickly (Doc02 19.7).
6. Each shared domain has one carrier on the GameState, and each framework names its conditions in its Networking section (Doc02 19.1).
7. An enemy replicates one small field with three values (Idle, Aware, Fighting). What it knows stays on the host (B12 3.11a).
8. A cosmetic event is a client call with a distance and a rate limit, never a multicast (B21).
9. Inventory is a fast array sent to its owner. A container reaches a viewer through a per-viewer copy (R01).
10. Interaction holds send "started" and "finished", never a call every frame (B18).
11. Survival meters, inventory and shelter value go to the owner only; carry pose, armor look, building durability and the world clock go to everyone; enemy knowledge, spawn points and the building support calculation are host only; the build ghost, bag opening and weather drawing stay local.

**Animation and characters**
12. One skeleton and one animation set for every character mesh (R07).
13. The host advances the pose of a character when an animation event feeds a gameplay decision, and keeps that list small (R07 3.9).
14. The host decides hits, harvest damage and build steps from data and timers. A notify only plays sound and effects (R07 3.9).
15. Remote players show sprint, crouch and swing from small replicated states, not replicated animations (R04).
16. The bag animation is only on the owner's computer, never replicated (R07 3.16).
17. A ragdoll is for show: it never delays death or respawn; the host simulates it and clients get a low-rate position (R07 3.11, Doc02 19.7).

**Loading and shaders**
18. The loading cover shows only four times and lifts only when every readiness gate is open; a new gate can be added without changing the others (B16 0.1, 3.3).
19. Each machine loads on its own: the host and every guest show their own cover and load their own events (B06, B16).
20. The loading throbber is a Slate throbber, not a UMG animation, because the game thread is busy during a map load (B16 3.7).
21. Items, recipes, building pieces, NPC profiles and loading screens are data (Doc02), so the list of everything that can appear is in the data tables.

**General**
22. Iris is off, unless the user decided otherwise on purpose.
23. Nothing logs at `Log` level every frame (Doc B22).
24. Bulk spawns go through a per-frame budget that is a data value (Doc00 2.7).
25. Nav mesh updates are limited to loaded areas (Doc02 18.1).
