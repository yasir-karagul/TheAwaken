# The Awaken: Weather Framework (Doc B14), Implementation Guide v3

**Engine:** Unreal Engine 5.8  
**Source package:** Framework_v8.zip (Doc B14, read together with Doc00, Doc02 sections 18 to 20, Docs R12, B19, B21, B03, R13, B06, B22 and the Tag Registry)  
**Status:** details that no document fixes are marked **[W-IGn]** and are PROPOSED. The designer confirms or changes them, then they are logged in the Index (Doc02 section 10). Nothing in this guide changes a designer-approved decision.

**Changes in v3 (checked against your TheAwaken.zip):** the guide now follows the code you have. The carrier stays `UWeatherCarrierComponent` and is filled in where it already sits; the save is a GameState component, `UWeatherSaveParticipant`, like `UTimeSaveParticipant`; tuning loads through the Asset Manager like `DA_TimeSettings_Default`; the subsystem has the same shape as `UTimeSubsystem`; Time names, `int64` day counts and the scheduler delegate are the real ones; dev commands and the debug view follow `TimeCheatCommands.cpp` (so `UWeatherCheatExtension` and the settings class are gone); every save field is `SaveGame`; tests follow `TimeFrameworkTests.cpp`. Section 0.4 lists what was found. The v2 review fixes below are kept.

**Changes in v3.1 (Doc B21 review, 2026-11-07, PROPOSED).** Notes only, **no Weather code changes**. The review of the B21 guide against this one found the Weather build already does what B21 needs (queries take a `bodyId`, `registerWaterBody`, the shelter on the Character, `bodyId` in the water messages). What changed is the hand-off text for other frameworks: Step 19 rows for B06, B21 (water body and manager) and R07, the shelter readers in W-IG11 and Step 14, the initial-sync note in Step 13, and Step 20 item 11. Everything these notes ask of B06, B21 and R07 is **NOT DONE**: those frameworks are not built.

**Changes in v2 (review fixes):** a closing **Dev Tools and Testing** section (9), as B22 3.10 requires, with commands, a debug view, a log table, tests, a two-player check and a done-when; Log-level lines for every state change; the save participant written out (Step 16); Step 8 now compiles on its own (OnRep bodies finish in Step 13); `iceSolid` is saved; rain history is 120 days; re-derive refreshes the season key; a reload always raises `Weather.Changed`; timers run only while something is active; `FWeatherSimulation` makes the skip test a written-out Tier 1 test; an empty water body id is refused; `FOverlapResult` include; ripple edits for B06, B21 and B22; two new open questions (13, 14).

> **Not compiled.** The code below was written against the Unreal API without an editor at hand. Build after every step. Where an engine or project signature differs from what is written (the Time scheduler, the save participant interface, the message structs of Time), the step says where to look and what to mirror.

---

## 0. Before you start

### 0.1 What you have at the end

- One weather state for the whole world, chosen and advanced on the host, replicated through the GameState, readable on every machine.
- Rivers and streams whose strength rises with rain; rivers and lakes that freeze and thaw; a snow level that builds and melts.
- A per-player shelter value (roof and wall traces) and a cold-exposure rate that Doc B03 can read.
- Rain that fills water-storage containers, with the daily rain total kept for crops.
- A sleep-skip handler, a save participant, two dev commands and a debug view, data checks and tests.

### 0.2 What must exist first

| Needed | Why | If it is missing |
| --- | --- | --- |
| **Time framework (Doc R12)**: `UTimeSubsystem` with game time, season, Snowy flag, day count, scheduler, and the messages Time.SeasonChanged, Time.DayPassed, Time.SkipAnnounced | Hard. Weather reads the season and moves by absolute game time | **Present in your project** (checked in TheAwaken.zip) |
| **GameState with the carrier pattern (Doc B19 3.1)** | The Weather carrier lives on it | **Present**: `AAwakenGameState` already has `weatherCarrier` (empty) |
| **Save framework (Doc R13)**: `USaveSubsystem`, `USaveParticipantComponent` | Weather is a World-scope participant | **Present** |
| Plugins: Gameplay Tags, Gameplay Message Router | Messages and tags (Doc02 section 11) | **Present** (the module already lists both) |
| Doc B03, B21, B10, R01, R05, R07, R09, R15, B22 | Soft. They call Weather, Weather never includes them (Doc00 4.2) | Fine. Step 19 lists what each owner connects |

### 0.3 Markers and code rules

- **[SPEC x.y]**: written in a document, with the section.
- **[W-IGn]**: fixed by this guide. All are listed in section 3.
- **[UNWRITTEN]**: a value no document gives. The code default is 0 or neutral, a data check warns, and the designer sets it in playtest (Doc B14 3.7 and Index A100 say the same for cold rate and fire radius). The full list is section 7.
- Code follows **Doc02 section 20**: camelCase variables and functions, no `b` prefix on booleans, `E_` enums with PascalCase values, `FS_` structs, `T_` tag variables, `UBPI_`/`IBPI_` interfaces, `){` on one line, closing `}` alone, `}else{` joined, braces always, 4 spaces.
- Names Unreal forces are used as defined (Doc02 20.5): `BeginPlay`, `EndPlay`, `Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `OnWorldBeginPlay`, `GetLifetimeReplicatedProps`, `GENERATED_BODY`, `DOREPLIFETIME_CONDITION`, `RunTest`, and replication notifies written `OnRep_` plus the camelCase variable name.
- Editor auto-format stays off for these files (Doc02 20.6).

### 0.4 What your project already has (checked in TheAwaken.zip)

This guide was first written from the specs alone. It was then checked against the code you uploaded, and these names and patterns are the real ones. The guide follows them.

| Topic | In your project | What the guide does |
| --- | --- | --- |
| Weather files | `E_`, `S_`, `T_WeatherFramework`, `WeatherSubsystem`, `RainCollectorComponent`: all 0 bytes | Fill them in (Step 1) |
| Weather carrier | `UWeatherCarrierComponent` in `GameFrameworkClassTable/`, empty, already on `AAwakenGameState` as `weatherCarrier` with `getWeather()` | Fill it in, mirroring `UTimeCarrierComponent` (Step 8). No new component |
| Subsystem shape | `UTimeSubsystem`: static `get`, `registerCarrier`, `handle...Replicated`, `raise`, `dev...`, `roleName()` | Same shape for Weather (Step 9) |
| Time API | `getGameTime`, `getDaysPassed` (`int64`), `getCurrentSeason`, `getDayInSeason`, `isSnowyBlockActive`, `isClockReady`, `scheduleAt(int64, FD_TimeDue)` returning `FS_TimerHandle`, `cancelTimer` | Used as is. Day counts are `int64` |
| Time messages | `FS_TimeSeasonChangedMessage { newSeason, snowyBlockActive }`, `FS_TimeDayPassedMessage { newDayCount }`, `FS_TimeSkipAnnouncedMessage { fromGameTime, toGameTime }` | Used as is (Step 12) |
| Snowy draw | `snowyDraw` is private, host only, no accessor | Two accessors added to `TimeSubsystem.h` (Step 12.2) |
| Save pattern | `UTimeSaveParticipant : USaveParticipantComponent` on the GameState; the base class registers it on the host; the subsystem has plain `getSnapshotForSave` and `restoreFromSnapshot`; every record field is `SaveGame` | `UWeatherSaveParticipant` the same way (Step 16) |
| Settings | `DA_TimeSettings_Default` through the Asset Manager | `DA_WeatherTuning_Default` the same way (Step 6) |
| Dev tools | Console commands in `TimeCheatCommands.cpp`; `Awaken.Debug.Time` drawn with on-screen messages; `UAwakenCheatManager` and `UAwakenDevSubsystem` are empty | The same pattern (section 9) |
| Tests | `TimeFrameworkTests.cpp`: inside `#if WITH_DEV_AUTOMATION_TESTS`, `EditorContext \| ProductFilter` | The same (Step 18) |
| B21 | `WaterBody.h`, `EnvironmentManager.h`, `DA_WeatherPresentation.h` are empty | Step 19 lists what they connect once built |
| B03 | `SurvivalTickFramework` exists with no illness-source or immersion hook | Step 19 lists the calls to add |

---

## 1. What Weather owns

**Owns [SPEC B14 0.2]:** the current weather state and how it follows season and time; river and stream strength, freezing of rivers and lakes, snow accumulation; the cleanliness rule for rain water (rain in a container is clean); cold exposure and freezing-water immersion as *inputs* to Illness.

**Does not own:** the clock, days and seasons (R12); the Illness meter and tiers (B03); boiling and water items (B10, R01); screen effects, particles, sound (B04, R15, R09); the look of sky, rain, snow and ice (B21 Parts B and C); the water body actor `AWaterBody` (B21 Part C); building decay (there is none).

---

## 2. The design in one picture

```
 HOST ONLY (changes state)                         EVERY MACHINE (reads state)
 ───────────────────────────                       ──────────────────────────────
 Time.SeasonChanged ─┐                              UWeatherCarrierComponent (on GameState)
 Time.DayPassed ─────┤                                 weatherState      (COND_None)
 Time.SkipAnnounced ─┤                                 waterBodies[]     (COND_None)
 step timer ─────────┤                                        │ OnRep
 Time scheduler ─────┘                                        ▼
        │                                           UWeatherSubsystem
        ▼                                              queries + local messages
 UWeatherSubsystem.advanceTo(gameTime)                 Weather.Changed, WaterFroze,
   ├─ period end → pick next from DT_SeasonWeather      WaterThawed, SnowLevelChanged
   ├─ river / ice / snow integrals                              │
   ├─ rain hours per day, rain fill units                       ▼
   └─ publishState() ──► carrier ──► (host calls the     B21 environment, R15 particles,
                                      same handler)      R09 sound, B03 Illness, AWaterBody

 PER PLAYER:  UShelterComponent (Character)  ──►  shelterValue, isIndoors, nearFire
              host computes ~1 per second, replicates to the owner only
 PER CONTAINER: URainCollectorComponent ──► IBPI_WaterContainer ──► clean water
```

Rule behind the picture (Doc02 19.1): **the subsystem is the logic, the carrier is the state.** A late joiner reads the carrier and sees the current weather [SPEC B14 amendment, Index A109].

---

## 3. Decisions this guide fixes (PROPOSED)

| ID | Decision | Why it was needed |
| --- | --- | --- |
| W-IG1 | `UWeatherSubsystem` exists on **every machine**; only the host changes state; every machine raises its local Weather messages from the carrier. | B14 2 says "on the host", B14 amendment says queries are "local on every machine". This is the same pattern as Time (R12-IG1). |
| W-IG2 | Carrier = `UWeatherCarrierComponent`, which already exists (empty) on `AAwakenGameState` as `weatherCarrier`, mirroring `UTimeCarrierComponent`. Two public replicated properties, both COND_None: `FS_WeatherState` and `TArray<FS_WaterBodyState>`. The carrier registers itself with the subsystem in `BeginPlay`. The host calls the same handler its clients run from OnRep (OnRep does not run on the host, R12 7). | Doc02 19.1 asks every framework to name its carrier and conditions. |
| W-IG3 | **Timers run only while something is active** (Doc02 5). The step timer runs only while `isMoving()` is true (rain or snow falling, a river off its target, ice or snow still moving) and stops when everything has settled; the shelter timer runs only while a player is registered. The end of a weather period uses the Time scheduler with an absolute finish time; a callback whose finish time no longer matches is ignored. An idle world needs no step: the period timer wakes Weather and `advanceTo` catches up over the quiet time exactly. The one exception is a non-shipping debug timer for `Awaken.Debug.Weather` (section 9.2). | Doc02 5 and 19.4: no standing timers, long timers are absolute. |
| W-IG4 | `advanceTo(targetGameTime)` is the **only** function that moves river, ice, snow, rain hours and periods. The step timer, the season handler, the sleep skip and restore all use it. The season key it integrates with changes only after it has caught up, so the 05:00 rollover is exact. It lives in a plain class (W-IG22), so a skip and the same time passing normally can be compared in a Tier 1 test. | One code path means a skip equals the same time passing normally (R12 3.6 step 3). |
| W-IG5 | Fields added: `periodIndex` (state), `iceSolid`, `hasCurrent`, `canFreeze` (water body). `periodIndex` lets clients see a new period of the same type; it is not saved and is rebuilt as the published value plus 1 on a new world or a load, so clients always raise `Weather.Changed`. `iceSolid` stores the thaw margin (it cannot be derived from the level alone) and **is saved**, as are `hasCurrent` and `canFreeze`, so a body that is not loaded yet still advances correctly and a body saved at 0.98 while freezing does not come back solid. | B14 lists three fields per body; these are the minimum extra. |
| W-IG6 | `E_WeatherSeasonKey` has five values (Spring, Summer, Fall, Winter, Snowy) as the table key. | R12 `E_Season` has four values plus a Snowy flag; the table needs five. |
| W-IG7 | Table rows carry `strengthMin/Max` and duration hours (0 = default 3 to 12). The starting rows (Step 6) translate B14 3.7, with the readings listed there. | B14 gives weights and words ("mostly light") but not a row format. |
| W-IG8 | Water bodies register with `FS_WaterBodyRegistration` (stable id, `hasCurrent`, `canFreeze`). Weather does not include B21's `E_WaterKind`. A record is created at first registration on the host; unregistering never deletes it. Queries take a `bodyId`, not a Location. | B21 includes Weather; the reverse include would be circular. Only `AWaterBody` knows which body is at a location. |
| W-IG9 | **Immersion direction.** B14 3.5 says the immersion event calls `ApplyImmersion`; B21 C.4 says B03 listens to `Water.Entered`. This guide follows B21: `AWaterBody` fills the freezing and frozen-surface flags from Weather queries, B03 calls `ApplyImmersion`. Weather never calls B03. | Doc00 4.2: no hard dependency on B03. |
| W-IG10 | `getColdExposureRate` returns the **environmental** rate (weather, season, snow depth, shelter, fire). B03 multiplies by the warm armor and warm clothes modifier it reads from R05. B14 section 7 says Weather queries Equipment; this guide moves that multiplication to B03. | Keeps Weather free of R05; B03 amendment already says the modifier is "read by the Illness source". |
| W-IG11 | `UShelterComponent` on the Character. The host steps all of them from one timer every `shelterIntervalSeconds`, running only while a player is registered; the value replicates COND_OwnerOnly. The roof test is one static function shared with the rain collector. | B14 3.7 says the server computes it for every player; B21 B.6 and R09 read the local player's value. After the B21 review (EF2) B21 itself no longer reads it; R09 and R15 do. |
| W-IG12 | Three small seams in Weather's own folder: `IBPI_WaterContainer`, `IBPI_WarmthSource`, `IBPI_IndoorZone`. Other frameworks implement them. | Doc00 4.2: reference through interfaces. |
| W-IG13 | The daily rain total is server only, kept per day number, saved in the World file. API: `getRainHoursOnDay`, `getRainHoursInRange`. A rain hour is an in-game hour of Rain or Storm at any strength. A step is credited to the day count at that moment. | B14 3.3 and B10 3.5 name the total but not its shape. |
| W-IG14 | Movement model: every value moves at a **constant rate toward a target**. River: target 30 (normal), about 60 in light rain, 100 in heavy rain or a storm; 12 in-game hours to reach a target from normal, 24 hours to fall back. Ice: 72 hours to freeze in Winter, 24 in the Snowy block, 48 to thaw otherwise. Snow: builds while it snows, melts outside Winter and Snowy (both rates UNWRITTEN). | B14 3.7 gives the times and levels, not the formula. |
| W-IG15 | World creation and re-derivation set ice and snow from the position in the season using the **same day counts as ice** (3, 1, 2): "derived the same way" [SPEC B14 3.7]. This needs two Time queries, `getSnowyBlockStartDay()` and `getSnowyBlockLengthDays()`, which R12 section 4 does not list yet (Open question 7). | B14 3.7 gives the formula only for Winter and the Snowy block. |
| W-IG16 | A skip longer than one game day (only a dev time command can do that) is not integrated. The state is re-derived from the calendar right after the rollover. A group sleep never spans a rollover until its end point (R12 3.6). | Walking several seasons needs history Time does not expose. |
| W-IG17 | Delivery of the three messages B14 leaves open: Weather.WaterFroze and WaterThawed are local on every machine from replicated state; Weather.SnowLevelChanged is local and raised when the level crosses a bucket (`snowBucketCount`, data); Weather.RainFilledContainer is server only. | Doc02 19.2 asks for a delivery column on every message. |
| W-IG18 | Save: through `UWeatherSaveParticipant`, a GameState component derived from `USaveParticipantComponent` exactly like `UTimeSaveParticipant` (key `Weather`, scope World, version 1; the base class registers it on the host). The subsystem has plain `getSnapshotForSave()` and `restoreFromSnapshot(record)`. Every field of the record is `SaveGame`. The period end is saved as an absolute game time; this equals "time left" because Time restores first (B06 order, step 3 then 4). | B14 3.7 says "time left"; R13 says World timestamps stay absolute; your Time and Save code fix the pattern. |
| W-IG19 | The strong-current threshold (about 85 percent) lives in the weather tuning table (Index A100). R07 and B21 read it through `getStrongCurrentThreshold()`. R07 keeps only its speed factor. | R07 3.15 and B14 3.7 both name the threshold. One owner avoids two copies. |
| W-IG20 | `forceWeather` returns a reason tag: Weather.FailReason.NotAuthority, NotReady or InvalidArgument; an empty tag means success. The "without blend" option of `Awaken.Weather.Set` is B21's snap, not Weather's. | Doc02 6: never a bare false. |
| W-IG21 | The data check is one pure function plus an automation test. | Doc02 19.8 asks for a check that fails the build. |
| W-IG22 | All state that moves with time lives in `FWeatherSimulation`, a plain C++ class with no world, no Time subsystem and no carrier. The subsystem owns one instance and feeds it the day number and the game time. | The central claim (W-IG4) must be testable without a map. |
| W-IG23 | Dev tools follow Time: `Awaken.Weather.Set` and a new read-only `Awaken.Weather.Dump` are console commands registered in `WeatherCheatCommands.cpp`, calling `UWeatherSubsystem::dev...` functions (non-shipping). The debug view is its own switch, `Awaken.Debug.Weather`, drawn with on-screen messages from the carrier. | B22 3.10: every guide closes with commands, a debug view, logs, tests and a two-player check (section 9). `UAwakenCheatManager` and `UAwakenDevSubsystem` are still empty placeholders, and B21 has not claimed `Awaken.Debug.Water`. |
| W-IG24 | The tuning table is the Primary Data Asset `DA_WeatherTuning_Default` (Primary Asset Type `WeatherTuning`), loaded through the Asset Manager exactly like `DA_TimeSettings_Default`. The season table is a Data Table the asset points at. No settings class. | Mirrors Time; one place for every number (Index A100). |

---

## 4. Step by step

Every step ends with **Done when**. Do not start the next step before that check passes.

### Step 1. Folders, module dependencies, log category

**Goal:** the skeleton, laid out as Doc02 20.3. One file per category for enums, structs, tags and delegates; the same tree under `Public/` and `Private/`.

**Your project already has part of it, as empty (0 byte) files:** `00Enums/E_WeatherFramework.h`, `01Structs/S_WeatherFramework.h`, `02Tags/T_WeatherFramework.h` and `.cpp`, `WeatherSubsystem.h` and `.cpp`, `RainCollectorComponent.h` and `.cpp`. Fill those in and create the rest. The carrier is **not** in this tree: `UWeatherCarrierComponent` already lives in `GameFrameworkClassTable/` (Step 8), and `DA_WeatherPresentation.h` under `CosmeticEventsEnvironmentPresentationFramework/` belongs to Doc B21.

```
Public/WeatherFramework/
    00Enums/E_WeatherFramework.h
    01Structs/S_WeatherFramework.h
    02Tags/T_WeatherFramework.h
    03Interfaces/BPI_WaterContainer.h
    03Interfaces/BPI_WarmthSource.h
    03Interfaces/BPI_IndoorZone.h
    04Delegates/D_WeatherFramework.h
    WeatherLog.h
    DA_WeatherTuning.h
    WeatherMathLibrary.h
    WeatherSimulation.h
    WeatherSubsystem.h
    WeatherSaveParticipant.h
    ShelterComponent.h
    RainCollectorComponent.h
    WeatherValidation.h

Private/WeatherFramework/
    02Tags/T_WeatherFramework.cpp
    WeatherLog.cpp
    DA_WeatherTuning.cpp
    WeatherMathLibrary.cpp
    WeatherSimulation.cpp
    WeatherSubsystem.cpp
    WeatherSubsystemSave.cpp
    WeatherSaveParticipant.cpp
    ShelterComponent.cpp
    RainCollectorComponent.cpp
    WeatherValidation.cpp
    WeatherCheatCommands.cpp
    Tests/WeatherFrameworkTests.cpp
```

Content (made in Step 6): `DT_SeasonWeather` and `DA_WeatherTuning_Default`, in your project's folder for framework content.

1. `TheAwaken.Build.cs` already lists `GameplayTags`, `GameplayMessageRuntime` and `DeveloperSettings`. Weather needs nothing more. (Do not add `NetCore`; Time and Save work without it.)
2. Add the log category (B22 3.6 names it `LogAwakenWeather`).

`WeatherLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenWeather, Log, All);
```

`WeatherLog.cpp`

```cpp
#include "WeatherFramework/WeatherLog.h"

DEFINE_LOG_CATEGORY(LogAwakenWeather);
```

B22 3.6 also says every line names the machine role (Host, Client or Offline) and, where it applies, the stable id of the thing. The subsystem has a small `roleName()` for this (Step 9), as `UTimeSubsystem` does. Time declares `LogAwakenTime` inside `TimeSubsystem.h`; Weather keeps its category in its own small file so the plain simulation class and the tests can log without including the subsystem.

3. `D_WeatherFramework.h` stays as a one-line placeholder. Weather declares no delegate type: it speaks through Gameplay Messages (Doc02 11), and a second event mechanism is not allowed.

```cpp
#pragma once

// Weather declares no delegate types. Messages are used instead (Doc02 11).
```

**Done when:** the project compiles with the empty files and the log category.

---

### Step 2. Enums

**Goal:** the three small closed enums [SPEC B14 3.2; W-IG6]. Rain and snow strength is a number, not extra enum values.

`Public/WeatherFramework/00Enums/E_WeatherFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_WeatherFramework.generated.h"

UENUM(BlueprintType)
enum class E_WeatherType : uint8{
    Clear,
    Cloudy,
    Rain,
    Storm,
    Fog,
    Snow,
    Blizzard
};

// The key of DT_SeasonWeather. R12's E_Season has four values; Snowy is a flag there.
UENUM(BlueprintType)
enum class E_WeatherSeasonKey : uint8{
    Spring,
    Summer,
    Fall,
    Winter,
    Snowy
};

// Below 35 light, 35 to 70 normal, above 70 heavy (B14 3.7). The limits are data.
UENUM(BlueprintType)
enum class E_WeatherStrengthBand : uint8{
    Light,
    Normal,
    Heavy
};
```

**Done when:** it compiles and `E_WeatherType` shows in a Blueprint dropdown.

---

### Step 3. Structs

**Goal:** every struct in one file [Doc02 20.3]. Three groups: replicated state, data rows, save records and message payloads.

`Public/WeatherFramework/01Structs/S_WeatherFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Misc/Guid.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "S_WeatherFramework.generated.h"

class AActor;

// ---------------- Replicated state (carrier) ----------------

USTRUCT(BlueprintType)
struct FS_WeatherState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_WeatherType type = E_WeatherType::Clear;

    // 0 to 100. Used by Rain, Storm, Snow and Blizzard.
    UPROPERTY(BlueprintReadOnly)
    float strength = 0.0f;

    // Absolute game time, in game seconds, at which this period ends (Doc02 19.4).
    UPROPERTY(BlueprintReadOnly)
    int64 periodEndGameTime = 0;

    // 0 to 1, one value for the world.
    UPROPERTY(BlueprintReadOnly)
    float snowLevel = 0.0f;

    // Counts up with every new period. Not saved: rebuilt as the published value plus 1 on a load. [W-IG5]
    UPROPERTY(BlueprintReadOnly)
    int32 periodIndex = 0;

    bool operator==(const FS_WeatherState& other) const{
        return type == other.type && strength == other.strength && periodEndGameTime == other.periodEndGameTime && snowLevel == other.snowLevel && periodIndex == other.periodIndex;
    }
};

USTRUCT(BlueprintType)
struct FS_WaterBodyState{
    GENERATED_BODY()

    // Stable id of the placed AWaterBody (Doc02 19.3, designer-placed kind).
    UPROPERTY(BlueprintReadOnly)
    FGuid bodyId;

    // 0 to 1.
    UPROPERTY(BlueprintReadOnly)
    float iceLevel = 0.0f;

    // 0 to 100, normal 30.
    UPROPERTY(BlueprintReadOnly)
    float riverStrength = 0.0f;

    // True while the ice collision is on (level reached 1, not yet below 1 minus the margin). Saved, because the level
    // alone cannot tell freezing from thawing near 1. [W-IG5]
    UPROPERTY(BlueprintReadOnly)
    bool iceSolid = false;

    UPROPERTY(BlueprintReadOnly)
    bool hasCurrent = false;

    UPROPERTY(BlueprintReadOnly)
    bool canFreeze = false;

    bool operator==(const FS_WaterBodyState& other) const{
        return bodyId == other.bodyId && iceLevel == other.iceLevel && riverStrength == other.riverStrength && iceSolid == other.iceSolid && hasCurrent == other.hasCurrent && canFreeze == other.canFreeze;
    }
};

// What AWaterBody (Doc B21) tells Weather when it loads. [W-IG8]
USTRUCT(BlueprintType)
struct FS_WaterBodyRegistration{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FGuid bodyId;

    // River and Stream: true. Lake and Sea: false.
    UPROPERTY(BlueprintReadWrite)
    bool hasCurrent = false;

    // River, Stream and Lake: true. Sea: see Open question 6.
    UPROPERTY(BlueprintReadWrite)
    bool canFreeze = false;
};

// Per player, owner only. [W-IG11]
USTRUCT(BlueprintType)
struct FS_ShelterState{
    GENERATED_BODY()

    // 0 to 1. The share of the upward traces that found a roof, piece or overhang.
    UPROPERTY(BlueprintReadOnly)
    float shelterValue = 0.0f;

    // Six or more of eight sideways traces hit walls, or the player is inside an indoor zone.
    UPROPERTY(BlueprintReadOnly)
    bool isIndoors = false;

    // A lit warmth source is close enough.
    UPROPERTY(BlueprintReadOnly)
    bool nearFire = false;

    bool operator==(const FS_ShelterState& other) const{
        return shelterValue == other.shelterValue && isIndoors == other.isIndoors && nearFire == other.nearFire;
    }
};

// What a water container reports to the rain collector. [W-IG12]
USTRUCT(BlueprintType)
struct FS_ContainerWaterState{
    GENERATED_BODY()

    // A container holds one kind at a time (B14 3.4).
    UPROPERTY(BlueprintReadWrite)
    bool holdsUncleanWater = false;

    UPROPERTY(BlueprintReadWrite)
    bool isBoiling = false;

    // Units of clean water the container can still take.
    UPROPERTY(BlueprintReadWrite)
    int32 freeCapacity = 0;
};

// ---------------- Data row (DT_SeasonWeather) ----------------

USTRUCT(BlueprintType)
struct FS_SeasonWeatherRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_WeatherSeasonKey seasonKey = E_WeatherSeasonKey::Spring;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_WeatherType weatherType = E_WeatherType::Clear;

    // Percent of weather periods of this season. The weights of one season sum to 100.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float weight = 0.0f;

    // Strength is drawn evenly between the two. Clear, Cloudy and Fog use 0 and 0.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="100.0"))
    float strengthMin = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="100.0"))
    float strengthMax = 0.0f;

    // In-game hours. 0 means the default of the tuning table (3 to 12).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float durationMinHours = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float durationMaxHours = 0.0f;
};

// ---------------- Save records (World file) ----------------

// Every field is SaveGame, and so are the fields of the nested structs: the Save framework writes through
// SaveGameToMemory, which skips every property without the SaveGame flag (same rule as FS_TimeSaveRecord).
USTRUCT(BlueprintType)
struct FS_WaterBodySaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    FGuid bodyId;

    UPROPERTY(SaveGame)
    float iceLevel = 0.0f;

    UPROPERTY(SaveGame)
    float riverStrength = 0.0f;

    UPROPERTY(SaveGame)
    bool iceSolid = false;

    UPROPERTY(SaveGame)
    bool hasCurrent = false;

    UPROPERTY(SaveGame)
    bool canFreeze = false;
};

USTRUCT(BlueprintType)
struct FS_RainDayRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int64 dayNumber = 0;

    UPROPERTY(SaveGame)
    float rainHours = 0.0f;
};

USTRUCT(BlueprintType)
struct FS_WeatherSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    E_WeatherType type = E_WeatherType::Clear;

    UPROPERTY(SaveGame)
    float strength = 0.0f;

    UPROPERTY(SaveGame)
    int64 periodEndGameTime = 0;

    UPROPERTY(SaveGame)
    float snowLevel = 0.0f;

    UPROPERTY(SaveGame)
    TArray<FS_WaterBodySaveRecord> waterBodies;

    UPROPERTY(SaveGame)
    TArray<FS_RainDayRecord> rainDays;
};

// ---------------- Message payloads (Doc02 11) ----------------

USTRUCT(BlueprintType)
struct FS_WeatherChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_WeatherType oldType = E_WeatherType::Clear;

    UPROPERTY(BlueprintReadOnly)
    E_WeatherType newType = E_WeatherType::Clear;
};

USTRUCT(BlueprintType)
struct FS_WeatherWaterMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FGuid bodyId;
};

USTRUCT(BlueprintType)
struct FS_WeatherSnowMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    float snowLevel = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    int32 bucket = 0;
};

USTRUCT(BlueprintType)
struct FS_WeatherRainFilledMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TWeakObjectPtr<AActor> container;

    UPROPERTY(BlueprintReadOnly)
    int32 amount = 0;
};
```

**Done when:** it compiles and `S_WeatherState` and `S_SeasonWeatherRow` appear in the editor (the editor drops the `F`, Doc02 20.2).

---

### Step 4. Tags

**Goal:** the Weather tag root. The five names are in the Tag Registry as PROPOSED (B14 section 4); the three reason tags are new [W-IG20]. Tag strings stay `Domain.Noun.Verb`; only the C++ variable uses `T_` [Doc02 20.2].

`Public/WeatherFramework/02Tags/T_WeatherFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Messages (Doc B14 section 4)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_Changed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_WaterFroze);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_WaterThawed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_SnowLevelChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_RainFilledContainer);

// Refusal reasons (Doc02 6) [W-IG20]
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_FailReason_NotReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Weather_FailReason_InvalidArgument);
```

`Private/WeatherFramework/02Tags/T_WeatherFramework.cpp`

```cpp
#include "WeatherFramework/02Tags/T_WeatherFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Weather_Changed, "Weather.Changed");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_WaterFroze, "Weather.WaterFroze");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_WaterThawed, "Weather.WaterThawed");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_SnowLevelChanged, "Weather.SnowLevelChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_RainFilledContainer, "Weather.RainFilledContainer");

UE_DEFINE_GAMEPLAY_TAG(T_Weather_FailReason_NotAuthority, "Weather.FailReason.NotAuthority");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_FailReason_NotReady, "Weather.FailReason.NotReady");
UE_DEFINE_GAMEPLAY_TAG(T_Weather_FailReason_InvalidArgument, "Weather.FailReason.InvalidArgument");
```

Delivery of each message (Doc02 19.2):

| Message | Payload | Delivery | Listener |
| --- | --- | --- | --- |
| Weather.Changed | `FS_WeatherChangedMessage` (old and new type) | Local on every machine, raised from the replicated state [SPEC B14 amendment, Index A87] | B21, R15, R09 |
| Weather.WaterFroze, Weather.WaterThawed | `FS_WeatherWaterMessage` | Local on every machine, from replicated state [W-IG17] | B21 (`AWaterBody`), R09 |
| Weather.SnowLevelChanged | `FS_WeatherSnowMessage` | Local on every machine; raised when the level crosses a bucket [W-IG17] | B21, R09 |
| Weather.RainFilledContainer | `FS_WeatherRainFilledMessage` | Server only [W-IG17] | None named in any document |

**Done when:** all eight tags show in the editor's tag picker (Project Settings > Gameplay Tags, or any tag dropdown).

---

### Step 5. Interfaces (three seams)

**Goal:** the places where Weather meets frameworks it must not include [W-IG12, Doc00 4.2]. Written like your `BPI_SaveParticipant.h`: `UINTERFACE(MinimalAPI, Blueprintable)` and `class THEAWAKEN_API IBPI_...`.

`03Interfaces/BPI_WaterContainer.h`: implemented by the water-storage container (R01 or B11 owns the container).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "BPI_WaterContainer.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_WaterContainer : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_WaterContainer{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    FS_ContainerWaterState getWaterState();

    // Adds clean water. Returns how many units went in.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    int32 addCleanWater(int32 units);
};
```

`03Interfaces/BPI_WarmthSource.h`: implemented by a lit fire piece (B01). Optional (Step 14).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_WarmthSource.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_WarmthSource : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_WarmthSource{
    GENERATED_BODY()

public:
    // True while the source is lit (Interaction.FireSource toggle, Doc B11).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isProvidingWarmth();

    // Distance in cm within which the player counts as warmed. The value is data (Open question 8).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    float getWarmthRadius();
};
```

`03Interfaces/BPI_IndoorZone.h`: implemented by whatever marks a cave or dungeon (Open question 4).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_IndoorZone.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_IndoorZone : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_IndoorZone{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool containsPoint(FVector location);
};
```

**Done when:** it compiles. (The interfaces have no callers yet.)

---

### Step 6. Data: tuning asset and season table

**Goal:** all numbers in data, in one tuning table [SPEC B14 3.7, Index A100; Doc02 19.8]. The table is the Primary Data Asset `DA_WeatherTuning_Default`; the season rows are a Data Table it points at. Values written in a document are filled in. Values nobody wrote are **0 or neutral** and a data check warns.

#### 6.1 The tuning asset

`Public/WeatherFramework/DA_WeatherTuning.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "DA_WeatherTuning.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_WeatherTuning : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UDA_WeatherTuning();

    float getColdBaseRate(E_WeatherSeasonKey key) const;

    // ---- Data ----
    // The season table of 6.2. A soft pointer, loaded by the subsystem in Initialize.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Data")
    TSoftObjectPtr<UDataTable> seasonWeatherTable;

    // ---- Periods [SPEC B14 3.7] ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Periods")
    float defaultPeriodMinHours = 3.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Periods")
    float defaultPeriodMaxHours = 12.0f;

    // Below this a strength is Light. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Periods")
    float lightBelow = 35.0f;

    // Above this a strength is Heavy. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Periods")
    float heavyAbove = 70.0f;

    // Real seconds between host steps. Engineering value, not a design value. [W-IG3]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Periods")
    float weatherStepSeconds = 5.0f;

    // ---- River [SPEC B14 3.7, A100] ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverNormalLevel = 30.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverMaxLevel = 100.0f;

    // Light rain raises a river "slowly to about 60". [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverTargetLightRain = 60.0f;

    // Heavy rain or a storm takes it to 100. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverTargetHeavyRain = 100.0f;

    // [UNWRITTEN] Normal rain. 0 means the middle of the light and heavy targets.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverTargetNormalRain = 0.0f;

    // In-game hours to reach a target from the normal level. [SPEC: about 12]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverRiseHours = 12.0f;

    // In-game hours to fall from the maximum back to normal. [SPEC: about 24]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float riverFallHours = 24.0f;

    // Above this, players and NPCs move very slowly (R07 3.15). Read through the subsystem. [SPEC, W-IG19]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="River")
    float strongCurrentThreshold = 85.0f;

    // ---- Ice [SPEC B14 3.7 and 8] ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ice")
    float iceHoursToFreezeWinter = 72.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ice")
    float iceHoursToFreezeSnowy = 24.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ice")
    float iceHoursToThaw = 48.0f;

    // The name is approved (Index A99). [UNWRITTEN] the value; 0.02 keeps the collision from flickering.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ice")
    float iceThawMargin = 0.02f;

    // ---- Snow [UNWRITTEN] ----
    // Levels per in-game hour at strength 100; scaled by strength. 0 = snow never builds.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snow")
    float snowAccumulatePerHourAtFull = 0.0f;

    // Levels per in-game hour lost outside Winter and the Snowy block. 0 = snow never melts.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snow")
    float snowMeltPerHour = 0.0f;

    // Weather.SnowLevelChanged fires when the level crosses one of this many equal steps. [W-IG17]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Snow")
    int32 snowBucketCount = 10;

    // ---- Cold exposure [UNWRITTEN: "set in playtest", Index A100] ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    TMap<E_WeatherSeasonKey, float> coldRateBySeason;

    // Added at rain strength 100, scaled down by the shelter value.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float rainColdAddendAtFull = 0.0f;

    // The rate is multiplied by 1 + this * snowLevel ("deeper snow raises the rate", B14 3.6).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float snowDepthColdFactor = 0.0f;

    // Multipliers at full shelter, indoors and near a fire. 1 = no reduction.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float shelteredColdMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float indoorsColdMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float fireColdMultiplier = 1.0f;

    // 0 = the fire check is off. Each source also reports its own radius. [UNWRITTEN, B14 section 8]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cold")
    float fireSearchRadius = 0.0f;

    // ---- Shelter [SPEC B14 3.7 unless marked] ----
    // About once per second. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    float shelterIntervalSeconds = 1.0f;

    // About 10 m. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    float shelterUpTraceDistance = 1000.0f;

    // "A few". [UNWRITTEN] the exact count.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    int32 shelterUpTraceCount = 3;

    // Ring radius of the upward traces, cm. [UNWRITTEN]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    float shelterUpTraceSpread = 50.0f;

    // Eight sideways traces. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    int32 shelterSideTraceCount = 8;

    // Length of a sideways trace, cm. [UNWRITTEN]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    float shelterSideTraceDistance = 300.0f;

    // Six or more hits count as indoors. [SPEC]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    int32 indoorsWallHitCount = 6;

    // A value at or above this counts as sheltered from rain and snow. [UNWRITTEN]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    float shelteredThreshold = 0.5f;

    // Which collision channel the roof and wall traces use (Open question 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shelter")
    TEnumAsByte<ECollisionChannel> shelterTraceChannel = ECC_Visibility;

    // ---- Rain fill and history ----
    // Units of clean water per in-game hour at rain strength 100, scaled by strength. 0 = rain fills nothing. [UNWRITTEN]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rain")
    float rainFillUnitsPerHourAtFull = 0.0f;

    // How many past days of rain hours are kept. B10 3.5 credits rain from the planting day, and crops pause through
    // Winter and Snowy, so a crop planted late in Fall still counts rain in Spring. One year is 4 seasons of 30 days. [UNWRITTEN]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rain")
    int32 rainHistoryDays = 120;
};
```

`Private/WeatherFramework/DA_WeatherTuning.cpp`

```cpp
#include "WeatherFramework/DA_WeatherTuning.h"

UDA_WeatherTuning::UDA_WeatherTuning(){
    coldRateBySeason.Add(E_WeatherSeasonKey::Spring, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Summer, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Fall, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Winter, 0.0f);
    coldRateBySeason.Add(E_WeatherSeasonKey::Snowy, 0.0f);
}

float UDA_WeatherTuning::getColdBaseRate(E_WeatherSeasonKey key) const{
    const float* rate = coldRateBySeason.Find(key);
    if(rate == nullptr){
        return 0.0f;
    }
    return *rate;
}
```

#### 6.2 Registering the tuning asset

`UTimeSubsystem` loads `DA_TimeSettings_Default` through the Asset Manager (`FPrimaryAssetType("TimeSettings")`), not through a settings class. Weather does the same [W-IG24]:

1. Project Settings > Asset Manager > Primary Asset Types to Scan: add a type named `WeatherTuning`, base class `DA_WeatherTuning`, the folder that holds the asset, exactly as you did for `TimeSettings`.
2. Content Browser > Miscellaneous > Data Asset, class **DA_WeatherTuning**, named `DA_WeatherTuning_Default` (the subsystem asks for exactly this id, Step 10).

#### 6.3 The season table

In the Content Browser: Miscellaneous > Data Table, row structure **S_SeasonWeatherRow**, name `DT_SeasonWeather`. Import this CSV (Reimport keeps the rows editable later). Then open `DA_WeatherTuning_Default` and set its **Season Weather Table** to `DT_SeasonWeather`.

```csv
---,seasonKey,weatherType,weight,strengthMin,strengthMax,durationMinHours,durationMaxHours
spring_clear,Spring,Clear,35,0,0,0,0
spring_cloudy,Spring,Cloudy,25,0,0,0,0
spring_rain_light,Spring,Rain,24,0,34,0,0
spring_rain_normal,Spring,Rain,6,35,70,0,0
spring_fog,Spring,Fog,10,0,0,0,0
summer_clear,Summer,Clear,55,0,0,0,0
summer_cloudy,Summer,Cloudy,20,0,0,0,0
summer_rain,Summer,Rain,10,0,100,0,0
summer_storm,Summer,Storm,15,71,100,3,5
fall_clear,Fall,Clear,20,0,0,0,0
fall_cloudy,Fall,Cloudy,30,0,0,0,0
fall_rain,Fall,Rain,30,0,100,0,0
fall_fog,Fall,Fog,15,0,0,0,0
fall_storm,Fall,Storm,5,71,100,0,0
winter_clear,Winter,Clear,25,0,0,0,0
winter_cloudy,Winter,Cloudy,35,0,0,0,0
winter_snow_light,Winter,Snow,15,0,34,0,0
winter_rain_light,Winter,Rain,15,0,34,0,0
winter_fog,Winter,Fog,10,0,0,0,0
snowy_snow_heavy,Snowy,Snow,48,71,100,0,0
snowy_snow_normal,Snowy,Snow,12,35,70,0,0
snowy_snow_light,Snowy,Snow,25,0,34,0,0
snowy_blizzard,Snowy,Blizzard,15,100,100,0,0
```

How each row follows B14 3.7, and where this guide had to read it:

| Season | B14 3.7 says | Rows | Reading to confirm |
| --- | --- | --- | --- |
| Spring | clear 35, cloudy 25, rain 30 (mostly light), fog 10 | weights as written | "Mostly light" is split 24 light + 6 normal (80 / 20). Total stays 30 |
| Summer | clear 55, cloudy 20, rain 10, storm 15 (short, 3 to 5 hours) | weights and 3 to 5 hours as written | Summer rain has no strength in 3.7: full range 0 to 100. Storm is "heavy rain with wind": 71 to 100 |
| Fall | clear 20, cloudy 30, rain 30, fog 15, storm 5 | as written | Same readings for rain and storm strength |
| Winter outside Snowy | clear 25, cloudy 35, light snow 15, light rain 15, fog 10 | as written | "Light" = 0 to 34 |
| Snowy block | snow 60 (mostly heavy), light snow 25, blizzard 15, no clear | as written, no Clear row | "Mostly heavy" is split 48 heavy + 12 normal (80 / 20). Blizzard is "the strongest snow": strength 100 |

Default period length is 3 to 12 in-game hours [SPEC 3.7]; 0 in a row means "use the default". One in-game hour is 2.5 real minutes.

**Done when:** (1) the project compiles; (2) the table opens with 23 rows, weights of each season summing to 100; (3) `DA_WeatherTuning_Default` is registered under the Primary Asset Type `WeatherTuning` and its Season Weather Table points at `DT_SeasonWeather`; (4) the Snowy rows contain no Clear.

---

### Step 7. The math library (pure logic, no world)

**Goal:** all numbers-in, numbers-out logic in one static class, so Tier 1 tests (B22 3.7) can run it in seconds with no world. The subsystem only calls it [W-IG14].

`Public/WeatherFramework/WeatherMathLibrary.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherMathLibrary.generated.h"

class UDA_WeatherTuning;

UCLASS()
class THEAWAKEN_API UWeatherMathLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Query
    static E_WeatherSeasonKey makeSeasonKey(E_Season season, bool snowyBlockActive);
    static bool isRainType(E_WeatherType type);
    static bool isSnowType(E_WeatherType type);
    static E_WeatherStrengthBand getStrengthBand(float strength, const UDA_WeatherTuning& tuning);
    static float getRiverTarget(E_WeatherType type, float strength, const UDA_WeatherTuning& tuning);
    static float stepRiverStrength(float current, float target, float hours, const UDA_WeatherTuning& tuning);
    static float stepIceLevel(float current, E_WeatherSeasonKey key, float hours, const UDA_WeatherTuning& tuning);
    static bool updateIceSolid(bool wasSolid, float iceLevel, const UDA_WeatherTuning& tuning);
    static float stepSnowLevel(float current, E_WeatherType type, float strength, E_WeatherSeasonKey key, float hours, const UDA_WeatherTuning& tuning);
    static float deriveCalendarLevel(E_WeatherSeasonKey key, int32 dayInSeason, int32 snowyStartDay, int32 snowyLengthDays, float winterDays, float snowyDays, float thawDays);
    static const FS_SeasonWeatherRow* pickWeightedRow(const TArray<FS_SeasonWeatherRow>& rows, float roll01);
    static float moveToward(float current, float target, float maxDelta);
};
```

`Private/WeatherFramework/WeatherMathLibrary.cpp`

```cpp
#include "WeatherFramework/WeatherMathLibrary.h"
#include "WeatherFramework/DA_WeatherTuning.h"

E_WeatherSeasonKey UWeatherMathLibrary::makeSeasonKey(E_Season season, bool snowyBlockActive){
    switch(season){
        case E_Season::Spring:{
            return E_WeatherSeasonKey::Spring;
        }
        case E_Season::Summer:{
            return E_WeatherSeasonKey::Summer;
        }
        case E_Season::Fall:{
            return E_WeatherSeasonKey::Fall;
        }
        case E_Season::Winter:{
            if(snowyBlockActive){
                return E_WeatherSeasonKey::Snowy;
            }
            return E_WeatherSeasonKey::Winter;
        }
    }
    return E_WeatherSeasonKey::Spring;
}

bool UWeatherMathLibrary::isRainType(E_WeatherType type){
    return type == E_WeatherType::Rain || type == E_WeatherType::Storm;
}

bool UWeatherMathLibrary::isSnowType(E_WeatherType type){
    return type == E_WeatherType::Snow || type == E_WeatherType::Blizzard;
}

E_WeatherStrengthBand UWeatherMathLibrary::getStrengthBand(float strength, const UDA_WeatherTuning& tuning){
    if(strength < tuning.lightBelow){
        return E_WeatherStrengthBand::Light;
    }
    if(strength > tuning.heavyAbove){
        return E_WeatherStrengthBand::Heavy;
    }
    return E_WeatherStrengthBand::Normal;
}

float UWeatherMathLibrary::getRiverTarget(E_WeatherType type, float strength, const UDA_WeatherTuning& tuning){
    if(!isRainType(type)){
        return tuning.riverNormalLevel;
    }
    if(type == E_WeatherType::Storm){
        return tuning.riverTargetHeavyRain;
    }
    switch(getStrengthBand(strength, tuning)){
        case E_WeatherStrengthBand::Light:{
            return tuning.riverTargetLightRain;
        }
        case E_WeatherStrengthBand::Heavy:{
            return tuning.riverTargetHeavyRain;
        }
        case E_WeatherStrengthBand::Normal:{
            if(tuning.riverTargetNormalRain > 0.0f){
                return tuning.riverTargetNormalRain;
            }
            return (tuning.riverTargetLightRain + tuning.riverTargetHeavyRain) * 0.5f;
        }
    }
    return tuning.riverNormalLevel;
}

float UWeatherMathLibrary::moveToward(float current, float target, float maxDelta){
    if(target > current){
        return FMath::Min(current + maxDelta, target);
    }
    return FMath::Max(current - maxDelta, target);
}

float UWeatherMathLibrary::stepRiverStrength(float current, float target, float hours, const UDA_WeatherTuning& tuning){
    if(target > current){
        // Same time to reach any target from normal, so a smaller target means a slower rise.
        const float riseRate = (target - tuning.riverNormalLevel) / FMath::Max(tuning.riverRiseHours, 0.01f);
        return moveToward(current, target, riseRate * hours);
    }
    const float fallRate = (tuning.riverMaxLevel - tuning.riverNormalLevel) / FMath::Max(tuning.riverFallHours, 0.01f);
    return moveToward(current, target, fallRate * hours);
}

float UWeatherMathLibrary::stepIceLevel(float current, E_WeatherSeasonKey key, float hours, const UDA_WeatherTuning& tuning){
    float target = 0.0f;
    float hoursToMove = tuning.iceHoursToThaw;
    if(key == E_WeatherSeasonKey::Snowy){
        target = 1.0f;
        hoursToMove = tuning.iceHoursToFreezeSnowy;
    }else if(key == E_WeatherSeasonKey::Winter){
        target = 1.0f;
        hoursToMove = tuning.iceHoursToFreezeWinter;
    }
    const float ratePerHour = 1.0f / FMath::Max(hoursToMove, 0.01f);
    return moveToward(current, target, ratePerHour * hours);
}

bool UWeatherMathLibrary::updateIceSolid(bool wasSolid, float iceLevel, const UDA_WeatherTuning& tuning){
    if(wasSolid){
        // Switches off only below 1 minus the margin (Index A97, A99).
        return iceLevel >= 1.0f - tuning.iceThawMargin;
    }
    return iceLevel >= 1.0f;
}

float UWeatherMathLibrary::stepSnowLevel(float current, E_WeatherType type, float strength, E_WeatherSeasonKey key, float hours, const UDA_WeatherTuning& tuning){
    float level = current;
    if(isSnowType(type)){
        level += tuning.snowAccumulatePerHourAtFull * (strength / 100.0f) * hours;
    }else if(key != E_WeatherSeasonKey::Winter && key != E_WeatherSeasonKey::Snowy){
        level -= tuning.snowMeltPerHour * hours;
    }
    return FMath::Clamp(level, 0.0f, 1.0f);
}

// Used at world creation and after a long dev skip. Same formula for ice and snow (W-IG15):
// in Winter, min(1, plain days / winterDays + snowy days / snowyDays); in Spring, the thaw runs down from 1.
float UWeatherMathLibrary::deriveCalendarLevel(E_WeatherSeasonKey key, int32 dayInSeason, int32 snowyStartDay, int32 snowyLengthDays, float winterDays, float snowyDays, float thawDays){
    switch(key){
        case E_WeatherSeasonKey::Spring:{
            const float level = 1.0f - static_cast<float>(dayInSeason) / FMath::Max(thawDays, 0.01f);
            return FMath::Clamp(level, 0.0f, 1.0f);
        }
        case E_WeatherSeasonKey::Winter:
        case E_WeatherSeasonKey::Snowy:{
            int32 snowyDaysSoFar = 0;
            if(snowyLengthDays > 0){
                snowyDaysSoFar = FMath::Clamp(dayInSeason - snowyStartDay, 0, snowyLengthDays);
            }
            const int32 plainDaysSoFar = FMath::Max(0, dayInSeason - snowyDaysSoFar);
            const float level = static_cast<float>(plainDaysSoFar) / FMath::Max(winterDays, 0.01f) + static_cast<float>(snowyDaysSoFar) / FMath::Max(snowyDays, 0.01f);
            return FMath::Clamp(level, 0.0f, 1.0f);
        }
        default:{
            return 0.0f;
        }
    }
}

const FS_SeasonWeatherRow* UWeatherMathLibrary::pickWeightedRow(const TArray<FS_SeasonWeatherRow>& rows, float roll01){
    float total = 0.0f;
    for(const FS_SeasonWeatherRow& row : rows){
        total += row.weight;
    }
    if(total <= 0.0f){
        return nullptr;
    }
    const float target = FMath::Clamp(roll01, 0.0f, 0.99999f) * total;
    float running = 0.0f;
    for(const FS_SeasonWeatherRow& row : rows){
        running += row.weight;
        if(target < running){
            return &row;
        }
    }
    return &rows.Last();
}
```

Check against your Time header: the enum is `E_Season` with Spring, Summer, Fall, Winter [SPEC R12 5], in `Public/TimeFramework/00Enums/E_TimeFramework.h` [SPEC R12 10]. `dayInSeason` is the number of days **already passed** in the season (B14 3.7 "d"); open `GetDayInSeason()` in R12 and confirm it counts from 0.

**Done when:** it compiles. (Tests for this class come in Step 18; you can write the first one now.)

---

### Step 8. The Weather carrier (it already exists on the GameState)

**Goal:** fill in the replicated carrier [W-IG2, Doc02 19.1, Doc B19 3.1]. It holds state only, and it tells the subsystem that something arrived.

**It already exists.** Your project has an empty `UWeatherCarrierComponent` in `Public/GameFrameworkClassTable/WeatherCarrierComponent.h` and `Private/GameFrameworkClassTable/WeatherCarrierComponent.cpp`, and `AAwakenGameState` already creates it as `weatherCarrier` with the getter `getWeather()`. **Do not add a second component and do not touch the GameState.** Replace the contents of those two files. The pattern is copied from `UTimeCarrierComponent` next to it: public replicated members, an `OnRep` for each, and a subsystem that learns about the carrier in `BeginPlay`.

`Public/GameFrameworkClassTable/WeatherCarrierComponent.h`

```cpp
// Public/GameFrameworkClassTable/WeatherCarrierComponent.h
#pragma once
#include "Components/ActorComponent.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherCarrierComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UWeatherCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UWeatherCarrierComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const override;

    // COND_None: every player must see the same weather (Doc02 8, 19.1)
    UPROPERTY(ReplicatedUsing=OnRep_weatherState)
    FS_WeatherState weatherState;

    UPROPERTY(ReplicatedUsing=OnRep_waterBodies)
    TArray<FS_WaterBodyState> waterBodies;

    UFUNCTION()
    void OnRep_weatherState(const FS_WeatherState& previous);

    UFUNCTION()
    void OnRep_waterBodies(const TArray<FS_WaterBodyState>& previous);
};
```

`Private/GameFrameworkClassTable/WeatherCarrierComponent.cpp`. This first version compiles on its own: `BeginPlay`, `EndPlay` and the two `OnRep` bodies only call the parent for now. Step 13 replaces them once `UWeatherSubsystem` exists.

```cpp
// Private/GameFrameworkClassTable/WeatherCarrierComponent.cpp
#include "GameFrameworkClassTable/WeatherCarrierComponent.h"
#include "Net/UnrealNetwork.h"

UWeatherCarrierComponent::UWeatherCarrierComponent(){
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = false;
}

void UWeatherCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const{
    Super::GetLifetimeReplicatedProps(lifetimeProps);
    DOREPLIFETIME_CONDITION(UWeatherCarrierComponent, weatherState, COND_None);
    DOREPLIFETIME_CONDITION(UWeatherCarrierComponent, waterBodies, COND_None);
}

// The next three functions and the two OnRep bodies are finished in Step 13.
void UWeatherCarrierComponent::BeginPlay(){
    Super::BeginPlay();
}

void UWeatherCarrierComponent::EndPlay(const EEndPlayReason::Type reason){
    Super::EndPlay(reason);
}

void UWeatherCarrierComponent::OnRep_weatherState(const FS_WeatherState& previous){
}

void UWeatherCarrierComponent::OnRep_waterBodies(const TArray<FS_WaterBodyState>& previous){
}
```

`PrimaryComponentTick.bCanEverTick` is an engine member, so its `b` prefix is forced (Doc02 20.5).

Scale note: water bodies replicate as one array. A fresh array travels whole whenever one value changes. That is fine for a few dozen bodies. Past about 100 bodies, change the array to an `FFastArraySerializer`; nothing else in this guide changes.

**Done when:** the project compiles; in a listen-server test (one client), `AAwakenGameState::getWeather()` is non-null on both machines.

---

### Step 9. The subsystem: header, lifecycle, queries

**Goal:** declare the whole subsystem once, then fill the functions step by step. It exists on every machine [W-IG1]. The shape follows `UTimeSubsystem` in your project: a static `get`, `registerCarrier`, `handle...Replicated` functions, `raise` for messages, and `dev...` functions for the console. All state that moves with time lives in `FWeatherSimulation` (Steps 10 and 11); the subsystem connects it to Time, the carrier and the messages. The save is **not** in the subsystem: it is a GameState component, like `UTimeSaveParticipant` (Step 16). In the main menu map there is no carrier, so the subsystem stays inert there.

`Public/WeatherFramework/WeatherSubsystem.h` (the file exists and is empty)

```cpp
#pragma once
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherFramework/WeatherSimulation.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "WeatherSubsystem.generated.h"

class UDA_WeatherTuning;
class UWeatherCarrierComponent;
class UShelterComponent;
class URainCollectorComponent;
class UTimeSubsystem;

UCLASS()
class THEAWAKEN_API UWeatherSubsystem : public UWorldSubsystem{
    GENERATED_BODY()
public:
    static UWeatherSubsystem* get(const UObject* worldContext);
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& world) override;

    // The carrier registers itself in BeginPlay; the OnRep functions of the carrier call the handle functions.
    void registerCarrier(UWeatherCarrierComponent* newCarrier);
    void handleWeatherStateReplicated(const FS_WeatherState& previous);
    void handleWaterBodiesReplicated(const TArray<FS_WaterBodyState>& previous);

    // ---- Commands (host only; a client call does nothing) ----
    void initializeNewWorld();
    FGameplayTag forceWeather(E_WeatherType type, float strength);
    void advanceTo(int64 targetGameTime);
    FS_WeatherSaveRecord getSnapshotForSave() const;
    void restoreFromSnapshot(const FS_WeatherSaveRecord& record);
    void setRandomSeedForTesting(int32 seed);

    // ---- Registration ----
    void registerWaterBody(const FS_WaterBodyRegistration& registration);
    void unregisterWaterBody(const FGuid& bodyId);
    void registerShelterComponent(UShelterComponent* component);
    void unregisterShelterComponent(UShelterComponent* component);
    void registerRainCollector(URainCollectorComponent* component);
    void unregisterRainCollector(URainCollectorComponent* component);
    void registerIndoorZone(UObject* zone);
    void unregisterIndoorZone(UObject* zone);

    // ---- Queries (every machine unless marked host only) ----
    /** True once initializeNewWorld or restoreFromSnapshot has run (same idea as isClockReady in Time). */
    bool isWeatherReady() const{ return isInitialized; }

    UFUNCTION(BlueprintPure, Category = "Weather")
    E_WeatherType getCurrentWeather() const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getRainStrength() const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getSnowStrength() const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getSnowLevel() const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getIceLevel(const FGuid& bodyId) const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getRiverStrength(const FGuid& bodyId) const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    bool isWaterFreezing(const FGuid& bodyId) const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    bool isWaterFrozen(const FGuid& bodyId) const;

    UFUNCTION(BlueprintPure, Category = "Weather")
    float getStrongCurrentThreshold() const;

    E_WeatherSeasonKey getCurrentSeasonKey() const;
    float getColdExposureRate(const FS_ShelterState& shelter) const;
    float getRainHoursOnDay(int64 dayNumber) const;                       // host only
    float getRainHoursInRange(int64 firstDay, int64 lastDay) const;       // host only
    bool isInsideIndoorZone(const FVector& location) const;               // host only
    const UDA_WeatherTuning* getTuning() const;

#if !UE_BUILD_SHIPPING
    // Doc B22 dev commands and the debug view call these (section 9). Non-shipping only.
    bool devForceWeather(E_WeatherType type, float strength);
    void devDump() const;
    void drawDebug() const;
#endif

private:
    template<typename messageType>
    void raise(const FGameplayTag& channel, const messageType& message) const{
        UGameplayMessageSubsystem::Get(this).BroadcastMessage(channel, message);
    }

    // lifecycle and helpers
    void loadData();
    bool isAuthority() const;
    FString roleName() const;
    UTimeSubsystem* getTime() const;
    const FS_WeatherState& readState() const;
    const TArray<FS_WaterBodyState>& readBodies() const;
    const FS_WaterBodyState* findBody(const FGuid& bodyId) const;

    // period timer (Step 10)
    void reschedulePeriodTimer();
    void onPeriodTimer(const FS_TimerHandle& handle, int64 finishGameTime);

    // stepping (Step 11)
    void flushRainFill();
    void pruneRainHistory(int64 currentDay);
    void updateStepTimer();
    void onStepTimer();

    // Time hooks (Step 12)
    void registerTimeListeners();
    void onSeasonChangedMessage(FGameplayTag channel, const FS_TimeSeasonChangedMessage& message);
    void onDayPassedMessage(FGameplayTag channel, const FS_TimeDayPassedMessage& message);
    void onSkipAnnouncedMessage(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message);
    float deriveLevelFromCalendar(float winterDays, float snowyDays, float thawDays) const;
    void resetBodyFromCalendar(FS_WaterBodyState& body) const;
    void rederiveFromCalendar();

    // publishing and messages (Step 13)
    void publishState();
    void raiseWeatherMessages(const FS_WeatherState& previousState, const FS_WeatherState& newState);
    void raiseWaterMessages(const TArray<FS_WaterBodyState>& previousBodies, const TArray<FS_WaterBodyState>& newBodies);

    // shelter (Step 14)
    void updateShelterTimer();
    void onShelterTimer();

    // ---- data ----
    UPROPERTY()
    TObjectPtr<UDA_WeatherTuning> tuning;

    UPROPERTY()
    TObjectPtr<UWeatherCarrierComponent> carrier;

    // Everything that moves with time (Step 11). Host only.
    FWeatherSimulation simulation;

    FS_WeatherState publishedState;
    TArray<FS_WaterBodyState> publishedBodies;
    TSet<FGuid> pendingDeriveIds;
    FS_TimerHandle periodTimerHandle;
    int64 scheduledPeriodEnd = 0;
    bool isInitialized = false;

    // Replicated state that arrived before the carrier registered (an OnRep can run before BeginPlay)
    bool weatherArrivedEarly = false;
    bool bodiesArrivedEarly = false;

    // timers and listeners (host)
    FTimerHandle stepTimerHandle;
    FTimerHandle shelterTimerHandle;
    FGameplayMessageListenerHandle seasonListener;
    FGameplayMessageListenerHandle dayListener;
    FGameplayMessageListenerHandle skipListener;

    TArray<TWeakObjectPtr<UShelterComponent>> shelterComponents;
    TArray<TWeakObjectPtr<URainCollectorComponent>> rainCollectors;
    TArray<TWeakObjectPtr<UObject>> indoorZones;

    FS_WeatherState emptyState;
    TArray<FS_WaterBodyState> emptyBodies;

#if !UE_BUILD_SHIPPING
    FTimerHandle debugTimerHandle;
#endif
};
```

Lifecycle and helpers, in `Private/WeatherFramework/WeatherSubsystem.cpp` (the file exists and is empty). Start the file like this and keep adding to it in the next steps:

```cpp
#include "WeatherFramework/WeatherSubsystem.h"
#include "WeatherFramework/WeatherLog.h"
#include "WeatherFramework/WeatherMathLibrary.h"
#include "WeatherFramework/DA_WeatherTuning.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/RainCollectorComponent.h"
#include "WeatherFramework/02Tags/T_WeatherFramework.h"
#include "WeatherFramework/03Interfaces/BPI_IndoorZone.h"
#include "GameFrameworkClassTable/WeatherCarrierComponent.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

UWeatherSubsystem* UWeatherSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world ? world->GetSubsystem<UWeatherSubsystem>() : nullptr;
}

bool UWeatherSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UWeatherSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UTimeSubsystem>();
    // Seeded here, not in initializeNewWorld: a world loaded from a save never calls it (same reason as Time).
    simulation.random.GenerateNewSeed();
    loadData();
}

void UWeatherSubsystem::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    if(!tuning || !isAuthority()){
        return;
    }
    // No standing timer starts here. The step timer runs only while something moves (Step 11);
    // the shelter timer runs only while a player is registered (Step 14).
    registerTimeListeners();
#if !UE_BUILD_SHIPPING
    // The debug view needs a refresh once a second while it is switched on. Non-shipping only; the body returns at once with the switch off.
    world.GetTimerManager().SetTimer(debugTimerHandle, FTimerDelegate::CreateLambda([this](){
        drawDebug();
    }), 1.0f, true);
#endif
}

void UWeatherSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(stepTimerHandle);
        world->GetTimerManager().ClearTimer(shelterTimerHandle);
#if !UE_BUILD_SHIPPING
        world->GetTimerManager().ClearTimer(debugTimerHandle);
#endif
    }
    seasonListener.Unregister();
    dayListener.Unregister();
    skipListener.Unregister();
    if(UTimeSubsystem* time = getTime()){
        if(periodTimerHandle.id.IsValid()){
            time->cancelTimer(periodTimerHandle);
        }
    }
    Super::Deinitialize();
}

bool UWeatherSubsystem::isAuthority() const{
    const UWorld* world = GetWorld();
    return world && world->GetNetMode() != NM_Client;
}

FString UWeatherSubsystem::roleName() const{
    const UWorld* world = GetWorld();
    if(!world){
        return TEXT("Unknown");
    }
    switch(world->GetNetMode()){
        case NM_Client:
            return TEXT("Client");
        case NM_Standalone:
            return TEXT("Offline");
        default:
            return TEXT("Host");
    }
}

UTimeSubsystem* UWeatherSubsystem::getTime() const{
    return UTimeSubsystem::get(this);
}

void UWeatherSubsystem::registerCarrier(UWeatherCarrierComponent* newCarrier){
    carrier = newCarrier;
    if(!carrier){
        return;
    }
    // Replay what arrived before the carrier was known (an OnRep can run before BeginPlay).
    if(weatherArrivedEarly){
        weatherArrivedEarly = false;
        handleWeatherStateReplicated(FS_WeatherState());
    }
    if(bodiesArrivedEarly){
        bodiesArrivedEarly = false;
        handleWaterBodiesReplicated(TArray<FS_WaterBodyState>());
    }
}

const FS_WeatherState& UWeatherSubsystem::readState() const{
    return carrier ? carrier->weatherState : emptyState;
}

const TArray<FS_WaterBodyState>& UWeatherSubsystem::readBodies() const{
    return carrier ? carrier->waterBodies : emptyBodies;
}

const FS_WaterBodyState* UWeatherSubsystem::findBody(const FGuid& bodyId) const{
    for(const FS_WaterBodyState& body : readBodies()){
        if(body.bodyId == bodyId){
            return &body;
        }
    }
    return nullptr;
}

const UDA_WeatherTuning* UWeatherSubsystem::getTuning() const{
    return tuning;
}

void UWeatherSubsystem::setRandomSeedForTesting(int32 seed){
    simulation.random.Initialize(seed);
}
```

Queries read the **carrier**, so the host and the clients answer from the same published state [W-IG1]:

```cpp
E_WeatherType UWeatherSubsystem::getCurrentWeather() const{
    return readState().type;
}

float UWeatherSubsystem::getRainStrength() const{
    const FS_WeatherState& current = readState();
    return UWeatherMathLibrary::isRainType(current.type) ? current.strength : 0.0f;
}

float UWeatherSubsystem::getSnowStrength() const{
    const FS_WeatherState& current = readState();
    return UWeatherMathLibrary::isSnowType(current.type) ? current.strength : 0.0f;
}

float UWeatherSubsystem::getSnowLevel() const{
    return readState().snowLevel;
}

float UWeatherSubsystem::getIceLevel(const FGuid& bodyId) const{
    const FS_WaterBodyState* body = findBody(bodyId);
    return body ? body->iceLevel : 0.0f;
}

float UWeatherSubsystem::getRiverStrength(const FGuid& bodyId) const{
    const FS_WaterBodyState* body = findBody(bodyId);
    return body ? body->riverStrength : 0.0f;
}

// Season based: all river and lake water is freezing in Winter and the Snowy block (B14 3.7).
bool UWeatherSubsystem::isWaterFreezing(const FGuid& bodyId) const{
    const FS_WaterBodyState* body = findBody(bodyId);
    if(!body || !body->canFreeze){
        return false;
    }
    const E_WeatherSeasonKey key = getCurrentSeasonKey();
    return key == E_WeatherSeasonKey::Winter || key == E_WeatherSeasonKey::Snowy;
}

// Ice-solid is the one test for walking on ice, immersion illness and the Anchor refusal (B14 section 8, Index A106 S3-F16).
bool UWeatherSubsystem::isWaterFrozen(const FGuid& bodyId) const{
    const FS_WaterBodyState* body = findBody(bodyId);
    return body && body->iceSolid;
}

float UWeatherSubsystem::getStrongCurrentThreshold() const{
    return tuning ? tuning->strongCurrentThreshold : 85.0f;
}

E_WeatherSeasonKey UWeatherSubsystem::getCurrentSeasonKey() const{
    const UTimeSubsystem* time = getTime();
    if(!time){
        return E_WeatherSeasonKey::Spring;
    }
    return UWeatherMathLibrary::makeSeasonKey(time->getCurrentSeason(), time->isSnowyBlockActive());
}

float UWeatherSubsystem::getRainHoursOnDay(int64 dayNumber) const{
    const float* hours = simulation.rainHoursByDay.Find(dayNumber);
    return hours ? *hours : 0.0f;
}

float UWeatherSubsystem::getRainHoursInRange(int64 firstDay, int64 lastDay) const{
    float total = 0.0f;
    for(int64 day = firstDay; day <= lastDay; day++){
        total += getRainHoursOnDay(day);
    }
    return total;
}
```

The API differs from B14 section 4 in three small ways, all consequences of W-IG8 to W-IG10: `isWaterFrozen` takes a `bodyId` where B14 says `IsWaterFrozen(Location)`; `getColdExposureRate` takes the player's shelter state where B14 says `GetColdExposureRate(Location)`; and the strong-current threshold is exposed because R07 and B21 need it (W-IG19). The functions are camelCase because Doc02 20.1 governs the code even where older documents print PascalCase.

**Done when:** it compiles. The functions of Steps 10 to 16 do not exist yet, so either add empty stubs for them now or write Steps 10 to 16 before building.

---

### Step 10. Weather periods and the simulation class

**Goal:** choose the current weather from `DT_SeasonWeather` and end it at an absolute game time [SPEC B14 3.7]. A period lasts 3 to 12 in-game hours; the next type is drawn from the season weights. The 30-second blend is **presentation** and belongs to B21 (B.3); Weather switches at once.

Everything that moves with time goes into one plain C++ class, `FWeatherSimulation`. It has no world, no Time subsystem and no carrier [W-IG22]. That keeps the central claim of this framework, "a skip equals the same time passing normally" (W-IG4), testable in Tier 1 without a map (Step 18). The subsystem owns one instance and feeds it the day number and the game time.

`Public/WeatherFramework/WeatherSimulation.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"

class UDA_WeatherTuning;

// One in-game hour in game seconds. GameTime counts game seconds (Doc R12 3.8, Doc02 19.4).
static constexpr int64 gameSecondsPerHour = 3600;

// Plain C++. No world, no Time, no carrier. A sleep skip and the same time passing normally run
// the same code here (W-IG4, W-IG22).
class THEAWAKEN_API FWeatherSimulation{
public:
    // ---- data (host working state) ----
    const UDA_WeatherTuning* tuning = nullptr;
    TMap<E_WeatherSeasonKey, TArray<FS_SeasonWeatherRow>> rowsBySeason;
    FS_WeatherState state;
    TArray<FS_WaterBodyState> bodies;
    TMap<int64, float> rainHoursByDay;
    float pendingFillUnits = 0.0f;
    int64 lastAdvanceGameTime = 0;
    E_WeatherSeasonKey activeSeasonKey = E_WeatherSeasonKey::Spring;
    int64 currentDayNumber = 0;
    bool needsCalendarRederive = false;
    FRandomStream random;

    // ---- commands ----
    void setRows(const TArray<FS_SeasonWeatherRow>& allRows);
    void advanceTo(int64 targetGameTime);
    void startNextPeriod(int64 startGameTime);
    void startForcedPeriod(E_WeatherType type, float strength, int64 startGameTime);

    // ---- queries ----
    bool isTypeAllowed(E_WeatherSeasonKey key, E_WeatherType type) const;
    bool isMoving() const;

private:
    FS_WeatherState makeNextPeriod(int64 startGameTime);
    void integrateSegment(float hours);
};
```

`Private/WeatherFramework/WeatherSimulation.cpp`, first part (the period functions). Step 11 adds `advanceTo`, `integrateSegment` and `isMoving` to the same file.

```cpp
#include "WeatherFramework/WeatherSimulation.h"
#include "WeatherFramework/WeatherLog.h"
#include "WeatherFramework/WeatherMathLibrary.h"
#include "WeatherFramework/DA_WeatherTuning.h"

void FWeatherSimulation::setRows(const TArray<FS_SeasonWeatherRow>& allRows){
    rowsBySeason.Empty();
    for(const FS_SeasonWeatherRow& row : allRows){
        if(row.weight > 0.0f){
            rowsBySeason.FindOrAdd(row.seasonKey).Add(row);
        }
    }
}

// A type is allowed in a season when the table has a row for it with weight above 0 (B14 3.7: a running
// period ends at a season or Snowy change only if its type is not allowed in the new one, Index A106 S3-F14).
bool FWeatherSimulation::isTypeAllowed(E_WeatherSeasonKey key, E_WeatherType type) const{
    const TArray<FS_SeasonWeatherRow>* rows = rowsBySeason.Find(key);
    if(rows == nullptr){
        return false;
    }
    for(const FS_SeasonWeatherRow& row : *rows){
        if(row.weatherType == type){
            return true;
        }
    }
    return false;
}

FS_WeatherState FWeatherSimulation::makeNextPeriod(int64 startGameTime){
    FS_WeatherState next = state;
    FS_SeasonWeatherRow chosen;
    const TArray<FS_SeasonWeatherRow>* rows = rowsBySeason.Find(activeSeasonKey);
    if(rows != nullptr){
        const FS_SeasonWeatherRow* picked = UWeatherMathLibrary::pickWeightedRow(*rows, random.FRand());
        if(picked != nullptr){
            chosen = *picked;
        }
    }else{
        UE_LOG(LogAwakenWeather, Error, TEXT("No weather rows for season key %d, using Clear"), static_cast<int32>(activeSeasonKey));
    }

    next.type = chosen.weatherType;
    next.strength = random.FRandRange(chosen.strengthMin, FMath::Max(chosen.strengthMin, chosen.strengthMax));

    const float minHours = (chosen.durationMinHours > 0.0f) ? chosen.durationMinHours : tuning->defaultPeriodMinHours;
    const float maxHours = (chosen.durationMaxHours > 0.0f) ? chosen.durationMaxHours : tuning->defaultPeriodMaxHours;
    const float hours = random.FRandRange(minHours, FMath::Max(minHours, maxHours));
    next.periodEndGameTime = startGameTime + static_cast<int64>(hours * static_cast<float>(gameSecondsPerHour));
    next.periodIndex = state.periodIndex + 1;
    return next;
}

void FWeatherSimulation::startNextPeriod(int64 startGameTime){
    state = makeNextPeriod(startGameTime);
}

void FWeatherSimulation::startForcedPeriod(E_WeatherType type, float strength, int64 startGameTime){
    state.type = type;
    state.strength = strength;
    const float hours = random.FRandRange(tuning->defaultPeriodMinHours, FMath::Max(tuning->defaultPeriodMinHours, tuning->defaultPeriodMaxHours));
    state.periodEndGameTime = startGameTime + static_cast<int64>(hours * static_cast<float>(gameSecondsPerHour));
    state.periodIndex++;
}
```

The subsystem loads its data once, the way `UTimeSubsystem` loads `DA_TimeSettings_Default`: the tuning asset comes from the Asset Manager, and the season table is a soft pointer inside it (Step 6). The rows go to the simulation:

```cpp
void UWeatherSubsystem::loadData(){
    const FPrimaryAssetId assetId(FPrimaryAssetType("WeatherTuning"), FName("DA_WeatherTuning_Default"));
    tuning = Cast<UDA_WeatherTuning>(UAssetManager::Get().GetPrimaryAssetPath(assetId).TryLoad());
    simulation.tuning = tuning;
    if(!tuning){
        UE_LOG(LogAwakenWeather, Error, TEXT("[%s] DA_WeatherTuning_Default is missing. Weather cannot run."), *roleName());
        return;
    }
    const UDataTable* table = tuning->seasonWeatherTable.LoadSynchronous();
    if(!table){
        UE_LOG(LogAwakenWeather, Error, TEXT("[%s] DA_WeatherTuning_Default has no season table. Weather cannot run."), *roleName());
        return;
    }
    TArray<FS_SeasonWeatherRow> allRows;
    table->ForeachRow<FS_SeasonWeatherRow>(TEXT("UWeatherSubsystem::loadData"), [&allRows](const FName& rowName, const FS_SeasonWeatherRow& row){
        allRows.Add(row);
    });
    simulation.setRows(allRows);
}
```

The end of the period is a long timer, so it uses the Time scheduler with an absolute finish time (Doc02 19.4) [W-IG3]. The callback checks that its finish time still matches; a stale callback is ignored.

```cpp
void UWeatherSubsystem::reschedulePeriodTimer(){
    UTimeSubsystem* time = getTime();
    if(!time){
        return;
    }
    if(periodTimerHandle.id.IsValid()){
        time->cancelTimer(periodTimerHandle);
    }
    scheduledPeriodEnd = simulation.state.periodEndGameTime;
    periodTimerHandle = time->scheduleAt(simulation.state.periodEndGameTime, FD_TimeDue::CreateUObject(this, &UWeatherSubsystem::onPeriodTimer));
}

void UWeatherSubsystem::onPeriodTimer(const FS_TimerHandle& handle, int64 finishGameTime){
    if(finishGameTime != simulation.state.periodEndGameTime){
        return;
    }
    advanceTo(finishGameTime);
    flushRainFill();
    publishState();
}
```

Your scheduler (`UTimeSubsystem::scheduleAt`, `cancelTimer`, `FD_TimeDue`) collects every due timer and removes it **before** it calls any callback (`fireTimers` in `TimeSubsystemScheduler.cpp`). So cancelling or scheduling from inside a callback is safe. A timer that was already collected still fires once even if it was cancelled, which is exactly the case the finish-time check above catches. Timers live on the host only and are not saved; restore schedules the period timer again.

**Done when:** the project compiles with the simulation class in place.

---

### Step 11. Moving the world: `advanceTo`

**Goal:** the one function that moves river, ice, snow, rain hours and periods [W-IG4]. Everything calls it. A sleep skip, a season change and a normal step are the same code with different end times, so they cannot disagree.

Add to `WeatherSimulation.cpp`:

```cpp
static constexpr int64 rederiveSpanSeconds = 24 * gameSecondsPerHour;
static constexpr int32 maxSegmentsPerAdvance = 256;

void FWeatherSimulation::advanceTo(int64 targetGameTime){
    if(tuning == nullptr || targetGameTime <= lastAdvanceGameTime){
        return;
    }
    if(targetGameTime - lastAdvanceGameTime > rederiveSpanSeconds){
        // Only a dev time command can jump this far. Re-derive after the rollover. [W-IG16]
        lastAdvanceGameTime = targetGameTime;
        needsCalendarRederive = true;
        return;
    }

    int64 cursor = lastAdvanceGameTime;
    int32 segments = 0;
    while(cursor < targetGameTime && segments < maxSegmentsPerAdvance){
        segments++;
        if(state.periodEndGameTime <= cursor){
            startNextPeriod(cursor);
            continue;
        }
        const int64 segmentEnd = FMath::Min(targetGameTime, state.periodEndGameTime);
        integrateSegment(static_cast<float>(segmentEnd - cursor) / static_cast<float>(gameSecondsPerHour));
        cursor = segmentEnd;
        if(cursor >= state.periodEndGameTime){
            startNextPeriod(cursor);
        }
    }
    lastAdvanceGameTime = targetGameTime;
}
```

`integrateSegment` applies one stretch of time at constant weather. This is where river, ice, snow, rain hours and rain fill are all computed [SPEC B14 3.3, 3.7; W-IG13, W-IG14]:

```cpp
void FWeatherSimulation::integrateSegment(float hours){
    if(UWeatherMathLibrary::isRainType(state.type)){
        rainHoursByDay.FindOrAdd(currentDayNumber) += hours;
        pendingFillUnits += tuning->rainFillUnitsPerHourAtFull * (state.strength / 100.0f) * hours;
    }

    const float riverTarget = UWeatherMathLibrary::getRiverTarget(state.type, state.strength, *tuning);
    for(FS_WaterBodyState& body : bodies){
        if(body.hasCurrent){
            body.riverStrength = UWeatherMathLibrary::stepRiverStrength(body.riverStrength, riverTarget, hours, *tuning);
        }
        if(body.canFreeze){
            body.iceLevel = UWeatherMathLibrary::stepIceLevel(body.iceLevel, activeSeasonKey, hours, *tuning);
            body.iceSolid = UWeatherMathLibrary::updateIceSolid(body.iceSolid, body.iceLevel, *tuning);
        }
    }

    state.snowLevel = UWeatherMathLibrary::stepSnowLevel(state.snowLevel, state.type, state.strength, activeSeasonKey, hours, *tuning);
}
```

`isMoving` says whether any value is still on its way somewhere. The subsystem runs its step timer only while this is true (Doc02 5: "timers run only while something is active") [W-IG3]. When nothing moves, nothing needs stepping: the period timer wakes Weather at the next change, and `advanceTo` catches up over the quiet time exactly.

```cpp
bool FWeatherSimulation::isMoving() const{
    if(tuning == nullptr){
        return false;
    }
    // Rain fills containers and counts rain hours; snow builds the level.
    if(UWeatherMathLibrary::isRainType(state.type) || UWeatherMathLibrary::isSnowType(state.type)){
        return true;
    }
    const bool isFreezingSeason = activeSeasonKey == E_WeatherSeasonKey::Winter || activeSeasonKey == E_WeatherSeasonKey::Snowy;
    if(!isFreezingSeason && state.snowLevel > 0.0f && tuning->snowMeltPerHour > 0.0f){
        return true;
    }
    for(const FS_WaterBodyState& body : bodies){
        // With no rain the river target is the normal level.
        if(body.hasCurrent && !FMath::IsNearlyEqual(body.riverStrength, tuning->riverNormalLevel)){
            return true;
        }
        if(body.canFreeze && !FMath::IsNearlyEqual(body.iceLevel, isFreezingSeason ? 1.0f : 0.0f)){
            return true;
        }
    }
    return false;
}
```

The subsystem wraps the simulation. It hands over the day number, reschedules the period timer when the end moved, and keeps the step timer in line with `isMoving`:

```cpp
void UWeatherSubsystem::advanceTo(int64 targetGameTime){
    const UTimeSubsystem* time = getTime();
    if(!isAuthority() || !isInitialized || tuning == nullptr || time == nullptr){
        return;
    }
    simulation.currentDayNumber = time->getDaysPassed();
    simulation.advanceTo(targetGameTime);
    if(simulation.state.periodEndGameTime != scheduledPeriodEnd){
        reschedulePeriodTimer();
    }
}
```

Rain fill is handed to the collectors **after** `advanceTo`, in one flush, so a sleep skip credits all the skipped rain once [SPEC B14 3.3]:

```cpp
void UWeatherSubsystem::flushRainFill(){
    if(simulation.pendingFillUnits <= 0.0f){
        return;
    }
    const float units = simulation.pendingFillUnits;
    simulation.pendingFillUnits = 0.0f;
    for(int32 index = rainCollectors.Num() - 1; index >= 0; index--){
        URainCollectorComponent* collector = rainCollectors[index].Get();
        if(collector == nullptr){
            rainCollectors.RemoveAtSwap(index);
            continue;
        }
        collector->collect(units);
    }
}

void UWeatherSubsystem::pruneRainHistory(int64 currentDay){
    if(tuning == nullptr){
        return;
    }
    const int64 oldestKept = currentDay - tuning->rainHistoryDays;
    for(auto iterator = simulation.rainHoursByDay.CreateIterator(); iterator; ++iterator){
        if(iterator.Key() < oldestKept){
            iterator.RemoveCurrent();
        }
    }
}

void UWeatherSubsystem::updateStepTimer(){
    UWorld* world = GetWorld();
    if(world == nullptr || tuning == nullptr || !isAuthority()){
        return;
    }
    FTimerManager& timers = world->GetTimerManager();
    const bool isMovingNow = isInitialized && simulation.isMoving();
    const bool isTimerActive = timers.IsTimerActive(stepTimerHandle);
    if(isMovingNow && !isTimerActive){
        timers.SetTimer(stepTimerHandle, this, &UWeatherSubsystem::onStepTimer, tuning->weatherStepSeconds, true);
        UE_LOG(LogAwakenWeather, Verbose, TEXT("[%s] Step timer started"), *roleName());
    }else if(!isMovingNow && isTimerActive){
        timers.ClearTimer(stepTimerHandle);
        UE_LOG(LogAwakenWeather, Verbose, TEXT("[%s] Step timer stopped, nothing moves"), *roleName());
    }
}

void UWeatherSubsystem::onStepTimer(){
    const UTimeSubsystem* time = getTime();
    if(time == nullptr || !isInitialized){
        return;
    }
    advanceTo(time->getGameTime());
    flushRainFill();
    publishState();
}
```

`publishState` (Step 13) calls `updateStepTimer` at its end, and every change goes through `publishState`, so the timer starts when a period of rain or snow begins, when a season change makes ice start moving, or when a body registers, and stops after the last value settles. The step timer runs on real time and pauses with the game, as the clock does (R12 IG15); `advanceTo` works on game time differences, so there is no drift.

**Done when:** it compiles. Rain hours and fill units are credited by game time, not by frame.

---

### Step 12. Time hooks, new world, dev force

**Goal:** connect to Time. Weather listens to three Time messages on the host, and answers the new-world call from Doc B06.

#### 12.1 The three listeners

These are the names in your `S_TimeFramework.h` and `T_TimeFramework.h`: `FS_TimeSeasonChangedMessage` (`newSeason`, `snowyBlockActive`), `FS_TimeDayPassedMessage` (`newDayCount`, an `int64`), `FS_TimeSkipAnnouncedMessage` (`fromGameTime`, `toGameTime`), and the tags `T_Time_SeasonChanged`, `T_Time_DayPassed`, `T_Time_SkipAnnounced`. Time raises them from `handleCalendarReplicated` and `executeSkip`, on the host and on every client.

```cpp
void UWeatherSubsystem::registerTimeListeners(){
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    seasonListener = messages.RegisterListener(T_Time_SeasonChanged.GetTag(), this, &UWeatherSubsystem::onSeasonChangedMessage);
    dayListener = messages.RegisterListener(T_Time_DayPassed.GetTag(), this, &UWeatherSubsystem::onDayPassedMessage);
    skipListener = messages.RegisterListener(T_Time_SkipAnnounced.GetTag(), this, &UWeatherSubsystem::onSkipAnnouncedMessage);
}
```

Season change. The order matters: catch up first with the **old** season key, then switch the key, then end the running period only if its type is not allowed in the new season or block [SPEC B14 3.7, R12 3.6 step 5].

```cpp
void UWeatherSubsystem::onSeasonChangedMessage(FGameplayTag channel, const FS_TimeSeasonChangedMessage& message){
    UTimeSubsystem* time = getTime();
    if(!isAuthority() || !isInitialized || time == nullptr){
        return;
    }
    const int64 now = time->getGameTime();
    advanceTo(now);
    flushRainFill();

    simulation.activeSeasonKey = UWeatherMathLibrary::makeSeasonKey(message.newSeason, message.snowyBlockActive);
    if(simulation.needsCalendarRederive){
        rederiveFromCalendar();
    }
    const bool endsRunningPeriod = !simulation.isTypeAllowed(simulation.activeSeasonKey, simulation.state.type);
    if(endsRunningPeriod){
        simulation.startNextPeriod(now);
        reschedulePeriodTimer();
    }
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Season key now %d, running period %s"), *roleName(), static_cast<int32>(simulation.activeSeasonKey), endsRunningPeriod ? TEXT("ended, next drawn") : TEXT("continues"));
    publishState();
}

void UWeatherSubsystem::onDayPassedMessage(FGameplayTag channel, const FS_TimeDayPassedMessage& message){
    if(!isAuthority() || !isInitialized){
        return;
    }
    if(simulation.needsCalendarRederive){
        rederiveFromCalendar();
        publishState();
    }
    simulation.rainHoursByDay.FindOrAdd(message.newDayCount);
    pruneRainHistory(message.newDayCount);
}
```

Sleep skip. Time announces the span before the clock jumps (R12 3.6 steps 2 and 3). The whole span lies inside one season, because the only rollover is at its end point. Weather catches up once, on the host, in order, so every machine ends with the same state [SPEC B14 3.3]:

```cpp
void UWeatherSubsystem::onSkipAnnouncedMessage(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message){
    if(!isAuthority() || !isInitialized){
        return;
    }
    const int32 periodsBefore = simulation.state.periodIndex;
    advanceTo(message.toGameTime);
    flushRainFill();
    publishState();
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Skip to game time %lld: %d new weather periods"), *roleName(), message.toGameTime, simulation.state.periodIndex - periodsBefore);
}
```

A due period end at or before the skip target counts as due and finishes inside the skip (R12 3.6, S3-F25). `advanceTo` does exactly that, and the scheduler's later callback for the old finish time is ignored by the stale check in Step 10.

#### 12.2 New world and re-derivation

At world creation the weather is clear, rivers are at the normal level, and ice and snow come from the position in the season [SPEC B14 3.7, R12 3.3a, Index A106 S3-F15]. Doc B06 calls this once, after Time's own new-world call and before the first player spawns (R12-IG14).

```cpp
float UWeatherSubsystem::deriveLevelFromCalendar(float winterDays, float snowyDays, float thawDays) const{
    const UTimeSubsystem* time = getTime();
    if(time == nullptr){
        return 0.0f;
    }
    return UWeatherMathLibrary::deriveCalendarLevel(simulation.activeSeasonKey, time->getDayInSeason(), time->getSnowyBlockStartDay(), time->getSnowyBlockLengthDays(), winterDays, snowyDays, thawDays);
}

void UWeatherSubsystem::resetBodyFromCalendar(FS_WaterBodyState& body) const{
    body.riverStrength = tuning->riverNormalLevel;
    if(body.canFreeze){
        // Same day counts as the ice times (3, 1 and 2 days), so creation and running agree. [W-IG15]
        body.iceLevel = deriveLevelFromCalendar(tuning->iceHoursToFreezeWinter / 24.0f, tuning->iceHoursToFreezeSnowy / 24.0f, tuning->iceHoursToThaw / 24.0f);
    }else{
        body.iceLevel = 0.0f;
    }
    body.iceSolid = body.iceLevel >= 1.0f;
}

// The season key is refreshed from Time first. If Time.DayPassed reaches Weather before Time.SeasonChanged,
// the key would otherwise still be the old one while the flag is already cleared.
void UWeatherSubsystem::rederiveFromCalendar(){
    simulation.activeSeasonKey = getCurrentSeasonKey();
    for(FS_WaterBodyState& body : simulation.bodies){
        resetBodyFromCalendar(body);
    }
    simulation.state.snowLevel = deriveLevelFromCalendar(tuning->iceHoursToFreezeWinter / 24.0f, tuning->iceHoursToFreezeSnowy / 24.0f, tuning->iceHoursToThaw / 24.0f);
    simulation.needsCalendarRederive = false;
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] State re-derived from the calendar after a long time jump"), *roleName());
}

void UWeatherSubsystem::initializeNewWorld(){
    UTimeSubsystem* time = getTime();
    if(!isAuthority() || tuning == nullptr || time == nullptr){
        return;
    }
    if(!time->isClockReady()){
        UE_LOG(LogAwakenWeather, Warning, TEXT("[%s] initializeNewWorld called before Time is ready. Call Time's initializeNewWorld first (Doc B06)."), *roleName());
        return;
    }
    const int64 now = time->getGameTime();
    simulation.activeSeasonKey = getCurrentSeasonKey();

    FS_WeatherState fresh;
    fresh.type = E_WeatherType::Clear;
    fresh.strength = 0.0f;
    const float hours = simulation.random.FRandRange(tuning->defaultPeriodMinHours, FMath::Max(tuning->defaultPeriodMinHours, tuning->defaultPeriodMaxHours));
    fresh.periodEndGameTime = now + static_cast<int64>(hours * static_cast<float>(gameSecondsPerHour));
    // Always above the published value, so clients raise Weather.Changed even if the old value was 1. [W-IG5]
    fresh.periodIndex = publishedState.periodIndex + 1;
    simulation.state = fresh;

    for(FS_WaterBodyState& body : simulation.bodies){
        resetBodyFromCalendar(body);
    }
    pendingDeriveIds.Reset();
    simulation.state.snowLevel = deriveLevelFromCalendar(tuning->iceHoursToFreezeWinter / 24.0f, tuning->iceHoursToFreezeSnowy / 24.0f, tuning->iceHoursToThaw / 24.0f);

    simulation.rainHoursByDay.Reset();
    simulation.pendingFillUnits = 0.0f;
    simulation.lastAdvanceGameTime = now;
    simulation.needsCalendarRederive = false;
    isInitialized = true;

    reschedulePeriodTimer();
    publishState();
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] New world: Clear, snow level %.2f, period ends at game time %lld"), *roleName(), simulation.state.snowLevel, simulation.state.periodEndGameTime);
}
```

`getSnowyBlockStartDay()` and `getSnowyBlockLengthDays()` do not exist in your `UTimeSubsystem` yet: `snowyDraw` is private and has no accessor. Add these two lines to `TimeSubsystem.h`, in the `public:` part next to `isClockReady()` (a two-line change to the Time framework; nothing else in Time changes):

```cpp
    /** Host only: the Snowy draw exists on the host only (R12 3.5). Weather reads them at world creation (B14 3.7). 0 when no draw is valid. */
    int32 getSnowyBlockStartDay() const{ return snowyDraw.isValid ? snowyDraw.startDay : 0; }
    int32 getSnowyBlockLengthDays() const{ return snowyDraw.isValid ? snowyDraw.lengthDays : 0; }
```

They are only called on the host, inside `initializeNewWorld` and `rederiveFromCalendar`.

#### 12.3 Water body registration

Bodies load while the world loads, usually **before** Time and Weather have been restored. A record made then must not be derived yet. It is queued and derived by whichever comes first, a new world or a restore [W-IG8]. A body with no valid id is refused: Doc02 19.3 treats an empty id as a build failure, so this is a bug in the placed actor.

```cpp
void UWeatherSubsystem::registerWaterBody(const FS_WaterBodyRegistration& registration){
    if(!isAuthority() || tuning == nullptr){
        return;
    }
    if(!registration.bodyId.IsValid()){
        UE_LOG(LogAwakenWeather, Error, TEXT("[%s] A water body tried to register with an invalid id and was refused (Doc02 19.3)"), *roleName());
        return;
    }
    FS_WaterBodyState* existing = simulation.bodies.FindByPredicate([&registration](const FS_WaterBodyState& body){
        return body.bodyId == registration.bodyId;
    });
    if(existing != nullptr){
        existing->hasCurrent = registration.hasCurrent;
        existing->canFreeze = registration.canFreeze;
        if(!existing->canFreeze){
            existing->iceLevel = 0.0f;
            existing->iceSolid = false;
        }
    }else{
        FS_WaterBodyState created;
        created.bodyId = registration.bodyId;
        created.hasCurrent = registration.hasCurrent;
        created.canFreeze = registration.canFreeze;
        created.riverStrength = tuning->riverNormalLevel;
        if(isInitialized){
            resetBodyFromCalendar(created);
        }else{
            pendingDeriveIds.Add(registration.bodyId);
        }
        simulation.bodies.Add(created);
    }
    if(isInitialized){
        publishState();
    }
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Water body %s registered (current %d, can freeze %d)"), *roleName(), *registration.bodyId.ToString(), registration.hasCurrent, registration.canFreeze);
}

void UWeatherSubsystem::unregisterWaterBody(const FGuid& bodyId){
    // The record stays: state is data, the actor is only the loaded view (Doc02 18.1).
    UE_LOG(LogAwakenWeather, Verbose, TEXT("[%s] Water body %s unloaded"), *roleName(), *bodyId.ToString());
}
```

#### 12.4 The dev command

The console commands of section 9.1 call `devForceWeather`, which calls this function on the host. The "without blend" option of `Awaken.Weather.Set` is B21's snap (call its snap function after this), not a Weather feature [W-IG20].

```cpp
FGameplayTag UWeatherSubsystem::forceWeather(E_WeatherType type, float strength){
    UTimeSubsystem* time = getTime();
    if(!isAuthority()){
        return T_Weather_FailReason_NotAuthority.GetTag();
    }
    if(!isInitialized || tuning == nullptr || time == nullptr){
        return T_Weather_FailReason_NotReady.GetTag();
    }
    if(strength < 0.0f || strength > 100.0f){
        return T_Weather_FailReason_InvalidArgument.GetTag();
    }
    const int64 now = time->getGameTime();
    advanceTo(now);
    flushRainFill();

    simulation.startForcedPeriod(type, strength, now);
    reschedulePeriodTimer();
    publishState();
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Forced weather %d at strength %.1f"), *roleName(), static_cast<int32>(type), strength);
    return FGameplayTag();
}
```

An empty tag means success (Doc02 6, R12-IG6 pattern).

**Done when:** it compiles. In a test map with Time running, `forceWeather(Rain, 80)` on the host makes `getRainStrength()` return 80 on the next `publishState`.

---

### Step 13. Publishing the state and raising the local messages

**Goal:** the host writes the carrier; every machine then raises the same local messages from the carrier's state [Doc02 19.2, W-IG17]. The host gets no OnRep for its own change, so `publishState` calls the same two functions the clients run from OnRep [R12 7].

```cpp
void UWeatherSubsystem::publishState(){
    if(!isAuthority() || !carrier){
        return;
    }
    const FS_WeatherState previousState = publishedState;
    const TArray<FS_WaterBodyState> previousBodies = publishedBodies;
    publishedState = simulation.state;
    publishedBodies = simulation.bodies;

    if(!(carrier->weatherState == simulation.state)){
        carrier->weatherState = simulation.state;
    }
    if(!(carrier->waterBodies == simulation.bodies)){
        carrier->waterBodies = simulation.bodies;
    }
    carrier->GetOwner()->ForceNetUpdate();

    // OnRep does not run on the host, so the host calls the same handlers the clients run (R12 7).
    raiseWeatherMessages(previousState, simulation.state);
    raiseWaterMessages(previousBodies, simulation.bodies);
    updateStepTimer();
}

void UWeatherSubsystem::handleWeatherStateReplicated(const FS_WeatherState& previous){
    if(!carrier){
        weatherArrivedEarly = true;   // an OnRep ran before BeginPlay; registerCarrier replays it
        return;
    }
    raiseWeatherMessages(previous, carrier->weatherState);
}

void UWeatherSubsystem::handleWaterBodiesReplicated(const TArray<FS_WaterBodyState>& previous){
    if(!carrier){
        bodiesArrivedEarly = true;
        return;
    }
    raiseWaterMessages(previous, carrier->waterBodies);
}

void UWeatherSubsystem::raiseWeatherMessages(const FS_WeatherState& previousState, const FS_WeatherState& newState){
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);

    // A new period, including a new period of the same type and the first state a late joiner receives.
    if(newState.periodIndex != previousState.periodIndex){
        FS_WeatherChangedMessage payload;
        payload.oldType = previousState.type;
        payload.newType = newState.type;
        messages.BroadcastMessage(T_Weather_Changed.GetTag(), payload);
        UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Weather period %d: type %d to %d, strength %.0f, ends at game time %lld"), *roleName(), newState.periodIndex, static_cast<int32>(previousState.type), static_cast<int32>(newState.type), newState.strength, newState.periodEndGameTime);
    }

    // Coarse buckets, not every small change (Doc02 5).
    const int32 bucketCount = (tuning != nullptr) ? FMath::Max(1, tuning->snowBucketCount) : 10;
    const int32 oldBucket = FMath::Min(bucketCount, FMath::FloorToInt(previousState.snowLevel * static_cast<float>(bucketCount)));
    const int32 newBucket = FMath::Min(bucketCount, FMath::FloorToInt(newState.snowLevel * static_cast<float>(bucketCount)));
    if(oldBucket != newBucket){
        FS_WeatherSnowMessage payload;
        payload.snowLevel = newState.snowLevel;
        payload.bucket = newBucket;
        messages.BroadcastMessage(T_Weather_SnowLevelChanged.GetTag(), payload);
        UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Snow level crossed to bucket %d (level %.2f)"), *roleName(), newBucket, newState.snowLevel);
    }
}

void UWeatherSubsystem::raiseWaterMessages(const TArray<FS_WaterBodyState>& previousBodies, const TArray<FS_WaterBodyState>& newBodies){
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    for(const FS_WaterBodyState& body : newBodies){
        const FS_WaterBodyState* before = previousBodies.FindByPredicate([&body](const FS_WaterBodyState& candidate){
            return candidate.bodyId == body.bodyId;
        });
        // A body that was not in the earlier snapshot is initial state, not a change (late joiner).
        if(before == nullptr || before->iceSolid == body.iceSolid){
            continue;
        }
        FS_WeatherWaterMessage payload;
        payload.bodyId = body.bodyId;
        messages.BroadcastMessage(body.iceSolid ? T_Weather_WaterFroze.GetTag() : T_Weather_WaterThawed.GetTag(), payload);
        UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Water body %s %s (ice level %.2f)"), *roleName(), *body.bodyId.ToString(), body.iceSolid ? TEXT("froze") : TEXT("thawed"), body.iceLevel);
    }
}
```

Now that the subsystem exists, finish the carrier. In `Private/GameFrameworkClassTable/WeatherCarrierComponent.cpp` add `#include "WeatherFramework/WeatherSubsystem.h"` and replace the five stub bodies of Step 8:

```cpp
void UWeatherCarrierComponent::BeginPlay(){
    Super::BeginPlay();
    if(UWeatherSubsystem* subsystem = UWeatherSubsystem::get(this)){
        subsystem->registerCarrier(this);
    }
}

void UWeatherCarrierComponent::EndPlay(const EEndPlayReason::Type reason){
    if(UWeatherSubsystem* subsystem = UWeatherSubsystem::get(this)){
        subsystem->registerCarrier(nullptr);
    }
    Super::EndPlay(reason);
}

void UWeatherCarrierComponent::OnRep_weatherState(const FS_WeatherState& previous){
    if(UWeatherSubsystem* subsystem = UWeatherSubsystem::get(this)){
        subsystem->handleWeatherStateReplicated(previous);
    }
}

void UWeatherCarrierComponent::OnRep_waterBodies(const TArray<FS_WaterBodyState>& previous){
    if(UWeatherSubsystem* subsystem = UWeatherSubsystem::get(this)){
        subsystem->handleWaterBodiesReplicated(previous);
    }
}
```

Notes for the listeners (they are other frameworks' work, Step 19):

- The first `Weather.Changed` after a machine starts, loads a save or joins is the **initial sync**. B21 should snap to it rather than blend (B21 8: "after a load the environment snaps"). The payload carries no flag, as B14 section 4 lists only old and new type; B21 can treat the first message after its own `BeginPlay` as the snap. PROPOSED (B21 review, NOT DONE, B21 and B06 are not built): B21 snaps on the local message `GameFlow.WorldRestored`, which the host raises from inside `onWorldRestoreFinished`, after Weather and Time are restored. The first `Weather.Changed` stays as the fallback. Weather raises no `Weather.WaterFroze` or `WaterThawed` for the first state a body is seen in (a load or a join), so `AWaterBody` reads `isWaterFrozen(bodyId)` itself on that signal.
- Only the host raises `Weather.RainFilledContainer` (Step 15).

**Done when:** a listen-server test with one client shows `Weather.Changed` raised once on each machine after `forceWeather`, and once on a client that joins afterwards.

---

### Step 14. Shelter and cold exposure

**Goal:** the shelter value of each player and the cold-exposure rate [SPEC B14 3.5, 3.7; W-IG10, W-IG11].

#### 14.1 The shelter component

Roof test: "a few upward traces within about 10 m"; indoors: "eight sideways traces, six or more hit walls"; "caves and dungeons count as indoors because each is a flagged sublevel"; "a lit fire nearby lowers cold further"; checked about once per second [SPEC B14 3.7]. The server computes it for every player; offline, the local machine does.

`Public/WeatherFramework/ShelterComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "ShelterComponent.generated.h"

class UDA_WeatherTuning;

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UShelterComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UShelterComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const override;

    // Query. Valid on the host for every player and on the owning client for its own player.
    const FS_ShelterState& getShelterState() const;

    // Command, host only. Called by the weather subsystem about once per second.
    void evaluate();

    // Query. The share of upward traces blocked above a point. Shared with the rain collector.
    static float getRoofFraction(const UWorld* world, const FVector& location, const UDA_WeatherTuning& tuning, const AActor* ignoredActor);

private:
    bool isNearWarmth(const FVector& location, const UDA_WeatherTuning& tuning) const;

    // COND_OwnerOnly: a player's shelter is nobody else's business (Doc02 8).
    UPROPERTY(Replicated)
    FS_ShelterState shelterState;
};
```

`Private/WeatherFramework/ShelterComponent.cpp`

```cpp
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "WeatherFramework/DA_WeatherTuning.h"
#include "WeatherFramework/03Interfaces/BPI_WarmthSource.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"

UShelterComponent::UShelterComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UShelterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const{
    Super::GetLifetimeReplicatedProps(lifetimeProps);
    DOREPLIFETIME_CONDITION(UShelterComponent, shelterState, COND_OwnerOnly);
}

void UShelterComponent::BeginPlay(){
    Super::BeginPlay();
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if(subsystem != nullptr && GetOwner()->HasAuthority()){
        subsystem->registerShelterComponent(this);
    }
}

void UShelterComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if(subsystem != nullptr){
        subsystem->unregisterShelterComponent(this);
    }
    Super::EndPlay(endPlayReason);
}

const FS_ShelterState& UShelterComponent::getShelterState() const{
    return shelterState;
}

float UShelterComponent::getRoofFraction(const UWorld* world, const FVector& location, const UDA_WeatherTuning& tuning, const AActor* ignoredActor){
    if(world == nullptr || tuning.shelterUpTraceCount <= 0){
        return 0.0f;
    }
    FCollisionQueryParams params(SCENE_QUERY_STAT(WeatherRoofTrace), false, ignoredActor);
    int32 blocked = 0;
    for(int32 index = 0; index < tuning.shelterUpTraceCount; index++){
        FVector offset = FVector::ZeroVector;
        if(index > 0 && tuning.shelterUpTraceCount > 1){
            const float angle = (2.0f * PI * static_cast<float>(index - 1)) / static_cast<float>(tuning.shelterUpTraceCount - 1);
            offset = FVector(FMath::Cos(angle), FMath::Sin(angle), 0.0f) * tuning.shelterUpTraceSpread;
        }
        const FVector start = location + offset;
        const FVector end = start + FVector::UpVector * tuning.shelterUpTraceDistance;
        if(world->LineTraceTestByChannel(start, end, tuning.shelterTraceChannel, params)){
            blocked++;
        }
    }
    return static_cast<float>(blocked) / static_cast<float>(tuning.shelterUpTraceCount);
}

void UShelterComponent::evaluate(){
    AActor* owner = GetOwner();
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    const UDA_WeatherTuning* tuning = (subsystem != nullptr) ? subsystem->getTuning() : nullptr;
    if(owner == nullptr || tuning == nullptr){
        return;
    }
    const FVector location = owner->GetActorLocation();

    FS_ShelterState result;
    result.shelterValue = getRoofFraction(GetWorld(), location, *tuning, owner);

    int32 wallHits = 0;
    FCollisionQueryParams params(SCENE_QUERY_STAT(WeatherWallTrace), false, owner);
    for(int32 index = 0; index < tuning->shelterSideTraceCount; index++){
        const float angle = (2.0f * PI * static_cast<float>(index)) / static_cast<float>(tuning->shelterSideTraceCount);
        const FVector direction(FMath::Cos(angle), FMath::Sin(angle), 0.0f);
        const FVector end = location + direction * tuning->shelterSideTraceDistance;
        if(GetWorld()->LineTraceTestByChannel(location, end, tuning->shelterTraceChannel, params)){
            wallHits++;
        }
    }
    result.isIndoors = wallHits >= tuning->indoorsWallHitCount || subsystem->isInsideIndoorZone(location);
    result.nearFire = isNearWarmth(location, *tuning);

    if(!(shelterState == result)){
        shelterState = result;
    }
}

// Optional (Step 19, B01): a lit fire piece implements IBPI_WarmthSource. With fireSearchRadius at 0 this returns false.
bool UShelterComponent::isNearWarmth(const FVector& location, const UDA_WeatherTuning& tuning) const{
    if(tuning.fireSearchRadius <= 0.0f){
        return false;
    }
    TArray<FOverlapResult> overlaps;
    FCollisionObjectQueryParams objectParams;
    objectParams.AddObjectTypesToQuery(ECC_WorldStatic);
    objectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams params(SCENE_QUERY_STAT(WeatherWarmthOverlap), false, GetOwner());
    GetWorld()->OverlapMultiByObjectType(overlaps, location, FQuat::Identity, objectParams, FCollisionShape::MakeSphere(tuning.fireSearchRadius), params);
    for(const FOverlapResult& overlap : overlaps){
        AActor* actor = overlap.GetActor();
        if(actor == nullptr || !actor->Implements<UBPI_WarmthSource>()){
            continue;
        }
        if(!IBPI_WarmthSource::Execute_isProvidingWarmth(actor)){
            continue;
        }
        const float radius = IBPI_WarmthSource::Execute_getWarmthRadius(actor);
        if(FVector::Dist(actor->GetActorLocation(), location) <= radius){
            return true;
        }
    }
    return false;
}
```

Add the component to `AAwakenCharacter` (B19 3.3 lists what sits on the Character; the shelter value is transient and may be lost when the character dies). Its components are private `UPROPERTY(VisibleAnywhere)` members created in the constructor:

```cpp
// Public/GameFrameworkClassTable/AwakenCharacter.h
class UShelterComponent;                       // with the other forward declarations

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UShelterComponent> shelter;     // with the other components
```

```cpp
// Private/GameFrameworkClassTable/AwakenCharacter.cpp
#include "WeatherFramework/ShelterComponent.h"                                 // with the includes

    shelter = CreateDefaultSubobject<UShelterComponent>(TEXT("Shelter"));    // in the constructor, with the other components
```

Other frameworks (B03, R09, R15) read the shelter state through a getter. B21 does not (EF2). Add `UShelterComponent* getShelter() const{ return shelter; }` in the `public:` part, as the GameState does for its components.

#### 14.2 The registry, indoor zones and the step

The shelter timer runs only while at least one player is registered (Doc02 5: timers run only while something is active) [W-IG3].

```cpp
void UWeatherSubsystem::registerShelterComponent(UShelterComponent* component){
    if(isAuthority() && component != nullptr){
        shelterComponents.AddUnique(component);
        updateShelterTimer();
    }
}

void UWeatherSubsystem::unregisterShelterComponent(UShelterComponent* component){
    shelterComponents.Remove(component);
    updateShelterTimer();
}

void UWeatherSubsystem::updateShelterTimer(){
    UWorld* world = GetWorld();
    if(world == nullptr || tuning == nullptr || !isAuthority()){
        return;
    }
    FTimerManager& timers = world->GetTimerManager();
    const bool isNeeded = shelterComponents.Num() > 0;
    const bool isTimerActive = timers.IsTimerActive(shelterTimerHandle);
    if(isNeeded && !isTimerActive){
        timers.SetTimer(shelterTimerHandle, this, &UWeatherSubsystem::onShelterTimer, tuning->shelterIntervalSeconds, true);
    }else if(!isNeeded && isTimerActive){
        timers.ClearTimer(shelterTimerHandle);
    }
}

void UWeatherSubsystem::registerIndoorZone(UObject* zone){
    if(zone != nullptr && zone->Implements<UBPI_IndoorZone>()){
        indoorZones.AddUnique(zone);
    }
}

void UWeatherSubsystem::unregisterIndoorZone(UObject* zone){
    indoorZones.Remove(zone);
}

bool UWeatherSubsystem::isInsideIndoorZone(const FVector& location) const{
    for(const TWeakObjectPtr<UObject>& zone : indoorZones){
        UObject* object = zone.Get();
        if(object != nullptr && IBPI_IndoorZone::Execute_containsPoint(object, location)){
            return true;
        }
    }
    return false;
}

void UWeatherSubsystem::onShelterTimer(){
    for(int32 index = shelterComponents.Num() - 1; index >= 0; index--){
        UShelterComponent* component = shelterComponents[index].Get();
        if(component == nullptr){
            shelterComponents.RemoveAtSwap(index);
            continue;
        }
        component->evaluate();
    }
}
```

#### 14.3 Cold exposure

This returns the **environmental** rate in Illness points per in-game hour, the unit of `RegisterIllnessSource(SourceTag, Rate)` [SPEC B03 3.4]. Weather never touches armor: B03 multiplies the result by the warm armor and warm clothes modifier it reads from R05 [W-IG10]. All coefficients are data and none was written (B14 3.7 and A100: "set in playtest"). The shape follows B14 3.5 and 3.6: season and rain feed it, deeper snow raises it, shelter and indoors reduce it, a lit fire reduces it further.

```cpp
float UWeatherSubsystem::getColdExposureRate(const FS_ShelterState& shelter) const{
    if(tuning == nullptr){
        return 0.0f;
    }
    const float snowLevel = readState().snowLevel;
    const float rain01 = getRainStrength() / 100.0f;

    float rate = tuning->getColdBaseRate(getCurrentSeasonKey());
    rate += tuning->rainColdAddendAtFull * rain01 * (1.0f - shelter.shelterValue);
    rate *= 1.0f + tuning->snowDepthColdFactor * snowLevel;

    if(shelter.isIndoors){
        rate *= tuning->indoorsColdMultiplier;
    }else{
        rate *= FMath::Lerp(1.0f, tuning->shelteredColdMultiplier, shelter.shelterValue);
    }
    if(shelter.nearFire){
        rate *= tuning->fireColdMultiplier;
    }
    return FMath::Max(0.0f, rate);
}
```

With every coefficient at its default, this returns 0, so no cold illness appears until the designer sets values. The data check warns about it (Step 17).

Blood washing needs no function here: B03 reads `getRainStrength()` and the player's shelter state and owns the rates [SPEC B14 3.8].

**Done when:** (1) compiles; (2) with test values set (Step 18) `getColdExposureRate` is lower sheltered than in the open, lower still indoors, lower near a fire, higher with deeper snow; (3) on a listen-server test, the client's own `getShelterState()` updates about once per second and the other client's does not replicate.

---

### Step 15. The rain collector

**Goal:** rain fills water-storage containers with **clean** water, at a speed that grows with rain strength; a container holding unclean or boiling water, or standing under a roof, is skipped [SPEC B14 3.4, Index A106 S3-F13, Q-S3-03].

`Public/WeatherFramework/RainCollectorComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RainCollectorComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API URainCollectorComponent : public UActorComponent{
    GENERATED_BODY()

public:
    URainCollectorComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // Command, host only. Called by the weather subsystem with the fill units earned since the last call.
    void collect(float units);

private:
    // The fraction of a unit not yet added. Transient, never saved.
    float pendingUnits = 0.0f;
};
```

`Private/WeatherFramework/RainCollectorComponent.cpp`

```cpp
#include "WeatherFramework/RainCollectorComponent.h"
#include "GameFramework/Actor.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "WeatherFramework/WeatherLog.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/DA_WeatherTuning.h"
#include "WeatherFramework/02Tags/T_WeatherFramework.h"
#include "WeatherFramework/03Interfaces/BPI_WaterContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"

URainCollectorComponent::URainCollectorComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

void URainCollectorComponent::BeginPlay(){
    Super::BeginPlay();
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if(subsystem != nullptr && GetOwner()->HasAuthority()){
        subsystem->registerRainCollector(this);
    }
}

void URainCollectorComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if(subsystem != nullptr){
        subsystem->unregisterRainCollector(this);
    }
    Super::EndPlay(endPlayReason);
}

void URainCollectorComponent::collect(float units){
    AActor* owner = GetOwner();
    UWeatherSubsystem* subsystem = GetWorld()->GetSubsystem<UWeatherSubsystem>();
    if(owner == nullptr || subsystem == nullptr || !owner->Implements<UBPI_WaterContainer>()){
        return;
    }
    const UDA_WeatherTuning* tuning = subsystem->getTuning();
    if(tuning == nullptr){
        return;
    }

    const FS_ContainerWaterState water = IBPI_WaterContainer::Execute_getWaterState(owner);
    if(water.holdsUncleanWater || water.isBoiling){
        pendingUnits = 0.0f;
        return;
    }
    // Same upward trace as the shelter test (B14 3.4).
    if(UShelterComponent::getRoofFraction(GetWorld(), owner->GetActorLocation(), *tuning, owner) >= tuning->shelteredThreshold){
        return;
    }
    if(water.freeCapacity <= 0){
        pendingUnits = 0.0f;
        return;
    }

    pendingUnits += units;
    const int32 whole = FMath::FloorToInt(pendingUnits);
    if(whole <= 0){
        return;
    }
    const int32 added = IBPI_WaterContainer::Execute_addCleanWater(owner, FMath::Min(whole, water.freeCapacity));
    pendingUnits -= static_cast<float>(added);
    if(added > 0){
        FS_WeatherRainFilledMessage payload;
        payload.container = owner;
        payload.amount = added;
        UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Weather_RainFilledContainer.GetTag(), payload);
        UE_LOG(LogAwakenWeather, Log, TEXT("Rain filled container %s: %d units"), *owner->GetName(), added);
    }
}
```

Registration in the subsystem:

```cpp
void UWeatherSubsystem::registerRainCollector(URainCollectorComponent* component){
    if(isAuthority() && component != nullptr){
        rainCollectors.AddUnique(component);
    }
}

void UWeatherSubsystem::unregisterRainCollector(URainCollectorComponent* component){
    rainCollectors.Remove(component);
}
```

What the container owner (R01 or B11) must do: put the component on each storage container actor, and implement `IBPI_WaterContainer`. `getWaterState` reports whether the container's contents are unclean water (the unclean ItemID) or an active boil job (B10 3.6), and the free capacity for clean water. `addCleanWater` adds the clean water ItemID to the container's inventory and returns the units that fitted. A container holds one kind at a time, so a container with unclean water is never mixed [SPEC B14 3.4].

Two limits to know now: a container whose area is **not loaded** has no actor and gets no rain (Open question 2); and the fill is credited by the roof state at flush time, which is right for a normal step and an approximation for a long sleep skip.

**Done when:** with test values and a test container (a simple actor implementing the interface), `forceWeather(Rain, 80)` fills it; a roofed copy and a copy holding unclean water stay empty; the skip test of Step 18 credits the container once for the whole skipped rain.

---

### Step 16. Save and restore

**Goal:** Weather is a **World-scope** save participant [SPEC R13, B14 3.7]. Weather state: current type, strength, period end, snow level, one record per water body (id, ice level, river strength, whether the ice is solid), and the daily rain totals. Derived values are not stored: `periodIndex` is rebuilt on load (Doc02 9).

`iceSolid` **is** saved. The level alone cannot tell whether a body at 0.98 is freezing (not solid) or thawing (still solid, inside the margin), so deriving it from the level would bring a body back solid too early [W-IG5].

#### 16.1 The participant component

Your Time framework saves through `UTimeSaveParticipant`: a small component on the GameState, derived from `USaveParticipantComponent`, that "exists on every machine and registers with Save on the host only". The base class does the registration in its own `BeginPlay`, on the host. The component only sets its key, scope and version, and forwards to the subsystem. Weather does exactly the same, so the subsystem needs no save interface (`getSnapshotForSave()` and `restoreFromSnapshot(record)` on the subsystem are plain functions, named as Time's are).

`Public/WeatherFramework/WeatherSaveParticipant.h`

```cpp
#pragma once
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "WeatherSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UWeatherSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UWeatherSaveParticipant(){
        saveKey = TEXT("Weather");   // never rename after release (Doc02 19.3)
        scope = E_SaveScope::World;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

`Private/WeatherFramework/WeatherSaveParticipant.cpp`

```cpp
#include "WeatherFramework/WeatherSaveParticipant.h"
#include "WeatherFramework/WeatherSubsystem.h"

bool UWeatherSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    if(!weather || !weather->isWeatherReady()){
        return false;   // nothing new to say: Save keeps the previous record
    }
    snapshot = FInstancedStruct::Make(weather->getSnapshotForSave());
    return true;
}

bool UWeatherSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_WeatherSaveRecord* record = snapshot.GetPtr<FS_WeatherSaveRecord>();
    UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    if(!record || !weather){
        return false;
    }
    weather->restoreFromSnapshot(*record);   // Time has been restored before this (Doc B06 order: step 3 Time, step 4 Weather)
    return true;
}
```

There is no `migrateSnapshotStep` and no `contributeToSlotHeader`: the base class defaults (no step, no contribution) are right for version 1, and Weather adds nothing to the slot list (Time already fills the day and the season).

Add the component to the GameState, next to `timeSave`. Three small edits:

```cpp
// Public/GameFrameworkClassTable/AwakenGameState.h
class UWeatherSaveParticipant;                       // with the other forward declarations

    UWeatherSaveParticipant* getWeatherSave() const{ // next to getTimeSave()
        return weatherSave;
    }

    // World-scope save participant of Doc B14 (Weather guide, Step 16). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UWeatherSaveParticipant> weatherSave; // next to timeSave
```

```cpp
// Private/GameFrameworkClassTable/AwakenGameState.cpp
#include "WeatherFramework/WeatherSaveParticipant.h"                                              // with the includes

    weatherSave = CreateDefaultSubobject<UWeatherSaveParticipant>(TEXT("WeatherSave"));          // in the constructor, after timeSave
```

#### 16.2 Build and apply the record

These two functions are the subsystem's `getSnapshotForSave` and `restoreFromSnapshot`. Put them in `Private/WeatherFramework/WeatherSubsystemSave.cpp` (Time splits its subsystem the same way: `TimeSubsystemScheduler.cpp`, `TimeSubsystemSleep.cpp`). Include `WeatherFramework/WeatherSubsystem.h`, `WeatherFramework/WeatherLog.h`, `WeatherFramework/DA_WeatherTuning.h` and `TimeFramework/TimeSubsystem.h`.

```cpp
FS_WeatherSaveRecord UWeatherSubsystem::getSnapshotForSave() const{
    FS_WeatherSaveRecord record;
    record.version = 1;
    record.type = simulation.state.type;
    record.strength = simulation.state.strength;
    record.periodEndGameTime = simulation.state.periodEndGameTime;
    record.snowLevel = simulation.state.snowLevel;
    for(const FS_WaterBodyState& body : simulation.bodies){
        FS_WaterBodySaveRecord saved;
        saved.bodyId = body.bodyId;
        saved.iceLevel = body.iceLevel;
        saved.riverStrength = body.riverStrength;
        saved.iceSolid = body.iceSolid;
        saved.hasCurrent = body.hasCurrent;
        saved.canFreeze = body.canFreeze;
        record.waterBodies.Add(saved);
    }
    for(const TPair<int64, float>& pair : simulation.rainHoursByDay){
        FS_RainDayRecord day;
        day.dayNumber = pair.Key;
        day.rainHours = pair.Value;
        record.rainDays.Add(day);
    }
    return record;
}

void UWeatherSubsystem::restoreFromSnapshot(const FS_WeatherSaveRecord& record){
    UTimeSubsystem* time = getTime();
    if(!isAuthority() || !tuning || !time){
        return;
    }
    if(!time->isClockReady()){
        UE_LOG(LogAwakenWeather, Warning, TEXT("[%s] Weather restore ran before Time was restored (Doc B06 order: Time first)"), *roleName());
    }
    simulation.activeSeasonKey = getCurrentSeasonKey();

    FS_WeatherState restored;
    restored.type = record.type;
    restored.strength = record.strength;
    restored.periodEndGameTime = record.periodEndGameTime;
    restored.snowLevel = record.snowLevel;
    // Always above the published value, so clients raise Weather.Changed after a reload. [W-IG5]
    restored.periodIndex = publishedState.periodIndex + 1;
    simulation.state = restored;

    for(const FS_WaterBodySaveRecord& saved : record.waterBodies){
        FS_WaterBodyState* body = simulation.bodies.FindByPredicate([&saved](const FS_WaterBodyState& candidate){
            return candidate.bodyId == saved.bodyId;
        });
        if(!body){
            simulation.bodies.AddDefaulted();
            body = &simulation.bodies.Last();
            body->bodyId = saved.bodyId;
            body->hasCurrent = saved.hasCurrent;
            body->canFreeze = saved.canFreeze;
        }
        body->iceLevel = saved.iceLevel;
        body->riverStrength = saved.riverStrength;
        body->iceSolid = body->canFreeze && saved.iceSolid;
        pendingDeriveIds.Remove(saved.bodyId);
    }

    simulation.rainHoursByDay.Reset();
    for(const FS_RainDayRecord& day : record.rainDays){
        simulation.rainHoursByDay.Add(day.dayNumber, day.rainHours);
    }

    // A body that loaded before this restore and has no saved record gets the calendar values.
    isInitialized = true;
    for(FS_WaterBodyState& body : simulation.bodies){
        if(pendingDeriveIds.Contains(body.bodyId)){
            resetBodyFromCalendar(body);
        }
    }
    pendingDeriveIds.Reset();

    simulation.pendingFillUnits = 0.0f;
    simulation.lastAdvanceGameTime = time->getGameTime();
    simulation.needsCalendarRederive = false;
    reschedulePeriodTimer();
    publishState();
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Weather restored: type %d strength %.0f, %d water bodies, %d rain days"), *roleName(), static_cast<int32>(simulation.state.type), simulation.state.strength, simulation.bodies.Num(), simulation.rainHoursByDay.Num());
}
```

**Every field of the save structs carries `SaveGame`** (Step 3). Your Save framework writes through `SaveGameToMemory`, which skips any property without that flag: an unflagged record is saved empty. The same is true for the nested structs and the elements of the two arrays.

The period end is saved as an absolute game time. That equals B14's "time left" because the World file carries its own clock and Time restores first (R13: World timestamps stay absolute; B06 restore order) [W-IG18]. The scheduler is not saved: restore registers the period timer again (R12-IG2, Doc02 19.4).

**A World file without a Weather block** (a save made before this framework): call `initializeNewWorld()` instead of `restoreFromSnapshot`. Doc B06 owns that decision.

**Order (Doc B06 World restore):** Time (step 3) then Weather (step 4). Water bodies and containers load their actors in step 1 and register before either restore; that is why Step 12.3 queues them.

**Done when:** (1) a save-and-reload test shows equal type, strength, period end, snow level, every body's ice, river and `iceSolid` values, and the rain totals; (2) a body saved at ice level 0.99 while still freezing comes back **not** solid, and one saved at 0.99 while thawing comes back solid; (3) one `Weather.Changed` is raised after the reload (the initial sync), even when the period index before the reload was 1; (4) the Save framework's file for the slot contains a `Weather` record.

---

### Step 17. The data check

**Goal:** an automatic check that fails the build on bad weather data (Doc02 19.8) [W-IG21]. One pure function, so a test and an editor validator can both call it.

`Public/WeatherFramework/WeatherValidation.h`

```cpp
#pragma once

#include "CoreMinimal.h"

class UDataTable;
class UDA_WeatherTuning;

namespace WeatherValidation{
    // Returns true when there are no errors. Warnings do not fail the check.
    bool validateWeatherData(const UDataTable* seasonTable, const UDA_WeatherTuning* tuning, TArray<FString>& errors, TArray<FString>& warnings);
}
```

`Private/WeatherFramework/WeatherValidation.cpp`

```cpp
#include "WeatherFramework/WeatherValidation.h"
#include "WeatherFramework/DA_WeatherTuning.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "Engine/DataTable.h"

namespace WeatherValidation{

    bool validateWeatherData(const UDataTable* seasonTable, const UDA_WeatherTuning* tuning, TArray<FString>& errors, TArray<FString>& warnings){
        if(seasonTable == nullptr){
            errors.Add(TEXT("DT_SeasonWeather is not set"));
        }
        if(tuning == nullptr){
            errors.Add(TEXT("DA_WeatherTuning is not set"));
        }
        if(seasonTable == nullptr || tuning == nullptr){
            return false;
        }

        TMap<E_WeatherSeasonKey, float> weightBySeason;

        seasonTable->ForeachRow<FS_SeasonWeatherRow>(TEXT("WeatherValidation"), [&](const FName& rowName, const FS_SeasonWeatherRow& row){
            const FString name = rowName.ToString();
            if(row.weight < 0.0f){
                errors.Add(FString::Printf(TEXT("Row %s: weight is below 0"), *name));
            }
            if(row.strengthMin > row.strengthMax){
                errors.Add(FString::Printf(TEXT("Row %s: strengthMin is above strengthMax"), *name));
            }
            if(row.strengthMin < 0.0f || row.strengthMax > 100.0f){
                errors.Add(FString::Printf(TEXT("Row %s: strength is outside 0 to 100"), *name));
            }
            if(row.durationMinHours > 0.0f && row.durationMaxHours > 0.0f && row.durationMinHours > row.durationMaxHours){
                errors.Add(FString::Printf(TEXT("Row %s: durationMinHours is above durationMaxHours"), *name));
            }
            const bool needsStrength = row.weatherType == E_WeatherType::Rain || row.weatherType == E_WeatherType::Storm || row.weatherType == E_WeatherType::Snow || row.weatherType == E_WeatherType::Blizzard;
            if(needsStrength && row.strengthMax <= 0.0f){
                errors.Add(FString::Printf(TEXT("Row %s: a rain or snow type needs a strength above 0"), *name));
            }
            if(!needsStrength && row.strengthMax > 0.0f){
                warnings.Add(FString::Printf(TEXT("Row %s: Clear, Cloudy and Fog ignore strength"), *name));
            }
            if(row.seasonKey == E_WeatherSeasonKey::Snowy && row.weatherType == E_WeatherType::Clear && row.weight > 0.0f){
                errors.Add(FString::Printf(TEXT("Row %s: the Snowy block has no Clear weather (B14 3.7)"), *name));
            }
            weightBySeason.FindOrAdd(row.seasonKey) += row.weight;
        });

        const E_WeatherSeasonKey allKeys[] = {E_WeatherSeasonKey::Spring, E_WeatherSeasonKey::Summer, E_WeatherSeasonKey::Fall, E_WeatherSeasonKey::Winter, E_WeatherSeasonKey::Snowy};
        for(const E_WeatherSeasonKey key : allKeys){
            const float* total = weightBySeason.Find(key);
            if(total == nullptr || *total <= 0.0f){
                errors.Add(FString::Printf(TEXT("Season key %d has no weather rows"), static_cast<int32>(key)));
            }else if(!FMath::IsNearlyEqual(*total, 100.0f, 0.01f)){
                warnings.Add(FString::Printf(TEXT("Season key %d: weights sum to %.2f, B14 3.7 uses 100"), static_cast<int32>(key), *total));
            }
        }

        // Tuning
        if(tuning->defaultPeriodMinHours <= 0.0f || tuning->defaultPeriodMinHours > tuning->defaultPeriodMaxHours){
            errors.Add(TEXT("Default period hours: min must be above 0 and not above max"));
        }
        if(tuning->lightBelow >= tuning->heavyAbove){
            errors.Add(TEXT("lightBelow must be below heavyAbove"));
        }
        if(tuning->weatherStepSeconds <= 0.0f || tuning->shelterIntervalSeconds <= 0.0f){
            errors.Add(TEXT("weatherStepSeconds and shelterIntervalSeconds must be above 0"));
        }
        if(tuning->riverNormalLevel >= tuning->riverMaxLevel || tuning->riverRiseHours <= 0.0f || tuning->riverFallHours <= 0.0f){
            errors.Add(TEXT("River: normal must be below max, rise and fall hours above 0"));
        }
        if(tuning->riverTargetLightRain < tuning->riverNormalLevel || tuning->riverTargetHeavyRain > tuning->riverMaxLevel || tuning->riverTargetLightRain > tuning->riverTargetHeavyRain){
            errors.Add(TEXT("River targets must satisfy normal <= light <= heavy <= max"));
        }
        if(tuning->strongCurrentThreshold <= tuning->riverNormalLevel || tuning->strongCurrentThreshold > tuning->riverMaxLevel){
            errors.Add(TEXT("strongCurrentThreshold must be above the normal level and not above the max"));
        }
        if(tuning->iceHoursToFreezeWinter <= 0.0f || tuning->iceHoursToFreezeSnowy <= 0.0f || tuning->iceHoursToThaw <= 0.0f){
            errors.Add(TEXT("Ice hours must be above 0"));
        }
        if(tuning->iceThawMargin < 0.0f || tuning->iceThawMargin >= 0.5f){
            errors.Add(TEXT("iceThawMargin must be at least 0 and below 0.5"));
        }
        if(tuning->shelterUpTraceCount < 1 || tuning->shelterSideTraceCount < tuning->indoorsWallHitCount){
            errors.Add(TEXT("Shelter traces: at least 1 upward trace, and sideways traces at least the indoors hit count"));
        }
        if(tuning->shelteredThreshold <= 0.0f || tuning->shelteredThreshold > 1.0f){
            errors.Add(TEXT("shelteredThreshold must be above 0 and not above 1"));
        }
        if(tuning->snowBucketCount < 1 || tuning->rainHistoryDays < 1){
            errors.Add(TEXT("snowBucketCount and rainHistoryDays must be at least 1"));
        }

        // Values nobody has written yet (section 7 of this guide). A warning, not a failure.
        bool allColdZero = true;
        for(const TPair<E_WeatherSeasonKey, float>& pair : tuning->coldRateBySeason){
            if(pair.Value > 0.0f){
                allColdZero = false;
            }
        }
        if(allColdZero){
            warnings.Add(TEXT("All cold base rates are 0: cold exposure is inactive until the designer sets them"));
        }
        if(tuning->snowAccumulatePerHourAtFull <= 0.0f || tuning->snowMeltPerHour <= 0.0f){
            warnings.Add(TEXT("Snow build or melt rate is 0: snow level will not change in play"));
        }
        if(tuning->rainFillUnitsPerHourAtFull <= 0.0f){
            warnings.Add(TEXT("rainFillUnitsPerHourAtFull is 0: rain fills no container"));
        }
        if(tuning->fireSearchRadius <= 0.0f){
            warnings.Add(TEXT("fireSearchRadius is 0: a lit fire does not lower cold exposure"));
        }
        if(tuning->rainHistoryDays < 120){
            warnings.Add(TEXT("rainHistoryDays is below 120: a crop planted late in Fall can lose its pre-winter rain by Spring (B10 3.5)"));
        }

        return errors.Num() == 0;
    }

}
```

Where to call it: the project's data check entry (Doc02 19.8; B22), and the automation test in Step 18. If the project check does not exist yet, the test is the check: run it in the command-line build.

**Done when:** the shipped `DT_SeasonWeather` and `DA_WeatherTuning` pass with zero errors and only the expected warnings; a copy of the table with a Clear row in Snowy fails.

---

### Step 18. Tests

Doc B22 3.7 asks every framework guide for **at least three automated tests that are not all of the same kind**. Weather has all three tiers. Because the simulation is a plain class (Step 10), the central claim of this framework, that a skip equals the same time passing normally, is a Tier 1 test.

#### 18.1 Tier 1 tests, written out

`Private/WeatherFramework/Tests/WeatherFrameworkTests.cpp` (same place and same conventions as `Private/TimeFramework/Tests/TimeFrameworkTests.cpp`: the whole file inside `#if WITH_DEV_AUTOMATION_TESTS`, flags `EditorContext | ProductFilter`)

```cpp
// Weather guide Step 18. Tier 1 tests: no world, no game instance. Run: Automation RunTests Awaken.Weather
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WeatherFramework/WeatherMathLibrary.h"
#include "WeatherFramework/WeatherSimulation.h"
#include "WeatherFramework/DA_WeatherTuning.h"

namespace{

    // Test values for the numbers no document has written yet (section 7 of this guide).
    UDA_WeatherTuning* makeTestTuning(){
        UDA_WeatherTuning* tuning = NewObject<UDA_WeatherTuning>();
        tuning->snowAccumulatePerHourAtFull = 0.05f;
        tuning->snowMeltPerHour = 0.02f;
        tuning->rainFillUnitsPerHourAtFull = 4.0f;
        return tuning;
    }

    FS_SeasonWeatherRow makeRow(E_WeatherSeasonKey key, E_WeatherType type, float weight, float strengthMin, float strengthMax){
        FS_SeasonWeatherRow row;
        row.seasonKey = key;
        row.weatherType = type;
        row.weight = weight;
        row.strengthMin = strengthMin;
        row.strengthMax = strengthMax;
        // Short periods, so that nine hours hold several of them and the skip crosses real period ends.
        row.durationMinHours = 1.0f;
        row.durationMaxHours = 2.0f;
        return row;
    }

    void setUpSimulation(FWeatherSimulation& simulation, const UDA_WeatherTuning* tuning, int32 seed){
        TArray<FS_SeasonWeatherRow> rows;
        rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Clear, 30.0f, 0.0f, 0.0f));
        rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Cloudy, 20.0f, 0.0f, 0.0f));
        rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Rain, 30.0f, 20.0f, 90.0f));
        rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Snow, 20.0f, 10.0f, 100.0f));

        simulation.tuning = tuning;
        simulation.setRows(rows);
        simulation.random.Initialize(seed);
        simulation.activeSeasonKey = E_WeatherSeasonKey::Winter;

        FS_WaterBodyState river;
        river.bodyId = FGuid::NewGuid();
        river.hasCurrent = true;
        river.canFreeze = true;
        river.riverStrength = tuning->riverNormalLevel;
        simulation.bodies.Add(river);

        // Start in heavy rain, so the river rise, the rain hours and the fill units are all exercised from the first minute.
        simulation.state.type = E_WeatherType::Rain;
        simulation.state.strength = 80.0f;
        simulation.state.periodEndGameTime = 2 * gameSecondsPerHour;
        simulation.state.periodIndex = 1;
        simulation.lastAdvanceGameTime = 0;
    }

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherRiverTest, "Awaken.Weather.River", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWeatherRiverTest::RunTest(const FString& parameters){
    UDA_WeatherTuning* tuning = NewObject<UDA_WeatherTuning>();

    float level = tuning->riverNormalLevel;
    level = UWeatherMathLibrary::stepRiverStrength(level, tuning->riverTargetHeavyRain, 12.0f, *tuning);
    TestEqual(TEXT("Heavy rain takes a river from 30 to 100 in 12 hours"), level, 100.0f, 0.01f);

    level = UWeatherMathLibrary::stepRiverStrength(level, tuning->riverNormalLevel, 24.0f, *tuning);
    TestEqual(TEXT("After rain it is back to normal in 24 hours"), level, 30.0f, 0.01f);

    const float light = UWeatherMathLibrary::stepRiverStrength(30.0f, tuning->riverTargetLightRain, 6.0f, *tuning);
    TestEqual(TEXT("Light rain rises slowly: half of the way to 60 after 6 hours"), light, 45.0f, 0.01f);

    TestEqual(TEXT("A storm always targets 100"), UWeatherMathLibrary::getRiverTarget(E_WeatherType::Storm, 10.0f, *tuning), 100.0f, 0.01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherIceTest, "Awaken.Weather.Ice", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWeatherIceTest::RunTest(const FString& parameters){
    UDA_WeatherTuning* tuning = NewObject<UDA_WeatherTuning>();

    TestEqual(TEXT("Winter freezes in about 3 days"), UWeatherMathLibrary::stepIceLevel(0.0f, E_WeatherSeasonKey::Winter, 72.0f, *tuning), 1.0f, 0.001f);
    TestEqual(TEXT("The Snowy block freezes in about 1 day"), UWeatherMathLibrary::stepIceLevel(0.0f, E_WeatherSeasonKey::Snowy, 24.0f, *tuning), 1.0f, 0.001f);
    TestEqual(TEXT("Spring thaws in about 2 days"), UWeatherMathLibrary::stepIceLevel(1.0f, E_WeatherSeasonKey::Spring, 48.0f, *tuning), 0.0f, 0.001f);

    // The collision switches on at 1 and off only below 1 minus the margin (Index A97, A99).
    TestTrue(TEXT("Level 1 turns the ice solid"), UWeatherMathLibrary::updateIceSolid(false, 1.0f, *tuning));
    TestFalse(TEXT("Just below 1 does not turn it solid"), UWeatherMathLibrary::updateIceSolid(false, 0.99f, *tuning));
    TestTrue(TEXT("Solid ice stays solid inside the margin"), UWeatherMathLibrary::updateIceSolid(true, 1.0f - tuning->iceThawMargin * 0.5f, *tuning));
    TestFalse(TEXT("Solid ice thaws below the margin"), UWeatherMathLibrary::updateIceSolid(true, 1.0f - tuning->iceThawMargin * 2.0f, *tuning));

    // World creation: Winter day d gives min(1, d / 3) (B14 3.7).
    TestEqual(TEXT("Winter day 2 gives 2/3"), UWeatherMathLibrary::deriveCalendarLevel(E_WeatherSeasonKey::Winter, 2, 0, 0, 3.0f, 1.0f, 2.0f), 2.0f / 3.0f, 0.001f);
    TestEqual(TEXT("Winter day 5 is capped at 1"), UWeatherMathLibrary::deriveCalendarLevel(E_WeatherSeasonKey::Winter, 5, 0, 0, 3.0f, 1.0f, 2.0f), 1.0f, 0.001f);
    return true;
}

// The central claim of the framework (W-IG4): a skip equals the same time passing normally.
// One simulation advances in 540 one-minute steps, the other in one nine-hour jump, with the same seed.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherSkipEqualsTimeTest, "Awaken.Weather.SkipEqualsTime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWeatherSkipEqualsTimeTest::RunTest(const FString& parameters){
    UDA_WeatherTuning* tuning = makeTestTuning();
    const int64 nineHours = 9 * gameSecondsPerHour;
    const int32 seeds[] = {1, 7, 42, 1234, 99001};

    for(const int32 seed : seeds){
        FWeatherSimulation stepped;
        FWeatherSimulation skipped;
        setUpSimulation(stepped, tuning, seed);
        setUpSimulation(skipped, tuning, seed);

        for(int64 time = 60; time <= nineHours; time += 60){
            stepped.advanceTo(time);
        }
        skipped.advanceTo(nineHours);

        const FString label = FString::Printf(TEXT("seed %d"), seed);
        TestEqual(*(label + TEXT(": weather type")), static_cast<int32>(stepped.state.type), static_cast<int32>(skipped.state.type));
        TestEqual(*(label + TEXT(": period index")), stepped.state.periodIndex, skipped.state.periodIndex);
        TestEqual(*(label + TEXT(": period end")), stepped.state.periodEndGameTime, skipped.state.periodEndGameTime);
        TestEqual(*(label + TEXT(": strength")), stepped.state.strength, skipped.state.strength, 0.01f);
        TestEqual(*(label + TEXT(": snow level")), stepped.state.snowLevel, skipped.state.snowLevel, 0.001f);
        TestEqual(*(label + TEXT(": river strength")), stepped.bodies[0].riverStrength, skipped.bodies[0].riverStrength, 0.01f);
        TestEqual(*(label + TEXT(": ice level")), stepped.bodies[0].iceLevel, skipped.bodies[0].iceLevel, 0.001f);
        TestEqual(*(label + TEXT(": ice solid")), stepped.bodies[0].iceSolid, skipped.bodies[0].iceSolid);
        TestEqual(*(label + TEXT(": rain fill units")), stepped.pendingFillUnits, skipped.pendingFillUnits, 0.01f);

        const float steppedRain = stepped.rainHoursByDay.Contains(0) ? stepped.rainHoursByDay[0] : 0.0f;
        const float skippedRain = skipped.rainHoursByDay.Contains(0) ? skipped.rainHoursByDay[0] : 0.0f;
        TestEqual(*(label + TEXT(": rain hours")), steppedRain, skippedRain, 0.01f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherSeasonRulesTest, "Awaken.Weather.SeasonRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWeatherSeasonRulesTest::RunTest(const FString& parameters){
    UDA_WeatherTuning* tuning = makeTestTuning();
    FWeatherSimulation simulation;
    setUpSimulation(simulation, tuning, 5);

    TArray<FS_SeasonWeatherRow> rows;
    rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Clear, 50.0f, 0.0f, 0.0f));
    rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Rain, 25.0f, 0.0f, 34.0f));
    rows.Add(makeRow(E_WeatherSeasonKey::Winter, E_WeatherType::Snow, 25.0f, 0.0f, 34.0f));
    rows.Add(makeRow(E_WeatherSeasonKey::Snowy, E_WeatherType::Snow, 85.0f, 35.0f, 100.0f));
    rows.Add(makeRow(E_WeatherSeasonKey::Snowy, E_WeatherType::Blizzard, 15.0f, 100.0f, 100.0f));
    simulation.setRows(rows);

    TestTrue(TEXT("Rain is allowed in Winter"), simulation.isTypeAllowed(E_WeatherSeasonKey::Winter, E_WeatherType::Rain));
    TestFalse(TEXT("Rain does not survive into the Snowy block"), simulation.isTypeAllowed(E_WeatherSeasonKey::Snowy, E_WeatherType::Rain));
    TestTrue(TEXT("Snow continues into the Snowy block"), simulation.isTypeAllowed(E_WeatherSeasonKey::Snowy, E_WeatherType::Snow));
    TestFalse(TEXT("The Snowy block has no Clear"), simulation.isTypeAllowed(E_WeatherSeasonKey::Snowy, E_WeatherType::Clear));

    // Strength bands: below 35 light, 35 to 70 normal, above 70 heavy (B14 3.7).
    TestTrue(TEXT("34 is Light"), UWeatherMathLibrary::getStrengthBand(34.0f, *tuning) == E_WeatherStrengthBand::Light);
    TestTrue(TEXT("35 is Normal"), UWeatherMathLibrary::getStrengthBand(35.0f, *tuning) == E_WeatherStrengthBand::Normal);
    TestTrue(TEXT("70 is Normal"), UWeatherMathLibrary::getStrengthBand(70.0f, *tuning) == E_WeatherStrengthBand::Normal);
    TestTrue(TEXT("71 is Heavy"), UWeatherMathLibrary::getStrengthBand(71.0f, *tuning) == E_WeatherStrengthBand::Heavy);

    // The table pick follows the weights.
    FRandomStream stream(5);
    int32 rainDraws = 0;
    for(int32 draw = 0; draw < 10000; draw++){
        const FS_SeasonWeatherRow* picked = UWeatherMathLibrary::pickWeightedRow(*simulation.rowsBySeason.Find(E_WeatherSeasonKey::Winter), stream.FRand());
        if(picked != nullptr && picked->weatherType == E_WeatherType::Rain){
            rainDraws++;
        }
    }
    TestTrue(TEXT("Rain is drawn about 25 percent of the time"), FMath::Abs(rainDraws - 2500) < 200);
    return true;
}

#endif
```

#### 18.2 The full list (to add to B22 section 3.7)

| Doc | Test | Tier | Checks |
| --- | --- | --- | --- |
| B14 | River | 1 | Written out above |
| B14 | Ice and thaw margin | 1 | Written out above |
| B14 | Skip equals time | 1 | Written out above, five seeds, tolerance 0.01 on levels and 0.001 on ice and snow |
| B14 | Season rules and strength bands | 1 | Written out above |
| B14 | Cold monotonic | 1 | With test coefficients set (any positive values): sheltered is less than open, indoors less than sheltered, near a fire less than away, deeper snow more than shallow |
| B14 | Data check | 1 | The shipped data passes; a Snowy Clear row, weights of 0, min above max and a strength of 120 each fail |
| B14 | Refusal | 2 | `forceWeather` on a client returns NotAuthority; strength 120 returns InvalidArgument; before world creation it returns NotReady; `registerWaterBody` with an empty id is refused with an Error log |
| B14 | Save round trip | 2 | Write, reload and compare: type, strength, period end, snow level, every body's ice, river and `iceSolid` values and the rain totals are equal; a body saved at 0.99 while freezing is not solid after the load, one saved at 0.99 while thawing is |
| B14 | Reload event | 2 | `Weather.Changed` is raised after a reload even when the period index before it was 1 |
| B14 | Water body queue | 2 | Bodies that register before Time and Weather are restored get the saved values when a record exists, and the calendar values when none exists |
| B14 | Step timer | 2 | The step timer is off in clear weather with rivers at normal and ice at rest; it starts when rain begins and stops after the river settles |
| B14 | Rain collector | 2 | A container fills in rain; a roofed one, one with unclean water and one that is boiling do not; a full one stays full and loses no remainder |
| B14 | Replication | 3 | A client's state component equals the host's within one step; `Weather.Changed` is raised once per period on each machine; a late joiner sees the current weather and body states, with no `WaterFroze` for bodies that were already solid; the other client does not receive a player's shelter state |

#### 18.3 Hand check in the editor

Section 9 holds the commands, the debug view and the two-player check. For a quick one-player check on a map with the Time framework running:

1. `Awaken.Weather.Set rain 80`: rain strength is 80, the log prints a "Weather period" line, and `Awaken.Weather.Dump` shows the new period.
2. Turn on `Awaken.Debug.Weather 1` and watch a stream: its river strength rises toward 100 over about 12 in-game hours (30 real minutes). Switch to `Awaken.Weather.Set clear 0` and it falls back over about 24 in-game hours.
3. `Awaken.Time.SetSeason Winter`, then wait: ice level climbs and the body turns solid at 1; one "froze" line is logged. Move to Spring: a "thawed" line is logged when the level passes below `1 - iceThawMargin`.
4. Sleep through a night while it rains (or `Awaken.Time.SkipToMorning`): containers and rivers end in the same state as the same time passing normally.
5. Save, quit, load: the weather, the period end and the water levels are as before.

---

### Step 19. What every other framework connects

Weather exposes hooks and includes none of these frameworks. Each owner adds its own side, in its own guide. Nothing here is built in this guide.

| Framework | What it connects | Weather call or message |
| --- | --- | --- |
| **B06** Game Flow | Calls `initializeNewWorld()` after Time's new-world call and before the first player spawns; restores in order Time then Weather; registers the participant; calls `applySaveRecord` or, with no Weather block in the file, `initializeNewWorld()`. **NOT DONE, PROPOSED (B21 review):** raises the local message `GameFlow.WorldRestored` from inside `onWorldRestoreFinished`, after these calls | Commands |
| **R12** Time | Add the two Snowy accessors to `TimeSubsystem.h` (Step 12.2, two lines). Nothing else changes in Time | Queries |
| **B03** Survival Tick (your `SurvivalTickFramework` has no illness-source or immersion hook yet; these are the calls to add when it gets them) | At each meter step reads `getColdExposureRate(player's shelter state)`, multiplies by the warm armor and clothes modifier from R05, and registers or updates `Survival.IllnessSource.Cold`. Listens to `Water.Entered`: when the payload says freezing and not a frozen surface, and `IsMeterActive(Illness)` (Doc B13) is true, calls `ApplyImmersion`. Blood washing reads `getRainStrength()` and the shelter state | Queries |
| **B21** Environment, water body (`WaterBody.h`, `EnvironmentManager.h` are empty in your project today) | `AWaterBody`: on `BeginPlay` calls `registerWaterBody` (River and Stream `hasCurrent`; River, Stream and Lake `canFreeze`; Sea per Open question 6); reads `getRiverStrength(bodyId)` and `getIceLevel(bodyId)`; its ice collision follows `isWaterFrozen(bodyId)`; fills `Water.Entered` with `isWaterFreezing(bodyId)` and `isWaterFrozen(bodyId)`; on `Weather.WaterFroze` lifts a player standing in the water onto the ice (Index A98). **NOT DONE, PROPOSED (B21 review):** also registers with its own `UWaterRegistrySubsystem` (Weather's list holds state, not actors); reads `isWaterFrozen(bodyId)` for its starting ice state on `GameFlow.WorldRestored` and in `BeginPlay`, because no message fires for the first state; works out the lift point and R07 applies it (`ApplyIceLift`) | Queries and messages |
| **B21** AEnvironmentManager | Listens to `Weather.Changed`, reads `getRainStrength()`, `getSnowStrength()`, `getSnowLevel()`; snaps on `GameFlow.WorldRestored`, with the first message after its own start as the fallback (**NOT DONE**, PROPOSED B21 review). It does not read the shelter value (B21 EF2); R09 and R15 read the local player's `UShelterComponent` | Queries and messages |
| **B10** Processing | Crops read `getRainHoursInRange(plantDay, today)` when the rain speedup is on (it is 0 in the first version); a plot under a roof gets no bonus. Boiling is B10's own | Queries |
| **R01** Items, containers | Storage containers carry `URainCollectorComponent` and implement `IBPI_WaterContainer`. Clean and unclean water are two ItemIDs; a container holds one kind | Component and interface |
| **R07** Character | Reads the strong-current threshold from `getStrongCurrentThreshold()` and keeps only its own speed factor (W-IG19); the entering-freezing-water reaction uses the `Water.Entered` flags. **NOT DONE, PROPOSED (B21 review):** does not enter Swim while the ice collision is on at the feet (`isWaterFrozen`), and applies the ice lift point B21 gives (`ApplyIceLift`) | Query and message |
| **R05** Equipment | Exposes the warm armor and warm clothes modifier to B03 | n/a |
| **R15, R09** VFX, Audio | Listen to `Weather.Changed`; read rain, snow and shelter | Messages and queries |
| **B01** Building (optional) | A lit fire piece implements `IBPI_WarmthSource` (`isProvidingWarmth`, `getWarmthRadius`). The Anchor refusal on frozen water already uses B21's `IsFrozenWalkable` | Interface |
| **B22** Dev tools | Weather registers its own console commands (`WeatherCheatCommands.cpp`, section 9.1), as Time does. When B22's router exists, move the registration there and keep the `dev...` functions. B22 3.5 gets one more debug row, `Awaken.Debug.Weather` (9.2). After `Awaken.Weather.Set`, B22 sends the "without blend" snap to B21 | Commands and queries |
| **R13** Save | Add the daily rain totals to the Weather row of the world metadata table | Ripple edit |

---

### Step 20. Registry and document ripple edits

Edits to **your code** (all small, all shown in the steps):

1. `TimeSubsystem.h`: two accessors, `getSnowyBlockStartDay()` and `getSnowyBlockLengthDays()` (Step 12.2).
2. `AwakenGameState.h` and `.cpp`: the `weatherSave` participant, three snippets (Step 16.1). The Weather carrier is already there.
3. `AwakenCharacter.h` and `.cpp`: the `shelter` component and its getter (Step 14.1).
4. `WeatherCarrierComponent.h` and `.cpp` in `GameFrameworkClassTable/`: filled in (Steps 8 and 13).

To record in the Index and in the other documents (Doc00 section 7: a change is asserted in the owning document, then propagated):

1. **Tag Registry:** add Weather.FailReason.NotAuthority, NotReady, InvalidArgument (PROPOSED). The five Weather message names are already listed as "not yet in the scan"; move them into the scan.
2. **Doc B14:** apply W-IG1 to W-IG24; change the query signatures as Step 9 says; add `UShelterComponent`, `FWeatherSimulation`, `UWeatherSaveParticipant` and the three interfaces to section 4; add `getStrongCurrentThreshold`, `getRainHoursOnDay` and `getRainHoursInRange`; reword section 3.5 as W-IG9; reword section 7, row Equipment, as W-IG10.
3. **Doc B06:** (the B21 review adds the local message `GameFlow.WorldRestored`, raised from `onWorldRestoreFinished`; see Step 19) 3.4 step 6 names only Time's new-world call (R12-IG14). It also calls Weather's `initializeNewWorld()` right after it, before the first player spawns, for StartNewGame and for Continue on a never-saved slot. The restore order of 3.6 already has Weather at step 4; add that a World file without a Weather block takes the new-world path.
4. **Doc B21:** the dependency table says "B14 registers water bodies with this document's actor". W-IG8 reverses it: `AWaterBody` registers itself with Weather (`registerWaterBody`), because B21 already includes Weather and the reverse include would be circular. Reword it, and add the `Water.Entered` flags (freezing from `isWaterFreezing`, frozen surface from `isWaterFrozen`) to C.4.
5. **Doc B19:** 3.3 gets `UShelterComponent` on the Character; the GameState row gets `UWeatherSaveParticipant` next to `UTimeSaveParticipant`.
6. **Doc R12:** section 4 gets the two Snowy accessors.
7. **Doc R13:** the Weather world-metadata row gets the daily rain totals and, per body, `iceSolid`, `hasCurrent` and `canFreeze`.
8. **Doc R07 3.15:** the threshold is read from Weather.
9. **Doc B10 3.5:** the rain credit window is the rain-hour history of Weather, about 120 days; say whether rain on Winter and Snowy days counts for a crop that is paused.
10. **Doc B22:** add the test rows of 18.2 to 3.7, the command `Awaken.Weather.Dump` to 3.4, and the debug switch `Awaken.Debug.Weather` to 3.5.
11. **The B21 review amendments (2026-11-07):** the amended B14, B19, B21 and B06 specs already record W-IG8 (queries take a `bodyId`, `registerWaterBody`), W-IG11 (shelter on the Character) and W-IG17 (the water messages carry `bodyId` and never fire for a first state) as "as built" notes. When you apply item 2 to B14, merge it with that amendment section and do not duplicate it.

---

## 5. Open questions for the designer

| # | Question | This guide assumes |
| --- | --- | --- |
| 1 | Is the Weather subsystem on every machine, with the host changing state (W-IG1)? B14 2 says on the host; B14's amendment says queries are local on every machine | Every machine, like Time |
| 2 | Does rain fill containers whose area is not loaded? An unloaded area changes only by time (Doc02 18.1), but no document says rain fills it | No. Recommended fix: store the last fill time in the container record and catch up from the rain-hour history when the area streams in |
| 3 | A water body that was never loaded gets calendar values at first registration, so a river first met after a week of rain shows the normal level | Accepted. Recommended fix: a baked list of all body ids built by the editor check, so every record exists from world creation |
| 4 | How are caves and dungeons flagged as indoors? B14 and B21 say "a flagged sublevel", and Doc02 18.1 leaves open whether dungeons are separate levels or data layers | An `IBPI_IndoorZone` seam; until something registers, indoors comes only from the traces |
| 5 | Which collision channel counts as a roof? A tree canopy on Visibility would shelter a player, but B14 names only "roof, building piece or rock overhang" | Visibility, set in data. Recommended: a dedicated channel set on building pieces and rock |
| 6 | Does the sea freeze? B14 says rivers and lakes freeze; the sea is not named | `canFreeze` is false for Sea. Immersion in the sea in Winter is then not freezing |
| 7 | R12 needs `getSnowyBlockStartDay()` and `getSnowyBlockLengthDays()` for the creation values inside a Snowy block. Your `snowyDraw` is private | Two accessors added to `TimeSubsystem.h` (Step 12.2). Approve this small change to Time |
| 8 | The fire radius (B14 section 8: a data detail for B03 and B01) | A source reports its own radius; the search radius is data and 0 turns the check off |
| 9 | Cold exposure: does Weather query Equipment (B14 section 7) or does B03 multiply by the modifier (B03 amendment)? | B03 multiplies (W-IG10) |
| 10 | Snow: should the level follow the actual snowfall (this guide) or only the calendar like ice? Creation and re-derivation use the calendar either way | Follows snowfall, rates unwritten |
| 11 | The splits of "mostly light" and "mostly heavy" (Step 6.3), the strength of summer and fall rain, and blizzard at exactly 100 | The readings in the table of 6.3 |
| 12 | Who listens to `Weather.RainFilledContainer`? No document names a listener | Server only, no listener |
| 13 | B21 says water bodies need "per-body rates by body type". This guide uses one global set of rates (rise, fall, freeze, thaw) for every body | One global set. If a Stream should rise faster than a River, add a per-kind multiplier to `FS_WaterBodyRegistration` and the tuning asset |
| 15 | Debug switch: B22 3.5 lists `Awaken.Debug.Water` for B21 and B14 together. A console variable can be registered once | Weather uses `Awaken.Debug.Weather`; B21 keeps `Awaken.Debug.Water` for the swim volume and the current. B22 3.5 gets the extra row |
| 14 | Does rain on Winter and Snowy days count toward crop watering when the crop is paused (B10 3.5)? This guide only keeps the history (120 days) | B10 decides; Weather supplies the totals per day |

---

## 6. Files To Create (Doc02 20.3)

Files marked (exists) are 0-byte placeholders in your project today.

```
Public/WeatherFramework/
    00Enums/E_WeatherFramework.h          (exists) E_WeatherType, E_WeatherSeasonKey, E_WeatherStrengthBand
    01Structs/S_WeatherFramework.h        (exists) FS_WeatherState, FS_WaterBodyState, FS_WaterBodyRegistration,
                                          FS_ShelterState, FS_ContainerWaterState, FS_SeasonWeatherRow,
                                          FS_WaterBodySaveRecord, FS_RainDayRecord, FS_WeatherSaveRecord,
                                          FS_WeatherChangedMessage, FS_WeatherWaterMessage,
                                          FS_WeatherSnowMessage, FS_WeatherRainFilledMessage
    02Tags/T_WeatherFramework.h           (exists) eight tags (+ Private/.../T_WeatherFramework.cpp, exists)
    03Interfaces/BPI_WaterContainer.h  BPI_WarmthSource.h  BPI_IndoorZone.h
    04Delegates/D_WeatherFramework.h      placeholder, no delegate types
    WeatherLog.h  DA_WeatherTuning.h  WeatherMathLibrary.h  WeatherSimulation.h
    WeatherSubsystem.h (exists)  WeatherSaveParticipant.h  ShelterComponent.h
    RainCollectorComponent.h (exists)  WeatherValidation.h

Private/WeatherFramework/
    WeatherLog.cpp  DA_WeatherTuning.cpp  WeatherMathLibrary.cpp  WeatherSimulation.cpp
    WeatherSubsystem.cpp (exists)  WeatherSubsystemSave.cpp  WeatherSaveParticipant.cpp
    ShelterComponent.cpp  RainCollectorComponent.cpp (exists)  WeatherValidation.cpp
    WeatherCheatCommands.cpp
    Tests/WeatherFrameworkTests.cpp

Public|Private/GameFrameworkClassTable/
    WeatherCarrierComponent.h / .cpp      (exist, empty class: filled in Step 8 and Step 13)
    AwakenGameState.h / .cpp, AwakenCharacter.h / .cpp   (small edits, Steps 14 and 16)

Public/TimeFramework/TimeSubsystem.h      (two accessors, Step 12.2)

Content:  DT_SeasonWeather, DA_WeatherTuning_Default (Primary Asset Type WeatherTuning), later one DT_DevScenarios row
```

---

## 7. Values no document gives yet

The code defaults are 0 or neutral. The data check warns for the first group. The designer sets all of them in playtest.

| Value | Where | Default | Needed for |
| --- | --- | --- | --- |
| Cold base rate per season key | `coldRateBySeason` | 0 | Cold illness (B14 3.5, A100 "set in playtest") |
| Rain cold addend, snow depth factor | `rainColdAddendAtFull`, `snowDepthColdFactor` | 0 | Cold illness |
| Sheltered, indoors and fire multipliers | `shelteredColdMultiplier`, `indoorsColdMultiplier`, `fireColdMultiplier` | 1 (no effect) | Cold illness |
| Fire search radius | `fireSearchRadius` | 0 (off) | Warming at a fire (A100 "fire radius not written yet") |
| Snow build and melt rates | `snowAccumulatePerHourAtFull`, `snowMeltPerHour` | 0 | Snow accumulation (B14 3.3 confirmed, no rate written) |
| Rain fill rate | `rainFillUnitsPerHourAtFull` | 0 | Containers filling (B14 3.4: "rates are data") |
| Normal-rain river target | `riverTargetNormalRain` | 0 = middle of 60 and 100 | River level in normal rain |
| Ice thaw margin value | `iceThawMargin` | 0.02 (name approved, A99) | Ice collision hysteresis |
| Shelter details | `shelterUpTraceCount` 3, `shelterUpTraceSpread` 50, `shelterSideTraceDistance` 300, `shelteredThreshold` 0.5 | as listed | Shelter value ("a few" traces) |
| Engineering values | `weatherStepSeconds` 5, `snowBucketCount` 10 | as listed | Not design values |
| Rain history length | `rainHistoryDays` | 120 (one year of four 30-day seasons) | B10 3.5 credits rain from planting day, and crops pause in Winter |
| Strength ranges of rows B14 3.7 does not give | Step 6.3 | see table | Rain and snow strength |

---

## 8. Doc02 20.7 checklist

- No PascalCase variable or function declared by the project, and no `b` prefix on a boolean (`isInitialized`, `hasCurrent`, `canFreeze`, `iceSolid`, `isIndoors`, `nearFire`, `needsCalendarRederive`). The `bCanEverTick` member is an engine name (Doc02 20.5).
- Enums `E_`, structs `FS_`, interfaces `UBPI_`/`IBPI_`, tag variables `T_`. No delegate type is declared.
- Enum values are PascalCase; tag strings are unchanged (`Weather.Changed`).
- Files To Create shows the 00Enums to 04Delegates layout, one file per category (section 6).
- Every block follows 20.4: `){` on one line, `}` alone, `}else{` joined, braces always present.
- No parameter or variable starts with `in`, `out` or `b` (`OnWorldBeginPlay(UWorld& world)`, `GetLifetimeReplicatedProps(... lifetimeProps)`).
- Names Unreal forces are listed in 0.3: `BeginPlay`, `EndPlay`, `Initialize`, `Deinitialize`, `ShouldCreateSubsystem`, `OnWorldBeginPlay`, `GetLifetimeReplicatedProps`, `OnRep_` notifies, `RunTest`, `IsGameWorld`, `GetNetMode` and the other engine calls.


---

## 9. Dev Tools and Testing

This is the closing section every implementation guide must carry (Doc B22 3.10). It states the commands, the debug view, the log category, the tests, the two-player check and the done-when. Weather has no gameplay feature that works without these: a night in winter is the situation most likely to break it, and it is hard to reach by playing.

### 9.1 Commands

Doc B22 3.2 names every command `Awaken.<Domain>.<Verb>` and 3.4 gives each framework's table. Weather owns `Awaken.Weather.Set` (B22 3.4) and adds one read-only command, `Awaken.Weather.Dump` [W-IG23]. Both go through the owner's public function (B22 3.2: "a command never edits another framework's data directly").

| Command | Arguments | What it does | Runs on |
| --- | --- | --- | --- |
| `Awaken.Weather.Set` | type, strength 0 to 100 | Starts a new weather period of that type and strength, with the normal 3 to 12 hour length. Calls `forceWeather`; a refusal prints its reason tag (NotAuthority, NotReady, InvalidArgument). The "without blend" option is B21's snap, done by the dev tools after this call | Host |
| `Awaken.Weather.Dump` | none | Prints the weather type, strength, in-game hours left in the period, snow level and one line per water body (ice level, solid, river strength) | Host or any machine (reads the carrier) |

Commands from the Time framework that Weather tests lean on (they exist in your project): `Awaken.Time.Set HH:MM`, `Awaken.Time.SkipToMorning`, `Awaken.Time.SetDay N`, `Awaken.Time.SetSeason spring|summer|fall|winter [snowy]`, `Awaken.Time.WinterNight`, `Awaken.Time.StartSeasonOffset N`.

**The situation most likely to break: a night in winter in the Snowy block, in a blizzard.** It exercises the season key, the Snowy rule (no clear weather, a running rain period must end), the ice build at the fastest rate, the sleep skip over ice and snow, and the 05:00 rollover in one go. Your Time framework already has the first half: `Awaken.Time.StartSeasonOffset 95` (set it **before** the world is created, it puts the start in Winter) and `Awaken.Time.WinterNight` (Winter with the Snowy block, then 21:00). Run, in this order:

```
Awaken.Time.StartSeasonOffset 95
(create the world)
Awaken.Time.WinterNight
Awaken.Weather.Set blizzard 100
Awaken.Time.SkipToMorning
```

When B22's `DT_DevScenarios` exists (the dev subsystem files in your project are still empty), add these lines as a row named `weather_winter_night_blizzard`. Afterwards the log shows one "Skip" line, ice levels at or near 1 for every freezable body, a snow level at the build rate of the weather, and a new period drawn from the Snowy rows. `Awaken.Weather.Dump` confirms it.

#### The command file

Your Time framework registers its dev commands straight with the console in `Private/TimeFramework/TimeCheatCommands.cpp` and keeps the work in `UTimeSubsystem::dev...` functions, with a note to move the registration to B22's cheat router later. Weather does the same. Nothing here depends on `UAwakenCheatManager`, which is still an empty placeholder in your project. Delete the file to remove the commands.

Add to `WeatherSubsystem.cpp` (non-shipping), next to the other functions:

```cpp
#if !UE_BUILD_SHIPPING
bool UWeatherSubsystem::devForceWeather(E_WeatherType type, float strength){
    const FGameplayTag reason = forceWeather(type, strength);
    if(reason.IsValid()){
        UE_LOG(LogAwakenWeather, Warning, TEXT("[%s] Awaken.Weather.Set refused: %s"), *roleName(), *reason.ToString());
        return false;
    }
    return true;
}

void UWeatherSubsystem::devDump() const{
    const UEnum* weatherEnum = StaticEnum<E_WeatherType>();
    const FS_WeatherState& current = readState();
    const UTimeSubsystem* time = getTime();
    const float hoursLeft = time ? static_cast<float>(current.periodEndGameTime - time->getGameTime()) / static_cast<float>(gameSecondsPerHour) : 0.0f;
    UE_LOG(LogAwakenWeather, Log, TEXT("[%s] Weather %s strength %.0f, %.1f h left, snow level %.2f, season key %d, period %d"), *roleName(), *weatherEnum->GetNameStringByValue(static_cast<int64>(current.type)), current.strength, hoursLeft, current.snowLevel, static_cast<int32>(getCurrentSeasonKey()), current.periodIndex);
    for(const FS_WaterBodyState& body : readBodies()){
        UE_LOG(LogAwakenWeather, Log, TEXT("[%s]   body %s ice %.2f%s river %.0f current %d freeze %d"), *roleName(), *body.bodyId.ToString(), body.iceLevel, body.iceSolid ? TEXT(" solid") : TEXT(""), body.riverStrength, body.hasCurrent, body.canFreeze);
    }
}
#endif
```

`Private/WeatherFramework/WeatherCheatCommands.cpp`

```cpp
// Non-shipping dev commands of Weather guide section 9.1. They register straight with the console,
// like TimeCheatCommands.cpp, and call the dev functions of UWeatherSubsystem.
#include "WeatherFramework/WeatherSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "WeatherFramework/WeatherLog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace{
    UWeatherSubsystem* weatherOf(UWorld* world){
        return world ? world->GetSubsystem<UWeatherSubsystem>() : nullptr;
    }

    void report(const TCHAR* name, bool done){
        UE_LOG(LogAwakenWeather, Log, TEXT("%s: %s"), name, done ? TEXT("done") : TEXT("refused, see the log"));
    }

    FAutoConsoleCommandWithWorldAndArgs cmdSet(TEXT("Awaken.Weather.Set"), TEXT("Awaken.Weather.Set <clear|cloudy|rain|storm|fog|snow|blizzard> <strength 0 to 100>. Starts a new weather period."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UWeatherSubsystem* weather = weatherOf(world);
            if(!weather || args.Num() < 2){
                UE_LOG(LogAwakenWeather, Warning, TEXT("Usage: Awaken.Weather.Set <clear|cloudy|rain|storm|fog|snow|blizzard> <strength 0 to 100>"));
                return;
            }
            const int64 value = StaticEnum<E_WeatherType>()->GetValueByNameString(args[0]);
            if(value == INDEX_NONE){
                UE_LOG(LogAwakenWeather, Warning, TEXT("Unknown weather type %s"), *args[0]);
                return;
            }
            report(TEXT("Awaken.Weather.Set"), weather->devForceWeather(static_cast<E_WeatherType>(value), FCString::Atof(*args[1])));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdDump(TEXT("Awaken.Weather.Dump"), TEXT("Awaken.Weather.Dump. Logs the weather, the snow level and every water body."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(UWeatherSubsystem* weather = weatherOf(world)){
                weather->devDump();
            }
        }));
}

#endif
```

A client that runs `Awaken.Weather.Set` gets the refusal `Weather.FailReason.NotAuthority` in the log, because `forceWeather` checks the host. `Awaken.Weather.Dump` works on any machine: it reads the carrier.

### 9.2 Debug view

Doc B22 3.5 lists `Awaken.Debug.Water` ("water bodies, the swim volume, the current and the ice level") with owners B21 and B14. Your `WaterBody.h` and `EnvironmentManager.h` are still empty, so B21 has not claimed that switch yet. To avoid two files registering the same console variable, Weather uses its **own** switch, `Awaken.Debug.Weather` (0 or 1) [W-IG23], and shows the weather type, strength, in-game hours left in the period and snow level, plus one line per water body with ice level, ice solid, river strength, and whether it has a current or can freeze. B21 can draw the swim volume and the current direction under `Awaken.Debug.Water` and B22 3.5 gets one more row (ripple edit, Step 20). The view exists only in non-shipping builds and costs nothing when switched off.

It follows `UTimeSubsystem::drawDebug` exactly: a cvar, `AddOnScreenDebugMessage`, different message keys for host and client so both lines stay visible in a Play In Editor session. Time refreshes its view from its always-running clock timer. Weather has no standing timer, so a debug timer (set in `OnWorldBeginPlay`, Step 9, non-shipping only) calls `drawDebug` once a second and the function returns at once while the switch is off. That is the one timer in this framework that is not tied to something moving, and it does not exist in a shipping build.

```cpp
#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> cvarDebugWeather(TEXT("Awaken.Debug.Weather"), 0, TEXT("Draw the Weather framework state."), ECVF_Default);

void UWeatherSubsystem::drawDebug() const{
    if(cvarDebugWeather.GetValueOnGameThread() == 0 || !GEngine || !carrier){
        return;
    }
    const float lifetime = 1.25f;
    const int32 keyBase = isAuthority() ? 3000 : 4000;
    const UEnum* weatherEnum = StaticEnum<E_WeatherType>();
    const UTimeSubsystem* time = getTime();
    const FS_WeatherState& current = readState();
    const float hoursLeft = time ? static_cast<float>(current.periodEndGameTime - time->getGameTime()) / static_cast<float>(gameSecondsPerHour) : 0.0f;
    GEngine->AddOnScreenDebugMessage(keyBase + 1, lifetime, FColor::Cyan, FString::Printf(TEXT("[%s] weather=%s strength=%.0f left=%.1fh snow=%.2f period=%d"), *roleName(), *weatherEnum->GetNameStringByValue(static_cast<int64>(current.type)), current.strength, hoursLeft, current.snowLevel, current.periodIndex));
    int32 line = 0;
    for(const FS_WaterBodyState& body : readBodies()){
        GEngine->AddOnScreenDebugMessage(keyBase + 10 + line, lifetime, body.iceSolid ? FColor::Cyan : FColor::White, FString::Printf(TEXT("  %s ice=%.2f%s river=%.0f current=%d freeze=%d"), *body.bodyId.ToString().Left(8), body.iceLevel, body.iceSolid ? TEXT(" solid") : TEXT(""), body.riverStrength, body.hasCurrent, body.canFreeze));
        line++;
        if(line >= 20){
            break;
        }
    }
}
#endif
```

It draws from the carrier on the local machine, so it works on a client too.

### 9.3 Log category

`LogAwakenWeather` (B22 3.6), declared in Step 1. Every line starts with the machine role, `[Host]`, `[Client]` or `[Offline]`, and names the stable id where there is one. The Log-level lines, one for each state change Weather makes:

| State change | Level | Line |
| --- | --- | --- |
| New world created | Log | `New world: Clear, snow level, period end` |
| Weather restored from a save | Log | `Weather restored: type, strength, bodies, rain days` |
| A new weather period (on every machine) | Log | `Weather period N: type old to new, strength, ends at game time` |
| Weather forced by the dev command | Log | `Forced weather type at strength` |
| Season or Snowy change handled | Log | `Season key now N, running period ended, next drawn / continues` |
| Sleep skip handled | Log | `Skip to game time: N new weather periods` |
| State re-derived after a long time jump | Log | `State re-derived from the calendar after a long time jump` |
| Snow level crossed a bucket | Log | `Snow level crossed to bucket N` |
| A water body froze or thawed (every machine) | Log | `Water body id froze / thawed (ice level)` |
| A water body registered | Log | `Water body id registered (current, can freeze)` |
| Rain filled a container | Log | `Rain filled container: amount` (add this line to `URainCollectorComponent::collect` after a successful add, with the container name) |
| Step timer started or stopped, a body unloaded | Verbose | one line each |
| Shelter evaluated | Verbose | per player, about once per second (never Log: it runs on a timer) |
| Refused registration (empty id) | Error | `A water body tried to register with an invalid id` |
| Refused `forceWeather` | Warning | printed by the command with its reason tag |

### 9.4 Automated tests

At least three, at least one not of tier 1 (B22 3.10). Weather has thirteen; the full list with tiers is in Step 18.2, and five are written out in Step 18.1. In B22's format, the three that cover the three kinds:

| Test | Tier | Sets up | Checks |
| --- | --- | --- | --- |
| Skip equals time | 1 | Two simulations with the same seed and one river-and-lake body in Winter; one advanced in 540 one-minute steps, one in a single nine-hour jump | Weather type, period index and end, strength, snow level, river strength, ice level and solid, rain fill units and rain hours are equal (tolerances in Step 18.1) |
| Save round trip | 2 | A test map with Time and Weather running, rain, three bodies at different ice levels (one at 0.99 freezing, one at 0.99 thawing), rain totals for three days | After write and reload every saved value is equal; `iceSolid` comes back as saved; `Weather.Changed` is raised once even when the period index was 1 before the reload |
| Replication | 3 | Listen server plus one client; a late joiner connects after a blizzard and a frozen lake | The client's state component equals the host's within one step; `Weather.Changed` once per period on each machine; the late joiner sees the current weather and bodies with no `WaterFroze` for bodies already solid; a player's shelter state does not reach the other client |

### 9.5 Two-player check

Manual, on a listen server plus one client, in a map with Time running. The client must see:

1. **Same weather.** Host: `Awaken.Weather.Set rain 80`. The client sees rain at the same strength within one step (5 real seconds) and logs one "Weather period" line, the same period number as the host.
2. **Same water.** Both: `Awaken.Debug.Weather 1`. Host: `Awaken.Time.SetSeason Winter` and wait (or run the night scenario of 9.1). On both machines the ice level of each body is the same within one step, the body turns solid at the same moment, and each logs one "froze" line.
3. **Own shelter only.** Put the host's pawn under a roof and the client's in the open. The host's shelter value is high, the client's is low, and the client's component never shows the host's value (owner-only).
4. **Sleep.** Both players sleep (or `Awaken.Time.SkipToMorning`) while it rains. After the skip both machines show the same weather, river strength and snow level, and a rain barrel on the host is filled once for the skipped rain.
5. **Late joiner.** The client leaves. Host: `Awaken.Weather.Set blizzard 100`. The client rejoins and at once sees the blizzard and the frozen bodies, with no `WaterFroze` message for bodies that were already solid.

### 9.6 Done when

- `Awaken.Weather.Set` and `Awaken.Weather.Dump` run on the host, a client call to `Awaken.Weather.Set` is refused with NotAuthority, and `weather_winter_night_blizzard` runs to the end with the results described in 9.1.
- `Awaken.Debug.Weather` draws the weather line and one line per body on the host and on the client, and draws nothing with the switch off.
- Every Log-level line of 9.3 appears when its state change happens, with the role prefix.
- The thirteen tests of Step 18.2 pass, including the three of 9.4.
- The two-player check of 9.5 has been done on a listen server plus one client, and the client saw what each item says.
