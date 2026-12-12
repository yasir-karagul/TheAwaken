# The Awaken: Doc R12 Time Framework, Step-by-Step Implementation Guide

*Target engine: Unreal Engine 5.8. Built from the Framework_v2 package (Doc R12 with Doc00, Doc02, B03, B06, B10, B11, B14, B16, B17, B19, B20, B22 and the Tag Registry). Code follows Doc02 section 20. This is revision 2: the review of revision 1 changed Doc R12, eight neighbour documents (B03, B06, B11, B16, B17, B19, R10, R13) and the Tag Registry. This guide follows the amended text (R12 3.7 and 3.8). Revision 3 aligns it with the guides you already have: the Time carrier is the `UTimeCarrierComponent` shell of the Class Table guide (v4), the save participant is a `USaveParticipantComponent` as in the Save guide (v5), and record fields carry `SaveGame`. Revision 4 (2026-10-21) applies the designer's confirmation of R12-IG1 and R12-IG4 (`awayIdleSeconds` = 1800 s), records the owner's approval of the remaining PROPOSED items (IG2, IG3, IG5 to IG15), and adds `THEAWAKEN_API` to the exported classes. Revision 5 (2026-10-23) records the build, test and play-test results from the project, fixes the debug view so host and client lines both show in Play In Editor, and adds the reduced Test 6 (15.5a).*


## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UTimeGameClockSeam` (new), `UTimeSubsystem` | The time subsystem registers itself as `IBPI_GameClock` in `OnWorldBeginPlay` and unregisters in `Deinitialize`, so there is one game clock (spoil times use it). | SIM-INV-001 |
| `UTimeSubsystem::firstCalendarWatch` | The calendar has its own first-sync flag, so a late joiner on day 0 gets `Time.DayPassed` and `SeasonChanged` once (R12-IG15). | OPT-TIM-003 |

---

## Project status (revision 5, 23 Oct 2026)

Checked against the TheAwaken.zip source of 21 Oct 2026 and the play-test log of 23 Oct 2026 (Unreal Engine 5.8.2, listen server with 2 players in Play In Editor). Steps 1 to 14 and the code of Step 15 are built in the project and compile. Differences from the code blocks below are additions, not changes of design: the includes the blocks leave out; `getAwayIdleSeconds()` and `isClockReady()` on the subsystem; Blueprint-callable `requestSleepTimeSkip`, `cancelSleepWait` and the sleep-window query; `devSetTimeOfDay`, `devSkipToMorning`, `devSetDay`, `devSetSeason` and `devSimulateRegister` behind `TimeCheatCommands.cpp`; `contributeToSlotHeader` on the save participant; `UBPI_SleepEligibility` declared `MinimalAPI, Blueprintable`; the debug view keys of 15.2.

| Part | State |
| --- | --- |
| Steps 1 to 14 | Built and compiling |
| 15.1 Commands, 15.2 Debug view, 15.3 Log category | Built. Commands `Awaken.Time.Set`, `SimulateRegister` and `Awaken.Debug.Time` were run in the editor |
| 15.4 Tests 1, 2 and the save record check | Built and passing: `Awaken.Time.ClockMath`, `SnowyDraw`, `SaveRecord` (Session Frontend, Automation). The three required by B22 3.7 exist |
| 15.4 Tests 3, 4, 5 (full) and 6 (full) | Not automated. Test 3 (one-player skip) and part of test 6 were checked by hand, see 15.5a |
| Settings asset | `DA_TimeSettings_Default` exists in `Content/Time/`, registered with the Asset Manager as type `TimeSettings` in `Config/DefaultGame.ini`. The log no longer reports it missing |
| `awayIdleSeconds` | 1800 in the code default (R12-IG4). **Set to 0 in the asset until the input layer (R04/B17) calls `noteInputActivity()`**, otherwise an active player counts as Away after 30 minutes |
| Clock and replication | Verified: host and client agree within about half a real second, and a host `Awaken.Time.Set 20:50` moves both (host 49827, client 49837) |
| Group sleep skip (reduced test 6) | Verified: sleep window refused by day with `Time.FailReason.WindowClosed`; two registrations complete the group, a 2 s fade-out starts on host and client, the jump ends at `gameTime` 79200 (05:00 on day 1), and both raise `Skip ended` once |
| 11.4 `UAwakenTimeGlue` | Not built. It needs the Session.PlayerLeft payload (B20) and the damage event (R03). `AAwakenGameMode::Logout` covers a leaving player until then; damage during the wait does not cancel it until R03 exists |
| Not yet checked | Downed player counter and Fatigue cost (B03), late join, the 8-player run, walking away beyond `SleepRegisterRadius`, `Awaken.Session.SimulateLeave`, save at a Save Point and reload, hour-message count on the client after a skip, Validate Data result on the settings asset, the Doc02 20.7 checklist |
| Index paperwork | Entries are in `TheAwaken_UnresolvedIndex_R12_entries.md`; the PROPOSED markers in Doc R12 and the neighbour documents still have to be changed to RESOLVED by hand |

## 0. How to use this guide

This guide turns Doc R12 into a build order. Each step ends in something that compiles and can be checked. Do the steps in order: steps 1 to 5 are declarations, step 6 is testable with no world at all, and the world-level pieces start at step 7. The last step (15) is the closing Dev Tools and Testing section that Doc B22 3.10 requires of every guide.

**Markers** follow Doc00 section 6. **RESOLVED** is a designer decision written in R12. Revision 4: R12-IG1 and R12-IG4 are RESOLVED (designer-approved 2026-10-21, written in R12 3.7 and 3.8). The owner approved R12-IG2, IG3 and IG5 to IG15 on 2026-10-21 with the words "approve them for now": they are built as written and marked **APPROVED (owner, 2026-10-21)**. They are not yet moved to Part 0 of the Unresolved Index, because the Index file was not part of the package (the paste-ready entries are in `TheAwaken_UnresolvedIndex_R12_entries.md`). **UNRESOLVED** would need a designer decision; none is left.

**Names.** R12 writes PascalCase (GetCurrentTimeOfDay, bSnowyBlockActive). Doc02 section 20 overrides it for code: camelCase, no `b` prefix, so `getCurrentTimeOfDay` and `snowyBlockActive`. Names that Unreal defines keep their exact spelling (20.5): Initialize, OnWorldBeginPlay, ShouldCreateSubsystem, GetLifetimeReplicatedProps, IsDataValid, bCanEverTick, and `OnRep_` followed by the camelCase variable.

**Style.** `){` on one line, `}` alone on its line (this includes `};` after a struct), `}else{` joined, braces always written, 4-space indent (20.4). Switch off format-on-save (20.6). The code compiled in the project and passed its tests and the play tests listed in the Project status section (23 Oct 2026); the tests in Step 15 are how you prove any later change.

## 1. What you are building

**R12 owns:** the continuous clock and its broadcasts; the daysPassed counter; season state and the Snowy block; the group sleep gate; the time-skip protocol, including the fade-out phase and the replicated skip state (R12 3.7). **R12 does not own:** which enemies are nocturnal (B12 reads the phase), what spawns as days pass (R14 reads daysPassed), the sleep safety gate (B11, B18, B12 3.22), meter decay (B03 runs its own timer), the sleep fade itself (B17) or lighting (B21 reads the time).

| Value | Setting | Source |
| --- | --- | --- |
| Day length | One real hour is one game day: realSecondsPerGameDay = 3600. A game hour is 2.5 real minutes. Not player-configurable | 3.1 RESOLVED |
| New day | Every 05:00, whether or not anyone slept | 3.3 RESOLVED |
| World start | 07:00, daysPassed = 0, the first 05:00 is day 1 | 3.3a RESOLVED |
| Seasons | Four slots of 30 days (cycle of 120). Snowy is a block inside Winter: one continuous run of at least 5 days that ends inside Winter | 3.4 RESOLVED |
| Start season | A random day of the 120-day cycle (seasonStartOffset), drawn once at world creation, separate from daysPassed | Q1 to Q21 RESOLVED |
| Sleep window | Start 21:00 to 04:00, inclusive. Wake at 05:00, fixed. Cost and Fatigue reset are full however long you sleep | 3.2b RESOLVED |
| Group sleep | Phase one: the group is complete when every counted player is registered. Not counted: Downed, Restrained, Arriving, Bagless, away. Phase two: after a short fade-out the clock jumps | 3.2 RESOLVED, 3.7 RESOLVED (R12-IG1) |
| Skip fade | skipFadeOutSeconds, start value 2 s, always shorter than one game hour | 3.7 RESOLVED (R12-IG1) |
| Data values | sleepRegisterRadius 3 m (300 cm in code); nearby hostile distance 30 m (B12 3.22) | 3.2 |

## 2. Gaps this guide had to fill

Doc00 2.6 says never pick an answer silently. These are the places where R12 or a neighbour was silent. In revision 1 they lived only in this guide. They are now written into Doc R12 3.7 and 3.8, each with an Index entry, so the framework and the guide agree. R12-IG1 and R12-IG4 are RESOLVED; the other items are APPROVED by the owner (2026-10-21) and wait for their move to Part 0 of the Index. Every one is data or a thin interface, so changing it later costs little.

| Index entry | Gap | What is fixed (IG1 and IG4 RESOLVED, the rest APPROVED by the owner 2026-10-21) |
| --- | --- | --- |
| R12-IG1 | B17 starts the sleep fade only when the group skip runs, B21 relies on that fade, and B16 holds a joining guest on the cover while the skip runs. R12 gave them no signal on their own machine: `Time.SkipAnnounced` is host-only and a one-frame skip is over before a client reacts | R12 3.7: the group skip has a fade-out phase and a replicated skip state; new messages `Time.SkipStarted` and `Time.SkipEnded` (Steps 4, 7, 12) |
| R12-IG2 | Doc02 19.4 and B19 give the scheduler to UTimeSubsystem, but R12 lists no scheduler functions | Step 10 defines a small contract |
| R12-IG3 | Phase boundary hours are not given, only a 9-hour night | Four data fields: Dawn 05:00, Day 07:00, Dusk 18:00, Night 20:00 |
| R12-IG4 | Away idle time is "a data value" with no number (like R11 3.5) | A data field with no default; the data check fails until the designer sets it; 0 or less means idle detection is off |
| R12-IG5 | Tag Registry known gap: Time.DayPassed or DaysPassed? | Tag string `Time.DayPassed`; variable `daysPassed` |
| R12-IG6 | Doc02 section 6 requires a FailReason tag, but R12 defines none | New `Time.FailReason.*` tags (Step 3) |
| R12-IG7 | How R12 asks "is this player counted, can they register, is a hostile aware" without a hard dependency on B02, R01, R11, B12, B20 (Doc00 4.2) | One interface, IBPI_SleepEligibility, implemented by the PlayerState. The two neighbour messages are heard by project glue, not by R12 (11.4) |
| R12-IG8 | B03 must know who was registered, whether a skip is a real sleep, and the day length | `getSkipRegisteredPlayers`, `isGroupSleepSkipRunning` and `getRealSecondsPerGameDay` |
| R12-IG9 | The window "closes at 04:00" yet "the last time to start is 04:00" | Inclusive (Doc02 19.9, A103): open from 21:00:00 to 04:00:00 |
| R12-IG10 | `requestSleepTimeSkip(Player)` cannot cancel on "moved beyond the radius" without a bed position | Extra parameter: the sleep object location |
| R12-IG11 | The waiting list "shows names" of who is still needed, but the struct only held the waiting players | `stillNeededPlayers` added to the struct |
| R12-IG12 | R13 listed derived values (time of day, days, season) and Doc02 section 9 says derived values are not stored | Save `gameTime`, the two offsets and the Snowy draw; derive the rest. R13 now says the same |
| R12-IG13 | The host cannot see a client's keyboard, so "no input for an idle time" has no source | A low-rate input signal from the owning client (11.1) |
| R12-IG14 | Nothing called a "new world" function; B06 3.4 step 6 skipped Time | B06 now calls `initializeNewWorld()` for a new game (Step 13) |
| R12-IG15 | Smaller assumptions | Listed in "Unresolved" at the end |

## 3. Prerequisites and placement

- **Plugins:** GameplayMessageRouter and Gameplay Tags (Doc02 section 1). Messages are the only broadcast mechanism (Doc02 11). Enable both in the `.uproject`, and add `GameplayTags` and the message plugin's runtime module (`GameplayMessageRuntime` in the Lyra copy; check the name in your copy's Build.cs) to `PublicDependencyModuleNames` of the module that holds this framework.
- **Placement (Doc B19):** the state lives in a replicated carrier component on the GameState (Doc02 19.1); UTimeSubsystem (a UWorldSubsystem) is the API and logic. The subsystem exists on **every** machine: only the host changes state, and every machine raises its local messages from the carrier's OnRep functions (Doc02 19.2). Doc B19 3.6 now says so.
- **Module macro:** the project module is `TheAwaken` and every class in your Save, Class Table (checked in the v21 docs: all 12 exported classes) and Session Handshake code uses `THEAWAKEN_API`. Revision 4 of this guide puts `THEAWAKEN_API` on every Time class (the data asset, the math library, the subsystem, the interface, the glue subsystem, the carrier and the participant). Structs and enums need no macro.
- **Save (hard dependency):** the framework implements the save participant of Doc R13 (Step 13). The restore order in Doc B06 puts Time first of the simulation systems.
- **Neighbours** need only queries and messages, so B03, B10, B14, B16, B17, B21 and R14 can be stubbed against this guide before they are built.

## Step 1. Create the folders and files

Doc02 20.3 gives one file per category holding every type of that category. R12 section 10 now lists the layout below; the old per-type files (E_DayNightPhase.h and the others) no longer exist.

```
Public/TimeFramework/   (the Time carrier is not here: see the note below the tree)
    00Enums/E_TimeFramework.h
    01Structs/S_TimeFramework.h       (every struct, including FS_ScheduledTimer and FS_SleepRegistration)
    02Tags/T_TimeFramework.h
    03Interfaces/BPI_SleepEligibility.h
    04Delegates/D_TimeFramework.h     (forward-declares FS_TimerHandle)
    DA_TimeSettings.h
    TimeMathLibrary.h
    TimeSaveParticipant.h
    TimeSubsystem.h
    TimeCheatExtension.h              (non-shipping only)
Private/TimeFramework/
    02Tags/T_TimeFramework.cpp
    DA_TimeSettings.cpp
    TimeMathLibrary.cpp
    TimeSaveParticipant.cpp
    TimeSubsystem.cpp                 (clock, rollover, save)
    TimeSubsystemSleep.cpp            (registration, the group skip)
    TimeSubsystemScheduler.cpp
    TimeCheatExtension.cpp
    Tests/                            (Step 15)
Content/Time/DA_TimeSettings_Default
```

**The Time carrier already exists.** `UTimeCarrierComponent` is the shell that the Class Table guide (Step 3) created in `Public/GameFrameworkClassTable/TimeCarrierComponent.h` and attached to the GameState as `timeCarrier` (accessor `getTime()`). Step 7 fills that shell; it does not add a second component. Revision 1 of this guide called it `UTimeStateComponent`, which would have given the GameState two Time carriers.

Why D_ forward-declares the handle: `FS_ScheduledTimer` holds an `FD_TimeDue` by value, and `FD_TimeDue` takes an `FS_TimerHandle` by reference. S_ includes D_, and D_ only needs the name of the handle, so the two files never include each other and every struct stays in the one Public struct file.

Also required outside this folder (Doc B19 section 6): the Time carrier is already on the GameState (Class Table guide), so add only `UTimeSaveParticipant` to the GameState next to it (Step 13), make the project's PlayerState implement `IBPI_SleepEligibility` (Step 11), and add the small host-only glue subsystem of 11.4 to the game module.

## Step 2. Enums

Enum values are PascalCase (20.1). The first two are R12 section 5; the rest are R12 5 additions (APPROVED by the owner, 2026-10-21).

```cpp
// Public/TimeFramework/00Enums/E_TimeFramework.h
#pragma once
#include "CoreMinimal.h"
#include "E_TimeFramework.generated.h"

UENUM(BlueprintType)
enum class E_DayNightPhase : uint8{
    Dawn,
    Day,
    Dusk,
    Night
};

UENUM(BlueprintType)
enum class E_Season : uint8{
    Spring,
    Summer,
    Fall,
    Winter
};

UENUM(BlueprintType)
enum class E_SleepCountState : uint8{
    Counted,
    Downed,
    Restrained,
    Arriving,
    Bagless,
    Away
};

UENUM(BlueprintType)
enum class E_SkipKind : uint8{
    None,
    GroupSleep,
    DevCommand
};

UENUM(BlueprintType)
enum class E_SkipPhase : uint8{
    None,
    FadingOut
};

UENUM(BlueprintType)
enum class E_TimerKind : uint8{
    Absolute,
    DayStart
};
```

Snowy is deliberately not a fifth E\_Season value: it is a flag on the calendar (R12 3.4).

## Step 3. Gameplay tags

Extend the existing `Time.*` root (Doc02 section 2). Tag strings never change; only the C++ variable gets the `T_` form (20.2). Match the Tag Registry, which now lists every tag below. `Time.SkipStarted` and `Time.SkipEnded` are RESOLVED (R12-IG1); the `Time.FailReason.*` tags are APPROVED by the owner (R12-IG6, 2026-10-21).

```cpp
// Public/TimeFramework/02Tags/T_TimeFramework.h
#pragma once
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_HourChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_PhaseChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_DayPassed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_SeasonChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_SleepWaitingForGroup);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_SkipAnnounced);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_SkipStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_SkipEnded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Phase_Dawn);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Phase_Day);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Phase_Dusk);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Phase_Night);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Season_Spring);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Season_Summer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Season_Fall);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_Season_Winter);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_FailReason_WindowClosed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_FailReason_NotCounted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_FailReason_InScene);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_FailReason_SkipRunning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Time_FailReason_NotAuthority);
```

```cpp
// Private/TimeFramework/02Tags/T_TimeFramework.cpp
#include "TimeFramework/02Tags/T_TimeFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Time_HourChanged, "Time.HourChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Time_PhaseChanged, "Time.PhaseChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Time_DayPassed, "Time.DayPassed");
UE_DEFINE_GAMEPLAY_TAG(T_Time_SeasonChanged, "Time.SeasonChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Time_SleepWaitingForGroup, "Time.SleepWaitingForGroup");
UE_DEFINE_GAMEPLAY_TAG(T_Time_SkipAnnounced, "Time.SkipAnnounced");
UE_DEFINE_GAMEPLAY_TAG(T_Time_SkipStarted, "Time.SkipStarted");
UE_DEFINE_GAMEPLAY_TAG(T_Time_SkipEnded, "Time.SkipEnded");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Phase_Dawn, "Time.Phase.Dawn");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Phase_Day, "Time.Phase.Day");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Phase_Dusk, "Time.Phase.Dusk");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Phase_Night, "Time.Phase.Night");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Season_Spring, "Time.Season.Spring");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Season_Summer, "Time.Season.Summer");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Season_Fall, "Time.Season.Fall");
UE_DEFINE_GAMEPLAY_TAG(T_Time_Season_Winter, "Time.Season.Winter");
UE_DEFINE_GAMEPLAY_TAG(T_Time_FailReason_WindowClosed, "Time.FailReason.WindowClosed");
UE_DEFINE_GAMEPLAY_TAG(T_Time_FailReason_NotCounted, "Time.FailReason.NotCounted");
UE_DEFINE_GAMEPLAY_TAG(T_Time_FailReason_InScene, "Time.FailReason.InScene");
UE_DEFINE_GAMEPLAY_TAG(T_Time_FailReason_SkipRunning, "Time.FailReason.SkipRunning");
UE_DEFINE_GAMEPLAY_TAG(T_Time_FailReason_NotAuthority, "Time.FailReason.NotAuthority");
```

The Time.Phase.\* and Time.Season.\* tags mirror the enums for Blueprint and UI filtering only (Doc02 section 3). Code branches on the enums. The UI turns a refusal tag into text through the reason table of Doc B17 3.14 (keys `Reason.Time.WindowClosed` and so on, Doc R10); `NotAuthority` is never shown.

## Step 4. Structs

Message payloads are small structs (Doc02 11). Members are camelCase with no `b` prefix on booleans. Every struct is written in the 20.4 layout, including the six-line ones.

```cpp
// Public/TimeFramework/04Delegates/D_TimeFramework.h
#pragma once
#include "CoreMinimal.h"

struct FS_TimerHandle;   // defined in S_TimeFramework.h, which includes this file

// Called when a scheduled timer is due. The int64 is the timer's own finish time,
// so an owner can compute its state exactly as of that moment, even during a skip.
DECLARE_DELEGATE_TwoParams(FD_TimeDue, const FS_TimerHandle&, int64);
```

```cpp
// Public/TimeFramework/01Structs/S_TimeFramework.h
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"
#include "S_TimeFramework.generated.h"

// The replicated clock: sync time, time at the sync and rate (Doc02 19.4).
USTRUCT(BlueprintType)
struct FS_TimeSyncState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int64 gameTimeAtSync = 0;

    UPROPERTY(BlueprintReadOnly)
    double serverWorldSecondsAtSync = 0.0;

    UPROPERTY(BlueprintReadOnly)
    float gameSecondsPerRealSecond = 24.0f;

    UPROPERTY(BlueprintReadOnly)
    int32 startOffsetSeconds = 25200;

    UPROPERTY(BlueprintReadOnly)
    int64 seasonStartOffset = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 skipSerial = 0;   // changes on every jump, so clients re-baseline silently
};

USTRUCT(BlueprintType)
struct FS_CalendarState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int64 daysPassed = 0;

    UPROPERTY(BlueprintReadOnly)
    E_Season season = E_Season::Spring;

    UPROPERTY(BlueprintReadOnly)
    int32 dayInSeason = 0;

    UPROPERTY(BlueprintReadOnly)
    bool snowyBlockActive = false;
};

// R12 section 5: WaitingPlayers and RequiredPlayerCount. stillNeededPlayers is R12-IG11.
USTRUCT(BlueprintType)
struct FS_SleepWaitState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TArray<TObjectPtr<APlayerState>> waitingPlayers;

    UPROPERTY(BlueprintReadOnly)
    TArray<TObjectPtr<APlayerState>> stillNeededPlayers;

    UPROPERTY(BlueprintReadOnly)
    int32 requiredPlayerCount = 0;
};

// R12 3.7: None, or FadingOut from the moment the group is complete until the jump has run.
USTRUCT(BlueprintType)
struct FS_SkipState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SkipPhase phase = E_SkipPhase::None;

    UPROPERTY(BlueprintReadOnly)
    float fadeOutSeconds = 0.0f;
};

// The Snowy draw. winterCycle says which Winter it belongs to (R13 3.5).
USTRUCT(BlueprintType)
struct FS_SnowyDraw{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame)
    bool isValid = false;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int64 winterCycle = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 startDay = 0;

    UPROPERTY(BlueprintReadOnly, SaveGame)
    int32 lengthDays = 0;
};

// Save record (Doc02 9). Derived values are not stored (R12 3.5). Every field is SaveGame, and so are
// the fields of the nested FS_SnowyDraw: the Save framework writes through SaveGameToMemory, which
// skips every property without the SaveGame flag, so an unflagged record would be saved empty.
USTRUCT(BlueprintType)
struct FS_TimeSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    int64 gameTime = 0;

    UPROPERTY(SaveGame)
    int32 startOffsetSeconds = 25200;

    UPROPERTY(SaveGame)
    int64 seasonStartOffset = 0;

    UPROPERTY(SaveGame)
    FS_SnowyDraw snowyDraw;
};

// Scheduler handle (Doc02 19.3, kind 2: created at run time, so a GUID). R12-IG2.
USTRUCT(BlueprintType)
struct FS_TimerHandle{
    GENERATED_BODY()

    UPROPERTY()
    FGuid id;
};

// Plain structs: never replicated, saved or shown to Blueprint. They carry values
// between pure functions, or live inside the subsystem on the host.
struct FS_TimeCalendarConfig{
    int32 startOffsetSeconds = 25200;
    int32 wakeSeconds = 18000;
    int32 daysPerSeason = 30;
    int64 seasonStartOffset = 0;
};

struct FS_CalendarDate{
    int64 daysPassed = 0;
    int64 cycleNumber = 0;
    E_Season season = E_Season::Spring;
    int32 dayInSeason = 0;
    int32 timeOfDaySeconds = 0;
};

struct FS_ScheduledTimer{
    FS_TimerHandle handle;
    int64 finishGameTime = 0;
    E_TimerKind kind = E_TimerKind::Absolute;
    FD_TimeDue callback;
};

struct FS_SleepRegistration{
    TWeakObjectPtr<APlayerState> player;
    FVector sleepObjectLocation = FVector::ZeroVector;
};

// Message payloads (R12 section 6).
USTRUCT(BlueprintType)
struct FS_TimeHourChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 newHour = 0;
};

USTRUCT(BlueprintType)
struct FS_TimePhaseChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_DayNightPhase newPhase = E_DayNightPhase::Day;
};

USTRUCT(BlueprintType)
struct FS_TimeDayPassedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int64 newDayCount = 0;
};

USTRUCT(BlueprintType)
struct FS_TimeSeasonChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_Season newSeason = E_Season::Spring;

    UPROPERTY(BlueprintReadOnly)
    bool snowyBlockActive = false;
};

USTRUCT(BlueprintType)
struct FS_TimeSleepWaitingMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int32 waitingCount = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 requiredCount = 0;
};

USTRUCT(BlueprintType)
struct FS_TimeSkipAnnouncedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int64 fromGameTime = 0;

    UPROPERTY(BlueprintReadOnly)
    int64 toGameTime = 0;
};

USTRUCT(BlueprintType)
struct FS_TimeSkipStartedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    float fadeOutSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct FS_TimeSkipEndedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    int64 newGameTime = 0;
};
```

If your compiler objects to the forward-declared `FS_TimerHandle` in the delegate declaration, move the `DECLARE_DELEGATE_TwoParams` line into S_TimeFramework.h directly below `FS_TimerHandle` and keep D_TimeFramework.h as an include of S_; the one-file-per-category rule matters less than a build that works, and the change is logged as R12-IG15.

## Step 5. The settings data asset

Every tuning number lives in one Primary Data Asset (Doc00 2.3 and 2.7, Doc02 19.8). Register the type `TimeSettings` with the Asset Manager and create `DA_TimeSettings_Default`.

```cpp
// Public/TimeFramework/DA_TimeSettings.h
#pragma once
#include "Engine/DataAsset.h"
#include "DA_TimeSettings.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_TimeSettings : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 realSecondsPerGameDay = 3600;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 daysPerSeason = 30;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 snowyMinDays = 5;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 hourBroadcastEveryHours = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float worldStartTimeOfDay = 7.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 wakeHour = 5;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 sleepWindowOpenHour = 21;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    int32 sleepLastStartHour = 4;

    // Unreal units are centimetres: 300 is the 3 metres of R12 3.2.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta=(Units="cm"))
    float sleepRegisterRadiusCm = 300.0f;

    // R12-IG4, RESOLVED (designer-approved 2026-10-21): 1800 s (30 minutes). 0 or less means idle detection is off.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float awayIdleSeconds = 1800.0f;

    // R12 3.7, RESOLVED (R12-IG1, designer-approved 2026-10-21): start value 2 s. Agree any later change with Doc B17.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float skipFadeOutSeconds = 2.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float clockStepRealSeconds = 1.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float sleepMonitorRealSeconds = 1.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float dawnStartHour = 5.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float dayStartHour = 7.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float duskStartHour = 18.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float nightStartHour = 20.0f;

    float gameSecondsPerRealSecond() const;
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
```

`worldStartTimeOfDay` is in hours and is the PROPOSED name R12 3.3a gives. `awayIdleSeconds` starts at 1800 seconds (R12-IG4, RESOLVED).

The automatic data check (Doc02 19.8) must fail the build on any of these:

- `realSecondsPerGameDay`, `daysPerSeason` or `snowyMinDays` is 0 or less;
- `snowyMinDays` is larger than `daysPerSeason`;
- `awayIdleSeconds` is below 0 (0 is allowed and switches idle detection off; revision 4);
- the four phase hours are not strictly rising inside one day, or `dawnStartHour` is not equal to `wakeHour`;
- `sleepWindowOpenHour` is not later than `sleepLastStartHour` plus 12, or `sleepLastStartHour` is **later than** `wakeHour` minus 1 (R12 3.2b: at least one hour must remain before 05:00; exactly one hour is allowed, so the default 4 and 5 pass);
- `skipFadeOutSeconds` is 0 or less, or the fade lasts one game hour or more: `skipFadeOutSeconds * gameSecondsPerRealSecond()` must be below 3600.

```cpp
// Private/TimeFramework/DA_TimeSettings.cpp
#include "TimeFramework/DA_TimeSettings.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

float UDA_TimeSettings::gameSecondsPerRealSecond() const{
    return 86400.0f / static_cast<float>(FMath::Max(1, realSecondsPerGameDay));
}

FPrimaryAssetId UDA_TimeSettings::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("TimeSettings"), GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDA_TimeSettings::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const TCHAR* text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(realSecondsPerGameDay <= 0 || daysPerSeason <= 0 || snowyMinDays <= 0){
        fail(TEXT("Day length, days per season and the Snowy minimum must be above 0"));
    }
    if(snowyMinDays > daysPerSeason){
        fail(TEXT("snowyMinDays is larger than daysPerSeason"));
    }
    if(awayIdleSeconds < 0.0f){
        fail(TEXT("awayIdleSeconds must be 0 (idle detection off) or more (R12-IG4)"));
    }
    const bool phasesRise = dawnStartHour < dayStartHour && dayStartHour < duskStartHour && duskStartHour < nightStartHour && nightStartHour < 24.0f;
    if(!phasesRise || FMath::RoundToInt(dawnStartHour) != wakeHour){
        fail(TEXT("Phase hours must rise inside one day and Dawn must equal the wake hour"));
    }
    if(sleepWindowOpenHour <= sleepLastStartHour + 12 || sleepLastStartHour > wakeHour - 1){
        fail(TEXT("Sleep window: open hour too early, or less than one hour left before waking"));
    }
    if(skipFadeOutSeconds <= 0.0f || skipFadeOutSeconds * gameSecondsPerRealSecond() >= 3600.0f){
        fail(TEXT("skipFadeOutSeconds must be above 0 and shorter than one game hour"));
    }
    return result;
}
#endif
```

At run time `awayIdleSeconds <= 0` is read as "idle detection off" (11.1). The default is 1800 s, so idle detection is on from the start; the tests set a short value in code (test 4) instead of waiting 30 minutes.

## Step 6. The clock math (pure functions, no world)

This is the heart of the framework and the easiest part to test. Rule 4 of Doc02 19.4 is the contract: **GameTime is game seconds since the world was created, a 64-bit whole number, never a float.** Day, time of day, season and day in season are all derived from it. All division uses a floor that is correct for negative numbers, because a world that starts before 05:00 has a negative intermediate value.

```cpp
// Public/TimeFramework/TimeMathLibrary.h
#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeMathLibrary.generated.h"

UCLASS()
class THEAWAKEN_API UTimeMathLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()
public:
    static constexpr int64 secondsPerHour = 3600;
    static constexpr int64 secondsPerDay = 86400;
    static constexpr int64 seasonSlots = 4;

    static int64 floorDiv(int64 value, int64 divisor);
    static int64 floorMod(int64 value, int64 divisor);
    static FS_CalendarDate deriveCalendar(int64 gameTime, const FS_TimeCalendarConfig& config);
    static int64 dayStartGameTime(int64 day, const FS_TimeCalendarConfig& config);
    static int64 nextWakeGameTime(int64 fromGameTime, const FS_TimeCalendarConfig& config);

    // The Snowy draw rules, kept here so they can be tested with no world (bodies in Step 9).
    static FS_SnowyDraw drawSnowyBlock(FRandomStream& stream, int32 winterLength, int32 snowyMinDays, int64 cycleNumber, int32 firstAllowedDay);
    static bool isSnowyDay(const FS_SnowyDraw& draw, const FS_CalendarDate& date);
};
```

```cpp
// Private/TimeFramework/TimeMathLibrary.cpp
#include "TimeFramework/TimeMathLibrary.h"

int64 UTimeMathLibrary::floorDiv(int64 value, int64 divisor){
    int64 quotient = value / divisor;
    if((value % divisor != 0) && ((value < 0) != (divisor < 0))){
        quotient--;
    }
    return quotient;
}

int64 UTimeMathLibrary::floorMod(int64 value, int64 divisor){
    return value - floorDiv(value, divisor) * divisor;
}

FS_CalendarDate UTimeMathLibrary::deriveCalendar(int64 gameTime, const FS_TimeCalendarConfig& config){
    FS_CalendarDate date;
    const int64 absolute = gameTime + config.startOffsetSeconds;
    const int64 wake = config.wakeSeconds;
    date.timeOfDaySeconds = static_cast<int32>(floorMod(absolute, secondsPerDay));
    // The first 05:00 after the world starts is day 1 whatever the start time (R12 3.3a).
    date.daysPassed = floorDiv(absolute - wake, secondsPerDay) - floorDiv(config.startOffsetSeconds - wake, secondsPerDay);
    const int64 cycleLength = static_cast<int64>(config.daysPerSeason) * seasonSlots;
    const int64 cycleDay = date.daysPassed + config.seasonStartOffset;
    date.cycleNumber = floorDiv(cycleDay, cycleLength);
    const int64 inCycle = floorMod(cycleDay, cycleLength);
    date.season = static_cast<E_Season>(inCycle / config.daysPerSeason);
    date.dayInSeason = static_cast<int32>(inCycle % config.daysPerSeason);
    return date;
}

int64 UTimeMathLibrary::dayStartGameTime(int64 day, const FS_TimeCalendarConfig& config){
    const int64 wake = config.wakeSeconds;
    const int64 firstDayOffset = floorDiv(config.startOffsetSeconds - wake, secondsPerDay);
    return wake + (day + firstDayOffset) * secondsPerDay - config.startOffsetSeconds;
}

int64 UTimeMathLibrary::nextWakeGameTime(int64 fromGameTime, const FS_TimeCalendarConfig& config){
    const int64 absolute = fromGameTime + config.startOffsetSeconds;
    const int64 wake = config.wakeSeconds;
    const int64 nextWake = (floorDiv(absolute - wake, secondsPerDay) + 1) * secondsPerDay + wake;
    return nextWake - config.startOffsetSeconds;
}
```

`dayStartGameTime(0)` is before the world existed; that is fine. An absolute timer for that moment is already due, and a day-start timer for day 0 fires at the next 05:00 rollover (day-start timers fire only at a rollover, Step 10).

Worked examples (use these as your first unit test, Step 15 test 1):

| Start | seasonStartOffset | gameTime | Expected |
| --- | --- | --- | --- |
| 07:00 | 0 | 0 | 07:00, daysPassed 0, Spring day 0 |
| 07:00 | 0 | 79200 (22 h) | 05:00, daysPassed 1 |
| 03:00 | 0 | 0 | 03:00, daysPassed 0 (floorDiv of a negative number) |
| 03:00 | 0 | 7200 | 05:00, daysPassed 1 |
| 07:00 | 119 | 0 | Winter, dayInSeason 29 (the "day 29 of Winter" start of R12) |
| 07:00 | 119 | 79200 | 05:00, daysPassed 1, Spring day 0, cycleNumber 1 |

Day-in-season is 0-based in code. Add 1 only where the UI shows it.

## Step 7. The replicated carrier on the GameState

**Fill the shell, do not add a component.** Open `Public/GameFrameworkClassTable/TimeCarrierComponent.h` and its `.cpp` from the Class Table guide and replace their contents with the code below. The constructor is the one the shell already had. Delete the temporary test-5 code that guide asked you to remove (`testValue`, its `BeginPlay`, `GetLifetimeReplicatedProps` and `OnRep_testValue`); the functions below replace them.

Doc02 19.1: shared world state has exactly one replicated carrier on the GameState. The subsystem is the logic; the carrier is the state. B19 3.1 puts the clock, the sleep set, the day and season, the day within the season, the Snowy flag and now the skip state in one Time carrier, and the Class Table guide already made that carrier (its amendment 6: the sleep set is part of the Time carrier, there is no Sleep carrier). Everything here uses COND\_None, because every player must see the same world clock (R12 section 7).

Four things are replicated as whole structs on purpose: a struct arrives atomically, so a client never sees a new season with an old day count. The skip state is declared **last**, so that when several properties arrive together their OnRep functions normally run in declaration order and `Time.SkipEnded` follows `Time.PhaseChanged` and `Time.DayPassed`.

```cpp
// Public/GameFrameworkClassTable/TimeCarrierComponent.h (fills the Class Table shell)
#pragma once
#include "Components/ActorComponent.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeCarrierComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UTimeCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UTimeCarrierComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;

    UPROPERTY(ReplicatedUsing=OnRep_syncState)
    FS_TimeSyncState syncState;

    UPROPERTY(ReplicatedUsing=OnRep_calendar)
    FS_CalendarState calendar;

    UPROPERTY(ReplicatedUsing=OnRep_sleepState)
    FS_SleepWaitState sleepState;

    // Declared last on purpose (R12 7).
    UPROPERTY(ReplicatedUsing=OnRep_skipState)
    FS_SkipState skipState;

    UFUNCTION()
    void OnRep_syncState(const FS_TimeSyncState& previous);

    UFUNCTION()
    void OnRep_calendar(const FS_CalendarState& previous);

    UFUNCTION()
    void OnRep_sleepState(const FS_SleepWaitState& previous);

    UFUNCTION()
    void OnRep_skipState(const FS_SkipState& previous);
};
```

```cpp
// Private/GameFrameworkClassTable/TimeCarrierComponent.cpp
#include "GameFrameworkClassTable/TimeCarrierComponent.h"
#include "TimeFramework/TimeSubsystem.h"
#include "Net/UnrealNetwork.h"

UTimeCarrierComponent::UTimeCarrierComponent(){
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = false;
}

void UTimeCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(outLifetimeProps);
    DOREPLIFETIME_CONDITION(UTimeCarrierComponent, syncState, COND_None);
    DOREPLIFETIME_CONDITION(UTimeCarrierComponent, calendar, COND_None);
    DOREPLIFETIME_CONDITION(UTimeCarrierComponent, sleepState, COND_None);
    DOREPLIFETIME_CONDITION(UTimeCarrierComponent, skipState, COND_None);
}

void UTimeCarrierComponent::BeginPlay(){
    Super::BeginPlay();
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->registerCarrier(this);
    }
}

void UTimeCarrierComponent::EndPlay(const EEndPlayReason::Type reason){
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->registerCarrier(nullptr);
    }
    Super::EndPlay(reason);
}

void UTimeCarrierComponent::OnRep_syncState(const FS_TimeSyncState& previous){
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->handleSyncReplicated(previous);
    }
}

void UTimeCarrierComponent::OnRep_calendar(const FS_CalendarState& previous){
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->handleCalendarReplicated(previous);
    }
}

void UTimeCarrierComponent::OnRep_sleepState(const FS_SleepWaitState& previous){
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->handleSleepStateReplicated();
    }
}

void UTimeCarrierComponent::OnRep_skipState(const FS_SkipState& previous){
    if(UTimeSubsystem* subsystem = UTimeSubsystem::get(this)){
        subsystem->handleSkipStateReplicated(previous);
    }
}
```

Why the carrier registers itself in BeginPlay: on a client the GameState can arrive after the subsystem has initialized, so the subsystem must not go looking for it.

**An OnRep can arrive before BeginPlay.** On a client, the first values of a replicated component are normally applied, and their OnRep functions called, before the component's BeginPlay. At that moment `registerCarrier` has not run and the subsystem has no carrier. The three handlers that read the carrier therefore check for it, remember that a change arrived early (`calendarArrivedEarly`, `sleepArrivedEarly`, `skipArrivedEarly`), and `registerCarrier` replays them (8.3). Without this guard the first OnRep on a joining client would dereference a null pointer. Confirm the order once in a PIE client; the guard is harmless either way.

**Remember:** an `OnRep_` function is not called on the host for a change the host itself made. Every place that changes carrier state on the host (Steps 8, 9, 11, 12 and 13) calls the same handler by hand.

## Step 8. UTimeSubsystem and the clock

### 8.1 The public API

This is R12 section 4 as amended (3.7, 3.8). Doc02 section 4: every function is a Command or a Query.

| Function | Kind | Summary |
| --- | --- | --- |
| getGameTime() | Query | GameTime in game seconds, 64-bit, extrapolated from the sync state (every machine) |
| getCurrentTimeOfDay() | Query | Hours 0 to 24 as a float |
| getCurrentPhase() | Query | E\_DayNightPhase |
| getDaysPassed() / getCurrentSeason() / getDayInSeason() | Query | From the replicated calendar |
| isSnowyBlockActive() | Query | True only inside the Snowy block of Winter |
| isGroupSleepSkipRunning() | Query | **Every machine.** True from the moment the group is complete until `Time.SkipEnded`, fade included. Read from the replicated skip state by Loading.Gate.SleepSkipDone (B16) and by B03 (R12 3.7) |
| getSkipRegisteredPlayers() | Query | Host. Players registered when the group completed (R12-IG8). Read by B03 |
| getRealSecondsPerGameDay() | Query | Read by B03 for its meter timer instead of loading the data asset (R12-IG8) |
| isSleepWindowOpen() | Query | 21:00:00 to 04:00:00 inclusive (R12-IG9) |
| requestSleepTimeSkip(player, sleepObjectLocation) | Command | Host. Returns an empty tag on success or a Time.FailReason.\* tag (R12-IG6, R12-IG10) |
| cancelSleepWait(player) | Command | Host. Removes the player from the waiting set (refused once the group is complete) |
| scheduleAt / scheduleAtDayStart / cancelTimer | Command | The scheduler (Step 10, R12-IG2) |
| initializeNewWorld() | Command | Host. Called once at world creation by Doc B06 (Step 13, R12-IG14) |
| getSnapshotForSave() / restoreFromSnapshot() | Query / Command | Save contract (Step 13) |

### 8.2 The header

The two plain structs that the subsystem keeps (`FS_ScheduledTimer`, `FS_SleepRegistration`) are in S\_TimeFramework.h with every other struct (Step 4), so the Public header can use them.

```cpp
// Public/TimeFramework/TimeSubsystem.h
#pragma once
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"
#include "TimeSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenTime, Log, All);

class UDA_TimeSettings;
class UTimeCarrierComponent;

UCLASS()
class THEAWAKEN_API UTimeSubsystem : public UWorldSubsystem{
    GENERATED_BODY()
public:
    static UTimeSubsystem* get(const UObject* worldContext);
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& world) override;

    void registerCarrier(UTimeCarrierComponent* newCarrier);
    void handleSyncReplicated(const FS_TimeSyncState& previous);
    void handleCalendarReplicated(const FS_CalendarState& previous);
    void handleSleepStateReplicated();
    void handleSkipStateReplicated(const FS_SkipState& previous);

    UFUNCTION(BlueprintPure)
    int64 getGameTime() const;

    UFUNCTION(BlueprintPure)
    float getCurrentTimeOfDay() const;

    UFUNCTION(BlueprintPure)
    E_DayNightPhase getCurrentPhase() const;

    UFUNCTION(BlueprintPure)
    int64 getDaysPassed() const;

    UFUNCTION(BlueprintPure)
    E_Season getCurrentSeason() const;

    UFUNCTION(BlueprintPure)
    int32 getDayInSeason() const;

    UFUNCTION(BlueprintPure)
    bool isSnowyBlockActive() const;

    UFUNCTION(BlueprintPure)
    bool isGroupSleepSkipRunning() const;

    UFUNCTION(BlueprintPure)
    bool isSleepWindowOpen() const;

    UFUNCTION(BlueprintPure)
    float getRealSecondsPerGameDay() const;

    TArray<APlayerState*> getSkipRegisteredPlayers() const;
    FGameplayTag requestSleepTimeSkip(APlayerState* player, const FVector& sleepObjectLocation);
    void cancelSleepWait(APlayerState* player);

    FS_TimerHandle scheduleAt(int64 finishGameTime, const FD_TimeDue& callback);
    FS_TimerHandle scheduleAtDayStart(int64 finishDay, const FD_TimeDue& callback);
    void cancelTimer(const FS_TimerHandle& handle);

    void initializeNewWorld();
    FS_TimeSaveRecord getSnapshotForSave() const;
    void restoreFromSnapshot(const FS_TimeSaveRecord& record);

    // Doc B22 dev commands and the debug view call these (Step 15). Non-shipping only.
    bool devSkipTo(int64 toGameTime);
    void drawDebug() const;

private:
    template<typename messageType>
    void raise(const FGameplayTag& channel, const messageType& message) const{
        UGameplayMessageSubsystem::Get(this).BroadcastMessage(channel, message);
    }

    bool isAuthority() const;
    FString roleName() const;
    double serverWorldSeconds() const;
    int64 extrapolatedGameTime() const;
    FS_TimeCalendarConfig makeCalendarConfig() const;
    E_DayNightPhase phaseForTime(int32 timeOfDaySeconds) const;
    void publishSync(int64 newGameTime, bool isJump);
    void onClockStep();
    void processTo(int64 target);
    void localWatch();

    void runRollover();
    void applyCalendar(const FS_CalendarState& next);

    FS_TimerHandle addTimer(int64 finishGameTime, E_TimerKind kind, const FD_TimeDue& callback);
    void fireTimers(int64 upTo, E_TimerKind kind);

    E_SleepCountState countStateOf(APlayerState* player) const;
    bool isSleepWindowOpenAt(int32 timeOfDaySeconds) const;
    void refreshSleepState();
    void evaluateGroupSkip();
    void onSleepMonitor();
    void clearRegistrations();
    void beginGroupSkip();
    void onSkipFadeDone();
    void executeSkip(int64 toGameTime, E_SkipKind kind);

    UPROPERTY()
    TObjectPtr<const UDA_TimeSettings> settings;

    UPROPERTY()
    TObjectPtr<UTimeCarrierComponent> carrier;

    // Server only
    int64 processedGameTime = 0;
    bool clockReady = false;   // set by initializeNewWorld or restoreFromSnapshot (R12-IG14)
    FS_SnowyDraw snowyDraw;
    FRandomStream randomStream;
    E_SkipKind skipKind = E_SkipKind::None;
    bool skipRunning = false;   // true only inside executeSkip, which runs in one frame
    bool hasPendingCalendar = false;
    FS_CalendarState pendingCalendarPrevious;
    TArray<FS_SleepRegistration> registrations;
    TArray<TWeakObjectPtr<APlayerState>> skipRegisteredPlayers;
    TArray<FS_ScheduledTimer> timers;
    FTimerHandle sleepMonitorTimer;
    FTimerHandle skipFadeTimer;

    // Every machine
    FTimerHandle clockTimer;
    int32 watchedSkipSerial = -1;
    int32 watchedHour = -1;
    E_DayNightPhase watchedPhase = E_DayNightPhase::Day;
    bool firstWatch = true;
    bool calendarArrivedEarly = false;
    bool sleepArrivedEarly = false;
    bool skipArrivedEarly = false;
};
```

`ShouldCreateSubsystem` returns false for editor-preview worlds, so the clock never runs in the level editor. The listeners for `Session.PlayerLeft` and `Combat.DamageApplied` are not in this class: R12 may not include B20 or R03 (Doc00 4.2). They live in the project glue of 11.4.

### 8.3 Startup, extrapolation and the sync state

The replicated clock is a base time plus a rate (Doc02 19.4), and every machine, the host included, reads the time by the same formula. That keeps the host and the clients identical and means the host does not replicate a value every second.

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 1)
DEFINE_LOG_CATEGORY(LogAwakenTime);

UTimeSubsystem* UTimeSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world ? world->GetSubsystem<UTimeSubsystem>() : nullptr;
}

bool UTimeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UTimeSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // Seeded here, not in initializeNewWorld: a world that is loaded from a save never
    // calls initializeNewWorld, and an unseeded FRandomStream always starts at seed 0,
    // which would give every loaded world the same Snowy draws.
    randomStream.GenerateNewSeed();
    const FPrimaryAssetId assetId(FPrimaryAssetType("TimeSettings"), FName("DA_TimeSettings_Default"));
    settings = Cast<UDA_TimeSettings>(UAssetManager::Get().GetPrimaryAssetPath(assetId).TryLoad());
    if(!settings){
        UE_LOG(LogAwakenTime, Error, TEXT("[%s] DA_TimeSettings_Default is missing. The clock cannot run."), *roleName());
    }
}

void UTimeSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(clockTimer);
        world->GetTimerManager().ClearTimer(sleepMonitorTimer);
        world->GetTimerManager().ClearTimer(skipFadeTimer);
    }
    Super::Deinitialize();
}

void UTimeSubsystem::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    if(!settings){
        return;
    }
    // The timer runs on every machine. On the host it does nothing until clockReady (onClockStep).
    world.GetTimerManager().SetTimer(clockTimer, this, &UTimeSubsystem::onClockStep, settings->clockStepRealSeconds, true);
}

void UTimeSubsystem::registerCarrier(UTimeCarrierComponent* newCarrier){
    carrier = newCarrier;
    firstWatch = true;
    if(!carrier){
        return;
    }
    // Replay what arrived before the carrier was known (7: an OnRep can run before BeginPlay).
    if(calendarArrivedEarly){
        calendarArrivedEarly = false;
        handleCalendarReplicated(FS_CalendarState());
    }
    if(sleepArrivedEarly){
        sleepArrivedEarly = false;
        handleSleepStateReplicated();
    }
    if(skipArrivedEarly){
        skipArrivedEarly = false;
        handleSkipStateReplicated(FS_SkipState());
    }
}

double UTimeSubsystem::serverWorldSeconds() const{
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world ? world->GetGameState() : nullptr;
    if(gameState){
        return gameState->GetServerWorldTimeSeconds();
    }
    return world ? world->GetTimeSeconds() : 0.0;
}

int64 UTimeSubsystem::extrapolatedGameTime() const{
    if(!carrier){
        return processedGameTime;
    }
    const FS_TimeSyncState& sync = carrier->syncState;
    const double elapsed = FMath::Max(0.0, serverWorldSeconds() - sync.serverWorldSecondsAtSync);
    return sync.gameTimeAtSync + static_cast<int64>(FMath::FloorToDouble(elapsed * sync.gameSecondsPerRealSecond));
}

FS_TimeCalendarConfig UTimeSubsystem::makeCalendarConfig() const{
    FS_TimeCalendarConfig config;
    config.wakeSeconds = settings->wakeHour * static_cast<int32>(UTimeMathLibrary::secondsPerHour);
    config.daysPerSeason = settings->daysPerSeason;
    if(carrier){
        config.startOffsetSeconds = carrier->syncState.startOffsetSeconds;
        config.seasonStartOffset = carrier->syncState.seasonStartOffset;
    }
    return config;
}

void UTimeSubsystem::publishSync(int64 newGameTime, bool isJump){
    if(!isAuthority() || !carrier){
        return;
    }
    const FS_TimeSyncState previous = carrier->syncState;
    FS_TimeSyncState sync = previous;
    sync.gameTimeAtSync = newGameTime;
    sync.serverWorldSecondsAtSync = serverWorldSeconds();
    sync.gameSecondsPerRealSecond = settings->gameSecondsPerRealSecond();
    if(isJump){
        sync.skipSerial++;
    }
    carrier->syncState = sync;
    carrier->GetOwner()->ForceNetUpdate();
    handleSyncReplicated(previous);
}

float UTimeSubsystem::getRealSecondsPerGameDay() const{
    return settings ? static_cast<float>(settings->realSecondsPerGameDay) : 3600.0f;
}
```

**The host clock does not run before the world exists (R12-IG14).** The timer starts in `OnWorldBeginPlay`, but on the host `onClockStep` and `localWatch` do nothing until `clockReady` is set by `initializeNewWorld` or `restoreFromSnapshot` (Step 13). Before that the sync state still has its defaults (host world time 0), so the clock would otherwise run ahead from a meaningless base and raise messages for a world that is not set up yet.

The clock pauses with the game for free: `GetServerWorldTimeSeconds` follows world time, which stops in a paused single-player game (only single player can pause, Doc B20 3.12). The project uses no time dilation (checked in the Framework_v2 package); if one is added, the clock will slow with it. R12 is silent on pause, so this is an assumption to confirm (R12-IG15).

### 8.4 The clock step: process boundaries, then watch

One repeating timer runs on every machine, every `clockStepRealSeconds` (1 s is 24 game seconds). On the host it also processes the boundaries that the clock crossed. This is not a per-frame tick, and nothing else subscribes to it (Doc02 section 5).

The boundaries are whole game hours. The 05:00 rollover is one of them, so a hitch that crosses several hours still runs the rollover exactly once, at the right moment, in order.

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 2)
void UTimeSubsystem::onClockStep(){
    if(isAuthority() && !clockReady){
        return;   // no world yet: wait for initializeNewWorld or restoreFromSnapshot (R12-IG14)
    }
    if(isAuthority() && !skipRunning){
        processTo(extrapolatedGameTime());
    }
    localWatch();
#if !UE_BUILD_SHIPPING
    drawDebug();
#endif
}

void UTimeSubsystem::processTo(int64 target){
    if(target <= processedGameTime){
        return;
    }
    const FS_TimeCalendarConfig config = makeCalendarConfig();
    const int64 offset = config.startOffsetSeconds;
    const int64 hour = UTimeMathLibrary::secondsPerHour;
    const int64 wakeHourOfDay = config.wakeSeconds / hour;
    int64 hourIndex = UTimeMathLibrary::floorDiv(processedGameTime + offset, hour) + 1;
    const int64 lastHourIndex = UTimeMathLibrary::floorDiv(target + offset, hour);
    for(; hourIndex <= lastHourIndex; hourIndex++){
        const int64 boundary = hourIndex * hour - offset;
        fireTimers(boundary, E_TimerKind::Absolute);
        processedGameTime = boundary;
        if(UTimeMathLibrary::floorMod(hourIndex, 24) == wakeHourOfDay){
            runRollover();
        }
    }
    fireTimers(target, E_TimerKind::Absolute);
    processedGameTime = target;
}

E_DayNightPhase UTimeSubsystem::phaseForTime(int32 timeOfDaySeconds) const{
    const float hours = static_cast<float>(timeOfDaySeconds) / 3600.0f;
    if(hours >= settings->nightStartHour || hours < settings->dawnStartHour){
        return E_DayNightPhase::Night;
    }
    if(hours >= settings->duskStartHour){
        return E_DayNightPhase::Dusk;
    }
    if(hours >= settings->dayStartHour){
        return E_DayNightPhase::Day;
    }
    return E_DayNightPhase::Dawn;
}

// Runs on every machine, from replicated state (Doc02 19.2: Local on every machine).
void UTimeSubsystem::localWatch(){
    if(!carrier || !settings){
        return;
    }
    if(isAuthority() && (!clockReady || skipRunning)){
        // The host announces nothing before the world exists, and nothing in the middle of a skip:
        // the single call at the end of executeSkip raises PhaseChanged after the calendar has moved.
        return;
    }
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(extrapolatedGameTime(), makeCalendarConfig());
    const int32 hour = date.timeOfDaySeconds / static_cast<int32>(UTimeMathLibrary::secondsPerHour);
    const E_DayNightPhase phase = phaseForTime(date.timeOfDaySeconds);
    const bool jumped = carrier->syncState.skipSerial != watchedSkipSerial;
    if(jumped || firstWatch){
        // Re-baseline silently: HourChanged is never raised for skipped hours (R12 3.6 step 6).
        watchedSkipSerial = carrier->syncState.skipSerial;
    }else if(hour != watchedHour && (hour % FMath::Max(1, settings->hourBroadcastEveryHours)) == 0){
        FS_TimeHourChangedMessage message;
        message.newHour = hour;
        raise(T_Time_HourChanged, message);
    }
    if(firstWatch || phase != watchedPhase){
        FS_TimePhaseChangedMessage message;
        message.newPhase = phase;
        raise(T_Time_PhaseChanged, message);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Phase is now %d"), *roleName(), static_cast<int32>(phase));
    }
    watchedHour = hour;
    watchedPhase = phase;
    firstWatch = false;
}

void UTimeSubsystem::handleSyncReplicated(const FS_TimeSyncState& previous){
    // A jump (skipSerial changed) is picked up by localWatch. On the host that call stays silent while
    // skipRunning is true; the call at the end of executeSkip raises PhaseChanged once, after the calendar.
    localWatch();
}

// Plain queries
int64 UTimeSubsystem::getGameTime() const{
    return extrapolatedGameTime();
}

float UTimeSubsystem::getCurrentTimeOfDay() const{
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(extrapolatedGameTime(), makeCalendarConfig());
    return static_cast<float>(date.timeOfDaySeconds) / 3600.0f;
}

E_DayNightPhase UTimeSubsystem::getCurrentPhase() const{
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(extrapolatedGameTime(), makeCalendarConfig());
    return phaseForTime(date.timeOfDaySeconds);
}
```

`getDaysPassed`, `getCurrentSeason`, `getDayInSeason` and `isSnowyBlockActive` simply return the matching field of `carrier->calendar` (or the default when there is no carrier yet).

**Known limit to document for listeners:** a boundary is processed within one clock step (at most 1 real second, 24 game seconds) after it is crossed, so a query in that window can show 05:00:10 with the old day count. Listeners must react to the messages and never compare clock values themselves to decide that a day began.

On the first watch after joining, `firstWatch` raises PhaseChanged once so a late joiner's listeners start with the right phase. That raise is APPROVED by the owner (R12-IG15, 2026-10-21; R12 is silent on late join) and costs nothing to remove.

## Step 9. Rollover, seasons and the Snowy block

The 05:00 rollover is one function, and it is the same function whether or not anyone slept (R12 3.3 and 3.6 step 5). The fixed order is: **daysPassed, then the season check including the Snowy flag, then the day-start hooks.**

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 3)
void UTimeSubsystem::runRollover(){
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(processedGameTime, makeCalendarConfig());

    // 1 and 2: the day count and the season. A new Winter makes its Snowy draw now.
    if(date.season == E_Season::Winter && date.dayInSeason == 0){
        snowyDraw = UTimeMathLibrary::drawSnowyBlock(randomStream, settings->daysPerSeason, settings->snowyMinDays, date.cycleNumber, 0);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Winter began. Snowy draw valid=%d start=%d length=%d"), *roleName(), snowyDraw.isValid, snowyDraw.startDay, snowyDraw.lengthDays);
    }
    FS_CalendarState next;
    next.daysPassed = date.daysPassed;
    next.season = date.season;
    next.dayInSeason = date.dayInSeason;
    next.snowyBlockActive = UTimeMathLibrary::isSnowyDay(snowyDraw, date);
    applyCalendar(next);

    // 3: the day-start hooks (timers set for a day, such as re-garrison, R12 3.6).
    fireTimers(processedGameTime, E_TimerKind::DayStart);
}
```

**The Snowy draw** (R12 3.4, all RESOLVED unless marked). Uniform random is APPROVED by the owner (R12-IG15, 2026-10-21), because R12 says only "random".

```cpp
// Private/TimeFramework/TimeMathLibrary.cpp (added to the file of Step 6)
FS_SnowyDraw UTimeMathLibrary::drawSnowyBlock(FRandomStream& stream, int32 winterLength, int32 snowyMinDays, int64 cycleNumber, int32 firstAllowedDay){
    FS_SnowyDraw draw;
    const int32 lastStart = winterLength - snowyMinDays;
    if(firstAllowedDay > lastStart){
        return draw;   // fewer than 5 days left: no block this Winter (R12 3.4, Index A95 UD28 b)
    }
    draw.startDay = stream.RandRange(firstAllowedDay, lastStart);
    // The longest block is whatever remains of Winter, so it always ends inside Winter.
    draw.lengthDays = stream.RandRange(snowyMinDays, winterLength - draw.startDay);
    draw.winterCycle = cycleNumber;
    draw.isValid = true;
    return draw;
}

bool UTimeMathLibrary::isSnowyDay(const FS_SnowyDraw& draw, const FS_CalendarDate& date){
    return date.season == E_Season::Winter
        && draw.isValid
        && draw.winterCycle == date.cycleNumber
        && date.dayInSeason >= draw.startDay
        && date.dayInSeason < draw.startDay + draw.lengthDays;
}
```

Both are static functions of `UTimeMathLibrary`, so test 2 can run 10,000 draws with no world; the subsystem passes its own stream and settings values.

`firstAllowedDay` is 0 when a Winter begins at a rollover, because the block may start on the first day. At world creation inside a Winter it is `dayInSeason + 1`, because the current day has already begun and "later days" is what R12 says (Step 13). Day 0 as a possible start, and a uniform start and length, are assumptions (R12 says only "a random day inside Winter"); they are logged as R12-IG15.

**Applying the calendar and raising the messages.** Time.SeasonChanged also fires when the Snowy block begins and ends, so the test compares the flag as well as the season.

```cpp
void UTimeSubsystem::applyCalendar(const FS_CalendarState& next){
    const FS_CalendarState previous = carrier->calendar;
    carrier->calendar = next;
    carrier->GetOwner()->ForceNetUpdate();
    if(skipRunning){
        // Step 6 of the protocol: raised once, after the jump.
        if(!hasPendingCalendar){
            pendingCalendarPrevious = previous;
            hasPendingCalendar = true;
        }
        return;
    }
    handleCalendarReplicated(previous);   // OnRep does not run on the host
}

void UTimeSubsystem::handleCalendarReplicated(const FS_CalendarState& previous){
    if(!carrier){
        calendarArrivedEarly = true;   // an OnRep ran before BeginPlay; registerCarrier replays it
        return;
    }
    const FS_CalendarState& current = carrier->calendar;
    if(firstWatch || previous.season != current.season || previous.snowyBlockActive != current.snowyBlockActive){
        FS_TimeSeasonChangedMessage message;
        message.newSeason = current.season;
        message.snowyBlockActive = current.snowyBlockActive;
        raise(T_Time_SeasonChanged, message);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Season is %d, snowy=%d"), *roleName(), static_cast<int32>(current.season), current.snowyBlockActive);
    }
    if(firstWatch || previous.daysPassed != current.daysPassed){
        FS_TimeDayPassedMessage message;
        message.newDayCount = current.daysPassed;
        raise(T_Time_DayPassed, message);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Day passed: %lld"), *roleName(), current.daysPassed);
    }
}
```

Crops pause in Winter and Snowy and weather reads the Snowy flag (B14, B10), but neither is R12's work: they listen to Time.SeasonChanged and read `isSnowyBlockActive()`.

## Step 10. The scheduler (APPROVED by the owner 2026-10-21, R12-IG2)

Doc02 19.4 says one scheduler wakes the owner of each long timer, and B19 gives it to UTimeSubsystem, but R12 listed no functions; R12 3.8 now lists these. This is the smallest contract that satisfies B10, B01, B08 and R14. **The scheduler is not saved.** Each owner saves its own absolute finish time and re-registers on load (Doc02 section 9).

- `scheduleAt(finishGameTime, callback)` is for a fuel, a processing job, a regrowth or an ice timer. It fires when the clock reaches the time, or during a skip if the time is at or before the skip target (R12 3.6).
- `scheduleAtDayStart(finishDay, callback)` is for a timer counted in days (re-garrison, dungeon respawn). It is stored as the 05:00 of that day but fired by the rollover, after the day count and season are updated, so a re-garrison always sees the new day.
- A callback gets the timer's own finish time. An owner that was due inside a skip computes its state as of that moment, from absolute time, never from ticks.

```cpp
// Private/TimeFramework/TimeSubsystemScheduler.cpp
FS_TimerHandle UTimeSubsystem::scheduleAt(int64 finishGameTime, const FD_TimeDue& callback){
    return addTimer(finishGameTime, E_TimerKind::Absolute, callback);
}

FS_TimerHandle UTimeSubsystem::scheduleAtDayStart(int64 finishDay, const FD_TimeDue& callback){
    return addTimer(UTimeMathLibrary::dayStartGameTime(finishDay, makeCalendarConfig()), E_TimerKind::DayStart, callback);
}

FS_TimerHandle UTimeSubsystem::addTimer(int64 finishGameTime, E_TimerKind kind, const FD_TimeDue& callback){
    FS_ScheduledTimer timer;
    timer.handle.id = FGuid::NewGuid();
    timer.finishGameTime = finishGameTime;
    timer.kind = kind;
    timer.callback = callback;
    timers.Add(timer);
    timers.StableSort([](const FS_ScheduledTimer& left, const FS_ScheduledTimer& right){
        return left.finishGameTime < right.finishGameTime;
    });
    return timer.handle;
}

void UTimeSubsystem::cancelTimer(const FS_TimerHandle& handle){
    timers.RemoveAll([&handle](const FS_ScheduledTimer& timer){
        return timer.handle.id == handle.id;
    });
}

void UTimeSubsystem::fireTimers(int64 upTo, E_TimerKind kind){
    // Collect first: a callback may schedule new timers, and those wait for the next boundary.
    TArray<FS_ScheduledTimer> due;
    for(int32 index = timers.Num() - 1; index >= 0; index--){
        if(timers[index].kind == kind && timers[index].finishGameTime <= upTo){
            due.Insert(timers[index], 0);
            timers.RemoveAt(index);
        }
    }
    for(const FS_ScheduledTimer& timer : due){
        timer.callback.ExecuteIfBound(timer.handle, timer.finishGameTime);
    }
}
```

Because `fireTimers` runs before each boundary is applied in `processTo`, a timer due at 04:59 fires before the 05:00 rollover and a timer due at 05:00:05 fires after it.

## Step 11. Group sleep: eligibility, registration, window

The sleep safety gate (range, hold, no aware hostile) belongs to Doc B11 and B18, which run it on the host and then call `requestSleepTimeSkip(player, sleepObjectLocation)`. R12 owns what happens after that: who is counted, who is registered, when the window closes, and when the skip begins (R12 3.2 and 3.7).

### 11.1 The eligibility interface (APPROVED by the owner 2026-10-21, R12-IG7)

R12 cannot include B02, R01, R11, B12 or B20 (Doc00 4.2: no hard dependency on a framework that is not guaranteed to exist). The project's PlayerState implements this one interface and forwards to those frameworks.

```cpp
// Public/TimeFramework/03Interfaces/BPI_SleepEligibility.h
#pragma once
#include "UObject/Interface.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "BPI_SleepEligibility.generated.h"

UINTERFACE(BlueprintType)
class THEAWAKEN_API UBPI_SleepEligibility : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SleepEligibility{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    E_SleepCountState getSleepCountState();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool canRegisterToSleep();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool hasAwareHostileNearby();
};
```

What the PlayerState adapter must return (all RESOLVED in R12 3.2):

| Situation | getSleepCountState | canRegisterToSleep |
| --- | --- | --- |
| Downed (E\_PlayerLifeState, B02) | Downed | not asked |
| Restrained | Restrained | not asked |
| Arriving (B02 3.6) | Arriving | not asked |
| Bagless (R01: no bag, so no save) | Bagless | not asked |
| Connected, with no input for `awayIdleSeconds` (1800 s by default; only when it is above 0) | Away | not asked |
| Dropped or left, the host holds the state (B20 3.8) | not in the player list, so never asked | not asked |
| In a dialogue (Dialogue.State.Active) or a scene | Counted, so the skip waits | false (interaction input is not read there) |
| Anyone else | Counted | true |

A dropped player is not in `GameState->PlayerArray`, so R12 never sees them and the group does not wait for them (B20 3.8). Their held state still pays the sleep cost when the skip runs; that is Doc B03's job (R12-IG8).

`hasAwareHostileNearby` forwards to `IsPlayerDetected` of Doc B12 3.22, which uses the nearby distance (30 m, data).

**Away needs an input signal (R12-IG13).** The host cannot see a client's keyboard. R11 3.5 measures idle only inside a conversation, so nothing tells the host that a player has been away from the keyboard. APPROVED by the owner (2026-10-21): the owning client sends one low-rate, unreliable call to the host (at most every 5 seconds, and only when an input action fired) and the PlayerController stores the host time of the last one. The adapter returns Away when `awayIdleSeconds > 0` and the time since that call exceeds it. With `awayIdleSeconds` at 0 (idle detection switched off) nobody is ever Away. The default is 1800 s (R12-IG4).

### 11.2 Registration

A player registers by holding the sleep interaction within `sleepRegisterRadiusCm` of a sleep object. There is no animation and nobody is held in place (R12 3.2). The function validates everything first and changes state last (Doc02 section 6). Every refusal is a tag, never a bare false.

```cpp
// Private/TimeFramework/TimeSubsystemSleep.cpp (part 1)
bool UTimeSubsystem::isSleepWindowOpenAt(int32 timeOfDaySeconds) const{
    const int32 open = settings->sleepWindowOpenHour * static_cast<int32>(UTimeMathLibrary::secondsPerHour);
    const int32 lastStart = settings->sleepLastStartHour * static_cast<int32>(UTimeMathLibrary::secondsPerHour);
    // Inclusive at both ends (R12-IG9, Doc02 19.9). The window wraps midnight.
    return timeOfDaySeconds >= open || timeOfDaySeconds <= lastStart;
}

bool UTimeSubsystem::isSleepWindowOpen() const{
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(extrapolatedGameTime(), makeCalendarConfig());
    return isSleepWindowOpenAt(date.timeOfDaySeconds);
}

E_SleepCountState UTimeSubsystem::countStateOf(APlayerState* player) const{
    if(player && player->Implements<UBPI_SleepEligibility>()){
        return IBPI_SleepEligibility::Execute_getSleepCountState(player);
    }
    return E_SleepCountState::Away;   // a player we cannot judge is never counted
}

bool UTimeSubsystem::isGroupSleepSkipRunning() const{
    return carrier && carrier->skipState.phase != E_SkipPhase::None;
}

FGameplayTag UTimeSubsystem::requestSleepTimeSkip(APlayerState* player, const FVector& sleepObjectLocation){
    if(!isAuthority() || !player){
        return T_Time_FailReason_NotAuthority;
    }
    if(isGroupSleepSkipRunning()){
        return T_Time_FailReason_SkipRunning;   // the group is complete: no new registrations (R12 3.7)
    }
    if(!isSleepWindowOpen()){
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Sleep refused: window closed"), *roleName());
        return T_Time_FailReason_WindowClosed;
    }
    if(countStateOf(player) != E_SleepCountState::Counted){
        return T_Time_FailReason_NotCounted;
    }
    if(!IBPI_SleepEligibility::Execute_canRegisterToSleep(player)){
        return T_Time_FailReason_InScene;
    }
    // All checks passed. Now change state.
    registrations.RemoveAll([player](const FS_SleepRegistration& entry){
        return entry.player.Get() == player;
    });
    FS_SleepRegistration entry;
    entry.player = player;
    entry.sleepObjectLocation = sleepObjectLocation;
    registrations.Add(entry);
    if(!GetWorld()->GetTimerManager().IsTimerActive(sleepMonitorTimer)){
        GetWorld()->GetTimerManager().SetTimer(sleepMonitorTimer, this, &UTimeSubsystem::onSleepMonitor, settings->sleepMonitorRealSeconds, true);
    }
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] Sleep registered: %s"), *roleName(), *player->GetPlayerName());
    refreshSleepState();
    evaluateGroupSkip();   // the window is checked at the moment the last counted player registers
    return FGameplayTag();
}

void UTimeSubsystem::cancelSleepWait(APlayerState* player){
    const int32 removed = registrations.RemoveAll([player](const FS_SleepRegistration& entry){
        return entry.player.Get() == player || !entry.player.IsValid();
    });
    if(removed > 0){
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Sleep cancelled"), *roleName());
        refreshSleepState();
        evaluateGroupSkip();   // someone leaving may have completed the group
    }
}
```

A single player is the same code with one counted player: registering completes the group at once, and the skip begins (B03 3.2a: in single player there is no group to wait for; the fade-out of 12 comes first).

**The window edge.** The window is inclusive, so 04:00:00 is the last accepted instant. In whole game seconds that instant is one game second wide, so a hold that completes after 04:00:00 is refused with `WindowClosed`. That is the literal reading of R12 3.2b ("the last time to start is 04:00") and of Doc02 19.9. B11's hold-start check (B18 3.6) catches most of these before the player finishes holding.

`cancelSleepWait(nullptr)` is safe: the predicate also removes registrations whose PlayerState no longer exists, which is exactly the case when a player has already left.

### 11.3 The group test and the counter

```cpp
// Private/TimeFramework/TimeSubsystemSleep.cpp (part 2)
void UTimeSubsystem::refreshSleepState(){
    if(!carrier){
        return;
    }
    FS_SleepWaitState state;
    const AGameStateBase* gameState = GetWorld()->GetGameState();
    if(registrations.Num() > 0 && gameState){
        for(APlayerState* player : gameState->PlayerArray){
            if(countStateOf(player) != E_SleepCountState::Counted){
                continue;
            }
            state.requiredPlayerCount++;
            const bool isRegistered = registrations.ContainsByPredicate([player](const FS_SleepRegistration& entry){
                return entry.player.Get() == player;
            });
            if(isRegistered){
                state.waitingPlayers.Add(player);
            }else{
                state.stillNeededPlayers.Add(player);   // R12-IG11: the names the UI shows
            }
        }
    }
    // An empty state means the counter disappears (R12 3.2b). Assign only on change,
    // so the monitor timer causes no network traffic.
    const FS_SleepWaitState& old = carrier->sleepState;
    const bool same = old.requiredPlayerCount == state.requiredPlayerCount
        && old.waitingPlayers == state.waitingPlayers
        && old.stillNeededPlayers == state.stillNeededPlayers;
    if(!same){
        carrier->sleepState = state;
        carrier->GetOwner()->ForceNetUpdate();
        handleSleepStateReplicated();   // OnRep does not run on the host
    }
}

void UTimeSubsystem::handleSleepStateReplicated(){
    if(!carrier){
        sleepArrivedEarly = true;   // an OnRep ran before BeginPlay; registerCarrier replays it
        return;
    }
    FS_TimeSleepWaitingMessage message;
    message.waitingCount = carrier->sleepState.waitingPlayers.Num();
    message.requiredCount = carrier->sleepState.requiredPlayerCount;
    raise(T_Time_SleepWaitingForGroup, message);
}

void UTimeSubsystem::evaluateGroupSkip(){
    if(isGroupSleepSkipRunning() || registrations.Num() == 0 || !isSleepWindowOpen()){
        return;
    }
    const AGameStateBase* gameState = GetWorld()->GetGameState();
    int32 counted = 0;
    for(APlayerState* player : gameState->PlayerArray){
        if(countStateOf(player) != E_SleepCountState::Counted){
            continue;
        }
        counted++;
        const bool isRegistered = registrations.ContainsByPredicate([player](const FS_SleepRegistration& entry){
            return entry.player.Get() == player;
        });
        if(!isRegistered){
            return;   // someone counted is still awake: keep waiting, no timeout, no majority
        }
    }
    if(counted > 0){
        beginGroupSkip();   // phase one of R12 3.7 (Step 12)
    }
}
```

The UI shows the counter only while `waitingCount` is above 0. When the window closes or the group completes the state becomes empty, the message carries 0, and the counter disappears with no text (R12 3.2b, 3.7).

### 11.4 The monitor, and the two neighbour messages

A registered player may move freely inside the radius. The registration is cancelled when they move farther than the radius, take damage, or an aware enemy comes within the nearby distance. A player who becomes Downed, Restrained or away also stops counting, and that can complete the group. This is a short-lived timer that exists only while someone is registered (Doc02 section 5). Once the group is complete (phase one of the skip) there are no registrations left to cancel, so none of this applies during the fade-out.

```cpp
// Private/TimeFramework/TimeSubsystemSleep.cpp (part 3)
void UTimeSubsystem::onSleepMonitor(){
    if(!isSleepWindowOpen()){
        // The window closed at 04:00: all registrations clear, no text, no skip that night.
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Sleep window closed: %d registrations cleared"), *roleName(), registrations.Num());
        clearRegistrations();
        return;
    }
    for(int32 index = registrations.Num() - 1; index >= 0; index--){
        APlayerState* player = registrations[index].player.Get();
        const APawn* pawn = player ? player->GetPawn() : nullptr;
        const bool tooFar = !pawn || FVector::Dist(pawn->GetActorLocation(), registrations[index].sleepObjectLocation) > settings->sleepRegisterRadiusCm;
        const bool stillCounted = player && countStateOf(player) == E_SleepCountState::Counted;
        const bool hostileNear = player && IBPI_SleepEligibility::Execute_hasAwareHostileNearby(player);
        if(tooFar || !stillCounted || hostileNear){
            registrations.RemoveAt(index);
            UE_LOG(LogAwakenTime, Log, TEXT("[%s] Sleep registration cancelled (tooFar=%d stillCounted=%d hostileNear=%d)"), *roleName(), tooFar, stillCounted, hostileNear);
        }
    }
    refreshSleepState();
    evaluateGroupSkip();
    if(registrations.Num() == 0){
        GetWorld()->GetTimerManager().ClearTimer(sleepMonitorTimer);
    }
}

void UTimeSubsystem::clearRegistrations(){
    registrations.Reset();
    GetWorld()->GetTimerManager().ClearTimer(sleepMonitorTimer);
    refreshSleepState();
}
```

**The listeners are project glue, not R12 code (R12-IG7).** Two more cancel triggers are messages: **Session.PlayerLeft** (Doc B20 3.6; its payload is a player identity and a reason, not a PlayerState) and **Combat.DamageApplied** (Doc R03). R12 may not include either framework's header, and a typed message listener needs the payload struct, so the listeners live in the game module, next to the PlayerState adapter of 11.1, which already depends on both. They only call `cancelSleepWait`. Use the payload struct names from the B20 and R03 guides; the names below are placeholders.

```cpp
// Game module: AwakenTimeGlue.h (not in the Time module)
UCLASS()
class THEAWAKEN_API UAwakenTimeGlue : public UWorldSubsystem{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& world) override;
    virtual void Deinitialize() override;

private:
    void onPlayerLeft(FGameplayTag channel, const FS_SessionPlayerLeftMessage& message);
    void onDamageApplied(FGameplayTag channel, const FS_DamageEvent& message);
    APlayerState* findPlayerState(const FGuid& playerIdentity) const;

    FGameplayMessageListenerHandle leftHandle;
    FGameplayMessageListenerHandle damageHandle;
};
```

```cpp
// Game module: AwakenTimeGlue.cpp
bool UAwakenTimeGlue::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world && world->IsGameWorld() && world->GetNetMode() != NM_Client;   // host only
}

void UAwakenTimeGlue::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    leftHandle = messages.RegisterListener(FGameplayTag::RequestGameplayTag(FName("Session.PlayerLeft")), this, &UAwakenTimeGlue::onPlayerLeft);
    damageHandle = messages.RegisterListener(FGameplayTag::RequestGameplayTag(FName("Combat.DamageApplied")), this, &UAwakenTimeGlue::onDamageApplied);
}

void UAwakenTimeGlue::Deinitialize(){
    leftHandle.Unregister();
    damageHandle.Unregister();
    Super::Deinitialize();
}

void UAwakenTimeGlue::onPlayerLeft(FGameplayTag channel, const FS_SessionPlayerLeftMessage& message){
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        // By now the PlayerState may be gone. cancelSleepWait also drops dead entries, so null is fine.
        time->cancelSleepWait(findPlayerState(message.playerIdentity));
    }
}

void UAwakenTimeGlue::onDamageApplied(FGameplayTag channel, const FS_DamageEvent& message){
    const APawn* pawn = Cast<APawn>(message.victim);   // field names follow R03's damage event; adjust
    if(pawn && pawn->GetPlayerState() && message.amount > 0.0f){
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelSleepWait(pawn->GetPlayerState());
        }
    }
}
```

Registrations are never saved and are cleared when the session ends, which includes a host handover (that is a save and a restart, Doc B20 3.10). They live only in this array, so a new host starts empty.

## Step 12. The time-skip protocol (R12 3.6 and 3.7)

This is the most important function in the framework. It runs on the host once per group skip, not once per player. In this revision the group skip has **two phases** (R12 3.7): phase one starts the moment the last counted player registers and gives every machine time to fade the screen; phase two runs the six steps of R12 3.6 in one frame. The same `executeSkip` serves a dev command (Step 15), which counts as a skip but has no fade, no skip state and no sleep cost.

| Phase | What the code does |
| --- | --- |
| One: the group is complete (`beginGroupSkip`) | The window was checked just now (3.6 step 1). Fix the registered players, clear the registrations and the monitor, empty the counter, set the skip state to FadingOut and raise `Time.SkipStarted` on every machine (payload: the fade length). Start the fade timer. The clock keeps running; new requests are refused with SkipRunning; nothing can cancel the skip |
| Between | The clients fade out (Doc B17). Nothing else changes. A guest who is joining waits on the loading cover (Doc B16) |
| Two: the jump (`onSkipFadeDone`, then `executeSkip`) | The six steps below, in one host frame. Then the skip state returns to None and `Time.SkipEnded` is raised on every machine |

| R12 step | What `executeSkip` does |
| --- | --- |
| 1. Validate | Done in phase one: the window was checked and every counted player is registered |
| 2. Announce | Raise Time.SkipAnnounced(from, to), host only |
| 3. Catch up | Every listener runs its AdvanceTo from that message, synchronously; then the scheduler fires timers due at or before the target |
| 4. Jump | Set the clock to the target; GameTime stays a 64-bit whole number. The host's `localWatch` is silent while `skipRunning` is true, so nothing is raised yet |
| 5. Rollover | Run the 05:00 rollover (Step 9): daysPassed, season and Snowy, day-start hooks |
| 6. Messages | HourChanged is not raised. SeasonChanged and DayPassed are raised first, then PhaseChanged once, then (phase two ends) SkipEnded |

```cpp
// Private/TimeFramework/TimeSubsystemSleep.cpp (part 4)
void UTimeSubsystem::beginGroupSkip(){
    // Phase one (R12 3.7). The caller (evaluateGroupSkip) has checked the window and the group.
    skipRegisteredPlayers.Reset();
    for(const FS_SleepRegistration& entry : registrations){
        skipRegisteredPlayers.Add(entry.player);
    }
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] Group complete: %d registered, fade-out %.1f s"), *roleName(), skipRegisteredPlayers.Num(), settings->skipFadeOutSeconds);
    clearRegistrations();   // empties the counter and stops the monitor

    const FS_SkipState previous = carrier->skipState;
    FS_SkipState next;
    next.phase = E_SkipPhase::FadingOut;
    next.fadeOutSeconds = settings->skipFadeOutSeconds;
    carrier->skipState = next;
    carrier->GetOwner()->ForceNetUpdate();
    handleSkipStateReplicated(previous);   // OnRep does not run on the host: raises Time.SkipStarted

    GetWorld()->GetTimerManager().SetTimer(skipFadeTimer, this, &UTimeSubsystem::onSkipFadeDone, settings->skipFadeOutSeconds, false);
}

void UTimeSubsystem::onSkipFadeDone(){
    // Phase two (R12 3.7). The clock kept running during the fade.
    processTo(extrapolatedGameTime());   // flush any boundary the last clock step has not processed
    const int64 toGameTime = UTimeMathLibrary::nextWakeGameTime(processedGameTime, makeCalendarConfig());
    executeSkip(toGameTime, E_SkipKind::GroupSleep);
    skipRegisteredPlayers.Reset();

    const FS_SkipState previous = carrier->skipState;
    carrier->skipState = FS_SkipState();   // None: isGroupSleepSkipRunning is false from here
    carrier->GetOwner()->ForceNetUpdate();
    handleSkipStateReplicated(previous);   // raises Time.SkipEnded, after PhaseChanged and DayPassed
}

void UTimeSubsystem::executeSkip(int64 toGameTime, E_SkipKind kind){
    skipKind = kind;
    skipRunning = true;
    const int64 fromGameTime = processedGameTime;
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] Skip begins: %lld to %lld"), *roleName(), fromGameTime, toGameTime);

    // Step 2 and 3: the announcement. Gameplay Messages are delivered synchronously, so every
    // listener's AdvanceTo has finished when raise returns. For a group sleep,
    // isGroupSleepSkipRunning() is already true (the skip state is FadingOut).
    FS_TimeSkipAnnouncedMessage announced;
    announced.fromGameTime = fromGameTime;
    announced.toGameTime = toGameTime;
    raise(T_Time_SkipAnnounced, announced);
    fireTimers(toGameTime, E_TimerKind::Absolute);   // due at or before the target counts as due (A106, S3-F25)

    // Step 4: the jump. skipSerial changes. On the host localWatch returns at once while
    // skipRunning is true, so PhaseChanged is NOT raised here, before the calendar has moved.
    publishSync(toGameTime, true);

    // Step 5: the rollover, once for every 05:00 inside the span (one for a sleep).
    const FS_TimeCalendarConfig config = makeCalendarConfig();
    for(int64 wake = UTimeMathLibrary::nextWakeGameTime(fromGameTime, config); wake <= toGameTime; wake = UTimeMathLibrary::nextWakeGameTime(wake, config)){
        processedGameTime = wake;
        runRollover();
    }
    processedGameTime = toGameTime;

    // Step 6: messages, once, in the right order: the calendar first, then the phase.
    skipRunning = false;
    skipKind = E_SkipKind::None;
    if(hasPendingCalendar){
        hasPendingCalendar = false;
        handleCalendarReplicated(pendingCalendarPrevious);
    }
    localWatch();   // re-baselines the jump silently, raises PhaseChanged once; no HourChanged for skipped hours
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] Skip ends at %lld"), *roleName(), toGameTime);
}

TArray<APlayerState*> UTimeSubsystem::getSkipRegisteredPlayers() const{
    TArray<APlayerState*> result;
    for(const TWeakObjectPtr<APlayerState>& player : skipRegisteredPlayers){
        if(player.IsValid()){
            result.Add(player.Get());
        }
    }
    return result;
}

void UTimeSubsystem::handleSkipStateReplicated(const FS_SkipState& previous){
    if(!carrier){
        skipArrivedEarly = true;   // an OnRep ran before BeginPlay; registerCarrier replays it
        return;
    }
    const FS_SkipState& current = carrier->skipState;
    if(previous.phase == E_SkipPhase::None && current.phase == E_SkipPhase::FadingOut){
        FS_TimeSkipStartedMessage message;
        message.fadeOutSeconds = current.fadeOutSeconds;
        raise(T_Time_SkipStarted, message);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Skip started: fade-out %.1f s"), *roleName(), current.fadeOutSeconds);
    }else if(previous.phase == E_SkipPhase::FadingOut && current.phase == E_SkipPhase::None){
        FS_TimeSkipEndedMessage message;
        message.newGameTime = extrapolatedGameTime();
        raise(T_Time_SkipEnded, message);
        UE_LOG(LogAwakenTime, Log, TEXT("[%s] Skip ended at %lld"), *roleName(), message.newGameTime);
    }
}
```

**Why the host stays silent during step 4.** In revision 1 `publishSync` called `localWatch`, which raised `PhaseChanged` before step 5 had moved the calendar, so a listener on the host read yesterday's `daysPassed` (R14 reads it on that message). `localWatch` now returns at once on the host while `skipRunning` is true, and the single call at the end of `executeSkip` raises the phase after the calendar. On a client all replicated values arrive before any OnRep runs, so a client already sees a consistent calendar.

**What the fade means for the clock.** The jump goes to the next 05:00 after the moment the fade ends, not after the moment the group completed. Because the window closes at 04:00 and the fade is shorter than one game hour (the data check of Step 5), the target is always the 05:00 of the same night.

**What each neighbour does in its AdvanceTo** (from R12 3.6; the owner implements it, R12 only announces):

| Owner | During the skip |
| --- | --- |
| B03 Survival | No meter ticks for the skipped hours. If `isGroupSleepSkipRunning()`: apply the fixed Hunger/Thirst cost once to every player except Restrained and Arriving (away and Downed pay it, and so does the held state of a player who dropped, Doc B20 3.8); reset Fatigue and apply wake regeneration only to `getSkipRegisteredPlayers()`. Timed effects and blood are frozen. A dev skip charges nothing. B03 reads the day length from `getRealSecondsPerGameDay()` |
| B01 Lights, B10 jobs, B08 trees | Recompute from absolute timestamps. Use the scheduler for finish times. A job whose fuel runs out inside the skip pauses at that moment and keeps its progress |
| B14 Weather | Advance across the span from its own schedule, in order, once |
| R14 Spawn, B12 AI | Day-based timers fire at the rollover. Friendly NPC respawn counts one sleep when `isGroupSleepSkipRunning()`. AI does not run during the skip; wildlife is rebuilt for the new phase from the one PhaseChanged |
| B17 UI | Fades out on `Time.SkipStarted` over the seconds in its payload, so the screen is dark when the jump happens; fades in on `Time.SkipEnded` |
| B21 Environment | Snaps to the new target while the screen is dark (it reads the new time after the jump); no per-frame work |
| B16 Loading | Gate `Loading.Gate.SleepSkipDone` is open when `isGroupSleepSkipRunning()` is false, read on the guest's own machine |

## Step 13. World creation, save and restore

### 13.1 A new world

Doc B06 3.4 step 6 now calls this on the host for StartNewGame, and for Continue on a never-saved slot, before the first player spawns (R12-IG14). The season start is drawn once here and never again (R12 Q1 to Q21). Two dev switches (non-shipping) fix the draw for tests and for the `WinterNight` command of Step 15: `Awaken.Time.Seed` (0 means a random seed) and `Awaken.Time.StartSeasonOffset` (-1 means draw it).

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 4)
#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> cvarTimeSeed(TEXT("Awaken.Time.Seed"), 0, TEXT("Fixed seed for new worlds and Snowy draws. 0 draws a random seed."));
static TAutoConsoleVariable<int32> cvarTimeStartSeasonOffset(TEXT("Awaken.Time.StartSeasonOffset"), -1, TEXT("Fixed seasonStartOffset for new worlds. -1 draws it."));
#endif

void UTimeSubsystem::initializeNewWorld(){
    if(!isAuthority() || !carrier || !settings){
        return;
    }
#if !UE_BUILD_SHIPPING
    if(cvarTimeSeed.GetValueOnGameThread() != 0){
        randomStream.Initialize(cvarTimeSeed.GetValueOnGameThread());
    }
#endif
    const int32 cycleLength = settings->daysPerSeason * static_cast<int32>(UTimeMathLibrary::seasonSlots);
    int64 seasonOffset = randomStream.RandRange(0, cycleLength - 1);
#if !UE_BUILD_SHIPPING
    if(cvarTimeStartSeasonOffset.GetValueOnGameThread() >= 0){
        seasonOffset = cvarTimeStartSeasonOffset.GetValueOnGameThread() % cycleLength;
    }
#endif
    const FS_CalendarState previousCalendar = carrier->calendar;
    FS_TimeSyncState sync;
    sync.startOffsetSeconds = FMath::RoundToInt(settings->worldStartTimeOfDay * 3600.0f);   // 07:00
    sync.seasonStartOffset = seasonOffset;
    sync.gameSecondsPerRealSecond = settings->gameSecondsPerRealSecond();
    sync.gameTimeAtSync = 0;
    sync.serverWorldSecondsAtSync = serverWorldSeconds();
    carrier->syncState = sync;
    processedGameTime = 0;

    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(0, makeCalendarConfig());
    snowyDraw = FS_SnowyDraw();
    if(date.season == E_Season::Winter){
        // Later days only, and only if 5 days still fit (R12 3.4, A95 UD28 b).
        snowyDraw = UTimeMathLibrary::drawSnowyBlock(randomStream, settings->daysPerSeason, settings->snowyMinDays, date.cycleNumber, date.dayInSeason + 1);
    }
    FS_CalendarState calendar;
    calendar.daysPassed = date.daysPassed;   // 0
    calendar.season = date.season;
    calendar.dayInSeason = date.dayInSeason;
    calendar.snowyBlockActive = UTimeMathLibrary::isSnowyDay(snowyDraw, date);   // false: the current day cannot start a block
    carrier->calendar = calendar;
    carrier->skipState = FS_SkipState();
    clockReady = true;   // the host clock may run from here
    firstWatch = true;
    carrier->GetOwner()->ForceNetUpdate();
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] New world: seasonStartOffset=%lld season=%d day=%d snowyValid=%d"), *roleName(), sync.seasonStartOffset, static_cast<int32>(date.season), date.dayInSeason, snowyDraw.isValid);

    // OnRep does not run on the host. Raise what listeners need once: SeasonChanged and DayPassed
    // from the calendar (firstWatch is still true), then PhaseChanged from localWatch.
    handleCalendarReplicated(previousCalendar);
    localWatch();
}
```

World creation also sets the weather to clear and the meters to full or healthy (R12 3.3a); those belong to B14, B03 and R08, which each read their own start values.

### 13.2 The save contract

R13 3.7 gives every stateful framework a snapshot provider. Doc02 section 9: `getSnapshotForSave()` is a Query and `restoreFromSnapshot()` is a Command, using an FS\_ record, and frameworks never write files. **Derived values are not stored (R12-IG12):** the record holds `gameTime`, the start offset, `seasonStartOffset` and the Snowy draw. Time of day, daysPassed, season and day in season are recomputed on load. R13's table row now says the same.

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 5)
FS_TimeSaveRecord UTimeSubsystem::getSnapshotForSave() const{
    FS_TimeSaveRecord record;
    record.gameTime = processedGameTime;   // matches the calendar and the Snowy draw
    if(carrier){
        record.startOffsetSeconds = carrier->syncState.startOffsetSeconds;
        record.seasonStartOffset = carrier->syncState.seasonStartOffset;
    }
    record.snowyDraw = snowyDraw;
    return record;
}

void UTimeSubsystem::restoreFromSnapshot(const FS_TimeSaveRecord& record){
    if(!isAuthority() || !carrier || !settings){
        return;
    }
    if(record.version > 1){
        UE_LOG(LogAwakenTime, Error, TEXT("[%s] Time save version %d is newer than this build"), *roleName(), record.version);
        return;
    }
    GetWorld()->GetTimerManager().ClearTimer(skipFadeTimer);   // a restore ends any skip in progress
    skipRegisteredPlayers.Reset();
    clearRegistrations();   // registrations are never saved
    timers.Reset();          // owners re-register from their own saved finish times, after this step
    snowyDraw = record.snowyDraw;

    const FS_CalendarState previousCalendar = carrier->calendar;
    FS_TimeSyncState sync = carrier->syncState;
    sync.startOffsetSeconds = record.startOffsetSeconds;
    sync.seasonStartOffset = record.seasonStartOffset;
    sync.gameTimeAtSync = record.gameTime;
    sync.serverWorldSecondsAtSync = serverWorldSeconds();
    sync.gameSecondsPerRealSecond = settings->gameSecondsPerRealSecond();
    sync.skipSerial++;
    carrier->syncState = sync;
    processedGameTime = record.gameTime;

    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(record.gameTime, makeCalendarConfig());
    FS_CalendarState calendar;
    calendar.daysPassed = date.daysPassed;
    calendar.season = date.season;
    calendar.dayInSeason = date.dayInSeason;
    calendar.snowyBlockActive = UTimeMathLibrary::isSnowyDay(snowyDraw, date);
    carrier->calendar = calendar;
    const FS_SkipState previousSkip = carrier->skipState;
    carrier->skipState = FS_SkipState();
    clockReady = true;
    firstWatch = true;
    carrier->GetOwner()->ForceNetUpdate();
    UE_LOG(LogAwakenTime, Log, TEXT("[%s] Time restored: gameTime=%lld day=%lld"), *roleName(), record.gameTime, date.daysPassed);

    handleCalendarReplicated(previousCalendar);   // SeasonChanged and DayPassed once (firstWatch is true)
    handleSkipStateReplicated(previousSkip);       // SkipEnded if a fade was running
    localWatch();                                  // PhaseChanged once
}
```

The random stream is **not** touched here. It was seeded in `Initialize` (8.3), so a loaded world makes fresh draws for the Winters that come after the load, and not the seed-0 sequence. The Snowy draw of the Winter that is running at save time is part of the record and is restored as saved (R12 3.4, S3-F07). If the owner wants the same later Winters after every reload of one save, save the stream seed in `FS_TimeSaveRecord` (version 2); that is logged as R12-IG15.

Wire the participant the way your Save guide (v5) does: a small component on the GameState that extends `USaveParticipantComponent`, registers itself on the host in its `BeginPlay`, and wraps the record in an `FInstancedStruct`. `UTimeSubsystem` does **not** implement the interface itself (revision 1 said it did; that does not match the Save guide). R13 3.7 names the interface `UBPI_SaveParticipant` / `IBPI_SaveParticipant` (Doc02 20.2), which is what the Save guide already uses. The example in the Save guide's Step 13 stores only `gameTimeSeconds` and `seasonStartOffset`; it is illustrative, and the record of Step 4 replaces it, because the Snowy draw and the start offset must be saved too.

```cpp
// Public/TimeFramework/TimeSaveParticipant.h
#pragma once
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "TimeSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UTimeSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UTimeSaveParticipant(){
        saveKey = TEXT("Time");   // never rename after release (Doc02 19.3)
        scope = E_SaveScope::World;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

```cpp
// Private/TimeFramework/TimeSaveParticipant.cpp
bool UTimeSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!time){
        return false;   // nothing new to say: Save keeps the previous record
    }
    snapshot = FInstancedStruct::Make(time->getSnapshotForSave());
    return true;
}

bool UTimeSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_TimeSaveRecord* record = snapshot.GetPtr<FS_TimeSaveRecord>();
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!record || !time){
        return false;
    }
    time->restoreFromSnapshot(*record);   // first simulation step: every later timer reads this clock
    return true;
}
```

Create it as a default subobject of the GameState next to the carriers, as the Class Table guide does for them (it exists on every machine but registers only on the host). `getSnapshotForSave` is a Query and must not change anything; `restoreFromSnapshot` is a Command and must not trigger a save. Version 1 has no migration step. Restore order (Doc B06, World restore row 3): Time is first of the simulation systems, so every later timer is evaluated against the clock that was just restored.

Two rules from the neighbours that you do not implement, but must not break: a save requested during a skip waits in the save queue (R13 3.11, Index A110), and nothing here saves as a side effect of sleeping (R12 3.2, B06 3.8).

## Step 14. Remaining helpers and wiring the neighbours

### 14.1 Helpers the code above calls

```cpp
// Private/TimeFramework/TimeSubsystem.cpp (part 6)
bool UTimeSubsystem::isAuthority() const{
    const UWorld* world = GetWorld();
    return world && world->GetNetMode() != NM_Client;
}

FString UTimeSubsystem::roleName() const{
    const UWorld* world = GetWorld();
    if(!world){
        return TEXT("Offline");
    }
    if(world->GetNetMode() == NM_Client){
        return TEXT("Client");
    }
    if(world->GetNetMode() == NM_Standalone){
        return TEXT("Offline");
    }
    return TEXT("Host");
}

int64 UTimeSubsystem::getDaysPassed() const{
    return carrier ? carrier->calendar.daysPassed : 0;
}

E_Season UTimeSubsystem::getCurrentSeason() const{
    return carrier ? carrier->calendar.season : E_Season::Spring;
}

int32 UTimeSubsystem::getDayInSeason() const{
    return carrier ? carrier->calendar.dayInSeason : 0;
}

bool UTimeSubsystem::isSnowyBlockActive() const{
    return carrier ? carrier->calendar.snowyBlockActive : false;
}
```

`Deinitialize` is in 8.3, `isGroupSleepSkipRunning` is in 11.2, and `getRealSecondsPerGameDay` is in 8.3.

### 14.2 Start-up order

Doc B19 section 4: the GameState carriers exist first, then the host restores them (B06 World restore, Time is row 3), then the GameMode runs the Player restore for each player. For a new world, B06 3.4 step 6 calls `initializeNewWorld()` at the same point (R12-IG14). With the Class Table guide's amendment 2 the order for a new game is: `initializeNewWorld()`, then B06 calls `onWorldRestoreFinished` on the GameMode, and only then does the GameMode release the held starting players. Time must come first, so the first player never spawns into a clock that is not running. **The host clock does not run until one of the two has been called** (8.3). Do not start any sleep or skip work before the restore has finished (Loading.Gate.SaveRestored).

### 14.3 What each neighbour does with R12

The Framework_v2 documents named below were amended together with this guide. Where a row says "amended", the document now says what the row says.

| Neighbour | Uses | How |
| --- | --- | --- |
| B03 Survival (amended) | `getRealSecondsPerGameDay()`, the skip | Reads the day length from the query for its meter timer (no tick broadcast exists). Handles the skip from Time.SkipAnnounced, using `isGroupSleepSkipRunning()` and `getSkipRegisteredPlayers()` (table in Step 12). The sleep interaction only registers; it does not call Survival Tick itself |
| B06 Flow (amended) | `initializeNewWorld()`, the save participant | Calls it for StartNewGame and for Continue on a never-saved slot; restores Time first among the simulation systems |
| B21 Environment manager | getCurrentTimeOfDay, Time.PhaseChanged | Reads the time locally for sun and moon (a curve asset maps time to angle and light). Never calls R12 "up" into presentation (Doc00 4.3). Needs no change: it already snaps while the sleep fade (B17) is dark |
| B12 AI | getCurrentPhase, PhaseChanged | Nocturnal and diurnal capability checks read the phase bucket, not the hour. B12 also provides `IsPlayerDetected` for the PlayerState adapter (11.1) |
| R14 Spawn | DayPassed, PhaseChanged, scheduleAtDayStart | Population and archetype tables read daysPassed. Re-garrison and dungeon respawn use day-start timers. Friendly NPC respawn counts one sleep when `isGroupSleepSkipRunning()` |
| B10, B01, B08 | scheduleAt, SkipAnnounced | Absolute finish times; one scheduler; no per-component tick broadcast (Doc02 19.4 and the open note in Index A71). Crops count only Spring, Summer and Fall days, through the rollover |
| B14 Weather | SeasonChanged, isSnowyBlockActive, SkipAnnounced | Season weights and the Snowy block pick weather; advances across the skipped span from its own schedule |
| B11 Sleep interaction (amended) | `requestSleepTimeSkip` | After the hold completes and the safety gate passes, call it with the player and the sleep object location; map the returned Time.FailReason.\* tag to a reason text (Doc R10 and B17 reason table). B18 needs no change |
| B16 Loading (amended) | `isGroupSleepSkipRunning` | Loading.Gate.SleepSkipDone is open when it returns false. It reads the replicated skip state, so the guest reads it on its own machine |
| B17 UI (amended) | Time.SkipStarted, Time.SkipEnded, Time.SleepWaitingForGroup | Fades out over the seconds in `Time.SkipStarted`, fades in on `Time.SkipEnded`. Shows n of N from the sleep message and the names from `carrier->sleepState.stillNeededPlayers`; hides the counter at 0 |
| B20 Session | Session.PlayerLeft | Cleanup trigger, heard by the project glue (11.4). B20 needs no change: it already asks for the SleepSkipDone gate. A host handover is a save and a restart, so it starts with no registrations |
| B19 Class table (amended) and the Class Table guide | The Time carrier, the subsystem | UTimeSubsystem also exists on every machine; the carrier also holds the skip state. In the Class Table guide, move `UTimeSubsystem` from the host-only list (Step 8b) to the every-machine list (8c); it derives `UWorldSubsystem` directly, not `UAwakenServerWorldSubsystem`. A patched copy of that guide is provided |
| R13 Save (amended), R10 (amended) | Save participant; reason keys | R13 names the interface `UBPI_SaveParticipant` and lists the saved Time values only. R10 lists the keys for the four sleep refusals |
| Tag Registry (amended) | New tags | Time.SkipStarted, Time.SkipEnded, Time.FailReason.\*; the DayPassed naming gap is closed |

All player-facing text is a text key or derived from a stable id, never a sentence (Doc R10 3.3 and 3.9, ripple edit A89). R12 owns no player-facing text; the FailReason tags are the only thing the UI maps to keys (`Reason.Time.WindowClosed`, `NotCounted`, `InScene`, `SkipRunning`).

## Unresolved: confirm these with the designer

Revision 4: nothing here needs a designer answer any more. R12-IG1 and R12-IG4 are RESOLVED (designer-approved 2026-10-21). The owner approved every other item on 2026-10-21 ("approve them for now"). What is left is paperwork: move the entries from Part B to Part 0 of the Unresolved Index with Doc R12 as the originating document (Doc00 7.3), and change PROPOSED to RESOLVED in Doc R12 itself. The Index file was not part of the package, so the entries are in `TheAwaken_UnresolvedIndex_R12_entries.md`. Because these were approved "for now", a later change of mind is still cheap for data values and small rules, and costly for the interfaces (IG2, IG7, IG8, IG10, IG11, IG12, IG14) once B03, B11, B16, B17 or R14 are built against them.

- **R12-IG1** RESOLVED: the fade-out phase, the replicated skip state and `skipFadeOutSeconds` = 2 s. Dependent docs: B03, B16, B17, B21.
- **R12-IG3** phase hours (Dawn 05:00, Day 07:00, Dusk 18:00, Night 20:00).
- **R12-IG4** RESOLVED: `awayIdleSeconds` is 1800 s.
- **R12-IG9** whether 04:00:00 itself is inside the sleep window (this guide says yes).
- **R12-IG13** the input heartbeat that lets the host know a player is away from the keyboard.
- **R12-IG15** the smaller assumptions: the Snowy block may start on day 0 of Winter, and its start and length are uniform random (R12 says only "random"); the clock stops while a single-player game is paused; a late joiner gets one fresh PhaseChanged, SeasonChanged and DayPassed on first sync; after a reload the Snowy draw of the running Winter is restored from the save, and only the later Winters get fresh draws (save the seed in record version 2 if the owner wants the same later Winters on every reload); the forward-declared `FS_TimerHandle` of Step 4 may need the fallback described there; the payload struct names in the glue of 11.4 follow the B20 and R03 guides.

## Step 15. Dev Tools and Testing

This is the closing section Doc B22 3.10 requires. It holds six parts: Commands, Debug view, Log category, Automated tests, Two-player check, and Done when.

### 15.1 Commands

They are registered by this framework's cheat extension (non-shipping only), routed by Doc B22 3.3, and run on the host. They obey the B22 rules: time only moves forward, an accepted command counts as a time skip (no meter ticks, kind `DevCommand`, no fade, no skip state), and no time command charges the sleep cost or writes a save. B22 3.4 lets each owner add commands, so `WinterNight` and the two switches below need no change in B22.

| Command | What it does |
| --- | --- |
| Awaken.Time.Set HH:MM | Skips to the next time of day that matches (it may cross midnight and 05:00). Calls `devSkipTo` |
| Awaken.Time.SkipToMorning | Skips to the next 05:00 through the same protocol as a real sleep, with no sleep and no fade |
| Awaken.Time.SetDay N | Skips to the 05:00 that starts day N. Refused with a log line if N is not later than today |
| Awaken.Time.SetSeason name \[snowy\] | Skips to the first day of the next Spring, Summer, Fall or Winter (naming the current season skips a whole year, so it is never "earlier"). With `snowy`: Winter only, skips to the first day of that Winter's Snowy block, and is refused if that Winter has no block |
| Awaken.Time.WinterNight | **The situation most likely to break.** Runs `SetSeason winter snowy`, then `Set 21:00`. It needs a Winter that still has a Snowy block, so create the test world first with `Awaken.Time.StartSeasonOffset 95` (Winter day 5; a block can start on day 6 to 25). Refused with a logged reason if there is no block. It exercises the rollover, the Snowy flag, the sleep window and weather in one go |
| Awaken.Time.SimulateRegister playerIdx | Registers the Nth test player as if they held the sleep interaction at their own position. Lets one machine test the counter, the fade and the skip. Combined with `Awaken.Time.SimulateRegister` for every player it runs the full two-phase group skip, which dev skips deliberately do not |
| Awaken.Time.Seed N, Awaken.Time.StartSeasonOffset N | Console variables read when a new world is created (13.1). `Seed 0` is a random seed; `StartSeasonOffset -1` draws the offset. They make tests 2 and 5 and `WinterNight` repeatable (B22 asks for a fixed-seed switch) |

A refusal prints the same reason tag the UI would use (Time.FailReason.\*) to LogAwakenTime. A backward move, or a move while a group skip is running, is refused with a log line and changes nothing:

```cpp
bool UTimeSubsystem::devSkipTo(int64 toGameTime){
    if(!isAuthority() || !clockReady){
        return false;
    }
    if(isGroupSleepSkipRunning()){
        UE_LOG(LogAwakenTime, Warning, TEXT("[%s] Dev time move refused: %s"), *roleName(), *T_Time_FailReason_SkipRunning.GetTag().ToString());
        return false;
    }
    const int64 now = extrapolatedGameTime();
    if(toGameTime <= now){
        UE_LOG(LogAwakenTime, Warning, TEXT("[%s] Dev time move refused: %lld is not after %lld"), *roleName(), toGameTime, now);
        return false;
    }
    processTo(now);
    executeSkip(toGameTime, E_SkipKind::DevCommand);
    return true;
}
```

### 15.2 Debug view

`Awaken.Debug.Time 0 or 1` draws locally and never replicates (B22 3.5). It shows: the machine role; GameTime; day; season and day in season; the Snowy flag with the draw (start and length, host only); the skip state; the sleep set as n of N with the names still needed; and the next five scheduled timers with their finish time and kind (host only). Timers and the draw exist only on the host, so on a client the view says that instead of asking the server.

The lines are drawn once per clock step, so each must stay on screen slightly longer than a step. A duration of 0 shows a message for one frame only, which would make the view flicker. In Play In Editor all windows share one set of on-screen message keys, so the host and the client use different key ranges (1000 and 2000); with one range, whichever machine draws last overwrites the other and the two windows look identical.

```cpp
#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> cvarDebugTime(TEXT("Awaken.Debug.Time"), 0, TEXT("Draw the Time framework state."), ECVF_Default);

void UTimeSubsystem::drawDebug() const{
    if(cvarDebugTime.GetValueOnGameThread() == 0 || !GEngine || !settings || !carrier){
        return;
    }
    const float lifetime = settings->clockStepRealSeconds + 0.25f;
    // On-screen messages are shared by every Play In Editor window, so host and client use different keys and both lines stay visible.
    const int32 keyBase = isAuthority() ? 1000 : 2000;
    const FS_CalendarDate date = UTimeMathLibrary::deriveCalendar(extrapolatedGameTime(), makeCalendarConfig());
    GEngine->AddOnScreenDebugMessage(keyBase + 1, lifetime, FColor::Cyan, FString::Printf(TEXT("[%s] gameTime=%lld day=%lld season=%d.%d snowy=%d skip=%d"), *roleName(), extrapolatedGameTime(), date.daysPassed, static_cast<int32>(date.season), date.dayInSeason, isSnowyBlockActive(), static_cast<int32>(carrier->skipState.phase)));
    const FS_SleepWaitState& sleep = carrier->sleepState;
    FString needed;
    for(const TObjectPtr<APlayerState>& player : sleep.stillNeededPlayers){
        needed += (player ? player->GetPlayerName() : FString(TEXT("?"))) + TEXT(" ");
    }
    GEngine->AddOnScreenDebugMessage(keyBase + 2, lifetime, FColor::Green, FString::Printf(TEXT("sleep %d of %d, still needed: %s"), sleep.waitingPlayers.Num(), sleep.requiredPlayerCount, *needed));
    if(!isAuthority()){
        GEngine->AddOnScreenDebugMessage(keyBase + 3, lifetime, FColor::Yellow, TEXT("Timers and the Snowy draw exist on the host only"));
        return;
    }
    GEngine->AddOnScreenDebugMessage(keyBase + 4, lifetime, FColor::White, FString::Printf(TEXT("snowy draw valid=%d start=%d length=%d winter=%lld"), snowyDraw.isValid, snowyDraw.startDay, snowyDraw.lengthDays, snowyDraw.winterCycle));
    for(int32 index = 0; index < FMath::Min(5, timers.Num()); index++){
        GEngine->AddOnScreenDebugMessage(keyBase + 10 + index, lifetime, FColor::White, FString::Printf(TEXT("timer %d finish=%lld kind=%d"), index, timers[index].finishGameTime, static_cast<int32>(timers[index].kind)));
    }
}
#endif
```

`drawDebug() const` is declared in the header (8.2) under the same `#if !UE_BUILD_SHIPPING`; wrap its declaration the same way. Call it at the end of `onClockStep`, as in 8.4.

### 15.3 Log category

The category is **LogAwakenTime** (B22 3.6), declared in Step 8. Every line names the machine role and the stable id where there is one. Nothing is logged at Log level on every step (anything repeating is Verbose). Log-level lines, one per state change this framework makes:

- the phase changed; the season or Snowy flag changed; a day passed;
- Winter began, with the Snowy draw (valid, start, length);
- a sleep registration was added, cancelled, or cleared because the window closed;
- the group became complete (with the fade length), a skip began and ended with from and to, and a group skip with the registered count;
- a new world was created; a save was restored;
- a refusal, with its Time.FailReason.\* tag (Warning if the caller should not have sent it).

### 15.4 Automated tests

At least three are required, and not all of one kind (B22 3.7). Keep them in `Private/TimeFramework/Tests/`. The tests that run a skip use a copy of the settings with `skipFadeOutSeconds` set to 0.1 so they finish quickly. Test 2 needs no world: `drawSnowyBlock` and `isSnowyDay` are static functions of `UTimeMathLibrary` (declared in Step 6, written in Step 9).

| # | Test | Tier | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | Clock arithmetic (B22 starter test) | 1 | The six worked examples of Step 6, plus negative values | GameTime is a whole number; time of day, daysPassed, season and day in season are right across a season boundary and across the Snowy block; floorDiv of a negative number floors; nextWakeGameTime is always strictly later, including when called exactly at 05:00; dayStartGameTime(1) equals the 05:00 of day 1 for both a 07:00 and a 03:00 start |
| 2 | Snowy draw rules | 1 | A seeded stream; 10,000 draws for a normal Winter, then for creation at Winter day 24, 25 and 26 | Length is at least 5 and the block ends inside Winter, on day 29 at the latest; one continuous run, so the flag turns on once and, unless the block reaches the last Winter day, off once inside Winter (otherwise it is off at the next Spring day 0); at creation the start is only on later days; with fewer than 5 full days left (day 25 and 26) the draw is invalid and the flag stays false for the whole Winter; the next Winter draws normally |
| 3 | Skip protocol, one player | 2 | Test map. Time 21:30. A listener on SkipAnnounced, SkipStarted, SkipEnded, PhaseChanged and DayPassed; a scheduleAt timer due 03:00; a day-start timer for the next day | The player registers: SkipStarted is raised once with the fade length, the counter is 0, `isGroupSleepSkipRunning` is true on the host and a client, and a damage message during the fade changes nothing; after the fade SkipAnnounced is raised once with the right from and to and the listener ran before the clock moved; the 03:00 timer fired once with its own finish time; time ends at 05:00 and daysPassed rises by 1; the day-start timer fires after the calendar updated; HourChanged is raised 0 times; **in the PhaseChanged listener `getDaysPassed()` already shows the new day**; the order is SeasonChanged or DayPassed, then PhaseChanged, then SkipEnded; `isGroupSleepSkipRunning` is true inside the SkipAnnounced listener and false after SkipEnded. A dev skip raises neither SkipStarted nor SkipEnded and leaves the flag false. A backward `devSkipTo` is refused |
| 4 | Refusals and edges | 2 | One player and a second stubbed player | WindowClosed at 20:59:59; accepted at 21:00:00 and at 04:00:00 (inclusive); one step after 04:00 all registrations clear, the counter goes to 0 and no skip happens; a Bagless player gets NotCounted; a player in a dialogue gets InScene and the skip waits; a request during the fade gets SkipRunning; a player leaving removes them and n of N updates; moving exactly the radius away keeps the registration, one centimetre more cancels it; a player with no input for longer than `awayIdleSeconds` (set to 5 s in the test) is Away and leaves the count; with `awayIdleSeconds` at 0 nobody is Away |
| 5 | Save round trip | 2 | A world in Winter day 27 with a valid Snowy draw; save; move the clock; restore | gameTime, daysPassed, season, day in season, the Snowy flag and the draw are equal; registrations and scheduled timers are empty until owners re-register; **on the host** SeasonChanged, DayPassed and PhaseChanged are each raised once; a record with a newer version is refused with an Error line. Then 20 fresh subsystems restore the same record and run into the next Winter: the draws are not all equal (the stream is seeded in Initialize, not left at seed 0) |
| 6 | Group sleep and replication | 3 | Listen server plus 2 clients (3 players) | A registers: all see 1 of 3 with the names of B and C still needed; C goes Downed: the counter becomes 1 of 2; B registers: the group is complete, all three raise SkipStarted once, `isGroupSleepSkipRunning` is true on all three, then after the fade all three see the same time, day, season and flag, and raise SkipEnded once, after PhaseChanged; Downed C pays the cost but gets no Fatigue reset (B03); a client that joins late gets the same state; no client raises HourChanged for the skipped hours; a guest who joins during the fade waits on the loading cover until SkipEnded; a client's first OnRep before BeginPlay does not crash (join three times) |

### 15.5 Two-player check

Run this by hand on a listen server plus one client (B22 3.8) at the M3 milestone.

1. Create a new world with `Awaken.Time.StartSeasonOffset 95` and join with the client. Switch on `Awaken.Debug.Time 1` on both. The game times agree to within one clock step, and the debug lines stay visible without flicker.
2. Run `Awaken.Time.WinterNight` on the host. At 21:00 the client sees Winter, and when the Snowy block starts it receives Time.SeasonChanged with the flag set and sees heavy snow (B14).
3. The host holds the sleep interaction at a bed. Both screens show 1 of 2, and the client's name is in the still-needed list. The host walks more than 3 m away: both counters disappear.
4. Both register. Both counters disappear and both screens fade out together over the same time; the world jumps while both screens are dark; both fade in at 05:00 on the same day number, in the same season, with the same light state, and the client's screen raised no hour-by-hour messages. While the fade runs, a further press of the sleep key does nothing.
5. Register the host only, then run `Awaken.Session.SimulateLeave 1`. The set updates and the skip fires for the host alone.
6. Save at a Save Point on the host, reload, and rejoin with the client. The time, day, season and Snowy flag are the same on both machines.

**What the client must see:** the same time of day, phase, day number, season and Snowy flag as the host; the n of N counter with the right names; a fade that starts when the group is complete and ends after the jump; no flood of hour messages after a skip; and no change in the world state the moment it joins mid-night.

### 15.5a Reduced test 6: group sleep on one machine (verified 23 Oct 2026)

Purpose: confirm that a group sleep skip runs on the host and the client together and that both end on the same time. It needs the settings asset in `Content/Time/` and `awayIdleSeconds` at 0 while the input layer is not built. The time commands run on the host only; on a client they are refused.

1. Open the Play dropdown, set Net Mode to **Play As Listen Server** and Number of Players to **2**, press Play. Two windows open: the host and the client.
2. In either window run `Awaken.Debug.Time 1`. Two cyan lines appear, one starting `[Host]` and one `[Client]`. Their `gameTime` agrees within about a second.
3. In the **host** window run `Awaken.Time.Set 21:00`. Both lines jump to about `gameTime=50400`. Sleep is only allowed from 21:00 to 04:00; by day, step 4 is refused with `Time.FailReason.WindowClosed`.
4. In the host window run `Awaken.Time.SimulateRegister 0`. Expected: `sleep 1 of 2` and no skip yet.
5. In the host window run `Awaken.Time.SimulateRegister 1`. The group is complete: both windows show `skip=1` (fade-out) at the same moment and the counter returns to `sleep 0 of 0`. The fade lasts 2 seconds.
6. A few seconds later both windows show `skip=0`, `day=1` and `gameTime` of about 79200 (05:00 on day 1), within about a second of each other.

Pass when: host and client both show `skip=1` during the fade and `skip=0` after; both show the same day, season and time of day after the skip; the Output Log filtered by `LogAwakenTime` shows the skip starting and ending with no Error lines.

| What you see | Cause |
| --- | --- |
| `WindowClosed` in the log | The time is outside 21:00 to 04:00. Run step 3 first |
| `refused or not on the host` | The command was typed in the client window. Use the host window |
| `skip` never changes | Registration was refused. Read the reason in the log lines above |
| `skip` stays at 1 | The fade did not finish. Check the last `LogAwakenTime` lines |

Result of the run of 23 Oct 2026 (log lines): `Group complete: 2 registered, fade-out 2.0 s`; `[Host] Skip started` and `[Client] Skip started`; `[Host] Skip begins: 50865 to 79200`; `Day passed: 1` and `Phase is now 0` on both; `Skip ended at 79200` once on the host and once on the client.

### 15.6 Done when

- Every command in 15.1 runs, and refuses what it should with a logged reason tag. *(Status: `Set`, `SimulateRegister` and the `WindowClosed` refusal were run; `SkipToMorning`, `SetDay`, `SetSeason`, `WinterNight`, `Seed` and `StartSeasonOffset` have not been run yet.)*
- Tests 1 to 6 pass, and test 6 is also run once with the full 8 players at the milestone (B22). *(Status: tests 1, 2 and the save record check pass as automation tests; test 6 passed in its reduced form, 15.5a; tests 3 to 5 and the full test 6 are open.)*
- The two-player check in 15.5 has been done and signed off. *(Status: steps 1 and 4 were done in the reduced form of 15.5a; steps 2, 3, 5 and 6 are open.)*
- The Doc02 20.7 checklist holds for every file of this framework: no PascalCase variable or function the project declares and no `b` prefix on any boolean; every enum is `E_`, struct `FS_`, interface `UBPI_` and `IBPI_`, delegate `FD_`, tag variable `T_`; enum values are PascalCase and tag strings are unchanged; Files To Create match the 00Enums to 04Delegates layout from Step 1 with one file per category; every block has `){` on one line, `}` alone (including `};` after a struct), `}else{` joined and braces always present; every Unreal-defined name used is one of the 20.5 exceptions.
- The data check of Step 5 passes with the default asset (`awayIdleSeconds` = 1800), and the approved items above are moved to Part 0 of the Index. *(Status: not confirmed. The asset currently has `awayIdleSeconds` = 0; Validate Data has not been read back; the Index entries are written but not pasted.)*

**Cross-references:** Doc00 sections 2, 4, 6 and 7; Doc02 sections 2 to 9, 11, 14, 18 (D6), 19.1, 19.2, 19.4, 19.6, 19.9 and 20; Doc B03 3.2a; Doc B06 3.4 and 3.6; Doc B10 3.5; Doc B11 and B18; Doc B12 3.22; Doc B14 3.7; Doc B16; Doc B17; Doc B19 3.1 and 3.6; Doc B20 3.6, 3.8 and 3.10; Doc B21; Doc B22 3.2 to 3.10; Doc R03; Doc R10; Doc R11 3.5; Doc R13 3.5, 3.7 and 3.11; Tag Registry.
