# TheAwaken — Doc B10 Step-by-Step Implementation Guide
## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `ProcessingComponent::setJobView` | Wake before the write. | FIX-5 |

---

## Processing Framework (cooking, drying, boiling, sawing and smelting in a repeat mode, planting and harvesting crops)

Prepared for Yasir · Target: Unreal Engine 5.8 · C++ core with a thin layer of Blueprints
Companion to: *TheAwaken_DocB10_ProcessingFramework_ImplementationSpec* (the spec wins on any conflict) and *TheAwaken_DocB01_StepByStep_Implementation_Guide* (Building owns the station pieces, their lit state and their fuel; this guide gives a station its jobs). It uses the same format, task-id style and rules as the R01, R05, B07, R02, B01 and B09 guides and, like the B01 guide, is written against the **real project as it is today** (module `TheAwaken`, macro `THEAWAKEN_API`, the existing empty `ProcessingFramework` files, and the real classes of the frameworks already built). Section 0.4 lists every outside name it calls.

---

## How to use this guide

1. Work top to bottom. Each section ends with **Verify** and **Handoff**. Do not start a section until the previous one compiles and its checks pass.
2. Task ids read `PR7.3` = Processing Section 7, task 3. `PR` keeps them apart from `S` (R01), `E` (R05), `C` (B07), `CR` (R02), `BU` (B01) and `TR` (B09). Each task cites the B10 clause (or related doc) it implements.
3. **Honesty note:** the code was written against UE 5.8 and against the class and function names that exist in the project on 2026-11-29 (and, for Building, the names of the B01 guide), but **was not compiled**. Expect a few small API or include fixes. After each section, paste the first compiler error (if any) and fix it before moving on; do not "fix forward" across sections.
4. **Prerequisite: the B01 guide is built through Section 10 (lights and fuel), Section 13 (save) and task BU14.4 (the test helper).** Every station is a Building piece (B10 §1 "Hard"), a heat source is B01's light piece, and its lit state and fuel are B01's record fields.
5. Everything marked **PROPOSED** (in the spec or in 0.2) is built as written but kept easy to change: every number and every content choice lives in data (Doc00 §2.7).
6. A later section sometimes adds members to a class an earlier section created. Those places say **Header additions** and show only the new lines; the earlier code stays as it is. Where an earlier section has to call a function a later section writes, the earlier section gives it a **TEMPORARY** body that the later section deletes (the B01 guide's pattern).
7. Build commands: the project builds clean only with `-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity` while Rider is open (Integration notes in `IMPLEMENTATION_STATUS.md`). Every dev-command file wraps its anonymous namespace in a file-named namespace, and every test helper has a name unique in the module (the unity-build rule of the 2026-11-14 maintenance).

**What this framework is, in six sentences.** A *station* is a Building piece that satisfies a `Station.*` tag (a campfire is a heat source, a rack dries, a plot grows, a sawmill cuts, a furnace smelts), and a *recipe* turns one input item into an output item after a time at the right station. Inserting a compatible item starts a *job*; the job is a record with absolute game-time stamps, so it finishes on time while its area is unloaded and during a sleep skip, and nothing ticks. A heat job pauses, keeping its progress, the moment its fire goes out or its fuel ends, and continues by itself when the fire is lit again. A furnace or sawmill runs the same job in a *repeat mode*, one unit of a fed stack per cycle, until the input is used up or its output space is full; a crop is a *growth* job that counts in-game days of Spring, Summer and Fall and waits Ready until harvested. Collecting grants the output through R01's `grantOrDrop`, with its spoil clock started at the moment the job finished; boiling turns the whole content of a pot into clean water. Jobs are saved in the World save; a station that collapses drops what it held.

---

## 0.1 Code style reminder (Doc02 §20, designer-confirmed)

| Rule | Right | Wrong |
| --- | --- | --- |
| Variables, params, members, functions | `remainingInputCount`, `beginJob()` | `RemainingInputCount`, `BeginJob()` |
| Booleans: no `b` prefix | `isPaused`, `isGrowthType`, `repeatWhileInputAvailable` | `bPaused`, `bIsGrowthType` |
| Enum / struct / interface / delegate / tag | `E_ProcessingInputSource`, `FS_ActiveProcessingJob`, `FD_ProcessingJobChanged`, `T_Processing_State_Ready` | anything else |
| Components and data assets (Doc02 §2) | `UProcessingComponent`, `UDA_ProcessingRecipe` | `UProcComp` |
| Keyword spacing and braces | `if(x){` … `}else{` … closing `}` alone on its line, braces always | `if (x) {`, `} else {`, `if(x) return;` |
| Indent | 4 spaces | tabs |

Names Unreal forces on us that are new in this guide (Doc02 §20.5): `OnRep_jobView` (the replication-notify rule), `SetTimerForNextTick`, `OnWorldBeginPlay`. Everything else PascalCase in the code is already on the R01/B01/B09 lists (`BeginPlay`, `EndPlay`, `Initialize`, `Deinitialize`, `GetLifetimeReplicatedProps`, `_Implementation`, `IsDataValid`, `GetPrimaryAssetId`, the macros).

> The spec writes names the old way (`BeginJob`, `CollectJob`, `GetJobProgress`, `S_ActiveProcessingJob`, `bPaused`, `bIsGrowthType`, `bRepeatWhileInputAvailable`, `DA_ProcessingRecipe`). In code they become `beginJob`, `collectJob`, `getJobProgress`, `FS_ActiveProcessingJob`, `isPaused`, `isGrowthType`, `repeatWhileInputAvailable`, `UDA_ProcessingRecipe`. Same thing, Doc02 §20 spelling.

---

## 0.2 Decisions this guide makes where the spec is silent

B10 is a short spec with a long amendment tail (A92–A106) that replaced its original tick with absolute times. These are the choices made so you can build without waiting. Each is small and easy to reverse. **Confirm or override any of them** (they are repeated in Appendix C as questions); none blocks Section 0.

| # | Open point | Choice in this guide | Why |
| --- | --- | --- | --- |
| PD1 | §2 says "No subsystem", but 3.5 (decisions D1 and D6, A106) says the job record lives in "the server registry", is saved in the World save, and must be evaluated while its area is unloaded | A host-only **`UProcessingSubsystem`** is that registry: one record per station, keyed by the station id, plus the one scheduler client and the R13 World participant (key `Processing.World`). `UProcessingComponent` on the station actor stays the entry point and the replicated view. There is still no cross-job query anywhere | A component only exists while its area is loaded; a record that must finish on time unloaded, and be saved, cannot live on it. This is the same split as B01 (BD1, BD25) and B09 |
| PD2 | The station's id | The **piece id** of the owning `ABuildingPieceActor` (Doc02 19.3 kind 2). A station that is not a Building piece (a designer-placed rack in a village) sets the component's `stationId` in the editor (kind 1) | One id for the piece, its use registry and its record |
| PD3 | Where "which tag a station satisfies" lives (3.1) — B01's piece definition has no station field | On the component: `stationTags`, `requiresLitHost`, `inputCapacity`, `outputCapacity`. A campfire station is a Blueprint child of B01's `ABuildingLightPieceActor` carrying the component (B01 BD13 pattern); the values are copied into the record when a job starts, so an unloaded station still knows them | Doc02 19.8 extension rule: a new station is a new Blueprint, never a Building code change |
| PD4 | "Processing only reads bIsLit as a gate" (3.3) | It reads **B01's record** of the station piece (`isLit`, `currentFuelRemaining`, `savedGameTime`), not the actor's toggle, so the gate works unloaded. From those three it computes the exact moment the heat ends: out → `savedGameTime`; lit with fuel → `savedGameTime + fuel`; infinite → never | B01 3.7 stores fuel "with a timestamp, recomputed from absolute time"; the same arithmetic gives the pause moment of A95 UD24 |
| PD5 | A fuel that ends during a sleep skip must pause the job "at that moment" (A95) | A tiny **B01 patch** (PR4): B01's fuel-out timer passes its own due time to `extinguishLight`, so `savedGameTime` is the real moment the fire went out, not the skip's end | Without it, a skip would record the fire as burning until the player woke and over-cook every station |
| PD6 | The clock | R12 game time (`int64` game seconds). One R12 timer per running station, at the next event (the unit's finish, or the heat's end). `Building.Light.Lit` / `Extinguished` resume and pause. One shared R12 **day-start** timer for crops | Doc02 19.4: absolute times, one scheduler; nothing ticks (3.5) |
| PD7 | `Duration` units | `durationSeconds` in **game seconds** on the recipe (the boil's PLACEHOLDER 10 in-game minutes = 600). A growth recipe uses `growthDays` instead | R12 counts game seconds; days are counted by rollovers (A106 S3-F22) |
| PD8 | Repeat mode (3.4): "until the stack is exhausted or output storage is full, then idling" | Finished units wait **in the job** (`completedUnits`) up to the station's `outputCapacity`; full → the job pauses with `Processing.Reason.OutputFull` and resumes when collected. A single-shot station holds one finished unit | The job already holds its input (§6); holding its output too keeps one record, one save, one drop rule |
| PD9 | Insert (3.1, round 4: mid-job insert of a different item is refused) | A heavy item comes **from the hands** (a log for the sawmill, B07 `endCarry(Placed)`), anything else **from the bag** (R01 `takeOutOfBag`). A single-shot recipe takes 1 unit; a repeat recipe takes as much as `inputCapacity` allows. The **same** item into a running repeat job tops it up; a different item, or anything into a busy single-shot station, is refused `Interaction.FailReason.InUse` and the job is not touched | The designer's round-4 answer; topping up is how a furnace is "fed" (3.4) |
| PD10 | Boiling (3.6, A96, A106 S3-F13) | A recipe flag `convertsContainerContents`: the input is a **Portable Container** whose content is the recipe's input item (unclean water). The container itself is the job's input; it leaves the bag **with** its content (R01's `takeOutOfBag` refuses a non-empty container, so Processing removes the instance directly), and the record carries a copy of the content for the save (R01 saves no container that is under no World root). When the time ends, its whole content becomes the output item (clean water); collecting returns the container | "A Portable Container holding unclean water may be placed onto a heat source"; "the whole content … not part of it" |
| PD11 | The spoil clock of an output (3.5 table, R01 3.2a) | Collecting passes the finish time of the **oldest** uncollected unit to `grantOrDrop` as the spoil start. If that start plus the item's `spoilTimeHours` has already passed, the spoiled item (`spoiledItemId`) is granted instead | The spec's rule; the oldest unit is the conservative choice when a repeat station held several |
| PD12 | Who triggers insert, collect, plant, harvest (Interaction owns the press, §0.2) | Racks, plots, sawmills, furnaces: **`AProcessingStationPieceActor`** (a B01 piece actor that is a Doc B18 interactable, `Interaction.Machine`): one press collects or harvests when something is ready, otherwise inserts what the hands or the held item offer. A **heat source** keeps B01's press (light / put out); its insert and collect go through `UProcessingRequestComponent` (the station screen of B17, review B10-04: "reuse the container screen") | One press cannot both light a fire and cook on it |
| PD13 | A heat station that is not lit when the player inserts | Refused `Processing.FailReason.RequirementNotMet` ("Validates station requirement … starts the job", §4.1). Once running, an unlit fire only pauses it (3.3) | Starting a job that cannot run would only confuse |
| PD14 | Crops (3.5, A95, A98, A106 S3-F22) | `growingDaysLeft` counts down at each 05:00 rollover whose season is Spring, Summer or Fall and which is not Snowy; the **first** rollover after planting (the partial day) never counts. A non-growing day pauses the crop (`Processing.Reason.Season`); its finish estimate moves later. The rain bonus is a data value, **0** in version one, and not wired (B14 has no daily rain total yet) | The designer's rules, written once |
| PD15 | Two players collect one Ready job at once (Ambiguity Log) | The host serves requests in order: the first collect gets everything, the second is refused `Processing.FailReason.NothingToCollect` | Same as B01's placement race |
| PD16 | A station lost by collapse or damage (A92) | `Building.Piece.Collapsed` / `Destroyed` cancel the job; what is left of the input and every finished output drop as loose items at the piece (Doc02 19.7). The **fuel** of a fire is Building's (B01 3.7 stores it as seconds of burning, not items): its drop is a B01 question (Appendix C). Hand demolition is refused while a job runs (`registerUse`, B01 BD12 → `InUse`) or while the station holds anything (`setHolding` → `NotEmpty`) | B01 already turns those two calls into its refusals |
| PD17 | §7 messages "raised from replicated state" | The component replicates a small **job view** (state, start, finish, progress, counts); clients raise `JobStarted` / `JobReady` / `JobInterrupted` locally from its OnRep; the host raises them directly. Progress on a client is computed from the view and the game clock, never streamed (§8) | Doc02 19.2; the B09 pattern the spec points to |
| PD18 | Restore order (the job reads B01's light record) | `restoreFromSnapshot` stores the records and runs the catch-up **on the next tick**, when every World participant, Building included, has restored | R13 restores World participants in a list order that Processing should not depend on |

---

## 0.3 Section map and dependency order

```
PR0 scaffolding ─ PR1 types, tags ─ PR2 recipes: data, asset type, content, data check
PR3 the pure rules (advance a timed job, pause, resume, a growing day, heat end; unit-tested, no world)
PR4 the B01 patch: a fuel-out records its real moment
PR5 the processing subsystem core (recipes, records, clock, heat, scheduler, uses, the view, save)
PR6 the station component (identity, data, replicated view, progress, local messages)
PR7 starting a job (insert from the bag or the hands, the checks, containers)
PR8 running a job (advance, pause on heat loss, resume, repeat mode, boiling)
PR9 crops (growing days, seasons, the partial day)
PR10 collecting and harvesting (grantOrDrop, spoil start, the spoiled item, containers back)
PR11 the station actor and the request component (the press, the station screen requests)
PR12 losing a station (collapse, damage, the demolition refusal)
PR13 patches outside Processing ─ PR14 networking summary ─ PR15 dev tools, tests, acceptance
```

## 0.4 What this guide uses from the project (check once)

These names were read from the code on 2026-11-29 (Building: from the B01 guide). If one differs in your tree, fix the guide's call, not their code.

| Piece | Used for |
| --- | --- |
| **B01 guide** `UBuildingSubsystem` (`get`, `isServer`, `findPieceRecord`, `findPieceActor`, `getPieceDefinition`, `getGameTimeNow`, `testGameTime`, `setLightLit`, `refuelLight`, `removePiece`, `requestDemolishPiece`), `ABuildingPieceActor` (`getPieceId`, `registerUse`, `unregisterUse`, `setHolding`), `ABuildingLightPieceActor`, `UDA_BuildingPieceDefinition` (`emitsLight`, `requiresFuel`, `pieceActorClass`, `fuelBurnDuration`, `fuelSecondsPerItem`), `FS_PieceSaveRecord` (`isLit`, `currentFuelRemaining`, `savedGameTime`, `definitionId`), `FS_BuildLightMessage`, `FS_BuildPieceMessage`, tags `T_Building_Light_Lit` / `_Extinguished`, `T_Building_Piece_Collapsed` / `_Destroyed`, `FS_BuildCheckOptions`, `E_PieceRemovalReason` | stations, the heat gate, losing a station |
| **B01 guide tests** `FBuildingTestWorld` (`fixture`, `building`, `catalog`, `addPiece`, `makeBuilder`, `place`) | automation |
| **R01** `UBFL_Inventory` (`isServerWorld`, `grantOrDrop(player, stack, spoilStartTime)`, `grantEntryOrDrop`, `takeOutOfBag`), `UInventoryServices` (`get`, `spawnLooseItem`, `getGameTime`), `UInventoryRegistrySubsystem` (`get`, `findInventory`, `getContainedInventory`), `UInventoryData` (`getEntries`, `findStack`, `findInstance`, `getTotalQuantity`, `removeStack`, `addStack`, `addStackForced`, `isEmpty`), `UPlayerInventoryComponent` (`findFor`, `getPersonalInventory`), `UHeldItemComponent` (`findFor`, `getHeldState`), `UItemCatalogSubsystem` (`get`, `getDefinition`, `getAllDefinitions`), `UDA_ItemDefinition` (`itemId`, `canSpoil`, `spoilTimeHours`, `spoiledItemId`, `isHeavy`, `isPortableContainer`, `requiresProcessing`, `linkedProcessingRecipe`), `UInventoryRequestComponent` (`findFor`, `gate`, `refuse`), `InventoryTime::hoursToGameSeconds`, `InventoryLog::roleName`, tags `T_Inventory_FailReason_*`, `T_Item_Category_Container` | inputs, outputs, spoilage, requests |
| **R01 tests** `FInventoryTestFixture` (`world`, `services`, `registry`, `addStackable`, `addInstanced`, `addHeavy`, `stub`, `expectForeignStartupErrors`), `AInventoryTestPlayerState`, `UStubLooseItemSpawner` (`spawnedEntries`, `spawnLocations`), `UBPI_LooseItemSpawner` | automation |
| **B07** `UCarryComponent` (`findOn`, `findFor`, `isCarryActive`, `getActiveSlotIndex`, `isActorCarry`, `getCarrySlots`, `endCarry`, `beginCarry`), `E_EndCarryReason::Placed`, `FS_CarryEndResult` (`succeeded`, `entry`, `failReason`) | heavy inputs (logs) |
| **R12** `UTimeSubsystem` (`get`, `getGameTime`, `getDaysPassed`, `getCurrentSeason`, `isSnowyBlockActive`, `scheduleAt`, `scheduleAtDayStart`, `cancelTimer`), `FD_TimeDue`, `FS_TimerHandle`, `E_Season` | the clock, crops |
| **R13** `IBPI_SaveParticipant` (all eight functions), `USaveSubsystem` (`registerParticipant`, `unregisterParticipant`), `E_SaveScope::World` | the World save |
| **B18** `IBPI_Interactable` (all nine), `E_InteractionKind::Press`, `E_InteractionLockPolicy::None`, `FS_InteractionPrompt`, `FS_InteractionNoise`, `UInteractionComponent::clientInteractRefused`, `UDA_InteractionSettings::allowedWhileCarrying`, tags `T_Interaction_FailReason_InUse` / `_NotAllowedInState` / `_OutOfRange` | the press on a station |
| **B11** `T_Interaction_Machine` | the station's interaction tag |
| **R02** `T_Station_CraftingTable`, `T_Station_Forge` (the shared `Station.*` namespace; not redefined) | — |
| **GameplayMessageRouter** `UGameplayMessageSubsystem` (`HasInstance`, `Get`, `BroadcastMessage`, `RegisterListener`) | messages. **Always** check `GetWorld() != nullptr` before `HasInstance`, and register listeners lazily: the bare automation world has no router when world subsystems initialise (the B09 review finding) |

## 0.5 What already exists in the Processing folders

```
Public/ProcessingFramework/
    01Structs/S_ProcessingFramework.h     (empty)
    02Tags/T_ProcessingFramework.h        (empty)
    DA_ProcessingRecipe.h                 (empty)   ← DA_ProcessingRecipe (B10 §6)
    ProcessingComponent.h                 (empty)   ← UProcessingComponent (B10 §4.1)
Private/ProcessingFramework/
    02Tags/T_ProcessingFramework.cpp      (empty)
    ProcessingComponent.cpp               (empty)
```

Nothing calls them yet. Neighbours that are **empty files today** and that Processing therefore does not call: Doc B14 has no daily rain total (the rain bonus, PD14), Doc B17 has no station screen (PD12). Each is a handoff in Appendix C.

---

# SECTION 0 — Scaffolding

**Goal:** an empty Processing framework that compiles and logs.
**Spec:** Doc02 §14, §20.3; Doc B22 3.6 (`LogAwakenProcessing`).
**Depends on:** the B01 guide through BU10, BU13 and BU14.4.

### Files

```
Public/ProcessingFramework/
    00Enums/   03Interfaces/ (kept empty)   04Delegates/
    ProcessingLog.h          UProcessingSettings.h          (new)
Private/ProcessingFramework/
    DevTools/   Stubs/   Tests/
    ProcessingLog.cpp        UProcessingSettings.cpp        (new)
```

### PR0.1 — Folders

From `Source/TheAwaken`:

```bash
mkdir -p Public/ProcessingFramework/00Enums Public/ProcessingFramework/04Delegates
mkdir -p Private/ProcessingFramework/DevTools Private/ProcessingFramework/Stubs Private/ProcessingFramework/Tests
```

No `TheAwaken.Build.cs` change (every module used is already a dependency).

### PR0.2 — Log category

`Public/ProcessingFramework/ProcessingLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenProcessing.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenProcessing, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: PROCESSING_LOG(Log, this, "text %d", value);
#define PROCESSING_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenProcessing, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

`Private/ProcessingFramework/ProcessingLog.cpp`

```cpp
#include "ProcessingFramework/ProcessingLog.h"

DEFINE_LOG_CATEGORY(LogAwakenProcessing);
```

### PR0.3 — Project settings

`Public/ProcessingFramework/UProcessingSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UProcessingSettings.generated.h"

// Project Settings -> Game -> Awaken Processing. Every value is tuning data (Doc00 2.7). Per recipe values are on the
// recipe, per station values on UProcessingComponent.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Processing"))
class THEAWAKEN_API UProcessingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UProcessingSettings();

    static const UProcessingSettings* get(){
        return GetDefault<UProcessingSettings>();
    }

    // Doc02 19.6: host eye to the station for an insert or a collect request. Inclusive. B18 checks its own range for a press.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float useRange = 350.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // 3.5 (A95, A96 q141, A106 S3-F03): extra growing days per rain hour. 0 in version one, and not wired: Doc B14 keeps no
    // daily rain total yet (PD14). Kept here so turning it on is data.
    UPROPERTY(Config, EditAnywhere, Category = "Crops", meta = (ClampMin = "0")) float rainGrowthBonusPerHour = 0.0f;
    // Only for the finish-time ESTIMATE of a crop (the UI). Growth itself counts rollovers (S3-F22).
    UPROPERTY(Config, EditAnywhere, Category = "Crops", meta = (ClampMin = "1")) int32 gameSecondsPerDay = 86400;
};
```

`Private/ProcessingFramework/UProcessingSettings.cpp`

```cpp
#include "ProcessingFramework/UProcessingSettings.h"

UProcessingSettings::UProcessingSettings(){
    CategoryName = TEXT("Game");
}
```

### Verify (Section 0)
Clean build; *Project Settings → Game → Awaken Processing* shows `useRange = 350` and `rainGrowthBonusPerHour = 0`.

### Handoff
Folders, log and settings exist.

---

# SECTION 1 — Types, Tags and the Delegate

**Goal:** every shared type in one place.
**Spec:** B10 §5, §6, §7; 3.5 (the record); Doc02 §2, §20.2, §20.3.
**Depends on:** Section 0.

### PR1.1 — Enum

`Public/ProcessingFramework/00Enums/E_ProcessingFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_ProcessingFramework.generated.h"

// PD9: where an inserted item comes from. A station state is a tag (Processing.State.*), not an enum (spec §5).
UENUM(BlueprintType)
enum class E_ProcessingInputSource : uint8{
    Hands,   // a carried heavy item (Doc B07): a log for the sawmill
    Bag      // a stack or an instance in the bag (Doc R01)
};
```

### PR1.2 — Structs, messages and the delegate

`Public/ProcessingFramework/01Structs/S_ProcessingFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_ProcessingFramework.generated.h"

class AActor;
class UProcessingComponent;

// B10 §6 S_ActiveProcessingJob (A106 S3-F10). Host truth, saved in the World save (3.5). Every time is Doc R12 game time
// (int64 game seconds), never real time.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ActiveProcessingJob{
    GENERATED_BODY()

    // None = the station has no job.
    UPROPERTY(BlueprintReadOnly) FName recipeId;
    UPROPERTY(BlueprintReadOnly) FName inputItemId;
    // The start of the current running stretch. progressSoFar is valid at this moment.
    UPROPERTY(BlueprintReadOnly) int64 startTime = 0;
    // The absolute finish of the unit in progress if nothing interrupts it. A crop: an estimate that moves (A98).
    UPROPERTY(BlueprintReadOnly) int64 finishTime = 0;
    UPROPERTY(BlueprintReadOnly) bool isPaused = false;
    UPROPERTY(BlueprintReadOnly) int64 pausedAtTime = 0;
    // Game seconds already done on the unit in progress ("the time already cooked", A95, A106).
    UPROPERTY(BlueprintReadOnly) int64 progressSoFar = 0;
    // Units not finished yet, the one in progress included (3.4 repeat mode; 1 for a single-shot job).
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    // Growth jobs only.
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;

    // ---- guide additions ----
    // PD8: finished units waiting to be collected.
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    // PD11: the finish time of the oldest uncollected unit, the spoil clock start of the output (R01 3.2a).
    UPROPERTY(BlueprintReadOnly) int64 oldestReadyTime = 0;
    // Why it is paused: Processing.Reason.HeatLost, OutputFull or Season.
    UPROPERTY(BlueprintReadOnly) FGameplayTag pauseReasonTag;
    // PD14: the day count at planting (the partial day never counts, S3-F22).
    UPROPERTY(BlueprintReadOnly) int64 plantedDay = 0;
    // The real input: a stack entry (spoil time kept), or the Portable Container of a boil (PD10).
    UPROPERTY(BlueprintReadOnly) FS_InventoryEntry inputEntry;
    // PD10: the content of that container, copied at save time and rebuilt at restore. R01 saves only inventories under a
    // World root or a player's bag; a pot inside a job is under neither.
    UPROPERTY() TArray<FS_InventoryEntry> containerContents;

    bool hasJob() const{
        return !recipeId.IsNone();
    }
};

// One station's record in the registry (PD1, PD3). Saved.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingStationRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid stationId;
    UPROPERTY(BlueprintReadOnly) FGameplayTagContainer stationTags;
    UPROPERTY(BlueprintReadOnly) bool requiresLitHost = false;
    UPROPERTY(BlueprintReadOnly) int32 outputCapacity = 10;
    // PD2: a Building piece (kind 2), not a designer-placed station. A piece record that vanished without a message
    // (a dev removal) is detected from this (advanceStation).
    UPROPERTY(BlueprintReadOnly) bool isBuildingPiece = false;
    // Where items drop if the station is lost while unloaded (PD16).
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FS_ActiveProcessingJob job;
};

// PD17: what every machine needs to show a job (B10 §8: start + duration, not a streamed progress).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingJobView{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName recipeId;
    // Processing.State.InProgress, Ready or Paused; empty = no job.
    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    UPROPERTY(BlueprintReadOnly) FGameplayTag pauseReasonTag;
    UPROPERTY(BlueprintReadOnly) int64 startTime = 0;
    UPROPERTY(BlueprintReadOnly) int64 finishTime = 0;
    UPROPERTY(BlueprintReadOnly) int64 progressSoFar = 0;
    UPROPERTY(BlueprintReadOnly) int32 durationSeconds = 0;
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;
};

// B10 §4.1 GetJobProgress.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingProgress{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    // 0..1 of the unit in progress (a crop: of its growing days).
    UPROPERTY(BlueprintReadOnly) float fraction = 0.0f;
    // Game seconds left on the unit in progress if nothing interrupts it. A crop: days are in growingDaysLeft.
    UPROPERTY(BlueprintReadOnly) int64 secondsLeft = 0;
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;
};

// The result of every command (Doc02 §6: a refusal is a tag, nothing is applied partially).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;
    // Units inserted, or output units granted.
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReason.IsValid();
    }

    static FS_ProcessingResult refusal(const FGameplayTag& reason){
        FS_ProcessingResult result;
        result.failReason = reason;
        return result;
    }
};

// The World save of this framework (R13 3.4, key Processing.World).
USTRUCT()
struct THEAWAKEN_API FS_ProcessingWorldSnapshot{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_ProcessingStationRecord> stations;
};

// B10 §7: Processing.JobStarted, JobReady, JobInterrupted. Local on every machine (Doc02 19.2).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingJobMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName recipeId;
    // The loaded station actor, or null (a station whose area is not loaded on this machine).
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> hostActor = nullptr;
    UPROPERTY(BlueprintReadOnly) FGuid stationId;
    // JobInterrupted: Processing.Reason.*.
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
};

// Raised on every machine when a station's job view changes (Blueprint: the crop mesh, the pot steam).
// Lives here, not in D_ProcessingFramework.h: the project's UHT delegate-only-header fix (R01, R05, B07, R02, B09).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_ProcessingJobChanged, UProcessingComponent*, station);
```

`Public/ProcessingFramework/04Delegates/D_ProcessingFramework.h`

```cpp
#pragma once

// Doc02 §20.3 layout. The dynamic delegate lives in S_ProcessingFramework.h (UHT delegate-only-header fix).
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
```

### PR1.3 — Tags (B10 §5, §7)

`Public/ProcessingFramework/02Tags/T_ProcessingFramework.h`

```cpp
#pragma once

#include "NativeGameplayTags.h"

// Declared natively like every built framework. Already defined elsewhere, do not redefine: T_Station_CraftingTable and
// T_Station_Forge (R02's T_CraftingFramework, the shared Station.* namespace), T_Interaction_Machine (B11),
// T_Building_* (B01), T_Interaction_FailReason_* (B18), T_Inventory_FailReason_* (R01).

// ---- what a station satisfies (§5; sawmill and furnace: 3.4, A26-A45) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_HeatSource);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_DryingRack);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_SoilPlot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_Sawmill);      // PROPOSED (A26-A45)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_Furnace);      // PROPOSED (3.4)

// ---- job state (§5) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_InProgress);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_Ready);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_Paused);

// ---- messages (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobInterrupted);

// ---- why a job paused or stopped (the ReasonTag of JobInterrupted). PROPOSED names ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_HeatLost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_OutputFull);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_Season);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_StationLost);

// ---- refusals (PROPOSED). Add one DT_ReasonText row per tag (Doc R10 3.9). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_NoRecipe);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_RequirementNotMet);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_NothingToCollect);
```

`Private/ProcessingFramework/02Tags/T_ProcessingFramework.cpp`

```cpp
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_HeatSource, "Station.HeatSource", "A lit fire a job can cook or boil on (B10 3.3).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_DryingRack, "Station.DryingRack", "Dries meat and fish by time (B10 3.1).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_SoilPlot, "Station.SoilPlot", "Grows a planted seed into a crop (B10 3.2).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_Sawmill, "Station.Sawmill", "Cuts logs in repeat mode (B10, Doc B01 3.10). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Station_Furnace, "Station.Furnace", "Smelts in repeat mode (B10 3.4). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_InProgress, "Processing.State.InProgress", "A job is running (B10 §5). Also the use tag on the station piece (Doc B01 BD12).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_Ready, "Processing.State.Ready", "Output waits to be collected (B10 §5). Also the holding tag on the station piece.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_State_Paused, "Processing.State.Paused", "The job waits for heat, room or the growing season, with its progress kept (B10 §5).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobStarted, "Processing.JobStarted", "A job started (B10 §7). Local on every machine.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobReady, "Processing.JobReady", "Output is waiting (B10 §7). Local on every machine.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_JobInterrupted, "Processing.JobInterrupted", "A job paused or was lost; the payload carries the reason (B10 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_HeatLost, "Processing.Reason.HeatLost", "The fire went out or its fuel ended (B10 3.3). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_OutputFull, "Processing.Reason.OutputFull", "Repeat mode: the station's output space is full (B10 3.4). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_Season, "Processing.Reason.Season", "A crop waits through Winter or Snowy (B10 3.5). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_Reason_StationLost, "Processing.Reason.StationLost", "The station collapsed or was destroyed; its items dropped (B10 A92). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_NoRecipe, "Processing.FailReason.NoRecipe", "This station cannot process that item. PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_RequirementNotMet, "Processing.FailReason.RequirementNotMet", "The station's requirement is not met now (an unlit fire). PROPOSED.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Processing_FailReason_NothingToCollect, "Processing.FailReason.NothingToCollect", "Nothing is ready (or another player collected it first). PROPOSED.");
```

### Verify (Section 1)
Clean build. *Project Settings → Gameplay Tags* lists `Station.HeatSource`, `Processing.State.Ready`, `Processing.Reason.HeatLost`.

### Handoff
Doc R02's `Station.CraftingTable` / `Station.Forge` and these five now form one `Station.*` namespace (R02 0.2 boundary).

---

# SECTION 2 — Recipes: Data, Asset Type, Content and the Data Check

**Goal:** one data asset per recipe, loaded on every machine, with a data check.
**Spec:** B10 3.1 (a new recipe is a Data Asset, never code), §6 (`DA_ProcessingRecipe`), 3.2 (growth), 3.4 (repeat), 3.6 (boil, PLACEHOLDER 10 minutes), A26-A45 (sawmill); Doc R01 §3 (`bRequiresProcessing`, `LinkedProcessingRecipe`); Doc02 19.8.
**Depends on:** Section 1.

### PR2.1 — `UDA_ProcessingRecipe`

`Public/ProcessingFramework/DA_ProcessingRecipe.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_ProcessingRecipe.generated.h"

// B10 §6: one transformation. A new food, crop or smelt is a new asset, never new code (3.1).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ProcessingRecipe : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("ProcessingRecipe"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), recipeId);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif

    // The stable id (Doc02 19.3): jobs and saves store it. R01's linkedProcessingRecipe names it. Never rename after release.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName recipeId;

    // §6 InputItemID. For a container recipe: the item INSIDE the Portable Container (unclean water).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe") FName inputItemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe") FName outputItemId;
    // Per finished unit. A container recipe converts the whole content instead (PD10).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "1")) int32 outputQuantity = 1;
    // §6 Duration, in GAME seconds (PD7). The boil is PLACEHOLDER 600 (10 in-game minutes, 3.6). Unused by a growth recipe.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "0")) int32 durationSeconds = 600;
    // §6 RequiredStationTag: the station must carry it (3.1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (Categories = "Station")) FGameplayTag requiredStationTag;

    // §6 bIsGrowthType (3.2): days, not seconds; Ready waits for a Harvest.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth") bool isGrowthType = false;
    // 3.5: growing days needed (Spring, Summer, Fall rollovers; the partial day at planting never counts).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1", EditCondition = "isGrowthType")) int32 growthDays = 3;

    // §6 bRepeatWhileInputAvailable (3.4): one unit of a fed stack per cycle, furnace and sawmill.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mode") bool repeatWhileInputAvailable = false;
    // PD10 (3.6): the input is a Portable Container holding inputItemId; at the end its WHOLE content becomes outputItemId.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mode") bool convertsContainerContents = false;
};
```

`Private/ProcessingFramework/DA_ProcessingRecipe.cpp`

```cpp
#include "ProcessingFramework/DA_ProcessingRecipe.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_ProcessingRecipe::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(recipeId.IsNone() || inputItemId.IsNone() || outputItemId.IsNone()){
        fail(TEXT("recipeId, inputItemId and outputItemId are required (B10 §6)."));
    }
    if(!requiredStationTag.IsValid()){
        fail(TEXT("requiredStationTag is required: a recipe runs only at a station that carries it (3.1)."));
    }
    if(!isGrowthType && durationSeconds <= 0){
        fail(TEXT("durationSeconds must be above zero for a timed recipe (PD7)."));
    }
    if(convertsContainerContents && (repeatWhileInputAvailable || isGrowthType)){
        fail(TEXT("a container recipe (boil) is a single timed job: no repeat mode, no growth (PD10)."));
    }
    if(isGrowthType && repeatWhileInputAvailable){
        fail(TEXT("a growth recipe is one seed, one crop (3.2): no repeat mode."));
    }
    // Cross-checks against the item catalog and between recipes: Awaken.Processing.Validate (PR15).
    return result;
}
#endif
```

### PR2.2 — Register the asset type (`Config/DefaultGame.ini`)

Under `[/Script/Engine.AssetManagerSettings]`, next to the `Recipe` line:

```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="ProcessingRecipe",AssetBaseClass="/Script/TheAwaken.DA_ProcessingRecipe",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Processing")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

### PR2.3 — Content (editor)

Items first (R01 content, `/Game/Awaken/Items`), only those missing: `RawFish`, `CookedFish`, `RawMeat`, `DriedMeat`, `UncleanWater`, `CleanWater` (two separate ids, B14 3.4), `Seed_Carrot`, `Carrot`, `Plank`, `IronOre`, `IronIngot`, and a Portable Container `Pot` (`categoryTag = Item.Category.Container`, instanced). On every raw input set `requiresProcessing = true` and `linkedProcessingRecipe` to its recipe id (R01 §3). Spoilage numbers are R01's (A100): raw fish and meat 24 h, cooked meat 72 h, dried food never spoils.

Recipes in `/Game/Awaken/Processing` (*Data Asset → DA_ProcessingRecipe*). Every number is a PLACEHOLDER (tune in testing):

| Asset | recipeId | input → output × qty | durationSeconds / growthDays | station | flags |
| --- | --- | --- | --- | --- | --- |
| `DA_Proc_CookFish` | `CookFish` | RawFish → CookedFish × 1 | 300 | `Station.HeatSource` | — |
| `DA_Proc_DryMeat` | `DryMeat` | RawMeat → DriedMeat × 1 | 14400 | `Station.DryingRack` | — |
| `DA_Proc_BoilWater` | `BoilWater` | UncleanWater → CleanWater | 600 (3.6) | `Station.HeatSource` | `convertsContainerContents` |
| `DA_Proc_GrowCarrot` | `GrowCarrot` | Seed_Carrot → Carrot × 3 | 4 days | `Station.SoilPlot` | `isGrowthType` |
| `DA_Proc_SawLog` | `SawLog` | Log → Plank × 4 | 120 | `Station.Sawmill` | `repeatWhileInputAvailable` |
| `DA_Proc_SmeltIron` | `SmeltIron` | IronOre → IronIngot × 1 | 600 | `Station.Furnace` | `repeatWhileInputAvailable` |

The stations are Building pieces (B01 content): a campfire Blueprint child of `ABuildingLightPieceActor` with a `UProcessingComponent` (`stationTags = Station.HeatSource`, `requiresLitHost = true`); a drying rack, a soil plot and a sawmill as Blueprint children of `AProcessingStationPieceActor` (PR11) with their tag; a furnace as a child of `ABuildingLightPieceActor` with the component (`Station.Furnace`, `requiresLitHost = true`). Each B01 piece definition points `pieceActorClass` at its Blueprint.

### Verify (Section 2)
*Tools → Data Validation* on `/Game/Awaken/Processing`: 0 errors; a recipe with no station tag, or a boil with repeat on, shows the error.

### Handoff
Recipes exist as data. Section 5 loads and indexes them; Section 15's `Awaken.Processing.Validate` cross-checks items.

---

# SECTION 3 — The Pure Rules (no world, unit-tested)

**Goal:** the arithmetic of a timed job (run, pause, resume, repeat, output room), of a growing day and of the heat end, as plain functions with tier-1 tests.
**Spec:** B10 3.3 (pause keeps progress, resumes), 3.4 (repeat until input used or output full), 3.5 (absolute times; fuel ends → pause at that moment, only whole units delivered, the unit in progress keeps its time; crops: Spring/Summer/Fall, not Snowy, the partial day does not count); Doc B01 3.7 (fuel with a timestamp).
**Depends on:** Section 1.

### Files

```
Public/ProcessingFramework/ProcessingMath.h      Private/ProcessingFramework/ProcessingMath.cpp      (new)
Private/ProcessingFramework/Tests/ProcessingMathTests.cpp                                            (new)
```

### PR3.1 — `ProcessingMath.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"

// What one advance did. Plain struct.
struct FS_ProcessingAdvanceResult{
    int32 completedNow = 0;
    bool isFinished = false;        // no input left
    bool pausedForHeat = false;     // 3.3, 3.5
    bool pausedForOutput = false;   // 3.4
};

// Options of a command. Tests and dev commands skip the player checks (range, state), never the rules.
struct FS_ProcessingCheckOptions{
    bool skipPlayerChecks = false;
};

// The pure rules of Doc B10. The subsystem calls these; ProcessingMathTests.cpp calls the same functions.
struct THEAWAKEN_API FProcessingMath{
    static constexpr int64 noLimit = TNumericLimits<int64>::Max();

    // 3.4 / 3.5: runs a timed job from its startTime to `to`, while the heat lasts (heatEndTime; noLimit = no heat needed),
    // finishing whole units of durationSeconds until the input is used up or completedUnits reaches outputCapacity.
    // Stops exactly at the heat's end with the unit in progress keeping its time. Inclusive: a unit that ends exactly at
    // `to` or at the heat's end is finished. Does nothing to a paused job.
    static FS_ProcessingAdvanceResult advance(FS_ActiveProcessingJob& job, int64 durationSeconds, int64 to, int64 heatEndTime, int32 outputCapacity);
    // 3.3: pauses at `at`, keeping progressSoFar.
    static void pause(FS_ActiveProcessingJob& job, int64 at, const FGameplayTag& reason);
    // 3.3: "resumes automatically once the requirement is satisfied again".
    static void resume(FS_ActiveProcessingJob& job, int64 at, int64 durationSeconds);
    // 3.5 (A95, A98, S3-F22): does the rollover that starts day `rolloverDay` count for a crop planted on `plantedDay`?
    static bool isGrowingDay(int64 rolloverDay, int64 plantedDay, E_Season season, bool isSnowy);
    // PD4: when the heat of a B01 light piece ends, from its record. Out: the moment it went out. Infinite: noLimit.
    static int64 heatEndTime(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime);
    // PD11: an output that finished at readyTime has spoiled by `now`.
    static bool isSpoiledAt(int64 readyTime, float spoilTimeHours, int64 now);
};
```

### PR3.2 — `ProcessingMath.cpp`

```cpp
#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "ItemInventoryFramework/InventoryTime.h"

FS_ProcessingAdvanceResult FProcessingMath::advance(FS_ActiveProcessingJob& job, int64 durationSeconds, int64 to, int64 heatEndTime, int32 outputCapacity){
    FS_ProcessingAdvanceResult result;
    if(job.remainingInputCount <= 0){
        result.isFinished = true;
        return result;
    }
    if(job.isPaused || durationSeconds <= 0){
        return result;
    }
    const int64 runUntil = FMath::Min(to, heatEndTime);
    int64 cursor = job.startTime;
    int64 progress = job.progressSoFar;
    while(job.remainingInputCount > 0 && job.completedUnits < outputCapacity){
        const int64 unitEnd = cursor + (durationSeconds - progress);
        if(unitEnd > runUntil){
            // The unit in progress keeps the time already done (A95, A106).
            progress += FMath::Max<int64>(0, runUntil - cursor);
            cursor = FMath::Max(cursor, runUntil);
            break;
        }
        cursor = unitEnd;
        progress = 0;
        job.remainingInputCount--;
        if(job.completedUnits == 0){
            job.oldestReadyTime = cursor;   // PD11
        }
        job.completedUnits++;
        result.completedNow++;
    }
    job.progressSoFar = progress;
    job.startTime = cursor;
    if(job.remainingInputCount <= 0){
        job.finishTime = cursor;
        result.isFinished = true;
        return result;
    }
    if(job.completedUnits >= outputCapacity){
        pause(job, cursor, T_Processing_Reason_OutputFull);   // 3.4: idles until the output is collected
        result.pausedForOutput = true;
        return result;
    }
    if(heatEndTime <= to){
        pause(job, cursor, T_Processing_Reason_HeatLost);     // 3.3, 3.5: at the moment the heat ended
        result.pausedForHeat = true;
        return result;
    }
    job.finishTime = cursor + (durationSeconds - progress);
    return result;
}

void FProcessingMath::pause(FS_ActiveProcessingJob& job, int64 at, const FGameplayTag& reason){
    job.isPaused = true;
    job.pausedAtTime = at;
    job.startTime = at;
    job.pauseReasonTag = reason;
}

void FProcessingMath::resume(FS_ActiveProcessingJob& job, int64 at, int64 durationSeconds){
    job.isPaused = false;
    job.pauseReasonTag = FGameplayTag();
    job.startTime = at;
    job.finishTime = at + FMath::Max<int64>(0, durationSeconds - job.progressSoFar);
}

bool FProcessingMath::isGrowingDay(int64 rolloverDay, int64 plantedDay, E_Season season, bool isSnowy){
    // S3-F22: the rollover that ends the partial day of planting (plantedDay + 1) never counts.
    if(rolloverDay < plantedDay + 2){
        return false;
    }
    // A95 UD25: Spring, Summer and Fall only; Winter and Snowy days do not count.
    return season != E_Season::Winter && !isSnowy;
}

int64 FProcessingMath::heatEndTime(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime){
    if(!isLit){
        return referenceGameTime;   // B01 3.7: an unlit light's record time is the moment it went out (PR4 makes a fuel-out exact)
    }
    if(!requiresFuel){
        return noLimit;
    }
    return referenceGameTime + static_cast<int64>(FMath::CeilToDouble(FMath::Max(0.0f, fuelAtReference)));
}

bool FProcessingMath::isSpoiledAt(int64 readyTime, float spoilTimeHours, int64 now){
    return spoilTimeHours > 0.0f && readyTime + InventoryTime::hoursToGameSeconds(spoilTimeHours) <= now;
}
```

### PR3.3 — Tier 1 tests (`ProcessingMathTests.cpp`)

```cpp
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ProcessingMathTestHelpers{
    FS_ActiveProcessingJob makeProcessingJob(int64 start, int32 units){
        FS_ActiveProcessingJob job;
        job.recipeId = TEXT("Test");
        job.startTime = start;
        job.remainingInputCount = units;
        return job;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathRunTest, "Awaken.Processing.Math.Run", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathRunTest::RunTest(const FString& Parameters){
    using namespace ProcessingMathTestHelpers;
    // A single unit of 100 s, started at 1000.
    FS_ActiveProcessingJob job = makeProcessingJob(1000, 1);
    FProcessingMath::advance(job, 100, 1050, FProcessingMath::noLimit, 1);
    TestEqual(TEXT("halfway: 50 s done"), job.progressSoFar, static_cast<int64>(50));
    TestEqual(TEXT("halfway: nothing finished"), job.completedUnits, 0);
    const FS_ProcessingAdvanceResult done = FProcessingMath::advance(job, 100, 1100, FProcessingMath::noLimit, 1);
    TestTrue(TEXT("exactly at the end: finished (inclusive)"), done.isFinished && job.completedUnits == 1);
    TestEqual(TEXT("ready at 1100"), job.oldestReadyTime, static_cast<int64>(1100));

    // Repeat mode: 5 units of 100 s, output room 3: three finish, then it idles for room (3.4).
    FS_ActiveProcessingJob furnace = makeProcessingJob(0, 5);
    const FS_ProcessingAdvanceResult full = FProcessingMath::advance(furnace, 100, 10000, FProcessingMath::noLimit, 3);
    TestTrue(TEXT("three units, then OutputFull"), full.completedNow == 3 && full.pausedForOutput && furnace.isPaused);
    TestEqual(TEXT("paused at the third finish"), furnace.pausedAtTime, static_cast<int64>(300));
    TestEqual(TEXT("two left"), furnace.remainingInputCount, 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathHeatTest, "Awaken.Processing.Math.Heat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathHeatTest::RunTest(const FString& Parameters){
    using namespace ProcessingMathTestHelpers;
    // 3.5 (A95 UD24): 4 units of 100 s; the fuel ends at 250 during a skip to 1000: two whole units, the third keeps 50 s.
    FS_ActiveProcessingJob job = makeProcessingJob(0, 4);
    const FS_ProcessingAdvanceResult step = FProcessingMath::advance(job, 100, 1000, 250, 10);
    TestTrue(TEXT("only the whole units completed until then"), step.completedNow == 2 && step.pausedForHeat);
    TestEqual(TEXT("paused at the moment the fuel ended"), job.pausedAtTime, static_cast<int64>(250));
    TestEqual(TEXT("the unit in progress keeps the time already cooked"), job.progressSoFar, static_cast<int64>(50));
    TestEqual(TEXT("the rest of the input stays in the job"), job.remainingInputCount, 2);
    FProcessingMath::advance(job, 100, 5000, FProcessingMath::noLimit, 10);
    TestEqual(TEXT("a paused job does not move"), job.completedUnits, 2);
    FProcessingMath::resume(job, 2000, 100);
    TestEqual(TEXT("relit at 2000: the unit finishes 50 s later"), job.finishTime, static_cast<int64>(2050));
    // The heat end of a B01 light record (PD4).
    TestEqual(TEXT("lit with 120 s of fuel at 500"), FProcessingMath::heatEndTime(true, true, 120.0f, 500), static_cast<int64>(620));
    TestEqual(TEXT("out since 700"), FProcessingMath::heatEndTime(false, true, 0.0f, 700), static_cast<int64>(700));
    TestEqual(TEXT("an infinite light"), FProcessingMath::heatEndTime(true, false, 0.0f, 700), FProcessingMath::noLimit);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProcessingMathGrowthTest, "Awaken.Processing.Math.Growth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FProcessingMathGrowthTest::RunTest(const FString& Parameters){
    // S3-F22: planted on day 10; the rollover into day 11 ends the partial day and never counts.
    TestFalse(TEXT("the partial day"), FProcessingMath::isGrowingDay(11, 10, E_Season::Spring, false));
    TestTrue(TEXT("the first full day"), FProcessingMath::isGrowingDay(12, 10, E_Season::Spring, false));
    TestTrue(TEXT("Summer and Fall count"), FProcessingMath::isGrowingDay(20, 10, E_Season::Summer, false) && FProcessingMath::isGrowingDay(20, 10, E_Season::Fall, false));
    TestFalse(TEXT("Winter does not"), FProcessingMath::isGrowingDay(20, 10, E_Season::Winter, false));
    TestFalse(TEXT("a Snowy day does not"), FProcessingMath::isGrowingDay(20, 10, E_Season::Fall, true));
    // PD11: a fish cooked at hour 0 with 72 h spoilage.
    TestFalse(TEXT("fresh at 71 h"), FProcessingMath::isSpoiledAt(0, 72.0f, 71 * 3600));
    TestTrue(TEXT("spoiled at 72 h"), FProcessingMath::isSpoiledAt(0, 72.0f, 72 * 3600));
    TestFalse(TEXT("an item that cannot spoil"), FProcessingMath::isSpoiledAt(0, 0.0f, 1000000));
    return true;
}

#endif
```

### Verify (Section 3)
`Awaken.Processing.Math`: 3/3 pass.

### Handoff
Every time rule exists once; nothing else re-implements it.

---

# SECTION 4 — The B01 Patch: a Fuel-Out Records Its Real Moment

**Goal:** when a fire's fuel ends during a sleep skip, B01's record says *when* it ended, not when the skip ended.
**Spec:** B10 3.5 (A95 UD24: "the job pauses at that moment and keeps its progress"; only whole units completed until then), A92; Doc B01 3.7; Doc R12 3.6 (`FD_TimeDue` passes the timer's own finish time "so an owner can compute its state exactly as of that moment, even during a skip"); PD5.
**Depends on:** Section 3, and the B01 guide's BU10.

This is a patch to **B01's files** (owner: Building, Yasir). It changes no Building rule.

### PR4.1 — Header (`BuildingSubsystem.h`, the BU10.2 protected block)

Replace the `extinguishLight` declaration with:

```cpp
    // raiseMessage false is never used today; kept so a restore could stay silent if the designer asks.
    // atGameTime: the moment the light went out. -1 = now. Doc B10 guide PR4: the fuel-out timer passes its own due time,
    // so a fuel that ends during a sleep skip is recorded at the moment it ended (B10 3.5, A95 UD24).
    void extinguishLight(const FGuid& pieceId, bool raiseMessage, int64 atGameTime = -1);
```

### PR4.2 — `BuildingSubsystemLights.cpp`

In `onExtinguishDue`, pass the due time:

```cpp
    if(getFuelRemaining(pieceId) <= KINDA_SMALL_NUMBER){
        extinguishLight(pieceId, true, gameTime);   // FuelRemaining reached zero AT gameTime (Doc B10 guide PR4)
    }else{
        scheduleExtinguish(pieceId);                // refuelled in between
    }
```

Change the definition line of `extinguishLight` to match the new declaration (no default value in the .cpp):

```cpp
void UBuildingSubsystem::extinguishLight(const FGuid& pieceId, bool raiseMessage, int64 atGameTime){
```

Then replace the first line of its body after the null check:

```cpp
    const int64 now = atGameTime >= 0 ? atGameTime : getGameTimeNow();
```

> What really happens in a sleep skip (R12 `executeSkip`): the due timers fire **before** the clock is published at the skip's end, so inside the callback `getGameTime()` still returns the pre-skip time. B01's `onExtinguishDue` therefore sees fuel left and reschedules; the rescheduled timer fires on the first tick after the skip with `gameTime` = its due time, and with this patch the recorded moment is that due time. Processing does not depend on that order: its own timer at `min(finish, heat end)` pauses the job from the lit record's arithmetic (PD4).

### Verify (Section 4)
B01's `Awaken.Building` "Lights" tests still pass. A dev check: light a campfire with 1200 s of fuel at t = 0, skip to t = 5000 with `Awaken.Time.SkipTo`; `getFuelRemaining` = 0 and the record's `savedGameTime` = 1200, not 5000.

### Handoff
Processing can read the exact moment any fire went out from B01's record.

---

# SECTION 5 — The Processing Subsystem Core

**Goal:** the host registry of every station with a job: recipes, records, the clock, the heat gate, the scheduler, the end-piece uses, the replicated view, the listeners and the World save.
**Spec:** B10 §2 (as replaced by 3.5, PD1), 3.3, 3.5 (record, server registry, one scheduler, unloaded areas computed from timestamps), §8, §9 (World save), A92 (in use / holds anything); Doc02 19.1 ("server only" + the component as the view), 19.4; Doc R13 3.4.
**Depends on:** Sections 2–4.

### Design rules this section enforces

- **One owner.** Only `UProcessingSubsystem` on the host changes a job. Components mirror it.
- **No tick.** A running station has one R12 timer at its next event; a paused or idle one has none; crops share one day-start timer (3.5, Doc02 19.4).
- **Records, not actors.** Every rule reads the record and B01's record, so an unloaded station finishes on time (3.5 D1).
- **An idle station costs nothing.** A record without a job is forgotten.

### Files

```
Public/ProcessingFramework/ProcessingSubsystem.h      Private/ProcessingFramework/ProcessingSubsystem.cpp      (new)
```

### PR5.1 — `ProcessingSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/00Enums/E_ProcessingFramework.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "ProcessingSubsystem.generated.h"

class APawn;
class APlayerState;
class UDA_ProcessingRecipe;
class UProcessingComponent;
struct FS_BuildLightMessage;
struct FS_BuildPieceMessage;

// PD1: the host registry of B10 3.5. One record per station that has a job; the R13 World participant; the scheduler client.
// UProcessingComponent is the entry point and the replicated view of a loaded station.
UCLASS()
class THEAWAKEN_API UProcessingSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    inline static constexpr int32 currentSnapshotVersion = 1;

    static UProcessingSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    // ---- IBPI_SaveParticipant (Doc R13). Key Processing.World, World scope (R13 3.4: "processing jobs, soil plots and crop growth") ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

    // ---- recipes (PR2). Loaded on every machine ----
    const UDA_ProcessingRecipe* getRecipe(FName recipeId) const;
    // The recipe for that item at a station with those tags. isContainerInput: the item is the content of a Portable Container.
    const UDA_ProcessingRecipe* findRecipe(FName processedItemId, const FGameplayTagContainer& stationTags, bool isContainerInput) const;
    void registerRecipe(UDA_ProcessingRecipe* recipe);
    void resetRecipesForTest();
    // Awaken.Processing.Validate (PR15).
    void validateRecipes(TArray<FString>& outErrors) const;

    // ---- stations ----
    // Host: the component of a loaded station reports itself (PR6).
    void onStationLoaded(UProcessingComponent* station);
    void onStationUnloaded(UProcessingComponent* station);
    const FS_ProcessingStationRecord* findStation(const FGuid& stationId) const;
    int32 getActiveJobCount() const;
    // §4.1 GetJobProgress. Host: from the record. Any machine: makeProgress from a replicated view.
    FS_ProcessingProgress getJobProgress(const FGuid& stationId) const;
    FS_ProcessingProgress makeProgress(const FS_ProcessingJobView& view, int64 atTime) const;
    // PD4: the moment the station's heat ends (noLimit = no heat needed; a past time = it is out).
    int64 getHeatEndTime(const FS_ProcessingStationRecord& record) const;
    int64 getHeatEndTimeFor(const FGuid& stationId, bool requiresLitHost) const;

    // ---- §4.1 commands (host). Nothing changes on a refusal (Doc02 §6) ----
    // PR7. BeginJob(InputItemInstance): checks, then starts or tops up the job with an entry the caller already owns.
    // On a refusal the entry stays the caller's.
    FS_ProcessingResult beginJob(UProcessingComponent* station, const FS_InventoryEntry& input);
    // PR7. Takes the item out of the bag (PD9). quantity < 1 = as much as the recipe takes.
    FS_ProcessingResult insertFromBag(APlayerState* player, UProcessingComponent* station, const FS_ItemRef& ref, int32 quantity, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR7. The item in the active carry slot (a log for the sawmill).
    FS_ProcessingResult insertCarried(APawn* pawn, UProcessingComponent* station, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR7. Read-only, every machine (a client checks what it can see).
    FGameplayTag checkInsert(const UProcessingComponent* station, const FS_InventoryEntry& input, const UDA_ProcessingRecipe*& outRecipe, int32& outUnits) const;
    // PR10. CollectJob / Harvest.
    FS_ProcessingResult collectJob(APlayerState* player, UProcessingComponent* station, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR11. The press on a station actor: collect or harvest when something is ready, otherwise insert (PD12).
    FS_ProcessingResult handleStationPress(UProcessingComponent* station, APawn* pawn);
    FGameplayTag checkStationPress(const UProcessingComponent* station, const APawn* pawn) const;

    // ---- the clock (PD6) ----
    // R12 game time (through Building, so B01's testGameTime drives tests too).
    int64 now() const;
    // R12's day count; tests set testDay.
    int64 currentDay() const;
    TOptional<int64> testDay;
    // Tests and dev: every timed station advanced to `time`.
    void processDueAt(int64 time);
    // PR9. The 05:00 rollover that starts day rolloverDay; R12's day-start timer calls it, tests call it directly.
    void processGrowingDay(int64 rolloverDay, E_Season season, bool isSnowy, int64 dayStartTime);

protected:
    bool isServer() const;
    void loadAllRecipes();
    // Message listeners, lazily: the bare automation world has no message router when world subsystems initialise.
    void ensureListeners();
    FS_ProcessingStationRecord& findOrAddStation(const UProcessingComponent& station);
    UProcessingComponent* findLoadedStation(const FGuid& stationId) const;

    // ---- after every change: uses (A92), the view (PD17), the timer, forget an idle record ----
    void afterChange(const FGuid& stationId);
    void updateUses(const FS_ProcessingStationRecord& record, bool hasJob) const;
    void syncView(const FS_ProcessingStationRecord& record) const;
    FS_ProcessingJobView makeView(const FS_ProcessingStationRecord& record) const;
    static FGameplayTag stateOf(const FS_ActiveProcessingJob& job);
    void scheduleStation(const FS_ProcessingStationRecord& record);
    void cancelStationTimer(const FGuid& stationId);
    void onStationDue(const FS_TimerHandle& handle, int64 gameTime);
    void scheduleDayStart();
    void raiseJobMessage(const FGameplayTag& channel, const FGuid& stationId, FName recipeId, const FGameplayTag& reason) const;
    // PD18: after a restore, once every World participant has restored.
    void catchUpAll();

    // ---- PR7 ----
    void startOrTopUp(UProcessingComponent* station, const UDA_ProcessingRecipe& recipe, const FS_InventoryEntry& entry, int32 units);
    FGameplayTag checkPlayerNear(const APawn* pawn, const UProcessingComponent* station) const;
    // ---- PR8 ----
    void advanceStation(const FGuid& stationId, int64 time);
    void convertContainerContents(const FS_ActiveProcessingJob& job, const UDA_ProcessingRecipe& recipe) const;
    void onLightMessage(FGameplayTag channel, const FS_BuildLightMessage& message);
    // ---- PR9 ----
    void onDayStartDue(const FS_TimerHandle& handle, int64 gameTime);
    // ---- PR12 ----
    void onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message);
    void dropStationItems(const FS_ProcessingStationRecord& record, const FVector& location) const;

    UPROPERTY() TMap<FName, TObjectPtr<UDA_ProcessingRecipe>> recipes;
    TMultiMap<FName, FName> recipesByInput;
    TMap<FGuid, FS_ProcessingStationRecord> stations;
    TMap<FGuid, TWeakObjectPtr<UProcessingComponent>> loadedStations;
    TMap<FGuid, FS_TimerHandle> stationTimers;
    TMap<FGuid, FGuid> stationOfTimer;
    FS_TimerHandle dayTimer;
    bool hasDayTimer = false;
    FGameplayMessageListenerHandle litHandle;
    FGameplayMessageListenerHandle extinguishedHandle;
    FGameplayMessageListenerHandle collapsedHandle;
    FGameplayMessageListenerHandle destroyedHandle;
};
```

### PR5.2 — `ProcessingSubsystem.cpp` (core)

```cpp
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- lifecycle

UProcessingSubsystem* UProcessingSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UProcessingSubsystem>() : nullptr;
}

bool UProcessingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UProcessingSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // Building first: the heat gate reads its records, the listeners hear its messages.
    Collection.InitializeDependency<UBuildingSubsystem>();
    loadAllRecipes();
    ensureListeners();
    PROCESSING_LOG(Log, this, "Processing framework started (%d recipe(s))", recipes.Num());
}

void UProcessingSubsystem::OnWorldBeginPlay(UWorld& InWorld){
    Super::OnWorldBeginPlay(InWorld);
    ensureListeners();
    USaveSubsystem* save = InWorld.GetGameInstance() != nullptr ? InWorld.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr && isServer()){
        save->registerParticipant(this);   // Doc R13 3.4: Processing jobs are World state
    }
}

void UProcessingSubsystem::Deinitialize(){
    const UWorld* world = GetWorld();
    USaveSubsystem* save = (world != nullptr && world->GetGameInstance() != nullptr) ? world->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr;
    if(save != nullptr){
        save->unregisterParticipant(this);
    }
    litHandle.Unregister();
    extinguishedHandle.Unregister();
    collapsedHandle.Unregister();
    destroyedHandle.Unregister();
    TArray<FGuid> ids;
    stationTimers.GetKeys(ids);
    for(const FGuid& id : ids){
        cancelStationTimer(id);
    }
    stations.Reset();
    loadedStations.Reset();
    Super::Deinitialize();
}

bool UProcessingSubsystem::isServer() const{
    return UBFL_Inventory::isServerWorld(this);
}

void UProcessingSubsystem::ensureListeners(){
    UWorld* world = GetWorld();
    if(litHandle.IsValid() || world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    // 3.3: the heat gate (B01 3.7 messages). PD16: a station lost by collapse or damage.
    litHandle = router.RegisterListener(T_Building_Light_Lit.GetTag(), this, &UProcessingSubsystem::onLightMessage);
    extinguishedHandle = router.RegisterListener(T_Building_Light_Extinguished.GetTag(), this, &UProcessingSubsystem::onLightMessage);
    collapsedHandle = router.RegisterListener(T_Building_Piece_Collapsed.GetTag(), this, &UProcessingSubsystem::onPieceLost);
    destroyedHandle = router.RegisterListener(T_Building_Piece_Destroyed.GetTag(), this, &UProcessingSubsystem::onPieceLost);
}

// ---------------------------------------------------------------- recipes

void UProcessingSubsystem::loadAllRecipes(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_ProcessingRecipe::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerRecipe(Cast<UDA_ProcessingRecipe>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UProcessingSubsystem::registerRecipe(UDA_ProcessingRecipe* recipe){
    if(recipe == nullptr || recipe->recipeId.IsNone()){
        PROCESSING_LOG(Error, this, "A processing recipe without recipeId was not registered (%s)", *GetNameSafe(recipe));
        return;
    }
    if(recipes.Contains(recipe->recipeId)){
        PROCESSING_LOG(Error, this, "Duplicate processing recipe %s: %s was not registered", *recipe->recipeId.ToString(), *recipe->GetName());
        return;
    }
    recipes.Add(recipe->recipeId, recipe);
    recipesByInput.Add(recipe->inputItemId, recipe->recipeId);
}

void UProcessingSubsystem::resetRecipesForTest(){
    recipes.Reset();
    recipesByInput.Reset();
}

const UDA_ProcessingRecipe* UProcessingSubsystem::getRecipe(FName recipeId) const{
    const TObjectPtr<UDA_ProcessingRecipe>* found = recipes.Find(recipeId);
    return found != nullptr ? found->Get() : nullptr;
}

const UDA_ProcessingRecipe* UProcessingSubsystem::findRecipe(FName processedItemId, const FGameplayTagContainer& stationTags, bool isContainerInput) const{
    TArray<FName> candidates;
    recipesByInput.MultiFind(processedItemId, candidates);
    for(const FName& recipeId : candidates){
        const UDA_ProcessingRecipe* recipe = getRecipe(recipeId);
        if(recipe != nullptr && recipe->convertsContainerContents == isContainerInput && stationTags.HasTag(recipe->requiredStationTag)){
            return recipe;   // 3.1: "inserting a compatible input looks up the matching recipe"
        }
    }
    return nullptr;
}

void UProcessingSubsystem::validateRecipes(TArray<FString>& outErrors) const{
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    if(catalog == nullptr){
        outErrors.Add(TEXT("Processing: no item catalog, nothing can be checked"));
        return;
    }
    TSet<FString> pairs;
    for(const TPair<FName, TObjectPtr<UDA_ProcessingRecipe>>& pair : recipes){
        const UDA_ProcessingRecipe* recipe = pair.Value;
        if(recipe == nullptr){
            continue;
        }
        if(catalog->getDefinition(recipe->inputItemId) == nullptr || catalog->getDefinition(recipe->outputItemId) == nullptr){
            outErrors.Add(FString::Printf(TEXT("recipe %s names an item that does not exist (Doc02 19.8)"), *pair.Key.ToString()));
        }
        // Two recipes for the same input at the same station kind would make the lookup ambiguous.
        const FString key = FString::Printf(TEXT("%s|%s|%d"), *recipe->inputItemId.ToString(), *recipe->requiredStationTag.ToString(), recipe->convertsContainerContents ? 1 : 0);
        if(pairs.Contains(key)){
            outErrors.Add(FString::Printf(TEXT("recipe %s: another recipe already takes %s at %s"), *pair.Key.ToString(), *recipe->inputItemId.ToString(), *recipe->requiredStationTag.ToString()));
        }
        pairs.Add(key);
    }
    // PD3: a loaded heat station must be a B01 light piece, or it is never heated.
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    for(const TPair<FGuid, TWeakObjectPtr<UProcessingComponent>>& loaded : loadedStations){
        const UProcessingComponent* station = loaded.Value.Get();
        if(station == nullptr || !station->requiresLitHost){
            continue;
        }
        const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(loaded.Key) : nullptr;
        const UDA_BuildingPieceDefinition* definition = piece != nullptr ? building->getPieceDefinition(piece->definitionId) : nullptr;
        if(definition == nullptr || !definition->emitsLight){
            outErrors.Add(FString::Printf(TEXT("station %s requiresLitHost but is not a B01 light piece: it is never heated (PD3)"), *GetNameSafe(station->GetOwner())));
        }
    }
    // R01 §3: an item that must be processed names a recipe that exists and takes it.
    for(const TPair<FName, TObjectPtr<UDA_ItemDefinition>>& item : catalog->getAllDefinitions()){
        if(item.Value == nullptr || !item.Value->requiresProcessing){
            continue;
        }
        const UDA_ProcessingRecipe* linked = getRecipe(item.Value->linkedProcessingRecipe);
        if(linked == nullptr || linked->inputItemId != item.Key){
            outErrors.Add(FString::Printf(TEXT("item %s requiresProcessing but linkedProcessingRecipe '%s' does not take it"), *item.Key.ToString(), *item.Value->linkedProcessingRecipe.ToString()));
        }
    }
}

// ---------------------------------------------------------------- stations

void UProcessingSubsystem::onStationLoaded(UProcessingComponent* station){
    if(station == nullptr || !station->getStationId().IsValid()){
        return;
    }
    const FGuid stationId = station->getStationId();
    loadedStations.Add(stationId, station);
    if(FS_ProcessingStationRecord* record = stations.Find(stationId)){
        updateUses(*record, record->job.hasJob());   // a station that streams in or is restored: in use again (A92)
        syncView(*record);
    }else{
        station->setJobView(FS_ProcessingJobView());
    }
}

void UProcessingSubsystem::onStationUnloaded(UProcessingComponent* station){
    if(station != nullptr){
        loadedStations.Remove(station->getStationId());   // the record stays: an unloaded station keeps working (3.5)
    }
}

FS_ProcessingStationRecord& UProcessingSubsystem::findOrAddStation(const UProcessingComponent& station){
    const FGuid stationId = station.getStationId();
    FS_ProcessingStationRecord& record = stations.FindOrAdd(stationId);
    // PD3: the loaded component is the source of the station's data; the record keeps it for when it is unloaded.
    record.stationId = stationId;
    record.stationTags = station.stationTags;
    record.requiresLitHost = station.requiresLitHost;
    record.outputCapacity = FMath::Max(1, station.outputCapacity);
    record.isBuildingPiece = Cast<ABuildingPieceActor>(station.GetOwner()) != nullptr;
    if(const AActor* owner = station.GetOwner()){
        record.location = owner->GetActorLocation();
    }
    return record;
}

const FS_ProcessingStationRecord* UProcessingSubsystem::findStation(const FGuid& stationId) const{
    return stations.Find(stationId);
}

UProcessingComponent* UProcessingSubsystem::findLoadedStation(const FGuid& stationId) const{
    const TWeakObjectPtr<UProcessingComponent>* found = loadedStations.Find(stationId);
    return found != nullptr ? found->Get() : nullptr;
}

int32 UProcessingSubsystem::getActiveJobCount() const{
    return stations.Num();
}

FGameplayTag UProcessingSubsystem::stateOf(const FS_ActiveProcessingJob& job){
    if(!job.hasJob()){
        return FGameplayTag();
    }
    if(job.remainingInputCount <= 0){
        return T_Processing_State_Ready;
    }
    return job.isPaused ? T_Processing_State_Paused : T_Processing_State_InProgress;
}

FS_ProcessingJobView UProcessingSubsystem::makeView(const FS_ProcessingStationRecord& record) const{
    const FS_ActiveProcessingJob& job = record.job;
    const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
    FS_ProcessingJobView view;
    view.recipeId = job.recipeId;
    view.stateTag = stateOf(job);
    view.pauseReasonTag = job.pauseReasonTag;
    view.startTime = job.startTime;
    view.finishTime = job.finishTime;
    view.progressSoFar = job.progressSoFar;
    view.durationSeconds = recipe != nullptr ? recipe->durationSeconds : 0;
    view.completedUnits = job.completedUnits;
    view.remainingInputCount = job.remainingInputCount;
    view.growingDaysLeft = job.growingDaysLeft;
    return view;
}

FS_ProcessingProgress UProcessingSubsystem::makeProgress(const FS_ProcessingJobView& view, int64 atTime) const{
    FS_ProcessingProgress progress;
    progress.stateTag = view.stateTag;
    progress.completedUnits = view.completedUnits;
    progress.remainingInputCount = view.remainingInputCount;
    progress.growingDaysLeft = view.growingDaysLeft;
    const UDA_ProcessingRecipe* recipe = getRecipe(view.recipeId);
    if(recipe == nullptr){
        return progress;
    }
    if(recipe->isGrowthType){
        progress.fraction = view.stateTag == T_Processing_State_Ready ? 1.0f : 1.0f - static_cast<float>(view.growingDaysLeft) / static_cast<float>(FMath::Max(1, recipe->growthDays));
        return progress;
    }
    if(view.durationSeconds > 0 && view.remainingInputCount > 0){
        const bool isRunning = view.stateTag == T_Processing_State_InProgress;
        const int64 done = FMath::Min<int64>(view.durationSeconds, view.progressSoFar + (isRunning ? FMath::Max<int64>(0, atTime - view.startTime) : 0));
        progress.fraction = static_cast<float>(done) / static_cast<float>(view.durationSeconds);
        progress.secondsLeft = view.durationSeconds - done;
    }else if(view.stateTag == T_Processing_State_Ready){
        progress.fraction = 1.0f;
    }
    return progress;
}

FS_ProcessingProgress UProcessingSubsystem::getJobProgress(const FGuid& stationId) const{
    const FS_ProcessingStationRecord* record = findStation(stationId);
    return record != nullptr ? makeProgress(makeView(*record), now()) : FS_ProcessingProgress();
}

// ---------------------------------------------------------------- the heat gate (PD4)

int64 UProcessingSubsystem::getHeatEndTimeFor(const FGuid& stationId, bool requiresLitHost) const{
    if(!requiresLitHost){
        return FProcessingMath::noLimit;
    }
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(stationId) : nullptr;
    const UDA_BuildingPieceDefinition* definition = piece != nullptr ? building->getPieceDefinition(piece->definitionId) : nullptr;
    if(definition == nullptr || !definition->emitsLight){
        return 0;   // a heat station whose piece is no light (or no piece at all, PD2 kind 1): never heated. Awaken.Processing.Validate flags it
    }
    // B01 3.7: the fuel is stored with a timestamp. Read from the RECORD, so an unloaded campfire still gates (3.5).
    return FProcessingMath::heatEndTime(piece->isLit, definition->requiresFuel, piece->currentFuelRemaining, piece->savedGameTime);
}

int64 UProcessingSubsystem::getHeatEndTime(const FS_ProcessingStationRecord& record) const{
    return getHeatEndTimeFor(record.stationId, record.requiresLitHost);
}

// ---------------------------------------------------------------- the clock (PD6)

int64 UProcessingSubsystem::now() const{
    if(const UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        return building->getGameTimeNow();   // R12's GameTime, or B01's testGameTime in tests
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? time->getGameTime() : 0;
}

int64 UProcessingSubsystem::currentDay() const{
    if(testDay.IsSet()){
        return testDay.GetValue();
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? time->getDaysPassed() : 0;
}

void UProcessingSubsystem::processDueAt(int64 time){
    TArray<FGuid> ids;
    stations.GetKeys(ids);
    for(const FGuid& id : ids){
        advanceStation(id, time);
    }
}

void UProcessingSubsystem::scheduleStation(const FS_ProcessingStationRecord& record){
    cancelStationTimer(record.stationId);
    const FS_ActiveProcessingJob& job = record.job;
    const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
    if(!job.hasJob() || job.isPaused || job.remainingInputCount <= 0 || recipe == nullptr || recipe->isGrowthType){
        return;   // nothing runs: no timer (§2, 3.5)
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(time == nullptr){
        return;   // automation worlds without R12: the test calls processDueAt
    }
    // The next event: the unit's finish, or the heat's end if that comes first (3.5, Doc02 19.4).
    const int64 next = FMath::Min(job.finishTime, getHeatEndTime(record));
    const FS_TimerHandle handle = time->scheduleAt(next, FD_TimeDue::CreateUObject(this, &UProcessingSubsystem::onStationDue));
    stationTimers.Add(record.stationId, handle);
    stationOfTimer.Add(handle.id, record.stationId);
}

void UProcessingSubsystem::cancelStationTimer(const FGuid& stationId){
    FS_TimerHandle handle;
    if(stationTimers.RemoveAndCopyValue(stationId, handle)){
        stationOfTimer.Remove(handle.id);
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(handle);
        }
    }
}

void UProcessingSubsystem::onStationDue(const FS_TimerHandle& handle, int64 gameTime){
    FGuid stationId;
    if(!stationOfTimer.RemoveAndCopyValue(handle.id, stationId)){
        return;
    }
    stationTimers.Remove(stationId);
    advanceStation(stationId, gameTime);   // the timer's own time: exact during a sleep skip (R12 3.6)
}

void UProcessingSubsystem::scheduleDayStart(){
    if(hasDayTimer){
        return;
    }
    bool hasGrowingCrop = false;
    for(const TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        const UDA_ProcessingRecipe* recipe = getRecipe(pair.Value.job.recipeId);
        if(recipe != nullptr && recipe->isGrowthType && pair.Value.job.remainingInputCount > 0){
            hasGrowingCrop = true;
            break;
        }
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!hasGrowingCrop || time == nullptr){
        return;
    }
    // One shared timer for every crop: the next 05:00 rollover (3.5, A106 S3-F22).
    dayTimer = time->scheduleAtDayStart(time->getDaysPassed() + 1, FD_TimeDue::CreateUObject(this, &UProcessingSubsystem::onDayStartDue));
    hasDayTimer = true;
}

// ---------------------------------------------------------------- after every change

void UProcessingSubsystem::afterChange(const FGuid& stationId){
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    if(record == nullptr){
        cancelStationTimer(stationId);
        return;
    }
    // A copy: setJobView raises a Blueprint event that may call back into this subsystem and change the map.
    const FS_ProcessingStationRecord current = *record;
    const bool hasJob = current.job.hasJob();
    updateUses(current, hasJob);
    syncView(current);
    scheduleStation(current);
    if(!hasJob){
        stations.Remove(stationId);   // an idle station costs nothing (§2)
        cancelStationTimer(stationId);
    }
    scheduleDayStart();
}

void UProcessingSubsystem::updateUses(const FS_ProcessingStationRecord& record, bool hasJob) const{
    const UProcessingComponent* station = findLoadedStation(record.stationId);
    ABuildingPieceActor* piece = station != nullptr ? Cast<ABuildingPieceActor>(station->GetOwner()) : nullptr;
    if(piece == nullptr){
        return;   // not a Building piece, or not loaded: nobody can demolish it by hand now
    }
    // A92: hand demolition is refused while a job runs (InUse) or while the station holds anything (NotEmpty), Doc B01 BD12.
    const bool isRunning = hasJob && !record.job.isPaused && record.job.remainingInputCount > 0;
    piece->unregisterUse(T_Processing_State_InProgress, piece);
    if(isRunning){
        piece->registerUse(T_Processing_State_InProgress, piece);
    }
    piece->setHolding(T_Processing_State_Ready, hasJob);
}

void UProcessingSubsystem::syncView(const FS_ProcessingStationRecord& record) const{
    if(UProcessingComponent* station = findLoadedStation(record.stationId)){
        station->setJobView(record.job.hasJob() ? makeView(record) : FS_ProcessingJobView());
    }
}

void UProcessingSubsystem::raiseJobMessage(const FGameplayTag& channel, const FGuid& stationId, FName recipeId, const FGameplayTag& reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_ProcessingJobMessage message;
    message.recipeId = recipeId;
    message.stationId = stationId;
    message.reasonTag = reason;
    if(const UProcessingComponent* station = findLoadedStation(stationId)){
        message.hostActor = station->GetOwner();
    }
    // The host's own copy; clients raise the same message from the replicated view (PD17).
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------- save (Doc R13)

FName UProcessingSubsystem::getSaveKey_Implementation() const{
    return TEXT("Processing.World");   // never rename after release (Doc02 19.3)
}

E_SaveScope UProcessingSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UProcessingSubsystem::getSnapshotVersion_Implementation() const{
    return currentSnapshotVersion;
}

APlayerState* UProcessingSubsystem::getSaveOwner_Implementation() const{
    return nullptr;   // World scope
}

bool UProcessingSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    // Query (Doc02 §4): the records as they are. Their timestamps carry the state; nothing is advanced here.
    FS_ProcessingWorldSnapshot data;
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    for(const TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        FS_ProcessingStationRecord& saved = data.stations.Add_GetRef(pair.Value);
        // PD10: a pot in a job is under no R01 World root, so its content travels in this record.
        const FGuid& containedId = saved.job.inputEntry.state.containedInventoryId;
        const UInventoryData* contents = (registry != nullptr && containedId.IsValid()) ? registry->findInventory(containedId) : nullptr;
        saved.job.containerContents = contents != nullptr ? contents->getEntries() : TArray<FS_InventoryEntry>();
    }
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool UProcessingSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_ProcessingWorldSnapshot* data = snapshot.GetPtr<FS_ProcessingWorldSnapshot>();
    if(data == nullptr){
        return false;
    }
    TArray<FGuid> ids;
    stationTimers.GetKeys(ids);
    for(const FGuid& id : ids){
        cancelStationTimer(id);
    }
    if(hasDayTimer){
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(dayTimer);
        }
        hasDayTimer = false;
    }
    stations.Reset();
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    for(const FS_ProcessingStationRecord& record : data->stations){
        if(record.job.hasJob() && record.stationId.IsValid()){
            if(getRecipe(record.job.recipeId) == nullptr){
                PROCESSING_LOG(Warning, this, "Restore: station %s had a job of the unknown recipe %s; skipped (R13 3.11)", *record.stationId.ToString(), *record.job.recipeId.ToString());
                continue;
            }
            stations.Add(record.stationId, record);
            // PD10: rebuild the content of a pot in a job (R01 did not save it). Forced: it held exactly this before.
            UInventoryData* contents = (registry != nullptr && record.job.inputEntry.state.containedInventoryId.IsValid()) ? registry->getContainedInventory(record.job.inputEntry, true) : nullptr;
            if(contents != nullptr && contents->isEmpty()){
                for(const FS_InventoryEntry& entry : record.job.containerContents){
                    if(entry.instanceId.IsValid()){
                        contents->addInstanceForced(entry);
                    }else{
                        contents->addStackForced(entry.itemId, entry.totalQuantity, entry.spoilAtTime);
                    }
                }
            }
        }
    }
    // PD18: the heat gate reads Building's records, which may restore after this participant. Catch up on the next tick.
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimerForNextTick(this, &UProcessingSubsystem::catchUpAll);
    }
    PROCESSING_LOG(Log, this, "Restored %d station job(s)", stations.Num());
    return true;
}

bool UProcessingSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // no step exists yet: a file of another version is refused
}

bool UProcessingSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}

void UProcessingSubsystem::catchUpAll(){
    TArray<FGuid> ids;
    stations.GetKeys(ids);
    const int64 time = now();
    for(const FGuid& id : ids){
        advanceStation(id, time);   // a timed job: anything that finished in between; a crop: only its view, uses and timers
    }
}
```

### PR5.3 — TEMPORARY bodies (end of `ProcessingSubsystem.cpp`)

The listeners and the timer already call these. Sections 8, 9 and 12 delete them and add the real ones in their own files.

```cpp
// ---- TEMPORARY: deleted by PR8.2, PR9.1 and PR12.1 ----
void UProcessingSubsystem::advanceStation(const FGuid& stationId, int64 time){
}

void UProcessingSubsystem::onLightMessage(FGameplayTag channel, const FS_BuildLightMessage& message){
}

void UProcessingSubsystem::processGrowingDay(int64 rolloverDay, E_Season season, bool isSnowy, int64 dayStartTime){
}

void UProcessingSubsystem::onDayStartDue(const FS_TimerHandle& handle, int64 gameTime){
}

void UProcessingSubsystem::onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message){
}

void UProcessingSubsystem::dropStationItems(const FS_ProcessingStationRecord& record, const FVector& location) const{
}
```

> `ProcessingSubsystem.cpp` includes `ProcessingComponent.h`, which Section 6 fills. Write Sections 5 and 6, then compile once.

### Verify (Sections 5 and 6 together)
PIE: `LogAwakenProcessing: [Host] Processing framework started (6 recipe(s))`. `UProcessingSubsystem::get(world)->findRecipe(TEXT("RawFish"), {Station.HeatSource}, false)` returns `CookFish`.

### Handoff
The registry, the clock, the heat gate and the save exist. No job can start yet.

---

# SECTION 6 — The Station Component

**Goal:** the component on every station actor: its identity, its data, the replicated job view, `getJobProgress` on any machine, and the three §7 messages raised locally on clients.
**Spec:** B10 §4.1 (`GetJobProgress`), §5 (`Processing.State.*`), §7 (local on every machine), §8 (start + duration, not streamed progress); Doc02 19.2; PD2, PD3, PD17.
**Depends on:** Section 5 (build together).

### Networking of this component (Doc02 19.1)

| Property | Replication | Why |
| --- | --- | --- |
| `jobView` (`FS_ProcessingJobView`) | `COND_None`, RepNotify | every machine shows the job (UI, steam, crop stage); a late joiner gets it on spawn |
| `stationTags`, `requiresLitHost`, capacities | not replicated (class defaults: identical everywhere, Doc00 §5) | data |

### PR6.1 — `ProcessingComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "ProcessingComponent.generated.h"

// B10 §4.1: the processing station on any station or plot actor (PD3: a Blueprint child of a B01 piece actor carries it).
// The host registry (UProcessingSubsystem) owns the job; this component is its entry point and its replicated view.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProcessingComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UProcessingComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    static UProcessingComponent* findOn(const AActor* actor);

    // PD2: the owning Building piece's id, or stationId for a station that is not a piece.
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FGuid getStationId() const;
    // §4.1 GetJobProgress: current progress and Ready/InProgress/Paused, on any machine, from the view and the game clock.
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FS_ProcessingProgress getJobProgress() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Processing") FS_ProcessingJobView getJobView() const;
    // Host, from the subsystem.
    void setJobView(const FS_ProcessingJobView& newView);

    // ---- station data (PD3). Copied into the record when a job starts, so an unloaded station keeps them ----
    // 3.1: what this station satisfies (Station.HeatSource, DryingRack, SoilPlot, Sawmill, Furnace).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (Categories = "Station")) FGameplayTagContainer stationTags;
    // 3.3: a heat source. The OWNING piece must be a B01 light piece; its lit state and fuel gate the job.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") bool requiresLitHost = false;
    // PD9: the most input units a repeat job holds (a furnace's feed).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "1")) int32 inputCapacity = 10;
    // PD8 (3.4): finished units waiting before a repeat job idles. A single-shot job always holds one.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "1")) int32 outputCapacity = 10;
    // PD2: ONLY for a station that is not a Building piece (designer-placed, Doc02 19.3 kind 1). Set in the editor.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station") FGuid stationId;

    // Every machine, after the view changed.
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Processing") FD_ProcessingJobChanged onJobChanged;

protected:
    UFUNCTION()
    void OnRep_jobView(const FS_ProcessingJobView& previousView);

    // PD17: JobStarted, JobReady, JobInterrupted raised on this machine from the change of the view.
    void raiseLocalChanges(const FS_ProcessingJobView& previousView) const;

    UPROPERTY(ReplicatedUsing = OnRep_jobView) FS_ProcessingJobView jobView;
};
```

### PR6.2 — `ProcessingComponent.cpp`

```cpp
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Net/UnrealNetwork.h"

UProcessingComponent::UProcessingComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UProcessingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UProcessingComponent, jobView);
}

void UProcessingComponent::BeginPlay(){
    Super::BeginPlay();
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UProcessingSubsystem* processing = UProcessingSubsystem::get(this)){
            processing->onStationLoaded(this);   // a restored or streamed-in station gets its job view and its uses
        }
    }
}

void UProcessingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        if(UProcessingSubsystem* processing = UProcessingSubsystem::get(this)){
            processing->onStationUnloaded(this);   // the record stays (3.5)
        }
    }
    Super::EndPlay(EndPlayReason);
}

UProcessingComponent* UProcessingComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UProcessingComponent>() : nullptr;
}

FGuid UProcessingComponent::getStationId() const{
    if(const ABuildingPieceActor* piece = Cast<ABuildingPieceActor>(GetOwner())){
        return piece->getPieceId();   // set from the record before BeginPlay (B01 BU4)
    }
    return stationId;
}

FS_ProcessingProgress UProcessingComponent::getJobProgress() const{
    const UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    return processing != nullptr ? processing->makeProgress(jobView, processing->now()) : FS_ProcessingProgress();
}

FS_ProcessingJobView UProcessingComponent::getJobView() const{
    return jobView;
}

void UProcessingComponent::setJobView(const FS_ProcessingJobView& newView){
    jobView = newView;
    if(AActor* owner = GetOwner()){
        owner->ForceNetUpdate();   // a start time that arrives late shows a wrong bar: send it now
    }
    onJobChanged.Broadcast(this);
}

void UProcessingComponent::OnRep_jobView(const FS_ProcessingJobView& previousView){
    raiseLocalChanges(previousView);
    onJobChanged.Broadcast(this);
}

void UProcessingComponent::raiseLocalChanges(const FS_ProcessingJobView& previousView) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_ProcessingJobMessage message;
    message.recipeId = jobView.recipeId;
    message.hostActor = GetOwner();
    message.stationId = getStationId();
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    if(previousView.recipeId.IsNone() && !jobView.recipeId.IsNone()){
        router.BroadcastMessage(T_Processing_JobStarted, message);
    }
    const bool becameReady = jobView.stateTag == T_Processing_State_Ready && previousView.stateTag != T_Processing_State_Ready;
    if(!jobView.recipeId.IsNone() && (becameReady || jobView.completedUnits > previousView.completedUnits)){
        router.BroadcastMessage(T_Processing_JobReady, message);
    }
    if(jobView.stateTag == T_Processing_State_Paused && previousView.stateTag != T_Processing_State_Paused){
        message.reasonTag = jobView.pauseReasonTag;   // 3.3: "fire went out, needs refueling" (UI), no notice (A106 S3-F11)
        router.BroadcastMessage(T_Processing_JobInterrupted, message);
    }
}
```

### Verify (Sections 5 and 6)
- Clean build.
- PIE: place a campfire Blueprint with the component (PR2.3); `UProcessingComponent::getStationId()` equals its piece id; `getJobProgress()` reports an empty state.

### Handoff
Every station reports itself to the registry. Section 7 starts the first job.

---

# SECTION 7 — Starting a Job

**Goal:** an item from the bag or the hands starts a job at a compatible station, or feeds a running repeat job; everything else is refused with a reason and nothing moves.
**Spec:** B10 3.1 (insert looks up the matching recipe), 3.2 (planting is `BeginJob` at a soil plot), 3.3 (a heat source), 3.4 (a fed stack), 3.6 (a Portable Container on a heat source, A106 S3-F13), §4.1 `BeginJob`, round 4 (a different item mid-job is refused, the job is not reset); Doc02 19.6; PD9, PD10, PD13.
**Depends on:** Section 6.

### The check order of an insert (first failure wins; nothing changes on a refusal)

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | Host; a station; player able to act and within `useRange` of it (skipped for the B18 press, which checked already) | `Inventory.FailReason.NotServer` / `InvalidRequest`; `Interaction.FailReason.NotAllowedInState` / `OutOfRange` |
| 1 | The item exists where it is taken from (the bag, or the active carry slot; never a carried corpse) | `Inventory.FailReason.NotFound`; `Interaction.FailReason.NotAllowedInState` |
| 2 | A recipe takes it (for a Portable Container: its content) at a station with these tags | `Processing.FailReason.NoRecipe` |
| 3 | The station is idle; or it runs the **same** repeat recipe (a top-up). Anything else mid-job | `Interaction.FailReason.InUse` (round 4: the job is not reset) |
| 4 | Room: a repeat job holds at most `inputCapacity` units | `Inventory.FailReason.ContainerFull` |
| 5 | A heat station is heated now (only to start, PD13) | `Processing.FailReason.RequirementNotMet` |
| 6 | Apply last: take the units, start or top up the job, `Processing.JobStarted` | — |

### Files

```
Private/ProcessingFramework/ProcessingSubsystemJobs.cpp   (new)
```

### PR7.1 — `ProcessingSubsystemJobs.cpp`

```cpp
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace ProcessingJobsHelpers{
    // A heat station is heated now. Host: B01's record (works unloaded). Client: the toggle state of the loaded fire (B11).
    bool isStationHeatedNow(const UProcessingSubsystem& processing, const UProcessingComponent& station, bool isServer){
        if(isServer){
            return processing.getHeatEndTimeFor(station.getStationId(), true) > processing.now();
        }
        const AActor* owner = station.GetOwner();
        return owner != nullptr && owner->Implements<UBPI_InteractableToggle>() && IBPI_InteractableToggle::Execute_getCurrentState(owner);
    }
}

FGameplayTag UProcessingSubsystem::checkPlayerNear(const APawn* pawn, const UProcessingComponent* station) const{
    if(pawn == nullptr || station == nullptr || station->GetOwner() == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    const APlayerState* player = pawn->GetPlayerState();
    if(services != nullptr && player != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, a scene (Doc02 19.6)
    }
    const UProcessingSettings* settings = UProcessingSettings::get();
    // TEMPORARY eye, the same as Doc B18's host checks (Doc B04 3.1's stance eye height replaces it in both places).
    if(FVector::Dist(pawn->GetPawnViewLocation(), station->GetOwner()->GetActorLocation()) > settings->useRange + settings->rangeSlack){
        return T_Interaction_FailReason_OutOfRange;   // inclusive
    }
    return FGameplayTag();
}

FGameplayTag UProcessingSubsystem::checkInsert(const UProcessingComponent* station, const FS_InventoryEntry& input, const UDA_ProcessingRecipe*& outRecipe, int32& outUnits) const{
    outRecipe = nullptr;
    outUnits = 0;
    if(station == nullptr || !station->getStationId().IsValid() || input.itemId.IsNone() || input.totalQuantity < 1){
        return T_Inventory_FailReason_InvalidRequest;
    }
    const bool server = isServer();
    // 2. Which item is processed: the item itself, or what a Portable Container holds (3.6 boiling, PD10).
    FName processedItemId = input.itemId;
    const bool isContainer = input.state.containedInventoryId.IsValid();
    if(isContainer){
        const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
        const UInventoryData* contents = registry != nullptr ? registry->findInventory(input.state.containedInventoryId) : nullptr;
        if(contents == nullptr || contents->isEmpty()){
            // A client has no registry (R01): the host checks the content.
            return server ? T_Processing_FailReason_NoRecipe.GetTag() : FGameplayTag();
        }
        processedItemId = contents->getEntries()[0].itemId;   // R01: a container holds one kind at a time
    }
    const UDA_ProcessingRecipe* recipe = findRecipe(processedItemId, station->stationTags, isContainer);
    if(recipe == nullptr){
        return T_Processing_FailReason_NoRecipe;
    }
    // 3. Mid-job (round 4): only the same repeat recipe tops up. The view mirrors the record on the host.
    const FS_ProcessingJobView view = station->getJobView();
    const bool hasJob = !view.recipeId.IsNone();
    if(hasJob && (view.recipeId != recipe->recipeId || !recipe->repeatWhileInputAvailable)){
        return T_Interaction_FailReason_InUse;
    }
    // 4. How many units go in.
    if(recipe->repeatWhileInputAvailable && !input.instanceId.IsValid()){
        const int32 room = station->inputCapacity - (hasJob ? view.remainingInputCount : 0);
        outUnits = FMath::Min(input.totalQuantity, room);
        if(outUnits < 1){
            return T_Inventory_FailReason_ContainerFull;
        }
    }else{
        outUnits = 1;   // a single-shot job: one fish, one seed, one pot
    }
    // 5. A heat station must be heated to START (3.3: afterwards it only pauses). PD13.
    if(station->requiresLitHost && !hasJob && !ProcessingJobsHelpers::isStationHeatedNow(*this, *station, server)){
        return T_Processing_FailReason_RequirementNotMet;
    }
    outRecipe = recipe;
    return FGameplayTag();
}

FS_ProcessingResult UProcessingSubsystem::beginJob(UProcessingComponent* station, const FS_InventoryEntry& input){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, input, recipe, units);
    if(reason.IsValid()){
        return FS_ProcessingResult::refusal(reason);
    }
    if(units < input.totalQuantity){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_ContainerFull);   // the whole entry or nothing
    }
    startOrTopUp(station, *recipe, input, units);
    FS_ProcessingResult result;
    result.quantity = units;
    return result;
}

FS_ProcessingResult UProcessingSubsystem::insertFromBag(APlayerState* player, UProcessingComponent* station, const FS_ItemRef& ref, int32 quantity, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(player == nullptr || station == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_InvalidRequest);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(player->GetPawn(), station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    // 1. What the bag holds of it, read without taking anything yet.
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
    if(bag == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NoBag);
    }
    const FS_InventoryEntry* found = ref.instanceId.IsValid() ? bag->findInstance(ref.instanceId) : bag->findStack(ref.itemId);
    if(found == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_InventoryEntry probe = *found;
    const int32 available = found->totalQuantity - found->reservedQuantity;   // units staged for a craft stay (R01 3.6)
    probe.totalQuantity = quantity < 1 ? available : FMath::Min(quantity, available);
    if(probe.totalQuantity < 1){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_ReservedQuantity);
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, probe, recipe, units);
    if(reason.IsValid()){
        PROCESSING_LOG(Log, this, "Insert %s into %s refused: %s", *ref.itemId.ToString(), *station->getStationId().ToString(), *reason.ToString());
        return FS_ProcessingResult::refusal(reason);
    }
    // 6. Apply last.
    FS_InventoryEntry taken;
    if(found->state.containedInventoryId.IsValid()){
        // PD10: R01's takeOutOfBag refuses a container that is not empty (R01 3.4a: "empty it first"). A pot of water goes on
        // the fire WITH its content, so the instance is removed directly; removeInstance still refuses a staged one (R01 3.6).
        taken = *found;   // copied before the entry is removed
        const FS_InventoryResult removed = bag->removeInstance(ref.instanceId);
        if(!removed.succeeded()){
            return FS_ProcessingResult::refusal(removed.failReason);
        }
    }else{
        const FS_InventoryResult took = UBFL_Inventory::takeOutOfBag(player, ref, units, taken);
        if(!took.succeeded()){
            return FS_ProcessingResult::refusal(took.failReason);
        }
    }
    startOrTopUp(station, *recipe, taken, units);
    FS_ProcessingResult result;
    result.quantity = units;
    return result;
}

FS_ProcessingResult UProcessingSubsystem::insertCarried(APawn* pawn, UProcessingComponent* station, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(pawn, station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry == nullptr || !carry->isCarryActive()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotFound);
    }
    const int32 slot = carry->getActiveSlotIndex();
    if(slot == INDEX_NONE || carry->isActorCarry(slot)){
        return FS_ProcessingResult::refusal(T_Interaction_FailReason_NotAllowedInState);   // a carried corpse is no item (Doc B08)
    }
    FS_InventoryEntry probe;
    probe.itemId = carry->getCarrySlots()[slot].itemId;
    probe.totalQuantity = 1;   // a carried thing is one unit (Doc B07 C4)
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    const FGameplayTag reason = checkInsert(station, probe, recipe, units);
    if(reason.IsValid()){
        return FS_ProcessingResult::refusal(reason);
    }
    // Doc B07 C6: Placed hands the entry to the caller; from here Processing owns it.
    const FS_CarryEndResult ended = carry->endCarry(slot, E_EndCarryReason::Placed);
    if(!ended.succeeded()){
        return FS_ProcessingResult::refusal(ended.failReason);
    }
    startOrTopUp(station, *recipe, ended.entry, 1);
    FS_ProcessingResult result;
    result.quantity = 1;
    return result;
}

void UProcessingSubsystem::startOrTopUp(UProcessingComponent* station, const UDA_ProcessingRecipe& recipe, const FS_InventoryEntry& entry, int32 units){
    ensureListeners();
    const FGuid stationId = station->getStationId();
    const int64 time = now();
    // A running job is brought up to now first, so a top-up never rewrites its past (3.5).
    advanceStation(stationId, time);
    FS_ProcessingStationRecord& record = findOrAddStation(*station);
    FS_ActiveProcessingJob& job = record.job;
    const bool isNew = !job.hasJob();
    if(isNew){
        job = FS_ActiveProcessingJob();
        job.recipeId = recipe.recipeId;
        job.inputItemId = recipe.inputItemId;
        job.inputEntry = entry;
        job.inputEntry.totalQuantity = units;
        job.inputEntry.reservedQuantity = 0;
        job.remainingInputCount = units;
        job.startTime = time;
        if(recipe.isGrowthType){
            // 3.2 planting; PD14: counted from the next full day (the partial day does not count, S3-F22).
            job.growingDaysLeft = recipe.growthDays;
            job.plantedDay = currentDay();
            job.finishTime = time + static_cast<int64>(recipe.growthDays + 1) * UProcessingSettings::get()->gameSecondsPerDay;   // an estimate
        }else{
            job.finishTime = time + recipe.durationSeconds;
        }
    }else{
        // 3.4: feeding a running repeat job (same recipe; checkInsert made sure). A finished one starts again now.
        if(job.remainingInputCount <= 0){
            job.progressSoFar = 0;
            FProcessingMath::resume(job, time, recipe.durationSeconds);
        }
        job.remainingInputCount += units;
        job.inputEntry.totalQuantity += units;
    }
    PROCESSING_LOG(Log, this, "%s %s x%d at %s (%d left)", isNew ? TEXT("Started") : TEXT("Fed"), *recipe.recipeId.ToString(), units, *stationId.ToString(), job.remainingInputCount);
    afterChange(stationId);
    if(isNew){
        raiseJobMessage(T_Processing_JobStarted, stationId, recipe.recipeId, FGameplayTag());
    }
}
```

> `ProcessingJobsHelpers` is a file-named namespace (unity-build rule). `getHeatEndTimeFor` and `now` are public on the subsystem for this helper and for the tests.

### Verify (Section 7)
Tier-2 tests "Timed job" and "Mid-job insert" (PR15.4) start: a raw meat on a rack takes one unit from the bag (`Processing.JobStarted`); a second item is refused `InUse` and the job's start time does not change; a fish on an unlit campfire is refused `RequirementNotMet`; a seed on a rack is refused `NoRecipe`.

### Handoff
Jobs start. Until Section 8 they never advance (the TEMPORARY `advanceStation`).

---

# SECTION 8 — Running a Job: Advance, Heat, Repeat Mode, Boiling

**Goal:** a timed job advances at its events, finishes whole units, pauses with its progress kept when the heat ends or the output space is full, resumes by itself, and a boil turns the pot's whole content clean.
**Spec:** B10 3.3 (pause keeps progress, resumes on relight, no message to the player, A106 S3-F11), 3.4 (repeat: one unit per cycle until input used or output full), 3.5 (absolute times; fuel ends during a skip → whole units only, the unit in progress keeps its time, A95 UD24, A106), 3.6 (A96: the whole content at once), §7 `JobReady` / `JobInterrupted`.
**Depends on:** Section 7.

### Files

```
Private/ProcessingFramework/ProcessingSubsystemRun.cpp   (new)
```

### PR8.1 — When a station is advanced

| Trigger | Time used |
| --- | --- |
| Its R12 timer (the unit's finish or the heat's end, whichever first) | the timer's own due time (exact inside a skip) |
| `Building.Light.Extinguished` for its piece | B01's `savedGameTime` (the moment it went out; PR4 makes a fuel-out exact) |
| An insert, a collect, a press, a restore | now |

`Building.Light.Lit` for a job paused by `HeatLost` resumes it at the lighting moment.

### PR8.2 — `ProcessingSubsystemRun.cpp` (delete the TEMPORARY `advanceStation` and `onLightMessage` in `ProcessingSubsystem.cpp`)

```cpp
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"

void UProcessingSubsystem::advanceStation(const FGuid& stationId, int64 time){
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    if(record == nullptr){
        return;
    }
    // A piece removed without a Collapsed/Destroyed message (a dev removal) leaves no orphan: drop and forget (PD16).
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(record->isBuildingPiece && building != nullptr && building->findPieceRecord(stationId) == nullptr){
        const FS_ProcessingStationRecord lost = *record;
        stations.Remove(stationId);
        cancelStationTimer(stationId);
        dropStationItems(lost, lost.location);
        PROCESSING_LOG(Log, this, "Station %s no longer exists: its items dropped", *stationId.ToString());
        return;
    }
    const UDA_ProcessingRecipe* recipe = getRecipe(record->job.recipeId);
    if(recipe == nullptr || recipe->isGrowthType){
        afterChange(stationId);   // a crop counts days (PR9); its view, uses and day timer stay current
        return;
    }
    const bool wasPaused = record->job.isPaused;
    // Repeat mode idles when outputCapacity units wait (3.4); a single-shot job holds its one unit (PD8).
    const int32 capacity = recipe->repeatWhileInputAvailable ? record->outputCapacity : 1;
    const FS_ProcessingAdvanceResult step = FProcessingMath::advance(record->job, recipe->durationSeconds, time, getHeatEndTime(*record), capacity);
    if(step.completedNow > 0 && recipe->convertsContainerContents){
        convertContainerContents(record->job, *recipe);
    }
    const FName recipeId = recipe->recipeId;
    const bool isPausedNow = record->job.isPaused;
    const FGameplayTag reason = record->job.pauseReasonTag;
    if(step.completedNow > 0){
        PROCESSING_LOG(Log, this, "%s at %s: %d unit(s) finished, %d left", *recipeId.ToString(), *stationId.ToString(), step.completedNow, record->job.remainingInputCount);
    }
    afterChange(stationId);
    // Messages last: a listener may change the registry.
    if(step.completedNow > 0){
        raiseJobMessage(T_Processing_JobReady, stationId, recipeId, FGameplayTag());
    }
    if(!wasPaused && isPausedNow){
        PROCESSING_LOG(Log, this, "%s at %s paused: %s", *recipeId.ToString(), *stationId.ToString(), *reason.ToString());
        raiseJobMessage(T_Processing_JobInterrupted, stationId, recipeId, reason);   // UI only; no notice to the player (S3-F11)
    }
}

void UProcessingSubsystem::convertContainerContents(const FS_ActiveProcessingJob& job, const UDA_ProcessingRecipe& recipe) const{
    UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    UInventoryData* contents = registry != nullptr ? registry->findInventory(job.inputEntry.state.containedInventoryId) : nullptr;
    if(contents == nullptr){
        PROCESSING_LOG(Warning, this, "Boil %s: the container's content is missing; nothing to convert", *recipe.recipeId.ToString());
        return;
    }
    const int32 quantity = contents->getTotalQuantity(recipe.inputItemId);
    if(quantity <= 0){
        return;
    }
    // A96 (question 138): the WHOLE content turns clean at once. Forced: the container held this much already, one kind at a time (R01).
    contents->removeStack(recipe.inputItemId, quantity);
    contents->addStackForced(recipe.outputItemId, quantity, 0);
}

void UProcessingSubsystem::onLightMessage(FGameplayTag channel, const FS_BuildLightMessage& message){
    if(!isServer()){
        return;   // a client raises the same message locally from replication; only the host changes jobs
    }
    FS_ProcessingStationRecord* record = stations.Find(message.pieceId);
    if(record == nullptr || !record->requiresLitHost || !record->job.hasJob()){
        return;
    }
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_PieceSaveRecord* piece = building != nullptr ? building->findPieceRecord(message.pieceId) : nullptr;
    if(piece == nullptr){
        return;
    }
    if(channel.MatchesTagExact(T_Building_Light_Extinguished)){
        // 3.3: pauses at the moment it went out, keeping its progress (A106). The heat end read from the record is that moment.
        advanceStation(message.pieceId, FMath::Max(piece->savedGameTime, record->job.startTime));
        return;
    }
    // Lit again: "resumes automatically once the requirement is satisfied again" (3.3). No message (A106 S3-F11).
    if(record->job.isPaused && record->job.pauseReasonTag == T_Processing_Reason_HeatLost){
        const UDA_ProcessingRecipe* recipe = getRecipe(record->job.recipeId);
        FProcessingMath::resume(record->job, piece->savedGameTime, recipe != nullptr ? recipe->durationSeconds : 0);
        PROCESSING_LOG(Log, this, "%s at %s resumed: the fire is lit again", *record->job.recipeId.ToString(), *message.pieceId.ToString());
        afterChange(message.pieceId);
    }
}
```

> **After a sleep skip** a repeat station may show its finished units one tick at a time (R12 fires a timer scheduled inside a skip on the next call). The result is exact; a press, a collect, `Awaken.Processing.List` and every insert advance to now first. A `Time.SkipEnded` listener that calls `processDueAt(now())` can remove the lag later.

> **Refuel needs no message.** A refuel only moves the heat's end later. The station's timer was set for the old end; when it fires, `advanceStation` reads the record again, finds the fire still lit with more fuel, keeps running and sets a new timer.

### Verify (Section 8)
Tier-2 tests "Heat gate" (put out at 100 s of a 300 s fish: paused with 100 s kept; relit 900 s later: Ready exactly 200 s after the relight), "Fuel ends while away" (A95: 4 ores of 500 s, 1200 s of fuel, the clock jumps to +5000: 2 ingots, the third ore keeps 200 s, 2 ores stay in the job), "Repeat and output room" (sawmill, output space 1: one cut then `OutputFull`) and "Boil" (the pot's 3 unclean water become 3 clean water).

### Handoff
Timed jobs run. Doc R09 / R15 can start and stop station loops from `Processing.JobStarted` / `JobReady` / `JobInterrupted` (local on every machine).

---

# SECTION 9 — Crops

**Goal:** a planted seed grows by in-game days of Spring, Summer and Fall, waits through Winter and Snowy days, never counts the partial day of planting, and sits Ready until harvested.
**Spec:** B10 3.2 (no auto-collect, a Harvest), 3.5 (A95 UD25, A98, A106 S3-F22: days counted from timestamps so the sleep skip works; one growing day is one 05:00 rollover in Spring, Summer or Fall; the finish moves later by the paused days; rain counts as watering, its speedup is data and 0 in version one, A96 q141, A106 S3-F03); PD14.
**Depends on:** Section 8.

R12 fires day-start timers at every rollover, also inside a sleep skip, after it has applied that day's calendar (season and Snowy flag) — so the season read in the callback is the season of that day, even when a skip crosses ten of them.

### PR9.1 — `ProcessingSubsystemCrops.cpp` (delete the TEMPORARY `processGrowingDay` and `onDayStartDue`)

```cpp
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "TimeFramework/TimeSubsystem.h"

void UProcessingSubsystem::onDayStartDue(const FS_TimerHandle& handle, int64 gameTime){
    hasDayTimer = false;
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        // R12 applied this day's calendar before it fired the day-start timers, inside a skip too (R12 3.6).
        processGrowingDay(time->getDaysPassed(), time->getCurrentSeason(), time->isSnowyBlockActive(), gameTime);
    }
    scheduleDayStart();   // tomorrow, if any crop still grows
}

void UProcessingSubsystem::processGrowingDay(int64 rolloverDay, E_Season season, bool isSnowy, int64 dayStartTime){
    if(!isServer()){
        return;
    }
    struct FCropChange{
        FGuid stationId;
        FName recipeId;
        bool becameReady = false;
        bool becamePaused = false;
    };
    TArray<FCropChange> changes;
    const int64 secondsPerDay = UProcessingSettings::get()->gameSecondsPerDay;
    for(TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        FS_ActiveProcessingJob& job = pair.Value.job;
        const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
        if(recipe == nullptr || !recipe->isGrowthType || job.remainingInputCount <= 0){
            continue;
        }
        if(rolloverDay < job.plantedDay + 2){
            continue;   // S3-F22: the rollover that ends the partial day of planting never counts, and pauses nothing
        }
        FCropChange change;
        change.stationId = pair.Key;
        change.recipeId = job.recipeId;
        if(FProcessingMath::isGrowingDay(rolloverDay, job.plantedDay, season, isSnowy)){
            // Rain counts as watering: no manual watering, no penalty without rain (A95). The bonus is data, 0 (PD14).
            job.growingDaysLeft = FMath::Max(0, job.growingDaysLeft - 1);
            if(job.isPaused){
                job.isPaused = false;
                job.pauseReasonTag = FGameplayTag();
            }
            if(job.growingDaysLeft == 0){
                // 3.2: Ready, and it waits for a Harvest (no auto-collect).
                job.remainingInputCount = 0;
                job.completedUnits = 1;
                job.oldestReadyTime = dayStartTime;
                job.finishTime = dayStartTime;
                change.becameReady = true;
            }else{
                job.finishTime = dayStartTime + static_cast<int64>(job.growingDaysLeft) * secondsPerDay;
            }
        }else{
            // A98: Winter and Snowy days do not count; the finish moves later by the paused days.
            if(!job.isPaused){
                FProcessingMath::pause(job, dayStartTime, T_Processing_Reason_Season);
                change.becamePaused = true;
            }
            job.finishTime = dayStartTime + static_cast<int64>(job.growingDaysLeft + 1) * secondsPerDay;
        }
        changes.Add(change);
    }
    for(const FCropChange& change : changes){
        afterChange(change.stationId);
    }
    for(const FCropChange& change : changes){
        if(change.becameReady){
            PROCESSING_LOG(Log, this, "Crop %s at %s is ready to harvest", *change.recipeId.ToString(), *change.stationId.ToString());
            raiseJobMessage(T_Processing_JobReady, change.stationId, change.recipeId, FGameplayTag());
        }
        if(change.becamePaused){
            raiseJobMessage(T_Processing_JobInterrupted, change.stationId, change.recipeId, T_Processing_Reason_Season);
        }
    }
}
```

### Verify (Section 9)
Tier-2 test "Crops" (PR15.4): a 2-day carrot planted on day 10: day 11 (partial) does not count; day 12 (Spring) counts; day 13 (Winter) pauses with `Season`; day 14 (Fall) makes it Ready; a harvest gives 3 carrots. Offline: plant the 4-day carrot, then `Awaken.Time.SkipTo` across five mornings (R12; the first only ends the partial day): the crop is Ready after the skip.

### Handoff
Doc B14: when a daily rain total exists, a crop credits the rain hours of the days since planting (A106 S3-F03); `rainGrowthBonusPerHour` turns it on. A plot under a roof gets no bonus.

---

# SECTION 10 — Collecting and Harvesting

**Goal:** whatever is ready goes to the player through `grantOrDrop`, with its spoil clock started at the job's finish time; a pot comes back clean; a repeat station waiting for room resumes.
**Spec:** B10 §4.1 `CollectJob` (grants output, clears the slot or continues), 3.2 (Harvest), 3.4, 3.5 table (outputs and spoilage: a new stack whose spoil clock starts at the finish time; past its time at collection = the spoiled item), 3.6 (the container), A89 (GrantOrDrop, Doc02 19.5), Ambiguity Log (first request wins); Doc R01 3.2a, 3.7.
**Depends on:** Section 9.

### PR10.1 — Additions to `ProcessingSubsystemJobs.cpp`

Extra includes: `"ItemInventoryFramework/UDA_ItemDefinition.h"`, `"ItemInventoryFramework/UItemCatalogSubsystem.h"`.

```cpp
FS_ProcessingResult UProcessingSubsystem::collectJob(APlayerState* player, UProcessingComponent* station, const FS_ProcessingCheckOptions& options){
    if(!isServer()){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    if(player == nullptr || station == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_InvalidRequest);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(player->GetPawn(), station);
        if(playerReason.IsValid()){
            return FS_ProcessingResult::refusal(playerReason);
        }
    }
    const FGuid stationId = station->getStationId();
    const int64 time = now();
    advanceStation(stationId, time);   // 3.5: the state is computed when something looks at it
    FS_ProcessingStationRecord* record = stations.Find(stationId);
    const UDA_ProcessingRecipe* recipe = record != nullptr ? getRecipe(record->job.recipeId) : nullptr;
    if(record == nullptr || recipe == nullptr || record->job.completedUnits < 1){
        return FS_ProcessingResult::refusal(T_Processing_FailReason_NothingToCollect);   // PD15: a second request finds nothing
    }
    // Take it out of the job FIRST (nothing is ever granted twice), then grant: grantOrDrop runs inventory listeners.
    const FS_ActiveProcessingJob collected = record->job;
    record->job.completedUnits = 0;
    record->job.oldestReadyTime = 0;
    if(record->job.remainingInputCount <= 0){
        record->job = FS_ActiveProcessingJob();   // single-shot or a finished repeat job: the slot is clear (§4.1)
    }else if(record->job.isPaused && record->job.pauseReasonTag == T_Processing_Reason_OutputFull){
        FProcessingMath::resume(record->job, time, recipe->durationSeconds);   // 3.4: room again, it continues
    }
    afterChange(stationId);

    int32 granted = 0;
    if(recipe->convertsContainerContents){
        // 3.6: the pot comes back; its whole content was turned clean when the time ended.
        UBFL_Inventory::grantEntryOrDrop(player, collected.inputEntry);
        granted = 1;
    }else{
        FName outputItemId = recipe->outputItemId;
        const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
        const UDA_ItemDefinition* output = catalog != nullptr ? catalog->getDefinition(outputItemId) : nullptr;
        if(output != nullptr && output->canSpoil && !output->spoiledItemId.IsNone() && FProcessingMath::isSpoiledAt(collected.oldestReadyTime, output->spoilTimeHours, time)){
            outputItemId = output->spoiledItemId;   // 3.5: past its time at collection, the output is the spoiled item
        }
        FS_ItemStack stack;
        stack.itemId = outputItemId;
        stack.quantity = collected.completedUnits * recipe->outputQuantity;
        // R01 3.2a, 3.7 (PD11): the spoil clock starts at the job's finish time, not at collection.
        UBFL_Inventory::grantOrDrop(player, stack, collected.oldestReadyTime);
        granted = stack.quantity;
    }
    PROCESSING_LOG(Log, this, "%s collected %d from %s", *GetNameSafe(player), granted, *stationId.ToString());
    FS_ProcessingResult result;
    result.quantity = granted;
    return result;
}
```

> A full bag drops the surplus beside the player (`grantOrDrop`, Doc02 19.5); a heavy output goes to the hands or lands loose (R01 3.7 step 0). Nothing is lost.

### Verify (Section 10)
Tier-2 tests: a collect after a dried meat finished puts 1 DriedMeat in the bag and clears the station; a second collect is refused `NothingToCollect`; a cooked fish collected 72 h after it finished is a SpoiledFish; the pot comes back with 3 CleanWater; a harvest gives 3 carrots.

### Handoff
Every job can be finished. Section 11 gives players the press and the requests.

---

# SECTION 11 — The Station Actor and the Request Component

**Goal:** players can use every station: a press on a rack, plot, sawmill or furnace collects, harvests or inserts; a heat source keeps B01's press and is used through requests (the station screen).
**Spec:** B10 §0.2 and §10 (Interaction calls into Processing for insert, plant, collect, harvest), §13 (stations implement the interactable of Doc B18), A89 (no station screen: B17 reuses the container screen, review B10-04); Doc B18 3.2; Doc02 19.6; PD12.
**Depends on:** Section 10.

### Files

```
Public/ProcessingFramework/ProcessingStationPieceActor.h      Private/ProcessingFramework/ProcessingStationPieceActor.cpp      (new)
Public/ProcessingFramework/ProcessingRequestComponent.h       Private/ProcessingFramework/ProcessingRequestComponent.cpp       (new)
```

### PR11.1 — The press decision (additions to `ProcessingSubsystemJobs.cpp`)

Extra include: `"ItemInventoryFramework/UHeldItemComponent.h"`.

```cpp
FGameplayTag UProcessingSubsystem::checkStationPress(const UProcessingComponent* station, const APawn* pawn) const{
    if(station == nullptr || pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    // Something is ready: the press collects or harvests (3.2).
    if(station->getJobView().completedUnits > 0){
        return FGameplayTag();
    }
    // Otherwise it inserts: the hands first (a log), then the held item (PD9).
    FS_InventoryEntry probe;
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        const int32 slot = carry->getActiveSlotIndex();
        if(slot == INDEX_NONE || carry->isActorCarry(slot)){
            return T_Interaction_FailReason_NotAllowedInState;
        }
        probe.itemId = carry->getCarrySlots()[slot].itemId;
        probe.totalQuantity = 1;
    }else{
        const UHeldItemComponent* held = UHeldItemComponent::findFor(pawn->GetPlayerState());
        const FS_HeldItem heldState = held != nullptr ? held->getHeldState() : FS_HeldItem();
        if(heldState.itemId.IsNone()){
            return T_Processing_FailReason_NoRecipe;   // nothing to put in
        }
        probe.itemId = heldState.itemId;
        probe.instanceId = heldState.instanceId;
        probe.totalQuantity = 1;
        // The host knows the bag: a held Portable Container brings its content id (the boil).
        const UPlayerInventoryComponent* inventory = isServer() ? UPlayerInventoryComponent::findFor(pawn->GetPlayerState()) : nullptr;
        const UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        if(const FS_InventoryEntry* found = (bag != nullptr && heldState.instanceId.IsValid()) ? bag->findInstance(heldState.instanceId) : nullptr){
            probe = *found;
        }
    }
    const UDA_ProcessingRecipe* recipe = nullptr;
    int32 units = 0;
    return checkInsert(station, probe, recipe, units);
}

FS_ProcessingResult UProcessingSubsystem::handleStationPress(UProcessingComponent* station, APawn* pawn){
    if(!isServer() || station == nullptr || pawn == nullptr){
        return FS_ProcessingResult::refusal(T_Inventory_FailReason_NotServer);
    }
    // Doc B18 already checked range, line of sight and state for the press.
    FS_ProcessingCheckOptions options;
    options.skipPlayerChecks = true;
    APlayerState* player = pawn->GetPlayerState();
    advanceStation(station->getStationId(), now());
    if(station->getJobView().completedUnits > 0){
        return collectJob(player, station, options);
    }
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return insertCarried(pawn, station, options);
    }
    const UHeldItemComponent* held = UHeldItemComponent::findFor(player);
    const FS_HeldItem heldState = held != nullptr ? held->getHeldState() : FS_HeldItem();
    if(heldState.itemId.IsNone()){
        return FS_ProcessingResult::refusal(T_Processing_FailReason_NoRecipe);
    }
    FS_ItemRef ref;
    ref.itemId = heldState.itemId;
    ref.instanceId = heldState.instanceId;
    return insertFromBag(player, station, ref, 0, options);   // 0: as much as the recipe takes (PD9)
}
```

### PR11.2 — `AProcessingStationPieceActor` (racks, plots, sawmills, furnaces without a fire press)

`Public/ProcessingFramework/ProcessingStationPieceActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ProcessingStationPieceActor.generated.h"

class UProcessingComponent;

// PD12: a Building piece that is a processing station and a Doc B18 interactable (Interaction.Machine, Doc B11).
// One press collects or harvests when something is ready, otherwise inserts what the hands or the held item offer.
// Blueprint children set the station data on the component (Station.DryingRack, SoilPlot, Sawmill ...).
UCLASS(Blueprintable)
class THEAWAKEN_API AProcessingStationPieceActor : public ABuildingPieceActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    AProcessingStationPieceActor();

    UProcessingComponent* getProcessing() const;

    // ---- IBPI_Interactable (Doc B18 3.2: all nine) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Processing") TObjectPtr<UProcessingComponent> processing;
};
```

`Private/ProcessingFramework/ProcessingStationPieceActor.cpp`

```cpp
#include "ProcessingFramework/ProcessingStationPieceActor.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/Pawn.h"

AProcessingStationPieceActor::AProcessingStationPieceActor(){
    processing = CreateDefaultSubobject<UProcessingComponent>(TEXT("Processing"));
}

UProcessingComponent* AProcessingStationPieceActor::getProcessing() const{
    return processing;
}

FGameplayTag AProcessingStationPieceActor::getInteractionTag_Implementation() const{
    return T_Interaction_Machine;   // Doc B11's tag for machines and stations. Add it to allowedWhileCarrying (PR13.3)
}

E_InteractionKind AProcessingStationPieceActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool AProcessingStationPieceActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only (B18 3.2). The client checks with what it sees; the host checks again with everything.
    const UProcessingSubsystem* subsystem = UProcessingSubsystem::get(this);
    failReason = subsystem != nullptr ? subsystem->checkStationPress(processing, Cast<APawn>(instigator)) : T_Interaction_FailReason_NotAllowedInState.GetTag();
    return !failReason.IsValid();
}

FS_InteractionPrompt AProcessingStationPieceActor::getPrompt_Implementation(AActor* instigator) const{
    // PLACEHOLDER keys: Doc R10 adds the String Table rows. B18 stamps key, isHold, holdProgress and blockedReason.
    FS_InteractionPrompt prompt;
    const FS_ProcessingJobView view = processing != nullptr ? processing->getJobView() : FS_ProcessingJobView();
    const bool isPlot = processing != nullptr && processing->stationTags.HasTag(T_Station_SoilPlot);
    if(view.completedUnits > 0){
        prompt.verbText = isPlot ? FName(TEXT("Processing.Prompt.Harvest")) : FName(TEXT("Processing.Prompt.Collect"));
    }else{
        prompt.verbText = isPlot ? FName(TEXT("Processing.Prompt.Plant")) : FName(TEXT("Processing.Prompt.Insert"));
    }
    prompt.objectName = getDefinitionId();
    return prompt;
}

void AProcessingStationPieceActor::interact_Implementation(AActor* instigator){
    // Host only (B18). check 6 already ran canInteract; this is the safety net for a change in the same frame.
    APawn* pawn = Cast<APawn>(instigator);
    UProcessingSubsystem* subsystem = UProcessingSubsystem::get(this);
    if(subsystem == nullptr || pawn == nullptr){
        return;
    }
    const FS_ProcessingResult result = subsystem->handleStationPress(processing, pawn);
    if(!result.succeeded()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->clientInteractRefused(this, result.failReason);
        }
    }
}

E_InteractionLockPolicy AProcessingStationPieceActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // a press, served in order (PD15)
}

bool AProcessingStationPieceActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AProcessingStationPieceActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AProcessingStationPieceActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;   // a station is shared: anyone may collect (PD15)
}
```

### PR11.3 — `UProcessingRequestComponent` (the station screen's requests; heat sources)

`Public/ProcessingFramework/ProcessingRequestComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "ProcessingFramework/00Enums/E_ProcessingFramework.h"
#include "ProcessingRequestComponent.generated.h"

// On the Character (Doc B19). The insert and collect requests of the station screen (Doc B17 reuses the container screen,
// A89 review B10-04). A campfire is used through these: its own press lights it (PD12). No replicated properties.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProcessingRequestComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UProcessingRequestComponent();

    // Owning client (or host). quantity < 1 = as much as the recipe takes. ref is ignored for Hands.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Processing") void requestInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity);
    UFUNCTION(BlueprintCallable, Category = "Awaken|Processing") void requestCollect(AActor* stationActor);

protected:
    UFUNCTION(Server, Reliable)
    void serverInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity);
    UFUNCTION(Server, Reliable)
    void serverCollect(AActor* stationActor);

    // R01's gate (rate limit, state, hands); tells only the requester (Doc02 §6).
    bool passGate(bool needsHands, const TCHAR* operation) const;
    void refuse(const FGameplayTag& reason, const TCHAR* operation) const;
    APlayerState* getPlayerState() const;
};
```

`Private/ProcessingFramework/ProcessingRequestComponent.cpp`

```cpp
#include "ProcessingFramework/ProcessingRequestComponent.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UProcessingRequestComponent::UProcessingRequestComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // Server RPCs need a replicated component
}

APlayerState* UProcessingRequestComponent::getPlayerState() const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    return pawn != nullptr ? pawn->GetPlayerState() : nullptr;
}

void UProcessingRequestComponent::requestInsert(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity){
    serverInsert(stationActor, source, ref, quantity);
}

void UProcessingRequestComponent::requestCollect(AActor* stationActor){
    serverCollect(stationActor);
}

bool UProcessingRequestComponent::passGate(bool needsHands, const TCHAR* operation) const{
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(getPlayerState());
    if(requests == nullptr){
        return true;   // a test pawn without R01's request component
    }
    const FGameplayTag blocked = requests->gate(needsHands, false);
    if(blocked.IsValid()){
        requests->refuse(blocked, operation);
        return false;
    }
    return true;
}

void UProcessingRequestComponent::refuse(const FGameplayTag& reason, const TCHAR* operation) const{
    if(UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(getPlayerState())){
        requests->refuse(reason, operation);
        return;
    }
    PROCESSING_LOG(Log, this, "%s refused for %s: %s", operation, *GetNameSafe(GetOwner()), *reason.ToString());
}

void UProcessingRequestComponent::serverInsert_Implementation(AActor* stationActor, E_ProcessingInputSource source, const FS_ItemRef& ref, int32 quantity){
    // From the bag the hands must be free (B07 3.6: no bag while carrying); from the hands they are the source.
    if(!passGate(source == E_ProcessingInputSource::Bag, TEXT("ProcessingInsert"))){
        return;
    }
    UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    UProcessingComponent* station = UProcessingComponent::findOn(stationActor);
    if(processing == nullptr || station == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("ProcessingInsert"));
        return;
    }
    // The host re-reads everything; the station is identified by the actor, the range is the host's (Doc02 19.6).
    const FS_ProcessingResult result = source == E_ProcessingInputSource::Hands
        ? processing->insertCarried(Cast<APawn>(GetOwner()), station)
        : processing->insertFromBag(getPlayerState(), station, ref, quantity);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("ProcessingInsert"));
    }
}

void UProcessingRequestComponent::serverCollect_Implementation(AActor* stationActor){
    if(!passGate(false, TEXT("ProcessingCollect"))){
        return;
    }
    UProcessingSubsystem* processing = UProcessingSubsystem::get(this);
    UProcessingComponent* station = UProcessingComponent::findOn(stationActor);
    if(processing == nullptr || station == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("ProcessingCollect"));
        return;
    }
    const FS_ProcessingResult result = processing->collectJob(getPlayerState(), station);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("ProcessingCollect"));
    }
}
```

### Verify (Section 11)
- Clean build.
- PIE: a drying rack Blueprint (child of `AProcessingStationPieceActor`, `Station.DryingRack`): hold raw meat, look at the rack: prompt `Processing.Prompt.Insert`; press: the meat leaves the bag. Look again later: `Processing.Prompt.Collect`; press: dried meat in the bag.
- A campfire with the component: its press still lights it (B01); `requestInsert(campfire, Bag, RawFish, 1)` from a debug Blueprint starts a cook.

### Handoff
Doc B17: the station screen (the container screen with an input slot, an output slot and `getJobProgress`) calls `requestInsert` / `requestCollect`. Doc B18 / B11: nothing new beyond `Interaction.Machine` in `allowedWhileCarrying` (PR13.3).

---

# SECTION 12 — Losing a Station

**Goal:** a station that collapses or is destroyed by damage drops what it held and its job is cancelled; one that is demolished by hand is refused while busy.
**Spec:** B10 A92 (collapse or damage: the job is cancelled, ingredients and finished products drop as loose items at its position, Doc B01 3.6; demolition by hand refused while a job runs or while it holds anything); Doc02 19.7; PD16.
**Depends on:** Section 11.

### PR12.1 — `ProcessingSubsystemLoss.cpp` (delete the TEMPORARY `onPieceLost` and `dropStationItems`)

```cpp
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/InventoryTime.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"

void UProcessingSubsystem::onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message){
    if(!isServer()){
        return;
    }
    const FS_ProcessingStationRecord* found = stations.Find(message.pieceId);
    if(found == nullptr){
        return;
    }
    const FS_ProcessingStationRecord lost = *found;   // a copy: the record goes now
    stations.Remove(message.pieceId);
    cancelStationTimer(message.pieceId);
    dropStationItems(lost, message.location.IsNearlyZero() ? lost.location : message.location);
    PROCESSING_LOG(Log, this, "Station %s lost (%s): its job was cancelled and its items dropped", *message.pieceId.ToString(), *channel.ToString());
    raiseJobMessage(T_Processing_JobInterrupted, message.pieceId, lost.job.recipeId, T_Processing_Reason_StationLost);
}

void UProcessingSubsystem::dropStationItems(const FS_ProcessingStationRecord& record, const FVector& location) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    const UDA_ProcessingRecipe* recipe = getRecipe(record.job.recipeId);
    if(services == nullptr || recipe == nullptr){
        return;
    }
    const FS_ActiveProcessingJob& job = record.job;
    const FVector dropAt = location + FVector(0.0f, 0.0f, 50.0f);
    // Loose items: never saved, under the lifetime of Doc02 19.7; nobody instigated them.
    if(recipe->convertsContainerContents){
        services->spawnLooseItem(nullptr, job.inputEntry, dropAt);   // the pot, with whatever it holds now
        return;
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    // A heavy item is one physical item per unit (Doc B07 3.1, S4-F07), as B01's own drops are; anything else is one stack.
    auto spawnUnits = [services, catalog, &dropAt](FS_InventoryEntry entry, int32 quantity){
        const UDA_ItemDefinition* definition = catalog != nullptr ? catalog->getDefinition(entry.itemId) : nullptr;
        const bool isInstance = entry.instanceId.IsValid();
        const bool onePerUnit = isInstance || (definition != nullptr && definition->isHeavy());
        entry.totalQuantity = onePerUnit ? 1 : quantity;
        const int32 count = isInstance ? 1 : (onePerUnit ? quantity : 1);
        for(int32 index = 0; index < count; index++){
            services->spawnLooseItem(nullptr, entry, dropAt);
        }
    };
    if(job.remainingInputCount > 0){
        spawnUnits(job.inputEntry, job.remainingInputCount);   // the ingredients not finished, the unit in progress included
    }
    if(job.completedUnits > 0){
        const UDA_ItemDefinition* output = catalog != nullptr ? catalog->getDefinition(recipe->outputItemId) : nullptr;
        FS_InventoryEntry products;
        products.itemId = recipe->outputItemId;
        // The spoil clock of a finished product started when it finished (R01 3.2a).
        products.spoilAtTime = (output != nullptr && output->canSpoil) ? job.oldestReadyTime + InventoryTime::hoursToGameSeconds(output->spoilTimeHours) : 0;
        spawnUnits(products, job.completedUnits * recipe->outputQuantity);
    }
}
```

> **Demolition by hand** needs no code here: `updateUses` (PR5) registers `Processing.State.InProgress` as a use while a job runs and `Processing.State.Ready` as holding while a job exists, and B01's `requestDemolishPiece` already refuses `InUse` / `NotEmpty` from them (BD12). B01's own `dropContents` handles a station's **container** inventory, if a piece has one; Processing's items are not in it.

### Verify (Section 12)
Tier-2 test "Losing a station": a rack with a meat drying refuses `requestDemolishPiece` (not succeeded); `removePiece(rack, Destroyed)` drops one RawMeat loose at the rack and the registry is empty.

### Handoff
Every way a station can end is handled. The rest of the guide wires it into the game and tests it.

---

# SECTION 13 — Patches Outside Processing

| Task | File (owner) | Change |
| --- | --- | --- |
| PR13.1 | `AwakenCharacter.h/.cpp` (B19) | the request component |
| PR13.2 | B01 content (Yasir) | the station Blueprints of PR2.3, each B01 piece's `pieceActorClass` |
| PR13.3 | `DA_InteractionSettings` asset (B18 content) | `Interaction.Machine` works with full hands (a log for the sawmill) |

### PR13.1 — The request component on the Character (Doc B19)

`AwakenCharacter.h`: forward declaration `class UProcessingRequestComponent;` and, after the other components:

```cpp
    // Doc B10 guide PR13.1: the station screen's insert and collect requests (heat sources, B17).
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProcessingRequestComponent> processingRequests;
```

`AwakenCharacter.cpp`: include `"ProcessingFramework/ProcessingRequestComponent.h"` and, at the end of the constructor:

```cpp
    processingRequests = CreateDefaultSubobject<UProcessingRequestComponent>(TEXT("ProcessingRequests"));
```

### PR13.2 — Station content (B01)
Create the Blueprints of PR2.3 and point each B01 station piece definition's `pieceActorClass` at its Blueprint (B01 BD13). A heat source is a child of `ABuildingLightPieceActor` with a `UProcessingComponent` added in the Blueprint (`Station.HeatSource`, `requiresLitHost = true`); its definition has `emitsLight = true` and, for a campfire, `requiresFuel = true`.

### PR13.3 — `allowedWhileCarrying`
Open `DA_InteractionSettings` (`/Game/Awaken/Interaction`) and add **`Interaction.Machine`** to `allowedWhileCarrying`. Without it, B18's check 5 refuses a player carrying a log at the sawmill with `HandsFull`.

### Verify (Section 13)
Clean build; `BP_AwakenCharacter` shows `ProcessingRequests`; carrying a log, the sawmill's prompt has no blocked reason.

---

# SECTION 14 — Networking Summary (Doc02 19.1, 19.2, 19.6)

**Carrier:** `UProcessingSubsystem` is **server only**. What clients need — the job of each loaded station — is replicated by **`UProcessingComponent::jobView`** (`COND_None`, RepNotify): start time, finish time, progress so far, duration, counts and state. Clients compute progress from it and R12's synchronised clock (§8: "not a continuously replicated progress value"). The lit state of a fire is B01's (`ABuildingLightPieceActor::isLit`).

**Messages (B10 §7, PD17):**

| Message | On the host | On a client |
| --- | --- | --- |
| `Processing.JobStarted` | raised by the subsystem | raised locally when `jobView.recipeId` goes from None to a recipe |
| `Processing.JobReady` | raised when units finish | raised locally when the state becomes Ready or `completedUnits` grows |
| `Processing.JobInterrupted` | raised with the reason (HeatLost, OutputFull, Season, StationLost) | raised locally when the state becomes Paused (the view's reason); a lost station's actor is gone, so only the host raises StationLost |

**Requests and what the host checks (Doc02 19.6):**

| Request | Travels as | Host checks |
| --- | --- | --- |
| Press on a station actor | B18 `serverRequestInteract(station)` | B18's six checks (state, range, line of sight, hands via `allowedWhileCarrying`), then `checkStationPress` → `checkInsert` or the collect rules |
| Insert from the station screen | `UProcessingRequestComponent::serverInsert(station, source, ref, quantity)` | R01's gate (rate, Downed / Restrained, free hands for the bag), `useRange` from the host eye, every rule of PR7 |
| Collect from the station screen | `serverCollect(station)` | R01's gate, `useRange`, PR10 (first request wins, PD15) |

No progress, time or quantity is accepted from a client: the host takes items itself and computes every time.

---

# SECTION 15 — Dev Tools, Tests, the Test Map, Acceptance

**Goal:** what Doc B22 asks of a framework: console commands, the log category, automated tests and the two-player check.
**Spec:** Doc B22 3.4, 3.6 (`LogAwakenProcessing`), 3.7 (data checks), 3.8; B22 table row R13 (the save round trip covers processing jobs and light fuel).
**Depends on:** Section 14.

### Files

```
Private/ProcessingFramework/DevTools/ProcessingDevCommands.cpp      (new)
Private/ProcessingFramework/Stubs/ProcessingTestActors.h/.cpp        (new)
Private/ProcessingFramework/Tests/ProcessingTestWorld.h/.cpp         (new)
Private/ProcessingFramework/Tests/ProcessingSpec.cpp                 (new)
```

### PR15.1 — Dev commands (`ProcessingDevCommands.cpp`)

| Command | Does | Machine |
| --- | --- | --- |
| `Awaken.Processing.List` | every station with a job: recipe, state, progress, units, days left | Host |
| `Awaken.Processing.Insert <itemId> [quantity] [pN]` | the nearest station (≤ 5 m): insert from the bag, player checks skipped | Host |
| `Awaken.Processing.InsertCarried [pN]` | the nearest station: insert the carried item | Host |
| `Awaken.Processing.Collect [pN]` | the nearest station: collect or harvest | Host |
| `Awaken.Processing.GrowDay [count]` | runs `count` growing days with R12's current season (crops only; the real clock does not move) | Host |
| `Awaken.Processing.Validate` | the cross-checks of `validateRecipes`: 0 errors expected | Any |

To move time, use R12's own `Awaken.Time.SkipTo` / `Awaken.Time.SetDay`: jobs follow the clock by themselves.

```cpp
// Doc B22 3.4: the Processing dev commands. Non-shipping only. Host unless noted.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"

// The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
namespace ProcessingDevCommands{
namespace{
    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments, TArray<FString>& outPlain){
        int32 index = 0;
        outPlain.Reset();
        for(const FString& argument : arguments){
            if(argument.Len() > 1 && argument.StartsWith(TEXT("p")) && argument.Mid(1).IsNumeric()){
                index = FCString::Atoi(*argument.Mid(1));
            }else{
                outPlain.Add(argument);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return (gameState != nullptr && gameState->PlayerArray.IsValidIndex(index)) ? gameState->PlayerArray[index].Get() : nullptr;
    }

    UProcessingComponent* nearestStation(UWorld* world, const APawn* pawn){
        UProcessingComponent* best = nullptr;
        float bestDistance = 500.0f;
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            UProcessingComponent* station = UProcessingComponent::findOn(*iterator);
            const float distance = station != nullptr ? FVector::Dist(pawn->GetActorLocation(), iterator->GetActorLocation()) : bestDistance;
            if(distance < bestDistance){
                best = station;
                bestDistance = distance;
            }
        }
        return best;
    }

    bool prepare(UWorld* world, const TArray<FString>& arguments, const TCHAR* usage, APlayerState*& outPlayer, UProcessingComponent*& outStation, UProcessingSubsystem*& outProcessing, TArray<FString>& outPlain){
        outPlayer = resolvePlayer(world, arguments, outPlain);
        APawn* pawn = outPlayer != nullptr ? outPlayer->GetPawn() : nullptr;
        outProcessing = UProcessingSubsystem::get(world);
        outStation = pawn != nullptr ? nearestStation(world, pawn) : nullptr;
        if(!UBFL_Inventory::isServerWorld(world) || outProcessing == nullptr || outStation == nullptr){
            PROCESSING_LOG(Warning, world, "Usage: %s (host; stand within 5 m of a station)", usage);
            return false;
        }
        return true;
    }

    void report(UWorld* world, const TCHAR* what, const FS_ProcessingResult& result){
        const FString outcome = result.succeeded() ? FString::Printf(TEXT("done (%d)"), result.quantity) : FString::Printf(TEXT("refused %s"), *result.failReason.ToString());
        PROCESSING_LOG(Log, world, "%s: %s", what, *outcome);
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        if(processing == nullptr || !UBFL_Inventory::isServerWorld(world)){
            PROCESSING_LOG(Warning, world, "Awaken.Processing.List runs on the host");
            return;
        }
        int32 count = 0;
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            const UProcessingComponent* station = UProcessingComponent::findOn(*iterator);
            const FS_ProcessingStationRecord* record = station != nullptr ? processing->findStation(station->getStationId()) : nullptr;
            if(record == nullptr){
                continue;
            }
            const FS_ProcessingProgress progress = processing->getJobProgress(record->stationId);
            PROCESSING_LOG(Log, world, "   %s %s: %s %.0f%%, %d ready, %d left, %d day(s) left%s", *GetNameSafe(*iterator), *record->job.recipeId.ToString(),
                *progress.stateTag.ToString(), progress.fraction * 100.0f, progress.completedUnits, progress.remainingInputCount, progress.growingDaysLeft,
                record->job.isPaused ? *FString::Printf(TEXT(" (paused: %s)"), *record->job.pauseReasonTag.ToString()) : TEXT(""));
            count++;
        }
        PROCESSING_LOG(Log, world, "%d loaded station(s) with a job, %d in the registry", count, processing->getActiveJobCount());
    }

    void cmdInsert(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.Insert itemId [quantity] [pN]"), player, station, processing, plain) || plain.Num() == 0){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        FS_ItemRef ref;
        ref.itemId = FName(*plain[0]);
        report(world, TEXT("Insert"), processing->insertFromBag(player, station, ref, plain.Num() > 1 ? FCString::Atoi(*plain[1]) : 0, options));
    }

    void cmdInsertCarried(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.InsertCarried [pN]"), player, station, processing, plain)){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        report(world, TEXT("InsertCarried"), processing->insertCarried(player->GetPawn(), station, options));
    }

    void cmdCollect(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.Collect [pN]"), player, station, processing, plain)){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        report(world, TEXT("Collect"), processing->collectJob(player, station, options));
    }

    void cmdGrowDay(const TArray<FString>& arguments, UWorld* world){
        UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        const UTimeSubsystem* time = UTimeSubsystem::get(world);
        if(processing == nullptr || time == nullptr || !UBFL_Inventory::isServerWorld(world)){
            PROCESSING_LOG(Warning, world, "Awaken.Processing.GrowDay runs on the host with Doc R12's clock");
            return;
        }
        const int32 count = arguments.Num() > 0 ? FMath::Max(1, FCString::Atoi(*arguments[0])) : 1;
        // Dev only: growing days with today's season, far enough ahead that the partial day of any planting is past.
        for(int32 index = 0; index < count; index++){
            processing->processGrowingDay(time->getDaysPassed() + 2 + index, time->getCurrentSeason(), time->isSnowyBlockActive(), processing->now());
        }
        PROCESSING_LOG(Log, world, "%d growing day(s) applied", count);
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        const UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        if(processing == nullptr){
            return;
        }
        TArray<FString> errors;
        processing->validateRecipes(errors);
        for(const FString& error : errors){
            PROCESSING_LOG(Error, world, "%s", *error);
        }
        PROCESSING_LOG(Log, world, "Awaken.Processing.Validate: %d error(s)", errors.Num());
    }

    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Processing.List"), TEXT("Every station with a job. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs insertCommand(TEXT("Awaken.Processing.Insert"), TEXT("Awaken.Processing.Insert itemId [quantity] [pN]: insert from the bag into the nearest station. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdInsert));
    FAutoConsoleCommandWithWorldAndArgs insertCarriedCommand(TEXT("Awaken.Processing.InsertCarried"), TEXT("Awaken.Processing.InsertCarried [pN]: insert the carried item. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdInsertCarried));
    FAutoConsoleCommandWithWorldAndArgs collectCommand(TEXT("Awaken.Processing.Collect"), TEXT("Awaken.Processing.Collect [pN]: collect or harvest at the nearest station. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCollect));
    FAutoConsoleCommandWithWorldAndArgs growDayCommand(TEXT("Awaken.Processing.GrowDay"), TEXT("Awaken.Processing.GrowDay [count]: apply growing days with the current season. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdGrowDay));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Processing.Validate"), TEXT("Checks every recipe against the item catalog."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
```

### PR15.2 — The test-only heat station (`Stubs/ProcessingTestActors.h/.cpp`)

```cpp
// Private/ProcessingFramework/Stubs/ProcessingTestActors.h
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "ProcessingTestActors.generated.h"

class UProcessingComponent;

// Test only: a B01 light piece (a campfire) that is a heat-source station, as the content Blueprint of PR2.3 is.
UCLASS()
class AProcessingTestCampfire : public ABuildingLightPieceActor{
    GENERATED_BODY()

public:
    AProcessingTestCampfire();

    UPROPERTY(VisibleAnywhere) TObjectPtr<UProcessingComponent> processing;
};
```

```cpp
// Private/ProcessingFramework/Stubs/ProcessingTestActors.cpp
#include "ProcessingFramework/Stubs/ProcessingTestActors.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"

AProcessingTestCampfire::AProcessingTestCampfire(){
    processing = CreateDefaultSubobject<UProcessingComponent>(TEXT("Processing"));
    processing->stationTags.AddTag(T_Station_HeatSource);
    processing->requiresLitHost = true;
}
```

### PR15.3 — The tier-2 helper (`ProcessingTestWorld.h/.cpp`)

```cpp
// Private/ProcessingFramework/Tests/ProcessingTestWorld.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/Tests/BuildingTestWorld.h"

class AInventoryTestPlayerState;
class UDA_ProcessingRecipe;
class UInventoryData;
class UProcessingComponent;
class UProcessingSubsystem;

// B01's test world (R01 fixture, a 100 m floor, an empty building catalog) plus Processing: test recipes, stations placed
// through B01's real placement, and a frozen clock (B01's testGameTime) that the test moves.
struct FProcessingTestWorld{
    FProcessingTestWorld();

    FBuildingTestWorld build;
    UProcessingSubsystem* processing = nullptr;
    AInventoryTestPlayerState* player = nullptr;
    int64 clock = 100000;
    int32 pieceCount = 0;

    UDA_ProcessingRecipe* addProcessingRecipe(FName recipeId, FName inputItemId, FName outputItemId, int32 outputQuantity, int32 durationSeconds, const FGameplayTag& stationTag);
    // A plain station piece (AProcessingStationPieceActor) carrying that tag.
    UProcessingComponent* makeStation(const FGameplayTag& stationTag, FGuid* outPieceId = nullptr, int32 outputCapacity = 10, int32 inputCapacity = 10);
    // A fueled campfire (B01 light piece, 1200 s of fuel), lit at the current clock.
    UProcessingComponent* makeCampfire(FGuid& outPieceId);
    UInventoryData* bag() const;
    // Moves the frozen clock and advances every timed station to it.
    void setClock(int64 time);
};
```

```cpp
// Private/ProcessingFramework/Tests/ProcessingTestWorld.cpp
#include "ProcessingFramework/Tests/ProcessingTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingStationPieceActor.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/Stubs/ProcessingTestActors.h"

FProcessingTestWorld::FProcessingTestWorld(){
    processing = UProcessingSubsystem::get(build.fixture.world());
    processing->resetRecipesForTest();
    processing->testDay = 0;
    build.building->testGameTime = clock;
    player = build.makeBuilder(FVector(0.0f, 0.0f, 100.0f));
}

UDA_ProcessingRecipe* FProcessingTestWorld::addProcessingRecipe(FName recipeId, FName inputItemId, FName outputItemId, int32 outputQuantity, int32 durationSeconds, const FGameplayTag& stationTag){
    UDA_ProcessingRecipe* recipe = NewObject<UDA_ProcessingRecipe>(processing);
    recipe->recipeId = recipeId;
    recipe->inputItemId = inputItemId;
    recipe->outputItemId = outputItemId;
    recipe->outputQuantity = outputQuantity;
    recipe->durationSeconds = durationSeconds;
    recipe->requiredStationTag = stationTag;
    processing->registerRecipe(recipe);
    return recipe;
}

UProcessingComponent* FProcessingTestWorld::makeStation(const FGameplayTag& stationTag, FGuid* outPieceId, int32 outputCapacity, int32 inputCapacity){
    const FName pieceId(*FString::Printf(TEXT("TestStation%d"), pieceCount));
    UDA_BuildingPieceDefinition* definition = build.addPiece(pieceId, true, FVector(50.0f), 1.0f, 0.0f, {});
    definition->pieceActorClass = TSoftClassPtr<ABuildingPieceActor>(AProcessingStationPieceActor::StaticClass());
    const FGuid placed = build.place(player, pieceId, FVector(300.0f * (pieceCount + 1), 0.0f, 0.0f));
    pieceCount++;
    if(outPieceId != nullptr){
        *outPieceId = placed;
    }
    UProcessingComponent* station = UProcessingComponent::findOn(build.building->findPieceActor(placed));
    if(station != nullptr){
        station->stationTags.AddTag(stationTag);
        station->outputCapacity = outputCapacity;
        station->inputCapacity = inputCapacity;
    }
    return station;
}

UProcessingComponent* FProcessingTestWorld::makeCampfire(FGuid& outPieceId){
    const FName pieceId(*FString::Printf(TEXT("TestCampfire%d"), pieceCount));
    UDA_BuildingPieceDefinition* definition = build.addPiece(pieceId, true, FVector(50.0f), 1.0f, 0.0f, {});
    definition->pieceActorClass = TSoftClassPtr<ABuildingPieceActor>(AProcessingTestCampfire::StaticClass());
    definition->emitsLight = true;
    definition->requiresFuel = true;
    definition->fuelBurnDuration = 3600.0f;
    definition->fuelSecondsPerItem = 1200.0f;
    outPieceId = build.place(player, pieceId, FVector(300.0f * (pieceCount + 1), 0.0f, 0.0f));
    pieceCount++;
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    options.skipCost = true;
    build.building->refuelLight(player, outPieceId, options);           // 1200 s of fuel (B01 BU10)
    build.building->setLightLit(player, outPieceId, true, options);     // lit at the current clock
    return UProcessingComponent::findOn(build.building->findPieceActor(outPieceId));
}

UInventoryData* FProcessingTestWorld::bag() const{
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    return inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
}

void FProcessingTestWorld::setClock(int64 time){
    clock = time;
    build.building->testGameTime = time;
    processing->processDueAt(time);
}

#endif
```

> The test campfire's fuel never ends by itself here: R12's subsystem exists in the automation world, but the world does not tick, so B01's fuel-out timer never fires. That is exactly the "unloaded / skipped" case: Processing reads the fuel end from B01's record and pauses at it.

### PR15.4 — What the tier-2 spec covers

| Describe | Covers | Spec |
| --- | --- | --- |
| Data and save | the recipe is found only at its station tag; Processing is the World participant `Processing.World`; a snapshot restores the same job | 3.1, §9, R13 3.4, B22 R13 row |
| Timed job | a raw meat on a rack: one unit taken, `InProgress`, Ready exactly at the duration, collected as 1 dried meat, the station is clear; a second collect `NothingToCollect` | 3.1, §4.1, PD15 |
| Mid-job insert | a second item while busy is refused `InUse` and the job's start time is unchanged; a seed on a rack `NoRecipe` | round 4 |
| Heat gate | an unlit fire refuses `RequirementNotMet`; put out at 100 s of a 300 s fish: paused, 100 s kept; relit 900 s later: Ready 200 s after the relight | 3.3 (A106 S3-F11) |
| Fuel ends while away | 4 ores of 500 s at a lit furnace with 1200 s of fuel, the clock jumps 5000 s: 2 ingots ready, the third keeps 200 s, 2 stay in the job | 3.5 (A95 UD24, A106) |
| Repeat and output room | a sawmill (output space 1) fed 2 carried logs: one cut, `OutputFull`; collect 4 planks, it resumes; then Ready; a different item is refused | 3.4, PD8, PD9 |
| Boil | a pot of 3 unclean water goes on a lit fire with its water; the water survives a save and load inside the job; after 600 s the pot comes back with 3 clean water | 3.6 (A96, S3-F13), PD10 |
| Crops | a 2-day crop planted on day 10: day 11 (partial) no; day 12 (Spring) yes; day 13 (Winter) paused `Season`; day 14 (Fall) Ready; harvest 3 | 3.2, 3.5 (A95, A98, S3-F22) |
| Spoiled at collection | a fish cooked and left 72 h is collected as the spoiled item | 3.5 table, R01 3.2a |
| Losing a station | a busy rack refuses hand demolition; destroyed, it drops its meat loose and the registry is empty | A92 |

### PR15.5 — `ProcessingSpec.cpp`

```cpp
// Doc B10 guide PR15.5: the automation spec of the Processing framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Stubs/InventoryStubs.h"
#include "ItemInventoryFramework/03Interfaces/BPI_LooseItemSpawner.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "ProcessingFramework/Tests/ProcessingTestWorld.h"

// Unique names: TransportSpec and CarrySpec share this module's unity build (the B09 review finding).
namespace ProcessingSpecHelpers{
    FS_ItemRef processingRef(FName itemId, const FGuid& instanceId = FGuid()){
        FS_ItemRef ref;
        ref.itemId = itemId;
        ref.instanceId = instanceId;
        return ref;
    }

    FS_ProcessingCheckOptions processingSkipChecks(){
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        return options;
    }

    // The reason of the last Processing.JobInterrupted on this world.
    struct FProcessingInterruptWatch{
        FGameplayMessageListenerHandle handle;
        int32 count = 0;
        FGameplayTag reason;

        explicit FProcessingInterruptWatch(UWorld* world){
            handle = UGameplayMessageSubsystem::Get(world).RegisterListener<FS_ProcessingJobMessage>(T_Processing_JobInterrupted.GetTag(), [this](FGameplayTag channel, const FS_ProcessingJobMessage& message){
                count++;
                reason = message.reasonTag;
            });
        }

        ~FProcessingInterruptWatch(){
            handle.Unregister();
        }
    };
}

using namespace ProcessingSpecHelpers;

BEGIN_DEFINE_SPEC(FProcessingSpec, "Awaken.Processing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FProcessingSpec)

void FProcessingSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    Describe("Data and save", [this](){
        It("finds a recipe only at its station, is the World participant, and restores a running job", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            TestNotNull(TEXT("at a rack"), test.processing->findRecipe(TEXT("RawMeat"), FGameplayTagContainer(T_Station_DryingRack.GetTag()), false));
            TestNull(TEXT("not at a fire"), test.processing->findRecipe(TEXT("RawMeat"), FGameplayTagContainer(T_Station_HeatSource.GetTag()), false));
            TestTrue(TEXT("a World save participant (R13 3.4)"), test.processing->GetClass()->ImplementsInterface(UBPI_SaveParticipant::StaticClass())
                && IBPI_SaveParticipant::Execute_getSaveKey(test.processing) == FName(TEXT("Processing.World")));
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            test.setClock(test.clock + 400);
            FInstancedStruct snapshot;
            IBPI_SaveParticipant::Execute_getSnapshotForSave(test.processing, snapshot);
            IBPI_SaveParticipant::Execute_restoreFromSnapshot(test.processing, snapshot, UProcessingSubsystem::currentSnapshotVersion);
            const FS_ProcessingStationRecord* restored = test.processing->findStation(rack->getStationId());
            TestTrue(TEXT("the same job after a restore"), restored != nullptr && restored->job.recipeId == FName(TEXT("DryMeat")) && restored->job.remainingInputCount == 1);
            test.setClock(test.clock + 600);
            TestEqual(TEXT("and it finishes on time"), test.processing->findStation(rack->getStationId())->job.completedUnits, 1);
        });
    });

    Describe("Timed job", [this](){
        It("takes one unit, is ready exactly at its duration, and is collected once", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            const FS_ProcessingResult inserted = test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            TestTrue(TEXT("started with one unit (single-shot)"), inserted.succeeded() && inserted.quantity == 1);
            TestEqual(TEXT("one meat left in the bag"), test.bag()->getTotalQuantity(TEXT("RawMeat")), 1);
            TestTrue(TEXT("InProgress"), rack->getJobView().stateTag == T_Processing_State_InProgress);
            test.setClock(test.clock + 999);
            TestEqual(TEXT("not at 999 s"), rack->getJobView().completedUnits, 0);
            test.setClock(test.clock + 1);
            TestTrue(TEXT("Ready at 1000 s"), rack->getJobView().stateTag == T_Processing_State_Ready);
            TestTrue(TEXT("collected"), test.processing->collectJob(test.player, rack, processingSkipChecks()).succeeded());
            TestEqual(TEXT("one dried meat"), test.bag()->getTotalQuantity(TEXT("DriedMeat")), 1);
            TestNull(TEXT("the station is clear"), test.processing->findStation(rack->getStationId()));
            TestTrue(TEXT("a second collect finds nothing (PD15)"), test.processing->collectJob(test.player, rack, processingSkipChecks()).failReason == T_Processing_FailReason_NothingToCollect);
        });
    });

    Describe("Mid-job insert", [this](){
        It("refuses a second item without touching the job, and an item no recipe takes", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.build.fixture.addStackable(TEXT("Seed_Carrot"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            test.bag()->addStack(TEXT("Seed_Carrot"), 1);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            test.setClock(test.clock + 300);
            TestTrue(TEXT("mid-job: refused InUse (round 4)"), test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks()).failReason == T_Interaction_FailReason_InUse);
            const FS_ProcessingStationRecord* busy = test.processing->findStation(rack->getStationId());
            TestTrue(TEXT("the job is not reset: 300 s kept, one unit"), busy != nullptr && busy->job.progressSoFar == 300 && busy->job.remainingInputCount == 1);
            TestEqual(TEXT("nothing left the bag"), test.bag()->getTotalQuantity(TEXT("RawMeat")), 1);
            TestTrue(TEXT("a seed on a rack: NoRecipe"), test.processing->insertFromBag(test.player, rack, processingRef(TEXT("Seed_Carrot")), 0, processingSkipChecks()).failReason == T_Processing_FailReason_NoRecipe);
        });
    });

    Describe("Heat gate", [this](){
        It("needs a lit fire to start, pauses with its progress when it goes out, and resumes when relit", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawFish"), 50);
            test.build.fixture.addStackable(TEXT("CookedFish"), 50);
            test.addProcessingRecipe(TEXT("CookFish"), TEXT("RawFish"), TEXT("CookedFish"), 1, 300, T_Station_HeatSource);
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            test.bag()->addStack(TEXT("RawFish"), 2);
            FS_BuildCheckOptions buildOptions;
            buildOptions.skipPlayerChecks = true;
            buildOptions.skipCost = true;
            test.build.building->setLightLit(test.player, fireId, false, buildOptions);
            TestTrue(TEXT("unlit: RequirementNotMet (PD13)"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks()).failReason == T_Processing_FailReason_RequirementNotMet);
            test.build.building->setLightLit(test.player, fireId, true, buildOptions);
            TestTrue(TEXT("lit: started"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks()).succeeded());
            FProcessingInterruptWatch watch(test.build.fixture.world());
            test.build.building->testGameTime = test.clock + 100;
            test.build.building->setLightLit(test.player, fireId, false, buildOptions);   // put out at 100 s
            const FS_ProcessingStationRecord* paused = test.processing->findStation(fireId);
            TestTrue(TEXT("paused with 100 s kept (3.3)"), paused != nullptr && paused->job.isPaused && paused->job.progressSoFar == 100);
            TestTrue(TEXT("JobInterrupted: HeatLost"), watch.count == 1 && watch.reason == T_Processing_Reason_HeatLost);
            test.setClock(test.clock + 1000);
            test.build.building->setLightLit(test.player, fireId, true, buildOptions);    // relit 900 s later
            test.setClock(test.clock + 199);
            TestEqual(TEXT("not yet 199 s after the relight"), fire->getJobView().completedUnits, 0);
            test.setClock(test.clock + 1);
            TestTrue(TEXT("Ready 200 s after the relight"), fire->getJobView().stateTag == T_Processing_State_Ready);
        });
    });

    Describe("Fuel ends while away", [this](){
        It("delivers only the whole units cooked until the fuel ended and keeps the rest (A95)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("IronOre"), 50);
            test.build.fixture.addStackable(TEXT("IronIngot"), 50);
            UDA_ProcessingRecipe* smelt = test.addProcessingRecipe(TEXT("SmeltIron"), TEXT("IronOre"), TEXT("IronIngot"), 1, 500, T_Station_Furnace);
            smelt->repeatWhileInputAvailable = true;
            FGuid furnaceId;
            UProcessingComponent* furnace = test.makeCampfire(furnaceId);   // a lit B01 light piece with 1200 s of fuel
            furnace->stationTags.AddTag(T_Station_Furnace);
            test.bag()->addStack(TEXT("IronOre"), 4);
            TestEqual(TEXT("four ores in"), test.processing->insertFromBag(test.player, furnace, processingRef(TEXT("IronOre")), 0, processingSkipChecks()).quantity, 4);
            test.setClock(test.clock + 5000);   // a long absence or a sleep skip
            const FS_ProcessingStationRecord* record = test.processing->findStation(furnaceId);
            TestTrue(TEXT("two whole ingots"), record != nullptr && record->job.completedUnits == 2);
            TestTrue(TEXT("paused at the fuel's end, the third ore keeps 200 s"), record != nullptr && record->job.isPaused && record->job.progressSoFar == 200);
            TestTrue(TEXT("two ores stay in the job"), record != nullptr && record->job.remainingInputCount == 2);
            test.processing->collectJob(test.player, furnace, processingSkipChecks());
            TestEqual(TEXT("two ingots collected"), test.bag()->getTotalQuantity(TEXT("IronIngot")), 2);
        });
    });

    Describe("Repeat and output room", [this](){
        It("idles when its output is full, resumes when collected, and refuses another item", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.build.fixture.addStackable(TEXT("Plank"), 50);
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            UDA_ProcessingRecipe* saw = test.addProcessingRecipe(TEXT("SawLog"), TEXT("Log"), TEXT("Plank"), 4, 120, T_Station_Sawmill);
            saw->repeatWhileInputAvailable = true;
            UProcessingComponent* sawmill = test.makeStation(T_Station_Sawmill, nullptr, 1);
            UCarryComponent* carry = UCarryComponent::findFor(test.player);
            FS_InventoryEntry log;
            log.itemId = TEXT("Log");
            log.totalQuantity = 1;
            for(int32 index = 0; index < 2; index++){
                carry->beginCarry(log);
                TestTrue(TEXT("a log from the hands"), test.processing->insertCarried(test.player->GetPawn(), sawmill, processingSkipChecks()).succeeded());
            }
            FProcessingInterruptWatch watch(test.build.fixture.world());
            test.setClock(test.clock + 1000);
            TestTrue(TEXT("one cut, then OutputFull (3.4)"), sawmill->getJobView().completedUnits == 1 && watch.reason == T_Processing_Reason_OutputFull);
            test.bag()->addStack(TEXT("RawMeat"), 1);
            TestTrue(TEXT("another item is refused"), test.processing->insertFromBag(test.player, sawmill, processingRef(TEXT("RawMeat")), 0, processingSkipChecks()).failReason != FGameplayTag());
            test.processing->collectJob(test.player, sawmill, processingSkipChecks());
            TestEqual(TEXT("four planks"), test.bag()->getTotalQuantity(TEXT("Plank")), 4);
            test.setClock(test.clock + 120);
            TestTrue(TEXT("resumed and finished the second log"), sawmill->getJobView().stateTag == T_Processing_State_Ready);
        });
    });

    Describe("Boil", [this](){
        It("turns the whole content of a pot clean and gives the pot back (3.6)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("UncleanWater"), 10);
            test.build.fixture.addStackable(TEXT("CleanWater"), 10);
            UDA_ItemDefinition* pot = test.build.fixture.addInstanced(TEXT("Pot"), 1, -1.0f);
            pot->categoryTag = T_Item_Category_Container;
            UDA_ProcessingRecipe* boil = test.addProcessingRecipe(TEXT("BoilWater"), TEXT("UncleanWater"), TEXT("CleanWater"), 1, 600, T_Station_HeatSource);
            boil->convertsContainerContents = true;
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            const FS_InventoryEntry potEntry = UBFL_Inventory::makeFreshInstance(test.build.fixture.world(), *pot);
            test.bag()->addInstance(potEntry);
            UInventoryData* water = test.build.fixture.registry()->getContainedInventory(potEntry, true);
            water->addStack(TEXT("UncleanWater"), 3);
            TestTrue(TEXT("the pot goes on the fire, with its water"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("Pot"), potEntry.instanceId), 1, processingSkipChecks()).succeeded());
            // A save and a load: R01 never saved the pot's content (it is under no World root); Processing's record did.
            FInstancedStruct saved;
            IBPI_SaveParticipant::Execute_getSnapshotForSave(test.processing, saved);
            test.build.fixture.registry()->destroyInventory(potEntry.state.containedInventoryId);
            IBPI_SaveParticipant::Execute_restoreFromSnapshot(test.processing, saved, UProcessingSubsystem::currentSnapshotVersion);
            water = test.build.fixture.registry()->findInventory(potEntry.state.containedInventoryId);
            TestTrue(TEXT("the water came back with the job (PD10)"), water != nullptr && water->getTotalQuantity(TEXT("UncleanWater")) == 3);
            if(water == nullptr){
                return;
            }
            test.setClock(test.clock + 600);
            TestTrue(TEXT("collected"), test.processing->collectJob(test.player, fire, processingSkipChecks()).succeeded());
            TestNotNull(TEXT("the pot is back in the bag"), test.bag()->findInstance(potEntry.instanceId));
            TestEqual(TEXT("three clean water"), water->getTotalQuantity(TEXT("CleanWater")), 3);
            TestEqual(TEXT("no unclean water left (A96)"), water->getTotalQuantity(TEXT("UncleanWater")), 0);
        });
    });

    Describe("Crops", [this](){
        It("counts growing days, never the partial day, waits through Winter, and is harvested", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("Seed_Carrot"), 50);
            test.build.fixture.addStackable(TEXT("Carrot"), 50);
            UDA_ProcessingRecipe* grow = test.addProcessingRecipe(TEXT("GrowCarrot"), TEXT("Seed_Carrot"), TEXT("Carrot"), 3, 0, T_Station_SoilPlot);
            grow->isGrowthType = true;
            grow->growthDays = 2;
            UProcessingComponent* plot = test.makeStation(T_Station_SoilPlot);
            test.processing->testDay = 10;
            test.bag()->addStack(TEXT("Seed_Carrot"), 1);
            TestTrue(TEXT("planted"), test.processing->insertFromBag(test.player, plot, processingRef(TEXT("Seed_Carrot")), 0, processingSkipChecks()).succeeded());
            test.processing->processGrowingDay(11, E_Season::Spring, false, test.clock);
            TestEqual(TEXT("the partial day does not count (S3-F22)"), plot->getJobView().growingDaysLeft, 2);
            test.processing->processGrowingDay(12, E_Season::Spring, false, test.clock);
            TestEqual(TEXT("a Spring day counts"), plot->getJobView().growingDaysLeft, 1);
            test.processing->processGrowingDay(13, E_Season::Winter, false, test.clock);
            TestTrue(TEXT("Winter: paused, nothing counted"), plot->getJobView().stateTag == T_Processing_State_Paused && plot->getJobView().growingDaysLeft == 1);
            test.processing->processGrowingDay(14, E_Season::Fall, false, test.clock);
            TestTrue(TEXT("Fall: Ready (3.2: waits for a harvest)"), plot->getJobView().stateTag == T_Processing_State_Ready);
            test.processing->collectJob(test.player, plot, processingSkipChecks());
            TestEqual(TEXT("three carrots"), test.bag()->getTotalQuantity(TEXT("Carrot")), 3);
        });
    });

    Describe("Spoiled at collection", [this](){
        It("grants the spoiled item when the output's time has passed (3.5)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawFish"), 50);
            UDA_ItemDefinition* cooked = test.build.fixture.addStackable(TEXT("CookedFish"), 50);
            test.build.fixture.addStackable(TEXT("SpoiledFish"), 50);
            cooked->canSpoil = true;
            cooked->spoilTimeHours = 72.0f;
            cooked->spoiledItemId = TEXT("SpoiledFish");
            test.addProcessingRecipe(TEXT("CookFish"), TEXT("RawFish"), TEXT("CookedFish"), 1, 300, T_Station_HeatSource);
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            test.bag()->addStack(TEXT("RawFish"), 1);
            test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks());
            test.setClock(test.clock + 300);
            test.setClock(test.clock + 72 * 3600);
            test.processing->collectJob(test.player, fire, processingSkipChecks());
            TestEqual(TEXT("no fresh fish"), test.bag()->getTotalQuantity(TEXT("CookedFish")), 0);
            TestEqual(TEXT("the spoiled fish"), test.bag()->getTotalQuantity(TEXT("SpoiledFish")), 1);
        });
    });

    Describe("Losing a station", [this](){
        It("refuses hand demolition while busy, and a destroyed station drops what it held (A92)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            FGuid rackId;
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack, &rackId);
            test.bag()->addStack(TEXT("RawMeat"), 1);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            FS_BuildCheckOptions demolish;
            demolish.skipPlayerChecks = true;
            TestFalse(TEXT("busy: hand demolition refused"), test.build.building->requestDemolishPiece(test.player, rackId, demolish).succeeded());
            test.build.building->removePiece(rackId, E_PieceRemovalReason::Destroyed, FGuid());
            const UStubLooseItemSpawner* spawner = test.build.fixture.stub<UStubLooseItemSpawner, UBPI_LooseItemSpawner>();
            TestTrue(TEXT("the meat lies loose"), spawner->spawnedEntries.ContainsByPredicate([](const FS_InventoryEntry& entry){
                return entry.itemId == FName(TEXT("RawMeat")) && entry.totalQuantity == 1;
            }));
            TestEqual(TEXT("the registry is empty"), test.processing->getActiveJobCount(), 0);
        });
    });
}

#endif
```

### PR15.6 — The test map
Use the B01 test map (BU14.6). Place a campfire, a drying rack, a soil plot, a sawmill and a furnace from the PR2.3 Blueprints with B01's build mode (or `Awaken.Build.Place <pieceId> free`). Give items with R01's dev commands.

### PR15.7 — Offline acceptance (standalone `-game`, read the log)

1. `Awaken.Processing.Validate` → `0 error(s)`.
2. Light the campfire (press E; refuel first with B01). Give `RawFish`; `Awaken.Processing.Insert RawFish` near it → `Started CookFish`. Press E on the fire to put it out halfway → `JobInterrupted … HeatLost`; light it again → it resumes; `Awaken.Processing.List` shows the remaining time; collect → `CookedFish`.
3. Hold raw meat, press E on the rack → started; press again → refused `InUse`. `Awaken.Time.SkipTo` 4 hours on → `Processing.Prompt.Collect`; press → dried meat.
4. Plant a carrot seed on the plot (press E holding it). `Awaken.Time.SetDay` / skip five mornings in Spring (4 growing days plus the partial day) → Ready; press → 3 carrots.
5. Carry two logs to the sawmill, press E twice → `Fed SawLog`; wait → planks; collect.
6. Light the furnace with little fuel, feed 4 ores, sleep through the night (R12 group skip): fewer ingots than ores, `List` shows the job paused with progress kept.
7. Put a pot of unclean water on a lit fire (`requestInsert` from a debug widget or `Awaken.Processing.Insert Pot 1`), wait 10 game minutes, collect → the pot holds clean water.
8. Save with a cook running and a crop growing; reload: both continue from where they were (`List`).

### PR15.8 — The two-player check (Doc B22 3.8; listen server + 1 client, then a late joiner)

1. The client inserts at the rack; the host sees `JobStarted`; both see the same progress bar (`getJobProgress`) without per-frame traffic.
2. The host puts the campfire out mid-cook; the client's log shows `Processing.JobInterrupted` raised locally.
3. Both press collect on one Ready rack in the same moment: one gets the meat, the other the reason line `NothingToCollect` (PD15).
4. A late joiner sees a running cook and a growing crop with the right state at once.
5. The client demolishes a busy rack by hand: refused, the reason shows only on the client.

Record each row as done or open in the status file.

### Verify (Section 15)
- `Awaken.Processing` 13/13 pass (the spec's 10 `It` blocks plus the 3 `Awaken.Processing.Math` tests, which the same filter runs); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13, B01's `Awaken.Building`, B09's `Awaken.Transport`).
- PR15.7 rows 1–8 verified from the log; PR15.8 done or recorded as open.

---

# Appendix A — Files

```
Public/ProcessingFramework/
    00Enums/E_ProcessingFramework.h                 PR1.1
    01Structs/S_ProcessingFramework.h               PR1.2   (was empty)
    02Tags/T_ProcessingFramework.h                  PR1.3   (was empty)
    04Delegates/D_ProcessingFramework.h             PR1.2
    DA_ProcessingRecipe.h                           PR2.1   (was empty)
    ProcessingComponent.h                           PR6.1   (was empty)
    ProcessingLog.h                                 PR0.2
    ProcessingMath.h                                PR3.1
    ProcessingRequestComponent.h                    PR11.3
    ProcessingStationPieceActor.h                   PR11.2
    ProcessingSubsystem.h                           PR5.1
    UProcessingSettings.h                           PR0.3
Private/ProcessingFramework/
    02Tags/T_ProcessingFramework.cpp                PR1.3   (was empty)
    DA_ProcessingRecipe.cpp                         PR2.1
    ProcessingComponent.cpp                         PR6.2   (was empty)
    ProcessingLog.cpp                               PR0.2
    ProcessingMath.cpp                              PR3.2
    ProcessingRequestComponent.cpp                  PR11.3
    ProcessingStationPieceActor.cpp                 PR11.2
    ProcessingSubsystem.cpp                         PR5.2 (+ PR5.3 TEMPORARY bodies, deleted later)
    ProcessingSubsystemJobs.cpp                     PR7.1, PR10.1, PR11.1
    ProcessingSubsystemRun.cpp                      PR8.2
    ProcessingSubsystemCrops.cpp                    PR9.1
    ProcessingSubsystemLoss.cpp                     PR12.1
    UProcessingSettings.cpp                         PR0.3
    Stubs/ProcessingTestActors.h/.cpp               PR15.2
    DevTools/ProcessingDevCommands.cpp              PR15.1
    Tests/ProcessingMathTests.cpp                   PR3.3
    Tests/ProcessingTestWorld.h/.cpp                PR15.3
    Tests/ProcessingSpec.cpp                        PR15.5
Patched outside Processing:
    BuildingFramework: BuildingSubsystem.h, BuildingSubsystemLights.cpp                  PR4
    GameFrameworkClassTable: AwakenCharacter.h/.cpp                                      PR13.1
    Config/DefaultGame.ini (asset type)                                                  PR2.2
Content:
    /Game/Awaken/Processing/DA_Proc_* (6 recipes)                                        PR2.3
    R01 items (raw, processed, water, seed, crop, plank, ore, ingot, Pot)                PR2.3
    Station Blueprints + B01 pieceActorClass                                             PR2.3, PR13.2
    DA_InteractionSettings: allowedWhileCarrying += Interaction.Machine                  PR13.3
```

# Appendix B — Tags and data to register

| Tag | Status | Declared in |
| --- | --- | --- |
| `Station.HeatSource`, `Station.DryingRack`, `Station.SoilPlot` | spec §5 | `T_ProcessingFramework` |
| `Station.Sawmill`, `Station.Furnace` | PROPOSED (A26-A45, 3.4) | `T_ProcessingFramework` |
| `Processing.State.InProgress`, `Ready`, `Paused` | spec §5 | `T_ProcessingFramework` |
| `Processing.JobStarted`, `JobReady`, `JobInterrupted` | spec §7 | `T_ProcessingFramework` |
| `Processing.Reason.HeatLost`, `OutputFull`, `Season`, `StationLost` | PROPOSED (the ReasonTag of §7) | `T_ProcessingFramework` |
| `Processing.FailReason.NoRecipe`, `RequirementNotMet`, `NothingToCollect` | PROPOSED | `T_ProcessingFramework` |
| `Station.CraftingTable`, `Station.Forge` | R02 (not redefined) | `T_CraftingFramework` |
| `Interaction.Machine` | B11 (used) | `T_InteractionFrameworkExtension` |

DT_ReasonText rows (Doc R10 3.9): the three `Processing.FailReason.*` tags. String Table keys (PLACEHOLDER): `Processing.Prompt.Insert`, `Collect`, `Plant`, `Harvest`.

Data names beyond spec §6: `recipeId`, `growthDays`, `convertsContainerContents` on the recipe; `stationTags`, `requiresLitHost`, `inputCapacity`, `outputCapacity`, `stationId` on the component; the settings. Record fields beyond spec §6: `completedUnits`, `oldestReadyTime`, `pauseReasonTag`, `plantedDay`, `inputEntry`.

# Appendix C — Open points

**Questions for the designer (each has a working default in the guide):**

1. PD1 — the job records live in a host registry (a subsystem), not on the station actor, because 3.5 needs them unloaded and saved. Confirm that §2's "no subsystem" is replaced by 3.5.
2. PD8 — finished units wait in the station (up to `outputCapacity`, default 10) rather than in a separate output container. Confirm the number.
3. PD9 — a single-shot station takes one unit per insert; a repeat station takes as much as it can hold. Confirm.
4. PD11 — when a repeat station holds several finished units, the spoil clock of the collected stack starts at the **oldest** one's finish time. Confirm.
5. PD12 — a campfire's press lights it; cooking on it goes through the station screen (B17). Or should a campfire get a second interaction (a hold?) for "cook"?
6. PD13 — an unlit fire refuses a new cook (`RequirementNotMet`) instead of starting it paused. Confirm.
7. PD14 — a crop shows `Paused` (reason `Season`) through Winter and Snowy days. Confirm that the player may see that state.
8. PD14 — rain speedup stays 0 and unwired until B14 keeps daily rain hours (A106 S3-F03). Confirm the order of work.
9. The sawmill's numbers (1 log → 4 planks, 120 s) and the furnace (1 ore → 1 ingot, 600 s) are PLACEHOLDERS. Confirm or give numbers.
10. Who can collect a station's output: anyone (shared, PD15). Confirm, or owner-only?
11. PD14 — the rollover into day d+1 credits a growing day using the season of day d+1 (the day that starts), which is "one rollover in Spring, Summer or Fall" read literally: the last Fall day earns nothing and the last Winter day counts. Should it be the season of the day that ended instead (`UTimeMathLibrary::deriveCalendar(dayStartTime - 1, …)`)?
12. A92 — "fuel drops" when a fire collapses: B01 stores fuel as seconds of burning. Should B01 drop `floor(fuel / fuelSecondsPerItem)` fuel items at the piece, or is the fuel lost?

**Handoffs to other owners:**

| Owner | What |
| --- | --- |
| B01 (Yasir) | Accept the PR4 patch (`extinguishLight` takes the due time); the station Blueprints and `pieceActorClass` (PR13.2); the fuel drop of a collapsed fire (question 12) |
| R01 | Optional: a "keep contents" variant of `takeOutOfBag` for a Portable Container, so PR7 need not call `removeInstance` itself (PD10) |
| B17 | The station screen: the container screen with an input slot, an output slot and `getJobProgress`, calling `requestInsert` / `requestCollect` (review B10-04); the reason lines of the three `Processing.FailReason.*` tags; a station notification on `JobReady`; for `JobInterrupted` with `Processing.Reason.HeatLost` **no notice** (A106 S3-F11), only the progress bar's paused state |
| B14 | A daily rain-hours total so crops can credit rain (A106 S3-F03); "a plot under a roof gets no bonus" |
| R09 / R15 | Station loops from `JobStarted` / `JobReady` / `JobInterrupted` (local on every machine), the crop's growth stages from `UProcessingComponent::onJobChanged` |
| R10 | String Table rows for the four prompt keys; DT_ReasonText rows for the three refusals |
| R13 | List `Processing.World` with the World participants; the B22 save round-trip test includes processing jobs |
| R01 | Set `requiresProcessing` / `linkedProcessingRecipe` on the raw items (content); `Awaken.Processing.Validate` checks them |
| B04 | Replace the TEMPORARY host eye (`GetPawnViewLocation`) in `checkPlayerNear`, as in B18 |
| Doc02 18.1 | When areas stream, a station's component comes and goes; the registry already works without it |

# Appendix D — Definition of done

- Clean Editor Development build, no new warnings; whole-module unity stress build clean (`-StressTestUnity -DisableAdaptiveUnity`).
- `Awaken.Processing` 13/13 green (spec 10/10 plus Math 3/3); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13, B01 `Awaken.Building`, B09 `Awaken.Transport`).
- `Awaken.Processing.Validate` = 0 errors on the content; *Data Validation* on `/Game/Awaken/Processing` = 0 errors.
- PR15.7 steps 1–8 verified from the log; PR15.8 done or recorded as open.
- Doc02 §20.7 checklist: no PascalCase project names, no `b` prefixes, `E_/FS_/BPI_/FD_/T_` everywhere, braces per 20.4, the 00Enums–04Delegates layout with one file per category, every Unreal-forced name listed in 0.1.
- After finishing (the project's framework routine): add the **Doc B10 Processing** section to `Implementation Guide/IMPLEMENTATION_STATUS.md` (sections table PR0–PR15, deviations, open/handoffs, build/test log, imported FAB assets — same format as R01/R05/B07/R02), run `graphify update .`, then commit and push to `yasir`.
