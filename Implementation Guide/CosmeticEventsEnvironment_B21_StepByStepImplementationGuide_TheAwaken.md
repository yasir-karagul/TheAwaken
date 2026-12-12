# B21 Implementation Guide: Cosmetic Events & Environment

Nov 5, 2026 · @silver

B21 is built in six phases: a shared foundation, then the three parts (A events, B environment, C water), then hand-offs and tests. Each step below says what to create, what it reads, and how to know it works.

**Revision note (Nov 6, 2026).** Merged from a review of this guide and checked against Framework\_v9. Main changes: Part C is no longer called cosmetic; the instigator id follows B05 and R16 (G11); `PlayerBodySound` stays one tag (G4); solid ice and swimming are called out as an R07 gap (G8); water messages are counted per actor across several swim volumes; the update loop clamps its delta and speeds up while something is active; the rate test counts events and receives separately; G10 to G12 are new. **G3 and G5 are decided.** The review cited a B15 §3.5 zone volume with a `Priority`, and a B14 `GetLocalShelter()` query. Framework\_v9 has neither, so on Nov 6 the choice was made: B21 owns the zone volume (`AEnvironmentZoneVolume`, built in Phase 3, with no priority because B21 B.7 specifies a stack), and B14 replicates the shelter value to its owner only and adds a `getLocalShelter()` query (a hand-off in Phase 5). Both are PROPOSED until the owning document is amended.

**Revision note (Nov 9, 2026).** Status pass after the first code drop, checked against Framework\_V11 and the `TheAwaken` source. Main changes: a new section, *Implementation status*, says what is written, what is a stub and what is not done. **The Sea never freezes (decided Nov 9, G13):** only rivers, streams and lakes freeze, which settles the `isFreezing` question and the `canFreeze` default. G1, G2, G5, G7, G8 and G10 are now amended in B14 and B19 and are marked here. The ice logic is as built (Weather owns the margin) instead of the polling sketch. The code sketches in the phases stay as the design reference; where the built code differs, a note says so.

**Revision note (Nov 10, 2026).** The build is green: all three parts compile and link in UE 5.8 (TheAwakenEditor, Win64, Development). Four build problems were found and fixed on the way (see *Build log*). Status words below now mean "compiled", and the "not done" list no longer includes compiling. Nothing has been **run** in the engine yet: the automated tests, the console commands and every item of the definition of done are still unverified.

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `FS_CosmeticEvent` | Three optional fields: `detailId` (FName), `detailVector` (FVector_NetQuantize10), `detailYaw`. Empty for most events; used by collapse debris (D7) and arrows (D9). This is the G4 change to Doc02 19.2. | D7, D9 |
| Tags | New `Cosmetic.Event.Combat.ArrowLaunched` and `Cosmetic.Event.Combat.ArrowBroken`, both in `getCosmeticEventTags`. They need rows in `DT_CosmeticEvents` (ArrowLaunched with a very large radius). | D9 |
| `EnvironmentManagerEffects.cpp` | "Quality preset applied" logs at Verbose (it ran per slider step). | OPT-UI-003 |
| `Tests/CosmeticEnvironmentTests.cpp` (`Awaken.Environment.NightMinimum`) | The test clears the default keys of a new `UCurveLinearColor` before adding its own (a new one holds a gradient with 0 at time 0, so the sky read black). Game code unchanged. | SIM-ENV-001 |
| `UCosmeticEventSubsystem::findInstigatorActor` | Keeps an instigator-id-to-actor cache, checked on each use; the player and AI scan runs only on a miss. | FIX-9, OPT-CEV-001 |

---

## Implementation status (Nov 10, 2026)

**Read this first.** The code for all three parts is written and **compiles and links in UE 5.8** (Nov 10, 2026). **Nothing has been run in the engine yet.** "Written" means the files exist in the B21 code drop, were checked statically against the project source (every external symbol, signature, include path, and the Doc02 §20 style rules) and then built successfully. It does not mean tested: the 10 automated tests compile but have not been run, and no session has exercised any of the code.

| Word | Meaning |
| --- | --- |
| **Written** | The code exists and the project builds with it. Not yet run, not yet tested in the engine. |
| **Stub** | An interim stand-in. It works, but waits on another framework's name or feature. |
| **Not done** | Not written, or it is another framework's work. |

### Build log (Nov 9 to 10, 2026)

The first builds and the documentation review found five problems, all caused by differences between the guide's engine assumptions and UE 5.8. Each is fixed. Two small preventive changes were made in the same pass.

| # | Stage | Problem | Fix |
| --- | --- | --- | --- |
| 1 | UHT | The engine's experimental **Water plugin** already defines `AWaterBody`, and UHT rejects two classes with the same name. | The class is **`AAwakenWaterBody`** in `AwakenWaterBody.h/.cpp` (the `AAwakenPlayerController` precedent). The old `WaterBody.h/.cpp` must be deleted. |
| 2 | Compile | `UCollisionProfile::OverlapAllDynamic_ProfileName` does not exist in 5.8 (`AwakenWaterBody.cpp`, `EnvironmentZoneVolume.cpp`). | Use the profile name `"OverlapAllDynamic"` as an `FName`. It is a default engine profile. |
| 3 | Compile | `UDirectionalLightComponent::bUsedAsAtmosphereSunLight` is no longer a public member in 5.8 (`EnvironmentManager.cpp`). | Call `SetAtmosphereSunLight(true)` for the sun and the moon. |
| 4 | Link | `UPhysicalMaterial` lives in the **`PhysicsCore`** module, which the project did not list. `DA_GroundTypeMap` uses it. | Add `"PhysicsCore"` to `PublicDependencyModuleNames` in `TheAwaken.Build.cs`. |
| 5 | Review (found by the documentation pass, Nov 10) | The `Build.cs` supplied with fix 4 was made from an older copy of the file and **dropped `"AssetRegistry"`** from `PrivateDependencyModuleNames`. `DA_ScreenEffectMapping.cpp` (Camera Framework) includes `AssetRegistryModule.h` and calls `FAssetRegistryModule`. It still built, but the dependency was no longer declared. | Restore `"AssetRegistry"`. The corrected file carries both `PhysicsCore` and `AssetRegistry`. A scan of the project's includes found no other module missing. |

Preventive changes: two locals in `EnvironmentSources.cpp` were renamed (`time`, `weather`) so they cannot trip shadow-variable errors, and `AEnvironmentManager::find()` was rewritten without a loop that returns on its first pass.

**Existing project files touched by B21 (two groups):** `AwakenPlayerController.h/.cpp` (the relay component) and `TheAwaken.Build.cs` (`PhysicsCore`). An earlier note said no `Build.cs` change was needed; that was wrong for the ground map's physical material. `PhysicsCore` is a built-in engine module, not a plugin, so nothing needs enabling in the `.uproject`. `GameplayMessageRuntime` was already listed and comes from the GameplayMessageRouter plugin.

Left as is: the build prints a project-wide notice about `IncludeOrderVersion` (Unreal 5.6 order in use). It is not caused by B21.

### By phase

| Phase | Status | Notes |
| --- | --- | --- |
| 1 Foundations | Written | `E_WaterKind`, every struct, 29 tags (the 20 cosmetic leaves, `Cosmetic.Received`, `Water.Entered/Exited`, `Environment.LightningFlash`, five `Environment.Ground.*`), both log categories. |
| 2 Part A, cosmetic channel | Written | Subsystem, rate limiter, relay component, and the patch to `AAwakenPlayerController`. |
| 3 Part B, environment manager | Written | Manager, zone stack, zone volume, curves, presentations, settings, lightning, wetness, quality presets, parameter collection writes. |
| 4 Part C, water and ground map | Written | `AWaterBody`, `UWaterRegistrySubsystem`, the five queries, `getGroundTypeAt`, editor baker. **The Sea never freezes.** |
| 5 Hand-offs | **Not done** | Every row is another framework's change. See the table in Phase 5. |
| 6 Dev tools and tests | Written, partly | Console commands, debug views, 10 automated tests, all data checks. All compile. The tests and the B22 network test have not been run. |

### By element

| Element | Status | Note |
| --- | --- | --- |
| `raiseCosmeticEvent`: host only, `localOnly`, owner exemption, excluded player, radius, rate limit | Written | |
| Rate limiter | Written | Pure function, covered by an automated test. |
| Relay component and `cosmeticRelay` on the PlayerController | Written | Two existing files patched (`AwakenPlayerController.h/.cpp`). |
| Hearing distance for `NPCVoice` and `PlayerBodySound` | **Stub** | Data fallback `fallbackHearingDistance` until R09 names its accessor. |
| Instigator id of a player | Written | `makePlayerInstigatorId` (deterministic GUID, case-insensitive). |
| Instigator id and lookup of an NPC | **Stub** | Returns empty / not found. `NPC_Base.h` is empty and R16 names no accessor yet. |
| `detailTag` for `NPCVoice` and `PlayerBodySound` (G4) | **Not done** | Held until Doc02 §19.2 is decided. |
| Manager actor, update loop, delta clamp, idle and active rates | Written | Not spatially loaded, destroyed on a dedicated server, one per world. |
| Weather blend from the mixed look, strength scaling, settle window | Written | |
| Hard snap on the first read with Time and Weather both ready, on a clock jump (`skipSerial`) and on `Time.SkipEnded` | Written | |
| Snap triggered by `GameFlow.WorldRestored` (B21-IG-6) | **Not done** | The tag does not exist yet (B06's tag file is empty). The first-ready snap stands in. |
| Sun, moon, sky tint, exposure, season grade, night floor | Written | Needs the curve assets (see below). |
| Wetness, snow cover, wind, rain and snow strength, cloud values, star opacity | Written | Written to `MPC_Environment`, which must be created. |
| Lightning (EF4) | Written | R15 and R09 are the consumers (not done). |
| Zone stack and `AEnvironmentZoneVolume` (EF1) | Written | Layered blend; the top two zones are drawn, deeper layers are approximated. |
| Fog (EF3) and hide-sky | Written | |
| Quality presets | Written | `Settings.Changed` does not exist yet: **stub** `notifySettingsChanged()`, engine scalability level stands in. |
| `AWaterBody`: swim volumes, ice collisions, ice look | Written | Extra volumes are added by tagging components `SwimVolume` or `IceCollision`. |
| Registration with Weather by `bodyId` and with the local registry | Written | |
| The five queries and `getGroundTypeAt` | Written | |
| Ice (C.3) | Written, **as built** | Follows Weather's `iceSolid` (messages, `isWaterFrozen`, one reconcile timer). The margin lives in Weather. See the note in the Ice section. |
| **The Sea never freezes (G13)** | Written, docs updated | `AWaterBody::freezes()` is false on the Sea, whatever `canFreeze` says. |
| Lift of a swimmer onto new ice | **Stub** | `AWaterBody` computes the point and uses `TeleportTo`. R07's own call does not exist yet (G8). |
| Enter and leave: per-actor counting, delayed exit, splash | Written | The re-entry delay debounces the exit, so Entered and Exited stay paired. |
| Ground type map asset and `getGroundTypeAt` | Written | |
| Ground map editor baker | Written | Trace-based, console command `Awaken.Ground.Bake`. The map itself is **not baked**. |
| Bulk `sampleGroundTypes` | **Not done** | Wait for B17, as the guide says. |
| Class name in code | Written, **renamed** | The engine's Water plugin already defines `AWaterBody` (UHT error on the first build), so the class is `AAwakenWaterBody` in `AwakenWaterBody.h/.cpp`. The documents keep the spec name `AWaterBody`. |
| Placed `AWeatherWaterBody` replaced in the levels | **Not done** | The project source has no such class; the levels were not available to check. |

### What is not done

1. **Running anything in the engine.** The code builds, but the 10 automated tests, every console command, the editor data checks and the three-machine session of the definition of done have not been run.
2. **Content assets.** `DA_EnvironmentSettings_Default`, `DA_EnvironmentCurves_Default` (moon and sky tint above 0 all day), seven `DA_WeatherPresentation` (one per weather type), `DA_GroundTypeMap_Default` and its bake, `MPC_Environment`, the `DT_CosmeticEvents` import (the numbers in the supplied CSV are placeholders), the quality preset values, and the Primary Asset Type entries in `DefaultGame.ini`.
3. **Level work.** One `AEnvironmentManager` in the persistent level, an `AWaterBody` for every river, stream, lake and sea (ids are assigned by the editor), an `AEnvironmentZoneVolume` for every cave or dungeon.
4. **Phase 5 hand-offs**, which are other frameworks' work: R03, R05, R02, B11, B18, B08, B01, B09, B12, B07, R01, R11, B03, R15, R09, B04, R07, B17, B16.
5. **Shared documents:** the Tag Registry has no `Environment.Ground.*`; Doc02 §19.2 is not updated (G4 fifth field, G11 instigator id); B15 note (optional).
6. **R07:** the ice check before Swim, and its own lift call (G8).
7. **Waiting on other frameworks' names:** hearing distance (R09), NPC id (R16), `Settings.Changed` (B17), `GameFlow.WorldRestored` (B06).
8. **Automated tests that need a world** (environment snap, water enter once, dedicated server, zone volume, settle window). Only the pure-logic tests are written.
9. **Designer confirmations still open:** G3 (EF1 wording says B15), G4, G11, G12.

### Gap status (Nov 9, 2026)

| # | Status |
| --- | --- |
| G1 | **Answered.** B14 amended (B21-IG-1): the queries take the `BodyId`. The code uses them. |
| G2 | **Answered.** B19 §3.4 amended (B21-IG-2). Relay component built. |
| G3 | Decided Nov 6 (B21 owns the volume) and built. EF1 still says B15, so the designer must confirm and amend EF1. |
| G4 | **Open.** `NPCVoice` and `PlayerBodySound` are not wired; no fifth field was added. |
| G5 | **Answered, differently from the draft.** As built it is `UShelterComponent` on the Character (B14 and B19 amended, B21-IG-5). The PlayerState byte is dropped. B21 builds nothing for it. |
| G6 | **Amended** (B21-IG-6): the snap is triggered by `GameFlow.WorldRestored`, with no new B16 gate. The tag does not exist yet, so the first-ready snap stands in. |
| G7 | **Answered.** `UWaterRegistrySubsystem` built, B19 amended (B21-IG-7). |
| G8 | **Interim.** `AWaterBody` computes the lift point and uses `TeleportTo`. R07 has not been changed. |
| G9 | **Partly solved.** The jump counter is read from the public `skipSerial`, and the `Weather.Changed` tag exists. Hearing distance and NPC id are stubs. |
| G10 | **Answered.** B14 amended (B21-IG-10): the messages carry the `BodyId` and fire when the ice-solid flag changes. The body reads its initial state with `isWaterFrozen` and then follows the messages. |
| G11 | **Built** (`makePlayerInstigatorId`). Doc02 §19.2 is not updated. |
| G12 | **Open.** Droplets after leaving water need a trigger from R07 or B04 (B21-IG-12 names `Locomotion.StateChanged`). |
| G13 | **Decided Nov 9: the Sea never freezes.** See the decision below. |

### G13 decision: the Sea never freezes

**The question.** The guide asked whether the Sea freezes (B14 "open question 6") and whether `isFreezing` should test the season alone or the body too. The registration data has a `canFreeze` flag per body, and the Sea's value was left open.

**Decision (Nov 9, 2026, designer): only rivers, streams and lakes freeze; the sea never does.** The consequences:

1. `AWaterBody::freezes()` is `canFreeze` and `kind` is not `Sea`. Registration with Weather, the ice timer, the ice collision, `isFreezing` and `Water.Entered.isFreezing` all read it. The checkbox is ignored on the Sea, and the editor warns if it is ticked.
2. `isFreezing(location)` is true only in a body that freezes, in Winter or the Snowy block. In the sea it is always false, so a player in the sea takes no freezing-water immersion illness. This agrees with Weather's `isWaterFreezing(bodyId)`.
3. The sea still washes blood off (B03), still has a swim volume and no current, and still returns the sea ground tag.
4. Streams count as rivers for freezing. A designer can still untick `canFreeze` on a river, stream or lake that must stay open.
5. B14 and B21 were amended for this (B21-IG-13): see their amendment sections.

## 1. What you are building

| Part | Class | Runs on | Job |
| --- | --- | --- | --- |
| A | `UCosmeticEventSubsystem` (world subsystem) | Every machine | The host sends cosmetic events to clients in range; every machine re-raises them as the local message `Cosmetic.Received` |
| B | `AEnvironmentManager` (actor, one per world, in the persistent level) | Every machine, never a dedicated server | Reads Time (R12) and Weather (B14) and draws sun, moon, sky, clouds, fog, post-process, wind, wetness, snow cover and the lightning light pulse, and applies cave and dungeon zone looks, with its own zone volume actor, through `pushZone` and `popZone` |
| C | `AWaterBody` (placed actor, streamed cells) | Every machine | Swim volume, current, ice look and ice collision, replaces `AWeatherWaterBody` of B14 |

Nothing in Parts A and B changes a gameplay result. If every cosmetic event were lost, the game would play the same with fewer sparks and sounds. Part C is different: the current, the ice collision and the water messages affect movement and illness, so every machine must compute them from replicated state alone.

## 2. Translating the spec into project code style

Doc B21 uses PascalCase names such as `RaiseCosmeticEvent` and `bFreezing`. Doc02 §20 overrides that for all code, so write the names below. Spec prose names stay as they are in docs and tags.

| Spec says | Write in code | Rule |
| --- | --- | --- |
| `S_CosmeticEvent` | `FS_CosmeticEvent` (shows as `S_CosmeticEvent`) | §20.2 struct prefix |
| `RaiseCosmeticEvent`, `GetFlowAt`, `IsLocationInWater` | `raiseCosmeticEvent`, `getFlowAt`, `isLocationInWater` | §20.1 camelCase functions |
| `EventTag`, `Location`, `Instigator`, `Magnitude` | `eventTag`, `location`, `instigator`, `magnitude` | §20.1 camelCase members |
| `bFreezing`, `bFrozenSurface` | `isFreezing`, `isFrozenSurface` | §20.1 no `b` prefix |
| `E_WaterKind` values | `River`, `Stream`, `Lake`, `Sea` | Enum values stay PascalCase |
| `Cosmetic.Received` (tag string) | `T_Cosmetic_Received` (C++ variable) | Tag string unchanged, variable gets `T_` |
| `DT_`, `DA_`, `MPC_` | Unchanged | §2 |

Braces: `if(x){` with no spaces, closing `}` alone on its line, `}else{` joined (§20.4). Engine overrides such as `BeginPlay` and `Tick` keep their engine names (§20.5).

## Prerequisites

Part A can start at once because it needs nothing but the message plugin; Parts B and C need the Time and Weather frameworks to exist, even as stubs. Do the phases in order, and stop at each check before moving on.

| Needed | From | Used by | If missing |
| --- | --- | --- | --- |
| Gameplay Message Subsystem (GameplayMessageRouter plugin) enabled | Doc02 §1 | A (re-raising `Cosmetic.Received`), B, C | Hard stop; enable it first |
| `UTimeSubsystem` on every machine: `getCurrentTimeOfDay`, `getCurrentPhase`, `getCurrentSeason`, `isSnowyBlockActive`, `isGroupSleepSkipRunning`; messages `Time.PhaseChanged`, `Time.SeasonChanged`, `Time.SkipStarted`, `Time.SkipEnded` | R12 | B | Stub: fixed clock plus a debug slider |
| `UWeatherSubsystem` and its replicated carrier: `getCurrentWeather`, `getRainStrength`, `getSnowStrength`, `getSnowLevel`, `getIceLevel`; message `Weather.Changed(OldType, NewType)`; `E_WeatherType` | B14, B19 §3.1 | B, C | Stub: a struct of the same values set by a console command |
| Per-body state `S_WaterBodyState` (`BodyId`, `iceLevel`, `riverStrength`) and registration of bodies | B14 §3.2 | C | See gap G1 in the last section |
| Connected players and `PlayerIdentity`, `MaxPlayers` = 8 (data) | B20, B05 | A | Loop over `AGameStateBase::PlayerArray` |
| Loading cover and sleep fade (`Time.SkipStarted`, `Time.SkipEnded`, loading gates) | B16, B17 | B (hard start) | Snap with no cover; accept a visible pop in dev |
| `Settings.Changed` message and the graphics preset | B17 §3.13 | B | Read the engine scalability level |
| Listeners: `UVFXSubsystem`, `UAudioSubsystem` | R15, R09 | A (first consumers) | Use the debug listener in Phase 6 |
| The local player's shelter value, for R15 and R09 (B21 itself does not read it) | B14 §3.7 (EF2, PROPOSED). Replication is not stated in the B14 of Framework\_v9 | R15, R09 | See gap G5 |

The three outputs other frameworks wait on are the message `Cosmetic.Received` (R15, R09, B04), `AWaterBody` with `isLocationInWater` and `getFlowAt` (R07, B12, B17), and `Water.Entered` and `Water.Exited` (B03). Part A and Part C come first for that reason.

## Build order

1. **Phase 1, Foundations.** Folders, enums, struct, tags, log categories. Compiles with no behaviour.
2. **Phase 2, Part A, the cosmetic event channel.** Unblocks R15, R09, B04 and every caller in the callers table.
3. **Phase 3, Part B, the environment manager.** Presentation only; nothing else blocks on it. It includes the zone volume actor for caves and dungeons (gap G3).
4. **Phase 4, Part C, water bodies and the ground type map.** Unblocks R07 swim, B03 immersion, B12 currents and the B17 map. Parts B and C are independent: if R07 is waiting on swimming, do Part C before Part B. Part C also has two passes (see the end of the Phase 4 steps): the swim volume, registry and messages need no B14 state, so R07 can start on them before gap G1 is answered.
5. **Phase 5, Hand-offs.** Each caller framework raises its events and reads the queries.
6. **Phase 6, Dev tools and tests.** The B22 command, debug views and the rate test. Add each piece as you build its phase, not at the end.

## Phase 1: Foundations

Phase 1 produces a module that compiles with the types, tags and log categories of all three parts and does nothing at run time. Every later phase adds files to this skeleton.

1. **Check for name collisions.** The spec asks for this at implementation time. Search the project for every class, struct, enum, tag and asset name in the table below before creating anything.
2. **Create the folder tree.** Doc02 §20.3 gives one file per category, named with the framework. The folder name `CosmeticEnvironmentFramework` is PROPOSED; the spec names no folder. The same tree is repeated under `Public/` and `Private/`.
3. **Write the files below.** The layout replaces the flat file list in B21 section 10, which predates §20.3.
4. **Declare the log categories** `LogAwakenCosmetic` (Part A) and `LogAwakenEnvironment` (Parts B and C), the names B22 expects.
5. **Add the tags** in code and in `DefaultGameplayTags.ini`, with identical strings.
6. **Compile.** Nothing else in this phase can fail at run time.

### Files to create

| Path under `Public/CosmeticEnvironmentFramework/` | Holds |
| --- | --- |
| `00Enums/E_CosmeticEnvironmentFramework.h` | `E_WaterKind`: `River`, `Stream`, `Lake`, `Sea` |
| `01Structs/S_CosmeticEnvironmentFramework.h` | `FS_CosmeticEvent`, `FS_CosmeticEventRule`, `FS_WeatherLook`, `FS_EnvironmentZoneSettings`, `FS_WaterEnteredMessage`, `FS_WaterExitedMessage`, `FS_LightningFlashMessage` |
| `02Tags/T_CosmeticEnvironmentFramework.h` and `.cpp` | Every `T_` variable of the tag list below |
| `03Interfaces/` | Empty. B21 defines no interface |
| `04Delegates/D_CosmeticEnvironmentFramework.h` | Empty until a delegate is needed (for example `FD_ZoneBlendFinished`) |
| `CosmeticEventSubsystem.h` and `.cpp` | `UCosmeticEventSubsystem` (Phase 2) |
| `CosmeticEventRelayComponent.h` and `.cpp` | Client call on the PlayerController (Phase 2, see gap G2) |
| `EnvironmentManager.h` and `.cpp` | `AEnvironmentManager` (Phase 3) |
| `EnvironmentZoneVolume.h` and `.cpp` | `AEnvironmentZoneVolume` (Phase 3, see gap G3) |
| `EnvironmentData.h` | `UDA_WeatherPresentation`, `UDA_EnvironmentCurves`, `UDA_EnvironmentSettings` (Phase 3) |
| `WaterBody.h` and `.cpp` | `AWaterBody` (Phase 4) |
| `GroundTypeMap.h` and `.cpp` | `UDA_GroundTypeMap`, `getGroundTypeAt` (Phase 4) |

**As built (Nov 9).** The project already had empty files in `CosmeticEventsEnvironmentPresentationFramework/`, so the code uses that folder and its file names instead of the proposed `CosmeticEnvironmentFramework`: `E_`, `S_` and `T_` files as above; `EnvironmentData.h` is split into `DA_EnvironmentSettings`, `DA_EnvironmentCurves` and `DA_WeatherPresentation`; the ground map is `DA_GroundTypeMap`. **Name collision (first build, Nov 9).** The step above that says to check for collisions caught one late: UE 5.8's Water plugin has its own `AWaterBody`. The code class is `AAwakenWaterBody`, file `AwakenWaterBody.h/.cpp`; `WaterBody.h/.cpp` are not used and must be deleted. Wherever this guide says `AWaterBody`, it means the spec name.

Added beside the list: `CosmeticEnvironmentLog`, `CosmeticEnvironmentMath` (pure functions), `CosmeticEnvironmentValidation`, `EnvironmentZoneStack`, `EnvironmentSources` (the two wrapper functions that read Time and Weather), `WaterRegistrySubsystem`, `EnvironmentManagerEffects.cpp`, `CosmeticEnvironmentCheatCommands.cpp` and `Tests/CosmeticEnvironmentTests.cpp`. `03Interfaces` and `04Delegates` were not created, because B21 needs neither.

Content assets are created in the editor, not in code: `DT_CosmeticEvents`, one `DA_WeatherPresentation` instance per weather type, `DA_EnvironmentCurves`, `MPC_Environment`, `DA_GroundTypeMap`.

The Data Asset classes follow Doc02 §19.8. `DT_CosmeticEvents` is a data table because it holds only names and numbers. The weather looks and curves are Primary Data Assets because they point at curve assets.

### The event struct

The four fields of Doc02 §19.2 and nothing more. A fifth field needs a change to Doc02 §19.2 (see gap G4). `NPCVoice` and `PlayerBodySound` are the two events that need one, because the spec gives each a second tag (a voice line, a sound kind).

```cpp
USTRUCT(BlueprintType)
struct FS_CosmeticEvent{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag eventTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FVector location = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGuid instigator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float magnitude = 0.0f;
};
```

`instigator` is one stable id (Doc02 §19.3). An empty GUID means none. The two sources are not the same type. `NPCId` is a GUID (R16), but `PlayerIdentity` is the Epic Online Services account id, with a marked local fallback id when there is no platform account (B05). A raw `FGuid` cannot hold that. PROPOSED handling (gap G11): the field stays one `FGuid`. For an NPC it is the `NPCId` itself. For a player it is a deterministic GUID built from the `PlayerIdentity` string (for example with `FGuid::NewDeterministicGuid`), so it is the same on every machine and fits the four-field rule. Put both conversions in one small helper, `makeInstigatorId`, shared by the callers and by `findInstigatorActor`.

The data table row for Part A:

```cpp
USTRUCT(BlueprintType)
struct FS_CosmeticEventRule : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float relevanceRadius = 3000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 maxPerSecondPerArea = 8;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool readsHearingDistance = false;
};
```

The two numbers are placeholders: numbers are data and the spec gives none. `readsHearingDistance` is true for `NPCVoice` and `PlayerBodySound`, whose radius is the one hearing distance owned by Doc R09 (B21 A.2 and the two voice amendments). The table's row name is the full tag string (for example `Cosmetic.Event.Combat.Hit`), because leaf names can repeat across roots. A tag with no row of its own uses the row named `Default`. If the table import rejects dots in row names, use underscores in both the row names and `findRule`.

### Tags to declare

B21 A.4 lists example leaves. Declare only the leaves that the Tag Registry already names, and add a leaf later when its owner needs it (a new effect is a leaf and a data row, not code).

| Root | Leaves to declare now |
| --- | --- |
| `Cosmetic.Received` | (message tag, no children) |
| `Cosmetic.Event.Combat.*` | `Hit`, `ArmorBroken` |
| `Cosmetic.Event.Craft.*` | `Started`, `Finished` |
| `Cosmetic.Event.Interaction.*` | `Door`, `Grab`, `ToggleChanged`, `Harvested`, `ItemDropped`, `NPCVoice` |
| `Cosmetic.Event.Building.*` | `PiecePlaced`, `LinkPlaced`, `PacketSent` |
| `Cosmetic.Event.AI.*` | `ThreatWarned`, `ZoneCleared` |
| `Cosmetic.Event.Carry.*` | `Picked`, `Dropped` |
| `Cosmetic.Event.World.*` | `Splash`, `Break` |
| `Cosmetic.Event.Survival.*` | `PlayerBodySound` |
| `Water.*` | `Entered`, `Exited` |
| `Environment.*` | `LightningFlash` |

The names in B21 A.4 that the registry does not have (`Combat.Blood`, `Combat.Death`, `Combat.WeaponBroke`, `Building.PieceCollapsed`, `Building.BlueprintStep`, `World.Collapse`) are examples. Do not declare them until a caller needs one and the Tag Registry is updated.

Header and source, in the style of Doc02 §20.2:

```cpp
// T_CosmeticEnvironmentFramework.h
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Received);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_Combat_Hit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cosmetic_Event_World_Splash);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Water_Entered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Water_Exited);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Environment_LightningFlash);

// T_CosmeticEnvironmentFramework.cpp
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Received, "Cosmetic.Received");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_Combat_Hit, "Cosmetic.Event.Combat.Hit");
UE_DEFINE_GAMEPLAY_TAG(T_Cosmetic_Event_World_Splash, "Cosmetic.Event.World.Splash");
UE_DEFINE_GAMEPLAY_TAG(T_Water_Entered, "Water.Entered");
UE_DEFINE_GAMEPLAY_TAG(T_Water_Exited, "Water.Exited");
UE_DEFINE_GAMEPLAY_TAG(T_Environment_LightningFlash, "Environment.LightningFlash");
```

Repeat the pair for every leaf in the table. Add the same strings to `DefaultGameplayTags.ini` so designers can pick them in data tables.

### The other structs

These carry data, not behaviour. Their fields are the payloads of the Communication Contract (B21 section 8).

| Struct | Fields | Used by |
| --- | --- | --- |
| `FS_WaterEnteredMessage` | `actor`, `kind` (`E_WaterKind`), `isFreezing`, `isFrozenSurface` | `Water.Entered`, server only |
| `FS_WaterExitedMessage` | `actor`, `kind` | `Water.Exited`, server only |
| `FS_LightningFlashMessage` | `direction` (vector), `distance` (float) | `Environment.LightningFlash`, local. The distance field is new (EF4) |
| `FS_WeatherLook` | cloud coverage, cloud density, fog density, light scale, sky tint, wind, wetness target | One per weather type (Phase 3) |
| `FS_EnvironmentZoneSettings` | post-process settings, fog settings, hide-sky flag, `blendSeconds` | `pushZone` (Phase 3, EF1). Field list PROPOSED, and owned by B21 because B21 owns the zone volume (gap G3) |

**Check before moving on:** the project compiles; the tag picker in the editor lists every leaf above; `LogAwakenCosmetic` and `LogAwakenEnvironment` can be set to `Verbose` from the console.

**Status (Nov 10):** the project compiles and links. The tag picker and the log categories have not been checked in the editor yet.

## Phase 2: Part A, the cosmetic event channel

At the end of this phase a server call to `raiseCosmeticEvent` makes `Cosmetic.Received` fire on every machine whose player is in range, once, unreliably, and never twice. Build it in this order.

1. **Create `DT_CosmeticEvents`.** A data table with row struct `FS_CosmeticEventRule`. One row per leaf tag from Phase 1, row name equal to the full tag string, plus a row named `Default` that applies when a tag has no row of its own. Set `readsHearingDistance` on `NPCVoice` and `PlayerBodySound`. Reference the table from a soft pointer in a project settings class (PROPOSED; any config route works).
2. **Write `UCosmeticEventSubsystem`** as a `UWorldSubsystem`. It exists on every machine, including a listen server and offline play. It has no tick: the rate limiter prunes its records when an event is raised.
3. **Write the relay component** `UCosmeticEventRelayComponent` and put it on every `APlayerController` (gap G2 explains why a component).
4. **Write the public call** `raiseCosmeticEvent`, the four steps after the raise (select, send, play on the host, receive) and `deliverLocally`.
5. **Write the instigator lookup** that listeners use.
6. **Test with three windows**: one listen server and two clients.

### The subsystem

```cpp
UCLASS()
class UCosmeticEventSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Safe on any machine. ownerPlayer and excludePlayer are never sent.
    // ownerPlayer is exempt from the radius. excludePlayer never receives the event.
    UFUNCTION(BlueprintCallable)
    void raiseCosmeticEvent(const FS_CosmeticEvent& event, AController* ownerPlayer = nullptr, AController* excludePlayer = nullptr, bool localOnly = false);

    // Called by the relay component on a client, and by the loop below for the local player.
    void deliverLocally(const FS_CosmeticEvent& event);

    // Null when the actor is not loaded on this machine (B21 A.5).
    AActor* findInstigatorActor(const FS_CosmeticEvent& event) const;

#if !UE_BUILD_SHIPPING
    // Test-only counters for the B22 test: events that passed the limiter, and sends to players.
    int32 testEventsSent = 0;
    int32 testPlayerSends = 0;
#endif

private:
    const FS_CosmeticEventRule* findRule(const FGameplayTag& eventTag) const;
    float resolveRadius(const FS_CosmeticEventRule& rule) const;
    bool isRateLimited(const FS_CosmeticEvent& event, float radius, int32 maxPerSecond);
    bool isInsideRadius(const APlayerController* controller, const FVector& location, float radius) const;
    void sendToPlayer(APlayerController* controller, const FS_CosmeticEvent& event);

    UPROPERTY()
    TObjectPtr<UDataTable> ruleTable;

    TMap<FGameplayTag, TArray<FS_RecentSend>> recentByTag;
};
```

`Initialize` and the `override` are engine names, kept as they are (Doc02 §20.5). `FS_RecentSend` is a plain struct (not a `USTRUCT`) declared above the class in the same header: `struct FS_RecentSend{ double time; FVector location; };`.

### Raising an event

The call is a short run of guards followed by the send loop. Write the body to match it.

```cpp
void UCosmeticEventSubsystem::raiseCosmeticEvent(const FS_CosmeticEvent& event, AController* ownerPlayer, AController* excludePlayer, bool localOnly){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    if(localOnly){
        deliverLocally(event);
        return;
    }
    if(world->GetNetMode() == NM_Client){
        UE_LOG(LogAwakenCosmetic, Verbose, TEXT("Client call ignored for %s; pass localOnly for local feedback"), *event.eventTag.ToString());
        return;
    }
    const FS_CosmeticEventRule* rule = findRule(event.eventTag);
    if(rule == nullptr){
        UE_LOG(LogAwakenCosmetic, Warning, TEXT("No rule for %s"), *event.eventTag.ToString());
        return;
    }
    const float radius = resolveRadius(*rule);
    if(isRateLimited(event, radius, rule->maxPerSecondPerArea)){
        return;
    }
#if !UE_BUILD_SHIPPING
    testEventsSent++;
#endif
    for(FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it){
        APlayerController* controller = it->Get();
        if(controller == nullptr){
            continue;
        }
        if(controller == excludePlayer){
            continue;
        }
        const bool isOwner = (controller == ownerPlayer);
        if(isOwner == false && isInsideRadius(controller, event.location, radius) == false){
            continue;
        }
        sendToPlayer(controller, event);
    }
}
```

| Rule from the spec | Where it is in the code |
| --- | --- |
| A.2 Offline: the same call plays locally | A standalone game is not `NM_Client`, has one local controller, and `sendToPlayer` delivers to it directly. No special branch |
| A.2 Only the host raises | A client that calls without `localOnly` returns silently. A client that wants its own feedback passes `localOnly` |
| A.2 Limited by distance | `isInsideRadius` measures from the player's pawn. A player with no pawn is skipped unless they are the owner |
| A.2 Rate limited, per area | `isRateLimited` runs before any send, so a dropped event is also dropped on the host |
| A.2 Unreliable, never resent | The relay call is `Unreliable` and nothing retries it |
| A.5 Owner exemption (Index A112) | `isOwner` bypasses the radius only. The rate limit and the radius stay data. So in a crowd fight the limit can still drop the victim's own hit. B21 A.5 does not say otherwise; if the designer wants the hit flash guaranteed, skip `isRateLimited` for the owner (a one-line change) |
| A.3 step 4, the host plays too | The host's controller is in the same loop. `sendToPlayer` sees `IsLocalController()` and calls `deliverLocally`, not an RPC |

### Rule lookup and the send step

`findRule` looks up the row named by the full tag string and falls back to `Default`. `sendToPlayer` delivers directly to the local controller and otherwise calls the relay component.

```cpp
const FS_CosmeticEventRule* UCosmeticEventSubsystem::findRule(const FGameplayTag& eventTag) const{
    if(ruleTable == nullptr){
        return nullptr;
    }
    const FS_CosmeticEventRule* rule = ruleTable->FindRow<FS_CosmeticEventRule>(FName(*eventTag.ToString()), TEXT("findRule"), false);
    if(rule != nullptr){
        return rule;
    }
    return ruleTable->FindRow<FS_CosmeticEventRule>(FName("Default"), TEXT("findRule"), false);
}

void UCosmeticEventSubsystem::sendToPlayer(APlayerController* controller, const FS_CosmeticEvent& event){
#if !UE_BUILD_SHIPPING
    testPlayerSends++;
#endif
    if(controller->IsLocalController()){
        deliverLocally(event);
        return;
    }
    UCosmeticEventRelayComponent* relay = controller->FindComponentByClass<UCosmeticEventRelayComponent>();
    if(relay == nullptr){
        UE_LOG(LogAwakenCosmetic, Warning, TEXT("No relay component on %s"), *GetNameSafe(controller));
        return;
    }
    relay->clientReceiveCosmeticEvent(event);
}
```

### The rate limiter

Keep the sends of the last second for each tag. An event is dropped when the number of recent sends of that tag within `radius` of the new event reaches `maxPerSecondPerArea`. "Per area" means the relevance radius around the event position (A.2). Use real time, not game time, because a crowd fight is a network problem and the game clock may be paused or skipped.

```cpp
bool UCosmeticEventSubsystem::isRateLimited(const FS_CosmeticEvent& event, float radius, int32 maxPerSecond){
    const double now = GetWorld()->GetRealTimeSeconds();
    TArray<FS_RecentSend>& recent = recentByTag.FindOrAdd(event.eventTag);
    recent.RemoveAll([now](const FS_RecentSend& entry){
        return now - entry.time > 1.0;
    });
    int32 sameArea = 0;
    for(const FS_RecentSend& entry : recent){
        if(FVector::DistSquared(entry.location, event.location) <= radius * radius){
            sameArea++;
        }
    }
    if(sameArea >= maxPerSecond){
        return true;
    }
    recent.Add(FS_RecentSend{now, event.location});
    return false;
}
```

With at most 8 players (B20, data) a plain loop is enough. B21 A.3 says no area-of-interest system is needed.

### The relay component

```cpp
UCLASS()
class UCosmeticEventRelayComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UCosmeticEventRelayComponent();

    UFUNCTION(Client, Unreliable)
    void clientReceiveCosmeticEvent(const FS_CosmeticEvent& event);
};
```

In the constructor call `SetIsReplicatedByDefault(true)`. The function body is `clientReceiveCosmeticEvent_Implementation`; the `_Implementation` suffix is generated by Unreal and is an exception to §20.1, as §20.5 allows. It does one thing: `GetWorld()->GetSubsystem<UCosmeticEventSubsystem>()->deliverLocally(event)`.

The spec fixes only the rules, not the engine call (B21 A.3 and section 9). A per-player `Client` call is used instead of a multicast because a multicast would reach clients outside the radius.

### Receiving

`deliverLocally` raises the one local message. Phase 6 adds a short record of received events at this point, for the debug view.

```cpp
void UCosmeticEventSubsystem::deliverLocally(const FS_CosmeticEvent& event){
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    messages.BroadcastMessage(T_Cosmetic_Received, event);
}
```

Listeners register on `T_Cosmetic_Received` and filter by `event.eventTag.MatchesTag(...)`, for a root or a leaf. The rules for listeners (A.5):

- A listener treats the event as optional and never asks the channel anything back.
- A listener that needs the instigator's actor calls `findInstigatorActor`. If it returns null, skip any attach and play at `event.location` when the effect allows.
- The camera (B04) listens for `Cosmetic.Event.Combat.Hit` and explosions. Owner exemption exists so the victim is never dropped by distance. The rate limit can still drop a hit in a crowd (see the note on the owner row above).

`findInstigatorActor` resolves the stable id through the player registry (B05, matching on the `makeInstigatorId` value of each player's `PlayerIdentity`) and the NPC registry (R16, matching on `NPCId`). Neither accessor is named in the specs, so stub it to return null and wire it when those names exist.

### What the channel must not do

- **No history.** A joining player gets nothing from before. A lit fire is replicated state restored by its owner (R15 §3.4), never an event.
- **No saving.** The subsystem registers nothing with Save (Doc00 §9).
- **No ability wrapping.** GAS Gameplay Cues already carry ability effects to every client (R04). Do not raise a cosmetic event for the same effect.
- **No gameplay result.** Raise events only after the result has been applied, and never read one back.

How a caller uses it:

```cpp
FS_CosmeticEvent event;
event.eventTag = T_Cosmetic_Event_Combat_Hit;
event.location = hitLocation;
event.instigator = attackerId;
event.magnitude = hitStrength;
cosmeticEvents->raiseCosmeticEvent(event, victimController);   // victim: exempt from the radius
```

**Check before moving on**

1. Fire one event inside the radius: every listening machine prints `Cosmetic.Received` exactly once.
2. Fire one beyond the radius: none receives it, except the owner when `ownerPlayer` is set.
3. Fire 100 events in one second at one spot: only `maxPerSecondPerArea` arrive.
4. Run offline: the same call plays locally and nothing is sent.
5. Join a third client afterwards: it receives nothing from before.

## Phase 3: Part B, the environment manager

At the end of this phase every machine draws the same sky from the replicated clock and weather, blends weather changes over 30 real seconds, snaps on a hard start, flashes lightning in storms and applies cave looks on request. The manager owns no world state and never writes to Time or Weather.

1. **Create the content assets.** `MPC_Environment` with the scalar parameters `wetness`, `snowCover`, `windStrength`, `rainStrength` and `snowStrength` (plus `windDirection` as a vector). `DA_WeatherPresentation`: seven instances, one per weather type of B14 (clear, cloudy, rain, storm, fog, snow, blizzard), each holding an `FS_WeatherLook`. `DA_EnvironmentCurves`: time-of-day curves for the sun, the moon, the sky tint, the exposure and the season grade. Add `UDA_EnvironmentSettings` (PROPOSED, not in B21 section 10) for the tuning numbers: the idle update rate, the `activeUpdateRate` used while a blend, zone fade or lightning pulse runs, `maxUpdateDeltaSeconds`, `postSnapSettleSeconds`, `blendSeconds` (30, the value of B14 §3.7), the lightning interval and distance ranges, the light pulse length, the wetness rise and dry rates, the default zone blend time (used when a zone's own `blendSeconds` is 0), and the console variable values per graphics preset. Every number is data.
2. **Write `AEnvironmentManager`** with its components (step below).
3. **Place one in the persistent level.** World Partition must never stream it out (decision D1): untick Is Spatially Loaded in its World Partition settings so it sits in the always-loaded set, and add the data check at the end of Phase 6. Do not replicate it.
4. **Read time and weather** through two small wrapper functions in one file, so a stub is a one-file change.
5. **Write the update loop, the blend, the hard start, wetness, lightning, zones and quality.**
6. **Test with the dev time and weather commands of B22.**

### The actor

Give the manager the engine components it drives, so the level needs no other sky objects: two directional light components (sun and moon), a sky atmosphere, a sky light, a volumetric cloud, an exponential height fog, and an unbound post-process component. The star field is a sky material parameter. The lighting technology is left to the implementer by B21 section 9; use the components above unless you choose otherwise.

```cpp
UCLASS()
class AEnvironmentManager : public AActor{
    GENERATED_BODY()

public:
    AEnvironmentManager();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;

    // Called by AEnvironmentZoneVolume, which B21 owns (gap G3).
    void pushZone(const FGuid& zoneId, const FS_EnvironmentZoneSettings& settings);
    void popZone(const FGuid& zoneId);

    // Hard start: no blend (B.3).
    void snapToTarget();

private:
    void updateEnvironment();
    void advanceBlend(float deltaSeconds);
    void advanceZones(float deltaSeconds);
    void applyTime();
    void applyLook();
    void advanceWetness(float deltaSeconds);
    void applySnowCover();
    void writeParameterCollection();
    void applyQuality();
    void refreshUpdateRate();

    FTimerHandle updateTimer;
    FS_WeatherLook currentLook;
    FS_WeatherLook blendFrom;
    float blendElapsed = 0.0f;
    float wetness = 0.0f;
    double lastUpdateTime = 0.0;
    double snapSettleUntil = 0.0;
    float maxUpdateDeltaSeconds = 0.0f;   // loaded from UDA_EnvironmentSettings
};
```

In `BeginPlay`, if the net mode is `NM_DedicatedServer`, destroy the actor and return. Otherwise register the listeners, set `lastUpdateTime` to the current real time (without this the first update sees the whole session as one delta), call `snapToTarget`, apply the quality preset and start `updateTimer` as a looping timer at the idle rate in data (a few updates a second; B.1). The loop is a timer, not `Tick` (Doc02 §5). The host runs it too, because the host is a player.

```cpp
void AEnvironmentManager::updateEnvironment(){
    const double now = GetWorld()->GetRealTimeSeconds();
    const float deltaSeconds = FMath::Clamp(static_cast<float>(now - lastUpdateTime), 0.0f, maxUpdateDeltaSeconds);
    lastUpdateTime = now;
    advanceBlend(deltaSeconds);
    advanceZones(deltaSeconds);
    applyTime();
    applyLook();
    advanceWetness(deltaSeconds);
    applySnowCover();
    writeParameterCollection();
    refreshUpdateRate();
}
```

Two details keep this loop smooth and safe. First, the delta is clamped to `maxUpdateDeltaSeconds`, so a hitch or an alt-tab cannot make wetness or a blend jump. Second, a few updates a second suits the sun, but it would visibly step a 30 second blend, a zone fade, or a flash that lasts a few tenths of a second. `refreshUpdateRate` therefore sets the timer to `activeUpdateRate` while a weather blend, a zone weight change or a lightning pulse is running, and back to the idle rate when all three are done (Doc02 §5: timers run only while something is active). The light pulse is a short curve sampled on these faster updates.

### What each element reads

| Element | Reads | Step |
| --- | --- | --- |
| Sun and moon direction, colour, strength | `getCurrentTimeOfDay` through the curves in `DA_EnvironmentCurves`. Read the unit from R12 and normalise it before sampling | `applyTime` |
| Sky atmosphere and stars | Time and the blended cloud coverage. Star opacity is the night factor times one minus cloud coverage | `applyTime`, `applyLook` |
| Volumetric clouds, height fog | The blended `FS_WeatherLook`. This document owns the global fog and the visibility; R15 draws no fog volumes (EF3) | `applyLook` |
| Post-process exposure and grade | Phase, weather and season grade. The Snowy block uses the winter grade | `applyTime`, `applyLook` |
| Wind | The blended look. Published as `windStrength` and `windDirection` in the collection | `writeParameterCollection` |
| Rain and snow strength | `getRainStrength`, `getSnowStrength` (0 to 100). Written to the collection and read by R15 for its particles; this document spawns none | `writeParameterCollection` |
| Wetness | Rain strength over time (below) | `advanceWetness` |
| Snow cover | `getSnowLevel`, mapped straight to `snowCover`. It rises and melts with the replicated level | `applySnowCover` |

**Night.** The designer approved a night dark enough that a light matters, with a little moonlight so the player is never blind. Put a floor above zero on the moon and sky curves and add a data check that fails the build if the night minimum is zero (Doc02 §19.8).

**Seasons.** Seasons change only the colour grade and the weather weights (approved). Foliage and trees do not change by season. Snow cover comes only from the snow level of B14.

### The weather blend

1. Listen to `Weather.Changed(OldType, NewType)`.
2. On receipt, copy the current mixed look into `blendFrom`, set `blendElapsed` to 0 and use the new type's `DA_WeatherPresentation` as the target. Starting from the current mixed look, not from the old target, is what makes a change that arrives mid-blend continuous (B.3).
3. Each update, add `deltaSeconds` to `blendElapsed`, compute `alpha = clamp(blendElapsed / blendSeconds, 0, 1)` and lerp every value of the look together so nothing pops. `blendSeconds` is 30 and read from data.
4. Scale the target by the rain or snow strength each update, because the strength changes inside a period. Rain and snow strength are 0 to 100: below 35 is light, 35 to 70 normal, above 70 heavy (B14 §3.7).
5. Each update, also compare `getCurrentWeather()` with the target type. If they differ and no `Weather.Changed` explains it (the message was missed, or arrived before the listeners were registered), act as if the message had arrived: start the blend, or snap when inside a settle window (see Hard start).

Storm is heavy rain with wind, blizzard is the strongest snow, and fog mainly changes fog and visibility. They are data rows, not branches in code.

### Hard start: snap, never blend

`snapToTarget` sets the blend to complete, sets sun, sky, look and snow cover to their targets, and sets wetness to the current rain target if it is raining, otherwise 0 (EF6). A zone pushed in the same frame (a pawn that starts inside a cave) jumps to weight 1 instead of fading, because the cover hides it (guide choice). It also sets `snapSettleUntil` to now plus `postSnapSettleSeconds`. It runs on:

| Trigger | Hidden by |
| --- | --- |
| Manager `BeginPlay` after a load, a join or a reconnect | The loading cover (B16). A cover gate that waits for the snap is needed (gap G6) |
| `Time.SkipEnded` after a group sleep | The sleep fade (B17). Snap inside the handler, in the same frame. The fade-in has only just started |
| A clock jump with no fade (a B22 time command) | Nothing. Accept a visible pop in dev builds. Detect it with the jump counter that R12's clock sync carries (no accessor is named; gap G9) or, if it is not exposed, by a change larger than one update could produce. A dev-command skip sets no skip state and raises no `Time.SkipEnded` (R12 §3.7) |

While a group sleep skip is running (`isGroupSleepSkipRunning`, or from `Time.SkipStarted` until the snap), a `Weather.Changed` must only record the new target and must not start a 30 second blend, because the host resolves the skipped hours in one frame.

Also hold a settle window after every snap. Time and Weather replicate on different carriers, and R12 orders `Time.SkipEnded` only against the other Time messages, so the weather state can reach a client just after `Time.SkipEnded`. While `now < snapSettleUntil`, a `Weather.Changed` or a self-correction (blend step 5) snaps to the target instead of blending (gap G10).

### Wetness

Wetness is a number from 0 to 1 integrated locally from the replicated rain strength. It rises while it rains, at a rate that grows with the strength, and falls slowly after rain stops. It is written to `MPC_Environment`, so a new wet surface is a material change. It is never saved and never sent. Two machines can differ by a few seconds because each integrates on its own; that is cosmetic and accepted (EF6).

### Lightning

1. While the weather type is Storm, schedule the next flash from a random interval in data. Use a real-time timer. Stop scheduling as soon as the type changes.
2. At the flash, pick a direction and **one distance** from the range in data, once per flash, so the bolt and the thunder agree (EF4).
3. Play a short pulse of sky light, a few tenths of a second. This document owns the light pulse only.
4. Raise the local message `Environment.LightningFlash` with `FS_LightningFlashMessage{direction, distance}`. R09 delays the thunder by the distance (R09 §3.10). R15 plays the bolt as a `VFX.Source.Weather` effect at that direction and distance.
5. Flashes are not synchronised between machines and never reach the ground. Nothing gameplay-related happens.

### Shelter and indoors

This document does not read the shelter value (EF2). It publishes the weather parameters. What changes for a sheltered player is done by R15 (particles) and R09 (sound), each from the local player's own value. Implement nothing here. B14 replicates that value to its owner and adds a local accessor, so R15 and R09 read it on their own machine (gap G5, decided Nov 6).

### Caves and dungeons (EF1)

A cave or dungeon is a flagged sublevel and counts as indoors. Its look comes from zones. EF1 says Doc B15 supplies the client-local zone volume, but the B15 of Framework\_v9 has none, so this guide places it in B21 (gap G3, decided Nov 6, PROPOSED until EF1 is amended). The volume, `AEnvironmentZoneVolume`, calls `pushZone(zoneId, settings)` when the local player enters and `popZone(zoneId)` when the player leaves. Build the manager side first and test it with a debug command, then the volume below.

- Keep a stack of active zones (B.7). Each has a blend weight that moves toward 1 on push and toward 0 on pop over the zone's own `blendSeconds`, or the default in data when that is 0.
- The most recently pushed zone is on top and wins, so zones can nest. `popZone` removes the zone with that id from any position in the stack, and the others keep their order. A `popZone` for an unknown id is ignored. A `pushZone` for an id already in the stack updates its settings and does not add a second entry.
- Blend the zone's post-process settings (a second post-process component whose weight follows the zone weight), its fog settings, and, when the hide-sky flag is set, fade out the atmosphere, clouds and sky light.
- The environment keeps running during a cinematic scene. A scene never overrides time or weather (B.7).

B21 names `pushZone` and `popZone` but not their parameters (gap G3). The signatures in this guide are PROPOSED until EF1 is amended.

### The zone volume actor

`AEnvironmentZoneVolume` derives from `AVolume`, so a designer shapes the brush to fit the cave. It carries a stable `zoneId` (Doc02 §19.3 kind 1; the data check fails the build on an empty or duplicate id) and the settings of the look inside. It is not replicated and not saved. It destroys itself on a dedicated server and on every other machine reacts only to that machine's own pawn.

```cpp
UCLASS()
class AEnvironmentZoneVolume : public AVolume{
    GENERATED_BODY()

public:
    AEnvironmentZoneVolume();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
    FGuid zoneId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
    FS_EnvironmentZoneSettings settings;

private:
    UFUNCTION()
    void onBeginOverlap(AActor* overlappedActor, AActor* otherActor);

    UFUNCTION()
    void onEndOverlap(AActor* overlappedActor, AActor* otherActor);

    UFUNCTION()
    void onPossessedPawnChanged(APawn* oldPawn, APawn* newPawn);

    void tryInitialCheck();
    bool isLocalPlayerPawn(const AActor* actor) const;
    AEnvironmentManager* findManager() const;
    void enterZone();
    void leaveZone();

    FTimerHandle initialCheckTimer;
    bool inside = false;
};
```

The functions that carry the rules:

```cpp
void AEnvironmentZoneVolume::BeginPlay(){
    Super::BeginPlay();

    if(GetNetMode() == NM_DedicatedServer){
        Destroy();
        return;
    }

    OnActorBeginOverlap.AddDynamic(this, &AEnvironmentZoneVolume::onBeginOverlap);
    OnActorEndOverlap.AddDynamic(this, &AEnvironmentZoneVolume::onEndOverlap);

    // Overlap events do not fire for a pawn that is already inside, so look once the local pawn exists.
    GetWorldTimerManager().SetTimer(initialCheckTimer, this, &AEnvironmentZoneVolume::tryInitialCheck, 0.5f, true);
}

void AEnvironmentZoneVolume::EndPlay(const EEndPlayReason::Type reason){
    GetWorldTimerManager().ClearTimer(initialCheckTimer);
    leaveZone();
    Super::EndPlay(reason);
}

void AEnvironmentZoneVolume::tryInitialCheck(){
    APlayerController* controller = GetWorld()->GetFirstPlayerController();
    if(!controller || !controller->GetPawn()){
        return;
    }

    GetWorldTimerManager().ClearTimer(initialCheckTimer);
    controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &AEnvironmentZoneVolume::onPossessedPawnChanged);

    if(IsOverlappingActor(controller->GetPawn())){
        enterZone();
    }
}

void AEnvironmentZoneVolume::onPossessedPawnChanged(APawn* oldPawn, APawn* newPawn){
    if(oldPawn){
        leaveZone();
    }

    if(newPawn && IsOverlappingActor(newPawn)){
        enterZone();
    }
}

void AEnvironmentZoneVolume::onBeginOverlap(AActor* overlappedActor, AActor* otherActor){
    if(isLocalPlayerPawn(otherActor)){
        enterZone();
    }
}

void AEnvironmentZoneVolume::onEndOverlap(AActor* overlappedActor, AActor* otherActor){
    if(isLocalPlayerPawn(otherActor)){
        leaveZone();
    }
}

bool AEnvironmentZoneVolume::isLocalPlayerPawn(const AActor* actor) const{
    const APawn* pawn = Cast<APawn>(actor);
    return pawn && pawn->IsLocallyControlled();
}

AEnvironmentManager* AEnvironmentZoneVolume::findManager() const{
    return Cast<AEnvironmentManager>(UGameplayStatics::GetActorOfClass(this, AEnvironmentManager::StaticClass()));
}

void AEnvironmentZoneVolume::enterZone(){
    if(inside){
        return;
    }

    AEnvironmentManager* manager = findManager();
    if(!manager){
        return;
    }

    inside = true;
    manager->pushZone(zoneId, settings);
}

void AEnvironmentZoneVolume::leaveZone(){
    if(!inside){
        return;
    }

    inside = false;
    AEnvironmentManager* manager = findManager();
    if(manager){
        manager->popZone(zoneId);
    }
}
```

`OnActorBeginOverlap`, `OnActorEndOverlap`, `OnPossessedPawnChanged` and `IsOverlappingActor` are engine names (Doc02 §20.5). Five rules sit behind the code:

- **Local pawn only.** `IsLocallyControlled` is true for the host's pawn and an offline player's pawn, and false for other players, NPCs and thrown items. Actor-level overlap events fire once per actor however many of its components touch the brush, so this volume needs no counting (unlike the swim volumes of Phase 4). The `inside` flag makes a repeated enter or leave harmless.
- **Starting inside.** A load, a join or a respawn can place the pawn inside the brush without an overlap event. The timer waits for the local pawn, checks once, and stops. It runs only until then (Doc02 §5). The check happens behind the loading cover (gap G6), so the manager shows the zone at full weight at once.
- **Respawn.** A destroyed pawn ends its overlaps. `onPossessedPawnChanged` leaves the zone and checks the new pawn.
- **Unload.** Streaming can unload the volume while the player is inside. `EndPlay` pops the zone so it cannot stay on the stack.
- **Not indoors.** The volume does not feed the shelter value or the cold exposure. A cave still counts as indoors through its flagged sublevel (B14 §3.7).

### Quality and cost

Cloud, fog and shadow quality follow the graphics preset of B17 §3.13. On `Settings.Changed`, call `applyQuality`, which sets the console variables listed per preset in `UDA_EnvironmentSettings`. The look must stay readable on the Low preset, because the target is a weak PC. Update rate, blend length and lightning rate are data.

**Check before moving on**

1. Run a time command from dawn to night: sun, moon, stars and tint follow the curves and the night is never black.
2. Change weather from clear to storm: every value blends over 30 seconds with no pop. Change it again at 10 seconds: the second blend starts from the mixed look.
3. Load a save, join a second client and sleep through a night: each ends on the correct look with no visible blend.
4. In a storm, flashes arrive at different times on two machines, and the thunder delay matches the bolt distance.
5. Push two zones, pop the top one, then the other: the look returns to the global sky in steps.
6. Switch to the Low preset: the sky is still readable.
7. Sleep through a night with a weather change during it: the look ends on the right weather with no blend, also when the weather state reaches a client just after `Time.SkipEnded`.
8. Push zone A, then zone B, then pop A: B stays on top and the look does not change. Pop B: the look returns to the global sky.
9. Pause the game for 20 seconds and resume: wetness and blends do not jump.

## Phase 4: Part C, water bodies and the ground type map

At the end of this phase every river, stream, lake and sea is one `AWaterBody` with a swim volume, a current, an ice look and an ice collision, the five queries answer correctly on every machine, and the host raises `Water.Entered` and `Water.Exited`. `AWaterBody` replaces `AWeatherWaterBody` of B14, so delete or redirect that class.

**Status (Nov 9):** written. The project source has no `AWeatherWaterBody` class, so there is nothing to delete in code; check the levels for placed instances. **The Sea never freezes** (decided Nov 9, G13): only rivers, streams and lakes freeze.

1. **Write `AWaterBody`** with its components and fields.
2. **Register it** with the weather subsystem and a local registry, so the queries can find it.
3. **Write the five queries** of C.2.
4. **Write the ice logic** with its margin.
5. **Write the enter and leave detection** and the splash event.
6. **Write the ground type map** and `getGroundTypeAt`.
7. **Replace every placed `AWeatherWaterBody`** in the levels, keeping each one's id.

You can build this phase in two passes. Pass 1 needs nothing from B14 beyond a registration stub: steps 1, 2, 3 (all queries except `getFlowAt` and `isFrozenWalkable`), 5, 6 and 7. R07 swimming and the B17 bag check can start on it. Pass 2 is step 4 and the `getFlowAt` and `isFrozenWalkable` queries, which read per-body state and therefore wait for gap G1.

### The actor

| Field or component | Meaning | Notes |
| --- | --- | --- |
| `bodyId` (`FGuid`) | Stable id, kind 1: designer-placed (Doc02 §19.3) | The editor check must fail the build on an empty or duplicate id. B14 saves one record per id (`S_WaterBodyState`: id, ice level, river strength) |
| `kind` (`E_WaterKind`) | River, Stream, Lake or Sea | Decides what rain and cold do to it and how it washes blood (B03). **Only River, Stream and Lake can freeze; the Sea never does** (G13) |
| `canFreeze` | Whether this body builds ice | Default true. Ignored on the Sea: `freezes()` is `canFreeze` and `kind` is not `Sea`. Untick it on a river, stream or lake that must stay open |
| Swim volume | The water itself | A simple-collision component. Several can be combined for an irregular lake. No prompt, no gate |
| `flowDirection`, `baseFlowSpeed` | The current of a river or stream | Zero for lakes and the sea. `baseFlowSpeed` is the per-body factor of the current (default 1). The data scale of B14 §3.3 is separate (see `getFlowAt`) |
| `surfaceHeight` | The water level | Defaults to the top of the swim volume. Used for splashes and the swim test |
| Ice collision | A surface at `surfaceHeight` | **Off by default.** Collision is switched by the ice logic below |
| Ice mesh or material | The ice look | A dynamic material parameter `iceLevel`, 0 to 1 |

The per-body rates by body type (how fast rain strengthens a river, how fast ice builds) are B14 data. `AWaterBody` reads them and owns none (B21 section 0.1).

A body is a placed actor in a streamed cell. It is loaded the same way on every machine and is not replicated (B21 section 7). It holds no state that is not also in B14's record.

### Registering

In `BeginPlay`, call the weather subsystem's registration for `bodyId` and `kind`, and add the body to a per-world list of loaded bodies. In `EndPlay` remove both, because streaming can unload a body. The list is what the queries search.

B21 and B14 do not say where that list lives. This guide proposes a small world subsystem, `UWaterRegistrySubsystem`, on every machine, local and never replicated (gap G7). A body asks the weather subsystem for its state by `bodyId`; B14's `getIceLevel()` as written has no id (gap G1).

### The five queries

Put them as functions of the registry subsystem so any framework can call them. The names are camelCase here; B21 writes them in PascalCase.

| Query | Implementation |
| --- | --- |
| `isLocationInWater(location)` | True when any loaded body's swim volume contains the point. Use `GetClosestPointOnCollision` and a distance of zero. Also read by the bag-open check of B17 §3.6 at a few points at the feet and just ahead (A115), so keep it cheap: no allocation and no tick. It stays true on solid ice, because it answers only "inside the swim volume". A caller that decides Swim must check `isFrozenWalkable` first, and the B17 bag-open check decides for itself whether solid ice counts (gap G8) |
| `getWaterKindAt(location, kind)` | Returns false and leaves `kind` untouched when the point is not in water. Used for blood washing and splash effects |
| `getFlowAt(location)` | Zero unless the body is a river or a stream. Otherwise `flowDirection` times `baseFlowSpeed` times the replicated river strength (0 to 100, normal 30) times a scale in data (B14 §3.3: direction times strength, scaled by a data value; reading B21 C.1's "base speed" as the per-body `baseFlowSpeed` is PROPOSED). Server and owning client must get the same vector, so read only replicated values. R07 applies it to players and B12 to NPCs. The slow-down above about 85 percent is R07's, not this query's |
| `isFreezing(location)` | True when the point is in a body that can freeze (river, stream or lake, **never the sea**) and the season is Winter, which includes the Snowy block. This is the freezing rule of B14 §3.7 and agrees with Weather's `isWaterFreezing(bodyId)` |
| `isFrozenWalkable(location)` | True when the point is on a body whose ice collision is on. Immersion illness uses the same condition, so B14's ice-solid test must call the same function (A108, S6-F19) |

**Resolved (Nov 9, G13).** The condition was read from the sentence "True in Winter and the Snowy block, when immersion feeds illness". The designer has confirmed that all freezing is about rivers, streams and lakes, so the query tests the body as well as the season: a point in the sea is never freezing. B03 needs no change: it reads `isFreezing` from `Water.Entered` and never sees `true` for the sea.

### Ice (C.3)

> **As built (Nov 9).** The polling sketch below is superseded. Weather already owns the ice: it integrates the level, applies the thaw margin (collision on at level 1, off only below 1 minus `iceThawMargin`) and replicates one flag, `iceSolid`. B14 now also states the payload and firing level of `Weather.WaterFroze` and `Weather.WaterThawed` (B21-IG-10). So `AWaterBody` reads `isWaterFrozen(bodyId)` in `BeginPlay`, follows the two messages (one listener in the registry serves every body), and one timer (`iceReconcileSeconds`) re-checks the flag as a safety net and drives the `iceLevel` material parameter. The margin and its test belong to Weather. A body that does not freeze (the Sea, or `canFreeze` off) runs no ice timer.

The ice look follows the replicated ice level on every machine. No event is needed. Read the level for each loaded body on a one-second timer and write it to the `iceLevel` material parameter (not on a dedicated server, which draws nothing).

The collision is different: it is gameplay, because it decides who walks and who swims. It must flip at the same level on every machine, and a one-second look timer is too coarse for it. Run `updateIce` for each loaded body on a shorter data timer (`iceCollisionPollSeconds`). B14 names `Weather.WaterFroze` and `Weather.WaterThawed` but states neither a payload nor the level at which they fire (gap G10), so this guide polls. Host and client can still differ by one poll plus the replication delay; R07's movement correction absorbs that.

The collision uses a margin so it cannot flicker:

```cpp
void AWaterBody::updateIce(){
    const float iceLevel = readIceLevel();
    if(isIceSolid == false && iceLevel >= 1.0f){
        isIceSolid = true;
        iceCollision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        if(HasAuthority()){
            liftSwimmersOntoIce();
        }
    }else if(isIceSolid && iceLevel < 1.0f - iceThawMargin){
        isIceSolid = false;
        iceCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if(GetNetMode() != NM_DedicatedServer){
        setIceMaterialParameter(iceLevel);
    }
}
```

- Collision turns on only at ice level 1. Before that it is still water and a player swims in it, so there is no half-solid state.
- It turns off only below 1 minus `iceThawMargin`. The margin is data. The Tag Registry names it `IceThawMargin`.
- Walkable means collision on. A player standing on thawing ice that is still solid takes no immersion illness.
- When collision turns on with a player in the water, lift the player onto the ice surface (A98). If the space above is blocked, lift as far as there is free room, and otherwise place the player at the nearest free point on the ice (A108, Q-08). `liftSwimmersOntoIce` computes the target point; the movement component of R07 applies it on the host. Only the host runs it, and R07's spec does not describe it yet (gap G8).

- **The Sea never freezes** (G13). Its ice collision is never switched on, nothing is registered as freezable for it, and `isFreezing` is false there.

Ice build and thaw times are B14 data: about 3 in-game days of Winter, about 1 day in the Snowy block, thawing over about 2 days from the start of Spring. This framework does not compute them.

### Entering and leaving (C.4)

The overlap is checked in two places for two reasons.

| Where | For | How |
| --- | --- | --- |
| The machine that predicts the character | The movement mode (Swim, Dive) | R07's own traces test the swim volume, for example through `isLocationInWater`. Nothing is raised |
| The host | The consequences | `AWaterBody` overlap events on the swim volume. Only the host raises the messages |

```cpp
void AWaterBody::onSwimVolumeBeginOverlap(UPrimitiveComponent* component, AActor* other, UPrimitiveComponent* otherComponent, int32 bodyIndex, bool fromSweep, const FHitResult& hit){
    if(HasAuthority() == false){
        return;
    }
    if(isTrackedActor(other) == false){
        return;
    }
    int32& count = overlapCounts.FindOrAdd(other);
    count++;
    if(count > 1){
        return;
    }
    FS_WaterEnteredMessage message;
    message.actor = other;
    message.kind = kind;
    message.isFreezing = isFreezingNow();
    message.isFrozenSurface = isIceSolid;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Water_Entered, message);
    raiseSplash(other);
}

void AWaterBody::onSwimVolumeEndOverlap(UPrimitiveComponent* component, AActor* other, UPrimitiveComponent* otherComponent, int32 bodyIndex){
    if(HasAuthority() == false){
        return;
    }
    int32* count = overlapCounts.Find(other);
    if(count == nullptr){
        return;
    }
    (*count)--;
    if(*count > 0){
        return;
    }
    overlapCounts.Remove(other);
    FS_WaterExitedMessage message;
    message.actor = other;
    message.kind = kind;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Water_Exited, message);
}
```

`overlapCounts` is a `TMap<TWeakObjectPtr<AActor>, int32>` on the body. The parameter names are fixed by the engine's overlap delegates and are an exception to §20.1, as §20.5 lists.

- **Count overlaps per actor.** A body can have several swim volumes (an irregular lake), and an actor can overlap two of them at once. Raise `Water.Entered` only when the count goes from 0 to 1 and `Water.Exited` only when it goes from 1 to 0, so crossing the join of two volumes of one body raises nothing. In `EndPlay` of the body (streaming can unload it), raise `Water.Exited` for every actor still counted and clear the map.
- **Track characters only.** `isTrackedActor` is true for a player pawn or an NPC, that is, a character with a stable id. Dropped items, projectiles and bodies raise no message and no splash: a loose item in deep water simply sinks and stays (B21 C.5).
- `Water.Entered` is server only. B03 uses it for the immersion illness and for washing blood off in a river or the sea. B14 also listens to the water messages (B21 §8) and supplies the freezing rule. Nothing in B21 decides what illness does.
- A body edge can still flicker a player in and out. B03 adds a one-shot illness bump on each entry, so add a short re-entry delay per actor, in data (PROPOSED, not in B21).
- **Splash.** `raiseSplash` raises `Cosmetic.Event.World.Splash` through Part A at the actor's position, on entry only, with the actor's stable id (`makeInstigatorId`) as instigator. The player who splashed plays their own splash locally, so pass that player's controller as the player to exclude (see the change to the Part A call in gap G4). B21 C.4 says B04 may use the same event for the just-left-water droplets, but the splasher's own event is excluded and B04's spec does not listen to it, so droplets after leaving water need another trigger (gap G12).

### The ground type map

B21 owns a read-only layer that says what kind of ground lies at a point, for example grass, mountain, lake, river or sea. The B17 map reads it. There is no new document for it (A87, item 92b).

1. Create `UDA_GroundTypeMap` holding a coarse grid over the world and a palette of ground types. Use gameplay tags under `Environment.Ground.*` (PROPOSED, add them to the Tag Registry), because the set is open and content may extend it (Doc02 §3). Cell size is data.
2. Write an editor tool that bakes the grid from the landscape layers. The method is not specified; this is the cheapest route that stays local and read-only.
3. Implement `getGroundTypeAt(location)` returning a gameplay tag. Check the water registry first: a point in water returns the tag for its kind (Stream returns the river tag), otherwise sample the grid.
4. It is local on every machine and never saved or replicated.

B17 draws only the area around the player. A bulk call that fills a small tile in one pass will be needed; add `sampleGroundTypes` when B17 is implemented.

### Not designed here

Do not build any of these. They are explicitly absent from the documents: drowning (diving has a breath limit extendable by a diving tool, in R07), floating or drifting of loose items and bodies (a dropped item in deep water sinks and stays where it lands), boats, rafts and fishing.

**Check before moving on**

1. Walk into a lake: the host logs one `Water.Entered` with `isFreezing` correct for the season (true in Winter and Snowy, false otherwise). Walk out: one `Water.Exited`.
2. Stand in a river at strength 30 and at 100: `getFlowAt` differs and matches on the host and the owning client.
3. Run ice from 0 to 1: the look changes continuously and the collision turns on only at 1. Thaw it: the collision stays on until the level falls below 1 minus the margin, with no flicker.
4. Turn the collision on with a player swimming: the player ends on the ice, not inside it.
5. Stream a body out and back in: it re-registers and shows the saved state.
6. Build a lake from two overlapping swim volumes and walk across the join: one `Water.Entered` and one `Water.Exited` for the whole crossing. Throw an item into the water: no message and no splash.
7. Wade into the sea in Winter and in the Snowy block: `Water.Entered.isFreezing` is false, `isFreezing` is false, the sea's ice collision never turns on, and no immersion illness is applied. Do the same in a river and a lake: all true.

## Phase 5: Hand-offs to other frameworks

B21 supplies the channel, the sky and the water. These other frameworks must call or listen to it before the feature is complete. Each row is a change in someone else's code, so schedule it with that framework's implementation, not with B21.

| Framework | What it does with B21 | Uses |
| --- | --- | --- |
| R03 Combat | After damage is applied on the host, raises the hit. The victim is exempt from the radius. Blood effects ride this event; there are no damage numbers and no hit markers | `Cosmetic.Event.Combat.Hit` |
| R05 Equipment | Raises armor breaking | `Cosmetic.Event.Combat.ArmorBroken` |
| R02 Crafting | Raises the craft animation start and finish for other players | `Cosmetic.Event.Craft.Started`, `.Finished` |
| B11, B18 Interaction | Door, grab and toggle feedback for the others. The state itself replicates | `Cosmetic.Event.Interaction.Door`, `.Grab`, `.ToggleChanged` |
| B08 Harvest | Harvest and break feedback | `Cosmetic.Event.Interaction.Harvested`, `Cosmetic.Event.World.Break` |
| B01, B09 Building and transport | A placed piece, a link, a packet | `Cosmetic.Event.Building.PiecePlaced`, `.LinkPlaced`, `.PacketSent` |
| B12 AI and NPCs | One-time warning and cleared feedback; the cleared state stays a replicated, saved carrier. NPCs are pushed by the same current | `Cosmetic.Event.AI.ThreatWarned`, `.ZoneCleared`, `getFlowAt` |
| B07 Carry, R01 Items | Pick up, drop, item dropped on the ground | `Cosmetic.Event.Carry.Picked`, `.Dropped`, `Cosmetic.Event.Interaction.ItemDropped` |
| R11 Dialogue | An NPC speaks a voice line, heard only inside the hearing distance | `Cosmetic.Event.Interaction.NPCVoice` (payload gap G4) |
| B03 Survival Tick | Raises a cough or stomach growl without sending it to the player it is about (the sound kind needs gap G4). Listens to the water messages for the immersion bump and for washing blood off | `Cosmetic.Event.Survival.PlayerBodySound`, `Water.Entered`, `Water.Exited` |
| R15 VFX | Plays one-shot effects from the event. Plays rain and snow from the strength values and plays the lightning bolt at the given direction and distance. Draws no fog volumes. Reads the local player's shelter value for its particles, through the B14 accessor (gap G5) | `Cosmetic.Received`, `MPC_Environment`, `Environment.LightningFlash` |
| R09 Audio | Plays hits, splashes and voices as 3D sound. Delays thunder by the flash distance. Reads wind and water kind. Reads the local player's shelter value for the muffled mix, through the B14 accessor (gap G5) | `Cosmetic.Received`, `Environment.LightningFlash`, `getWaterKindAt` |
| B04 Camera | Hit flash and shake from the hit and explosion events. Combat.BloodSplashed is not listened to. Droplets after leaving water are open (gap G12) | `Cosmetic.Event.Combat.Hit` |
| R07 Character | Enters Swim and Dive from `isLocationInWater` with no prompt. Applies `getFlowAt` as a push. Checks `isFrozenWalkable` before swimming and applies the lift onto ice. R07's spec has neither yet (gap G8) | `isLocationInWater`, `getFlowAt`, `isFrozenWalkable` |
| B14 Weather | Swaps `AWeatherWaterBody` for `AWaterBody`. Its ice-solid test calls `isFrozenWalkable`. Exposes the per-body state and the missing queries. Listens to `Water.Entered` and `Water.Exited` (B21 §8). States the payload and firing level of `Weather.WaterFroze` and `Weather.WaterThawed`. Replicates the shelter value to its owner only and adds a local accessor (gap G5) | gaps G1, G5, G10 |
| B17 UI | The bag-open check calls `isLocationInWater`. The map reads `getGroundTypeAt`. Sends `Settings.Changed`. Starts the sleep fade | `isLocationInWater`, `getGroundTypeAt` |
| B16 Loading | A cover gate that waits for the environment snap | gap G6 |

Also update the shared documents:

- **Tag Registry:** add `Environment.Ground.*` and any new leaf, and name the cosmetic event for a firearm shot, which the registry marks as not named yet. **Status: not done** (the registry has no `Environment.Ground.*`).
- **B19 class table:** add `UCosmeticEventRelayComponent` on the PlayerController, the water registry subsystem (gaps G2 and G7) and the owner-only shelter byte on the PlayerState (gap G5). **Status: done in B19** for the relay and the registry (B21-IG-2, B21-IG-7) and for the shelter, which is `UShelterComponent` on the Character (B21-IG-5); the PlayerState byte was dropped.
- **Doc02 §19.2:** only if the designer approves a fifth event field, which `NPCVoice` and `PlayerBodySound` need (gap G4), and to say how `PlayerIdentity` becomes the instigator id (gap G11). **Status: not done.**
- **B15:** nothing to build. Optionally one line saying that a zone volume is not a trigger volume, because B21 owns it (gap G3). **Status: not done** (optional).
- **B14:** the body-id access, the payload and firing level of `Weather.WaterFroze` and `Weather.WaterThawed`, and for the shelter value: replicate it to its owner only as one byte (0 to 1) on the PlayerState with `COND_OwnerOnly`, and add the query `getLocalShelter()` (gaps G1, G10 and G5). **Status: done in B14** (B21-IG-1, -5, -8, -10), except that the shelter text above is superseded: as built it is `UShelterComponent` on the Character with `getShelterState()`.
- **R07:** the ice check before Swim and the lift onto ice (gap G8). **Status: not done.**
- **B14 and B21:** the sea never freezes (G13, decided Nov 9). **Status: done** in both documents (B14 3.3, 3.7, 4, section 8 and its amendment; B21 C.1, C.2, C.3, C.4, section 9 and its amendment), and the stale comment about "Open question 6" in `S_WeatherFramework.h` is corrected.

## Phase 6: Dev tools and tests

B22 expects every framework to register its commands, debug views, log category and tests. Add each piece as you finish its phase. All of it is compiled out of shipping builds.

| Piece | Build it as | From B22 |
| --- | --- | --- |
| Command `Awaken.Cosmetic.Fire tag` | A cheat-manager command, local. It raises one cosmetic event at the cursor, to check VFX and sound. On a client it passes `localOnly`, because a client cannot raise through the channel | Cosmetic row of the command table |
| Debug view **Net** | The role of this machine (Host, Client, Offline), the carriers, and the last cosmetic events received. Keep a ring of the last 32 events in `deliverLocally`, non-shipping only | Net view |
| Debug view **Water** | Bodies, swim volumes, the current and the ice level, drawn in the world | Water view |
| Log categories | `LogAwakenCosmetic`, `LogAwakenEnvironment` | Log table |
| Test **B21 Cosmetic rate and distance** | See below | Test table |

**Status (Nov 10).** Written and compiled: `Awaken.Cosmetic.Fire`, `Listen`, `RateTest`, `DistanceTest`; `Awaken.Environment.PushZone`, `PopZone`, `Zones`, `Lightning`, `Snap`; `Awaken.Water.Query`; `Awaken.Ground.Bake` (editor). They are console commands like the Weather ones, not cheat-manager commands. Debug views: `Awaken.Debug.Cosmetic` (the cosmetic part of the Net view; B22's own Net view is not integrated), `Awaken.Debug.Water` and `Awaken.Debug.Environment`. Log categories exist. The B22 network test has **not been run**: it needs a listen server and two clients.

### The B22 test

B22 states it in one line: an event beyond its radius is not sent, the rate limit drops the excess, and no event is ever resent. To make it checkable, the subsystem keeps two test-only counters (non-shipping): `testEventsSent` counts events that passed the rate limiter, and `testPlayerSends` counts one per recipient, incremented in `sendToPlayer`. For the resend check, each test event also carries a sequence number in `magnitude`, and each receiving machine counts how often each number arrives (a test listener on `Cosmetic.Received`).

1. Raise an event 1 cm inside the radius and one 1 cm outside, with a listen server and two clients. Only the inside player's receive counter rises.
2. Raise `maxPerSecondPerArea + 5` events at one spot in under a second. `testEventsSent` rises by exactly `maxPerSecondPerArea`, and `testPlayerSends` rises by that number times the players in range.
3. Apply the bad network profile (`Awaken.Net.Emulate Bad`, with packet duplication if the profile has it) and repeat. No sequence number arrives twice on any machine. Fewer arrivals are allowed, because the channel is unreliable.
4. Raise one with `ownerPlayer` far outside the radius. That player still receives it.

### Tests to add (PROPOSED, not in B22)

| Test | Passes when |
| --- | --- |
| Environment snap | After a load, a join and a sleep skip, the manager reaches its target in one update with no blend |
| Blend continuity | A weather change at second 10 of a blend starts from the mixed look, with no jump in any value |
| Ice margin | Collision turns on at 1 and off only below 1 minus the margin, across 1000 random ice levels near the threshold |
| Current agreement | `getFlowAt` returns identical vectors on the host and on a client for the same river strength |
| Water enter once | A player crossing the edge produces one `Water.Entered`, and none again inside the re-entry delay. Crossing the join of two swim volumes of one body produces none. A thrown item produces none |
| Dedicated server | No `AEnvironmentManager` survives `BeginPlay` in a dedicated server run, and `AWaterBody` writes no material parameter there |
| Zone stack | A later zone stays on top of an earlier one. Popping a zone from the middle of the stack keeps the order of the others |
| Zone volume | With a listen server and two clients, only the player who enters pushes the zone, and only on that player's machine. Leaving pops it. Spawning inside, and respawning inside, each push it once. A dedicated server run destroys the volume |
| Settle window | A weather change that arrives within `postSnapSettleSeconds` after a snap snaps instead of blending |
| Update delta clamp | After a 20 second pause the next update advances blend and wetness by at most `maxUpdateDeltaSeconds` |
| Instigator id | `makeInstigatorId` returns the same GUID for the same `PlayerIdentity` on every machine, and the `NPCId` itself for an NPC |
| Sea never freezes | In Winter and in the Snowy block, a `kind = Sea` body is never registered as freezable, its ice collision stays off and `isFreezing` is false in it. A lake, a river and a stream in the same season freeze. Ticking `canFreeze` on the Sea changes nothing |

**Status of these tests (Nov 10).** Automated, written and compiled, **not yet run** (no world needed): blend continuity, update delta clamp, instigator id, zone stack (order and pop from the middle), current maths (`computeFlow`), night minimum, sun direction, wetness, rate limit, ground map sampling: 10 tests in `Tests/CosmeticEnvironmentTests.cpp`. **Not automated** (they need a world): environment snap, water enter once, dedicated server, zone volume, settle window, current agreement between host and client, and the new sea test; use the console commands above for now. **Ice margin:** not a B21 test, because Weather owns the margin; it belongs with Weather's own tests.

### Automatic data checks (Doc02 §19.8)

The build must fail on any of these:

- A declared cosmetic leaf tag with no row in `DT_CosmeticEvents`, or a row with a radius of 0 that does not read the hearing distance.
- A weather type with no `DA_WeatherPresentation`, or `blendSeconds` of 0 or less.
- A night minimum of 0 in `DA_EnvironmentCurves`.
- An `AWaterBody` with an empty or duplicate `bodyId`.
- A `DA_GroundTypeMap` that names a tag missing from the registry.
- A `DT_CosmeticEvents` row name that is not a declared full tag string (other than `Default`).
- A placed `AEnvironmentManager` that is spatially loaded, or more than one in a world.

**Status (Nov 10):** all nine checks are written and compiled, as `IsDataValid` on each asset and placed actor and the shared functions in `CosmeticEnvironmentValidation`. They run in the editor data validation, which is what fails the build; they have not been run yet. Added: the editor warns when `canFreeze` is ticked on a Sea (G13).

## Gaps and conflicts found in the specs

Twelve entries where B21 and the documents around it do not fit together, plus the status of the latest B21 amendment. All twelve still wait for the owner in the last column. G3 and G5 were decided on Nov 6 and are written out in the next two subsections. The guide builds each one the way the "Handling" column says, so you can proceed.

| # | Gap | Handling in this guide | Who decides |
| --- | --- | --- | --- |
| G1 | B14 keeps one `S_WaterBodyState` per body (`BodyId`, ice level, river strength), but its queries `getIceLevel()` and the river strength take no id | `AWaterBody` reads its own record by `bodyId`. Add an id parameter, or an accessor for the per-body record, to B14 | B14 |
| G2 | B21 sends through "the PlayerController", but B19 §3.4 lists no cosmetic relay there | A `UCosmeticEventRelayComponent` on every PlayerController, so the RPC lives in B21's own files. Add a row to B19 §3.4 | B19 |
| G3 | B21 EF1 says Doc B15 supplies a client-local `AEnvironmentZoneVolume` that calls `PushZone` and `PopZone`. The B15 of Framework\_v9 has no such class (its sections end at §3.4), and its §5 says only the server detects overlaps and "clients need no volume logic". No document gives the parameters | Decided Nov 6: B21 owns the volume. `pushZone(zoneId, settings)` and `popZone(zoneId)` with a stack, as in Phase 3, and the volume class in Phase 3. B15 needs no change | Designer: confirm, and amend EF1, which says B15 |
| G4 | Part A needs more than the four fields and the one call allow: (a) the "victim" of the owner exemption (A.5) is not a field; (b) the splash and the body sound must skip the player they are about (voice amendment: "never to the player it is about"); (c) `NPCVoice` carries a voice line tag and `PlayerBodySound` a sound kind (Cough or StomachGrowl), but the struct has four fields and says magnitude is not used; (d) the firearm shot event is not named | (a) and (b): two server-side call parameters, `ownerPlayer` and `excludePlayer`, never sent over the wire. (c): the Tag Registry fixes `PlayerBodySound` as one leaf, so it is not split. Both events need a fifth optional field `detailTag`, which needs one change to Doc02 §19.2; hold `NPCVoice` and `PlayerBodySound` until decided. (d): hold | Designer (Doc02 §19.2), R11, R09, R03 |
| G5 | B21 EF2 says B14 §3.7 replicates the shelter value to its owner only. The B14 of Framework\_v9 says only that the server computes it for every player (offline: the local machine). It states no replication and no accessor, yet R09 and R15 need the local player's value on their own machine | Nothing in B21 uses it. Decided Nov 6: B14 replicates it to its owner only and adds a local accessor, as drafted below | B14, B19 |
| G6 | B.3 hides the hard-start snap behind the loading cover, but B16 has no gate for the environment | Snap in `BeginPlay`. Add a gate to B16 that the manager releases after the snap | B16 |
| G7 | The queries of C.2 need a list of loaded bodies. No class in B14, B19 or B21 holds it | `UWaterRegistrySubsystem`, local on every machine. B14's own registration could serve instead | B19 |
| G8 | A player in the water when the ice collision turns on must be lifted onto the ice (A98, A108). B21 names the rule but not who moves the character. R07 also enters Swim from any overlap with a water body and has no rule for solid ice, so a player standing on ice would swim. B17's bag-open check reads `isLocationInWater`, which stays true on ice | `AWaterBody` computes the target point; the movement component of R07 applies it on the host. R07 checks `isFrozenWalkable` before it enters Swim. `isLocationInWater` is unchanged, and B17 decides whether solid ice counts for the bag | R07, B17, designer |
| G9 | Accessors the specs rely on but do not name: the hearing distance of R09, the stable-id registries for players (B05) and NPCs (R16), the `Weather.Changed` tag variable of B14, and the accessor for the jump counter that R12's clock sync carries | Written as stubs in this guide. Fill in the real names when those frameworks are implemented | R09, R12, B05, R16, B14 |
| G10 | B14 names `Weather.WaterFroze` and `Weather.WaterThawed` but gives no payload or firing level. Time and Weather replicate on different carriers, and R12 orders `Time.SkipEnded` only against the other Time messages | The guide polls each body for the ice collision, and holds a settle window after every snap so a late weather state snaps instead of blending | B14, R12 |
| G11 | Doc02 §19.2 says the instigator is a `PlayerIdentity`, an `NPCId` or none. `NPCId` is a GUID (R16), but `PlayerIdentity` is an Epic Online Services account id with a marked local fallback (B05), so one `FGuid` cannot hold both as it stands | `makeInstigatorId`: the `NPCId` itself for an NPC, a deterministic GUID built from the `PlayerIdentity` string for a player | Designer (Doc02 §19.2), B05, R16 |
| G12 | B21 C.4 says B04 may use `Cosmetic.Event.World.Splash` for the just-left-water droplets. But the splasher's own event is excluded, `Water.Exited` is server only, and B04's spec does not listen to the splash | The splash is raised on entry only, for the other players. Droplets on the player's own screen need a local trigger from R07 or B04 | B04, R07 |

### G3 decision: B21 owns the zone volume

**The question.** EF1 puts `AEnvironmentZoneVolume` in B15. B15 as written is about story and discovery volumes: they grant unlocks, run on the server, and "clients need no volume logic" (B15 §5). A zone volume grants nothing, is cosmetic, and runs on each client for its own player. It shares only the idea of a placed box. Two ways to place it:

| Option | What changes | Trade-off |
| --- | --- | --- |
| 1. B15 owns it (EF1 as written) | B15 gains a section and a one-sentence exception to §5. B15 depends on B21 for `pushZone` and `FS_EnvironmentZoneSettings` | Follows the amendment, but mixes a server-authoritative framework with a client-local actor |
| 2. B21 owns it (chosen) | B21 gains one placed actor in Part B. B15 changes nothing except a line saying a zone volume is not a trigger volume | No cross-framework dependency, and the class sits beside the manager that applies it. Differs from the wording of EF1, so the designer must confirm |

**The behaviour, the same under either option** (PROPOSED):

1. **Placement.** A designer-placed volume of any shape, with a stable `zoneId` (Doc02 §19.3 kind 1; the build fails on an empty or duplicate id) and an `FS_EnvironmentZoneSettings`: post-process settings, fog settings, a hide-sky flag and `blendSeconds`. It sits in the cave or dungeon sublevel and is not replicated or saved.
2. **Local player only.** On every machine, including the host and offline, it reacts only to that machine's locally controlled pawn. Other players' pawns, NPCs and a dedicated server are ignored.
3. **Enter and leave.** On begin overlap call `pushZone(zoneId, settings)`. On end overlap call `popZone(zoneId)`. In `EndPlay` of the volume also call `popZone`, because streaming can unload it while the player is inside.
4. **Starting inside.** Overlap events do not fire for a pawn that is placed inside a volume by a load, a join or a respawn (the same limit B15 §3.4 describes for its own volumes). After the local pawn exists and is restored, run one initial overlap check on that machine and push any zone it finds. This happens behind the loading cover (gap G6), so the manager shows the zone at full weight at once.
5. **Death and respawn.** A destroyed pawn ends its overlaps, so the zone pops. The new pawn runs the initial check.
6. **Nesting.** The zones form a stack, with the most recently pushed on top (B21 B.7). There is no priority field. If a design ever needs two overlapping zones ordered by authoring rather than by entry order, add a `priority` data field then.
7. **Not indoors.** The zone volume does not feed the shelter value or the cold exposure. A cave still counts as indoors through its flagged sublevel (B14 §3.7).
8. **Parameters.** `pushZone(const FGuid& zoneId, const FS_EnvironmentZoneSettings& settings)` and `popZone(const FGuid& zoneId)`, with the stack rules of Phase 3.

**Decision (Nov 6): option 2.** `EnvironmentZoneVolume.h` and `.cpp` are in the Phase 1 file list, the class is built in Phase 3, and there is no Phase 5 hand-off to B15. Should the designer later prefer option 1, move the class to B15, and B15 §5 then needs one sentence: "Exception: the environment zone volume is detected on each client for its own pawn and grants nothing."

### G5 decision: replicate the shelter value to its owner

**The question.** B14 §3.7 gives each player a shelter value from 0 to 1, computed by the server about once a second. R09 uses it for the muffled mix and R15 for how rain and snow fall indoors, and both run on the player's own machine. B14 does not say how the value gets there. Two ways:

| Option | How | Trade-off |
| --- | --- | --- |
| A. Replicate to the owner (chosen) | The server's value is copied to one byte on the player's PlayerState, replicated owner-only (`COND_OwnerOnly`, the pattern of B03's survival meters). A query `getLocalShelter()` returns the local player's value. The host and a single-player game read the computed value directly | One authoritative value, so the muffled sound agrees with the cold-exposure rate B03 uses. Costs one byte per player at about once a second, sent to that player only. Matches what EF2 already says |
| B. Each client computes its own | The client runs the same roof and wall traces for its own pawn | No network and no new state, but the traces run twice and can disagree near an edge or while a cell streams in |

**Draft text for B14 §3.7 under option A** (PROPOSED): "The server's shelter value for each player is replicated to that player only, on the PlayerState, as one byte (0 to 1) with `COND_OwnerOnly`. The query `getLocalShelter()` returns the local player's value on every machine; the host reads its computed value directly. Other players' values are never sent. R09 and R15 read this value. The server-side value stays the one B03 uses for cold exposure and blood washing." Add the property to B19 §3.2 (PlayerState), and the query name `getLocalShelter` is PROPOSED.

**Decision (Nov 6): option A.** B21 builds nothing for it. The work sits in B14 (the replicated byte and `getLocalShelter()`) and B19 (the PlayerState property), both listed in the Phase 5 hand-offs. Should the designer prefer option B, R15 and R09 each run the traces for the local pawn, and B14 and B19 need no change.

**Superseded as built (Nov 9).** B14 and B19 were amended differently (B21-IG-5): the value lives on `UShelterComponent` on the Character, replicated to its owner only, and is read through `getShelterState()`. There is no PlayerState byte and no `getLocalShelter()`. B21 still builds nothing for it.

### The latest B21 amendment (EF1 to EF6)

All six changes are marked PROPOSED and wait for the designer. They change no designer-confirmed number. This guide already builds each.

| Change | Effect on the build |
| --- | --- |
| EF1 Caves and dungeons use a zone volume and `pushZone` or `popZone` | Zone stack and the zone volume actor in Phase 3. B21 owns the volume (gap G3) |
| EF2 B21 does not use the shelter value | Nothing to build in B21. R15 and R09 read it through the accessor that B14 adds (gap G5) |
| EF3 B21 owns global fog and visibility | R15 draws no fog volumes |
| EF4 `Environment.LightningFlash` carries direction and distance. B21 owns the light pulse, R15 the bolt | One distance per flash. `FS_LightningFlashMessage` has two fields |
| EF5 Time messages named: `Time.SeasonChanged`, `Time.SkipStarted`, `Time.SkipEnded` | Listeners in the manager |
| EF6 Wetness is integrated locally and may differ by seconds. A hard start sets it at once to its target | Wetness section of Phase 3 |

## Definition of done

B21 is finished when every box is ticked in a three-machine session (a listen server and two clients) and once offline.

- [ ] Phase 1: the module compiles, every tag appears in the tag picker, both log categories exist. *Code: written and compiles in UE 5.8 (Nov 10). Verified in the editor: no (tag picker and log categories not checked).*
- [ ] Part A: an event inside the radius is received once per machine, an event outside none, and the rate limit drops the excess. *Code: written. Verified: no (needs the B22 session).*
- [ ] Part A: the owner exemption, the excluded player and the local-only call work. Nothing is resent and a late joiner receives nothing from before. *Code: written. Verified: no.*
- [ ] Part A: offline play runs the same call and plays locally. *Code: written. Verified: no.*
- [ ] Part B: no manager exists on a dedicated server, one exists in the persistent level otherwise, and it is not replicated. *Code: written. Level placement: not done. Verified: no.*
- [ ] Part B: weather changes blend over 30 seconds, a second change starts from the mixed look, and a load, a join and a sleep skip snap. *Code: written; blend maths covered by automated tests. The load snap waits on `GameFlow.WorldRestored` (first-ready snap stands in). Verified: no.*
- [ ] Part B: the night is dark but never black, storms flash on a different schedule on each machine, and caves blend in and out through the zone volume, with the most recently pushed zone on top, also when the player spawns inside one. *Code: written. Curve assets and cave volumes: not done. Verified: no.*
- [ ] Part B: the Low graphics preset is still readable. *Code: written. Preset values: not authored. Verified: no.*
- [ ] Part C: every body has a unique id, the five queries agree on host and client, and `Water.Entered` and `Water.Exited` fire once per crossing, also across the join of two swim volumes. *Code: written. Bodies not placed. Verified: no.*
- [ ] Part C: ice collision has its margin, a swimmer is lifted onto the ice, and the ground type map answers for land and water. *Code: written (the margin is Weather's; the lift is an interim `TeleportTo`). Ground map not baked. Verified: no.*
- [ ] Part C: the Sea never freezes (G13): it is never registered as freezable, its ice collision never turns on, and `isFreezing` is false in it, while rivers, streams and lakes freeze in Winter and Snowy. *Code and documents: done. Verified: no.*
- [ ] Phase 5: each caller in the table raises its event or reads its query. ***Not done** (other frameworks).*
- [ ] Phase 6: the command, both debug views, the B22 test and the data checks are in place and compiled out of shipping builds. *Code: written and compiled, partly (see the Phase 6 status). The B22 test and the automated tests have not been run.*
- [ ] No gameplay result changes if every cosmetic event is dropped. *By design: Parts A and B carry no gameplay result. Verified: no.*
- [ ] Gaps G1 to G12 each have an owner's answer, or a note that the interim handling stays. *Partly: see the gap status table. G1, G2, G5, G7, G10 answered; G3, G4, G11, G12 open; G6, G8, G9 interim.*
- [ ] Doc02 §20.7 checklist: no PascalCase project names, no `b` prefix, prefixes `E_`, `FS_`, `T_` used, braces as §20.4, and every engine-forced name listed in §20.5. *Checked by a script over all new files, no violations found. Not reviewed by hand.*
