# Survival Tick Framework (Doc B03): Step-by-Step Implementation Guide

**For:** TheAwaken, Unreal Engine 5.8, Rider, C++ only
**Built from:** `Framework_v13.rar` (Doc B03 with the amendment of this session, Doc R07, Doc B22, Doc02 Conventions, Tag Registry) and the code in `TheAwaken.zip`
**Guide version:** 1.2 (version 1.1 plus a safety floor under the stamina multipliers, Step 11.6)
**Spec files changed before this guide was written:** `TheAwaken_DocB03_SurvivalTickFramework_ImplementationSpec.docx`, `TheAwaken_DocR07_CharacterAnimationFramework_ReworkSpec_updated.docx`, `TheAwaken_TagRegistry (1).docx` (Tired and Exhausted now slow walking; Doc R07 reads the tier tags, Doc B03 only grants them, new Doc B03 3.9)

> **Spec status (check before you rely on the amended parts).** This guide was built from `Framework_v13`. The `Framework_v14.zip` that came with the review does not contain those amendments: its Doc B03 has no section 3.9, its Doc R07 has no Survival tier tags and no `DA_SurvivalSpeedMultipliers`, and its Tag Registry has only the `Survival.*` wildcard rows. Everything this guide says about B03 3.9, the R07 speed table and the twelve tier tags is therefore PROPOSED (Appendix A 7) until those three documents are merged into the next spec version.

> **Review corrections in version 1.1.** (1) Step 11.5 is new: Item's test fixture must put the survival and health stubs back, or the Item specs that read them get `nullptr`. (2) `restoreFromSnapshot` no longer fails the whole character load when the meter data is missing. (3) `OnRep_meters` raises `TierChanged` for a player who first receives the meters already in a debuff tier. (4) `resetsOnRespawn` on the definition replaces the test on `sleepRule` in `applyRespawnState`. (5) Test 6 step 3 and 14.5 steps 4 and 6 are rewritten: the death arithmetic was wrong, and a group sleep skip cannot fire while a counted player is awake. (6) The Camera handoff reads the starting tiers. Appendix A rows 16 to 18 list the additions.

> **Version 1.2.** Step 11.6 is new: a floor of 0.1 under the two stamina multipliers, because several survival tier effects add to them and nothing clamps the attributes (found in the review of version 1.1). It edits three existing files in Stats and Ability. Test 6 (`Awaken.Survival.StaminaMultiplierFloor`) is new, so the tests that run by hand are now 7 to 10. Appendix A row 19 lists the addition.

> **How to use this guide.** Work the steps in order. Every new file is given complete: copy it as it is. The five existing files that must change are shown as "find this, replace it with that" (Step 11). Close the Unreal editor before every build, because the headers contain `UCLASS` and `USTRUCT` changes (Live Coding cannot do those). After you add files, regenerate the project files once (right click the `.uproject`, Generate project files; in Rider use Regenerate).
> Paths are written from the folder that holds `TheAwaken.Build.cs`.
> The numbers in this guide are **placeholders** (Doc B03 13, Index A100). They are data. Set them in the editor (Step 12) and tune them in play.

---

## Part 0: What you are building

Doc B03 is the heartbeat of survival. It owns four meters: **Hunger, Thirst, Fatigue and Illness**, and one more number, the **blood amount** on the player. Every few real seconds a server timer moves each meter by the rule of its data asset, finds the tier the meter is now in (for example Hungry), and applies that tier's GameplayEffect (slower stamina regeneration, a tag, and at the worst tiers a slow loss of health). Everything else is an event: eating, drinking, sleeping, being splashed with blood, entering a river, a time skip.

What the player sees and what you must be able to prove at the end of this guide:

| Meter | Goes | Tiers (0 first) | What each tier does (placeholders) |
| --- | --- | --- | --- |
| Hunger | down with time | Full, Peckish, Hungry, Starving | tier 1 and 2 lower stamina regeneration; tier 2 also slows walking (Doc R07); tier 3 costs health |
| Thirst | down with time | Hydrated, Thirsty, Dehydrated, Parched | same shape as Hunger, faster |
| Fatigue | down with time, reset by sleep | Rested, Tired, Exhausted | stamina drains faster; walking slows (designer-confirmed, Doc B03 3.9); never costs health |
| Illness | up, driven by sources | Healthy and four tiers | stamina penalty, lower maximum stamina, slower walking and health loss, then a heavier health loss at Critical |

### 0.1 What already exists in `TheAwaken.zip` (checked while writing this guide)

| Where | What is there | What this guide does with it |
| --- | --- | --- |
| `Public/SurvivalTickFramework/SurvivalMeterComponent.h` and `Private/.../SurvivalMeterComponent.cpp` | A TEMPORARY stub whose `isHungryOrThirsty()`, `hasBlood()`, `isIll()` always return false | **Replaced** (Step 9). The three names and meanings stay, so Doc R08 keeps compiling |
| `00Enums/E_SurvivalTickFramework.h`, `01Structs/S_SurvivalTickFramework.h`, `02Tags/T_SurvivalTickFramework.h/.cpp`, `DA_SurvivalMeterDefinition.h` | Empty placeholder files | **Filled** (Steps 3, 4, 5, 7) |
| `AAwakenPlayerState` | Already creates `survivalMeters` (`USurvivalMeterComponent`) next to the Ability System Component (Mixed replication mode) | One member and one line are added for the save participant (Step 11) |
| `UVitalsRegenComponent` | Reads the three queries, and has `reevaluate()` | Called by this framework when a tier or the blood changes (Doc R08 3.8) |
| `UInventoryServices` and `UStubSurvivalService` (Doc R01) | The seam Item calls for `modifyMeter`, `registerIllnessSource`, `isIllnessActive`, answered by a stub | **Replaced at run time** by `USurvivalServices` (Step 10), the same way `UCombatServices` replaced the health stub. The stub class stays, because Item's tests read it. They do not run on a registry of their own: their fixture starts a normal game instance, where the real service replaces the stub, so Step 11.5 puts the stub back inside the fixture |
| `UCombatServices`, `DamageType.Starvation / Dehydration / Illness`, `Combat.BloodSplashed` | Ready | Health loss goes through the normal damage path; blood arrives by message |
| `UDifficultySubsystem::isMeterActive` | Ready | Peaceful switches meters off |
| `UTimeSubsystem` (`getRealSecondsPerGameDay`, `isGroupSleepSkipRunning`, `getSkipRegisteredPlayers`, `Time.SkipAnnounced`) | Ready | Drives the step length and the sleep rules |
| `UWeatherSubsystem::getColdExposureRate`, `getRainStrength`, `UShelterComponent` (on the character), `UBFL_Equipment::getTotalWarmth` | Ready | Cold source, rain washing, warm clothes |
| `Water.Entered` / `Water.Exited` (Doc B21) | Ready | Blood washing, freezing-water bump |
| `GameFlowRestoreOrder` rows P5a and P5b | Marked TODO_B03 with no save key | P5a gets the key `Survival.Character` (Step 11) |
| Camera (`CameraMessageBindings`) and HUD | Waiting for the payload header of `Survival.Meter.TierChanged` | Payload structs are created here; binding them is a handoff (Step 13) |

### 0.2 The files this guide creates

| Kind | File |
| --- | --- |
| Log | `SurvivalLog.h/.cpp` |
| Enums, structs, tags | `00Enums/E_SurvivalTickFramework.h`, `01Structs/S_SurvivalTickFramework.h`, `02Tags/T_SurvivalTickFramework.h/.cpp` |
| Pure maths (tier 1 tests run against it) | `SurvivalMathLibrary.h/.cpp` |
| Data | `DA_SurvivalMeterDefinition.h/.cpp`, `DA_SurvivalTuning.h`, `USurvivalSettings.h/.cpp` |
| Tier effects (12 small GameplayEffect classes) | `GE_SurvivalTiers.h/.cpp` |
| The component | `SurvivalMeterComponent.h`, `SurvivalMeterComponent.cpp`, `SurvivalMeterComponentInputs.cpp` |
| The seam | `SurvivalServices.h/.cpp` |
| Save | `SurvivalSaveParticipant.h/.cpp` |
| Dev tools and tests | `SurvivalCheatCommands.cpp`, `Tests/SurvivalTickFrameworkTests.cpp` |

All of it lives in `Public/SurvivalTickFramework/` and `Private/SurvivalTickFramework/`. No change to `TheAwaken.Build.cs` is needed.

### 0.3 Rules this guide follows (Doc02 section 20)

Function and variable names are lowerCamelCase; booleans have no `b` prefix; `E_`, `FS_`, `DA_`, `T_`, `BPI_`; braces open on the same line (`if(x){`); no `Tick` (one repeating timer instead, Doc02 5); only the server changes state, and meters reach only the owning client (Doc02 8); messages are raised on the server and then locally for the owning player (Doc02 19.2). A header may hold several types (Doc02 20.2), which is why the twelve tier effects share one file.

---

## Step 1: Prepare the folder

Open `Public/SurvivalTickFramework/` and `Private/SurvivalTickFramework/`. The empty placeholder files stay where they are; you will fill them. Create the new files named in 0.2 as you meet them in the steps below. Compile after the steps marked **Compile checkpoint**.

**Do not delete** `Private/ItemInventoryFramework/Stubs/InventoryStubs.h/.cpp`. `UStubSurvivalService` stays: Item's tests read it (`InventorySpec.cpp`, `InventorySectionSpec.cpp`). Their fixture does not build a registry of its own: it starts a normal game instance, so this framework's service replaces the stub in it. Step 11.5 fixes that inside the fixture.

---

## Step 2: The log category

Doc B22 3.6 wants one log category per framework. Turn it up in the editor with `Log LogAwakenSurvival Verbose`.


**File: `Public/SurvivalTickFramework/SurvivalLog.h`**

```cpp
// Public/SurvivalTickFramework/SurvivalLog.h
#pragma once

#include "CoreMinimal.h"

// Doc B22 3.6. One category per framework. Turn it up with: Log LogAwakenSurvival Verbose
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSurvival, Log, All);
```

**File: `Private/SurvivalTickFramework/SurvivalLog.cpp`**

```cpp
#include "SurvivalTickFramework/SurvivalLog.h"

DEFINE_LOG_CATEGORY(LogAwakenSurvival);
```

---

## Step 3: The enums

`E_SurvivalMeterType` is the fixed list of meters (Doc B03 5). `E_SurvivalSleepRule` (a small guide addition) lets the data asset say what a sleep does to each meter, so no code names Hunger or Fatigue.

Replace the content of the empty file.


**File: `Public/SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h`**

```cpp
// Public/SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "E_SurvivalTickFramework.generated.h"

// Doc B03 section 5. Fixed and small: adding a fifth meter is a deliberate code change.
// Tier index is deliberately not an enum (tier count and meaning differ per meter): it is a plain integer
// resolved against the TierThresholds of the meter's DA_SurvivalMeterDefinition.
UENUM(BlueprintType)
enum class E_SurvivalMeterType : uint8{
    Hunger,
    Thirst,
    Fatigue,
    Illness
};

// Doc B03 3.2a and 3.3 (PROPOSED name). What a successful sleep does to a meter. Chosen per meter in the data asset.
UENUM(BlueprintType)
enum class E_SurvivalSleepRule : uint8{
    // Illness: sleeping does not change it.
    None,
    // Hunger and Thirst: the sleep cost of 3.2a (the value after waking is a share of the value before).
    Cost,
    // Fatigue: back to Rested (the maximum).
    ResetToMax
};
```

---

## Step 4: The structs

| Struct | Used for |
| --- | --- |
| `FS_SurvivalMeterState` | One meter at run time: value, tier, the illness source tags. Replicated to the owner |
| `FS_IllnessSource` | One standing contribution to Illness. Server only |
| `FS_SurvivalTierChangedMessage`, `FS_SurvivalCriticalMessage` | The two messages of Doc B03 section 9 (Camera and HUD read them) |
| `FS_SurvivalBloodChangedMessage` | PROPOSED. Closes the open "blood amount message" item of the Camera |
| `FS_IllnessSourceSaveRecord`, `FS_SurvivalMeterSaveRecord`, `FS_SurvivalSaveRecord` | The Character save. Only `SaveGame` fields are saved. The wrapper `FS_SurvivalSaveRecord` exists because Save stores one struct per participant. **The tier is not saved**: it is derived again from the value on load |

Replace the content of the empty file.


**File: `Public/SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h`**

```cpp
// Public/SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "S_SurvivalTickFramework.generated.h"

// Doc B03 section 7. The runtime instance of one meter. Replicated to the owning client only (section 10).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalMeterState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(BlueprintReadOnly)
    float currentValue = 0.0f;

    // Index into the TierThresholds of the definition. 0 is the state with no debuff.
    UPROPERTY(BlueprintReadOnly)
    int32 currentTierIndex = 0;

    // Illness only: which sources are active, for the "why am I sick" display (Survival.IllnessSource.*).
    UPROPERTY(BlueprintReadOnly)
    TArray<FGameplayTag> activeSourceTags;
};

// One standing contribution to the Illness meter (3.4). Server only, never replicated: the tags replicate through
// FS_SurvivalMeterState.activeSourceTags.
USTRUCT()
struct THEAWAKEN_API FS_IllnessSource{
    GENERATED_BODY()

    UPROPERTY()
    FGameplayTag sourceTag;

    // Illness points per in-game hour.
    UPROPERTY()
    float ratePerGameHour = 0.0f;

    // In-game hours left. Only read when hasDuration is true (eating and drinking sources). Cold has no duration.
    UPROPERTY()
    float timeLeftHours = 0.0f;

    UPROPERTY()
    bool hasDuration = false;
};

// Doc B03 section 9. Survival.Meter.TierChanged. Delivery: Server, then local to the owning player (Doc02 19.2).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalTierChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    // The Survival.Meter.* tag of the meter. The Camera adapter uses it as its filter.
    UPROPERTY(BlueprintReadOnly)
    FGameplayTag meterTag;

    UPROPERTY(BlueprintReadOnly)
    int32 oldTier = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 newTier = 0;
};

// Doc B03 section 9. Survival.Meter.CriticalThresholdReached: the meter just entered its first tier that costs health.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalCriticalMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(BlueprintReadOnly)
    FGameplayTag meterTag;
};

// PROPOSED (closes Camera open item row 4, "the blood amount message"). Survival.Blood.Changed, local to the owning player.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalBloodChangedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    float amount = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float maxAmount = 100.0f;
};

// ---- Save records (Doc B03 section 7 and 11, Doc R13). Only SaveGame properties are saved, never renamed or reordered (Doc02 19.3). ----

// An eating or drinking source with its time left. Cold is not saved: it is derived from the world after loading.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_IllnessSourceSaveRecord{
    GENERATED_BODY()

    // The tag name, not the tag: a renamed tag then fails soft on load.
    UPROPERTY(SaveGame)
    FName sourceTag;

    UPROPERTY(SaveGame)
    float timeLeftHours = 0.0f;
};

// Tier is not stored: it is derived from currentValue on load against the thresholds of that day.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalMeterSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    UPROPERTY(SaveGame)
    float currentValue = 0.0f;

    // Illness only.
    UPROPERTY(SaveGame)
    TArray<FS_IllnessSourceSaveRecord> activeSources;
};

// The record of the Character save (Doc B03 section 11). The wrapper exists because Save stores one struct per participant.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SurvivalSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    int32 version = 1;

    UPROPERTY(SaveGame)
    TArray<FS_SurvivalMeterSaveRecord> meters;

    // Section 3.7: the blood amount is saved with the meters.
    UPROPERTY(SaveGame)
    float bloodAmount = 0.0f;
};
```

---

## Step 5: The tags

Twenty-four native tags: the three meter tags, the two message tags, the blood message tag, five illness sources, the immersion tag, and twelve tier-debuff tags (`Survival.Tier.Debuff.<Meter>.Tier<N>`). The tier tags are the contract with Doc R07: every tier effect grants its tag, and R07's speed table reads it (Doc B03 3.9).

`Survival.Meter.Illness` already exists: Doc R01 defined it (`T_Survival_Meter_Illness` in `T_ItemInventoryFramework.h`). Do **not** define it again; include that header where you need it (the files below already do).

Replace the content of the two empty files.


**File: `Public/SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h`**

```cpp
// Public/SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Doc B03 section 6. Survival.Meter.Illness is declared by Doc R01 (T_ItemInventoryFramework.h) and is not declared again here:
// include ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h to use T_Survival_Meter_Illness.

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Hunger);    // Identifies the meter in broadcasts and UI bindings
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Thirst);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Fatigue);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_TierChanged);    // Message. Payload FS_SurvivalTierChangedMessage. Server, then local to the owning player
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_CriticalThresholdReached);    // Message. Payload FS_SurvivalCriticalMessage
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Blood_Changed);    // Message (PROPOSED). Payload FS_SurvivalBloodChangedMessage. Local to the owning player
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_UntreatedWater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_SpoiledFood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_RawMeat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_Cold);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_Blood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Event_Immersion);    // Source tag of the one-shot Illness bump from freezing water (PROPOSED)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Fatigue_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Fatigue_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier4);
```

**File: `Private/SurvivalTickFramework/02Tags/T_SurvivalTickFramework.cpp`**

```cpp
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"

// Names are final once saved or shipped (Doc02 19.3). Never rename a tag; add a new one.

UE_DEFINE_GAMEPLAY_TAG(T_Survival_Meter_Hunger, "Survival.Meter.Hunger");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Meter_Thirst, "Survival.Meter.Thirst");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Meter_Fatigue, "Survival.Meter.Fatigue");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Meter_TierChanged, "Survival.Meter.TierChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Meter_CriticalThresholdReached, "Survival.Meter.CriticalThresholdReached");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Blood_Changed, "Survival.Blood.Changed");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_IllnessSource_UntreatedWater, "Survival.IllnessSource.UntreatedWater");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_IllnessSource_SpoiledFood, "Survival.IllnessSource.SpoiledFood");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_IllnessSource_RawMeat, "Survival.IllnessSource.RawMeat");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_IllnessSource_Cold, "Survival.IllnessSource.Cold");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_IllnessSource_Blood, "Survival.IllnessSource.Blood");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Event_Immersion, "Survival.Event.Immersion");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Hunger_Tier1, "Survival.Tier.Debuff.Hunger.Tier1");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Hunger_Tier2, "Survival.Tier.Debuff.Hunger.Tier2");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Hunger_Tier3, "Survival.Tier.Debuff.Hunger.Tier3");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Thirst_Tier1, "Survival.Tier.Debuff.Thirst.Tier1");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Thirst_Tier2, "Survival.Tier.Debuff.Thirst.Tier2");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Thirst_Tier3, "Survival.Tier.Debuff.Thirst.Tier3");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Fatigue_Tier1, "Survival.Tier.Debuff.Fatigue.Tier1");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Fatigue_Tier2, "Survival.Tier.Debuff.Fatigue.Tier2");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Illness_Tier1, "Survival.Tier.Debuff.Illness.Tier1");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Illness_Tier2, "Survival.Tier.Debuff.Illness.Tier2");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Illness_Tier3, "Survival.Tier.Debuff.Illness.Tier3");
UE_DEFINE_GAMEPLAY_TAG(T_Survival_Tier_Debuff_Illness_Tier4, "Survival.Tier.Debuff.Illness.Tier4");
```

---

## Step 6: The maths library

All the arithmetic of the framework is here, with no world and no game instance: the tier of a value, one step of decay, the sleep cost, the Illness rate, blood washing. The component only collects the inputs and calls these functions. That is what lets the first tests (Step 14) run in a second.

The sleep cost follows the worked examples of Doc B03 3.2a: round the value to a whole point first, test it against half of the maximum, multiply, round again, and a result of exactly half a point rounds up. (100 gives 50, 60 gives 30, 49 gives 15, 40 gives 12, 33 gives 10.)


**File: `Public/SurvivalTickFramework/SurvivalMathLibrary.h`**

```cpp
// Public/SurvivalTickFramework/SurvivalMathLibrary.h
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "SurvivalMathLibrary.generated.h"

// The pure arithmetic of Doc B03: numbers in, numbers out, no world and no game instance. Tier 1 tests run against it
// in seconds (Doc B22 3.7). USurvivalMeterComponent only gathers the inputs and calls these.
UCLASS()
class THEAWAKEN_API USurvivalMathLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()
public:
    // 3.1. The tier a value falls in. Entry 0 of tierThresholds is ignored (tier 0 is the default).
    // worseWhenHigher false: tier i (i >= 1) begins when value <= tierThresholds[i]. true: when value >= tierThresholds[i].
    // The highest tier whose threshold is crossed wins.
    static int32 computeTier(float value, const TArray<float>& tierThresholds, bool worseWhenHigher);

    // Data check: from entry 1 on, every threshold is strictly worse than the one before it.
    static bool areThresholdsOrdered(const TArray<float>& tierThresholds, bool worseWhenHigher);

    // 3.1. One step of the baseline change. The result stays between 0 and maxValue.
    static float stepValue(float value, float ratePerGameHour, float gameHours, float maxValue);

    // Doc03 section 3.1 / Doc R12 3.1: real seconds to in-game hours (24 hours make one in-game day).
    static float secondsToGameHours(float realSeconds, float realSecondsPerGameDay);

    // 3.2a. The value after a sleep: first round the value to a whole point, then test it against half of the maximum,
    // then multiply and round to a whole point again. A result of exactly half a point rounds up (Index A96, question 142).
    static float applySleepCost(float valueBeforeSleep, float maxValue, float halfFraction, float highFactor, float lowFactor);

    // 3.4. The Illness rate per in-game hour: different sources add, the same source never stacks with itself (the
    // strongest entry of a tag counts), and the sum has a cap (Index A100). A cap below zero means no cap.
    static float sumIllnessRate(const TArray<FS_IllnessSource>& sources, float rateCap);

    // 3.7. The blood amount after washing for some in-game hours. Never below zero.
    static float washBlood(float amount, float washPerGameHour, float gameHours);

    // Round half up, with a tiny allowance so 10.5 stored as 10.499999 still rounds up.
    static float roundToWholePoint(float value);
};
```

**File: `Private/SurvivalTickFramework/SurvivalMathLibrary.cpp`**

```cpp
#include "SurvivalTickFramework/SurvivalMathLibrary.h"

int32 USurvivalMathLibrary::computeTier(float value, const TArray<float>& tierThresholds, bool worseWhenHigher){
    for(int32 tier = tierThresholds.Num() - 1; tier >= 1; tier--){
        const bool crossed = worseWhenHigher ? value >= tierThresholds[tier] : value <= tierThresholds[tier];
        if(crossed){
            return tier;
        }
    }
    return 0;
}

bool USurvivalMathLibrary::areThresholdsOrdered(const TArray<float>& tierThresholds, bool worseWhenHigher){
    for(int32 tier = 2; tier < tierThresholds.Num(); tier++){
        const bool worse = worseWhenHigher ? tierThresholds[tier] > tierThresholds[tier - 1] : tierThresholds[tier] < tierThresholds[tier - 1];
        if(!worse){
            return false;
        }
    }
    return true;
}

float USurvivalMathLibrary::stepValue(float value, float ratePerGameHour, float gameHours, float maxValue){
    return FMath::Clamp(value + ratePerGameHour * gameHours, 0.0f, maxValue);
}

float USurvivalMathLibrary::secondsToGameHours(float realSeconds, float realSecondsPerGameDay){
    if(realSecondsPerGameDay <= 0.0f || realSeconds <= 0.0f){
        return 0.0f;
    }
    return realSeconds / realSecondsPerGameDay * 24.0f;
}

float USurvivalMathLibrary::roundToWholePoint(float value){
    return static_cast<float>(FMath::FloorToInt(value + 0.5f + 0.0001f));
}

float USurvivalMathLibrary::applySleepCost(float valueBeforeSleep, float maxValue, float halfFraction, float highFactor, float lowFactor){
    const float shown = roundToWholePoint(valueBeforeSleep);
    if(shown <= 0.0f){
        return 0.0f;
    }
    const float factor = shown >= maxValue * halfFraction ? highFactor : lowFactor;
    return roundToWholePoint(shown * factor);
}

float USurvivalMathLibrary::sumIllnessRate(const TArray<FS_IllnessSource>& sources, float rateCap){
    float sum = 0.0f;
    for(int32 index = 0; index < sources.Num(); index++){
        // The same source never stacks with itself: only the strongest entry of a tag counts.
        bool isStrongestOfItsTag = true;
        for(int32 other = 0; other < sources.Num(); other++){
            if(other == index || sources[other].sourceTag != sources[index].sourceTag){
                continue;
            }
            const bool otherIsStronger = sources[other].ratePerGameHour > sources[index].ratePerGameHour;
            const bool tieGoesToTheEarlierEntry = sources[other].ratePerGameHour == sources[index].ratePerGameHour && other < index;
            if(otherIsStronger || tieGoesToTheEarlierEntry){
                isStrongestOfItsTag = false;
                break;
            }
        }
        if(isStrongestOfItsTag){
            sum += FMath::Max(0.0f, sources[index].ratePerGameHour);
        }
    }
    return rateCap >= 0.0f ? FMath::Min(sum, rateCap) : sum;
}

float USurvivalMathLibrary::washBlood(float amount, float washPerGameHour, float gameHours){
    return FMath::Max(0.0f, amount - washPerGameHour * gameHours);
}
```

> **Compile checkpoint 1.** Build now. The old stub component still compiles, so nothing else breaks. If you see `E_SurvivalMeterType` redefinition errors, you pasted the enum into a second file: the enum lives only in `00Enums/E_SurvivalTickFramework.h`.

---

## Step 7: The data assets and the settings

Three small classes:

| Class | What it holds |
| --- | --- |
| `UDA_SurvivalMeterDefinition` | One asset per meter (Doc B03 8.1): maximum, start value, direction, decay per game hour, tier thresholds, tier effects, tier name keys, health loss per tier, regeneration limit tier, sleep rule |
| `UDA_SurvivalTuning` | PROPOSED. The numbers that belong to no single meter: the step interval, the Illness source rates and cap, the cold and warm-clothes numbers, the blood numbers |
| `USurvivalSettings` | Project Settings, Game, **Awaken Survival**: which definitions and which tuning asset to load |

Two ideas to know before you read the code:

* The three tier arrays on the definition are **parallel**: entry *i* describes tier *i*. Tier 0 is "no debuff", so `tierThresholds[0]` is ignored and `tierEffects[0]` stays empty. A data check (`isDefinitionValid`) refuses assets whose arrays do not line up or whose thresholds do not get worse with every tier.
* A low value is bad for Hunger, Thirst and Fatigue (tier *i* begins when the value falls to or below its threshold). A high value is bad for Illness (tier *i* begins when the value rises to or above its threshold). `worseWhenHigher` says which.

**Deviation from the spec (written back in Appendix A):** the spec's `bBottomTierDrainsHP` and `HPDrainRatePerGameHour` become one array, `hpDrainPerGameHourByTier`, because Illness costs health in two tiers.

Replace the content of the empty `DA_SurvivalMeterDefinition.h` and create the other files.


**File: `Public/SurvivalTickFramework/DA_SurvivalMeterDefinition.h`**

```cpp
// Public/SurvivalTickFramework/DA_SurvivalMeterDefinition.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "DA_SurvivalMeterDefinition.generated.h"

class UGameplayEffect;

// Doc B03 8.1. One asset per meter: Hunger, Thirst, Fatigue, Illness. A fifth meter is a new asset (and a new enum value).
// Every number here is a PLACEHOLDER set in playtest (Doc B03 13, Index A100; Doc00 2.7: numbers are data).
// The three tier arrays are PARALLEL: index i describes tier i. Tier 0 is the state with no debuff, so tierThresholds[0]
// is ignored and tierEffects[0] stays empty.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SurvivalMeterDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;

    // Text key of the meter name (Doc R10 3.3: player-facing text is a key, never a sentence).
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    FName meterNameKey;

    UPROPERTY(EditDefaultsOnly, Category = "Meter", meta = (ClampMin = "1"))
    float maxValue = 100.0f;

    // At world creation (3.1, Index A106 S3-F15): Hunger, Thirst and Fatigue start at the maximum, Illness at 0.
    UPROPERTY(EditDefaultsOnly, Category = "Meter", meta = (ClampMin = "0"))
    float startValue = 100.0f;

    // False for Hunger, Thirst and Fatigue (a LOW value is bad). True for Illness (a HIGH value is bad).
    UPROPERTY(EditDefaultsOnly, Category = "Meter")
    bool worseWhenHigher = false;

    // Value change per in-game hour, SIGNED (Hunger: negative, it empties). Unused by Illness, which sums its sources (3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Decay")
    float baselineDecayRatePerGameHour = 0.0f;

    // The value at which tier i BEGINS. Hunger (a low value is bad) walks downward: tier i starts when value <= threshold.
    // Illness (a high value is bad) walks upward: tier i starts when value >= threshold. Entry 0 is ignored.
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<float> tierThresholds;

    // The Infinite GameplayEffect applied while the meter sits in tier i. Entry 0 stays empty. Each effect must include the
    // penalties of the lower tiers, because only one tier effect per meter is active at a time.
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<TSubclassOf<UGameplayEffect>> tierEffects;

    // Text key of each tier name, for the UI (for example Survival.Hunger.Tier2.Name).
    UPROPERTY(EditDefaultsOnly, Category = "Tiers")
    TArray<FName> tierNameKeys;

    // Direct health loss per in-game hour in tier i (0 = none). PROPOSED: replaces bBottomTierDrainsHP and
    // HPDrainRatePerGameHour of the spec, because Illness drains in two tiers (3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Health drain")
    TArray<float> hpDrainPerGameHourByTier;

    // The DamageType.* tag the drain is sent with (Starvation, Dehydration or Illness). Body damage: armor does not reduce it.
    UPROPERTY(EditDefaultsOnly, Category = "Health drain")
    FGameplayTag drainDamageTypeTag;

    // Hunger and Thirst only (3.8): the meter counts as hungry or thirsty from this tier on. -1 = the meter never limits regeneration.
    // Starting value 2 (Hungry or Dehydrated), Doc R08 item 31.
    UPROPERTY(EditDefaultsOnly, Category = "Health regeneration")
    int32 healthRegenLimitTierIndex = -1;

    // Doc B02 respawn (Index A96, question 140): true for Hunger and Thirst, which a respawn sets to RespawnMeterPercent of the maximum.
    // False for Fatigue and Illness, which a respawn leaves alone. A flag of its own, so a later change to sleepRule never changes what a respawn does.
    UPROPERTY(EditDefaultsOnly, Category = "Respawn")
    bool resetsOnRespawn = false;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep")
    E_SurvivalSleepRule sleepRule = E_SurvivalSleepRule::None;

    // 3.2a, confirmed gameplay rules kept as data: a value at or above this share of the maximum keeps highFactor, below it keeps lowFactor.
    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostHalfFraction = 0.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostHighFactor = 0.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Sleep", meta = (ClampMin = "0", ClampMax = "1"))
    float sleepCostLowFactor = 0.3f;

    int32 getTierCount() const{
        return tierThresholds.Num();
    }

    float getHpDrainForTier(int32 tierIndex) const{
        return hpDrainPerGameHourByTier.IsValidIndex(tierIndex) ? hpDrainPerGameHourByTier[tierIndex] : 0.0f;
    }

    // The first tier that costs health, or INDEX_NONE. CriticalThresholdReached fires on entering it.
    int32 getFirstDrainTier() const{
        for(int32 tier = 0; tier < hpDrainPerGameHourByTier.Num(); tier++){
            if(hpDrainPerGameHourByTier[tier] > 0.0f){
                return tier;
            }
        }
        return INDEX_NONE;
    }

    // Data check, run once at start-up. False when the arrays do not line up or the thresholds are not in order.
    bool isDefinitionValid(FString& problem) const;
};
```

**File: `Private/SurvivalTickFramework/DA_SurvivalMeterDefinition.cpp`**

```cpp
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/SurvivalMathLibrary.h"

bool UDA_SurvivalMeterDefinition::isDefinitionValid(FString& problem) const{
    const int32 tierCount = tierThresholds.Num();
    if(tierCount < 2){
        problem = TEXT("needs at least two tiers (tier 0 and one debuff tier)");
        return false;
    }
    if(tierEffects.Num() != tierCount){
        problem = FString::Printf(TEXT("tierEffects has %d entries, tierThresholds has %d: they must be parallel"), tierEffects.Num(), tierCount);
        return false;
    }
    if(tierEffects[0].Get() != nullptr){
        problem = TEXT("tierEffects[0] must be empty: tier 0 has no debuff");
        return false;
    }
    if(hpDrainPerGameHourByTier.Num() != 0 && hpDrainPerGameHourByTier.Num() != tierCount){
        problem = TEXT("hpDrainPerGameHourByTier must be empty or parallel to tierThresholds");
        return false;
    }
    if(!USurvivalMathLibrary::areThresholdsOrdered(tierThresholds, worseWhenHigher)){
        problem = TEXT("tierThresholds must get worse with every tier (descending when a low value is bad, ascending when a high value is bad)");
        return false;
    }
    if(maxValue <= 0.0f){
        problem = TEXT("maxValue must be above zero");
        return false;
    }
    return true;
}
```

**File: `Public/SurvivalTickFramework/DA_SurvivalTuning.h`**

```cpp
// Public/SurvivalTickFramework/DA_SurvivalTuning.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CosmeticEventsEnvironmentPresentationFramework/00Enums/E_CosmeticEventsEnvironmentPresentationFramework.h"
#include "DA_SurvivalTuning.generated.h"

// PROPOSED (guide addition to Doc B03 8): the numbers that belong to no single meter. All PLACEHOLDERS to tune in playtest.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SurvivalTuning : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // ---- The meter timer (Doc02 5: a repeating server timer, never Tick) ----
    // Real seconds between steps. Each step converts the elapsed real seconds to in-game hours (Doc R12 GetRealSecondsPerGameDay).
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "0.5"))
    float stepIntervalSeconds = 5.0f;

    // A step never covers more real seconds than this (a hitch must not starve the player in one go).
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "1"))
    float maxStepSeconds = 30.0f;

    // Direct health loss is paid in whole chunks of this many points, so a player is not hit by 0.1 point every step.
    UPROPERTY(EditDefaultsOnly, Category = "Timer", meta = (ClampMin = "0.1"))
    float hpDrainChunk = 1.0f;

    // ---- Illness (3.4) ----
    // Illness points per in-game hour for each registered source (UntreatedWater, SpoiledFood, RawMeat, Blood). Cold comes from Doc B14.
    UPROPERTY(EditDefaultsOnly, Category = "Illness")
    TMap<FGameplayTag, float> illnessSourceRatesPerGameHour;

    // The summed rate is limited (Index A100). Starting value: twice the strongest single source.
    UPROPERTY(EditDefaultsOnly, Category = "Illness", meta = (ClampMin = "0"))
    float illnessRateCapPerGameHour = 10.0f;

    // Multiplies the number Doc B14 returns from GetColdExposureRate before warm clothing is applied.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0"))
    float coldRateScale = 1.0f;

    // The warm-armor hook (Doc B03 amendment A26-A45): each point of warmth (Doc R05 getTotalWarmth) removes this share of the cold rate.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0", ClampMax = "1"))
    float coldReductionPerWarmthPoint = 0.01f;

    // The most warm clothing can remove.
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0", ClampMax = "1"))
    float maxColdReduction = 0.8f;

    // One-shot Illness bump when the player enters freezing water (Doc B14 3.5, Survival.Event.Immersion).
    UPROPERTY(EditDefaultsOnly, Category = "Illness|Cold", meta = (ClampMin = "0"))
    float immersionIllnessBump = 10.0f;

    // ---- Blood (3.7) ----
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "1"))
    float bloodMaxAmount = 100.0f;

    // Water bodies that wash blood off (3.7: a river or the sea).
    UPROPERTY(EditDefaultsOnly, Category = "Blood")
    TArray<E_WaterKind> bloodWashWaterKinds = {E_WaterKind::River, E_WaterKind::Sea};

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodWashInWaterPerGameHour = 60.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodWashInRainPerGameHour = 20.0f;

    // Rain washes only from this rain strength (Doc B14 getRainStrength, 0 to 100) ...
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "100"))
    float rainWashMinStrength = 20.0f;

    // ... and only while the shelter value (0 to 1, Doc B14) is below this, and the player is not indoors.
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "1"))
    float rainWashMaxShelter = 0.5f;

    // PROPOSED: blood at or above this amount can make the player ill (a roll each time the amount rises across it).
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodIllnessThreshold = 40.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0", ClampMax = "1"))
    float bloodIllnessChance = 0.3f;

    // In-game hours the Blood source lasts (the same SourceDuration rule as eating and drinking sources, 3.4).
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodSourceDurationHours = 6.0f;

    float getSourceRate(const FGameplayTag& sourceTag) const{
        const float* rate = illnessSourceRatesPerGameHour.Find(sourceTag);
        return rate != nullptr ? *rate : 0.0f;
    }

    bool washesInWaterKind(E_WaterKind kind) const{
        return bloodWashWaterKinds.Contains(kind);
    }
};
```

**File: `Public/SurvivalTickFramework/USurvivalSettings.h`**

```cpp
// Public/SurvivalTickFramework/USurvivalSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "USurvivalSettings.generated.h"

class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;

// Project Settings -> Game -> Awaken Survival. Points at the data of Doc B03 (Doc00 2.7: numbers are data).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Survival"))
class THEAWAKEN_API USurvivalSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    USurvivalSettings();

    static const USurvivalSettings* get(){
        return GetDefault<USurvivalSettings>();
    }

    // One definition per meter: Hunger, Thirst, Fatigue, Illness.
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TArray<TSoftObjectPtr<UDA_SurvivalMeterDefinition>> meterDefinitions;

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_SurvivalTuning> tuning;
};
```

**File: `Private/SurvivalTickFramework/USurvivalSettings.cpp`**

```cpp
#include "SurvivalTickFramework/USurvivalSettings.h"

USurvivalSettings::USurvivalSettings(){
    CategoryName = TEXT("Game");
}
```

> **Compile checkpoint 2.** Build. `E_WaterKind` comes from `E_CosmeticEventsEnvironmentPresentationFramework.h`; if the compiler cannot find it, check that include path in `DA_SurvivalTuning.h`.

---

## Step 8: The tier effects

Every tier has one **Infinite** GameplayEffect. Each one does two things: it grants its tag `Survival.Tier.Debuff.<Meter>.Tier<N>`, and it adds a number to `StaminaDrainMultiplier`, `StaminaRegenMultiplier` or the maximum stamina (Doc R08, R04-R08-IG9).

Four facts that decide how these classes are written:

1. **Additive modifiers on purpose.** The two multipliers start at 1.0, so adding -0.25 means "x0.75". Your project uses only the Additive operation so far, and this avoids guessing the name of the multiplicative operation in UE 5.8.
2. **Each tier repeats the penalties of the tiers below it**, because only one effect per meter is active at a time.
3. **Keep the worst case above zero, and know where the floor is.** Several meters add up on the same multiplier. With the placeholders, the regeneration multiplier can fall to 0.35 at worst (Hunger -0.25, Thirst -0.25, Illness -0.15). The attributes themselves are not clamped, so Step 11.6 puts a floor of 0.1 under them inside the two stamina calculations. If you tune lower, the raw value (shown by `Awaken.Stats.Dump`) can fall below 0.1, but a stamina cost or regeneration never uses less than 0.1, so it can no longer turn into a gain or a drain.
4. **The numbers are placeholders.** To tune without code, make a Blueprint child of a class, change its modifiers, and put the child into `tierEffects` of the meter's data asset. Doc R07 does not care which class made the tag.

The constructor uses `CreateDefaultSubobject` with a name for the tag component. `AddComponent` and `FindOrAddComponent` crash in a constructor.


**File: `Public/SurvivalTickFramework/GE_SurvivalTiers.h`**

```cpp
// Public/SurvivalTickFramework/GE_SurvivalTiers.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "GE_SurvivalTiers.generated.h"

// Doc B03 3.2, 3.3, 3.4 and R04-R08-IG9. The tier effects. Every one is an INFINITE effect that:
//   - grants its tag Survival.Tier.Debuff.<Meter>.Tier<N> (Doc B03 3.9: Doc R07 reads it to slow walking, Camera and Audio may read it), and
//   - adds a delta to StaminaDrainMultiplier, StaminaRegenMultiplier or the maximum stamina of Doc R08 (all three attributes use the
//     Additive operation: the multipliers start at 1.0, so a delta of -0.25 means "x0.75").
// Only one tier effect per meter is active at a time, so each tier repeats the penalties of the tiers below it.
// The numbers below are PLACEHOLDERS (Doc B03 13). To tune without code, make a Blueprint child of a class, change the modifiers
// there, and put the child into tierEffects of the meter's DA_SurvivalMeterDefinition.
// Keep the sum of the regeneration deltas of every meter at once above -1, or the multiplier goes negative (Hunger -0.25, Thirst -0.25
// and Illness -0.15 leave 0.35).
UCLASS(Abstract)
class THEAWAKEN_API UGE_SurvivalTierBase : public UGameplayEffect{
    GENERATED_BODY()
protected:
    // Call once, from the constructor of a child. A delta of 0 adds no modifier.
    void configure(const FGameplayTag& grantedTag, float staminaDrainDelta, float staminaRegenDelta, float maxStaminaDelta);
};

// ---- Hunger: tier 1 Peckish, tier 2 Hungry, tier 3 Starving ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger2();
};

// Tier 3 costs health through the meter timer (hpDrainPerGameHourByTier), not through this effect.
UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger3();
};

// ---- Thirst: tier 1 Thirsty, tier 2 Dehydrated, tier 3 Parched ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst2();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst3();
};

// ---- Fatigue: tier 1 Tired, tier 2 Exhausted. Stamina drains faster (Doc R08), walking slows through Doc R07 (3.9). ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalFatigue1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalFatigue1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalFatigue2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalFatigue2();
};

// ---- Illness: tier 1 stamina penalty, tier 2 lower maximum stamina and the low-light vision penalty (a tag for Camera),
//      tier 3 movement penalty (tag for Doc R07) and periodic health loss, tier 4 Critical ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness2();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness3();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness4 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness4();
};
```

**File: `Private/SurvivalTickFramework/GE_SurvivalTiers.cpp`**

```cpp
#include "SurvivalTickFramework/GE_SurvivalTiers.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"

namespace{
    void addAdditive(UGameplayEffect* effect, const FGameplayAttribute& attribute, float delta){
        FGameplayModifierInfo modifier;
        modifier.Attribute = attribute;
        modifier.ModifierOp = EGameplayModOp::Additive;
        modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(delta));
        effect->Modifiers.Add(modifier);
    }
}

void UGE_SurvivalTierBase::configure(const FGameplayTag& grantedTag, float staminaDrainDelta, float staminaRegenDelta, float maxStaminaDelta){
    DurationPolicy = EGameplayEffectDurationType::Infinite;
    if(!FMath::IsNearlyZero(staminaDrainDelta)){
        addAdditive(this, UAS_CoreVitals::staminaDrainMultiplierAttribute(), staminaDrainDelta);
    }
    if(!FMath::IsNearlyZero(staminaRegenDelta)){
        addAdditive(this, UAS_CoreVitals::staminaRegenMultiplierAttribute(), staminaRegenDelta);
    }
    if(!FMath::IsNearlyZero(maxStaminaDelta)){
        addAdditive(this, UAS_CoreVitals::maxStaminaAttribute(), maxStaminaDelta);
    }
    // Constructors must use CreateDefaultSubobject with a name. AddComponent/FindOrAddComponent call NewObject with no name and crash here.
    UTargetTagsGameplayEffectComponent* tagsComponent = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("TargetTagsComponent"));
    FInheritedTagContainer tagChanges;
    tagChanges.Added.AddTag(grantedTag);
    tagsComponent->SetAndApplyTargetTagChanges(tagChanges);
    GEComponents.Add(tagsComponent);
}

//                                 grantedTag                              drain  regen    max stamina
UGE_SurvivalHunger1::UGE_SurvivalHunger1(){  configure(T_Survival_Tier_Debuff_Hunger_Tier1.GetTag(),  0.0f, -0.10f,   0.0f); }
UGE_SurvivalHunger2::UGE_SurvivalHunger2(){  configure(T_Survival_Tier_Debuff_Hunger_Tier2.GetTag(),  0.0f, -0.25f,   0.0f); }
UGE_SurvivalHunger3::UGE_SurvivalHunger3(){  configure(T_Survival_Tier_Debuff_Hunger_Tier3.GetTag(),  0.0f, -0.25f,   0.0f); }

UGE_SurvivalThirst1::UGE_SurvivalThirst1(){  configure(T_Survival_Tier_Debuff_Thirst_Tier1.GetTag(),  0.0f, -0.10f,   0.0f); }
UGE_SurvivalThirst2::UGE_SurvivalThirst2(){  configure(T_Survival_Tier_Debuff_Thirst_Tier2.GetTag(),  0.0f, -0.25f,   0.0f); }
UGE_SurvivalThirst3::UGE_SurvivalThirst3(){  configure(T_Survival_Tier_Debuff_Thirst_Tier3.GetTag(),  0.0f, -0.25f,   0.0f); }

UGE_SurvivalFatigue1::UGE_SurvivalFatigue1(){ configure(T_Survival_Tier_Debuff_Fatigue_Tier1.GetTag(), 0.25f, 0.0f,    0.0f); }
UGE_SurvivalFatigue2::UGE_SurvivalFatigue2(){ configure(T_Survival_Tier_Debuff_Fatigue_Tier2.GetTag(), 0.60f, 0.0f,    0.0f); }

UGE_SurvivalIllness1::UGE_SurvivalIllness1(){ configure(T_Survival_Tier_Debuff_Illness_Tier1.GetTag(), 0.0f, -0.05f,   0.0f); }
UGE_SurvivalIllness2::UGE_SurvivalIllness2(){ configure(T_Survival_Tier_Debuff_Illness_Tier2.GetTag(), 0.0f, -0.05f, -15.0f); }
UGE_SurvivalIllness3::UGE_SurvivalIllness3(){ configure(T_Survival_Tier_Debuff_Illness_Tier3.GetTag(), 0.0f, -0.10f, -15.0f); }
UGE_SurvivalIllness4::UGE_SurvivalIllness4(){ configure(T_Survival_Tier_Debuff_Illness_Tier4.GetTag(), 0.0f, -0.15f, -25.0f); }
```

> **Compile checkpoint 3.** Build. Expect the twelve `UGE_Survival...` classes to appear in the class picker of the data assets later.

---

## Step 9: The component (this replaces the stub)

`USurvivalMeterComponent` is one generic component for all four meters. It lives on the PlayerState (it already does) and is split into two source files only to keep them readable: `SurvivalMeterComponent.cpp` holds the timer, the tiers, the commands, blood, save and replication; `SurvivalMeterComponentInputs.cpp` holds what other frameworks tell it and what it reads from them.

How one step works (read this before the code):

1. A repeating **server** timer fires every `stepIntervalSeconds` (data, 5 by default). It measures the real seconds that passed (capped by `maxStepSeconds`) and converts them to in-game hours with `UTimeSubsystem::getRealSecondsPerGameDay`.
2. It does nothing while the player is **Restrained** (Doc B02 4.5). It also does nothing while the player is Arriving or Dead (a guide addition, Appendix A #15). Downed is not frozen: the meters run while Downed, but damage cannot kill a Downed player (Doc B02 3.5, handled by Combat).
3. It refreshes the **Cold** illness source from Weather and warm clothes, then moves each active meter: Hunger, Thirst and Fatigue by their signed decay rate, Illness by the capped sum of its sources.
4. If the tier changed, it swaps the tier effect, calls `UVitalsRegenComponent::reevaluate()`, and raises `Survival.Meter.TierChanged` (and `CriticalThresholdReached` when the meter enters its first tier that costs health).
5. In a tier that costs health, it pays the loss in whole chunks through the normal damage path with the `DamageType.*` tag of the meter.
6. A meter that **Peaceful switched off** does not tick, and its tier is forced back to 0.

Replication follows Doc02 8: the meter array and the blood amount reach only the **owning client** (`COND_OwnerOnly`). The owning client raises the same messages from `OnRep`. On the host, messages are raised only for the host's own player.

Replace the two stub files completely and create the third.


**File: `Public/SurvivalTickFramework/SurvivalMeterComponent.h`** (replace the whole stub)

```cpp
// Public/SurvivalTickFramework/SurvivalMeterComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "Misc/Optional.h"
#include "TimerManager.h"
#include "CosmeticEventsEnvironmentPresentationFramework/00Enums/E_CosmeticEventsEnvironmentPresentationFramework.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "SurvivalMeterComponent.generated.h"

class APlayerState;
class UAbilitySystemComponent;
class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;
class UShelterComponent;
struct FS_TimeSkipAnnouncedMessage;
struct FS_BloodSplashedMessage;
struct FS_WaterEnteredMessage;
struct FS_WaterExitedMessage;

// Doc B03 4.1. ONE generic component for all meters, on the PlayerState next to the Ability System Component (Doc B03 section 2).
// It owns the four meters, the illness sources and the blood amount. Nothing here runs in Tick: one repeating server timer drives
// the meters (Doc02 5), and everything else is an event.
//   Server: ModifyMeter, RegisterIllnessSource, AddBlood and the timer. Owner client: reads the replicated state (COND_OwnerOnly).
// The three queries IsHungryOrThirsty, HasBlood and IsIll replace the TEMPORARY stub that Doc R08 used (Doc B03 3.8).
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USurvivalMeterComponent : public UActorComponent{
    GENERATED_BODY()
public:
    USurvivalMeterComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Commands, server only ----

    // Eating, drinking, medicine (Doc R01). A positive delta fills Hunger, Thirst and Fatigue and raises Illness; a negative one does the reverse.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void modifyMeter(E_SurvivalMeterType meterType, float delta, FGameplayTag sourceTag);

    // Dev commands and respawn. Sets the value without any rule of the meter.
    void setMeterValue(E_SurvivalMeterType meterType, float value, FGameplayTag sourceTag);

    // 3.4. durationHours <= 0 means no duration (the Cold source follows the world). The same source never stacks with itself:
    // registering it again replaces its rate and resets its time left (Index A100).
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void registerIllnessSource(FGameplayTag sourceTag, float ratePerGameHour, float durationHours);

    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void unregisterIllnessSource(FGameplayTag sourceTag);

    // 3.4, PROPOSED. The one-shot Illness bump of freezing water (Doc B14 3.5). The amount is data.
    void applyImmersion(FGameplayTag sourceTag);

    // 3.7. Called when Combat.BloodSplashed arrives. The amount is held between 0 and the maximum of the tuning asset.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Survival")
    void addBlood(float amount, FGameplayTag sourceTag);

    void setBloodAmount(float amount);

    // 3.2a. Hunger and Thirst after a sleep.
    void applySleepCost();

    // 3.3. Fatigue back to Rested, then the wake regeneration of Doc R08 S9.
    void onSuccessfulSleep();

    // Doc B02 3.2 handoff. Hunger and Thirst are set to this percent of their maximum and the blood is removed. Illness and Fatigue stay.
    void applyRespawnState(float hungerThirstPercent);

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    FS_SurvivalMeterState getMeterState(E_SurvivalMeterType meterType) const;

    const TArray<FS_SurvivalMeterState>& getMeterStates() const{
        return meters;
    }

    // 3.8. Used by Doc R08 for the health regeneration limit.
    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool isHungryOrThirsty() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool isIll() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    bool hasBlood() const;

    UFUNCTION(BlueprintPure, Category = "Awaken|Survival")
    float getBloodAmount() const;

    // ---- Save (Doc R13). Called by USurvivalSaveParticipant. ----
    bool getSnapshotForSave(FS_SurvivalSaveRecord& record) const;
    bool restoreFromSnapshot(const FS_SurvivalSaveRecord& record);

    // One line with everything. For the log and for Awaken.Survival.Dump.
    FString describe() const;

#if !UE_BUILD_SHIPPING
    // Dev only (Awaken.Survival.Step): runs the meters for this many in-game hours at once.
    void devAdvanceGameHours(float gameHours);
#endif

private:
    // ---- set-up and the timer ----
    void initializeMeters();
    void startStepTimer();
    void stopStepTimer();
    void onStep();

    // ---- the work of one step ----
    void advance(float gameHours, bool tickSourceTimers);
    void advanceBlood(float gameHours);
    void tickIllnessSources(float gameHours);
    void refreshColdSource();
    void evaluateTier(int32 meterIndex);
    void setTier(int32 meterIndex, int32 newTier);
    void applyTierEffect(E_SurvivalMeterType meterType, int32 tier);
    void removeTierEffect(E_SurvivalMeterType meterType);
    void payHpDrain(int32 meterIndex, float gameHours);
    void setBlood(float newAmount, const FGameplayTag& sourceTag);
    void rollBloodIllness();
    void upsertIllnessSource(const FGameplayTag& sourceTag, float ratePerGameHour, bool hasDuration, float durationHours, bool quiet);
    void syncIllnessSourceTags();
    float getBloodWashRate() const;
    void reevaluateRegen() const;

    // ---- listeners (SurvivalMeterComponentInputs.cpp) ----
    void registerListeners();
    void unregisterListeners();
    void onTimeSkipAnnounced(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message);
    void onBloodSplashed(FGameplayTag channel, const FS_BloodSplashedMessage& message);
    void onWaterEntered(FGameplayTag channel, const FS_WaterEnteredMessage& message);
    void onWaterExited(FGameplayTag channel, const FS_WaterExitedMessage& message);

    // ---- replication ----
    UFUNCTION()
    void OnRep_meters(const TArray<FS_SurvivalMeterState>& oldMeters);

    UFUNCTION()
    void OnRep_bloodAmount(float oldAmount);

    // ---- helpers ----
    bool isServer() const;
    bool isOwnerLocal() const;
    bool isFrozen() const;
    bool isMeterActive(E_SurvivalMeterType meterType) const;
    APlayerState* getOwnerState() const;
    UAbilitySystemComponent* getAbilitySystem() const;
    UShelterComponent* findShelter() const;
    UGameplayMessageSubsystem* getMessages() const;
    const UDA_SurvivalMeterDefinition* getDefinition(E_SurvivalMeterType meterType) const;
    const UDA_SurvivalTuning* getTuning() const;
    int32 findMeterIndex(E_SurvivalMeterType meterType) const;
    FString logTag() const;
    void raiseTierChanged(E_SurvivalMeterType meterType, int32 oldTier, int32 newTier) const;
    void raiseBloodChanged() const;

    // Replicated to the owning client only (section 10). The server writes it; the client only reads it.
    UPROPERTY(ReplicatedUsing = OnRep_meters)
    TArray<FS_SurvivalMeterState> meters;

    UPROPERTY(ReplicatedUsing = OnRep_bloodAmount)
    float bloodAmount = 0.0f;

    // Server only.
    TArray<FS_IllnessSource> illnessSources;
    TMap<E_SurvivalMeterType, FActiveGameplayEffectHandle> tierEffectHandles;
    TMap<E_SurvivalMeterType, float> hpDrainRemainder;
    TOptional<E_WaterKind> currentWaterKind;
    bool bloodWasAboveThreshold = false;
    float lastStepSeconds = 0.0f;
    FTimerHandle stepTimer;
    TArray<FGameplayMessageListenerHandle> listenerHandles;
};
```

**File: `Private/SurvivalTickFramework/SurvivalMeterComponent.cpp`** (replace the whole stub)

```cpp
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalMathLibrary.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/VitalsRegenComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "TimeFramework/TimeSubsystem.h"

// =====================================================================================================================
// Set-up, the timer and the replicated state
// =====================================================================================================================

USurvivalMeterComponent::USurvivalMeterComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void USurvivalMeterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // Doc B03 section 10: another player does not need your exact Hunger value (Doc02 8).
    DOREPLIFETIME_CONDITION(USurvivalMeterComponent, meters, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(USurvivalMeterComponent, bloodAmount, COND_OwnerOnly);
}

void USurvivalMeterComponent::BeginPlay(){
    Super::BeginPlay();
    if(!isServer()){
        return;
    }
    initializeMeters();
    registerListeners();
    startStepTimer();
}

void USurvivalMeterComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(isServer()){
        stopStepTimer();
        unregisterListeners();
        // The effects belong to the Ability System Component of the PlayerState, which goes away with it. Removing them is harmless.
        TArray<E_SurvivalMeterType> types;
        tierEffectHandles.GetKeys(types);
        for(const E_SurvivalMeterType type : types){
            removeTierEffect(type);
        }
    }
    Super::EndPlay(endPlayReason);
}

void USurvivalMeterComponent::initializeMeters(){
    meters.Reset();
    illnessSources.Reset();
    hpDrainRemainder.Reset();
    bloodAmount = 0.0f;
    bloodWasAboveThreshold = false;

    const USurvivalServices* services = USurvivalServices::get(this);
    if(services == nullptr || !services->isReady()){
        UE_LOG(LogAwakenSurvival, Error, TEXT("%s no meter data: set the meter definitions and the tuning in Project Settings -> Game -> Awaken Survival"), *logTag());
        return;
    }
    // 3.1: at world creation every meter starts full or healthy (Hunger, Thirst and Fatigue full, Illness empty).
    for(const UDA_SurvivalMeterDefinition* definition : services->getDefinitions()){
        FS_SurvivalMeterState state;
        state.meterType = definition->meterType;
        state.currentValue = FMath::Clamp(definition->startValue, 0.0f, definition->maxValue);
        state.currentTierIndex = 0;
        meters.Add(state);
    }
    for(int32 index = 0; index < meters.Num(); index++){
        evaluateTier(index);
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s meters created: %s"), *logTag(), *describe());
}

void USurvivalMeterComponent::startStepTimer(){
    UWorld* world = GetWorld();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    lastStepSeconds = world->GetTimeSeconds();
    world->GetTimerManager().SetTimer(stepTimer, this, &USurvivalMeterComponent::onStep, FMath::Max(0.5f, tuning->stepIntervalSeconds), true);
}

void USurvivalMeterComponent::stopStepTimer(){
    UWorld* world = GetWorld();
    if(world != nullptr){
        world->GetTimerManager().ClearTimer(stepTimer);
    }
}

void USurvivalMeterComponent::onStep(){
    UWorld* world = GetWorld();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    // The elapsed time is measured, not assumed, so a late timer does not lose time. It is capped so a hitch cannot starve the player in one step.
    const float now = world->GetTimeSeconds();
    const float elapsed = FMath::Clamp(now - lastStepSeconds, 0.0f, tuning->maxStepSeconds);
    lastStepSeconds = now;

    // Frozen while Restrained (Doc B02 4.5). Arriving and Dead are frozen too (a guide addition, Appendix A #15). The clock above still moves, so there is no catching up afterwards.
    if(isFrozen()){
        return;
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    const float realSecondsPerGameDay = time != nullptr ? time->getRealSecondsPerGameDay() : 0.0f;
    const float gameHours = USurvivalMathLibrary::secondsToGameHours(elapsed, realSecondsPerGameDay);
    if(gameHours <= 0.0f){
        return;
    }
    refreshColdSource();
    advance(gameHours, true);
    advanceBlood(gameHours);
}

// =====================================================================================================================
// One step of the meters (3.1)
// =====================================================================================================================

void USurvivalMeterComponent::advance(float gameHours, bool tickSourceTimers){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const E_SurvivalMeterType type = meters[index].meterType;
        const UDA_SurvivalMeterDefinition* definition = getDefinition(type);
        if(definition == nullptr){
            continue;
        }
        if(!isMeterActive(type)){
            // 3.6: a meter that Peaceful switched off does not tick and applies no tier effect.
            if(meters[index].currentTierIndex != 0){
                setTier(index, 0);
            }
            hpDrainRemainder.Remove(type);
            continue;
        }
        float ratePerGameHour = definition->baselineDecayRatePerGameHour;
        if(type == E_SurvivalMeterType::Illness){
            // 3.4: Illness has no constant rate. It is the sum of the registered sources, with a cap.
            ratePerGameHour = USurvivalMathLibrary::sumIllnessRate(illnessSources, tuning->illnessRateCapPerGameHour);
        }
        meters[index].currentValue = USurvivalMathLibrary::stepValue(meters[index].currentValue, ratePerGameHour, gameHours, definition->maxValue);
        evaluateTier(index);
        payHpDrain(index, gameHours);
    }
    if(tickSourceTimers){
        tickIllnessSources(gameHours);
    }
}

void USurvivalMeterComponent::tickIllnessSources(float gameHours){
    bool changed = false;
    for(int32 index = illnessSources.Num() - 1; index >= 0; index--){
        if(!illnessSources[index].hasDuration){
            continue;
        }
        illnessSources[index].timeLeftHours -= gameHours;
        if(illnessSources[index].timeLeftHours <= 0.0f){
            UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s ended by itself"), *logTag(), *illnessSources[index].sourceTag.ToString());
            illnessSources.RemoveAt(index);
            changed = true;
        }
    }
    if(changed){
        syncIllnessSourceTags();
    }
}

void USurvivalMeterComponent::evaluateTier(int32 meterIndex){
    if(!meters.IsValidIndex(meterIndex)){
        return;
    }
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[meterIndex].meterType);
    if(definition == nullptr){
        return;
    }
    const int32 newTier = USurvivalMathLibrary::computeTier(meters[meterIndex].currentValue, definition->tierThresholds, definition->worseWhenHigher);
    if(newTier != meters[meterIndex].currentTierIndex){
        setTier(meterIndex, newTier);
    }
}

void USurvivalMeterComponent::setTier(int32 meterIndex, int32 newTier){
    FS_SurvivalMeterState& meter = meters[meterIndex];
    const E_SurvivalMeterType type = meter.meterType;
    const int32 oldTier = meter.currentTierIndex;

    removeTierEffect(type);
    meter.currentTierIndex = newTier;
    applyTierEffect(type, newTier);

    UE_LOG(LogAwakenSurvival, Log, TEXT("%s %s tier %d -> %d (value %.1f)"), *logTag(), *UEnum::GetValueAsString(type), oldTier, newTier, meter.currentValue);

    // Doc R08: the regeneration limit and the stamina multipliers depend on the tier, so the regeneration timers must look again (an event, never polling).
    reevaluateRegen();
    raiseTierChanged(type, oldTier, newTier);
}

void USurvivalMeterComponent::applyTierEffect(E_SurvivalMeterType meterType, int32 tier){
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(definition == nullptr || tier <= 0 || !definition->tierEffects.IsValidIndex(tier) || definition->tierEffects[tier].Get() == nullptr){
        return;
    }
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(abilitySystem == nullptr){
        return;
    }
    FGameplayEffectContextHandle context = abilitySystem->MakeEffectContext();
    context.AddSourceObject(this);
    const FGameplayEffectSpecHandle spec = abilitySystem->MakeOutgoingSpec(definition->tierEffects[tier], 1.0f, context);
    if(!spec.IsValid()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s could not make the tier effect of %s tier %d"), *logTag(), *UEnum::GetValueAsString(meterType), tier);
        return;
    }
    tierEffectHandles.Add(meterType, abilitySystem->ApplyGameplayEffectSpecToSelf(*spec.Data.Get()));
}

void USurvivalMeterComponent::removeTierEffect(E_SurvivalMeterType meterType){
    const FActiveGameplayEffectHandle* handle = tierEffectHandles.Find(meterType);
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(handle != nullptr && abilitySystem != nullptr){
        abilitySystem->RemoveActiveGameplayEffect(*handle);
    }
    tierEffectHandles.Remove(meterType);
}

void USurvivalMeterComponent::payHpDrain(int32 meterIndex, float gameHours){
    const FS_SurvivalMeterState& meter = meters[meterIndex];
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meter.meterType);
    const UDA_SurvivalTuning* tuning = getTuning();
    if(definition == nullptr || tuning == nullptr){
        return;
    }
    const float drainPerGameHour = definition->getHpDrainForTier(meter.currentTierIndex);
    if(drainPerGameHour <= 0.0f || !definition->drainDamageTypeTag.IsValid()){
        hpDrainRemainder.Remove(meter.meterType);
        return;
    }
    // Health is paid in whole chunks, so the player is not hit by a fraction of a point at every step.
    float& remainder = hpDrainRemainder.FindOrAdd(meter.meterType);
    remainder += drainPerGameHour * gameHours;
    const float chunk = FMath::Max(0.1f, tuning->hpDrainChunk);
    int32 payments = 0;
    while(remainder >= chunk && payments < 100){
        remainder -= chunk;
        payments++;
        // The normal damage path of Doc R03 3.7, through the seam: DamageType.* bypasses armor, Block and Dodge, is refused in a dialogue,
        // is floored on Peaceful, and cannot kill a Downed player (Doc B02 3.5).
        const UInventoryServices* registry = UInventoryServices::get(this);
        if(registry != nullptr){
            registry->damagePlayer(getOwnerState(), chunk, definition->drainDamageTypeTag);
        }
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s %s drains %.1f health (%s)"), *logTag(), *UEnum::GetValueAsString(meter.meterType), chunk, *definition->drainDamageTypeTag.ToString());
    }
}

// =====================================================================================================================
// Commands
// =====================================================================================================================

void USurvivalMeterComponent::modifyMeter(E_SurvivalMeterType meterType, float delta, FGameplayTag sourceTag){
    if(!isServer()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s modifyMeter runs on the server only"), *logTag());
        return;
    }
    const int32 index = findMeterIndex(meterType);
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(index == INDEX_NONE || definition == nullptr){
        return;
    }
    if(!isMeterActive(meterType)){
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s modifyMeter %s ignored: the meter is switched off"), *logTag(), *UEnum::GetValueAsString(meterType));
        return;
    }
    meters[index].currentValue = FMath::Clamp(meters[index].currentValue + delta, 0.0f, definition->maxValue);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s modifyMeter %s %+.1f from %s -> %.1f"), *logTag(), *UEnum::GetValueAsString(meterType), delta, *sourceTag.ToString(), meters[index].currentValue);
    evaluateTier(index);
}

void USurvivalMeterComponent::setMeterValue(E_SurvivalMeterType meterType, float value, FGameplayTag sourceTag){
    if(!isServer()){
        return;
    }
    const int32 index = findMeterIndex(meterType);
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(index == INDEX_NONE || definition == nullptr){
        return;
    }
    meters[index].currentValue = FMath::Clamp(value, 0.0f, definition->maxValue);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s setMeterValue %s = %.1f from %s"), *logTag(), *UEnum::GetValueAsString(meterType), meters[index].currentValue, *sourceTag.ToString());
    if(isMeterActive(meterType)){
        evaluateTier(index);
    }
}

void USurvivalMeterComponent::registerIllnessSource(FGameplayTag sourceTag, float ratePerGameHour, float durationHours){
    if(!isServer()){
        return;
    }
    if(!isMeterActive(E_SurvivalMeterType::Illness)){
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s registerIllnessSource %s ignored: Illness is switched off"), *logTag(), *sourceTag.ToString());
        return;
    }
    upsertIllnessSource(sourceTag, ratePerGameHour, durationHours > 0.0f, durationHours, false);
}

void USurvivalMeterComponent::unregisterIllnessSource(FGameplayTag sourceTag){
    if(!isServer()){
        return;
    }
    const int32 removed = illnessSources.RemoveAll([&sourceTag](const FS_IllnessSource& source){
        return source.sourceTag == sourceTag;
    });
    if(removed > 0){
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s removed"), *logTag(), *sourceTag.ToString());
        syncIllnessSourceTags();
    }
}

void USurvivalMeterComponent::upsertIllnessSource(const FGameplayTag& sourceTag, float ratePerGameHour, bool hasDuration, float durationHours, bool quiet){
    FS_IllnessSource* existing = illnessSources.FindByPredicate([&sourceTag](const FS_IllnessSource& source){
        return source.sourceTag == sourceTag;
    });
    if(existing != nullptr){
        // The same source never stacks with itself: registering it again refreshes it (Index A100).
        const bool rateChanged = !FMath::IsNearlyEqual(existing->ratePerGameHour, ratePerGameHour);
        existing->ratePerGameHour = ratePerGameHour;
        existing->hasDuration = hasDuration;
        existing->timeLeftHours = hasDuration ? durationHours : 0.0f;
        if(!quiet){
            UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s refreshed: %.2f per hour, %s"), *logTag(), *sourceTag.ToString(), ratePerGameHour, hasDuration ? *FString::Printf(TEXT("%.1f hours left"), durationHours) : TEXT("no duration"));
        }else if(rateChanged){
            UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s illness source %s rate now %.2f per hour"), *logTag(), *sourceTag.ToString(), ratePerGameHour);
        }
        return;
    }
    FS_IllnessSource source;
    source.sourceTag = sourceTag;
    source.ratePerGameHour = ratePerGameHour;
    source.hasDuration = hasDuration;
    source.timeLeftHours = hasDuration ? durationHours : 0.0f;
    illnessSources.Add(source);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s added: %.2f per hour, %s"), *logTag(), *sourceTag.ToString(), ratePerGameHour, hasDuration ? *FString::Printf(TEXT("%.1f hours"), durationHours) : TEXT("no duration"));
    syncIllnessSourceTags();
}

void USurvivalMeterComponent::syncIllnessSourceTags(){
    const int32 index = findMeterIndex(E_SurvivalMeterType::Illness);
    if(index == INDEX_NONE){
        return;
    }
    meters[index].activeSourceTags.Reset();
    for(const FS_IllnessSource& source : illnessSources){
        meters[index].activeSourceTags.Add(source.sourceTag);
    }
}

void USurvivalMeterComponent::applyImmersion(FGameplayTag sourceTag){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(!isServer() || tuning == nullptr){
        return;
    }
    modifyMeter(E_SurvivalMeterType::Illness, tuning->immersionIllnessBump, sourceTag);
}

void USurvivalMeterComponent::applySleepCost(){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || definition->sleepRule != E_SurvivalSleepRule::Cost || !isMeterActive(meters[index].meterType)){
            continue;
        }
        const float before = meters[index].currentValue;
        meters[index].currentValue = USurvivalMathLibrary::applySleepCost(before, definition->maxValue, definition->sleepCostHalfFraction, definition->sleepCostHighFactor, definition->sleepCostLowFactor);
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s sleep cost %s %.1f -> %.1f"), *logTag(), *UEnum::GetValueAsString(meters[index].meterType), before, meters[index].currentValue);
        evaluateTier(index);
    }
}

void USurvivalMeterComponent::onSuccessfulSleep(){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || definition->sleepRule != E_SurvivalSleepRule::ResetToMax || !isMeterActive(meters[index].meterType)){
            continue;
        }
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s sleep resets %s %.1f -> %.1f"), *logTag(), *UEnum::GetValueAsString(meters[index].meterType), meters[index].currentValue, definition->maxValue);
        meters[index].currentValue = definition->maxValue;
        evaluateTier(index);
    }
    // The wake regeneration of Doc R08 S9. It runs after the sleep cost, because the hunger and thirst tiers set the regeneration cap.
    UStatsLibrary::regenerateToCap(getOwnerState());
}

void USurvivalMeterComponent::applyRespawnState(float hungerThirstPercent){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || !definition->resetsOnRespawn){
            continue;   // Illness and Fatigue are not changed by a respawn (Index A96, question 140)
        }
        meters[index].currentValue = definition->maxValue * FMath::Clamp(hungerThirstPercent, 0.0f, 100.0f) / 100.0f;
        evaluateTier(index);
    }
    setBlood(0.0f, FGameplayTag());
    currentWaterKind.Reset();   // a death in the water sends no Water.Exited
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s respawn state applied: hunger and thirst %.0f percent, blood removed"), *logTag(), hungerThirstPercent);
}

// =====================================================================================================================
// Blood (3.7)
// =====================================================================================================================

void USurvivalMeterComponent::addBlood(float amount, FGameplayTag sourceTag){
    if(!isServer() || amount <= 0.0f){
        return;
    }
    setBlood(bloodAmount + amount, sourceTag);
}

void USurvivalMeterComponent::setBloodAmount(float amount){
    if(isServer()){
        setBlood(amount, FGameplayTag());
    }
}

void USurvivalMeterComponent::setBlood(float newAmount, const FGameplayTag& sourceTag){
    const UDA_SurvivalTuning* tuning = getTuning();
    const float maxAmount = tuning != nullptr ? tuning->bloodMaxAmount : 100.0f;
    const float oldAmount = bloodAmount;
    bloodAmount = FMath::Clamp(newAmount, 0.0f, maxAmount);
    if(FMath::IsNearlyEqual(oldAmount, bloodAmount)){
        return;
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s blood %.1f -> %.1f (%s)"), *logTag(), oldAmount, bloodAmount, *sourceTag.ToString());

    // 3.8: any blood limits health regeneration, so crossing zero (either way) is the moment to look again.
    if((oldAmount > 0.0f) != (bloodAmount > 0.0f)){
        reevaluateRegen();
    }
    if(bloodAmount <= 0.0f){
        unregisterIllnessSource(T_Survival_IllnessSource_Blood.GetTag());
        bloodWasAboveThreshold = false;
    }else if(tuning != nullptr){
        const bool isAbove = bloodAmount >= tuning->bloodIllnessThreshold;
        if(isAbove && !bloodWasAboveThreshold){
            rollBloodIllness();   // one roll each time the amount rises across the threshold
        }
        bloodWasAboveThreshold = isAbove;
    }
    raiseBloodChanged();
}

void USurvivalMeterComponent::rollBloodIllness(){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr || !isMeterActive(E_SurvivalMeterType::Illness)){
        return;
    }
    if(FMath::FRand() < tuning->bloodIllnessChance){
        registerIllnessSource(T_Survival_IllnessSource_Blood.GetTag(), tuning->getSourceRate(T_Survival_IllnessSource_Blood.GetTag()), tuning->bloodSourceDurationHours);
    }
}

void USurvivalMeterComponent::advanceBlood(float gameHours){
    if(bloodAmount <= 0.0f){
        return;
    }
    const float washPerGameHour = getBloodWashRate();
    if(washPerGameHour > 0.0f){
        setBlood(USurvivalMathLibrary::washBlood(bloodAmount, washPerGameHour, gameHours), FGameplayTag());
    }
}

// =====================================================================================================================
// Queries
// =====================================================================================================================

FS_SurvivalMeterState USurvivalMeterComponent::getMeterState(E_SurvivalMeterType meterType) const{
    const int32 index = findMeterIndex(meterType);
    if(index != INDEX_NONE){
        return meters[index];
    }
    FS_SurvivalMeterState empty;
    empty.meterType = meterType;
    return empty;
}

bool USurvivalMeterComponent::isHungryOrThirsty() const{
    for(const FS_SurvivalMeterState& meter : meters){
        if(meter.meterType != E_SurvivalMeterType::Hunger && meter.meterType != E_SurvivalMeterType::Thirst){
            continue;
        }
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meter.meterType);
        // 3.8: "at or below" in the words of the spec means "at this tier or a worse one". Tier indexes grow with the trouble.
        if(definition != nullptr && definition->healthRegenLimitTierIndex >= 0 && meter.currentTierIndex >= definition->healthRegenLimitTierIndex){
            return true;
        }
    }
    return false;
}

bool USurvivalMeterComponent::isIll() const{
    // 3.8 (PROPOSED meaning): ill means the Illness meter is above its lowest tier.
    const int32 index = findMeterIndex(E_SurvivalMeterType::Illness);
    return index != INDEX_NONE && meters[index].currentTierIndex > 0;
}

bool USurvivalMeterComponent::hasBlood() const{
    return bloodAmount > 0.0f;
}

float USurvivalMeterComponent::getBloodAmount() const{
    return bloodAmount;
}

// =====================================================================================================================
// Save (Doc R13) and the dev helpers
// =====================================================================================================================

bool USurvivalMeterComponent::getSnapshotForSave(FS_SurvivalSaveRecord& record) const{
    if(meters.Num() == 0){
        return false;   // nothing new to say: Save keeps the previous record
    }
    record = FS_SurvivalSaveRecord();
    for(const FS_SurvivalMeterState& meter : meters){
        FS_SurvivalMeterSaveRecord meterRecord;
        meterRecord.meterType = meter.meterType;
        meterRecord.currentValue = meter.currentValue;
        if(meter.meterType == E_SurvivalMeterType::Illness){
            for(const FS_IllnessSource& source : illnessSources){
                if(!source.hasDuration){
                    continue;   // Cold is not saved: it is derived from the world after loading
                }
                FS_IllnessSourceSaveRecord sourceRecord;
                sourceRecord.sourceTag = source.sourceTag.GetTagName();
                sourceRecord.timeLeftHours = source.timeLeftHours;
                meterRecord.activeSources.Add(sourceRecord);
            }
        }
        record.meters.Add(meterRecord);
    }
    record.bloodAmount = bloodAmount;
    return true;
}

bool USurvivalMeterComponent::restoreFromSnapshot(const FS_SurvivalSaveRecord& record){
    if(!isServer()){
        UE_LOG(LogAwakenSurvival, Error, TEXT("%s restore runs on the server only"), *logTag());
        return false;   // a wrong caller, never a content problem
    }
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr || meters.Num() == 0){
        // False here would fail the whole character load (T_Save_FailReason_RestoreFailed, then PlayerRestoreFailed in GameFlow), and a missing
        // content asset is not the player's save. Nothing is lost: while there are no meters getSnapshotForSave returns false, and Save then keeps
        // the previous record, so the next load with the content in place restores it.
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s restore skipped: no meter data (set the meter definitions and the tuning in Project Settings). The saved meters are kept."), *logTag());
        return true;
    }
    illnessSources.Reset();
    hpDrainRemainder.Reset();
    for(const FS_SurvivalMeterSaveRecord& meterRecord : record.meters){
        const int32 index = findMeterIndex(meterRecord.meterType);
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meterRecord.meterType);
        if(index == INDEX_NONE || definition == nullptr){
            continue;   // a meter that no longer exists is dropped
        }
        meters[index].currentValue = FMath::Clamp(meterRecord.currentValue, 0.0f, definition->maxValue);
        for(const FS_IllnessSourceSaveRecord& sourceRecord : meterRecord.activeSources){
            const FGameplayTag sourceTag = FGameplayTag::RequestGameplayTag(sourceRecord.sourceTag, false);
            if(!sourceTag.IsValid()){
                UE_LOG(LogAwakenSurvival, Warning, TEXT("%s restore: unknown illness source %s dropped"), *logTag(), *sourceRecord.sourceTag.ToString());
                continue;
            }
            // The rate is read from the tuning of today, like the tier, so a balance pass does not desync saved games.
            upsertIllnessSource(sourceTag, tuning->getSourceRate(sourceTag), true, sourceRecord.timeLeftHours, true);
        }
    }
    bloodAmount = FMath::Clamp(record.bloodAmount, 0.0f, tuning->bloodMaxAmount);
    if(bloodAmount <= 0.0f){
        unregisterIllnessSource(T_Survival_IllnessSource_Blood.GetTag());
    }
    bloodWasAboveThreshold = bloodAmount >= tuning->bloodIllnessThreshold;
    // Tier is not stored: derive it again from the restored value, and apply its effect (3.4, section 7).
    for(int32 index = 0; index < meters.Num(); index++){
        if(isMeterActive(meters[index].meterType)){
            evaluateTier(index);
        }
    }
    syncIllnessSourceTags();
    reevaluateRegen();
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s restored: %s"), *logTag(), *describe());
    return true;
}

#if !UE_BUILD_SHIPPING
void USurvivalMeterComponent::devAdvanceGameHours(float gameHours){
    if(isServer() && gameHours > 0.0f){
        refreshColdSource();
        advance(gameHours, true);
        advanceBlood(gameHours);
    }
}
#endif

FString USurvivalMeterComponent::describe() const{
    FString text;
    for(const FS_SurvivalMeterState& meter : meters){
        text += FString::Printf(TEXT("%s %.1f (tier %d)  "), *UEnum::GetValueAsString(meter.meterType), meter.currentValue, meter.currentTierIndex);
    }
    text += FString::Printf(TEXT("blood %.1f"), bloodAmount);
    if(isServer() && illnessSources.Num() > 0){
        text += TEXT("  sources:");
        for(const FS_IllnessSource& source : illnessSources){
            text += FString::Printf(TEXT(" %s(%.2f/h%s)"), *source.sourceTag.ToString(), source.ratePerGameHour, source.hasDuration ? *FString::Printf(TEXT(", %.1f h left"), source.timeLeftHours) : TEXT(""));
        }
    }
    return text;
}

// =====================================================================================================================
// Replication (section 10)
// =====================================================================================================================

void USurvivalMeterComponent::OnRep_meters(const TArray<FS_SurvivalMeterState>& oldMeters){
    // The owning client raises the same messages as the host, from the change it just received (Doc02 19.2: Server, then local to the owning player).
    for(const FS_SurvivalMeterState& meter : meters){
        // A meter the client has not seen before (the first replication after joining or reconnecting) starts from tier 0, so a player who arrives
        // in tier 2 still gets one TierChanged 0 -> 2 and the listeners do not miss the starting state.
        int32 oldTier = 0;
        for(const FS_SurvivalMeterState& before : oldMeters){
            if(before.meterType == meter.meterType){
                oldTier = before.currentTierIndex;
                break;
            }
        }
        if(oldTier != meter.currentTierIndex){
            raiseTierChanged(meter.meterType, oldTier, meter.currentTierIndex);
        }
    }
}

void USurvivalMeterComponent::OnRep_bloodAmount(float oldAmount){
    raiseBloodChanged();
}

// =====================================================================================================================
// Helpers
// =====================================================================================================================

bool USurvivalMeterComponent::isServer() const{
    return GetOwner() != nullptr && GetOwner()->HasAuthority();
}

bool USurvivalMeterComponent::isOwnerLocal() const{
    const APlayerState* playerState = getOwnerState();
    const APlayerController* controller = playerState != nullptr ? playerState->GetPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController();
}

bool USurvivalMeterComponent::isFrozen() const{
    const AAwakenPlayerState* playerState = Cast<AAwakenPlayerState>(GetOwner());
    if(playerState == nullptr){
        return false;
    }
    // TEMPORARY accessor until Doc B02 owns the life state. Restrained is the spec rule (Doc B02 4.5). Downed is NOT frozen: the meters run while Downed but cannot kill (Doc B02 3.5).
    const E_PlayerLifeState state = playerState->getLifeState();
    return state == E_PlayerLifeState::Restrained || state == E_PlayerLifeState::Arriving || state == E_PlayerLifeState::Dead;
}

bool USurvivalMeterComponent::isMeterActive(E_SurvivalMeterType meterType) const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr && services->isMeterActive(meterType);
}

APlayerState* USurvivalMeterComponent::getOwnerState() const{
    return Cast<APlayerState>(GetOwner());
}

UAbilitySystemComponent* USurvivalMeterComponent::getAbilitySystem() const{
    return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

UGameplayMessageSubsystem* USurvivalMeterComponent::getMessages() const{
    // Not UGameplayMessageSubsystem::Get(...): it asserts when the game instance is already gone (world teardown).
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

const UDA_SurvivalMeterDefinition* USurvivalMeterComponent::getDefinition(E_SurvivalMeterType meterType) const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr ? services->findDefinition(meterType) : nullptr;
}

const UDA_SurvivalTuning* USurvivalMeterComponent::getTuning() const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr ? services->getTuning() : nullptr;
}

int32 USurvivalMeterComponent::findMeterIndex(E_SurvivalMeterType meterType) const{
    for(int32 index = 0; index < meters.Num(); index++){
        if(meters[index].meterType == meterType){
            return index;
        }
    }
    return INDEX_NONE;
}

FString USurvivalMeterComponent::logTag() const{
    return FString::Printf(TEXT("[%s][%s]"), *UStatsLibrary::getRoleName(GetOwner()), *UStatsLibrary::getPlayerId(GetOwner()));
}

void USurvivalMeterComponent::reevaluateRegen() const{
    if(!isServer() || GetOwner() == nullptr){
        return;
    }
    UVitalsRegenComponent* regen = GetOwner()->FindComponentByClass<UVitalsRegenComponent>();
    if(regen != nullptr){
        regen->reevaluate();
    }
}

void USurvivalMeterComponent::raiseTierChanged(E_SurvivalMeterType meterType, int32 oldTier, int32 newTier) const{
    // Section 9 and Doc02 19.2: Server, then local to the owning player. On the host that is the host's own player only.
    if(!isOwnerLocal()){
        return;
    }
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_SurvivalTierChangedMessage message;
    message.meterType = meterType;
    message.meterTag = USurvivalServices::meterTagFor(meterType);
    message.oldTier = oldTier;
    message.newTier = newTier;
    messages->BroadcastMessage(T_Survival_Meter_TierChanged.GetTag(), message);
    UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s TierChanged raised locally: %s %d -> %d"), *logTag(), *UEnum::GetValueAsString(meterType), oldTier, newTier);

    // CriticalThresholdReached is separate, so the UI can single out "you are about to lose health" without reading tier numbers.
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    const int32 firstDrainTier = definition != nullptr ? definition->getFirstDrainTier() : INDEX_NONE;
    if(firstDrainTier != INDEX_NONE && oldTier < firstDrainTier && newTier >= firstDrainTier){
        FS_SurvivalCriticalMessage critical;
        critical.meterType = meterType;
        critical.meterTag = message.meterTag;
        messages->BroadcastMessage(T_Survival_Meter_CriticalThresholdReached.GetTag(), critical);
    }
}

void USurvivalMeterComponent::raiseBloodChanged() const{
    if(!isOwnerLocal()){
        return;
    }
    UGameplayMessageSubsystem* messages = getMessages();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(messages == nullptr){
        return;
    }
    FS_SurvivalBloodChangedMessage message;
    message.amount = bloodAmount;
    message.maxAmount = tuning != nullptr ? tuning->bloodMaxAmount : 100.0f;
    messages->BroadcastMessage(T_Survival_Blood_Changed.GetTag(), message);
}
```

**File: `Private/SurvivalTickFramework/SurvivalMeterComponentInputs.cpp`** (new file)

```cpp
// The inputs of the meters: what other frameworks tell this one (time skips, blood, water) and what it reads from them (cold, rain).
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "TimeFramework/03Interfaces/BPI_SleepEligibility.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "EquipmentFramework/UBFL_Equipment.h"
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "GameFramework/PlayerState.h"

// =====================================================================================================================
// Listeners (server only)
// =====================================================================================================================

void USurvivalMeterComponent::registerListeners(){
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    listenerHandles.Add(messages->RegisterListener<FS_TimeSkipAnnouncedMessage>(T_Time_SkipAnnounced.GetTag(), this, &USurvivalMeterComponent::onTimeSkipAnnounced));
    listenerHandles.Add(messages->RegisterListener<FS_BloodSplashedMessage>(T_Combat_BloodSplashed.GetTag(), this, &USurvivalMeterComponent::onBloodSplashed));
    listenerHandles.Add(messages->RegisterListener<FS_WaterEnteredMessage>(T_Water_Entered.GetTag(), this, &USurvivalMeterComponent::onWaterEntered));
    listenerHandles.Add(messages->RegisterListener<FS_WaterExitedMessage>(T_Water_Exited.GetTag(), this, &USurvivalMeterComponent::onWaterExited));
}

void USurvivalMeterComponent::unregisterListeners(){
    for(FGameplayMessageListenerHandle& handle : listenerHandles){
        handle.Unregister();
    }
    listenerHandles.Reset();
}

void USurvivalMeterComponent::onTimeSkipAnnounced(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message){
    if(!isServer()){
        return;
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    APlayerState* playerState = getOwnerState();
    if(time == nullptr || playerState == nullptr){
        return;
    }
    if(time->isGroupSleepSkipRunning()){
        // Doc B03 3.2a and the Doc R12 3.7 reconciliation. The sleep cost replaces the meter ticks of the skipped hours (decision D6).
        // It reaches every player except Restrained and Arriving ones, also players who are Downed, Bagless or away.
        const E_SleepCountState state = IBPI_SleepEligibility::Execute_getSleepCountState(playerState);
        if(state != E_SleepCountState::Restrained && state != E_SleepCountState::Arriving){
            applySleepCost();
        }
        // The Fatigue reset and the wake regeneration only for a player who was registered when the skip fired (Doc R12 3.2).
        if(time->getSkipRegisteredPlayers().Contains(playerState)){
            onSuccessfulSleep();
        }
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s group sleep skip handled (sleep state %s)"), *logTag(), *UEnum::GetValueAsString(state));
        return;
    }
    // Any other skip (the dev skip, for example): the meters catch up for the skipped game time.
    const float skippedHours = static_cast<float>(message.toGameTime - message.fromGameTime) / 3600.0f;
    if(skippedHours > 0.0f && !isFrozen()){
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s time skip of %.2f game hours: the meters catch up"), *logTag(), skippedHours);
        advance(skippedHours, true);
    }
}

void USurvivalMeterComponent::onBloodSplashed(FGameplayTag channel, const FS_BloodSplashedMessage& message){
    if(!isServer()){
        return;
    }
    // Doc R03 raises Combat.BloodSplashed on the server for the player who was splashed.
    if(UCombatLibrary::getPlayerState(message.player.Get()) != getOwnerState()){
        return;
    }
    addBlood(message.amount, T_Combat_BloodSplashed.GetTag());
}

void USurvivalMeterComponent::onWaterEntered(FGameplayTag channel, const FS_WaterEnteredMessage& message){
    const APlayerState* playerState = getOwnerState();
    if(!isServer() || playerState == nullptr || message.actor.Get() == nullptr || message.actor.Get() != playerState->GetPawn()){
        return;
    }
    currentWaterKind = message.kind;
    // 3.4: freezing water is a one-shot bump to Illness (Doc B14 3.5). modifyMeter ignores it when Illness is switched off.
    if(message.isFreezing){
        applyImmersion(T_Survival_Event_Immersion.GetTag());
    }
}

void USurvivalMeterComponent::onWaterExited(FGameplayTag channel, const FS_WaterExitedMessage& message){
    const APlayerState* playerState = getOwnerState();
    if(!isServer() || playerState == nullptr || message.actor.Get() == nullptr || message.actor.Get() != playerState->GetPawn()){
        return;
    }
    currentWaterKind.Reset();
}

// =====================================================================================================================
// What this framework reads from the world
// =====================================================================================================================

UShelterComponent* USurvivalMeterComponent::findShelter() const{
    // The shelter component sits on the character, not on the PlayerState (Doc B14).
    const APlayerState* playerState = getOwnerState();
    AAwakenCharacter* character = playerState != nullptr ? Cast<AAwakenCharacter>(playerState->GetPawn()) : nullptr;
    return character != nullptr ? character->getShelter() : nullptr;
}

void USurvivalMeterComponent::refreshColdSource(){
    const UDA_SurvivalTuning* tuning = getTuning();
    const FGameplayTag coldTag = T_Survival_IllnessSource_Cold.GetTag();
    if(tuning == nullptr || !isMeterActive(E_SurvivalMeterType::Illness)){
        unregisterIllnessSource(coldTag);
        return;
    }
    // 3.4: the Cold source has no duration and follows the world. Doc B14 gives the rate for where the player stands (shelter, indoors,
    // fire, snow). The warm clothing of Doc R05 then reduces it (the warm-armor hook, amendment A26 to A45).
    float rate = 0.0f;
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    const UShelterComponent* shelter = findShelter();
    if(weather != nullptr && shelter != nullptr){
        rate = weather->getColdExposureRate(shelter->getShelterState());
        const float warmth = UBFL_Equipment::getTotalWarmth(getOwnerState());
        const float reduction = FMath::Clamp(warmth * tuning->coldReductionPerWarmthPoint, 0.0f, tuning->maxColdReduction);
        rate *= tuning->coldRateScale * (1.0f - reduction);
    }
    if(rate > KINDA_SMALL_NUMBER){
        upsertIllnessSource(coldTag, rate, false, 0.0f, true);
    }else{
        unregisterIllnessSource(coldTag);
    }
}

float USurvivalMeterComponent::getBloodWashRate() const{
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr){
        return 0.0f;
    }
    float rate = 0.0f;
    // 3.7: in a river or the sea (Doc B21 water messages) ...
    if(currentWaterKind.IsSet() && tuning->washesInWaterKind(currentWaterKind.GetValue())){
        rate = tuning->bloodWashInWaterPerGameHour;
    }
    // ... or in rain without shelter (Doc B14 reports the rain strength and the shelter). The two do not add: the faster one counts.
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    const UShelterComponent* shelter = findShelter();
    if(weather != nullptr && shelter != nullptr){
        const FS_ShelterState& state = shelter->getShelterState();
        if(weather->getRainStrength() >= tuning->rainWashMinStrength && state.shelterValue < tuning->rainWashMaxShelter && !state.isIndoors){
            rate = FMath::Max(rate, tuning->bloodWashInRainPerGameHour);
        }
    }
    return rate;
}
```

> **Do not compile yet.** The component and the services (next step) include each other's headers. Compile after Step 10.

---

## Step 10: The services subsystem (replaces Item's survival stub)

`USurvivalServices` is a `UGameInstanceSubsystem`. At start-up it loads the data assets from the settings, checks each definition with `isDefinitionValid`, and registers itself as the real `IBPI_SurvivalService` in Item's registry, over `UStubSurvivalService`. This is exactly what `UCombatServices` did for the health service.

Item passes only a **duration** when it registers an illness source (`SourceDuration` on the item). The **rate** belongs to the source, so this class looks it up by source tag in `DA_SurvivalTuning.illnessSourceRatesPerGameHour`.


**File: `Public/SurvivalTickFramework/SurvivalServices.h`**

```cpp
// Public/SurvivalTickFramework/SurvivalServices.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_SurvivalService.h"
#include "SurvivalTickFramework/00Enums/E_SurvivalTickFramework.h"
#include "SurvivalServices.generated.h"

class APlayerState;
class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;
class UInventoryServices;
class USurvivalMeterComponent;

// Doc B03. A GameInstance subsystem that:
//   - loads the meter definitions and the tuning asset once, from the Awaken Survival project settings, and holds them;
//   - replaces Doc R01's UStubSurvivalService: it registers itself as the real IBPI_SurvivalService seam (the same way
//     UCombatServices replaced UStubHealthService), so Item's ModifyMeter, RegisterIllnessSource and "is Illness on" calls reach the meters.
UCLASS()
class THEAWAKEN_API USurvivalServices : public UGameInstanceSubsystem, public IBPI_SurvivalService{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static USurvivalServices* get(const UObject* worldContext);

    // True when at least one valid meter definition and the tuning asset are loaded.
    bool isReady() const;

    const TArray<TObjectPtr<UDA_SurvivalMeterDefinition>>& getDefinitions() const{
        return definitions;
    }

    const UDA_SurvivalMeterDefinition* findDefinition(E_SurvivalMeterType meterType) const;
    const UDA_SurvivalTuning* getTuning() const{
        return tuning;
    }

    // Doc B13: false when the player's difficulty switched the meter off (Peaceful options). True when Difficulty is not running at all.
    bool isMeterActive(E_SurvivalMeterType meterType) const;

    static FGameplayTag meterTagFor(E_SurvivalMeterType meterType);
    static bool meterTypeFromTag(const FGameplayTag& meterTag, E_SurvivalMeterType& outType);

    // ---- IBPI_SurvivalService: the seam Doc R01 calls ----
    virtual void modifyMeter_Implementation(APlayerState* player, FGameplayTag meterTag, float delta, FGameplayTag sourceTag) override;
    virtual void registerIllnessSource_Implementation(APlayerState* player, FGameplayTag sourceTag, float durationHours) override;
    virtual bool isIllnessActive_Implementation(APlayerState* player) override;

private:
    void loadData();
    UInventoryServices* getRegistry() const;
    static USurvivalMeterComponent* findComponent(APlayerState* player);

    UPROPERTY()
    TArray<TObjectPtr<UDA_SurvivalMeterDefinition>> definitions;

    UPROPERTY()
    TObjectPtr<UDA_SurvivalTuning> tuning;
};
```

**File: `Private/SurvivalTickFramework/SurvivalServices.cpp`**

```cpp
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/USurvivalSettings.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void USurvivalServices::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // R01's services must exist first: its Initialize registers its own stubs, and this one replaces one of them.
    Collection.InitializeDependency<UInventoryServices>();

    loadData();

    UInventoryServices* registry = getRegistry();
    if(registry == nullptr){
        UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: UInventoryServices is missing"));
        return;
    }
    // Replace R01's UStubSurvivalService with the real implementation.
    registry->registerSeam(UBPI_SurvivalService::StaticClass(), this);
    UE_LOG(LogAwakenSurvival, Log, TEXT("Survival Tick framework started: %d meter definitions, tuning %s"), definitions.Num(), tuning != nullptr ? TEXT("loaded") : TEXT("MISSING"));
}

USurvivalServices* USurvivalServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USurvivalServices>() : nullptr;
}

UInventoryServices* USurvivalServices::getRegistry() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UInventoryServices>() : nullptr;
}

void USurvivalServices::loadData(){
    definitions.Reset();
    tuning = nullptr;
    const USurvivalSettings* settings = USurvivalSettings::get();
    if(settings == nullptr){
        return;
    }
    tuning = settings->tuning.LoadSynchronous();
    if(tuning == nullptr){
        UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: no tuning asset. Set it in Project Settings -> Game -> Awaken Survival"));
    }
    for(const TSoftObjectPtr<UDA_SurvivalMeterDefinition>& soft : settings->meterDefinitions){
        UDA_SurvivalMeterDefinition* definition = soft.LoadSynchronous();
        if(definition == nullptr){
            continue;
        }
        FString problem;
        if(!definition->isDefinitionValid(problem)){
            UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: definition %s is skipped: %s"), *GetNameSafe(definition), *problem);
            continue;
        }
        if(findDefinition(definition->meterType) != nullptr){
            UE_LOG(LogAwakenSurvival, Warning, TEXT("Survival Tick framework: two definitions for the same meter type, %s is skipped"), *GetNameSafe(definition));
            continue;
        }
        definitions.Add(definition);
    }
}

bool USurvivalServices::isReady() const{
    return tuning != nullptr && definitions.Num() > 0;
}

const UDA_SurvivalMeterDefinition* USurvivalServices::findDefinition(E_SurvivalMeterType meterType) const{
    for(const UDA_SurvivalMeterDefinition* definition : definitions){
        if(definition != nullptr && definition->meterType == meterType){
            return definition;
        }
    }
    return nullptr;
}

bool USurvivalServices::isMeterActive(E_SurvivalMeterType meterType) const{
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    return difficulty == nullptr || difficulty->isMeterActive(meterTagFor(meterType));
}

FGameplayTag USurvivalServices::meterTagFor(E_SurvivalMeterType meterType){
    switch(meterType){
        case E_SurvivalMeterType::Hunger:
            return T_Survival_Meter_Hunger.GetTag();
        case E_SurvivalMeterType::Thirst:
            return T_Survival_Meter_Thirst.GetTag();
        case E_SurvivalMeterType::Fatigue:
            return T_Survival_Meter_Fatigue.GetTag();
        default:
            return T_Survival_Meter_Illness.GetTag();
    }
}

bool USurvivalServices::meterTypeFromTag(const FGameplayTag& meterTag, E_SurvivalMeterType& outType){
    if(meterTag == T_Survival_Meter_Hunger.GetTag()){
        outType = E_SurvivalMeterType::Hunger;
    }else if(meterTag == T_Survival_Meter_Thirst.GetTag()){
        outType = E_SurvivalMeterType::Thirst;
    }else if(meterTag == T_Survival_Meter_Fatigue.GetTag()){
        outType = E_SurvivalMeterType::Fatigue;
    }else if(meterTag == T_Survival_Meter_Illness.GetTag()){
        outType = E_SurvivalMeterType::Illness;
    }else{
        return false;
    }
    return true;
}

USurvivalMeterComponent* USurvivalServices::findComponent(APlayerState* player){
    return player != nullptr ? player->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
}

void USurvivalServices::modifyMeter_Implementation(APlayerState* player, FGameplayTag meterTag, float delta, FGameplayTag sourceTag){
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;
    if(!meterTypeFromTag(meterTag, meterType)){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("modifyMeter: %s is not a Survival.Meter tag, ignored"), *meterTag.ToString());
        return;
    }
    USurvivalMeterComponent* component = findComponent(player);
    if(component != nullptr){
        component->modifyMeter(meterType, delta, sourceTag);
    }
}

void USurvivalServices::registerIllnessSource_Implementation(APlayerState* player, FGameplayTag sourceTag, float durationHours){
    USurvivalMeterComponent* component = findComponent(player);
    if(component == nullptr || tuning == nullptr){
        return;
    }
    // Doc R01 passes only the duration (SourceDuration on the item). The rate belongs to the source and is data of this framework.
    const float rate = tuning->getSourceRate(sourceTag);
    if(rate <= 0.0f){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("registerIllnessSource: no rate for %s in the tuning asset, ignored"), *sourceTag.ToString());
        return;
    }
    component->registerIllnessSource(sourceTag, rate, durationHours);
}

bool USurvivalServices::isIllnessActive_Implementation(APlayerState* player){
    return isMeterActive(E_SurvivalMeterType::Illness);
}
```

> **Compile checkpoint 4 (Steps 9 and 10 together).** Build. Typical errors and their cause:
> * `getLifeState` not found: `AAwakenPlayerState` must be included in `SurvivalMeterComponent.cpp` (it is); check that `E_PlayerLifeState` has `Restrained`, `Arriving` and `Dead` in your copy.
> * `getShelter` not found: it is declared on `AAwakenCharacter` (Doc B14). Check `GameFrameworkClassTable/AwakenCharacter.h`.
> * A linker error for `USurvivalMeterComponent::...`: one of the three component files was not saved into the project folder, or you did not regenerate the project files after adding `SurvivalMeterComponentInputs.cpp`.

---

## Step 11: Save, and the small edits to existing files

### 11.1 The save participant (new files)

`USurvivalSaveParticipant` is a Character-scope participant with the key `Survival.Character`. It holds no state: it reads and writes the component. The key is final once a save exists (Doc02 19.3).


**File: `Public/SurvivalTickFramework/SurvivalSaveParticipant.h`**

```cpp
// Public/SurvivalTickFramework/SurvivalSaveParticipant.h
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "SurvivalSaveParticipant.generated.h"

// Doc B03 section 11, Doc R13 3.3 and 3.4. The Character-scope participant that saves the meters, the illness sources with their time left
// and the blood amount. It sits on the PlayerState next to USurvivalMeterComponent and holds no state itself: it reads and writes the component.
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USurvivalSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    USurvivalSaveParticipant(){
        saveKey = TEXT("Survival.Character");   // never rename or reuse after release (Doc02 19.3)
        scope = E_SaveScope::Character;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
```

**File: `Private/SurvivalTickFramework/SurvivalSaveParticipant.cpp`**

```cpp
#include "SurvivalTickFramework/SurvivalSaveParticipant.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "GameFramework/PlayerState.h"

bool USurvivalSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* owner = getSaveOwner_Implementation();
    const USurvivalMeterComponent* meters = owner != nullptr ? owner->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    FS_SurvivalSaveRecord record;
    if(meters == nullptr || !meters->getSnapshotForSave(record)){
        return false;   // nothing new to say: Save keeps the previous record
    }
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool USurvivalSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_SurvivalSaveRecord* record = snapshot.GetPtr<FS_SurvivalSaveRecord>();
    APlayerState* owner = getSaveOwner_Implementation();
    USurvivalMeterComponent* meters = owner != nullptr ? owner->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    if(record == nullptr || meters == nullptr){
        return false;
    }
    return meters->restoreFromSnapshot(*record);
}
```

### 11.2 Edit `Public/GameFrameworkClassTable/AwakenPlayerState.h`

**Edit 1.** Find:

```cpp
class UCinematicSaveParticipant;
```

Replace with:

```cpp
class UCinematicSaveParticipant;
class USurvivalSaveParticipant;
```

**Edit 2.** Find:

```cpp
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalMeterComponent> survivalMeters;
```

Replace with:

```cpp
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalMeterComponent> survivalMeters;

    // Doc B03 section 11, Doc R13 3.3: the Character-scope participant that saves the survival meters, the illness sources and the blood.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalSaveParticipant> survivalSave;
```

### 11.3 Edit `Private/GameFrameworkClassTable/AwakenPlayerState.cpp`

**Edit 1.** Find:

```cpp
#include "CinematicFramework/CinematicSaveParticipant.h"
```

Replace with:

```cpp
#include "CinematicFramework/CinematicSaveParticipant.h"
#include "SurvivalTickFramework/SurvivalSaveParticipant.h"
```

**Edit 2.** Find:

```cpp
    survivalMeters = CreateDefaultSubobject<USurvivalMeterComponent>(TEXT("SurvivalMeters"));
```

Replace with:

```cpp
    survivalMeters = CreateDefaultSubobject<USurvivalMeterComponent>(TEXT("SurvivalMeters"));
    survivalSave = CreateDefaultSubobject<USurvivalSaveParticipant>(TEXT("SurvivalSave"));   // Doc B03: saves the meters, illness sources and blood
```

### 11.4 Edit `Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp`

The rule of R04-R08-IG15 stays: survival tier effects that lower the maximum stamina must be restored **before** the stats. The B03 participant restores the meter values and then derives the tier again, which applies the tier effect. So it takes the first row (P5a), and the second row keeps only what is still missing.

Find:

```cpp
        rows.Add(makeStep(TEXT("P5a"), TEXT("Timed effects and survival tier effects (B03, R04)"), nullptr));   // TODO_B03
        rows.Add(makeStep(TEXT("P5b"), TEXT("Survival meters, blood, health, stamina, stats (B03, R08)"), nullptr));   // TODO_B03: R08 has the records, no participant yet
```

Replace with:

```cpp
        rows.Add(makeStep(TEXT("P5a"), TEXT("Survival meters, blood and survival tier effects (B03)"), TEXT("Survival.Character")));
        rows.Add(makeStep(TEXT("P5b"), TEXT("Timed effects, health, stamina, stats (R04, R08)"), nullptr));   // TODO_R04_R08: R08 has the records, no participant yet
```

### 11.5 Edit `Private/ItemInventoryFramework/Tests/InventoryTestFixture.cpp`

Item's specs read what Item asked of the survival and health seams: `fixture.stub<UStubSurvivalService, UBPI_SurvivalService>()` and `fixture.stub<UStubHealthService, UBPI_HealthService>()` (in `InventorySpec.cpp` and `InventorySectionSpec.cpp`). The fixture starts a normal game instance (`InitializeStandalone()` creates every game-instance subsystem), so the real services replace those stubs before the test begins: `UCombatServices` already replaces the health stub, and `USurvivalServices` replaces the survival stub from Step 10 on. `stub<>()` then returns `nullptr` (the `Cast` fails) and the specs dereference it. The fixture already puts one stub back the same way (`UStubLooseItemSpawner`), so it puts these two back. Item's tests check Item, not Survival or Combat.

Find:

```cpp
    services()->registerSeam(UBPI_LooseItemSpawner::StaticClass(), NewObject<UStubLooseItemSpawner>(services()));
}
```

Replace with:

```cpp
    services()->registerSeam(UBPI_LooseItemSpawner::StaticClass(), NewObject<UStubLooseItemSpawner>(services()));
    // The real Survival (Doc B03) and Combat (Doc R03) services replace these two stubs when the game instance starts. Item's specs read what Item
    // asked of them, so each test gets the recording stubs back.
    services()->registerSeam(UBPI_SurvivalService::StaticClass(), NewObject<UStubSurvivalService>(services()));
    services()->registerSeam(UBPI_HealthService::StaticClass(), NewObject<UStubHealthService>(services()));
}
```

No new `#include`: the file already includes `InventoryStubs.h`. By the code, the health-stub reads in those specs already return `nullptr` today because of Combat, so this edit also repairs them; if you see those specs fail before this guide's changes, that is why.

### 11.6 Edit three files in Stats and Ability: a floor under the stamina multipliers

**Why.** The tier effects of Step 8 add to `StaminaDrainMultiplier` and `StaminaRegenMultiplier`, which start at 1.0. Nothing clamps these two attributes, and they are used directly: `MMC_StaminaDelta` multiplies a stamina change by them, and `MMC_StaminaCost` multiplies an action's cost by the drain multiplier. If several penalties stack (or a later tuning pass goes too low) a multiplier can reach zero or go negative. Then regeneration stops or turns into a drain, or a cost turns into a gain. The placeholders stay at 0.35 or above, so this is a guard for the day you tune.

**What.** One shared floor, `0.1`, applied where the multipliers are *used*, not on the attribute (so `Awaken.Stats.Dump` still shows the true sum). It is a safety guard, not a balance number, which is why it is a constant. 0 would freeze regeneration for a player at zero stamina; 0.1 leaves a slow trickle. Normal play is unchanged: every multiplier of 0.1 or more gives exactly the same result as before.

**Edit 1: `Public/StatsFramework/AS_CoreVitals.h`.** Find:

```cpp
    static FGameplayAttribute staminaRegenMultiplierAttribute(){
        return FGameplayAttribute(FindFieldChecked<FProperty>(UAS_CoreVitals::StaticClass(), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, staminaRegenMultiplier)));
    }
```

Replace with:

```cpp
    static FGameplayAttribute staminaRegenMultiplierAttribute(){
        return FGameplayAttribute(FindFieldChecked<FProperty>(UAS_CoreVitals::StaticClass(), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, staminaRegenMultiplier)));
    }

    // Doc B03 guide Step 11.6. Several survival tier effects add to the two stamina multipliers (they start at 1.0) and the attributes are not
    // clamped. A multiplier at or below zero would turn a stamina cost into a gain, or regeneration into a drain. The two stamina calculations
    // (MMC_StaminaDelta, MMC_StaminaCost) therefore never use less than this. It is a safety guard, not a balance number.
    static constexpr float minStaminaMultiplier = 0.1f;

    static float clampStaminaMultiplier(float multiplier){
        return FMath::Max(multiplier, minStaminaMultiplier);
    }
```

**Edit 2: `Private/StatsFramework/MMC_StaminaDelta.cpp`.** Find:

```cpp
    if(delta < 0.0f){
        return delta * drainMultiplier;
    }
    return delta * regenMultiplier;
```

Replace with:

```cpp
    // Doc B03 guide Step 11.6: survival tiers add to these multipliers and nothing clamps the attributes, so the floor is applied where they are used.
    if(delta < 0.0f){
        return delta * UAS_CoreVitals::clampStaminaMultiplier(drainMultiplier);
    }
    return delta * UAS_CoreVitals::clampStaminaMultiplier(regenMultiplier);
```

**Edit 3: `Private/AbilityActionFramework/MMC_StaminaCost.cpp`.** The file already includes `AS_CoreVitals.h`. Find:

```cpp
    return -baseCost * drainMultiplier;
```

Replace with:

```cpp
    return -baseCost * UAS_CoreVitals::clampStaminaMultiplier(drainMultiplier);   // Doc B03 guide Step 11.6
```

The automated test for this floor is test 6 in Step 14.4. The by-hand check is step 7 of test 7.

> **Compile checkpoint 5.** Build the whole project. Then run `Automation RunTests Awaken.GameFlow` once: the restore-order test must still pass (it only looks at the Inventory row). Then run `Automation RunTests Awaken.Inventory`: the specs that read the survival and health stubs must pass.

---

## Step 12: Create the content in the editor

Nothing runs until the data exists. The code has no built-in defaults on purpose (Doc00 2.7: numbers are data). If the assets are missing, the log says exactly that: `no meter data: set the meter definitions and the tuning in Project Settings`.

### 12.1 Four meter definitions

Content Browser, right click, Miscellaneous, Data Asset, class `DA_SurvivalMeterDefinition`. Suggested names: `DA_Survival_Hunger`, `DA_Survival_Thirst`, `DA_Survival_Fatigue`, `DA_Survival_Illness`. Fill them with the starting values below. **All values are placeholders.**

| Field | Hunger | Thirst | Fatigue | Illness |
| --- | --- | --- | --- | --- |
| meterType | Hunger | Thirst | Fatigue | Illness |
| meterNameKey | `Survival.Hunger.Name` | `Survival.Thirst.Name` | `Survival.Fatigue.Name` | `Survival.Illness.Name` |
| maxValue | 100 | 100 | 100 | 100 |
| startValue | 100 | 100 | 100 | 0 |
| worseWhenHigher | off | off | off | **on** |
| baselineDecayRatePerGameHour | -4 | -5 | -3 | 0 |
| tierThresholds (entry 0 is ignored) | 100, 75, 40, 10 | 100, 75, 40, 10 | 100, 50, 20 | 0, 15, 35, 60, 85 |
| tierEffects (entry 0 empty) | empty, `UGE_SurvivalHunger1`, `...Hunger2`, `...Hunger3` | empty, `UGE_SurvivalThirst1`, `...Thirst2`, `...Thirst3` | empty, `UGE_SurvivalFatigue1`, `...Fatigue2` | empty, `UGE_SurvivalIllness1`, `...Illness2`, `...Illness3`, `...Illness4` |
| tierNameKeys | `Survival.Hunger.Tier0.Name` to `Tier3.Name` | `Survival.Thirst.Tier0.Name` to `Tier3.Name` | `Survival.Fatigue.Tier0.Name` to `Tier2.Name` | `Survival.Illness.Tier0.Name` to `Tier4.Name` |
| hpDrainPerGameHourByTier | 0, 0, 0, 5 | 0, 0, 0, 6 | leave empty | 0, 0, 0, 2, 6 |
| drainDamageTypeTag | `DamageType.Starvation` | `DamageType.Dehydration` | none | `DamageType.Illness` |
| healthRegenLimitTierIndex | **2** (Hungry) | **2** (Dehydrated) | -1 | -1 |
| resetsOnRespawn | **on** | **on** | off | off |
| sleepRule | Cost | Cost | ResetToMax | None |
| sleepCostHalfFraction / HighFactor / LowFactor | 0.5 / 0.5 / 0.3 | 0.5 / 0.5 / 0.3 | unused | unused |

The text keys are keys only; the sentences go in your localization table (Doc R10).

### 12.2 One tuning asset

Data Asset, class `DA_SurvivalTuning`, name `DA_SurvivalTuning`.

| Field | Starting value |
| --- | --- |
| stepIntervalSeconds | 5 |
| maxStepSeconds | 30 |
| hpDrainChunk | 1 |
| illnessSourceRatesPerGameHour | `Survival.IllnessSource.UntreatedWater` 4, `...SpoiledFood` 5, `...RawMeat` 3, `...Blood` 3 |
| illnessRateCapPerGameHour | 10 (twice the strongest single source, Index A100) |
| coldRateScale | 1 |
| coldReductionPerWarmthPoint | 0.01 |
| maxColdReduction | 0.8 |
| immersionIllnessBump | 10 |
| bloodMaxAmount | 100 |
| bloodWashWaterKinds | River, Sea |
| bloodWashInWaterPerGameHour | 60 |
| bloodWashInRainPerGameHour | 20 |
| rainWashMinStrength | 20 |
| rainWashMaxShelter | 0.5 |
| bloodIllnessThreshold | 40 |
| bloodIllnessChance | 0.3 |
| bloodSourceDurationHours | 6 |

`Survival.IllnessSource.Cold` has no row: the Cold rate comes from Doc B14 every step.

### 12.3 Project Settings

Edit, Project Settings, Game, **Awaken Survival**: add the four definitions to `meterDefinitions` and set `tuning`. This writes `Config/DefaultGame.ini`; commit that file.

### 12.4 The Difficulty profile

`UDifficultySubsystem::isMeterActive` returns **false** when no profile is loaded or when the profile does not list the meter. In every Difficulty profile that should have survival, put all four tags in `activeMeters`: `Survival.Meter.Hunger`, `.Thirst`, `.Fatigue`, `.Illness`. Peaceful options that switch a meter off simply leave its tag out.

### 12.5 Item content

Doc R01's consumables already speak the right language. In an item's ConsumeEffects:

* `ModifyMeter`: `targetTag` = `Survival.Meter.Hunger` (or Thirst, Fatigue, Illness), `amount` = the change. A positive amount fills Hunger, Thirst and Fatigue and raises Illness; a negative amount on Illness is a medicine.
* `IllnessChance`: `targetTag` = `Survival.IllnessSource.UntreatedWater` (or `SpoiledFood`, `RawMeat`), `chance` 0 to 1, `sourceDurationHours` = how long the source lasts. The rate per hour comes from the tuning asset above.

---

## Step 13: What other frameworks must do (handoffs)

These are the places where Doc B03 touches other documents. Nothing here is code in this framework, except where it says so.

| Framework | Handoff |
| --- | --- |
| **Doc R08 Stats** | One small edit, the floor under the stamina multipliers (Step 11.6). Otherwise nothing: it already calls the three queries, and this framework calls `reevaluate()` on a tier change, when the blood amount crosses zero, and when Illness crosses its lowest tier (the tier change covers it) |
| **Doc R07 Character Animation (not built yet)** | `GetSpeedMultiplier()` reads these tags from the Ability System Component and looks each one up in `DA_SurvivalSpeedMultipliers` (name PROPOSED, Doc R07 3.5): `Survival.Tier.Debuff.Hunger.Tier2`, `Thirst.Tier2`, `Fatigue.Tier1`, `Fatigue.Tier2`, `Illness.Tier3`. A tag with no row does nothing, so any other tier can be added by data. The player's Ability System Component replicates in Mixed mode, so the owning client has the same tags and predicts the same speed |
| **Doc B04 Camera** | `CameraMessageBindings` waits for the payload header: it is `FS_SurvivalTierChangedMessage` in `S_SurvivalTickFramework.h` (`meterTag` is the filter, `newTier` is the value). Replace its "not wired" report for the tier row with a listener on `Survival.Meter.TierChanged`. The message is raised only when a tier changes (and once, from tier 0, when a client first receives its meters), and a host's own restore can run before its controller is local, so when the listener registers it also reads `getMeterState(type)` for each meter once, as the HUD does. For the blood effect, listen to `Survival.Blood.Changed` (`FS_SurvivalBloodChangedMessage`) |
| **Doc B17 HUD** | Same two messages; query `USurvivalMeterComponent::getMeterState(type)` for the first draw. Show the tier name from `tierNameKeys` through the localization table |
| **Doc B02 Respawn (not built yet)** | After a respawn, call `USurvivalMeterComponent::applyRespawnState(RespawnMeterPercent)`. It sets every meter with `resetsOnRespawn` on (Hunger and Thirst, 12.1) to that percent of its maximum, removes the blood, and leaves Illness and Fatigue unchanged (Index A96, question 140). B02 also clears the timed effects through `UTimedEffectLibrary` |
| **Doc B20 away players (not built yet)** | An away player's held state also pays the sleep cost. Use `USurvivalMathLibrary::applySleepCost` with the values of the same definition on the saved record |
| **Doc B14 Weather** | This framework reads `getColdExposureRate(shelterState)` as "Illness points per in-game hour" and scales it with `coldRateScale`. B14 does not state the unit yet: confirm it. B14 does **not** need to call `ApplyImmersion`: this framework listens to `Water.Entered` with `isFreezing` itself |
| **Doc B22 Dev Tools** | B22 lists `Awaken.Player.SetMeter` with owners R08 and B03. The meter and blood part is implemented here (Step 14.1); the health part calls the Stats function |

---

## Step 14: Dev Tools and Testing (Doc B22 3.10)

### 14.1 Commands

All commands live in `Private/SurvivalTickFramework/SurvivalCheatCommands.cpp` and are compiled out of shipping builds. All take an optional `player=<index>` (default 0). Commands that change state run on the host with a target (Doc B22 3.2).

| Command | What it does |
| --- | --- |
| `Awaken.Player.SetMeter <hunger|thirst|fatigue|illness|blood|health> <value> [player=]` | Sets a value without the rules of the meter. The tier and its effect follow at once |
| `Awaken.Survival.Dump [player=]` | Local. Prints the meters, tiers, blood and (on the host) the illness sources with their rate and time left |
| `Awaken.Survival.Step <gameHours> [player=]` | Runs the meters for that many in-game hours at once, so you do not wait |
| `Awaken.Survival.Illness <add|remove> <UntreatedWater|SpoiledFood|RawMeat|Blood> [hours] [player=]` | Adds or removes an illness source with the rate of the tuning asset (default 6 hours) |
| `Awaken.Survival.Sleep [player=]` | Does what a group sleep does to this player: the Hunger and Thirst cost, the Fatigue reset, the wake regeneration |
| `Awaken.Survival.Starve [player=]` | **The situation most likely to break:** Hunger and Thirst to 0, so the worst tier, the health loss and, with `Step`, death |


**File: `Private/SurvivalTickFramework/SurvivalCheatCommands.cpp`**

```cpp
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"

#if !UE_BUILD_SHIPPING

// Doc B22 3.2 and 3.10. Awaken.Player.SetMeter is listed under B22 with owners R08 and B03: the meter and blood part lives here.
// Every command takes an optional player=<index> and the mutating ones run on the host with a target (Doc B22 3.2).
namespace{
    AAwakenPlayerState* resolveSurvivalTarget(UWorld* world, const TArray<FString>& args){
        if(world == nullptr){
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& arg : args){
            FString value;
            if(arg.Split(TEXT("player="), nullptr, &value)){
                playerIndex = FCString::Atoi(*value);
            }
        }
        APlayerController* controller = UGameplayStatics::GetPlayerController(world, playerIndex);
        return controller != nullptr ? controller->GetPlayerState<AAwakenPlayerState>() : nullptr;
    }

    // The arguments that are not player=<index>, in order.
    TArray<FString> positionalArgs(const TArray<FString>& args){
        TArray<FString> result;
        for(const FString& arg : args){
            if(!arg.Contains(TEXT("="))){
                result.Add(arg);
            }
        }
        return result;
    }

    USurvivalMeterComponent* findMeters(UWorld* world, const TArray<FString>& args, bool requireHost, const TCHAR* commandName){
        AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
        if(playerState == nullptr || (requireHost && world->GetNetMode() == NM_Client)){
            UE_LOG(LogAwakenSurvival, Warning, TEXT("%s %s"), commandName, requireHost ? TEXT("runs on the host with a target") : TEXT("needs a target player"));
            return nullptr;
        }
        return playerState->FindComponentByClass<USurvivalMeterComponent>();
    }

    bool meterFromName(const FString& name, E_SurvivalMeterType& outType){
        if(name.Equals(TEXT("hunger"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Hunger;
        }else if(name.Equals(TEXT("thirst"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Thirst;
        }else if(name.Equals(TEXT("fatigue"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Fatigue;
        }else if(name.Equals(TEXT("illness"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Illness;
        }else{
            return false;
        }
        return true;
    }

    FGameplayTag sourceFromName(const FString& name){
        if(name.Equals(TEXT("UntreatedWater"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_UntreatedWater.GetTag();
        }
        if(name.Equals(TEXT("SpoiledFood"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_SpoiledFood.GetTag();
        }
        if(name.Equals(TEXT("RawMeat"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_RawMeat.GetTag();
        }
        if(name.Equals(TEXT("Blood"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_Blood.GetTag();
        }
        return FGameplayTag();
    }
}

static FAutoConsoleCommandWithWorldAndArgs setMeterCommand(TEXT("Awaken.Player.SetMeter"), TEXT("Awaken.Player.SetMeter <hunger|thirst|fatigue|illness|blood|health> <value> [player=<index>]. Host only. Sets the value without the rules of the meter."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = positionalArgs(args);
    AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
    if(playerState == nullptr || world->GetNetMode() == NM_Client || words.Num() < 2){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter <name> <value> [player=<index>] runs on the host with a target"));
        return;
    }
    USurvivalMeterComponent* meters = playerState->FindComponentByClass<USurvivalMeterComponent>();
    const float value = FCString::Atof(*words[1]);
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;
    if(words[0].Equals(TEXT("health"), ESearchCase::IgnoreCase)){
        // The health part belongs to Doc R08: go through its own function, as a delta to the wanted value.
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(playerState);
        if(vitals != nullptr){
            UStatsLibrary::modifyHP(playerState, value - vitals->getCurrentHP(), FGameplayTag(), nullptr);
        }
    }else if(meters == nullptr){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter: the player has no survival component"));
    }else if(words[0].Equals(TEXT("blood"), ESearchCase::IgnoreCase)){
        meters->setBloodAmount(value);
    }else if(meterFromName(words[0], meterType)){
        meters->setMeterValue(meterType, value, FGameplayTag());
    }else{
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter: %s is not hunger, thirst, fatigue, illness, blood or health"), *words[0]);
        return;
    }
    if(meters != nullptr){
        UE_LOG(LogAwakenSurvival, Log, TEXT("[%s][%s] SetMeter done: %s"), *UStatsLibrary::getRoleName(world), *UStatsLibrary::getPlayerId(playerState), *meters->describe());
    }
}));

static FAutoConsoleCommandWithWorldAndArgs dumpCommand(TEXT("Awaken.Survival.Dump"), TEXT("Awaken.Survival.Dump [player=<index>]. Local. Prints the meters, tiers, blood and (on the host) the illness sources."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
    USurvivalMeterComponent* meters = playerState != nullptr ? playerState->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    if(meters == nullptr){
        return;
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("[%s][%s] %s"), *UStatsLibrary::getRoleName(world), *UStatsLibrary::getPlayerId(playerState), *meters->describe());
}));

static FAutoConsoleCommandWithWorldAndArgs stepCommand(TEXT("Awaken.Survival.Step"), TEXT("Awaken.Survival.Step <gameHours> [player=<index>]. Host only. Runs the meters for that many in-game hours at once."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = positionalArgs(args);
    USurvivalMeterComponent* meters = findMeters(world, args, true, TEXT("Awaken.Survival.Step"));
    if(meters != nullptr && words.Num() >= 1){
        meters->devAdvanceGameHours(FCString::Atof(*words[0]));
    }
}));

static FAutoConsoleCommandWithWorldAndArgs illnessCommand(TEXT("Awaken.Survival.Illness"), TEXT("Awaken.Survival.Illness <add|remove> <UntreatedWater|SpoiledFood|RawMeat|Blood> [hours] [player=<index>]. Host only. Rates come from the tuning asset."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = positionalArgs(args);
    USurvivalMeterComponent* meters = findMeters(world, args, true, TEXT("Awaken.Survival.Illness"));
    if(meters == nullptr || words.Num() < 2){
        return;
    }
    const FGameplayTag sourceTag = sourceFromName(words[1]);
    if(!sourceTag.IsValid()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Survival.Illness: %s is not a source name"), *words[1]);
        return;
    }
    if(words[0].Equals(TEXT("remove"), ESearchCase::IgnoreCase)){
        meters->unregisterIllnessSource(sourceTag);
    }else{
        const float hours = words.Num() >= 3 ? FCString::Atof(*words[2]) : 6.0f;
        // Through the same door Item uses, so the rate is read from the tuning asset exactly like in play.
        USurvivalServices* services = USurvivalServices::get(world);
        AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
        if(services != nullptr){
            services->registerIllnessSource_Implementation(playerState, sourceTag, hours);
        }
    }
}));

static FAutoConsoleCommandWithWorldAndArgs sleepCommand(TEXT("Awaken.Survival.Sleep"), TEXT("Awaken.Survival.Sleep [player=<index>]. Host only. Runs what a group sleep does to the player: the Hunger and Thirst cost, the Fatigue reset and the wake regeneration."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    USurvivalMeterComponent* meters = findMeters(world, args, true, TEXT("Awaken.Survival.Sleep"));
    if(meters != nullptr){
        meters->applySleepCost();
        meters->onSuccessfulSleep();
    }
}));

static FAutoConsoleCommandWithWorldAndArgs starveCommand(TEXT("Awaken.Survival.Starve"), TEXT("Awaken.Survival.Starve [player=<index>]. Host only. Hunger and Thirst to 0: the situation most likely to break (health drain, the worst tier, death)."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    USurvivalMeterComponent* meters = findMeters(world, args, true, TEXT("Awaken.Survival.Starve"));
    if(meters != nullptr){
        meters->setMeterValue(E_SurvivalMeterType::Hunger, 0.0f, FGameplayTag());
        meters->setMeterValue(E_SurvivalMeterType::Thirst, 0.0f, FGameplayTag());
    }
}));

#endif
```

### 14.2 Log category and log lines

Category `LogAwakenSurvival`. Every line starts with `[Role][PlayerId]` (Doc B22 3.6). At **Log** level you get one line for each state change; at **Verbose** you also get the repeating things.

| Level | Line (shape) | When |
| --- | --- | --- |
| Log | `meters created: Hunger 100.0 (tier 0) ...` | The server creates the meters |
| Log | `Hunger tier 0 -> 1 (value 75.0)` | A tier changes |
| Log | `modifyMeter Hunger +25.0 from <source> -> 80.0` | Item changes a meter |
| Log | `setMeterValue ...`, `blood 0.0 -> 15.0 (<source>)` | Dev commands, blood changes |
| Log | `illness source <tag> added / refreshed / removed / ended by itself` | Sources change |
| Log | `sleep cost Hunger 49.0 -> 15.0`, `sleep resets Fatigue ...`, `group sleep skip handled` | A sleep |
| Log | `time skip of N game hours: the meters catch up` | A non-sleep skip |
| Log | `respawn state applied`, `restored: ...` | Respawn and load |
| Verbose | `Hunger drains 1.0 health (DamageType.Starvation)` | Each paid chunk of health loss |
| Verbose | `TierChanged raised locally: ...` | The message went out on this machine (owning player only) |
| Verbose | `illness source Cold rate now 1.20 per hour` | The cold rate moved |
| Warning / Error | no meter data, a skipped definition, an unknown source, a tag that is not a meter | Set-up problems |

### 14.3 Debug view

There is no `Awaken.Debug` view for Survival Tick: Doc B22 3.5 lists none for it, and `Awaken.Survival.Dump` shows every value in one line on any machine. A proposed view `Awaken.Debug.Survival` (four bars and the active tags) can be added to B22 later; nothing here depends on it.

### 14.4 Automated tests

Tests 1 to 6 are **tier 1** (no world, no game instance) and run in about a second: `Automation RunTests Awaken.Survival`.

| # | Name | Tier | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | `Awaken.Survival.TierMath` | 1 | Hunger-style and Illness-style thresholds | The tier at the boundaries in both directions, the data check for thresholds that do not get worse, the clamps of one step, seconds to game hours |
| 2 | `Awaken.Survival.SleepCost` | 1 | The worked examples of Doc B03 3.2a | 100 to 50, 60 to 30, 49 to 15, 40 to 12, 33 to 10, 0 stays 0; exactly half rounds up (35 to 11); the value is rounded first (49.6 shows as 50 and keeps half) |
| 3 | `Awaken.Survival.IllnessRate` | 1 | Real source tags and rates | Sources add, the same source never stacks, the sum is capped, a negative cap means no cap |
| 4 | `Awaken.Survival.DataAndBlood` | 1 | A transient definition asset | Blood washing never goes below 0; a good definition passes; non-parallel arrays, an effect on tier 0, thresholds out of order and a drain array of the wrong length each fail |
| 5 | `Awaken.Survival.SaveRecord` | 1 | A full `FS_SurvivalSaveRecord` | It survives a trip through `FInstancedStruct`: values, the source tag name, the time left, the blood |
| 6 | `Awaken.Survival.StaminaMultiplierFloor` | 1 | The floor of Step 11.6 | Normal and boosted multipliers are unchanged; zero and negative values are raised to 0.1; the placeholder worst case (0.35) is above the floor |


**File: `Private/SurvivalTickFramework/Tests/SurvivalTickFrameworkTests.cpp`**

```cpp
// Survival Tick guide, closing section: tests 1 to 6 (tier 1: no world, no game instance). Tests 7 to 10 need a world and are run by hand with the commands.
// Run: Automation RunTests Awaken.Survival
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "GameplayEffect.h"
#include "StructUtils/InstancedStruct.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/SurvivalMathLibrary.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"

namespace{
    FS_IllnessSource makeSource(const TCHAR* name, float rate){
        FS_IllnessSource source;
        source.sourceTag = FGameplayTag::RequestGameplayTag(FName(name), false);
        source.ratePerGameHour = rate;
        return source;
    }
}

// ---- Test 1: tier maths (the thresholds of both directions) ------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalTierMathTest, "Awaken.Survival.TierMath", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalTierMathTest::RunTest(const FString& parameters){
    // Hunger: a low value is bad. Tier i begins when value <= threshold. Entry 0 is ignored.
    const TArray<float> hunger = {100.0f, 75.0f, 40.0f, 10.0f};
    TestEqual(TEXT("full is tier 0"), USurvivalMathLibrary::computeTier(100.0f, hunger, false), 0);
    TestEqual(TEXT("76 is still tier 0"), USurvivalMathLibrary::computeTier(76.0f, hunger, false), 0);
    TestEqual(TEXT("75 is tier 1 (the threshold itself counts)"), USurvivalMathLibrary::computeTier(75.0f, hunger, false), 1);
    TestEqual(TEXT("40 is tier 2"), USurvivalMathLibrary::computeTier(40.0f, hunger, false), 2);
    TestEqual(TEXT("10 is tier 3"), USurvivalMathLibrary::computeTier(10.0f, hunger, false), 3);
    TestEqual(TEXT("empty is tier 3"), USurvivalMathLibrary::computeTier(0.0f, hunger, false), 3);

    // Illness: a high value is bad. Tier i begins when value >= threshold.
    const TArray<float> illness = {0.0f, 15.0f, 35.0f, 60.0f, 85.0f};
    TestEqual(TEXT("healthy is tier 0"), USurvivalMathLibrary::computeTier(0.0f, illness, true), 0);
    TestEqual(TEXT("14.9 is tier 0"), USurvivalMathLibrary::computeTier(14.9f, illness, true), 0);
    TestEqual(TEXT("60 is tier 3"), USurvivalMathLibrary::computeTier(60.0f, illness, true), 3);
    TestEqual(TEXT("100 is tier 4"), USurvivalMathLibrary::computeTier(100.0f, illness, true), 4);

    // The data check refuses thresholds that do not get worse.
    TestTrue(TEXT("hunger thresholds are ordered"), USurvivalMathLibrary::areThresholdsOrdered(hunger, false));
    TestTrue(TEXT("illness thresholds are ordered"), USurvivalMathLibrary::areThresholdsOrdered(illness, true));
    TestFalse(TEXT("a tier that begins at a better value than the tier before it is refused"), USurvivalMathLibrary::areThresholdsOrdered({100.0f, 40.0f, 75.0f, 10.0f}, false));

    // One step of the baseline change stays between 0 and the maximum.
    TestEqual(TEXT("the meter does not go below 0"), USurvivalMathLibrary::stepValue(10.0f, -4.0f, 5.0f, 100.0f), 0.0f);
    TestEqual(TEXT("the meter does not go above the maximum"), USurvivalMathLibrary::stepValue(95.0f, 4.0f, 5.0f, 100.0f), 100.0f);
    TestEqual(TEXT("a normal step"), USurvivalMathLibrary::stepValue(50.0f, -4.0f, 2.5f, 100.0f), 40.0f);
    // 5 real seconds of a 1200 second day are 0.1 in-game hours. Without a clock (0) nothing moves.
    TestEqual(TEXT("seconds to game hours"), USurvivalMathLibrary::secondsToGameHours(5.0f, 1200.0f), 0.1f, 0.00001f);
    TestEqual(TEXT("no clock, no time"), USurvivalMathLibrary::secondsToGameHours(5.0f, 0.0f), 0.0f);
    return true;
}

// ---- Test 2: the sleep cost (the worked examples of 3.2a) --------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalSleepCostTest, "Awaken.Survival.SleepCost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalSleepCostTest::RunTest(const FString& parameters){
    auto cost = [](float value){
        return USurvivalMathLibrary::applySleepCost(value, 100.0f, 0.5f, 0.5f, 0.3f);
    };
    TestEqual(TEXT("100 -> 50"), cost(100.0f), 50.0f);
    TestEqual(TEXT("60 -> 30 (at least half keeps half)"), cost(60.0f), 30.0f);
    TestEqual(TEXT("49 -> 15 (below half keeps 30 percent, 14.7 rounds up)"), cost(49.0f), 15.0f);
    TestEqual(TEXT("40 -> 12"), cost(40.0f), 12.0f);
    TestEqual(TEXT("33 -> 10 (9.9 rounds up)"), cost(33.0f), 10.0f);
    TestEqual(TEXT("0 stays 0"), cost(0.0f), 0.0f);
    // Exactly half a point rounds up (Index A96, question 142).
    TestEqual(TEXT("35 -> 11 (10.5)"), cost(35.0f), 11.0f);
    TestEqual(TEXT("25 -> 8 (7.5)"), cost(25.0f), 8.0f);
    // The value is rounded to the shown whole point FIRST, then tested against half of the maximum.
    TestEqual(TEXT("49.6 shows as 50, which is at least half, so 25"), cost(49.6f), 25.0f);
    TestEqual(TEXT("49.4 shows as 49, which is below half, so 15"), cost(49.4f), 15.0f);
    TestEqual(TEXT("0.4 shows as 0 and stays 0"), cost(0.4f), 0.0f);
    return true;
}

// ---- Test 3: the Illness rate (sources add, the same source never stacks, the sum is capped) ---------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalIllnessRateTest, "Awaken.Survival.IllnessRate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalIllnessRateTest::RunTest(const FString& parameters){
    // The sources are real tags, so the Survival Tick module must have registered them. Names that are unknown give an invalid tag
    // and then every source counts as the same one: check that first.
    const FS_IllnessSource water = makeSource(TEXT("Survival.IllnessSource.UntreatedWater"), 4.0f);
    const FS_IllnessSource food = makeSource(TEXT("Survival.IllnessSource.SpoiledFood"), 5.0f);
    const FS_IllnessSource cold = makeSource(TEXT("Survival.IllnessSource.Cold"), 3.0f);
    if(!TestTrue(TEXT("the source tags exist"), water.sourceTag.IsValid() && food.sourceTag.IsValid() && cold.sourceTag.IsValid())){
        return false;
    }
    TestEqual(TEXT("no source, no rate"), USurvivalMathLibrary::sumIllnessRate({}, 10.0f), 0.0f);
    TestEqual(TEXT("one source"), USurvivalMathLibrary::sumIllnessRate({water}, 10.0f), 4.0f);
    TestEqual(TEXT("different sources add"), USurvivalMathLibrary::sumIllnessRate({water, food}, 10.0f), 9.0f);
    TestEqual(TEXT("the same source never stacks with itself"), USurvivalMathLibrary::sumIllnessRate({water, water, food}, 10.0f), 9.0f);
    TestEqual(TEXT("the sum is capped"), USurvivalMathLibrary::sumIllnessRate({water, food, cold}, 10.0f), 10.0f);
    TestEqual(TEXT("a cap below zero means no cap"), USurvivalMathLibrary::sumIllnessRate({water, food, cold}, -1.0f), 12.0f);
    return true;
}

// ---- Test 4: blood washing and the data check of a meter definition ----------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalDataTest, "Awaken.Survival.DataAndBlood", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalDataTest::RunTest(const FString& parameters){
    TestEqual(TEXT("washing 0.25 h at 60 per hour removes 15"), USurvivalMathLibrary::washBlood(30.0f, 60.0f, 0.25f), 15.0f);
    TestEqual(TEXT("blood never goes below 0"), USurvivalMathLibrary::washBlood(10.0f, 60.0f, 1.0f), 0.0f);

    UDA_SurvivalMeterDefinition* definition = NewObject<UDA_SurvivalMeterDefinition>(GetTransientPackage());
    definition->tierThresholds = {100.0f, 75.0f, 40.0f, 10.0f};
    definition->tierEffects.SetNum(4);
    definition->worseWhenHigher = false;
    FString problem;
    TestTrue(TEXT("a well-formed definition passes"), definition->isDefinitionValid(problem));

    definition->tierEffects.SetNum(3);
    TestFalse(TEXT("tier arrays that are not parallel fail"), definition->isDefinitionValid(problem));
    definition->tierEffects.SetNum(4);

    definition->tierEffects[0] = UGameplayEffect::StaticClass();
    TestFalse(TEXT("an effect on tier 0 fails"), definition->isDefinitionValid(problem));
    definition->tierEffects[0] = nullptr;

    definition->tierThresholds = {100.0f, 40.0f, 75.0f, 10.0f};
    TestFalse(TEXT("thresholds that do not get worse fail"), definition->isDefinitionValid(problem));
    definition->tierThresholds = {100.0f, 75.0f, 40.0f, 10.0f};

    definition->hpDrainPerGameHourByTier = {0.0f, 0.0f, 5.0f};
    TestFalse(TEXT("a health drain array of the wrong length fails"), definition->isDefinitionValid(problem));
    definition->hpDrainPerGameHourByTier = {0.0f, 0.0f, 0.0f, 5.0f};
    TestTrue(TEXT("a health drain array of the right length passes"), definition->isDefinitionValid(problem));
    TestEqual(TEXT("the first tier that costs health"), definition->getFirstDrainTier(), 3);
    return true;
}

// ---- Test 5: the save record survives the trip through an instanced struct ---------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalSaveRecordTest, "Awaken.Survival.SaveRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalSaveRecordTest::RunTest(const FString& parameters){
    FS_SurvivalSaveRecord record;
    FS_SurvivalMeterSaveRecord hunger;
    hunger.meterType = E_SurvivalMeterType::Hunger;
    hunger.currentValue = 42.5f;
    FS_SurvivalMeterSaveRecord illness;
    illness.meterType = E_SurvivalMeterType::Illness;
    illness.currentValue = 61.0f;
    FS_IllnessSourceSaveRecord source;
    source.sourceTag = FName(TEXT("Survival.IllnessSource.SpoiledFood"));
    source.timeLeftHours = 3.5f;
    illness.activeSources.Add(source);
    record.meters = {hunger, illness};
    record.bloodAmount = 18.0f;

    const FInstancedStruct snapshot = FInstancedStruct::Make(record);
    const FS_SurvivalSaveRecord* back = snapshot.GetPtr<FS_SurvivalSaveRecord>();
    if(!TestNotNull(TEXT("the struct comes back"), back)){
        return false;
    }
    TestEqual(TEXT("version"), back->version, 1);
    TestEqual(TEXT("two meters"), back->meters.Num(), 2);
    TestEqual(TEXT("hunger value"), back->meters[0].currentValue, 42.5f);
    TestEqual(TEXT("illness value"), back->meters[1].currentValue, 61.0f);
    TestEqual(TEXT("one illness source"), back->meters[1].activeSources.Num(), 1);
    TestEqual(TEXT("its tag name"), back->meters[1].activeSources[0].sourceTag, FName(TEXT("Survival.IllnessSource.SpoiledFood")));
    TestEqual(TEXT("its time left"), back->meters[1].activeSources[0].timeLeftHours, 3.5f);
    TestEqual(TEXT("blood amount"), back->bloodAmount, 18.0f);
    return true;
}

// ---- Test 6: the floor under the stamina multipliers (Step 11.6) -------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurvivalStaminaFloorTest, "Awaken.Survival.StaminaMultiplierFloor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSurvivalStaminaFloorTest::RunTest(const FString& parameters){
    const float minimum = UAS_CoreVitals::minStaminaMultiplier;
    TestEqual(TEXT("a normal multiplier is unchanged"), UAS_CoreVitals::clampStaminaMultiplier(0.35f), 0.35f);
    TestEqual(TEXT("a boost is unchanged"), UAS_CoreVitals::clampStaminaMultiplier(1.6f), 1.6f);
    TestEqual(TEXT("zero is raised to the floor"), UAS_CoreVitals::clampStaminaMultiplier(0.0f), minimum);
    TestEqual(TEXT("a negative sum is raised to the floor"), UAS_CoreVitals::clampStaminaMultiplier(-0.4f), minimum);
    TestTrue(TEXT("the floor is above zero, so regeneration can never turn into a drain"), minimum > 0.0f);
    // The worst case of the placeholder tier effects (Hunger -0.25, Thirst -0.25, Illness -0.15 on regeneration) is above the floor,
    // so with the placeholders the floor never changes a result.
    TestTrue(TEXT("the placeholder worst case is above the floor"), 1.0f - 0.25f - 0.25f - 0.15f > minimum);
    return true;
}

#endif
```

Tests 7 to 10 need a world and are run by hand with the commands of 14.1 (the same way the Time guide runs its tests 3 to 6). Switch the log on first: `Log LogAwakenSurvival Verbose`.

**Test 7 (tier 2, Standalone): the tiers and the starvation path.**

1. Play in the editor, Standalone, with a Difficulty profile that lists all four meters (12.4). Run `Awaken.Survival.Dump`: Hunger 100, Thirst 100, Fatigue 100, Illness 0, all tier 0, blood 0.
2. `Awaken.Player.SetMeter hunger 70`: the log shows `Hunger tier 0 -> 1`. `Awaken.Player.SetMeter hunger 35`: tier 2. Health regeneration is now limited (Doc R08): `isHungryOrThirsty` is true. Open `showdebug abilitysystem`: the tag `Survival.Tier.Debuff.Hunger.Tier2` is on the character and the stamina regeneration multiplier is below 1.
3. `Awaken.Player.SetMeter hunger 5`: tier 3, the log shows the critical message at Verbose. `Awaken.Survival.Step 1`: health drops by about 5 and the log shows `drains 1.0 health` five times. `Awaken.Survival.Starve` then `Awaken.Survival.Step 3`: with the placeholders Hunger costs 5 and Thirst 6 health per in-game hour, so 3 hours take about 33 health and the player is **still alive** (this is a good check of the two drains together). Now `Awaken.Survival.Step 10`: 100 health lasts about 9.1 hours at 11 per hour, so the player dies through Combat (`DamageType.Starvation` and `DamageType.Dehydration`).
4. Eat an item with a Hunger ConsumeEffect: the tier falls, and the old tag leaves `showdebug abilitysystem`.
5. `Awaken.Player.SetMeter fatigue 40`: `Fatigue.Tier1` is granted and stamina drains faster. `... fatigue 10`: tier 2.
6. **Peaceful:** switch the profile so `Survival.Meter.Hunger` is not active. `Awaken.Survival.Step 5`: Hunger does not move, its tier is 0 and no tier tag is present. Switch the profile back before step 7.
7. **The worst case of the stamina multipliers (Step 11.6):** `Awaken.Player.SetMeter hunger 5`, `thirst 5` and `illness 100`, then `Awaken.Stats.Dump`. With the placeholders the regeneration multiplier reads about **0.35** (1 - 0.25 - 0.25 - 0.15). Sprint until stamina is low, stop, and watch it: stamina **still refills**, slowly. Tune one delta in a Blueprint child so the sum goes below 0.1 (for example Hunger tier 3 at -0.9): the dump shows the raw sum, but the stamina still refills at the 0.1 floor and never drains by itself.

**Test 8 (tier 2, Standalone): sleep.**

1. `Awaken.Player.SetMeter hunger 49`, `thirst 33`, `fatigue 10`. Run `Awaken.Survival.Sleep`. Expected: Hunger **15**, Thirst **10**, Fatigue **100** (Rested), and the log shows each change.
2. Repeat with a real bed (the Sleep interaction of Doc B11, which registers the player with Doc R12): the same results, and the Hunger and Thirst values do not also drift for the skipped hours.

**Test 9 (tier 2, Standalone): save and restore.**

1. `Awaken.Player.SetMeter illness 61` and `Awaken.Survival.Illness add SpoiledFood 6`, `Awaken.Player.SetMeter blood 30`, `Awaken.Player.SetMeter thirst 20`. Save, quit to the menu, load.
2. `Awaken.Survival.Dump`: Illness about 61 (tier 3), the SpoiledFood source with about 6 hours left, blood 30, Thirst 20 (tier 2). The tier tags are back. The log line `restored: ...` appears **before** the Stats restore (the order of step P5a).
3. A source that has the Cold tag is not saved: after loading, it exists again only if the world still makes the player cold.

**Test 10 (tier 3, listen server plus one client): see the two-player check below.**

### 14.5 Two-player check (listen server plus one client)

1. Start a listen server with one client. Give both players a Difficulty profile with all meters on.
2. On the host, run `Awaken.Survival.Starve player=1` (the client's player). On the **client**, run `Awaken.Survival.Dump`: Hunger and Thirst are 0 at tier 3. **The client must see its own meters** (they replicate to the owner only). On the host, `Awaken.Survival.Dump player=1` shows the same, and `Awaken.Survival.Dump player=0` shows the host's untouched meters.
3. The log line `TierChanged raised locally` appears on the **client** machine only, once for each meter, and **not** on the host for the client's player. When you do the same to the host's own player (`player=0`), it appears on the host.
4. On the host run `Awaken.Survival.Step 3 player=1`: the client's health falls by about 33 on both machines. Then `Awaken.Survival.Step 7 player=1` (10 hours in all; 100 health lasts about 9.1 hours at 11 per hour): the client dies when it reaches 0 (Combat decides; `DamageType.Starvation` and `DamageType.Dehydration`).
5. `Awaken.Player.SetMeter blood 50 player=1`: the client sees `Survival.Blood.Changed` raised locally; nothing on the host for that player.
6. **Sleep with the counter n of N.** A group sleep skip fires only when **every counted player** is registered: Doc R12 waits for them, with no timeout and no majority. So the host cannot stay awake and still let the skip fire, unless the host is a player that R12 does not count. First put the clock inside the sleep window (`Awaken.Time.Set`) and give both players something to lose (`Awaken.Player.SetMeter hunger 60 player=0`, the same for `player=1`, and for thirst).
   1. **Both counted.** The client goes to bed first: the counter reads 1 of 2, and **nothing is skipped and nothing is paid**. Then the host goes to bed: the skip fires, both players pay the Hunger and Thirst sleep cost, and **both** have Fatigue back to Rested and the wake regeneration.
   2. **One player not counted.** Repeat it with the host in a state R12 does not count (Downed, Bagless or Away: `getSleepCountState` is not `Counted`). The client alone completes the group. When the skip fires, both players still pay the Hunger and Thirst sleep cost (everybody except a Restrained or Arriving player), but **only the registered client** has Fatigue back to Rested and the wake regeneration. If the host is Restrained or Arriving instead, the host pays nothing.
7. The host leaves and rejoins, or the client disconnects and reconnects: the meters come back from the Character save, with the tiers derived again.

### 14.6 Done when

* Compile checkpoints 1 to 5 passed, and the editor starts without a Survival error in the log.
* `Automation RunTests Awaken.Survival` passes tests 1 to 6, and `Awaken.GameFlow` and `Awaken.Inventory` still pass (11.5).
* Tests 7, 8 and 9 were run by hand with the results above, and the two-player check (14.5) was done once on a listen server with one client.
* The milestone M3 "Survive and fight" of Doc B22 3.9 lists sleep with the counter n of N: that line of its manual check is the same as step 6 of 14.5.

---

## Appendix A: Deviations and additions (to write back into Doc B03)

Everything below was needed to build the framework and is not in Doc B03 as written. Each is marked PROPOSED until you confirm it. Nothing here changes a designer decision.

| # | Addition or deviation | Why |
| --- | --- | --- |
| 1 | `FS_SurvivalSaveRecord` wrapper (version, meters, blood) | Save stores one struct per participant; the spec names only the per-meter record |
| 2 | `DA_SurvivalTuning` and `USurvivalSettings` | The spec says the timer interval, the Illness cap and the blood numbers are data, but names no asset for them |
| 3 | `hpDrainPerGameHourByTier` replaces `bBottomTierDrainsHP` and `HPDrainRatePerGameHour` | Illness costs health in two tiers (3.4) |
| 4 | `startValue`, `worseWhenHigher`, `sleepRule` (`E_SurvivalSleepRule`) on the definition | 3.1 gives start values and 3.2a, 3.3 give the sleep behavior; the spec has no field for them |
| 5 | Illness source rates are looked up by source tag in the tuning asset | Doc R01 passes only `durationHours` through the seam |
| 6 | `Survival.Blood.Changed` message | Closes the Camera open item "the blood amount message" |
| 7 | Twelve tags `Survival.Tier.Debuff.<Meter>.Tier<N>`; `Survival.Meter.Illness` stays in `T_ItemInventoryFramework.h` | One effect and one tag per tier (Doc B03 3.9, Doc R07) |
| 8 | Save key `Survival.Character` on restore row P5a; P5b keeps timed effects, health, stamina, stats | Tier effects that lower the maximum stamina restore before the stats (R04-R08-IG15) |
| 9 | Blood can make the player ill: a roll when the amount rises across `bloodIllnessThreshold`, with `bloodIllnessChance`, lasting `bloodSourceDurationHours`; the Blood source ends when the blood is gone | 3.7 lists Blood among the illness sources but gives no rule |
| 10 | `isIll()` means "Illness above its lowest tier" | 3.8 does not define it |
| 11 | The cold rate of Doc B14 is read as Illness points per in-game hour | B14 states no unit |
| 12 | Immersion: this framework listens to `Water.Entered` with `isFreezing` and calls `applyImmersion`, so B14 needs no call | B14 has no caller yet |
| 13 | A time skip that is not a group sleep makes the meters catch up for the skipped hours | The integration table says "catch up during a skip" |
| 14 | Tier effects use Additive modifiers on the multiplier attributes | The project uses only that operation so far |
| 15 | The meters also do not tick while the player is Arriving or Dead (the spec freezes them only while Restrained, Doc B02 4.5) | A dead player must not keep draining health, and Arriving is a short frozen, immune state |
| 16 | `resetsOnRespawn` on the definition | `applyRespawnState` picked Hunger and Thirst by `sleepRule == Cost`, so a change to the sleep rule would silently change what a respawn does |
| 17 | `restoreFromSnapshot` returns true, with a warning, when the meter data is missing | A false result fails the whole character load. Nothing is lost: `getSnapshotForSave` returns false while there are no meters, so Save keeps the previous record |
| 18 | `OnRep_meters` reads a meter the client has not seen before as tier 0 | The first replication raised no `TierChanged` for a player who arrives in a debuff tier |
| 19 | A floor of 0.1 under the two stamina multipliers (`UAS_CoreVitals::clampStaminaMultiplier`, used by `MMC_StaminaDelta` and `MMC_StaminaCost`), edits to three existing files (Step 11.6) | Nothing clamps the two attributes and several tier effects add to them, so a tuning pass could make a regeneration negative or a cost a gain. Found in the review of version 1.1 |

## Appendix B: Open items for the designer

* All numbers (decay rates, thresholds, drain rates, source rates, cap, wash rates, effect deltas, immersion bump, blood threshold and chance) are placeholders.
* Hunger and Thirst tier 3 keep the regeneration penalty of tier 2 and cost health. Whether they should also slow walking is a row in Doc R07's table, not code.
* The meaning of the Illness "stamina penalty" at tier 1 is taken as a lower stamina regeneration. Confirm, or give it a drain increase instead (change the delta in `UGE_SurvivalIllness1`).
* The "low-light vision penalty" of Illness tier 2 is only a tag (`Survival.Tier.Debuff.Illness.Tier2`). The effect that reads it belongs to Camera or lighting.
* If a player is in water when they die, no `Water.Exited` arrives. `applyRespawnState` clears the stored water, so Doc B02 must call it.
* `applyRespawnState` has no test until Doc B02 exists. The first time B02 calls it, check that Hunger and Thirst return to `RespawnMeterPercent`, that Fatigue and Illness do not change, and that `resetsOnRespawn` is on in `DA_Survival_Hunger` and `DA_Survival_Thirst` (12.1). If it is left off, a respawned player is still starving.
* The floor of 0.1 under the stamina multipliers is a safety guard, not a balance number. 0 would freeze regeneration for a player at zero stamina; 0.1 leaves a slow trickle. Confirm the value, or make it data of the Stats definition if you prefer.
