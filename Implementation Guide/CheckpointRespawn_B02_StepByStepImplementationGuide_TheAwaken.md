# TheAwaken — Doc B02 Step-by-Step Implementation Guide
## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `DeathBagActor` | Has a `UAwakenNetRestComponent`: it sleeps at rest (new BeginPlay) and `wakeAndMove` wakes it when resettled. `DeathBagSubsystem` calls `wakeAndMove`. | D2, FIX-4 |
| `UDA_CheckpointRules` | New: `bagRestMode`, `bagLowRateHz`, `bagCullDistanceCm` (0 = engine default). | D2, D3 |
| `resetForNewCharacter` | Called by Game Flow before a new character spawns. | K5 |
| `CheckpointSpec.cpp` | Expects the "is Friendly inside dungeon" error once. | SIM-CHK-001 |
| CP9.6, `IBPI_AwayDeathResolver`, `UStubAwayDeathResolver` | The CP9.6 calls are made, by B20. `captureHeldLifeState` runs at every leave, `restoreHeldLifeState` or `resolveReturnedPlayer` at the return inside the hold. B20's `USessionHeldLifeBook` is the registered resolver, so the stub is only used where no `USessionSubsystem` exists. B02 code did not change. `detachHeldBag` still answers false, which is the contract's fallback: a pawn that bled out while away drops its bag on the return, from the restored inventory, at the stored death spot. Tests: `Awaken.Checkpoint.Away (K34)` (5 cases). | K34 |
| `UDA_CheckpointRules::bagCullDistanceCm` | Default 8000 (80 m) instead of 0 (engine 150 m). | D3 |

---


> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** Start Again is **removed from the game's menus** (designer: "it is unneeded"). `UCheckpointSubsystem::resetForNewCharacter` **stays**: Doc R13 (a character given by the system), B05 and B20 (a host handover or a removed player given a fresh character) still need it. Only the **caller in the UI** is gone, so the "Start Again" wording below describes a path nobody calls from a menu any more (dormant, see Doc B20 Step 19). No code in this guide changes. B17's Downed rule now reads: when a player is Downed, only the Settings page of the tablet may stay open.
## Checkpoint & Respawn Framework (death branching, Downed and revive, Enemy and Friendly checkpoints, the arrival wait, Restrained and escape, the death bag)

Prepared for Yasir · Target: Unreal Engine 5.8 · C++ core with a thin layer of Blueprints
Companion to: *TheAwaken_DocB02_CheckpointRespawnFramework_ImplementationSpec* (the spec wins on any conflict). Same format, task-id style and rules as the R01, R05, B07, R02 and B01 guides, and, like the B01 guide, written against the **real project as it is today** (module `TheAwaken`, macro `THEAWAKEN_API`, the existing Checkpoint shells, and the real classes of the frameworks already built). Section 0.4 lists every outside name it calls.

---

## How to use this guide

1. Work top to bottom. Each section ends with **Verify** and **Handoff**. Do not start a section until the previous one compiles and its checks pass.
2. Task ids read `CP5.3` = Checkpoint Section 5, task 3. Each task cites the B02 clause (or related doc) it implements.
3. **Honesty note:** the code was written against UE 5.8 and the class and function names in the project on 2026-11-27, but **was not compiled**. Expect a few small API or include fixes; fix the first compiler error of a section before moving on.
4. Everything marked **PROPOSED** is built as written but kept easy to change: every number lives in data (Doc00 §2.7).
5. **Header additions** blocks show only new lines; the earlier code stays.
6. Build with `-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity` while Rider is open (status file). Every dev-command and debug-view file wraps its anonymous namespace in a file-named namespace (unity-build rule).

**What this framework is, in seven sentences.** When a player's health is depleted, single-player reloads the last save, and co-op (any hosted session) first puts the player **Downed**: immune, unable to move, bleeding out on a real-time timer, revivable by a teammate's hold. When the bleed-out ends (or at once when nobody else is in the session), the death is **classified**: killed by an enemy, or anywhere inside a dungeon, is an Enemy death; everything else, other players included, is a Friendly death. The player's **bag** (their whole Personal Inventory, worn gear and hotbar snapshot) is left at the death spot as a persistent world object that only the owner can pick up. The player is moved to the nearest checkpoint of the matching type in the same level context and waits there, frozen and immune, in **Arriving** until the ground is ready, with a fallback ladder (nearest Save Point, then the game start) when it never is. At an Enemy checkpoint the player is then **Restrained** (guards appear if the base is clear) and breaks free with a 3-second escape hold. Health, hunger and thirst come back to at least half, stamina full, timed effects gone. Nothing of this is ever saved except the bags.

---

## 0.1 Code style reminder (Doc02 §20, designer-confirmed)

| Rule | Right | Wrong |
| --- | --- | --- |
| Variables, params, members, functions | `bleedOutEndSeconds`, `resolveRespawn()` | `BleedOutEnd`, `ResolveRespawn()` |
| Booleans: no `b` prefix | `isGameStartCheckpoint`, `isUnderwater` | `bIsGameStartCheckpoint` |
| Enum / struct / interface / delegate / tag | `E_CheckpointType`, `FS_DeathResolutionResult`, `UBPI_CheckpointGuardService` + `IBPI_CheckpointGuardService`, `FD_LifeStateChanged`, `T_Checkpoint_PlayerDowned` | anything else |
| Components and data assets | `UDownedComponent`, `UDA_CheckpointVibeDefinition` | — |
| Keyword spacing and braces | `if(x){` … `}else{` … closing `}` alone on its line, braces always | `if (x) {`, `} else {` |
| Indent | 4 spaces | tabs |

Names Unreal forces on us that are new here (Doc02 §20.5): `GetLifetimeReplicatedProps` (its parameter must stay `OutLifetimeProps`), `OnRep_lifeState`, `RestartPlayerAtTransform`, `GetOwningController`, `FTableRowBase`, and the `Parameters` of `RunTest` (the test macro declares it). Overridden engine functions keep their names; their parameters are written camelCase like the real code (`endPlayReason`, `collection`).

> The two dynamic delegates sit in the `S_` file, not in `04Delegates` (Doc02 20.3): UHT reads only headers that hold a `USTRUCT` / `UCLASS`, the same fix R01, R05, B07 and R02 used.

> The spec writes `OnCharacterDeath`, `S_DeathResolutionResult`, `bIsGameStartCheckpoint`, `RequestReloadLastSave`. In code: `onCharacterDeath`, `FS_DeathResolutionResult`, `isGameStartCheckpoint`, and B06's real `UGameFlowSubsystem::requestReloadCurrentSlot` (B02 amendment A102 ST-22).

---

## 0.2 Decisions this guide makes where the spec is silent

Each is small and easy to reverse; all are repeated in Appendix C. **Confirm or override any of them.**

| # | Open point | Choice in this guide | Why |
| --- | --- | --- | --- |
| CD1 | Where `E_PlayerLifeState` lives. Today it is a TEMPORARY replicated field on `AAwakenPlayerState` that seven frameworks read through `getLifeState()` | A B02 component on the PlayerState, `UPlayerLifeComponent`, owns it (replicated, `COND_None`, §11). `AAwakenPlayerState::getLifeState/setLifeState` stay and forward to it, so no reader changes | B02 owns the enum; the readers keep working; the component also fits the R01 test PlayerState |
| CD2 | Who may change the life state | Only `UPlayerLifeComponent::setLifeState`, called by B02 code. It also owns `Player.State.Incapacitated` (counted loose tag, the way R17 adds it) and the movement freeze | One writer, so a scene lock and a Downed state never fight over the tag |
| CD3 | "Single-player" (3.1, S2-F05: a game played offline) | `USessionSubsystem::isCoopSession()` false = single-player | B20 already answers this for the pause rule |
| CD4 | "A lone connected player" (3.5) | No other PlayerState in the GameState **and** no B20 slot in the state `Away`. Then lethal damage goes straight to death | The spec's own definition |
| CD5 | Where the classification facts come from | Combat's `Combat.HPDepleted` carries the lethal instigator (already attributed by R03 inside its window, S5-F15). `UCombatServices::isEnemy(instigator)` decides Enemy; a death location inside a dungeon region decides Enemy regardless | 3.2 proposed mechanism: by instigator, not damage type |
| CD6 | The checkpoint records of 3.6 ("a list the editor builds") | `UDA_CheckpointList`, one per map, filled by an editor function (`Awaken.Checkpoint.BuildList` in the editor) from the placed `ACheckpointActor`s. At run time the records come from the list; a loaded `ACheckpointActor` also registers itself, so a map without a list still works | The host knows every checkpoint without loading it (3.6) |
| CD7 | `LevelContext` and dungeons (4.2 PROPOSED, now confirmed) | `FName dungeonId` on the checkpoint (`None` = main world). `DT_DungeonDefinition` rows hold `dungeonId`, the sublevel (soft), and **region boxes**; "inside a dungeon" = inside one of its boxes | 4.2: "the test is a region from the dungeon table (data), not whether a separate level is loaded" |
| CD8 | The respawn itself: teleport or new pawn | A **new pawn** through `AGameModeBase::RestartPlayerAtTransform` (B19's `AAwakenCharacter::bindAbilitySystem` already expects "every respawn"). The dead body lingers `deadBodyLingerSeconds` then goes. Without a controller (tests, a kept pawn) the existing pawn is teleported | Clean component state on the new body (carry, crafting, holds); the ragdoll of R07 stays as the corpse |
| CD9 | "The ground there is ready" (Arriving, 3.6) | Checked every `arrivalCheckInterval` with B06's `FGameFlowSafeSpot::isUsable` at the destination (it fails until the ground streams in). The new pawn's controller is the World Partition streaming source, so no extra source component is needed | One definition of a usable spot for bags, respawns and saves (Doc R13 3.11) |
| CD10 | The arrival ladder (3.6) | Rung 0 the checkpoint (or the game start when no checkpoint exists, 3.4), rung 1 the nearest loaded `ASavePoint` (`findUsableAround`), rung 2 the game start, then **released free** with `releaseImmuneSeconds` of immunity and an error. Each rung gets `arrivalWaitSeconds` | Exactly the order of 3.6; nobody is frozen without an exit |
| CD11 | An underwater checkpoint is exempt from the over-water rule (3.2, 3.6), but B06's `isUsable` has no flag for that | An underwater checkpoint skips only `isUsable`'s water rule: every tick of the wait it needs the seabed under it (a ground trace) and a free capsule (no piece overlapping), exactly like other spots wait for their ground | 3.6: "It still needs the piece-overlap and ground test"; B06's function is not ours to change, so a handoff asks B06 for a flag |
| CD12 | "Each is Restrained at the nearest free spot around the checkpoint" (S2-F18) | Every player tied at, or arriving at, the same Enemy checkpoint takes the next spot of a ring of radius `restrainSpacing` around the escape post (6 per ring, next ring further out), facing it. Simultaneous deaths count, because arriving players are counted too | B06's spot search ignores pawns (decision D9), so it cannot space players |
| CD13 | What the escape hold is held on (4.5) | The **checkpoint actor** implements B18's `IBPI_Interactable` + B11's `IBPI_InteractableHoldToActivate` with `Interaction.Escape`; only a player Restrained at that checkpoint sees it; the hold lasts the vibe's `escapeHoldSeconds` (3). The player is placed facing it, inside B18's range | B18 traces objects, never the player's own body; Interaction.Escape is already exempt from the Incapacitated block (B18 3.5) |
| CD14 | What the revive hold is held on (3.5) | The **Downed character**: `AAwakenCharacter` implements the two interfaces and forwards to `UDownedComponent` (B19 patch). Tag `Interaction.Revive`, lock None (a second reviver finds the player already up) | B11's hold pattern, as the spec says |
| CD15 | The same-frame order of 3.5 (bleed-out beats a revive in the same step) | The revive's `canActivate` and `onActivationComplete` both refuse when the server time has reached the bleed-out end | No race: the bleed-out wins by rule |
| CD16 | A Downed pawn whose player left (3.5, B20 keeps the pawn) has no PlayerState, so no inventory and no health | `UDownedComponent` keeps running. At a bleed-out B02 asks B20, through a new seam `IBPI_AwayDeathResolver::detachHeldBag`, to move the **held** bag to the death spot at once (S2-F07), then stores the outcome. A revive is stored the same way. On the return B20 calls `UCheckpointSubsystem::resolveReturnedPlayer`, which runs only the arrival (or applies the revive). Until B20 implements the seam the stub refuses, and the bag is detached on the return | S2-F07: "death resolves then, using the held state: DetachBag runs on the held inventory, the bag lies at the death spot" |
| CD17 | A guard request (4.1) — Docs B12 and R14 are empty files today | A seam `IBPI_CheckpointGuardService` (`isZoneClear(zoneId)`, `requestGuards(…)`) with a stub that answers "clear" and spawns nothing. The count is `UDifficultyProfile::guardCount` (B13) | Doc00 §4.2: no hard dependency on a framework that is not built |
| CD18 | The registry of bags (3.6: "a persistent registry keyed by owner") | `UDeathBagSubsystem` (world subsystem, host) holds `FS_BagInfo` records (R01's struct) and their loaded views `ADeathBagActor`. A game-instance object `UCheckpointServices` is the real `IBPI_BagActorService` (R01 seam), `IBPI_SaveBagProvider` (R13) and `IBPI_PlayerStateQuery` (R01), and forwards to the current world | R01 and R13 already call these interfaces; the stubs go away |
| CD19 | Save gates (Doc R13's `IBPI_SaveGateSource`: "B02: Downed / Restrained / Bagless") | `UCheckpointServices` is a gate source: Downed, Restrained, Arriving or Dead → `Interaction.FailReason.NotAllowedInState`; Bagless → `Interaction.FailReason.Bagless`. Those players keep their previous Character file | Index A85 (a Bagless player cannot save), R13 3.3 |
| CD20 | RespawnHealthPercent / RespawnMeterPercent are minimums ("never lowered", S2-F16) but B03's `applyRespawnState` sets the meters to the percent | A one-line patch to B03: `max(current, percent)` | The spec rule; B03 implemented the earlier wording |
| CD21 | The rules' numbers (3.2 "data on a data asset of this framework") | `UDA_CheckpointRules` (one asset, pointed at by `UCheckpointSettings`). Its run-time data check enforces 0 < percent ≤ 100 (S2-F16) and bleed-out < away hold (S2-F07) | One place for every number |
| CD22 | Messages (§9, A89) | `PlayerDowned`, `PlayerRevived`, `PlayerRestrained`, `EscapeCompleted`: raised on every machine from the replicated life state (OnRep + the host). `RespawnResolved`, `DeathBagSpawned`, `VibeSequenceStarted`: on the host, then on the owner through one client RPC each | A89 delivery column |
| CD23 | The faint owner-only bag marker (Doc B17) | Not drawn here: `ADeathBagActor::isOwnedByLocalPlayer()` and the message are what B17 needs | B17 owns the HUD |
| CD24 | Closing what the dying player was doing | On Downed and on death: `UCarryComponent::interruptCarry` (`Carry.InterruptCause.Downed` / `.Death`) and `UBFL_Crafting::closeSession` (`Downed` / `Died`), the two one-line calls B07 and R02 asked of B02. Holds end by themselves (B18 reads the Incapacitated tag) | The handoffs in the status file |
| CD25 | Who removes the game-start fallback TODO in B06 (`TODO_B02`) | `UCheckpointSubsystem::getGameStartTransform(controller)`; a short B06 patch uses it | 4.1 `FindGameStartCheckpoint` |
| CD26 | §12 case 2: "health at DownedRevivePercent if they were Downed" after a load or a handover, with "no new field … added to any save file" | B02 offers `getHealthForCapture`; R13 / B20 pass the captured HP through it | The capture belongs to R13 / B20; B02 owns only the number |
| CD27 | "Released free, immune for a short data time" (3.6) | The immunity uses `Player.State.Incapacitated` for `releaseImmuneSeconds` (5 s), which also blocks abilities and interactions for those seconds. R03 has no damage-only immunity tag yet (Dodge invulnerability covers attacks only) | An error path only; a dedicated immunity tag is an R03 handoff |

---

## 0.3 Section map

```
CP0 scaffolding ─ CP1 types/tags/interfaces/stubs ─ CP2 rules, vibes, checkpoints, dungeons, the checkpoint list
CP3 the checkpoint subsystem: registry, nearest, classify (pure + world)
CP4 the life state component and the services (seams, save gate) ─ CP5 Downed and revive
CP6 death: the branch, the bag, the respawn, Arriving and its ladder ─ CP7 Restrained and the escape
CP8 the death bag: registry, actor, pick-up, settling ─ CP9 save, away players, B20 returns
CP10 dev tools, debug view, tests, acceptance
```

## 0.4 What this guide uses from the project (checked 2026-11-27)

| Piece | Used for |
| --- | --- |
| **B19** `AAwakenPlayerState` (`getLifeState`, `setLifeState`, `vitalsRegen`, `IBPI_SavePlayerSubject::getPlayerIdentity`), `AAwakenCharacter` (`downed` = TEMPORARY `UDownedComponent`), `AAwakenGameMode` (`AGameModeBase::RestartPlayerAtTransform`, `FindPlayerStart`) | life state, revive target, respawn |
| **R03** `T_Combat_HPDepleted` + `FS_HPDepletedMessage` (`victim`, `instigator`, `damageTypeTag`), `T_Combat_Death` + `FS_DeathMessage`, `UCombatLibrary::confirmDeath`, `UCombatLibrary::findCombat`, `UCombatComponent::resetLifeState`, `UCombatServices::isEnemy`, `UCombatLibrary::isPlayerActor` | the entry and the classification |
| **R04** `T_Player_State_Incapacitated` (AbilityAction tags), `UTimedEffectLibrary::clearTimedEffects` | immunity and lock-out; respawn state |
| **R08** `UStatsLibrary` (`modifyHP`, `setStamina`, `getVitals`), `UAS_CoreVitals` (`getCurrentHP`, `getMaxHP`, `getMaxStamina`) | HP 0 → 1, revive and respawn health, full stamina |
| **B03** `USurvivalMeterComponent::applyRespawnState` | hunger, thirst, blood |
| **B13** `UDifficultySubsystem` (`get`, `canPlayerDie`, `getProfile`), `UDifficultyProfile::guardCount` | Peaceful, guard count |
| **R01** `UBFL_InventoryBag` (`hasBag`, `detachBag`, `reattachBag`, `discardBaglessItems`), `FS_BagInfo`, `FS_BagContents`, `FS_BagDetachResult`, `IBPI_BagActorService`, `IBPI_PlayerStateQuery`, `UInventoryServices` (`registerSeam`, `getSeam`), `UPlayerInventoryComponent` (`findFor`, `getCharacterId`), `FInventoryTestFixture`, `AInventoryTestPlayerState`, `AInventoryTestCharacter`, `UStubBagActorService`, `UStubPlayerStateQuery` | the bag, the seams, tests |
| **B07** `UCarryComponent::findFor` / `interruptCarry`, `T_Carry_InterruptCause_Downed` / `_Death` / `_Restrained` | CD24 |
| **R02** `UBFL_Crafting::closeSession`, `E_CraftingCloseReason::Downed` / `Died` | CD24 |
| **R13** `USaveSubsystem` (`setBagProvider`, `registerGateSource`), `IBPI_SaveBagProvider`, `IBPI_SaveGateSource`, `FS_BagRecord`, `UAwakenSaveSettings::awayHoldSeconds`, `ASavePoint` | bags in the save, gates, the ladder |
| **B06** `UGameFlowSubsystem::requestReloadCurrentSlot`, `FGameFlowSafeSpot` (`isUsable`, `findUsableAround`, `pickNearest`, `resolve`), `FS_GameFlowSpotCandidate`, `FS_GameFlowSpotResult` | single-player death; the usable-spot rule |
| **B20** `USessionSubsystem` (`isCoopSession`, `getConnectedPlayers`), `FS_PlayerSlot`, `E_SlotState::Away` | CD3, CD4 |
| **R17** `UCinematicSubsystem::playScene`, `T_Cinematic_Source_Checkpoint` | the vibe scene |
| **B18 / B11** `IBPI_Interactable`, `IBPI_InteractableHoldToActivate`, `E_InteractionKind`, `E_InteractionLockPolicy`, `FS_InteractionPrompt`, `FS_InteractionNoise`, `T_Interaction_Revive`, `T_Interaction_Escape`, `T_Interaction_FailReason_NotAllowedInState` / `_Bagless` / `_OutOfRange` | revive, escape, bag pick-up |
| **GameplayMessageRouter** `UGameplayMessageSubsystem` (`RegisterListener`, `UnregisterListener`, `BroadcastMessage`, `HasInstance`) | messages. Never call `HasInstance` without a world (the integration crash) |

## 0.5 What already exists

```
Public/CheckpointRespawnFramework/
    00Enums/E_CheckpointRespawnFramework.h   (E_PlayerLifeState, marked TEMPORARY: becomes B02's own)
    01Structs/S_CheckpointRespawnFramework.h (empty)
    02Tags/T_CheckpointRespawnFramework.h    (empty)
    CheckpointActor.h  CheckpointSubsystem.h  DA_CheckpointVibeDefinition.h  DeathBagActor.h   (empty)
    DownedComponent.h                        (TEMPORARY shell, created by AAwakenCharacter as `downed`)
Private/CheckpointRespawnFramework/
    02Tags/T_CheckpointRespawnFramework.cpp, CheckpointActor.cpp, CheckpointSubsystem.cpp, DeathBagActor.cpp   (empty)
    DownedComponent.cpp                      (TEMPORARY)
```

Readers already waiting for B02 (they need no change): Stats `VitalsRegenComponent`, Survival `SurvivalMeterComponent` (frozen while Restrained / Arriving / Dead), Dialogue, Area Trigger Volume, Session (keeps a Downed pawn), Combat (`isTargetProtected` refuses a target with the Incapacitated tag), Interaction (cancels holds on the tag), Equipment (re-equip "in the slots it occupied").

---

# SECTION 0 — Scaffolding

**Goal:** an empty framework that compiles, logs, and has its settings object.
**Spec:** Doc02 §14, §20.3; Doc B22 3.6 (`LogAwakenCheckpoint`).
**Depends on:** nothing new. All modules are already in `TheAwaken.Build.cs`.

### Files

```
Public/CheckpointRespawnFramework/CheckpointLog.h          Private/CheckpointRespawnFramework/CheckpointLog.cpp
Public/CheckpointRespawnFramework/UCheckpointSettings.h    Private/CheckpointRespawnFramework/UCheckpointSettings.cpp
Public/CheckpointRespawnFramework/03Interfaces/            (new folder)
Private/CheckpointRespawnFramework/Stubs/ DevTools/ Tests/ (new folders)
```

### CP0.1 — Log category

`Public/CheckpointRespawnFramework/CheckpointLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenCheckpoint.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCheckpoint, Log, All);

#define CHECKPOINT_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenCheckpoint, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

`Private/CheckpointRespawnFramework/CheckpointLog.cpp`

```cpp
#include "CheckpointRespawnFramework/CheckpointLog.h"

DEFINE_LOG_CATEGORY(LogAwakenCheckpoint);
```

### CP0.2 — Project settings (pointers to the data)

`Public/CheckpointRespawnFramework/UCheckpointSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UCheckpointSettings.generated.h"

class UDA_CheckpointRules;
class UDA_CheckpointList;
class UDataTable;

// Project Settings -> Game -> Awaken Checkpoint. Only pointers: every number is on UDA_CheckpointRules (CD21).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Checkpoint"))
class THEAWAKEN_API UCheckpointSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UCheckpointSettings();

    static const UCheckpointSettings* get(){
        return GetDefault<UCheckpointSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDA_CheckpointRules> rules;
    // DT_DungeonDefinition (4.2, CD7). Row struct FS_DungeonDefinitionRow.
    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDataTable> dungeonTable;
    // One list per map (CD6). The subsystem picks the one whose map matches the running world.
    UPROPERTY(Config, EditAnywhere, Category = "Data") TArray<TSoftObjectPtr<UDA_CheckpointList>> checkpointLists;
};
```

`Private/CheckpointRespawnFramework/UCheckpointSettings.cpp`

```cpp
#include "CheckpointRespawnFramework/UCheckpointSettings.h"

UCheckpointSettings::UCheckpointSettings(){
    CategoryName = TEXT("Game");
}
```

### Verify
Clean build. *Project Settings → Game → Awaken Checkpoint* exists.

### Handoff
Nothing exported yet.

---

# SECTION 1 — Types, Tags, Messages, Interfaces, Stubs

**Goal:** every shared type of B02 in one place, plus the two outgoing seams of CD16 and CD17 and their stubs.
**Spec:** B02 §5, §6, §7, §9; Doc02 §2, §20.2, 19.2; Tag Registry "Checkpoint.*".
**Depends on:** Section 0.

### CP1.1 — Enums (B02 §5)

Replace the whole file `Public/CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h`. `E_PlayerLifeState` keeps its values and order (seven frameworks and the saved-nothing rule depend on it); only the TEMPORARY comment goes.

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_CheckpointRespawnFramework.generated.h"

// B02 §5. Owned by Doc B02 (CD1). Small, closed, ordinal. Never saved (§12).
UENUM(BlueprintType)
enum class E_PlayerLifeState : uint8{
    Healthy,
    Downed,       // co-op only (3.5)
    Restrained,   // after an Enemy-checkpoint respawn (4.5)
    Arriving,     // the short wait after a respawn teleport (3.6, S2-F09)
    Dead          // between the confirmed death and the respawn
};

// B02 §5. A static property of each checkpoint, and the result of ClassifyDeath.
UENUM(BlueprintType)
enum class E_CheckpointType : uint8{
    Enemy,
    Friendly
};

// Guide addition (CD10): which rung of the arrival ladder the player ended on.
UENUM(BlueprintType)
enum class E_ArrivalRung : uint8{
    Checkpoint,
    SavePoint,
    GameStart,
    Released      // no rung became ready: released free, immune for a moment, error logged (3.6)
};
```

### CP1.2 — Structs, messages, delegates (B02 §7, §9)

`Public/CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "S_CheckpointRespawnFramework.generated.h"

class APlayerState;
class UDA_CheckpointVibeDefinition;

// Declared here (UHT reads only headers with a USTRUCT / UCLASS).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FD_LifeStateChanged, E_PlayerLifeState, previousState, E_PlayerLifeState, newState);

// DT_DungeonDefinition (4.2, CD7): one row per dungeon. The row name is not used: dungeonId is the id.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DungeonDefinitionRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName dungeonId;
    // The streamed area. Not used to decide "inside" (4.2): the region boxes do that.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UWorld> sublevel;
    // World-space boxes that make up the dungeon (Index A102, ST-14: a region, not a loaded level).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FBox> regionBoxes;
    // Doc B12 3.19: some dungeons respawn their enemies. Read by B12; recorded here because the row is shared.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool respawnsEnemies = true;
};

// One checkpoint as data (3.6). Built by the editor into UDA_CheckpointList, or from a loaded actor.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CheckpointRecord{
    GENERATED_BODY()

    // Doc02 19.3 kind 1: designer-placed, editor-assigned.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGuid checkpointId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FTransform transform;
    // None = the main world; otherwise a dungeonId of DT_DungeonDefinition (CD7).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName dungeonId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UDA_CheckpointVibeDefinition> vibe;
    // A main-world Enemy checkpoint: its enemy zone (Doc B12 3.19).
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName zoneId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool isGameStartCheckpoint = false;
    // The tie-break of 3.4: the earliest placed (the lowest number) wins.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 placementOrder = 0;
};

// B02 §7. A point-in-time answer.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathResolutionResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isSinglePlayerReload = false;
    UPROPERTY(BlueprintReadOnly) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    // Invalid when no checkpoint of the type exists (the ladder of 3.4 then starts at the game start).
    UPROPERTY(BlueprintReadOnly) FGuid targetCheckpointId;
    UPROPERTY(BlueprintReadOnly) bool spawnDeathBag = false;
    UPROPERTY(BlueprintReadOnly) FVector deathLocation = FVector::ZeroVector;
    // Guide additions: the level context of the death, and where the player finally arrived.
    UPROPERTY(BlueprintReadOnly) FName dungeonId;
    UPROPERTY(BlueprintReadOnly) E_ArrivalRung arrivalRung = E_ArrivalRung::Checkpoint;
    UPROPERTY(BlueprintReadOnly) FVector respawnLocation = FVector::ZeroVector;
};

// B02 §7 S_DownedState, as a query result (the replicated truth is on UDownedComponent).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DownedState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool isDowned = false;
    UPROPERTY(BlueprintReadOnly) float bleedOutTimeRemaining = 0.0f;
    UPROPERTY(BlueprintReadOnly) float downedRevivePercent = 0.0f;
};

// CD16: a death of a pawn whose player was away, waiting for the player's return (held by Doc B20).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PendingAwayDeath{
    GENERATED_BODY()

    // IBPI_SavePlayerSubject::getPlayerIdentity of the player who left.
    UPROPERTY(BlueprintReadWrite) FString playerIdentity;
    UPROPERTY(BlueprintReadWrite) FVector deathLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(BlueprintReadWrite) FName dungeonId;
    // True = a teammate revived the pawn instead (no death).
    UPROPERTY(BlueprintReadWrite) bool wasRevived = false;
    // True = the bag already lies at the death spot (S2-F07); the return only runs the arrival.
    UPROPERTY(BlueprintReadWrite) bool bagDetached = false;
};

// ---- Gameplay Message payloads (§9). Delivery per CD22. ----

// Checkpoint.PlayerDowned, .PlayerRevived, .PlayerRestrained, .EscapeCompleted.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CheckpointLifeMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> pawn = nullptr;
    // PlayerRevived: the reviver. Otherwise empty.
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> otherActor = nullptr;
    // PlayerRestrained: the checkpoint.
    UPROPERTY(BlueprintReadOnly) FGuid checkpointId;
};

// Checkpoint.RespawnResolved.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RespawnResolvedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) FS_DeathResolutionResult result;
};

// Checkpoint.VibeSequenceStarted.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_VibeSequenceMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APlayerState> player = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag vibeTag;
};

// Checkpoint.DeathBagSpawned (the spec's "PieceLocation, ContainerID" = the bag's place and id).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathBagSpawnedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid bagId;
    UPROPERTY(BlueprintReadOnly) FGuid ownerCharacterId;
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};
```

### CP1.3 — Tags (B02 §6, §9; Tag Registry)

`Public/CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Messages (§9) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_RespawnResolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_VibeSequenceStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_DeathBagSpawned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerRestrained);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_EscapeCompleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerDowned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerRevived);

// ---- Checkpoint.Vibe.* (§6). More leaves are content (DefaultGameplayTags.ini). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_Underwater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_EnemyBase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_Cave);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_MonsterNest);

// ---- Guide additions (Appendix B, PROPOSED) ----
// The source tag of the HP changes this framework makes (Downed 0 -> 1, revive, respawn): Doc R08 sourceTag.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Downed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Revive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Respawn);
// Refusals of the three holds.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotDowned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_BleedOutEnded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotRestrainedHere);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotOwner);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_SleepSkip);
```

`Private/CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.cpp`

```cpp
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_RespawnResolved, "Checkpoint.RespawnResolved");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_VibeSequenceStarted, "Checkpoint.VibeSequenceStarted");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_DeathBagSpawned, "Checkpoint.DeathBagSpawned");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_PlayerRestrained, "Checkpoint.PlayerRestrained");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_EscapeCompleted, "Checkpoint.EscapeCompleted");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_PlayerDowned, "Checkpoint.PlayerDowned");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_PlayerRevived, "Checkpoint.PlayerRevived");

UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Vibe_Underwater, "Checkpoint.Vibe.Underwater");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Vibe_EnemyBase, "Checkpoint.Vibe.EnemyBase");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Vibe_Cave, "Checkpoint.Vibe.Cave");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Vibe_MonsterNest, "Checkpoint.Vibe.MonsterNest");

UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Source_Downed, "Checkpoint.Source.Downed");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Source_Revive, "Checkpoint.Source.Revive");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_Source_Respawn, "Checkpoint.Source.Respawn");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_FailReason_NotDowned, "Checkpoint.FailReason.NotDowned");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_FailReason_BleedOutEnded, "Checkpoint.FailReason.BleedOutEnded");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_FailReason_NotRestrainedHere, "Checkpoint.FailReason.NotRestrainedHere");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_FailReason_NotOwner, "Checkpoint.FailReason.NotOwner");
UE_DEFINE_GAMEPLAY_TAG(T_Checkpoint_FailReason_SleepSkip, "Checkpoint.FailReason.SleepSkip");
```

> **Included, not redefined:** `Interaction.Revive` and `Interaction.Escape` (B11's file already declares them with B02 comments), `Player.State.Incapacitated` (R04's file), `Interaction.FailReason.*` (B18), `Carry.InterruptCause.*` (B07), `Cinematic.Source.Checkpoint` (R17). The scene tags `Cinematic.Scene.*` that vibes reference are R17 content.

### CP1.4 — The two outgoing seams (CD16, CD17)

`Public/CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_CheckpointGuardService.generated.h"

class APlayerState;

UINTERFACE(BlueprintType)
class UBPI_CheckpointGuardService : public UInterface{
    GENERATED_BODY()
};

// CD17: Docs B12 (zone records, 3.19/3.23) and R14 (RequestGuards, 3.3) answer this. Registered in R01's seam registry.
class THEAWAKEN_API IBPI_CheckpointGuardService{
    GENERATED_BODY()

public:
    // Query. Is this enemy zone currently clear? Read from the zone record, never from a loaded actor (3.6).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) bool isZoneClear(FName zoneId);
    // Command, host. Doc R14 RequestGuards(Checkpoint, Player): `count` guards of the zone's own types, a few metres from the
    // player, in sight. Returns how many really spawned (0 is valid: the player respawns without guards, S2-F25).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) int32 requestGuards(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation);
};
```

`Public/CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "BPI_AwayDeathResolver.generated.h"

UINTERFACE(BlueprintType)
class UBPI_AwayDeathResolver : public UInterface{
    GENERATED_BODY()
};

// CD16: Doc B20 answers this. A Downed pawn of a player who left keeps bleeding out (3.5); its outcome is stored with the
// player's held state, and B20 hands it back through UCheckpointSubsystem::resolveReturnedPlayer when the player returns.
class THEAWAKEN_API IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    // Command, host. The outcome of the kept pawn (bled out, or revived). B20 stores it with the held state.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) void storeAwayOutcome(const FS_PendingAwayDeath& outcome);
    // Command, host. S2-F07: "DetachBag runs on the held inventory". B20 moves the held bag, worn gear and hotbar snapshot into a
    // bag record at `location` (through UDeathBagSubsystem::createBag / setBagContents) and marks the held state Bagless.
    // False when it could not (the bag then stays with the held state and is detached on the return).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) bool detachHeldBag(const FString& playerIdentity, FVector location);
};
```

### CP1.5 — Stubs

`Private/CheckpointRespawnFramework/Stubs/CheckpointStubs.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "CheckpointStubs.generated.h"

// TEMPORARY STUB — owners: Doc B12 (zones) and Doc R14 (guards). Every zone is clear; no guard ever spawns; requests are recorded.
UCLASS()
class UStubCheckpointGuardService : public UObject, public IBPI_CheckpointGuardService{
    GENERATED_BODY()

public:
    UPROPERTY() TSet<FName> zonesNotClear;
    UPROPERTY() int32 requestCount = 0;
    UPROPERTY() int32 lastRequestedCount = 0;

    virtual bool isZoneClear_Implementation(FName zoneId) override;
    virtual int32 requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation) override;
};

// TEMPORARY STUB — owner: Doc B20. Records the outcomes of kept pawns.
UCLASS()
class UStubAwayDeathResolver : public UObject, public IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    UPROPERTY() TArray<FS_PendingAwayDeath> outcomes;
    UPROPERTY() int32 detachRequests = 0;

    virtual void storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome) override;
    virtual bool detachHeldBag_Implementation(const FString& playerIdentity, FVector location) override;
};
```

`Private/CheckpointRespawnFramework/Stubs/CheckpointStubs.cpp`

```cpp
#include "CheckpointRespawnFramework/Stubs/CheckpointStubs.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"

bool UStubCheckpointGuardService::isZoneClear_Implementation(FName zoneId){
    return !zonesNotClear.Contains(zoneId);
}

int32 UStubCheckpointGuardService::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    requestCount++;
    lastRequestedCount = count;
    CHECKPOINT_LOG(Log, this, "Stub guards: %d requested for zone %s, none spawned (Doc R14 not built)", count, *zoneId.ToString());
    return 0;
}

bool UStubAwayDeathResolver::detachHeldBag_Implementation(const FString& playerIdentity, FVector location){
    detachRequests++;
    return false;   // no held inventory without B20: the bag is detached on the return instead
}

void UStubAwayDeathResolver::storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome){
    outcomes.Add(outcome);
    CHECKPOINT_LOG(Log, this, "Stub away outcome for %s: %s", *outcome.playerIdentity, outcome.wasRevived ? TEXT("revived") : TEXT("bled out"));
}
```

### Verify (Section 1)
Build clean. The tag editor lists `Checkpoint.PlayerDowned`, `Checkpoint.Vibe.Underwater`, `Checkpoint.FailReason.NotOwner`. Every framework that reads `E_PlayerLifeState` still compiles (same values, same order).

### Handoff
B12/R14 implement `IBPI_CheckpointGuardService`; B20 implements `IBPI_AwayDeathResolver` (Appendix C).

---

# SECTION 2 — Rules, Vibes, Checkpoints, Dungeons, the Checkpoint List

**Goal:** all B02 data: the rules asset (every number), the vibe definition, the placed checkpoint actor, the dungeon table, the per-map checkpoint list and the data checks.
**Spec:** B02 3.2 (numbers are data; S2-F16), 3.3, 3.4 (S2-F15: a main world needs a Friendly checkpoint), 3.5 (S2-F07: bleed-out shorter than the away hold), 3.6 (records), 4.2, 8.1; Doc02 19.3, 19.8.
**Depends on:** Section 1.

### Files

```
Public/CheckpointRespawnFramework/DA_CheckpointRules.h            Private/.../DA_CheckpointRules.cpp
Public/CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h   (exists, empty)
Public/CheckpointRespawnFramework/DA_CheckpointList.h               Private/.../DA_CheckpointList.cpp
Public/CheckpointRespawnFramework/CheckpointActor.h               (exists, empty)   Private/.../CheckpointActor.cpp
Public/CheckpointRespawnFramework/BFL_CheckpointValidation.h      Private/.../BFL_CheckpointValidation.cpp
```

### CP2.1 — `UDA_CheckpointRules` (CD21)

`Public/CheckpointRespawnFramework/DA_CheckpointRules.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_CheckpointRules.generated.h"

// Every number of Doc B02 (CD21). One asset, set in Project Settings -> Awaken Checkpoint. All values PROPOSED unless noted.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointRules : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("CheckpointRules"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), GetFName());
    }

    // Loaded from the settings; never null in a configured project. Logs an error once and returns the defaults otherwise.
    static const UDA_CheckpointRules* get();

    // ---- Downed (3.5) ----
    // Real time (S2-F06). Must be shorter than UAwakenSaveSettings::awayHoldSeconds (S2-F07).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "1", Units = "s")) float bleedOutSeconds = 60.0f;
    // Percent of max HP after a revive (3.5). A revive keeps this; the respawn percents do not apply.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "1", ClampMax = "100")) float downedRevivePercent = 30.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Downed", meta = (ClampMin = "0.1", Units = "s")) float reviveHoldSeconds = 5.0f;

    // ---- respawn (3.2, designer-approved names, A98; minimums, S2-F16) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", ClampMax = "100")) float respawnHealthPercent = 50.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", ClampMax = "100")) float respawnMeterPercent = 50.0f;
    // CD8: how long the dead body stays after the new pawn is spawned.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "0", Units = "s")) float deadBodyLingerSeconds = 5.0f;
    // CD12: distance between players Restrained at the same checkpoint.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Respawn", meta = (ClampMin = "30")) float restrainSpacing = 120.0f;

    // ---- Arriving (3.6) ----
    // ArrivalWaitSeconds: the limit per rung of the ladder.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "1", Units = "s")) float arrivalWaitSeconds = 20.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "0.05", Units = "s")) float arrivalCheckInterval = 0.25f;
    // After the last rung: released free and immune this long (3.6 "immune for a short data time").
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arriving", meta = (ClampMin = "0", Units = "s")) float releaseImmuneSeconds = 5.0f;

    // ---- the bag (3.6, 4.3, 10.2) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0.1", Units = "s")) float bagPickupHoldSeconds = 2.0f;
    // 10.2 S2-F04: a failed detach is retried on the next server steps up to this limit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0")) int32 bagDetachRetryLimit = 3;
    // 3.6: a bag whose ground went away settles; over water or lava it moves to valid ground within this radius.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bag", meta = (ClampMin = "0")) float bagResettleRadius = 500.0f;

    // The run-time data check (Doc02 19.8). Returns the errors; empty = valid.
    TArray<FString> validate() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};
```

`Private/CheckpointRespawnFramework/DA_CheckpointRules.cpp`

```cpp
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "SaveFramework/AwakenSaveSettings.h"
#include "Misc/DataValidation.h"
#include "UObject/StrongObjectPtr.h"

const UDA_CheckpointRules* UDA_CheckpointRules::get(){
    // Held strongly: a weak cache would be dropped at every garbage collection and reloaded (and test edits lost).
    static TStrongObjectPtr<UDA_CheckpointRules> cached;
    if(cached.IsValid()){
        return cached.Get();
    }
    UDA_CheckpointRules* loaded = UCheckpointSettings::get()->rules.LoadSynchronous();
    if(loaded == nullptr){
        static bool logged = false;
        if(!logged){
            logged = true;
            UE_LOG(LogAwakenCheckpoint, Error, TEXT("No DA_CheckpointRules set in Project Settings -> Awaken Checkpoint: using the class defaults"));
        }
        return GetDefault<UDA_CheckpointRules>();
    }
    cached.Reset(loaded);
    return loaded;
}

TArray<FString> UDA_CheckpointRules::validate() const{
    TArray<FString> errors;
    // S2-F16: 0 or less, or above 100, is refused.
    if(respawnHealthPercent <= 0.0f || respawnHealthPercent > 100.0f){
        errors.Add(TEXT("respawnHealthPercent must be above 0 and at most 100 (S2-F16)"));
    }
    if(respawnMeterPercent <= 0.0f || respawnMeterPercent > 100.0f){
        errors.Add(TEXT("respawnMeterPercent must be above 0 and at most 100 (S2-F16)"));
    }
    // S2-F07: the bleed-out always ends inside the away hold.
    const float awayHold = UAwakenSaveSettings::get()->awayHoldSeconds;
    if(bleedOutSeconds >= awayHold){
        errors.Add(FString::Printf(TEXT("bleedOutSeconds (%.0f) must be shorter than the away hold (%.0f) (S2-F07)"), bleedOutSeconds, awayHold));
    }
    return errors;
}

#if WITH_EDITOR
EDataValidationResult UDA_CheckpointRules::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);
    for(const FString& error : validate()){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *error)));
        result = EDataValidationResult::Invalid;
    }
    return result;
}
#endif
```

### CP2.2 — `UDA_CheckpointVibeDefinition` (B02 3.3, 8.1; round-4 amendment)

`Public/CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_CheckpointVibeDefinition.generated.h"

class UAnimMontage;

// B02 3.3 / 8.1: how a respawn at a checkpoint looks. A new flavour is a new asset, never new code.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointVibeDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe", meta = (Categories = "Checkpoint.Vibe")) FGameplayTag vibeTag;
    // Round-4 amendment: the intro is a Doc R17 scene, played with source Cinematic.Source.Checkpoint. Empty = no scene.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe", meta = (Categories = "Cinematic.Scene")) FGameplayTag sceneTag;
    // 8.1 SpawnTransformOverride: relative to the checkpoint (a burrow mesh of a monster nest). Identity = the checkpoint itself.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe") FTransform spawnOffset;
    // Enemy checkpoints only: the restraint pose and the escape animation (Doc R07 plays them).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained") TSoftObjectPtr<UAnimMontage> restrainPose;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained") TSoftObjectPtr<UAnimMontage> escapeAnimation;
    // Designer-confirmed 3 seconds, a tuning value (4.5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrained", meta = (ClampMin = "0.1", Units = "s")) float escapeHoldSeconds = 3.0f;
    // 3.2 / 3.6 (S2-F28): exempt from the over-water rule, and never gets guards.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vibe") bool isUnderwater = false;
};
```

### CP2.3 — `ACheckpointActor` (B02 4.2)

`Public/CheckpointRespawnFramework/CheckpointActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "CheckpointActor.generated.h"

class UDA_CheckpointVibeDefinition;
class UStaticMeshComponent;

// B02 4.2: designer-placed, static, no run-time state (checkpoints never switch off, seventh amendment).
// The record (3.6) is what the respawn uses; the actor is its loaded view and, in Section 7, the escape target.
UCLASS(Blueprintable)
class THEAWAKEN_API ACheckpointActor : public AActor{
    GENERATED_BODY()

public:
    ACheckpointActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
#if WITH_EDITOR
    // A placed or duplicated checkpoint gets a fresh id (Doc02 19.3 kind 1: editor-assigned, never empty).
    virtual void PostActorCreated() override;
    virtual void PostEditImport() override;
#endif

    // The record of this actor (3.6, CD6).
    FS_CheckpointRecord makeRecord() const;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FGuid checkpointId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    // None = the main world; otherwise a dungeonId of DT_DungeonDefinition (dungeons hold Enemy checkpoints only).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FName dungeonId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") TSoftObjectPtr<UDA_CheckpointVibeDefinition> vibe;
    // A main-world Enemy checkpoint: the zone whose record says whether the base is clear (Doc B12 3.19).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") FName zoneId;
    // 4.1 FindGameStartCheckpoint: the last rung of every ladder (3.4). Not a checkpoint of either type for the search.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") bool isGameStartCheckpoint = false;
    // 3.4 tie-break: the earliest placed wins. Filled by Awaken.Checkpoint.BuildList in placement order; editable.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint") int32 placementOrder = 0;

protected:
    // A small post the player faces while Restrained; Doc B18 focuses it for the escape (CD13).
    UPROPERTY(VisibleAnywhere, Category = "Checkpoint") TObjectPtr<UStaticMeshComponent> escapeTarget;
};
```

`Private/CheckpointRespawnFramework/CheckpointActor.cpp`

```cpp
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "Components/StaticMeshComponent.h"

ACheckpointActor::ACheckpointActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;   // static content: every machine loads it from the level
    escapeTarget = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EscapeTarget"));
    SetRootComponent(escapeTarget);
    // Focusable by Doc B18's sweep (DA_InteractionSettings::interactionChannel, ECC_GameTraceChannel1 by default), blocks nothing.
    escapeTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    escapeTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    escapeTarget->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // "interactables must OVERLAP it" (DA_InteractionSettings)
}

#if WITH_EDITOR
void ACheckpointActor::PostActorCreated(){
    Super::PostActorCreated();
    if(!checkpointId.IsValid()){
        checkpointId = FGuid::NewGuid();
    }
}

void ACheckpointActor::PostEditImport(){
    Super::PostEditImport();
    checkpointId = FGuid::NewGuid();   // a pasted or duplicated checkpoint is a new checkpoint
}
#endif

void ACheckpointActor::BeginPlay(){
    Super::BeginPlay();
    if(UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        checkpoints->registerCheckpointActor(this);   // CD6: fills in a map that has no list
    }
}

void ACheckpointActor::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        checkpoints->unregisterCheckpointActor(this);   // the record stays (3.6): only the view goes
    }
    Super::EndPlay(endPlayReason);
}

FS_CheckpointRecord ACheckpointActor::makeRecord() const{
    FS_CheckpointRecord record;
    record.checkpointId = checkpointId;
    record.checkpointType = checkpointType;
    record.transform = GetActorTransform();
    record.dungeonId = dungeonId;
    record.vibe = vibe;
    record.zoneId = zoneId;
    record.isGameStartCheckpoint = isGameStartCheckpoint;
    record.placementOrder = placementOrder;
    return record;
}
```

### CP2.4 — The per-map list (CD6)

`Public/CheckpointRespawnFramework/DA_CheckpointList.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "DA_CheckpointList.generated.h"

// B02 3.6 (PROPOSED): every checkpoint of one map as data, so the host knows them all without loading them.
// Filled by Awaken.Checkpoint.BuildList in the editor (CP10.1). Listed in Project Settings -> Awaken Checkpoint.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CheckpointList : public UDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoints") TSoftObjectPtr<UWorld> map;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoints") TArray<FS_CheckpointRecord> records;

#if WITH_EDITOR
    // S2-F15: "a build without one fails the check". Data validation runs this on every list (UBFL_CheckpointValidation).
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};
```

`Private/CheckpointRespawnFramework/DA_CheckpointList.cpp`

```cpp
#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "Engine/DataTable.h"
#include "Misc/DataValidation.h"

#if WITH_EDITOR
EDataValidationResult UDA_CheckpointList::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = CombineDataValidationResults(Super::IsDataValid(context), EDataValidationResult::Valid);
    TSet<FName> dungeonIds;
    if(const UDataTable* table = UCheckpointSettings::get()->dungeonTable.LoadSynchronous()){
        TArray<FS_DungeonDefinitionRow*> rows;
        table->GetAllRows<FS_DungeonDefinitionRow>(TEXT("Checkpoint list check"), rows);
        for(const FS_DungeonDefinitionRow* row : rows){
            if(row != nullptr){
                dungeonIds.Add(row->dungeonId);
            }
        }
    }
    TArray<FString> errors;
    TArray<FString> warnings;
    UBFL_CheckpointValidation::validateRecords(records, dungeonIds, errors, warnings);
    for(const FString& error : errors){
        context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *error)));
        result = EDataValidationResult::Invalid;
    }
    for(const FString& warning : warnings){
        context.AddWarning(FText::FromString(FString::Printf(TEXT("%s: %s"), *GetName(), *warning)));
    }
    return result;
}
#endif
```

### CP2.5 — Data checks (`UBFL_CheckpointValidation`, Doc02 19.8)

`Public/CheckpointRespawnFramework/BFL_CheckpointValidation.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "BFL_CheckpointValidation.generated.h"

UCLASS()
class THEAWAKEN_API UBFL_CheckpointValidation : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Pure, for tests: the rules of 3.4 / 4.2 on a set of records. dungeonIds = the ids in DT_DungeonDefinition.
    static void validateRecords(const TArray<FS_CheckpointRecord>& records, const TSet<FName>& dungeonIds, TArray<FString>& outErrors, TArray<FString>& outWarnings);
    // Everything for the running world: the rules asset, the dungeon table, the records the subsystem holds.
    static int32 validateWorld(const UObject* worldContext, TArray<FString>& outErrors);
};
```

`Private/CheckpointRespawnFramework/BFL_CheckpointValidation.cpp`

```cpp
#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"

void UBFL_CheckpointValidation::validateRecords(const TArray<FS_CheckpointRecord>& records, const TSet<FName>& dungeonIds, TArray<FString>& outErrors, TArray<FString>& outWarnings){
    TSet<FGuid> seen;
    bool hasMainWorldFriendly = false;
    int32 gameStarts = 0;
    for(const FS_CheckpointRecord& record : records){
        if(!record.checkpointId.IsValid()){
            outErrors.Add(TEXT("a checkpoint has no id (Doc02 19.3)"));
        }else if(seen.Contains(record.checkpointId)){
            outErrors.Add(FString::Printf(TEXT("duplicate checkpoint id %s (Doc02 19.3)"), *record.checkpointId.ToString()));
        }
        seen.Add(record.checkpointId);
        if(record.isGameStartCheckpoint){
            gameStarts++;
            continue;   // not a checkpoint of either type for the search (3.4)
        }
        if(record.dungeonId.IsNone()){
            hasMainWorldFriendly = hasMainWorldFriendly || record.checkpointType == E_CheckpointType::Friendly;
            if(record.checkpointType == E_CheckpointType::Enemy && record.zoneId.IsNone()){
                outWarnings.Add(FString::Printf(TEXT("main-world Enemy checkpoint %s has no zoneId: its base is always treated as clear"), *record.checkpointId.ToString()));
            }
        }else{
            if(!dungeonIds.Contains(record.dungeonId)){
                outErrors.Add(FString::Printf(TEXT("checkpoint %s names dungeon %s, which DT_DungeonDefinition does not list"), *record.checkpointId.ToString(), *record.dungeonId.ToString()));
            }
            if(record.checkpointType != E_CheckpointType::Enemy){
                outErrors.Add(FString::Printf(TEXT("checkpoint %s is Friendly inside dungeon %s: dungeons hold Enemy checkpoints only (3.2)"), *record.checkpointId.ToString(), *record.dungeonId.ToString()));
            }
        }
        if(record.vibe.IsNull()){
            outWarnings.Add(FString::Printf(TEXT("checkpoint %s has no vibe: plain respawn, 3 s escape hold"), *record.checkpointId.ToString()));
        }
    }
    // S2-F15: the main world must have at least one Friendly checkpoint.
    if(!hasMainWorldFriendly){
        outErrors.Add(TEXT("the main world has no Friendly checkpoint (S2-F15)"));
    }
    if(gameStarts != 1){
        outWarnings.Add(FString::Printf(TEXT("%d game-start checkpoints (expected 1; with none the GameMode's PlayerStart is the game start)"), gameStarts));
    }
}

int32 UBFL_CheckpointValidation::validateWorld(const UObject* worldContext, TArray<FString>& outErrors){
    outErrors.Append(UDA_CheckpointRules::get()->validate());
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(worldContext);
    if(checkpoints == nullptr){
        outErrors.Add(TEXT("no checkpoint subsystem in this world"));
        return outErrors.Num();
    }
    TArray<FString> warnings;
    validateRecords(checkpoints->getRecords(), checkpoints->getDungeonIds(), outErrors, warnings);
    for(const FString& warning : warnings){
        CHECKPOINT_LOG(Warning, worldContext, "Data check: %s", *warning);
    }
    for(const FString& error : outErrors){
        CHECKPOINT_LOG(Error, worldContext, "Data check: %s", *error);
    }
    return outErrors.Num();
}
```

### CP2.6 — Content

- `/Game/Awaken/Checkpoint/DA_CheckpointRules` (defaults above); set it in the settings.
- `DT_DungeonDefinition` (row struct `S_DungeonDefinitionRow`), one row per dungeon with its region boxes; set it in the settings.
- Vibes: `DA_Vibe_Plain` (no scene), `DA_Vibe_EnemyBase` (EnemyBase, escape 3 s), `DA_Vibe_Underwater` (Underwater, `isUnderwater`), `DA_Vibe_Cave` (Cave).
- `DA_CheckpointList_<Map>` per map with its `map` set; add each to the settings' `checkpointLists`.
- Register `CheckpointRules` in `DefaultGame.ini` (`PrimaryAssetTypesToScan`, directory `/Game/Awaken/Checkpoint`) the same way as `Recipe`.

### Verify (Section 2)
- *Validate Data* on `DA_CheckpointRules` with `respawnHealthPercent = 0` shows the S2-F16 error; with `bleedOutSeconds = 900` the S2-F07 error.
- Placing a checkpoint fills `checkpointId`; Ctrl+D gives the copy a different id.

### Handoff
Level design places checkpoints and fills the dungeon table.

---

# SECTION 3 — The Checkpoint Subsystem: Registry, Nearest, Classification

**Goal:** the host knows every checkpoint, answers "nearest of this type in this context", "is this spot in a dungeon", "what kind of death was this" and "where is the game start".
**Spec:** B02 §2, 3.2 (classification, S5-F15), 3.4 (straight line, squared distances, ties to the earliest), 3.6 (records), 4.1 (ClassifyDeath, FindNearestCheckpoint, FindGameStartCheckpoint), 4.2; Doc B22 3.7 "ClassifyDeath" (tier 1).
**Depends on:** Section 2.

### CP3.1 — `UCheckpointSubsystem` (queries; Section 6 adds the death flow)

`Public/CheckpointRespawnFramework/CheckpointSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "CheckpointSubsystem.generated.h"

class ACheckpointActor;
class APlayerState;

// B02 4.1. One per game world on every machine. The host runs the death flow; every machine can answer the queries.
UCLASS()
class THEAWAKEN_API UCheckpointSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UCheckpointSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type worldType) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    // ---- registry (3.6, CD6) ----
    void registerCheckpointActor(ACheckpointActor* checkpoint);
    void unregisterCheckpointActor(ACheckpointActor* checkpoint);
    const TArray<FS_CheckpointRecord>& getRecords() const;
    const FS_CheckpointRecord* findRecord(const FGuid& checkpointId) const;
    ACheckpointActor* findCheckpointActor(const FGuid& checkpointId) const;
    const TSet<FName>& getDungeonIds() const;
    // Tests: replace the records.
    void setRecordsForTest(const TArray<FS_CheckpointRecord>& records);
    void setDungeonsForTest(const TArray<FS_DungeonDefinitionRow>& dungeons);

    // ---- queries ----
    // 4.2: the dungeon whose region holds this location, or None (the main world).
    FName findDungeonAt(const FVector& location) const;
    // Pure (tests). 3.2: an enemy killer, or any death inside a dungeon, is an Enemy death; everything else Friendly.
    static E_CheckpointType classify(bool killerIsEnemy, bool insideDungeon);
    // B02 ClassifyDeath. outDungeonId = the death's level context.
    E_CheckpointType classifyDeath(AActor* deadCharacter, AActor* killingInstigator, const FVector& deathLocation, FName& outDungeonId) const;
    // Pure (tests). 3.4: the nearest record of the type in the context (squared straight-line distance); ties to the lowest
    // placementOrder; game-start checkpoints never count. INDEX_NONE when none.
    static int32 pickNearest(const TArray<FS_CheckpointRecord>& records, const FVector& location, E_CheckpointType checkpointType, FName dungeonId);
    // B02 FindNearestCheckpoint. Null when no checkpoint of the type exists in the context.
    const FS_CheckpointRecord* findNearestCheckpoint(const FVector& location, E_CheckpointType checkpointType, FName dungeonId) const;
    // B02 FindGameStartCheckpoint. Null when none is flagged.
    const FS_CheckpointRecord* findGameStartCheckpoint() const;
    // CD25: the flagged checkpoint, else the GameMode's PlayerStart for this controller, else the origin.
    FTransform getGameStartTransform(AController* controller = nullptr) const;

protected:
    void loadRecords(UWorld& world);
    void loadDungeons();

    TArray<FS_CheckpointRecord> records;
    TMap<FGuid, TWeakObjectPtr<ACheckpointActor>> checkpointActors;
    TArray<FS_DungeonDefinitionRow> dungeons;
    TSet<FName> dungeonIds;
};
```

`Private/CheckpointRespawnFramework/CheckpointSubsystem.cpp`

```cpp
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "CombatFramework/CombatServices.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

UCheckpointSubsystem* UCheckpointSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UCheckpointSubsystem>() : nullptr;
}

bool UCheckpointSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const{
    return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UCheckpointSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    loadDungeons();
    loadRecords(inWorld);
    CHECKPOINT_LOG(Log, this, "Checkpoint framework started: %d checkpoint record(s), %d dungeon(s)", records.Num(), dungeons.Num());
}

void UCheckpointSubsystem::Deinitialize(){
    records.Reset();
    checkpointActors.Reset();
    Super::Deinitialize();
}

void UCheckpointSubsystem::loadDungeons(){
    dungeons.Reset();
    dungeonIds.Reset();
    const UDataTable* table = UCheckpointSettings::get()->dungeonTable.LoadSynchronous();
    if(table == nullptr){
        return;
    }
    TArray<FS_DungeonDefinitionRow*> rows;
    table->GetAllRows<FS_DungeonDefinitionRow>(TEXT("Checkpoint dungeons"), rows);
    for(const FS_DungeonDefinitionRow* row : rows){
        if(row != nullptr && !row->dungeonId.IsNone()){
            dungeons.Add(*row);
            dungeonIds.Add(row->dungeonId);
        }
    }
}

void UCheckpointSubsystem::loadRecords(UWorld& world){
    // CD6: the list of this map. A PIE world's package name carries a prefix (UEDPIE_0_), so compare the short map names.
    const FString mapName = UWorld::RemovePIEPrefix(world.GetOutermost()->GetName());
    for(const TSoftObjectPtr<UDA_CheckpointList>& listPointer : UCheckpointSettings::get()->checkpointLists){
        const UDA_CheckpointList* list = listPointer.LoadSynchronous();
        if(list != nullptr && list->map.ToSoftObjectPath().GetLongPackageName() == mapName){
            for(const FS_CheckpointRecord& record : list->records){
                if(findRecord(record.checkpointId) == nullptr){
                    records.Add(record);
                }
            }
            return;
        }
    }
}

void UCheckpointSubsystem::registerCheckpointActor(ACheckpointActor* checkpoint){
    if(checkpoint == nullptr || !checkpoint->checkpointId.IsValid()){
        return;
    }
    checkpointActors.Add(checkpoint->checkpointId, checkpoint);
    if(findRecord(checkpoint->checkpointId) == nullptr){
        records.Add(checkpoint->makeRecord());   // a map without a list, or a checkpoint added after the list was built
    }
}

void UCheckpointSubsystem::unregisterCheckpointActor(ACheckpointActor* checkpoint){
    if(checkpoint != nullptr){
        checkpointActors.Remove(checkpoint->checkpointId);
    }
}

const TArray<FS_CheckpointRecord>& UCheckpointSubsystem::getRecords() const{
    return records;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findRecord(const FGuid& checkpointId) const{
    return records.FindByPredicate([&checkpointId](const FS_CheckpointRecord& record){
        return record.checkpointId == checkpointId;
    });
}

ACheckpointActor* UCheckpointSubsystem::findCheckpointActor(const FGuid& checkpointId) const{
    const TWeakObjectPtr<ACheckpointActor>* found = checkpointActors.Find(checkpointId);
    return found != nullptr ? found->Get() : nullptr;
}

const TSet<FName>& UCheckpointSubsystem::getDungeonIds() const{
    return dungeonIds;
}

void UCheckpointSubsystem::setRecordsForTest(const TArray<FS_CheckpointRecord>& newRecords){
    records = newRecords;
}

void UCheckpointSubsystem::setDungeonsForTest(const TArray<FS_DungeonDefinitionRow>& newDungeons){
    dungeons = newDungeons;
    dungeonIds.Reset();
    for(const FS_DungeonDefinitionRow& row : dungeons){
        dungeonIds.Add(row.dungeonId);
    }
}

FName UCheckpointSubsystem::findDungeonAt(const FVector& location) const{
    for(const FS_DungeonDefinitionRow& row : dungeons){
        for(const FBox& box : row.regionBoxes){
            if(box.IsInsideOrOn(location)){
                return row.dungeonId;
            }
        }
    }
    return NAME_None;
}

E_CheckpointType UCheckpointSubsystem::classify(bool killerIsEnemy, bool insideDungeon){
    return killerIsEnemy || insideDungeon ? E_CheckpointType::Enemy : E_CheckpointType::Friendly;
}

E_CheckpointType UCheckpointSubsystem::classifyDeath(AActor* deadCharacter, AActor* killingInstigator, const FVector& deathLocation, FName& outDungeonId) const{
    outDungeonId = findDungeonAt(deathLocation);
    // CD5: the instigator R03 recorded on the lethal damage, already attributed within its window (S5-F15): a fall or
    // drowning after an enemy's hit, poison an enemy started. A player is never an enemy (3.2: PvP is Friendly).
    const UCombatServices* combat = UCombatServices::get(this);
    const bool killerIsEnemy = killingInstigator != nullptr && killingInstigator != deadCharacter && combat != nullptr && combat->isEnemy(killingInstigator);
    return classify(killerIsEnemy, !outDungeonId.IsNone());
}

int32 UCheckpointSubsystem::pickNearest(const TArray<FS_CheckpointRecord>& candidates, const FVector& location, E_CheckpointType checkpointType, FName dungeonId){
    int32 best = INDEX_NONE;
    double bestDistance = 0.0;
    for(int32 index = 0; index < candidates.Num(); index++){
        const FS_CheckpointRecord& record = candidates[index];
        if(record.isGameStartCheckpoint || record.checkpointType != checkpointType || record.dungeonId != dungeonId){
            continue;
        }
        const double distance = FVector::DistSquared(record.transform.GetLocation(), location);   // no square root (3.4)
        const bool isBetter = best == INDEX_NONE || distance < bestDistance
            || (distance == bestDistance && record.placementOrder < candidates[best].placementOrder);
        if(isBetter){
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findNearestCheckpoint(const FVector& location, E_CheckpointType checkpointType, FName dungeonId) const{
    const int32 index = pickNearest(records, location, checkpointType, dungeonId);
    return index != INDEX_NONE ? &records[index] : nullptr;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findGameStartCheckpoint() const{
    return records.FindByPredicate([](const FS_CheckpointRecord& record){
        return record.isGameStartCheckpoint;
    });
}

FTransform UCheckpointSubsystem::getGameStartTransform(AController* controller) const{
    if(const FS_CheckpointRecord* gameStart = findGameStartCheckpoint()){
        return gameStart->transform;
    }
    UWorld* world = GetWorld();
    AGameModeBase* gameMode = world != nullptr ? world->GetAuthGameMode() : nullptr;
    const AActor* playerStart = gameMode != nullptr ? gameMode->FindPlayerStart(controller) : nullptr;   // the per-controller choice
    return playerStart != nullptr ? playerStart->GetActorTransform() : FTransform::Identity;
}
```

### CP3.2 — B06 patch: the game start (CD25, `TODO_B02` in `GameFlowSubsystem.cpp`)

Replace the three lines after the `TODO_B02` comment in the P3 step:

```cpp
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"   // at the top
    // P3: the game-start location is Doc B02's Game-Start checkpoint, else the map's PlayerStart (B02 guide CP3.2).
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(gameMode);
    const AActor* fallbackStart = checkpoints == nullptr ? gameMode->FindPlayerStart(controller) : nullptr;
    const FTransform gameStartTransform = checkpoints != nullptr ? checkpoints->getGameStartTransform(controller)
        : (fallbackStart != nullptr ? fallbackStart->GetActorTransform() : FTransform::Identity);
    const FVector gameStartLocation = gameStartTransform.GetLocation();
    const float gameStartYaw = gameStartTransform.Rotator().Yaw;
```

### Verify (Section 3)
Tier-1 tests (CP10.4) `Awaken.Checkpoint.Classify` and `Awaken.Checkpoint.Nearest` pass: an enemy killer → Enemy; thirst (no instigator) → Friendly; another player → Friendly; any cause inside a dungeon box → Enemy and that dungeon's context; nearest by straight line; equal distance → the lower `placementOrder`; a game-start checkpoint is never picked; no candidate → `INDEX_NONE`.
PIE: the log shows `Checkpoint framework started: N checkpoint record(s)`.

### Handoff
B06's game start comes from B02.

---

# SECTION 4 — The Life State Component and the Services

**Goal:** one replicated owner of `E_PlayerLifeState` with its tag, movement lock and messages; the game-instance services that become the real R01 player-state seam, the R01 bag service, the R13 bag provider and an R13 save gate.
**Spec:** B02 §5, §9 (A89 delivery), §11 (`COND_None`), 3.5 (the Incapacitated loose tag on the ASC, R04-R08-IG23), 3.6 (Arriving grants the tag), 4.5; Doc R13 (gate source "B02: Downed / Restrained / Bagless"); Index A85.
**Depends on:** Section 3.

### Files

```
Public/CheckpointRespawnFramework/PlayerLifeComponent.h        Private/.../PlayerLifeComponent.cpp
Public/CheckpointRespawnFramework/CheckpointServices.h         Private/.../CheckpointServices.cpp
Public/GameFrameworkClassTable/AwakenPlayerState.h / .cpp      (patch, owner B19)
Private/ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h / .cpp, Tests/InventoryTestFixture.cpp   (patch, R01 test stubs)
```

### CP4.1 — `UPlayerLifeComponent` (CD1, CD2, CD22)

`Public/CheckpointRespawnFramework/PlayerLifeComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "PlayerLifeComponent.generated.h"

class APlayerState;

// CD1: the one owner of E_PlayerLifeState, on the PlayerState (B19's getLifeState forwards here).
// Replicated to everyone (COND_None, §11): every co-op player must see a teammate go down or be restrained.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UPlayerLifeComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UPlayerLifeComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    static UPlayerLifeComponent* findFor(const APlayerState* player);
    // Healthy for a player without the component (tests of other frameworks, NPCs).
    static E_PlayerLifeState getLifeStateOf(const APlayerState* player);

    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") E_PlayerLifeState getLifeState() const;
    // The checkpoint a Restrained player is tied at (CD13). Invalid otherwise.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getRestrainedCheckpointId() const;

    // ---- host: the one writer (CD2) ----
    // otherActor: the reviver for Downed -> Healthy. checkpointId: the checkpoint for Restrained.
    void setLifeState(E_PlayerLifeState newState, AActor* otherActor = nullptr, const FGuid& checkpointId = FGuid());
    // Freezes or frees the CURRENT pawn's movement to match the state. Called again after a respawn spawned a new pawn.
    void applyMovementLock() const;
    // 3.6: released free after the last rung, but immune (the Incapacitated tag) for a short data time.
    void grantTemporaryImmunity(float seconds);

    // ---- to the owning player only (A89: "Server, then local to the owning player") ----
    UFUNCTION(Client, Reliable) void clientRespawnResolved(const FS_DeathResolutionResult& result);
    UFUNCTION(Client, Reliable) void clientVibeSequenceStarted(FGameplayTag vibeTag);
    UFUNCTION(Client, Reliable) void clientDeathBagSpawned(FGuid bagId, FGuid ownerCharacterId, FVector_NetQuantize10 location);

    // Raised on every machine after a change (the host from setLifeState, clients from OnRep).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Checkpoint") FD_LifeStateChanged onLifeStateChanged;

protected:
    UFUNCTION()
    void OnRep_lifeState(E_PlayerLifeState previousState);

    // The counted loose tag Player.State.Incapacitated on the ASC, the way Doc R17 adds it, so a scene lock and this state never clear each other.
    void setIncapacitatedTag(bool wanted, bool& heldFlag) const;
    // Every machine: the four life messages of §9 (A89: local on every machine from replicated state).
    void raiseTransitionMessage(E_PlayerLifeState previousState, E_PlayerLifeState newState) const;
    template<typename MessageType>
    void broadcastLocal(const FGameplayTag& channel, const MessageType& message) const;

    UPROPERTY(ReplicatedUsing = OnRep_lifeState) E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;
    UPROPERTY(Replicated) TObjectPtr<AActor> lastOtherActor;
    UPROPERTY(Replicated) FGuid restrainedCheckpointId;

    // Host only.
    mutable bool holdsStateTag = false;
    mutable bool holdsImmunityTag = false;
    FTimerHandle immunityTimer;
};
```

`Private/CheckpointRespawnFramework/PlayerLifeComponent.cpp`

```cpp
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UPlayerLifeComponent::UPlayerLifeComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UPlayerLifeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UPlayerLifeComponent, lifeState);   // COND_None (§11)
    DOREPLIFETIME(UPlayerLifeComponent, lastOtherActor);
    DOREPLIFETIME(UPlayerLifeComponent, restrainedCheckpointId);
}

void UPlayerLifeComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(immunityTimer);
    }
    Super::EndPlay(endPlayReason);
}

UPlayerLifeComponent* UPlayerLifeComponent::findFor(const APlayerState* player){
    return player != nullptr ? player->FindComponentByClass<UPlayerLifeComponent>() : nullptr;
}

E_PlayerLifeState UPlayerLifeComponent::getLifeStateOf(const APlayerState* player){
    const UPlayerLifeComponent* life = findFor(player);
    return life != nullptr ? life->getLifeState() : E_PlayerLifeState::Healthy;
}

E_PlayerLifeState UPlayerLifeComponent::getLifeState() const{
    return lifeState;
}

FGuid UPlayerLifeComponent::getRestrainedCheckpointId() const{
    return restrainedCheckpointId;
}

void UPlayerLifeComponent::setIncapacitatedTag(bool wanted, bool& heldFlag) const{
    if(wanted == heldFlag){
        return;
    }
    UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
    if(abilitySystem == nullptr){
        return;   // tests of other frameworks: no ASC, nothing to tag
    }
    if(wanted){
        abilitySystem->AddLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->AddMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }else{
        abilitySystem->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }
    heldFlag = wanted;
}

void UPlayerLifeComponent::applyMovementLock() const{
    const APlayerState* player = Cast<APlayerState>(GetOwner());
    const ACharacter* character = player != nullptr ? Cast<ACharacter>(player->GetPawn()) : nullptr;
    UCharacterMovementComponent* movement = character != nullptr ? character->GetCharacterMovement() : nullptr;
    if(movement == nullptr){
        return;
    }
    // 3.5 "the player cannot move at all"; Restrained and Arriving are frozen (4.5, 3.6). The mode replicates to the owner.
    if(lifeState == E_PlayerLifeState::Healthy){
        if(movement->MovementMode == MOVE_None){
            movement->SetMovementMode(MOVE_Walking);
        }
    }else{
        movement->StopMovementImmediately();
        movement->DisableMovement();
    }
}

void UPlayerLifeComponent::setLifeState(E_PlayerLifeState newState, AActor* otherActor, const FGuid& checkpointId){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;   // the host decides (§11)
    }
    const E_PlayerLifeState previous = lifeState;
    lifeState = newState;
    lastOtherActor = otherActor;
    restrainedCheckpointId = newState == E_PlayerLifeState::Restrained ? checkpointId : FGuid();
    // 3.5 / 3.6 / 4.5: Downed, Restrained, Arriving (and Dead until the respawn) grant Player.State.Incapacitated:
    // no combat ability, no crouch, no damage (R03 3.7), no interaction except the escape (B18 3.5).
    setIncapacitatedTag(newState != E_PlayerLifeState::Healthy, holdsStateTag);
    applyMovementLock();
    CHECKPOINT_LOG(Log, this, "%s life state %s -> %s", *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(previous), *UEnum::GetValueAsString(newState));
    if(previous != newState){
        raiseTransitionMessage(previous, newState);   // the host is a machine too
        onLifeStateChanged.Broadcast(previous, newState);
    }
}

void UPlayerLifeComponent::grantTemporaryImmunity(float seconds){
    UWorld* world = GetWorld();
    if(world == nullptr || seconds <= 0.0f){
        return;
    }
    setIncapacitatedTag(true, holdsImmunityTag);
    world->GetTimerManager().SetTimer(immunityTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
        setIncapacitatedTag(false, holdsImmunityTag);
    }), seconds, false);
}

void UPlayerLifeComponent::OnRep_lifeState(E_PlayerLifeState previousState){
    raiseTransitionMessage(previousState, lifeState);
    onLifeStateChanged.Broadcast(previousState, lifeState);
}

template<typename MessageType>
void UPlayerLifeComponent::broadcastLocal(const FGameplayTag& channel, const MessageType& message) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;   // never HasInstance without a world (the integration crash)
    }
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

void UPlayerLifeComponent::raiseTransitionMessage(E_PlayerLifeState previousState, E_PlayerLifeState newState) const{
    APlayerState* player = Cast<APlayerState>(GetOwner());
    FS_CheckpointLifeMessage message;
    message.player = player;
    message.pawn = player != nullptr ? player->GetPawn() : nullptr;
    message.otherActor = lastOtherActor;
    message.checkpointId = restrainedCheckpointId;
    if(newState == E_PlayerLifeState::Downed){
        broadcastLocal(T_Checkpoint_PlayerDowned, message);
    }else if(newState == E_PlayerLifeState::Restrained){
        broadcastLocal(T_Checkpoint_PlayerRestrained, message);
    }else if(newState == E_PlayerLifeState::Healthy && previousState == E_PlayerLifeState::Downed){
        broadcastLocal(T_Checkpoint_PlayerRevived, message);
    }else if(newState == E_PlayerLifeState::Healthy && previousState == E_PlayerLifeState::Restrained){
        broadcastLocal(T_Checkpoint_EscapeCompleted, message);
    }
}

void UPlayerLifeComponent::clientRespawnResolved_Implementation(const FS_DeathResolutionResult& result){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;   // the host's own player: the host already raised it (no message twice)
    }
    FS_RespawnResolvedMessage message;
    message.player = Cast<APlayerState>(GetOwner());
    message.result = result;
    broadcastLocal(T_Checkpoint_RespawnResolved, message);
}

void UPlayerLifeComponent::clientVibeSequenceStarted_Implementation(FGameplayTag vibeTag){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;
    }
    FS_VibeSequenceMessage message;
    message.player = Cast<APlayerState>(GetOwner());
    message.vibeTag = vibeTag;
    broadcastLocal(T_Checkpoint_VibeSequenceStarted, message);
}

void UPlayerLifeComponent::clientDeathBagSpawned_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector_NetQuantize10 location){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority()){
        return;
    }
    FS_DeathBagSpawnedMessage message;
    message.bagId = bagId;
    message.ownerCharacterId = ownerCharacterId;
    message.location = location;
    broadcastLocal(T_Checkpoint_DeathBagSpawned, message);
}
```

> On a listen server the three client RPCs run locally for the host's own PlayerState. Their bodies return at once there, because the host has already raised each message (A89: "Server, then local to the owning player" — once each, never twice).

### CP4.2 — B19 patch: `AAwakenPlayerState` forwards to the component

`AwakenPlayerState.h`: add `class UPlayerLifeComponent;`, delete the private member `E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;` (the last members of the class; it never replicated), drop "TEMPORARY" from the two accessors, and add:

```cpp
    // Doc B02 (CD1): the life state lives here; getLifeState / setLifeState forward to it.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UPlayerLifeComponent> life;

    // Doc B02 CP4.2: the side effects of a life-state change that belong to the Class Table's PlayerState.
    UFUNCTION()
    void handleLifeStateChanged(E_PlayerLifeState previousState, E_PlayerLifeState newState);
```

`AwakenPlayerState.cpp`:

```cpp
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"

// constructor
    life = CreateDefaultSubobject<UPlayerLifeComponent>(TEXT("Life"));

// BeginPlay, after Super::BeginPlay()
    life->onLifeStateChanged.AddDynamic(this, &AAwakenPlayerState::handleLifeStateChanged);

E_PlayerLifeState AAwakenPlayerState::getLifeState() const{
    return life != nullptr ? life->getLifeState() : E_PlayerLifeState::Healthy;
}

void AAwakenPlayerState::setLifeState(E_PlayerLifeState newState){
    if(life != nullptr){
        life->setLifeState(newState);   // the dev commands of other frameworks still work; B02 calls the component directly
    }
}

void AAwakenPlayerState::handleLifeStateChanged(E_PlayerLifeState previousState, E_PlayerLifeState newState){
    vitalsRegen->reevaluate();
    // Doc B15 (S6-F14): a player who becomes Healthy again inside a volume starts an evaluation (also Arriving -> Healthy).
    if(HasAuthority() && previousState != E_PlayerLifeState::Healthy && newState == E_PlayerLifeState::Healthy){
        AAreaTriggerVolume::recheckPlayer(this, GetPawn());
    }
}
```

(The old body of `setLifeState` moves into `handleLifeStateChanged`; nothing else changes for the seven readers.)

### CP4.3 — R01 test-stub patch

`AInventoryTestPlayerState`: add `UPROPERTY(VisibleAnywhere) TObjectPtr<UPlayerLifeComponent> lifeComponent;` and create it in the constructor (same as B07 added the carry component to the test character).

`FInventoryTestFixture::FInventoryTestFixture()`, after the existing re-registrations (loose-item spawner, survival, health): Section 4 makes `UCheckpointServices` the real player-state query and bag service when the game instance starts. R01's, B07's and R02's specs read the recording stubs, so give each test the stubs back:

```cpp
    // Doc B02's UCheckpointServices replaces these two stubs when the game instance starts; Item's specs read the stubs.
    services()->registerSeam(UBPI_PlayerStateQuery::StaticClass(), NewObject<UStubPlayerStateQuery>(services()));
    services()->registerSeam(UBPI_BagActorService::StaticClass(), NewObject<UStubBagActorService>(services()));
```

B02's own specs register the real services again in their helper (CP10.5).

### CP4.4 — `UCheckpointServices` and the two bag bridges (CD18, CD19)

`IBPI_BagActorService::removeBagsOwnedBy` returns `TArray<FGuid>` and `IBPI_SaveBagProvider::removeBagsOwnedBy` returns `int32`, so one class cannot implement both. The services object therefore owns two small bridge objects.

`Public/CheckpointRespawnFramework/CheckpointServices.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_BagActorService.h"
#include "ItemInventoryFramework/03Interfaces/BPI_PlayerStateQuery.h"
#include "SaveFramework/03Interfaces/BPI_SaveBagProvider.h"
#include "SaveFramework/03Interfaces/BPI_SaveGateSource.h"
#include "CheckpointServices.generated.h"

class UDeathBagSubsystem;

// CD18: the real IBPI_BagActorService of Doc R01. Forwards to the current world's UDeathBagSubsystem (Section 8).
UCLASS()
class THEAWAKEN_API UDeathBagServiceBridge : public UObject, public IBPI_BagActorService{
    GENERATED_BODY()

public:
    virtual bool createBag_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector location) override;
    virtual void setBagContents_Implementation(FGuid bagId, const FS_BagContents& contents) override;
    virtual FS_BagInfo findBag_Implementation(FGuid bagId) override;
    virtual FS_BagInfo findBagOwnedBy_Implementation(FGuid ownerCharacterId) override;
    virtual void deleteBag_Implementation(FGuid bagId) override;
    virtual TArray<FGuid> removeBagsOwnedBy_Implementation(FGuid ownerCharacterId) override;

private:
    UDeathBagSubsystem* getBags() const;
};

// CD18: the real IBPI_SaveBagProvider of Doc R13 (bags lying in the world, World restore step 11).
UCLASS()
class THEAWAKEN_API UDeathBagSaveBridge : public UObject, public IBPI_SaveBagProvider{
    GENERATED_BODY()

public:
    virtual void getBagRecordsForSave_Implementation(TArray<FS_BagRecord>& bags) const override;
    virtual void restoreBagRecords_Implementation(const TArray<FS_BagRecord>& bags) override;
    virtual void removeBagRecord_Implementation(FGuid bagID) override;
    virtual int32 removeBagsOwnedBy_Implementation(FGuid ownerCharacterID) override;

private:
    UDeathBagSubsystem* getBags() const;
};

// B02's game-instance services: the real R01 player-state query, the bag bridges, and a Doc R13 save gate (CD19).
UCLASS()
class THEAWAKEN_API UCheckpointServices : public UGameInstanceSubsystem, public IBPI_PlayerStateQuery, public IBPI_SaveGateSource{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    static UCheckpointServices* get(const UObject* worldContext);

    // ---- IBPI_PlayerStateQuery (Doc R01): Downed, Restrained, Arriving, dead, or locked in a scene (Doc02 19.6) ----
    virtual bool isIncapacitated_Implementation(APlayerState* player) override;

    // ---- IBPI_SaveGateSource (Doc R13) ----
    virtual FGameplayTag getSaveRefusalReason_Implementation(APlayerState* requester) const override;
    virtual bool shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const override;

    // Re-registers the real seams (tests call this after R01's fixture put the stubs back).
    void registerSeams();

private:
    UPROPERTY() TObjectPtr<UDeathBagServiceBridge> bagService;
    UPROPERTY() TObjectPtr<UDeathBagSaveBridge> bagSaveProvider;
};
```

`Private/CheckpointRespawnFramework/CheckpointServices.cpp`

```cpp
#include "CheckpointRespawnFramework/CheckpointServices.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "CheckpointRespawnFramework/Stubs/CheckpointStubs.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "SaveFramework/SaveSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

// ---------------------------------------------------------------- bridges

UDeathBagSubsystem* UDeathBagServiceBridge::getBags() const{
    const UGameInstance* gameInstance = Cast<UGameInstance>(GetOuter() != nullptr ? GetOuter()->GetOuter() : nullptr);
    return gameInstance != nullptr ? UDeathBagSubsystem::get(gameInstance->GetWorld()) : nullptr;
}

bool UDeathBagServiceBridge::createBag_Implementation(FGuid bagId, FGuid ownerCharacterId, FVector location){
    UDeathBagSubsystem* bags = getBags();
    return bags != nullptr && bags->createBag(bagId, ownerCharacterId, location);
}

void UDeathBagServiceBridge::setBagContents_Implementation(FGuid bagId, const FS_BagContents& contents){
    if(UDeathBagSubsystem* bags = getBags()){
        bags->setBagContents(bagId, contents);
    }
}

FS_BagInfo UDeathBagServiceBridge::findBag_Implementation(FGuid bagId){
    const UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->findBag(bagId) : FS_BagInfo();
}

FS_BagInfo UDeathBagServiceBridge::findBagOwnedBy_Implementation(FGuid ownerCharacterId){
    const UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->findBagOwnedBy(ownerCharacterId) : FS_BagInfo();
}

void UDeathBagServiceBridge::deleteBag_Implementation(FGuid bagId){
    if(UDeathBagSubsystem* bags = getBags()){
        bags->deleteBag(bagId);
    }
}

TArray<FGuid> UDeathBagServiceBridge::removeBagsOwnedBy_Implementation(FGuid ownerCharacterId){
    UDeathBagSubsystem* bags = getBags();
    return bags != nullptr ? bags->removeBagsOwnedBy(ownerCharacterId) : TArray<FGuid>();
}

UDeathBagSubsystem* UDeathBagSaveBridge::getBags() const{
    const UGameInstance* gameInstance = Cast<UGameInstance>(GetOuter() != nullptr ? GetOuter()->GetOuter() : nullptr);
    return gameInstance != nullptr ? UDeathBagSubsystem::get(gameInstance->GetWorld()) : nullptr;
}

void UDeathBagSaveBridge::getBagRecordsForSave_Implementation(TArray<FS_BagRecord>& bags) const{
    if(const UDeathBagSubsystem* registry = getBags()){
        registry->getBagRecordsForSave(bags);
    }
}

void UDeathBagSaveBridge::restoreBagRecords_Implementation(const TArray<FS_BagRecord>& bags){
    if(UDeathBagSubsystem* registry = getBags()){
        registry->restoreBagRecords(bags);
    }
}

void UDeathBagSaveBridge::removeBagRecord_Implementation(FGuid bagID){
    if(UDeathBagSubsystem* registry = getBags()){
        registry->deleteBag(bagID);   // "saved state wins" (R13): the record and its view go; R01 handles the inventory
    }
}

int32 UDeathBagSaveBridge::removeBagsOwnedBy_Implementation(FGuid ownerCharacterID){
    UDeathBagSubsystem* registry = getBags();
    return registry != nullptr ? registry->removeBagsOwnedBy(ownerCharacterID).Num() : 0;
}

// ---------------------------------------------------------------- services

void UCheckpointServices::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UInventoryServices>();
    collection.InitializeDependency<USaveSubsystem>();
    // Outer chain: bridge -> services -> game instance (the bridges find the current world through it).
    bagService = NewObject<UDeathBagServiceBridge>(this);
    bagSaveProvider = NewObject<UDeathBagSaveBridge>(this);
    registerSeams();
    if(USaveSubsystem* save = GetGameInstance()->GetSubsystem<USaveSubsystem>()){
        save->setBagProvider(bagSaveProvider);
        save->registerGateSource(this);   // registration is server only inside Save; harmless on a client
    }
    CHECKPOINT_LOG(Log, this, "Checkpoint services started");
}

void UCheckpointServices::Deinitialize(){
    if(USaveSubsystem* save = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
        save->unregisterGateSource(this);
    }
    Super::Deinitialize();
}

void UCheckpointServices::registerSeams(){
    UInventoryServices* registry = GetGameInstance()->GetSubsystem<UInventoryServices>();
    if(registry == nullptr){
        CHECKPOINT_LOG(Error, this, "UInventoryServices is missing: B02 seams not registered");
        return;
    }
    registry->registerSeam(UBPI_PlayerStateQuery::StaticClass(), this);    // replaces R01's UStubPlayerStateQuery
    registry->registerSeam(UBPI_BagActorService::StaticClass(), bagService); // replaces R01's UStubBagActorService
    // The outgoing seams default to their stubs unless the owner registered first (B12/R14, B20).
    if(registry->getSeam(UBPI_CheckpointGuardService::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_CheckpointGuardService::StaticClass(), NewObject<UStubCheckpointGuardService>(this));
    }
    if(registry->getSeam(UBPI_AwayDeathResolver::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_AwayDeathResolver::StaticClass(), NewObject<UStubAwayDeathResolver>(this));
    }
}

UCheckpointServices* UCheckpointServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UCheckpointServices>() : nullptr;
}

bool UCheckpointServices::isIncapacitated_Implementation(APlayerState* player){
    if(UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy){
        return true;
    }
    // A scene lock (Doc R17) and the post-release immunity also carry the tag.
    const UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(player);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated);
}

FGameplayTag UCheckpointServices::getSaveRefusalReason_Implementation(APlayerState* requester) const{
    if(UPlayerLifeComponent::getLifeStateOf(requester) != E_PlayerLifeState::Healthy){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, Arriving, Dead
    }
    if(requester != nullptr && !UBFL_InventoryBag::hasBag(requester)){
        return T_Interaction_FailReason_Bagless;   // a Bagless player cannot save (Index A85)
    }
    return FGameplayTag();
}

bool UCheckpointServices::shouldKeepPreviousCharacterFile_Implementation(APlayerState* player) const{
    // Doc R13 3.3: a Bagless, Downed or Restrained player keeps their previous Character file.
    // Arriving and Dead too (CD19): their HP may still be 0 and must not reach the file.
    return UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy || (player != nullptr && !UBFL_InventoryBag::hasBag(player));
}
```

> `UDeathBagSubsystem` is written in Section 8. Until then create its header with the six bag functions, the save functions and `snapToGround` (Section 5 calls it) as declarations with empty bodies, so this file and `DownedComponent.cpp` compile (Section 8 fills them).

### Verify (Section 4)
- Build clean. `Awaken.Inventory`, `Awaken.Carry`, `Awaken.Crafting` still pass (their fixture gets the stubs back).
- PIE listen server + client: `Awaken.Combat.*` dev commands that call `setLifeState` still work; on the client, `getLifeState()` of the host's PlayerState follows the host (it now replicates).
- A Save Point hold by a player forced Restrained is refused with `NotAllowedInState`.

### Handoff
The life state replicates for the first time. B17 can show teammates' Downed / Restrained state from `onLifeStateChanged`.

---

# SECTION 5 — Downed and Revive (multiplayer only)

**Goal:** in co-op, lethal damage puts the player Downed (HP held at 1, immune, frozen, bleeding out on real time); a teammate's revive hold brings them back at `downedRevivePercent`; the bleed-out ends in a confirmed death. Single-player and a lone connected player skip Downed.
**Spec:** B02 3.5 (all bullets, S2-F05, S2-F06, S2-F08, S2-F33, Q-S2-02, XQ-S3-06, EX5), 4.4, §9; Doc R03 3.10 (HPDepleted → confirmDeath); R04-R08-IG8, IG23, IG27.
**Depends on:** Section 4.

### The rules, stated once

| Event | Single-player, or a lone connected player (CD3, CD4) | Co-op with someone else connected or away |
| --- | --- | --- |
| `Combat.HPDepleted` for a player | life `Dead`, `confirmDeath` at once | `enterDownedState`: life `Downed`, HP 0 → 1 (R04-R08-IG27), bleed-out starts |
| While Downed | — | immune (the tag: R03 refuses the hit), frozen, one Downed animation (R07), hunger and thirst run but cannot kill (B03 already), carry dropped and crafting closed (CD24) |
| Revive hold completes before the bleed-out end | — | HP to `downedRevivePercent`, timed damage cleared (S2-F33), Combat's life state reset, life `Healthy`, `Checkpoint.PlayerRevived` |
| Bleed-out end | — | life `Dead`, `confirmDeath` → `Combat.Death` → Section 6. A revive completing in the same server step loses (CD15) |
| Peaceful (B13) | never: `canPlayerDie` is false and nothing here runs | same |

### Files

```
Public/CheckpointRespawnFramework/DownedComponent.h        (TEMPORARY shell: filled)
Private/CheckpointRespawnFramework/DownedComponent.cpp
Private/CheckpointRespawnFramework/CheckpointSubsystemDeath.cpp   (new: the two Combat listeners, here and in Section 6)
Public/GameFrameworkClassTable/AwakenCharacter.h / .cpp           (patch, owner B19: the revive interaction)
```

### CP5.1 — `UDownedComponent` (B02 4.4)

`Public/CheckpointRespawnFramework/DownedComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "DownedComponent.generated.h"

// B02 4.4: the Downed state of one Character (co-op only). Lives on the PAWN, so it keeps running when the player leaves
// and Doc B20 keeps the pawn (3.5, EX5; CD16). Created by AAwakenCharacter as `downed`.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDownedComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UDownedComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    static UDownedComponent* findOn(const AActor* pawn);

    // ---- B02 4.4, host ----
    // EnterDownedState: holds HP at 1, locks everything (the life state), starts the bleed-out.
    void enterDownedState(AActor* lethalInstigator, const FGameplayTag& damageTypeTag);
    // ReviveFromDowned: the revive hold's completion. False when the revive no longer counts (CD15).
    bool reviveFromDowned(AActor* reviver);

    // ---- queries, every machine ----
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") bool isDowned() const;
    // B02 GetBleedOutTimeRemaining: backs the countdown for the player and nearby teammates.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") float getBleedOutTimeRemaining() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FS_DownedState getDownedState() const;

    // ---- the revive interaction (forwarded by AAwakenCharacter, CD14) ----
    bool canBeRevivedBy(const AActor* reviver, FGameplayTag& failReason) const;
    float getReviveHoldSeconds() const;

    // What Combat recorded at the lethal hit (review B02-02: LastLethalInstigator).
    AActor* getLethalInstigator() const;
    FGameplayTag getLethalDamageType() const;
    double getBleedOutEndServerSeconds() const;

    // The classification made at the LETHAL moment (3.5 EVENT FLOW: the recorded instigator classifies). Stored as a value, so
    // an enemy that dies or despawns during the bleed-out cannot turn the death into a Friendly one. Host.
    void setClassification(E_CheckpointType checkpointType, FName dungeonId);
    bool getClassification(E_CheckpointType& outType, FName& outDungeonId) const;

protected:
    void onBleedOutEnded();
    double getServerSeconds() const;

    UPROPERTY(Replicated) bool isCurrentlyDowned = false;
    // Server world time when the bleed-out ends (replicated, so every machine can show the countdown).
    UPROPERTY(Replicated) double bleedOutEndServerSeconds = 0.0;

    // Host only.
    TWeakObjectPtr<AActor> lethalInstigator;
    FGameplayTag lethalDamageType;
    bool hasClassification = false;
    E_CheckpointType classifiedType = E_CheckpointType::Friendly;
    FName classifiedDungeonId;
    // CD16: the identity of the player, captured at the start, for an outcome while they are away.
    FString ownerIdentity;
    FTimerHandle bleedOutTimer;
};
```

`Private/CheckpointRespawnFramework/DownedComponent.cpp`

```cpp
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "TimeFramework/TimeSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "AbilityActionFramework/TimedEffectLibrary.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CraftingFramework/UBFL_Crafting.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UDownedComponent::UDownedComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UDownedComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UDownedComponent, isCurrentlyDowned);
    DOREPLIFETIME(UDownedComponent, bleedOutEndServerSeconds);
}

UDownedComponent* UDownedComponent::findOn(const AActor* pawn){
    return pawn != nullptr ? pawn->FindComponentByClass<UDownedComponent>() : nullptr;
}

double UDownedComponent::getServerSeconds() const{
    const UWorld* world = GetWorld();
    const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : (world != nullptr ? world->GetTimeSeconds() : 0.0);
}

void UDownedComponent::enterDownedState(AActor* instigator, const FGameplayTag& damageTypeTag){
    APawn* pawn = Cast<APawn>(GetOwner());
    UWorld* world = GetWorld();
    if(pawn == nullptr || world == nullptr || !pawn->HasAuthority() || isCurrentlyDowned){
        return;
    }
    APlayerState* player = pawn->GetPlayerState();
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    lethalInstigator = instigator;
    lethalDamageType = damageTypeTag;
    // Classify NOW, while the killer still exists (finding: a weak pointer read 60 s later may be null).
    if(const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this)){
        FName dungeonId;
        const E_CheckpointType checkpointType = checkpoints->classifyDeath(pawn, instigator, pawn->GetActorLocation(), dungeonId);
        setClassification(checkpointType, dungeonId);
    }
    ownerIdentity = player != nullptr && player->Implements<UBPI_SavePlayerSubject>() ? IBPI_SavePlayerSubject::Execute_getPlayerIdentity(player) : FString();

    // CD24: what the player was doing ends first (the B07 and R02 handoffs). Holds end on the tag by themselves (B18).
    if(UCarryComponent* carry = UCarryComponent::findOn(pawn)){
        carry->interruptCarry(T_Carry_InterruptCause_Downed);
    }
    UBFL_Crafting::closeSession(pawn, E_CraftingCloseReason::Downed);

    isCurrentlyDowned = true;
    bleedOutEndServerSeconds = getServerSeconds() + rules->bleedOutSeconds;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Downed);   // the tag first, so nothing can hit the player between the two lines
    }
    // R04-R08-IG27: Stats left HP at 0 and reported it once; this framework raises it to 1.
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        UStatsLibrary::modifyHP(pawn, 1.0f - vitals->getCurrentHP(), T_Checkpoint_Source_Downed, nullptr);
    }
    // A short gameplay timer on real time (S2-F06): a sleep skip does not shorten it; nothing pauses in co-op.
    world->GetTimerManager().SetTimer(bleedOutTimer, this, &UDownedComponent::onBleedOutEnded, rules->bleedOutSeconds, false);
    CHECKPOINT_LOG(Log, this, "%s Downed by %s (%s), bleed-out %.0f s", *GetNameSafe(pawn), *GetNameSafe(instigator), *damageTypeTag.ToString(), rules->bleedOutSeconds);
}

bool UDownedComponent::canBeRevivedBy(const AActor* reviver, FGameplayTag& failReason) const{
    if(!isCurrentlyDowned){
        failReason = T_Checkpoint_FailReason_NotDowned;
        return false;
    }
    if(reviver == nullptr || reviver == GetOwner()){
        failReason = T_Checkpoint_FailReason_NotDowned;   // nobody revives themselves (3.5 DESIGN DECISION: no self-revive in v1)
        return false;
    }
    // XQ-S3-06: no revive can finish during a group sleep skip.
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        if(time->isGroupSleepSkipRunning()){
            failReason = T_Checkpoint_FailReason_SleepSkip;
            return false;
        }
    }
    // CD15: the bleed-out wins a tie in the same server step (S2-F08).
    if(getServerSeconds() >= bleedOutEndServerSeconds){
        failReason = T_Checkpoint_FailReason_BleedOutEnded;
        return false;
    }
    // A Downed or Restrained reviver is already refused by Doc B18 (the Incapacitated tag); a Bagless one may revive (3.5).
    return true;
}

float UDownedComponent::getReviveHoldSeconds() const{
    return UDA_CheckpointRules::get()->reviveHoldSeconds;
}

bool UDownedComponent::reviveFromDowned(AActor* reviver){
    FGameplayTag failReason;
    APawn* pawn = Cast<APawn>(GetOwner());
    if(pawn == nullptr || !pawn->HasAuthority() || !canBeRevivedBy(reviver, failReason)){
        return false;
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(bleedOutTimer);
    }
    isCurrentlyDowned = false;
    hasClassification = false;
    APlayerState* player = pawn->GetPlayerState();
    if(player == nullptr){
        // CD16: the player is away. The pawn stands up; Doc B20 applies the revive to the held state on their return.
        FS_PendingAwayDeath outcome;
        outcome.playerIdentity = ownerIdentity;
        outcome.deathLocation = pawn->GetActorLocation();
        outcome.wasRevived = true;
        if(UObject* resolver = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_AwayDeathResolver::StaticClass()) : nullptr){
            IBPI_AwayDeathResolver::Execute_storeAwayOutcome(resolver, outcome);
        }
        return true;
    }
    // 3.5: HP to DownedRevivePercent of the maximum (the respawn percents do not apply to a revive).
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        const float target = vitals->getMaxHP() * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f;
        UStatsLibrary::modifyHP(pawn, target - vitals->getCurrentHP(), T_Checkpoint_Source_Revive, reviver);
    }
    // S2-F33: timed damage an enemy started is cleared so the player is not Downed again at once. Doc R04 has only
    // clearTimedEffects (every duration effect but the tier debuffs) today: see Appendix C (a selective clear is R04's).
    UTimedEffectLibrary::clearTimedEffects(pawn);
    if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
        combat->resetLifeState();   // the next death can be confirmed (R03)
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Healthy, reviver);   // Checkpoint.PlayerRevived on every machine
    }
    CHECKPOINT_LOG(Log, this, "%s revived by %s", *GetNameSafe(pawn), *GetNameSafe(reviver));
    return true;
}

void UDownedComponent::onBleedOutEnded(){
    APawn* pawn = Cast<APawn>(GetOwner());
    if(pawn == nullptr || !isCurrentlyDowned){
        return;
    }
    isCurrentlyDowned = false;
    APlayerState* player = pawn->GetPlayerState();
    if(player == nullptr){
        // CD16: bled out while the player is away. The classification was made at the lethal moment; the bag is left now on the
        // held inventory (S2-F07); the respawn happens when the player returns inside the hold (resolveReturnedPlayer, CP9).
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
        FS_PendingAwayDeath outcome;
        outcome.playerIdentity = ownerIdentity;
        outcome.deathLocation = pawn->GetActorLocation();
        if(!getClassification(outcome.checkpointType, outcome.dungeonId) && checkpoints != nullptr){
            outcome.checkpointType = checkpoints->classifyDeath(pawn, lethalInstigator.Get(), outcome.deathLocation, outcome.dungeonId);
        }
        // S2-F07: the death resolves NOW, on the held inventory: Doc B20 moves the held bag into a bag record at the death spot.
        UObject* resolver = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_AwayDeathResolver::StaticClass()) : nullptr;
        if(resolver != nullptr && checkpoints != nullptr){
            const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(GetWorld(), true, outcome.deathLocation, checkpoints->getGameStartTransform().GetLocation());
            outcome.bagDetached = IBPI_AwayDeathResolver::Execute_detachHeldBag(resolver, ownerIdentity, UDeathBagSubsystem::snapToGround(GetWorld(), spot.location));
        }
        if(resolver != nullptr){
            IBPI_AwayDeathResolver::Execute_storeAwayOutcome(resolver, outcome);
        }
        CHECKPOINT_LOG(Log, this, "%s bled out while away: bag %s, respawn on the return", *GetNameSafe(pawn), outcome.bagDetached ? TEXT("left at the death spot") : TEXT("NOT detached (B20 seam missing)"));
        return;
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    // 3.5: "this framework calls ConfirmDeath, and Combat.Death fires". Section 6 listens to Combat.Death.
    UCombatLibrary::confirmDeath(pawn, lethalInstigator.Get(), lethalDamageType);
}

void UDownedComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    // A removed or banned player, Start Again, or a character given by the system: the pawn goes with no bleed-out (3.5, S1-F17, S7-F06).
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(bleedOutTimer);
    }
    Super::EndPlay(endPlayReason);
}

bool UDownedComponent::isDowned() const{
    return isCurrentlyDowned;
}

float UDownedComponent::getBleedOutTimeRemaining() const{
    return isCurrentlyDowned ? static_cast<float>(FMath::Max(0.0, bleedOutEndServerSeconds - getServerSeconds())) : 0.0f;
}

FS_DownedState UDownedComponent::getDownedState() const{
    FS_DownedState state;
    state.isDowned = isCurrentlyDowned;
    state.bleedOutTimeRemaining = getBleedOutTimeRemaining();
    state.downedRevivePercent = UDA_CheckpointRules::get()->downedRevivePercent;
    return state;
}

AActor* UDownedComponent::getLethalInstigator() const{
    return lethalInstigator.Get();
}

double UDownedComponent::getBleedOutEndServerSeconds() const{
    return bleedOutEndServerSeconds;
}

void UDownedComponent::setClassification(E_CheckpointType checkpointType, FName dungeonId){
    hasClassification = true;
    classifiedType = checkpointType;
    classifiedDungeonId = dungeonId;
}

bool UDownedComponent::getClassification(E_CheckpointType& outType, FName& outDungeonId) const{
    outType = classifiedType;
    outDungeonId = classifiedDungeonId;
    return hasClassification;
}

FGameplayTag UDownedComponent::getLethalDamageType() const{
    return lethalDamageType;
}
```

> `UCarryComponent::findOn` takes the carrier actor (B07). If your `UBFL_Crafting::closeSession` takes the Character (it does: `AActor* crafter`), the pawn is right.

### CP5.2 — The entry: `Combat.HPDepleted` (header additions to `UCheckpointSubsystem`)

Public:

```cpp
    // ---- Section 5: the entry from Doc R03 (host) ----
    // 3.5 / S2-F05: true when lethal damage should put this player Downed (co-op with someone else connected or away).
    bool shouldUseDowned(const APlayerState* player) const;
    // Tests: force the session kind (true = co-op with others present). Empty = ask Doc B20.
    TOptional<bool> testForceCoopWithOthers;
```

Protected:

```cpp
    void registerCombatListeners();
    void unregisterCombatListeners();
    void onHPDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message);
    // Section 6 fills this; declare it now (the listener is registered here) with the empty body at the end of CP5.3.
    void onCombatDeath(FGameplayTag channel, const FS_DeathMessage& message);
    FGameplayMessageListenerHandle hpDepletedHandle;
    FGameplayMessageListenerHandle deathHandle;   // Section 6
```

In `OnWorldBeginPlay`, after loading the records, add `registerCombatListeners();`; in `Deinitialize`, before `Super`, add `unregisterCombatListeners();`. Include `"CombatFramework/01Structs/S_CombatFramework.h"` in the header.

### CP5.3 — `CheckpointSubsystemDeath.cpp` (new file; Section 6 adds to it)

```cpp
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/02Tags/T_CarryEncumbranceFramework.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CraftingFramework/UBFL_Crafting.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

void UCheckpointSubsystem::registerCombatListeners(){
    UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_Client || !UGameplayMessageSubsystem::HasInstance(world)){
        return;   // death detection runs on the server only (§11)
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(world);
    hpDepletedHandle = messages.RegisterListener(T_Combat_HPDepleted, this, &UCheckpointSubsystem::onHPDepleted);
    deathHandle = messages.RegisterListener(T_Combat_Death, this, &UCheckpointSubsystem::onCombatDeath);   // Section 6
}

void UCheckpointSubsystem::unregisterCombatListeners(){
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(world);
    messages.UnregisterListener(hpDepletedHandle);
    messages.UnregisterListener(deathHandle);
}

bool UCheckpointSubsystem::shouldUseDowned(const APlayerState* player) const{
    if(testForceCoopWithOthers.IsSet()){
        return testForceCoopWithOthers.GetValue();
    }
    const UGameInstance* gameInstance = GetWorld() != nullptr ? GetWorld()->GetGameInstance() : nullptr;
    const USessionSubsystem* session = gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    // CD3: single-player is a game played offline. A hosted session is co-op even with one player (S2-F05).
    if(session == nullptr || !session->isCoopSession()){
        return false;
    }
    // CD4: a lone connected player (nobody else connected, nobody away inside the hold) skips Downed.
    const AGameStateBase* gameState = GetWorld()->GetGameState();
    if(gameState != nullptr){
        for(const APlayerState* other : gameState->PlayerArray){
            if(other != nullptr && other != player){
                return true;
            }
        }
    }
    for(const FS_PlayerSlot& slot : session->getConnectedPlayers()){
        if(slot.state == E_SlotState::Away){
            return true;
        }
    }
    return false;
}

void UCheckpointSubsystem::onHPDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message){
    APawn* pawn = Cast<APawn>(message.victim);
    if(pawn == nullptr || !UCombatLibrary::isPlayerActor(pawn) || !UDifficultySubsystem::canPlayerDie(this)){
        return;   // NPCs die in R03; on Peaceful a player never reaches here (sixth amendment)
    }
    APlayerState* player = pawn->GetPlayerState();
    if(UPlayerLifeComponent::getLifeStateOf(player) != E_PlayerLifeState::Healthy){
        return;   // immune states: R03 refused the hit already; this is a guard against a periodic effect
    }
    UDownedComponent* downed = UDownedComponent::findOn(pawn);
    if(downed != nullptr && shouldUseDowned(player)){
        downed->enterDownedState(message.instigator, message.damageTypeTag);   // 3.5
        return;
    }
    // Single-player, or a lone connected player: straight to death (3.5 DESIGN DECISION, S2-F05). Classified now as well.
    if(downed != nullptr){
        FName dungeonId;
        const E_CheckpointType checkpointType = classifyDeath(pawn, message.instigator, pawn->GetActorLocation(), dungeonId);
        downed->setClassification(checkpointType, dungeonId);
    }
    if(UCarryComponent* carry = UCarryComponent::findOn(pawn)){
        carry->interruptCarry(T_Carry_InterruptCause_Death);
    }
    UBFL_Crafting::closeSession(pawn, E_CraftingCloseReason::Died);
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    UCombatLibrary::confirmDeath(pawn, message.instigator, message.damageTypeTag);
}

void UCheckpointSubsystem::onCombatDeath(FGameplayTag channel, const FS_DeathMessage& message){
    // Section 6 replaces this body.
}
```

### CP5.4 — B19 patch: the Downed character is the revive target (CD14)

`AwakenCharacter.h`: the class line gets the two interfaces, and the overrides are declared:

```cpp
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"

class THEAWAKEN_API AAwakenCharacter : public ACharacter, public IAbilitySystemInterface, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    // ...
public:
    // ---- Doc B02 3.5: a Downed character offers Interaction.Revive to a living teammate (forwards to `downed`) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;
```

`AwakenCharacter.cpp`:

```cpp
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"

FGameplayTag AAwakenCharacter::getInteractionTag_Implementation() const{
    return T_Interaction_Revive;
}

E_InteractionKind AAwakenCharacter::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // B11's hold-to-activate pattern (3.5)
}

bool AAwakenCharacter::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return downed != nullptr && downed->canBeRevivedBy(instigator, failReason);
}

FS_InteractionPrompt AAwakenCharacter::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.Revive");   // a text key (R10 3.3)
    prompt.isHold = true;
    return prompt;
}

void AAwakenCharacter::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete (B18 3.2); nothing happens on the press itself.
}

E_InteractionLockPolicy AAwakenCharacter::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // CD14: a second reviver finds the player already up
}

bool AAwakenCharacter::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AAwakenCharacter::getInteractionPriority_Implementation() const{
    return 10;   // a teammate on the ground wins over the object behind them
}

bool AAwakenCharacter::isInteractableBy_Implementation(AActor* instigator) const{
    return downed != nullptr && downed->isDowned() && instigator != this;   // a standing character is not an interactable
}

float AAwakenCharacter::getHoldDuration_Implementation(AActor* instigator) const{
    return downed != nullptr ? downed->getReviveHoldSeconds() : 0.0f;
}

bool AAwakenCharacter::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return downed != nullptr && downed->canBeRevivedBy(instigator, failReason);   // at the start and again at completion (B11)
}

void AAwakenCharacter::onActivationComplete_Implementation(AActor* instigator){
    if(downed != nullptr){
        downed->reviveFromDowned(instigator);
    }
}
```

Check in PIE that Doc B18's focus finds the character: the capsule (or the mesh) must **overlap** `DA_InteractionSettings::interactionChannel` (`ECC_GameTraceChannel1`). B18's rule is "interactables must OVERLAP it and solids must BLOCK it": a blocking capsule would hide every interactable behind a teammate. If it does not overlap, set that response on the capsule in the constructor. A revive hold is cancelled by B18 when the reviver is hit, is Downed, leaves or moves out of range, and no progress is kept (3.5, XQ-S1-10).

### Verify (Section 5)
World tests (CP10.5) "Downed":
- `testForceCoopWithOthers = true`; an `FS_HPDepletedMessage` for the test pawn: life `Downed`, `isDowned()`, bleed-out time ≈ `bleedOutSeconds`, the carry was interrupted with `Downed`.
- `reviveFromDowned(otherPawn)`: life `Healthy`, `Checkpoint.PlayerRevived` raised with the reviver.
- Self-revive refused `NotDowned`; with the server time moved past the end (set `bleedOutSeconds` tiny and tick the world): refused `BleedOutEnded`, and the life state becomes `Dead`.
- `testForceCoopWithOthers = false`: the same message → life `Dead` at once (no Downed).
PIE listen server + client: the client is shot to 0 → Downed on both machines (the countdown is shown from `getBleedOutTimeRemaining` on the host); the host holds E on the client → revived at 30 %.

### Handoff
Doc R07 plays one Downed animation from `Checkpoint.PlayerDowned` (no ragdoll, no crawl). Doc R07 and B09 end a climb or a ride with `HealthZero` **before** Downed / death runs (3.5, A104, A117): they listen to `Combat.HPDepleted` too.

---

# SECTION 6 — Death: the Branch, the Bag, the Respawn, Arriving and Its Ladder

**Goal:** on `Combat.Death` for a player: single-player reloads; co-op classifies the death, finds the checkpoint, leaves the bag at the death spot, respawns the player into Arriving and walks the ladder until the ground is ready, then applies the respawn state, plays the vibe, asks for guards and Restrains or frees the player.
**Spec:** B02 3.1, 3.2 (the respawn state, A95 UD36, S2-F16, R04-R08-IG14/IG24), 3.4, 3.6 (Arriving, the ladder, the order of an arrival, S2-F09/F10/F11/F25/F28), 4.1 (OnCharacterDeath, ResolveRespawn, the guards, S2-F18), 10.1, 10.2 (the atomic bag move, S2-F04, S2-F30), §11.
**Depends on:** Section 5.

### The flow, stated once (10.1, 10.2, 3.6)

```
Combat.Death (player)
 ├─ single-player (offline) ──► UGameFlowSubsystem::requestReloadCurrentSlot()   stop
 └─ co-op
     1 classify (Enemy / Friendly, dungeon context)          CD5
     2 nearest checkpoint of that type in that context       3.4 (none: the ladder starts at the Save Point rung)
     3 the bag: detachBag at the usable death spot (R13 3.11 ladder); Bagless: discardBaglessItems
       (a failure is retried on later server steps up to bagDetachRetryLimit; then the player respawns with the bag kept)
     4 the player: life Arriving, a new pawn at the rung's spot (CD8), frozen and immune
     5 every arrivalCheckInterval: is the spot usable (ground streamed in)?  (CD9)
         no, and arrivalWaitSeconds passed → next rung: Save Point → game start → released free (+ immunity, error)
     6 ready: respawn state (HP ≥ 50 %, hunger/thirst ≥ 50 %, stamina full, timed effects gone, blood gone)
            vibe scene (R17) + Checkpoint.VibeSequenceStarted
            Enemy checkpoint rung, main world, not underwater, zone clear → requestGuards (B13 guardCount)
            Enemy checkpoint rung → Restrained (ring spot, facing the checkpoint)    else → Healthy
            Checkpoint.RespawnResolved (host, then the owner)
```

### CP6.1 — Header additions to `UCheckpointSubsystem`

Public:

```cpp
    // ---- Section 6: death and respawn (host) ----
    // B02 OnCharacterDeath (10.1). Called from the Combat.Death listener; also by the away-return path (CP9).
    void onCharacterDeath(APawn* deadPawn, AActor* killingInstigator);
    // B02 ResolveRespawn (10.2): the bag first, then the arrival.
    void resolveRespawn(APlayerState* player, const FS_DeathResolutionResult& result);
    // Awaken.Death.Force (Doc B22): the whole co-op flow with a chosen type and context, without a real death.
    void forceRespawn(APlayerState* player, E_CheckpointType checkpointType, FName dungeonId);
    bool isArriving(const APlayerState* player) const;
    // Tests: force single-player (true) or co-op (false). Empty = ask Doc B20.
    TOptional<bool> testForceSinglePlayer;
```

Protected:

```cpp
    struct FS_ArrivalRun{
        TWeakObjectPtr<APlayerState> player;
        FS_DeathResolutionResult result;
        E_ArrivalRung rung = E_ArrivalRung::Checkpoint;
        FVector destination = FVector::ZeroVector;
        FRotator facing = FRotator::ZeroRotator;
        double rungStartSeconds = 0.0;
        bool isUnderwater = false;
        bool hasSpawnedPawn = false;
        // The intended respawn point (A98): the chosen checkpoint, or the death spot when none exists. The Save Point rung
        // measures from it.
        FVector intendedLocation = FVector::ZeroVector;
        FTimerHandle timer;
    };

    bool isSinglePlayerSession() const;
    void tryDetachBag(TWeakObjectPtr<APlayerState> player, FS_DeathResolutionResult result, int32 attempt);
    void startArrival(APlayerState* player, const FS_DeathResolutionResult& result);
    // Fills the destination of run.rung; false when that rung has no usable spot (the caller moves on).
    bool prepareRung(FS_ArrivalRun& run);
    // CD8: a new pawn on the first rung, a teleport on later ones.
    void placePlayer(FS_ArrivalRun& run);
    void tickArrival(TWeakObjectPtr<APlayerState> player);
    void finishArrival(FS_ArrivalRun& run);
    void applyRespawnState(APlayerState* player) const;
    // CD12: players tied at, or arriving at, this checkpoint, other than `exclude`.
    int32 countTiedOrArrivingAt(const FGuid& checkpointId, const APlayerState* exclude) const;
    // CD11: an underwater checkpoint still needs ground under it (the seabed) and a free capsule (3.6, S2-F28).
    bool isUnderwaterSpotReady(const FVector& location) const;
    TMap<TWeakObjectPtr<APlayerState>, FS_ArrivalRun> arrivals;
```

### CP6.2 — Add to `CheckpointSubsystemDeath.cpp`

Replace the empty `onCombatDeath` of CP5.3, and add (with these includes):

```cpp
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "AbilityActionFramework/TimedEffectLibrary.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "SaveFramework/SavePoint.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"

namespace{
    template<typename MessageType>
    void broadcastOnHost(UWorld* world, const FGameplayTag& channel, const MessageType& message){
        if(world != nullptr && UGameplayMessageSubsystem::HasInstance(world)){
            UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
        }
    }
}

bool UCheckpointSubsystem::isSinglePlayerSession() const{
    if(testForceSinglePlayer.IsSet()){
        return testForceSinglePlayer.GetValue();
    }
    const UGameInstance* gameInstance = GetWorld() != nullptr ? GetWorld()->GetGameInstance() : nullptr;
    const USessionSubsystem* session = gameInstance != nullptr ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    return session == nullptr || !session->isCoopSession();   // CD3: offline = single-player
}

void UCheckpointSubsystem::onCombatDeath(FGameplayTag channel, const FS_DeathMessage& message){
    APawn* pawn = Cast<APawn>(message.victim);
    if(pawn != nullptr && UCombatLibrary::isPlayerActor(pawn)){
        onCharacterDeath(pawn, message.instigator);
    }
}

void UCheckpointSubsystem::onCharacterDeath(APawn* deadPawn, AActor* killingInstigator){
    APlayerState* player = deadPawn != nullptr ? deadPawn->GetPlayerState() : nullptr;
    if(player == nullptr){
        return;
    }
    // 10.1 step 1: a single-player death reloads the last save in full. Nothing else here runs.
    if(isSinglePlayerSession()){
        const UGameInstance* gameInstance = GetWorld()->GetGameInstance();
        if(UGameFlowSubsystem* gameFlow = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr){
            CHECKPOINT_LOG(Log, this, "Single-player death of %s: reloading the current slot", *GetNameSafe(player));
            gameFlow->requestReloadCurrentSlot();
        }
        return;
    }
    // 10.1 steps 2 to 4.
    FS_DeathResolutionResult result;
    result.deathLocation = deadPawn->GetActorLocation();
    // The classification made at the lethal moment wins (3.5 EVENT FLOW); a pawn without one is classified now.
    const UDownedComponent* downed = UDownedComponent::findOn(deadPawn);
    if(downed == nullptr || !downed->getClassification(result.checkpointType, result.dungeonId)){
        result.checkpointType = classifyDeath(deadPawn, killingInstigator, result.deathLocation, result.dungeonId);
    }
    const FS_CheckpointRecord* target = findNearestCheckpoint(result.deathLocation, result.checkpointType, result.dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = true;
    CHECKPOINT_LOG(Log, this, "Death of %s: %s death in %s, checkpoint %s", *GetNameSafe(player), *UEnum::GetValueAsString(result.checkpointType),
        result.dungeonId.IsNone() ? TEXT("the main world") : *result.dungeonId.ToString(), target != nullptr ? *target->checkpointId.ToString() : TEXT("none (the ladder)"));
    resolveRespawn(player, result);
}

void UCheckpointSubsystem::forceRespawn(APlayerState* player, E_CheckpointType checkpointType, FName dungeonId){
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    FS_DeathResolutionResult result;
    result.deathLocation = pawn->GetActorLocation();
    result.checkpointType = checkpointType;
    result.dungeonId = dungeonId;
    const FS_CheckpointRecord* target = findNearestCheckpoint(result.deathLocation, checkpointType, dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = true;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    resolveRespawn(player, result);
}

void UCheckpointSubsystem::resolveRespawn(APlayerState* player, const FS_DeathResolutionResult& result){
    // 10.2: the bag move comes BEFORE the teleport, so an item is never in both places nor in neither.
    tryDetachBag(player, result, 0);
}

void UCheckpointSubsystem::tryDetachBag(TWeakObjectPtr<APlayerState> playerPointer, FS_DeathResolutionResult result, int32 attempt){
    APlayerState* player = playerPointer.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    if(!UBFL_InventoryBag::hasBag(player)){
        // 10.2: dying Bagless destroys what the hold slots held (designer-confirmed, S2-F30), and the player respawns Bagless.
        const int32 destroyed = UBFL_InventoryBag::discardBaglessItems(player);
        CHECKPOINT_LOG(Log, this, "%s died Bagless: %d held item(s) destroyed", *GetNameSafe(player), destroyed);
        result.spawnDeathBag = false;
        startArrival(player, result);
        return;
    }
    // 3.6 / R13 3.11: the bag lies at the death spot if it is usable, else beside the nearest Save Point, else at the game start.
    const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(world, true, result.deathLocation, getGameStartTransform().GetLocation());
    const FVector bagSpot = UDeathBagSubsystem::snapToGround(world, spot.location);   // on the ground, not at capsule height
    const FS_BagDetachResult detached = UBFL_InventoryBag::detachBag(player, bagSpot);
    if(detached.failReason.IsValid()){
        // S2-F04: only a server fault can fail this atomic step. R01 already deleted what step 1 created. Retry on later steps.
        if(attempt < UDA_CheckpointRules::get()->bagDetachRetryLimit){
            FTimerDelegate retry = FTimerDelegate::CreateUObject(this, &UCheckpointSubsystem::tryDetachBag, playerPointer, result, attempt + 1);
            world->GetTimerManager().SetTimerForNextTick(retry);
            return;
        }
        CHECKPOINT_LOG(Error, this, "%s: the bag could not be detached (%s) after %d tries: the player respawns with the bag kept", *GetNameSafe(player), *detached.failReason.ToString(), attempt + 1);
        result.spawnDeathBag = false;
        startArrival(player, result);
        return;
    }
    FS_DeathBagSpawnedMessage message;
    message.bagId = detached.bagId;
    message.ownerCharacterId = UPlayerInventoryComponent::findFor(player) != nullptr ? UPlayerInventoryComponent::findFor(player)->getCharacterId() : FGuid();
    message.location = bagSpot;
    broadcastOnHost(world, T_Checkpoint_DeathBagSpawned, message);   // A89: server, then the owner
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->clientDeathBagSpawned(message.bagId, message.ownerCharacterId, message.location);
    }
    startArrival(player, result);
}

void UCheckpointSubsystem::startArrival(APlayerState* player, const FS_DeathResolutionResult& result){
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    FS_ArrivalRun& run = arrivals.Add(player);
    run.player = player;
    run.result = result;
    const FS_CheckpointRecord* intended = findRecord(result.targetCheckpointId);
    run.intendedLocation = intended != nullptr ? intended->transform.GetLocation() : result.deathLocation;
    // 3.4: no checkpoint of the type (cannot happen once the data check passes) starts the ladder at the Save Point rung.
    run.rung = result.targetCheckpointId.IsValid() ? E_ArrivalRung::Checkpoint : E_ArrivalRung::SavePoint;
    while(run.rung != E_ArrivalRung::Released && !prepareRung(run)){
        run.rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run.rung) + 1);
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Arriving);   // frozen, immune, no input but pause and chat (3.6)
    }
    if(run.rung == E_ArrivalRung::Released){
        finishArrival(run);
        return;
    }
    placePlayer(run);
    const TWeakObjectPtr<APlayerState> playerPointer = player;
    world->GetTimerManager().SetTimer(run.timer, FTimerDelegate::CreateUObject(this, &UCheckpointSubsystem::tickArrival, playerPointer),
        UDA_CheckpointRules::get()->arrivalCheckInterval, true);
}

bool UCheckpointSubsystem::prepareRung(FS_ArrivalRun& run){
    UWorld* world = GetWorld();
    run.isUnderwater = false;
    switch(run.rung){
        case E_ArrivalRung::Checkpoint:{
            const FS_CheckpointRecord* record = findRecord(run.result.targetCheckpointId);
            if(record == nullptr){
                return false;
            }
            const UDA_CheckpointVibeDefinition* vibe = record->vibe.LoadSynchronous();
            FTransform spot = vibe != nullptr ? vibe->spawnOffset * record->transform : record->transform;
            run.isUnderwater = vibe != nullptr && vibe->isUnderwater;
            if(run.result.checkpointType == E_CheckpointType::Enemy){
                // CD12: every player tied at (or arriving at) this checkpoint gets the next spot of a ring around the escape
                // post, facing it; simultaneous deaths count too (S2-F18).
                const int32 index = countTiedOrArrivingAt(record->checkpointId, run.player.Get());
                const float angle = (index % 6) * 60.0f;
                const float radius = UDA_CheckpointRules::get()->restrainSpacing * (1 + index / 6);
                spot.AddToTranslation(FRotator(0.0f, angle, 0.0f).Vector() * radius);
                run.facing = (record->transform.GetLocation() - spot.GetLocation()).GetSafeNormal2D().Rotation();
            }else{
                run.facing = spot.Rotator();
            }
            run.destination = spot.GetLocation();
            return true;   // whether the spot is usable is decided by the wait (tickArrival), every tick
        }
        case E_ArrivalRung::SavePoint:{
            // The nearest Save Point in a straight line (ties to the earliest placed), then a usable spot around it (R13 3.11).
            TArray<FS_GameFlowSpotCandidate> candidates;
            for(TActorIterator<ASavePoint> iterator(world); iterator; ++iterator){
                FS_GameFlowSpotCandidate candidate;
                candidate.location = iterator->GetActorLocation();
                candidate.placementOrder = iterator->placementOrder;
                candidates.Add(candidate);
            }
            // A98: measured from the intended respawn point, not from the death.
            const int32 nearest = FGameFlowSafeSpot::pickNearest(candidates, run.intendedLocation);
            if(nearest == INDEX_NONE){
                return false;
            }
            run.facing = FRotator::ZeroRotator;
            return FGameFlowSafeSpot::findUsableAround(world, candidates[nearest].location, run.destination);
        }
        case E_ArrivalRung::GameStart:{
            const FTransform gameStart = getGameStartTransform();
            run.facing = gameStart.Rotator();
            FVector grounded;
            if(FGameFlowSafeSpot::isUsable(world, gameStart.GetLocation(), grounded)){
                run.destination = grounded;
                return true;
            }
            run.destination = gameStart.GetLocation();   // not streamed in yet: the wait decides
            return true;
        }
        case E_ArrivalRung::Released:{
            return true;
        }
    }
    return false;
}

void UCheckpointSubsystem::placePlayer(FS_ArrivalRun& run){
    APlayerState* player = run.player.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    run.rungStartSeconds = world->GetRealTimeSeconds();
    run.result.respawnLocation = run.destination;
    run.result.arrivalRung = run.rung;
    AController* controller = player->GetOwningController();
    AGameModeBase* gameMode = world->GetAuthGameMode();
    // The capsule centre above the spot (the spot is a ground point); tickArrival snaps to the real ground when it is ready.
    const UAwakenGameFlowSettings* spotSettings = UAwakenGameFlowSettings::get();
    const FVector standing = run.destination + FVector(0.0f, 0.0f, spotSettings->spotCapsuleHalfHeight + spotSettings->spotClearance);
    if(!run.hasSpawnedPawn && controller != nullptr && gameMode != nullptr){
        // CD8: a new pawn. The old body stays a moment as the corpse (Doc R07's ragdoll), then goes.
        if(APawn* oldPawn = controller->GetPawn()){
            controller->UnPossess();
            oldPawn->SetLifeSpan(FMath::Max(0.1f, UDA_CheckpointRules::get()->deadBodyLingerSeconds));
        }
        gameMode->RestartPlayerAtTransform(controller, FTransform(run.facing, standing));
        run.hasSpawnedPawn = true;
    }else if(APawn* pawn = player->GetPawn()){
        pawn->TeleportTo(standing, run.facing, false, true);   // a later rung, a test, or a pawn without controller
        if(AController* pawnController = pawn->GetController()){
            pawnController->SetControlRotation(run.facing);
        }
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->applyMovementLock();   // the new pawn starts frozen too
    }
}

void UCheckpointSubsystem::tickArrival(TWeakObjectPtr<APlayerState> playerPointer){
    FS_ArrivalRun* run = arrivals.Find(playerPointer);
    UWorld* world = GetWorld();
    if(run == nullptr || world == nullptr){
        return;
    }
    if(!playerPointer.IsValid()){
        world->GetTimerManager().ClearTimer(run->timer);
        arrivals.Remove(playerPointer);   // left during the arrival: B20 owns what happens next
        return;
    }
    // CD9: the area is ready when the spot is usable (ground streamed in, nothing overlapping). An underwater checkpoint is
    // exempt from the water rule only: it waits for the seabed and a free capsule the same way (CD11).
    FVector grounded = run->destination;
    const bool ready = run->isUnderwater ? isUnderwaterSpotReady(run->destination) : FGameFlowSafeSpot::isUsable(world, run->destination, grounded);
    if(ready){
        world->GetTimerManager().ClearTimer(run->timer);
        if(!run->isUnderwater){
            if(APawn* pawn = playerPointer->GetPawn()){
                pawn->TeleportTo(grounded, run->facing, false, true);   // standing on the real ground, not in it (B06 answers the capsule centre)
            }
        }
        finishArrival(*run);
        return;
    }
    if(world->GetRealTimeSeconds() - run->rungStartSeconds < UDA_CheckpointRules::get()->arrivalWaitSeconds){
        return;
    }
    // 3.6: the wait has an exit. The next rung, each with the same test and the same limit.
    CHECKPOINT_LOG(Warning, this, "%s: rung %s not ready after %.0f s, moving on", *GetNameSafe(playerPointer.Get()), *UEnum::GetValueAsString(run->rung), UDA_CheckpointRules::get()->arrivalWaitSeconds);
    run->rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run->rung) + 1);
    while(run->rung != E_ArrivalRung::Released && !prepareRung(*run)){
        run->rung = static_cast<E_ArrivalRung>(static_cast<uint8>(run->rung) + 1);
    }
    if(run->rung == E_ArrivalRung::Released){
        world->GetTimerManager().ClearTimer(run->timer);
        finishArrival(*run);
        return;
    }
    placePlayer(*run);
}

void UCheckpointSubsystem::applyRespawnState(APlayerState* player) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    // 3.2 (A95 UD36, S2-F16): minimums. Raised if lower, never lowered.
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
        const float minimumHP = vitals->getMaxHP() * rules->respawnHealthPercent / 100.0f;
        if(vitals->getCurrentHP() < minimumHP){
            UStatsLibrary::modifyHP(pawn, minimumHP - vitals->getCurrentHP(), T_Checkpoint_Source_Respawn, nullptr);
        }
        UStatsLibrary::setStamina(pawn, vitals->getMaxStamina());   // full (R04-R08-IG14)
    }
    // Hunger and thirst at least RespawnMeterPercent, blood removed; Illness and Fatigue unchanged (A96). Needs the B03 patch of CP6.3.
    USurvivalMeterComponent* meters = player->FindComponentByClass<USurvivalMeterComponent>();
    if(meters == nullptr){
        meters = pawn->FindComponentByClass<USurvivalMeterComponent>();
    }
    if(meters != nullptr){
        meters->applyRespawnState(rules->respawnMeterPercent);
    }
    UTimedEffectLibrary::clearTimedEffects(pawn);   // keeps the tier debuffs B03 re-derives (R04-R08-IG24)
    if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
        combat->resetLifeState();   // the next death can be confirmed
    }
}

int32 UCheckpointSubsystem::countTiedOrArrivingAt(const FGuid& checkpointId, const APlayerState* exclude) const{
    int32 count = 0;
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    if(gameState != nullptr){
        for(const APlayerState* other : gameState->PlayerArray){
            const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(other);
            if(other != exclude && life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained && life->getRestrainedCheckpointId() == checkpointId){
                count++;
            }
        }
    }
    for(const TPair<TWeakObjectPtr<APlayerState>, FS_ArrivalRun>& entry : arrivals){
        if(entry.Key.Get() != exclude && entry.Value.rung == E_ArrivalRung::Checkpoint && entry.Value.result.targetCheckpointId == checkpointId
            && entry.Value.result.checkpointType == E_CheckpointType::Enemy){
            count++;   // a simultaneous death already holds a ring spot
        }
    }
    return count;
}

bool UCheckpointSubsystem::isUnderwaterSpotReady(const FVector& location) const{
    UWorld* world = GetWorld();
    if(world == nullptr){
        return false;
    }
    // The seabed: static ground below the spot (water bodies have no collision unless frozen).
    FHitResult hit;
    const FCollisionQueryParams params(SCENE_QUERY_STAT(CheckpointSeabed), false);
    if(!world->LineTraceSingleByChannel(hit, location + FVector(0.0f, 0.0f, 50.0f), location - FVector(0.0f, 0.0f, 5000.0f), ECC_WorldStatic, params)){
        return false;   // not streamed in yet
    }
    // And nothing solid (a building piece) where the player will float.
    return !world->OverlapAnyTestByChannel(location, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeCapsule(34.0f, 88.0f), params);
}

bool UCheckpointSubsystem::isArriving(const APlayerState* player) const{
    return arrivals.Contains(const_cast<APlayerState*>(player));
}

void UCheckpointSubsystem::finishArrival(FS_ArrivalRun& run){
    APlayerState* player = run.player.Get();
    UWorld* world = GetWorld();
    if(player == nullptr || world == nullptr){
        return;
    }
    const UDA_CheckpointRules* rules = UDA_CheckpointRules::get();
    FS_DeathResolutionResult result = run.result;
    result.arrivalRung = run.rung;
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    applyRespawnState(player);

    if(run.rung == E_ArrivalRung::Released){
        // 3.6: released free, immune for a short data time, and an error logged. No guards.
        CHECKPOINT_LOG(Error, this, "%s: no rung of the arrival ladder became ready: released free", *GetNameSafe(player));
        if(life != nullptr){
            life->setLifeState(E_PlayerLifeState::Healthy);
            life->grantTemporaryImmunity(rules->releaseImmuneSeconds);
        }
    }else if(run.rung == E_ArrivalRung::Checkpoint){
        const FS_CheckpointRecord* record = findRecord(result.targetCheckpointId);
        const UDA_CheckpointVibeDefinition* vibe = record != nullptr ? record->vibe.LoadSynchronous() : nullptr;
        // The vibe: a Doc R17 scene with source Cinematic.Source.Checkpoint, and the message for camera, animation, audio.
        if(vibe != nullptr){
            if(vibe->sceneTag.IsValid()){
                if(UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this)){
                    cinematic->playScene(vibe->sceneTag, player, T_Cinematic_Source_Checkpoint);
                }
            }
            FS_VibeSequenceMessage vibeMessage;
            vibeMessage.player = player;
            vibeMessage.vibeTag = vibe->vibeTag;
            broadcastOnHost(world, T_Checkpoint_VibeSequenceStarted, vibeMessage);
            if(life != nullptr){
                life->clientVibeSequenceStarted(vibe->vibeTag);
            }
        }
        if(record != nullptr && result.checkpointType == E_CheckpointType::Enemy){
            // 4.1 / 3.6 step 3: guards while the player is still frozen and immune. Never in a dungeon, never underwater,
            // only when the zone record says the base is clear. The count is GuardCount alone (S2-F29).
            const bool isUnderwater = vibe != nullptr && vibe->isUnderwater;
            UObject* guards = UInventoryServices::get(this) != nullptr ? UInventoryServices::get(this)->getSeam(UBPI_CheckpointGuardService::StaticClass()) : nullptr;
            if(guards != nullptr && record->dungeonId.IsNone() && !isUnderwater && IBPI_CheckpointGuardService::Execute_isZoneClear(guards, record->zoneId)){
                const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
                const UDifficultyProfile* profile = difficulty != nullptr ? difficulty->getProfile() : nullptr;
                const int32 count = profile != nullptr ? profile->guardCount : 0;
                const int32 spawned = count > 0 ? IBPI_CheckpointGuardService::Execute_requestGuards(guards, record->checkpointId, record->zoneId, player, count, run.destination) : 0;
                CHECKPOINT_LOG(Log, this, "Guards at %s: %d requested, %d spawned", *record->checkpointId.ToString(), count, spawned);   // 0 spawned is valid (S2-F25)
            }
            if(life != nullptr){
                life->setLifeState(E_PlayerLifeState::Restrained, nullptr, record->checkpointId);   // 4.5; escape hold of Section 7
            }
        }else if(life != nullptr){
            life->setLifeState(E_PlayerLifeState::Healthy);   // a Friendly checkpoint: Arriving, then free (S2-F11)
        }
    }else if(life != nullptr){
        life->setLifeState(E_PlayerLifeState::Healthy);   // a Save Point or the game start: free, no guards, no escape (S2-F10)
    }

    FS_RespawnResolvedMessage message;
    message.player = player;
    message.result = result;
    broadcastOnHost(world, T_Checkpoint_RespawnResolved, message);
    if(life != nullptr){
        life->clientRespawnResolved(result);
    }
    CHECKPOINT_LOG(Log, this, "%s respawned at rung %s", *GetNameSafe(player), *UEnum::GetValueAsString(result.arrivalRung));
    arrivals.Remove(run.player);   // `run` is invalid after this line
}
```

> `FTimerDelegate::CreateUObject` with payload arguments (`playerPointer, result, attempt + 1`) needs the payload types to be copyable: `TWeakObjectPtr`, the struct and an `int32` are. `SetTimerForNextTick` gives the "following server steps" of S2-F04.

### CP6.3 — B03 patch: the meters are minimums (CD20)

`SurvivalMeterComponent.cpp`, `applyRespawnState`:

```cpp
        // Doc B02 3.2 (S2-F16): a minimum, never lowered: a player who dies with full hunger keeps it.
        const float target = definition->maxValue * FMath::Clamp(hungerThirstPercent, 0.0f, 100.0f) / 100.0f;
        meters[index].currentValue = FMath::Max(meters[index].currentValue, target);
```

Tell the B03 owner (Mohamed) — the header comment "set to this percent" changes to "raised to at least this percent".

### Verify (Section 6)
World tests (CP10.5) "Respawn":
- `testForceSinglePlayer = true`: a `Combat.Death` for the test pawn calls the reload (the test checks the log line; no bag, no teleport).
- Co-op, two Friendly checkpoints at 10 m and 30 m, death by thirst (no instigator) at the origin: the bag record exists at the death spot with the hotbar snapshot, the player is Bagless, the pawn is at the 10 m checkpoint, life `Healthy`, `Checkpoint.RespawnResolved` with `arrivalRung = Checkpoint`.
- Killed by an enemy (the combat stub says `isEnemy`): the Enemy checkpoint is chosen; life `Restrained` with that checkpoint's id; the guard stub got one request with B13's count (2 on Normal).
- A dungeon box around the death: Enemy and the dungeon's own checkpoint, and no guard request.
- Dying Bagless: no bag record; the hold slots were emptied (`discardBaglessItems`).
- `bagDetachRetryLimit = 1` and R01's test hook failing step 1: after the retry the player respawns, the bag is kept, one error logged.
- A checkpoint placed over nothing (no ground) with `arrivalWaitSeconds` tiny: the player ends at the Save Point rung, then (no Save Point) at the game start, then `Released` with the immunity tag for `releaseImmuneSeconds`.

### Handoff
B17 builds the death / respawn screen from `Checkpoint.RespawnResolved` (round 4: no special UI for dungeons or cleared bases). R17 plays the vibe scene.

---

# SECTION 7 — Restrained and the Escape

**Goal:** a player Restrained at an Enemy checkpoint cannot be hurt, has frozen meters, and breaks free with a 3-second hold on the checkpoint; letting go keeps no progress.
**Spec:** B02 3.2 (escape hold, S2-F24), 4.5 (S2-F08, S2-F27), §6 `Interaction.Escape`, §9 (PlayerRestrained, EscapeCompleted); amendment Q1–Q21; Doc B18 3.5 (Escape is exempt from the Incapacitated block).
**Depends on:** Section 6.

Most of Restrained already works: the life state gives the tag (no damage in R03, no ability in R04, no interaction but Escape in B18), the movement lock, and B03 freezes the meters while Restrained (its code already checks `E_PlayerLifeState::Restrained`). This section adds the hold (CD13).

### CP7.1 — `ACheckpointActor` becomes the escape target (header additions)

```cpp
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"

UCLASS(Blueprintable)
class THEAWAKEN_API ACheckpointActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    // ...
public:
    // ---- Doc B02 4.5: Interaction.Escape for the player Restrained HERE (CD13) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

private:
    bool isRestrainedHere(const AActor* instigator) const;
```

### CP7.2 — Bodies (`CheckpointActor.cpp`)

```cpp
#include "CheckpointRespawnFramework/DA_CheckpointVibeDefinition.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

bool ACheckpointActor::isRestrainedHere(const AActor* instigator) const{
    const APawn* pawn = Cast<APawn>(instigator);
    const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    return life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained && life->getRestrainedCheckpointId() == checkpointId;
}

FGameplayTag ACheckpointActor::getInteractionTag_Implementation() const{
    return T_Interaction_Escape;   // exempt from the Incapacitated block (Doc B18 3.5)
}

E_InteractionKind ACheckpointActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // a HOLD, letting go keeps no progress (4.5, S2-F08)
}

bool ACheckpointActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!isRestrainedHere(instigator)){
        failReason = T_Checkpoint_FailReason_NotRestrainedHere;
        return false;
    }
    return true;
}

FS_InteractionPrompt ACheckpointActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.Escape");   // a text key (R10 3.3); E is the designer's example key
    prompt.isHold = true;
    return prompt;
}

void ACheckpointActor::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy ACheckpointActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // several players may be tied at one checkpoint; each escapes for themselves
}

bool ACheckpointActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;   // "AI aware of the escape, if wanted" (§9): a later choice; B12 can listen to Checkpoint.EscapeCompleted
}

int32 ACheckpointActor::getInteractionPriority_Implementation() const{
    return 100;   // the only thing a Restrained player can do
}

bool ACheckpointActor::isInteractableBy_Implementation(AActor* instigator) const{
    return isRestrainedHere(instigator);   // invisible to everybody else
}

float ACheckpointActor::getHoldDuration_Implementation(AActor* instigator) const{
    const UDA_CheckpointVibeDefinition* definition = vibe.LoadSynchronous();
    return definition != nullptr ? definition->escapeHoldSeconds : 3.0f;   // designer-confirmed 3 s
}

bool ACheckpointActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return canInteract_Implementation(instigator, failReason);
}

void ACheckpointActor::onActivationComplete_Implementation(AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    if(life != nullptr && isRestrainedHere(instigator)){
        life->setLifeState(E_PlayerLifeState::Healthy);   // 4.5: Healthy again; Checkpoint.EscapeCompleted on every machine
    }
}
```

Content: give each Enemy checkpoint's `escapeTarget` a visible post mesh (a stake, a cage door) within Doc B18's interaction range of the ring spots (`restrainSpacing` 120 cm keeps up to six players inside the default 250 cm).

### Verify (Section 7)
- World test "Escape": a player set Restrained at checkpoint A: `isInteractableBy` true for that pawn on A, false on checkpoint B and for any other pawn; `onActivationComplete` → `Healthy` and `Checkpoint.EscapeCompleted`.
- PIE: after an enemy death the player wakes tied, the prompt shows only for them, the hold takes 3 s, letting go at 2 s and holding again starts from 0; while tied an enemy's hit does nothing and the hunger value does not move.

### Handoff
Doc R07 plays `restrainPose` / `escapeAnimation` from `Checkpoint.PlayerRestrained` / `Checkpoint.EscapeCompleted`.

---

# SECTION 8 — The Death Bag: Registry, Actor, Pick-Up, Settling

**Goal:** the bag records R01 creates through `IBPI_BagActorService` live in a host registry keyed by bag and owner; each record has a loaded view, `ADeathBagActor`, that only the owner can pick up with a hold; a bag whose ground goes away settles straight down once.
**Spec:** B02 3.2 (the bag: gear, hotbar snapshot, Axe and map; owner-only marker), 3.6 (the record "lives in a persistent registry keyed by owner, never in a sub-level actor"; settling, S2-F17; never expires), 4.3 (not a container; one interaction: the owner's pick-up hold, S2-F02), §11 (existence, place and owner replicate; contents do not, Q-S2-05); amendment Q1–Q21 (owner-only hold; gear re-equips in its slots); Doc R01 3.8.
**Depends on:** Section 7.

### What R01 already does (and what it calls)

`UBFL_InventoryBag::detachBag` (R01) releases staged items, then calls `createBag` (step 1), releases worn gear through Doc R05 (step 2), moves everything in memory (step 3) and ends with `setBagContents`. `reattachBag` checks the owner, gives the inventory back, re-equips gear "in the places it occupied" (R05) and restores the hotbar, then calls `deleteBag`. `startNewCharacter` calls `removeBagsOwnedBy` and destroys the inventories it gets back. **This section is only the service those calls reach, and the actor.**

### Files

```
Public/CheckpointRespawnFramework/DeathBagSubsystem.h     Private/.../DeathBagSubsystem.cpp   (the CP4.4 shell is filled)
Public/CheckpointRespawnFramework/DeathBagActor.h         (exists, empty)   Private/.../DeathBagActor.cpp
```

### CP8.1 — `UDeathBagSubsystem` (CD18)

`Public/CheckpointRespawnFramework/DeathBagSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "DeathBagSubsystem.generated.h"

class ADeathBagActor;

// B02 3.6: the persistent registry of bags lying in the world, on the host. A record is the truth; ADeathBagActor is its
// loaded view. UCheckpointServices' bridges make this the real IBPI_BagActorService (R01) and IBPI_SaveBagProvider (R13).
UCLASS()
class THEAWAKEN_API UDeathBagSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UDeathBagSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type worldType) const override;
    virtual void Deinitialize() override;

    // ---- IBPI_BagActorService (Doc R01) ----
    bool createBag(const FGuid& bagId, const FGuid& ownerCharacterId, const FVector& location);
    void setBagContents(const FGuid& bagId, const FS_BagContents& contents);
    FS_BagInfo findBag(const FGuid& bagId) const;
    FS_BagInfo findBagOwnedBy(const FGuid& ownerCharacterId) const;
    // Removes the record and the view. The inventory is NOT touched: R01 owns it.
    void deleteBag(const FGuid& bagId);
    // A fresh character (R01 3.8, EX7): every bag of that character goes for good. Returns their inventory ids for R01.
    TArray<FGuid> removeBagsOwnedBy(const FGuid& ownerCharacterId);

    // ---- IBPI_SaveBagProvider (Doc R13) ----
    void getBagRecordsForSave(TArray<FS_BagRecord>& outBags) const;
    // World restore step 11 (Doc B06): replaces the registry with the file's bags and spawns their views.
    void restoreBagRecords(const TArray<FS_BagRecord>& bags);

    // ---- views (TEMPORARY like Doc B01 BD25: every area counts as loaded until the Doc02 18.1 streaming exists) ----
    ADeathBagActor* findView(const FGuid& bagId) const;
    const TMap<FGuid, FS_BagInfo>& getBags() const;

    // ---- 3.6 settling (S2-F17). Doc B01 (a piece removed) and Doc B14 (ice thawed) call this. Host. ----
    // A bag whose support went away settles straight down once; over water or lava it moves by the ladder of R13 3.11.
    void resettleBagsNear(const FVector& location, float radius);
    void resettleBag(const FGuid& bagId);

    // B06's usable-spot functions answer the CAPSULE centre of a player (ground + half height + clearance). A bag lies ON the
    // ground (S2-F17 "never floats"): this traces down from such a spot to the ground under it.
    static FVector snapToGround(const UWorld* world, const FVector& location);

protected:
    ADeathBagActor* spawnView(const FS_BagInfo& info);
    void removeView(const FGuid& bagId);

    UPROPERTY() TMap<FGuid, FS_BagInfo> bags;
    TMap<FGuid, TWeakObjectPtr<ADeathBagActor>> views;
};
```

`Private/CheckpointRespawnFramework/DeathBagSubsystem.cpp`

```cpp
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/DeathBagActor.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "StructUtils/InstancedStruct.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"

UDeathBagSubsystem* UDeathBagSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UDeathBagSubsystem>() : nullptr;
}

bool UDeathBagSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const{
    return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UDeathBagSubsystem::Deinitialize(){
    bags.Reset();
    views.Reset();
    Super::Deinitialize();
}

bool UDeathBagSubsystem::createBag(const FGuid& bagId, const FGuid& ownerCharacterId, const FVector& location){
    if(!UBFL_Inventory::isServerWorld(this) || !bagId.IsValid() || bags.Contains(bagId)){
        return false;
    }
    // 10.2 step 1: the record and its actor first (empty), so the move that follows always has a place to go.
    FS_BagInfo info;
    info.isValid = true;
    info.bagId = bagId;
    info.ownerCharacterId = ownerCharacterId;
    info.location = location;
    bags.Add(bagId, info);
    if(spawnView(info) == nullptr && GetWorld() != nullptr){
        bags.Remove(bagId);
        return false;   // R01 deletes what it created and the detach fails atomically (S2-F04)
    }
    CHECKPOINT_LOG(Log, this, "Bag %s of character %s lies at %s", *bagId.ToString(), *ownerCharacterId.ToString(), *location.ToCompactString());
    return true;
}

void UDeathBagSubsystem::setBagContents(const FGuid& bagId, const FS_BagContents& contents){
    if(FS_BagInfo* info = bags.Find(bagId)){
        info->contents = contents;   // host only; the actor never replicates contents (Q-S2-05)
    }
}

FS_BagInfo UDeathBagSubsystem::findBag(const FGuid& bagId) const{
    const FS_BagInfo* info = bags.Find(bagId);
    return info != nullptr ? *info : FS_BagInfo();
}

FS_BagInfo UDeathBagSubsystem::findBagOwnedBy(const FGuid& ownerCharacterId) const{
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(entry.Value.ownerCharacterId == ownerCharacterId){
            return entry.Value;
        }
    }
    return FS_BagInfo();
}

void UDeathBagSubsystem::deleteBag(const FGuid& bagId){
    bags.Remove(bagId);
    removeView(bagId);
}

TArray<FGuid> UDeathBagSubsystem::removeBagsOwnedBy(const FGuid& ownerCharacterId){
    TArray<FGuid> inventoryIds;
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(entry.Value.ownerCharacterId == ownerCharacterId){
            doomed.Add(entry.Key);
            inventoryIds.Add(entry.Value.contents.inventoryId);
        }
    }
    for(const FGuid& bagId : doomed){
        deleteBag(bagId);   // removed completely (fifth amendment, EX7): nobody else may ever pick it up
    }
    return inventoryIds;
}

void UDeathBagSubsystem::getBagRecordsForSave(TArray<FS_BagRecord>& outBags) const{
    // §12: every unclaimed bag with its owner's identity (a CharacterID, A94), so a non-host's bag survives the host reloading.
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        FS_BagRecord record;
        record.bagID = entry.Value.bagId;
        record.ownerCharacterID = entry.Value.ownerCharacterId;
        record.location = entry.Value.location;
        record.contents = FInstancedStruct::Make(entry.Value.contents);
        outBags.Add(record);
    }
}

void UDeathBagSubsystem::restoreBagRecords(const TArray<FS_BagRecord>& records){
    TArray<FGuid> existing;
    bags.GetKeys(existing);
    for(const FGuid& bagId : existing){
        deleteBag(bagId);
    }
    for(const FS_BagRecord& record : records){
        const FS_BagContents* contents = record.contents.GetPtr<FS_BagContents>();   // GetPtr: a renamed struct is skipped, never a crash
        if(contents == nullptr){
            CHECKPOINT_LOG(Warning, this, "Restore: bag %s has no readable contents and is skipped", *record.bagID.ToString());
            continue;
        }
        FS_BagInfo info;
        info.isValid = true;
        info.bagId = record.bagID;
        info.ownerCharacterId = record.ownerCharacterID;
        info.location = record.location;
        info.contents = *contents;
        bags.Add(info.bagId, info);
        spawnView(info);
    }
    CHECKPOINT_LOG(Log, this, "Bags restored: %d", bags.Num());
}

ADeathBagActor* UDeathBagSubsystem::spawnView(const FS_BagInfo& info){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return nullptr;
    }
    removeView(info.bagId);
    const FTransform transform(info.location);
    ADeathBagActor* actor = world->SpawnActorDeferred<ADeathBagActor>(ADeathBagActor::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->setup(info.bagId, info.ownerCharacterId);
    actor->FinishSpawning(transform);
    views.Add(info.bagId, actor);
    return actor;
}

void UDeathBagSubsystem::removeView(const FGuid& bagId){
    TWeakObjectPtr<ADeathBagActor> actor;
    if(views.RemoveAndCopyValue(bagId, actor) && actor.IsValid()){
        actor->Destroy();
    }
}

ADeathBagActor* UDeathBagSubsystem::findView(const FGuid& bagId) const{
    const TWeakObjectPtr<ADeathBagActor>* found = views.Find(bagId);
    return found != nullptr ? found->Get() : nullptr;
}

const TMap<FGuid, FS_BagInfo>& UDeathBagSubsystem::getBags() const{
    return bags;
}

void UDeathBagSubsystem::resettleBagsNear(const FVector& location, float radius){
    TArray<FGuid> nearby;
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(FVector::DistSquared(entry.Value.location, location) <= FMath::Square(radius)){
            nearby.Add(entry.Key);
        }
    }
    for(const FGuid& bagId : nearby){
        resettleBag(bagId);
    }
}

void UDeathBagSubsystem::resettleBag(const FGuid& bagId){
    FS_BagInfo* info = bags.Find(bagId);
    UWorld* world = GetWorld();
    if(info == nullptr || world == nullptr){
        return;
    }
    // S2-F17: static; if what it rests on went away it settles straight DOWN once, never floats or slides.
    FHitResult hit;
    FCollisionQueryParams params(SCENE_QUERY_STAT(DeathBagSettle), false, findView(bagId));
    const FVector start = info->location + FVector(0.0f, 0.0f, 20.0f);
    const FVector end = info->location - FVector(0.0f, 0.0f, 100000.0f);
    FVector wanted = world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params) ? hit.ImpactPoint : info->location;
    // Over water or lava (or no ground at all): the nearest valid ground within bagResettleRadius (S2-F17), else the ladder of
    // the drop (R13 3.11: the nearest Save Point, then the game start).
    FVector usable;
    FVector settled = wanted;
    if(!FGameFlowSafeSpot::isUsable(world, wanted, usable)){
        bool found = false;
        const float radius = UDA_CheckpointRules::get()->bagResettleRadius;
        for(float ring = 100.0f; ring <= radius && !found; ring += 100.0f){
            for(int32 step = 0; step < 8 && !found; step++){
                const FVector candidate = wanted + FRotator(0.0f, step * 45.0f, 0.0f).Vector() * ring;
                found = FGameFlowSafeSpot::isUsable(world, candidate, usable);
            }
        }
        if(!found){
            const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
            const FVector gameStart = checkpoints != nullptr ? checkpoints->getGameStartTransform().GetLocation() : FVector::ZeroVector;
            usable = FGameFlowSafeSpot::resolve(world, true, wanted, gameStart).location;
        }
        settled = snapToGround(world, usable);
    }
    if(!settled.Equals(info->location, 1.0f)){
        info->location = settled;
        if(ADeathBagActor* actor = findView(bagId)){
            actor->SetActorLocation(settled);
        }
        CHECKPOINT_LOG(Log, this, "Bag %s settled at %s", *bagId.ToString(), *settled.ToCompactString());
    }
}

FVector UDeathBagSubsystem::snapToGround(const UWorld* world, const FVector& location){
    if(world == nullptr){
        return location;
    }
    FHitResult hit;
    const FCollisionQueryParams params(SCENE_QUERY_STAT(DeathBagGround), false);
    const FVector start = location + FVector(0.0f, 0.0f, 20.0f);
    const FVector end = location - FVector(0.0f, 0.0f, 100000.0f);
    return world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params) ? hit.ImpactPoint : location;
}
```

### CP8.2 — `ADeathBagActor` (B02 4.3)

`Public/CheckpointRespawnFramework/DeathBagActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableHoldToActivate.h"
#include "DeathBagActor.generated.h"

class UStaticMeshComponent;

// B02 4.3: the loaded view of one bag lying in the world. Not a container: its one interaction is the owner's pick-up
// hold. Everyone sees it; only the owner gets a prompt. Existence, place and owner id replicate; contents never do (Q-S2-05).
UCLASS(Blueprintable)
class THEAWAKEN_API ADeathBagActor : public AActor, public IBPI_Interactable, public IBPI_InteractableHoldToActivate{
    GENERATED_BODY()

public:
    ADeathBagActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Host, before FinishSpawning.
    void setup(const FGuid& newBagId, const FGuid& newOwnerCharacterId);

    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getBagId() const;
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") FGuid getOwnerCharacterId() const;
    // CD23: Doc B17 draws the faint owner-only marker when this is true on the local machine.
    UFUNCTION(BlueprintPure, Category = "Awaken|Checkpoint") bool isOwnedByLocalPlayer() const;
    bool isOwnedBy(const AActor* instigator) const;

    // ---- IBPI_Interactable / IBPI_InteractableHoldToActivate: the owner's pick-up hold ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;
    virtual float getHoldDuration_Implementation(AActor* instigator) const override;
    virtual bool canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual void onActivationComplete_Implementation(AActor* instigator) override;

protected:
    UPROPERTY(VisibleAnywhere, Category = "Checkpoint") TObjectPtr<UStaticMeshComponent> mesh;
    UPROPERTY(Replicated) FGuid bagId;
    UPROPERTY(Replicated) FGuid ownerCharacterId;
};
```

`Private/CheckpointRespawnFramework/DeathBagActor.cpp`

```cpp
#include "CheckpointRespawnFramework/DeathBagActor.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace{
    FGuid characterIdOf(const AActor* actor){
        const APawn* pawn = Cast<APawn>(actor);
        const APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : Cast<APlayerState>(actor);
        const UPlayerInventoryComponent* inventory = player != nullptr ? UPlayerInventoryComponent::findFor(player) : nullptr;
        return inventory != nullptr ? inventory->getCharacterId() : FGuid();
    }
}

ADeathBagActor::ADeathBagActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(true);   // a settle moves it (rare); the place replicates (§11)
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    // Static (S2-F17): no physics. Focusable by Doc B18 (interactionChannel), blocks nothing else.
    mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
    mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // "interactables must OVERLAP it" (DA_InteractionSettings)
}

void ADeathBagActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ADeathBagActor, bagId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ADeathBagActor, ownerCharacterId, COND_InitialOnly);
}

void ADeathBagActor::setup(const FGuid& newBagId, const FGuid& newOwnerCharacterId){
    bagId = newBagId;
    ownerCharacterId = newOwnerCharacterId;
}

FGuid ADeathBagActor::getBagId() const{
    return bagId;
}

FGuid ADeathBagActor::getOwnerCharacterId() const{
    return ownerCharacterId;
}

bool ADeathBagActor::isOwnedBy(const AActor* instigator) const{
    const FGuid characterId = characterIdOf(instigator);
    return characterId.IsValid() && characterId == ownerCharacterId;   // a bag belongs to a CHARACTER (A93, EX7)
}

bool ADeathBagActor::isOwnedByLocalPlayer() const{
    const UWorld* world = GetWorld();
    const APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
    return controller != nullptr && isOwnedBy(controller->PlayerState);
}

FGameplayTag ADeathBagActor::getInteractionTag_Implementation() const{
    return T_Interaction_WorldObject;   // B11's generic pick-up tag (Appendix C: a dedicated tag if B11 wants one)
}

E_InteractionKind ADeathBagActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Hold;   // "by holding the interact key" (Q1-Q21)
}

bool ADeathBagActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    if(!isOwnedBy(instigator)){
        failReason = T_Checkpoint_FailReason_NotOwner;
        return false;
    }
    return true;
}

FS_InteractionPrompt ADeathBagActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Checkpoint.Prompt.PickUpBag");   // a text key (R10 3.3)
    prompt.isHold = true;
    return prompt;
}

void ADeathBagActor::interact_Implementation(AActor* instigator){
    // A Hold object completes through onActivationComplete.
}

E_InteractionLockPolicy ADeathBagActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // only one character can ever hold it
}

bool ADeathBagActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ADeathBagActor::getInteractionPriority_Implementation() const{
    return 50;
}

bool ADeathBagActor::isInteractableBy_Implementation(AActor* instigator) const{
    return isOwnedBy(instigator);   // no prompt for anybody else (4.3, Doc B18)
}

float ADeathBagActor::getHoldDuration_Implementation(AActor* instigator) const{
    return UDA_CheckpointRules::get()->bagPickupHoldSeconds;
}

bool ADeathBagActor::canActivate_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return canInteract_Implementation(instigator, failReason);
}

void ADeathBagActor::onActivationComplete_Implementation(AActor* instigator){
    const APawn* pawn = Cast<APawn>(instigator);
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    if(player == nullptr || !HasAuthority()){
        return;
    }
    // R01 does the whole recovery atomically (inventory, gear re-equipped in its slots, hotbar), then calls deleteBag,
    // which destroys this actor. A lethal hit in the same step cancelled the hold before this (Q-S2-03).
    const FS_InventoryResult result = UBFL_InventoryBag::reattachBag(player, bagId);
    if(!result.succeeded()){
        CHECKPOINT_LOG(Warning, this, "Bag %s pick-up refused: %s", *bagId.ToString(), *result.failReason.ToString());
    }
}
```

Content: a Blueprint child `BP_DeathBag` with the bag mesh, set as the class `UDeathBagSubsystem` spawns (replace `ADeathBagActor::StaticClass()` with a settings field `deathBagActorClass` if you want designers to choose it; the guide keeps the C++ class to stay short).

### Verify (Section 8)
World tests (CP10.5) "Bag":
- After a co-op death (Section 6 test) `UDeathBagSubsystem::findBagOwnedBy(characterId)` is valid, has the hotbar snapshot and the inventory id; one `ADeathBagActor` exists at the spot.
- `isInteractableBy(ownerPawn)` true, `isInteractableBy(otherPawn)` false; `onActivationComplete(ownerPawn)`: the player has a bag again, the record and the actor are gone.
- `startNewCharacter` on the owner: the record is gone and R01 destroyed the inventory.
- A bag 3 m above the floor: `resettleBag` puts it on the floor; over nothing at all it goes to the game start.

### Handoff
Doc B01 calls `resettleBagsNear` when a piece is removed and refuses a piece over a lying bag (its `IBPI_BuildKeepOut`: implement it on `ADeathBagActor` once B01 is built). Doc B14 calls `resettleBagsNear` when ice thaws. Doc B17 draws the owner's faint marker.

---

# SECTION 9 — Save, Players Who Leave, Returns

**Goal:** bags are saved by R13 through the bridge; nothing else of B02 is saved; a player who leaves while Downed or Restrained finds the right outcome when they return inside the hold.
**Spec:** B02 §12 (three cases; no new save field; S2-F27), 3.5 (EX5, A97 question 130, S1-F17, S7-F06, S2-F07, S2-F21), 3.6 (the bag record); Doc B20 3.6, 3.8; Doc R13 3.11.
**Depends on:** Section 8.

### What is saved, stated once

| Thing | Saved? | How |
| --- | --- | --- |
| Bags lying in the world | Yes, World file | R13 calls `UDeathBagSaveBridge` (`getBagRecordsForSave` / `restoreBagRecords` at World step 11). The inventories themselves are R01's world roots |
| Checkpoints | No | static content (§12) |
| Downed, Restrained, Arriving, Dead, the bleed-out | **Never** (Doc00 §9, S2-F27) | after a load, a host change or a new session the player is Healthy at the restored position |
| A Downed / Restrained player who saves | The previous Character file is kept | the gate source of CP4.4 |

Inside a running session, a player who leaves and returns inside the 15-minute hold (Doc B20 3.8) keeps the outcome. Doc B20 keeps the pawn of a Downed player; the life state itself lives on the PlayerState, which is destroyed on leave, so B20 captures it and hands it back.

### CP9.1 — Header additions to `S_CheckpointRespawnFramework.h`

```cpp
// CD16 / §12 case 1: what Doc B20 keeps with a leaver's held state, and hands back on the return inside the hold.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HeldLifeState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) E_PlayerLifeState lifeState = E_PlayerLifeState::Healthy;
    UPROPERTY(BlueprintReadWrite) FGuid restrainedCheckpointId;
    // Downed only: the ABSOLUTE end of the bleed-out (server world time), so it keeps running while the player is away (3.5).
    UPROPERTY(BlueprintReadWrite) double bleedOutEndServerSeconds = 0.0;
    UPROPERTY(BlueprintReadWrite) FGameplayTag lethalDamageType;
    // Downed / Dead / Arriving: the classification made at the lethal moment (a value, never a pointer to the killer).
    UPROPERTY(BlueprintReadWrite) bool hasClassification = false;
    UPROPERTY(BlueprintReadWrite) E_CheckpointType checkpointType = E_CheckpointType::Friendly;
    UPROPERTY(BlueprintReadWrite) FName dungeonId;
    // Dead / Arriving: the respawn that was under way, restarted on the return.
    UPROPERTY(BlueprintReadWrite) bool hasPendingRespawn = false;
    UPROPERTY(BlueprintReadWrite) FS_DeathResolutionResult pendingRespawn;
    UPROPERTY(BlueprintReadWrite) FVector location = FVector::ZeroVector;
};
```

### CP9.2 — Header additions to `UDownedComponent` and `UCheckpointSubsystem`

`UDownedComponent` (public): give `enterDownedState` an optional duration, so a returned player continues the same bleed-out:

```cpp
    // bleedOutSeconds below zero = the rules' bleedOutSeconds.
    void enterDownedState(AActor* lethalInstigator, const FGameplayTag& damageTypeTag, float bleedOutSeconds = -1.0f);
```

and in the body replace both uses of `rules->bleedOutSeconds` with `const float duration = bleedOutSeconds > 0.0f ? bleedOutSeconds : rules->bleedOutSeconds;`.

`UCheckpointSubsystem` (public):

```cpp
    // ---- Section 9: Doc B20's leave and return (host) ----
    // At the leave, before the PlayerState goes: what B20 keeps with the held state.
    FS_HeldLifeState captureHeldLifeState(const APlayerState* player) const;
    // On a return inside the hold, after B20 spawned the restored pawn: still Downed (the same absolute bleed-out end), still
    // Restrained at the same checkpoint (A97 question 130), or the respawn that was under way (Dead / Arriving) restarts.
    void restoreHeldLifeState(APlayerState* player, const FS_HeldLifeState& held);
    // On a return inside the hold, when the kept pawn's outcome came through IBPI_AwayDeathResolver while the player was away:
    // a bled-out player gets the bag at the death spot and the respawn of 3.2 now; a revived one gets DownedRevivePercent.
    void resolveReturnedPlayer(APlayerState* player, const FS_PendingAwayDeath& outcome);
```

### CP9.3 — Add to `CheckpointSubsystemDeath.cpp`

```cpp
FS_HeldLifeState UCheckpointSubsystem::captureHeldLifeState(const APlayerState* player) const{
    FS_HeldLifeState held;
    const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(life == nullptr || pawn == nullptr){
        return held;
    }
    held.lifeState = life->getLifeState();
    held.restrainedCheckpointId = life->getRestrainedCheckpointId();
    held.location = pawn->GetActorLocation();
    if(const UDownedComponent* downed = UDownedComponent::findOn(pawn)){
        held.bleedOutEndServerSeconds = downed->getBleedOutEndServerSeconds();
        held.lethalDamageType = downed->getLethalDamageType();
        held.hasClassification = downed->getClassification(held.checkpointType, held.dungeonId);
    }
    // A player who leaves while Dead or Arriving: the respawn under way is restarted on the return (never Healthy at 0 HP).
    if(const FS_ArrivalRun* run = arrivals.Find(const_cast<APlayerState*>(player))){
        held.hasPendingRespawn = true;
        held.pendingRespawn = run->result;
        held.pendingRespawn.spawnDeathBag = false;   // the bag was already handled before the arrival started
    }
    return held;
}

void UCheckpointSubsystem::restoreHeldLifeState(APlayerState* player, const FS_HeldLifeState& held){
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
    if(pawn == nullptr || life == nullptr){
        return;
    }
    const AGameStateBase* gameState = GetWorld() != nullptr ? GetWorld()->GetGameState() : nullptr;
    const double now = gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : 0.0;
    if(held.lifeState == E_PlayerLifeState::Downed){
        UDownedComponent* downed = UDownedComponent::findOn(pawn);
        const double remaining = held.bleedOutEndServerSeconds - now;   // it kept running while away (3.5)
        if(downed != nullptr && remaining > 0.0){
            downed->enterDownedState(nullptr, held.lethalDamageType, static_cast<float>(remaining));
            if(held.hasClassification){
                downed->setClassification(held.checkpointType, held.dungeonId);   // the lethal-moment classification wins
            }
        }else{
            // The bleed-out ended in between (normally the kept pawn already reported it through resolveReturnedPlayer).
            FS_PendingAwayDeath outcome;
            outcome.deathLocation = held.location;
            outcome.checkpointType = held.checkpointType;
            outcome.dungeonId = held.dungeonId;
            resolveReturnedPlayer(player, outcome);
        }
    }else if((held.lifeState == E_PlayerLifeState::Dead || held.lifeState == E_PlayerLifeState::Arriving) && held.hasPendingRespawn){
        startArrival(player, held.pendingRespawn);   // the respawn goes on from the start of the ladder
    }else if(held.lifeState == E_PlayerLifeState::Dead || held.lifeState == E_PlayerLifeState::Arriving){
        applyRespawnState(player);   // nothing to restart: at least never Healthy at 0 HP
        life->setLifeState(E_PlayerLifeState::Healthy);
    }else if(held.lifeState == E_PlayerLifeState::Restrained && findRecord(held.restrainedCheckpointId) != nullptr){
        // "Leaving does not free them": back at the same place, still tied, with the same guards (zone residents, B12).
        pawn->TeleportTo(held.location, pawn->GetActorRotation(), false, true);
        life->setLifeState(E_PlayerLifeState::Restrained, nullptr, held.restrainedCheckpointId);
    }
}

void UCheckpointSubsystem::resolveReturnedPlayer(APlayerState* player, const FS_PendingAwayDeath& outcome){
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;
    }
    if(outcome.wasRevived){
        if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(pawn)){
            const float target = vitals->getMaxHP() * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f;
            UStatsLibrary::modifyHP(pawn, target - vitals->getCurrentHP(), T_Checkpoint_Source_Revive, nullptr);
        }
        UTimedEffectLibrary::clearTimedEffects(pawn);   // as reviveFromDowned (S2-F33)
        if(UCombatComponent* combat = UCombatLibrary::findCombat(pawn)){
            combat->resetLifeState();
        }
        if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
            life->setLifeState(E_PlayerLifeState::Healthy);
        }
        return;
    }
    // S2-F07: the death resolved while away; DetachBag runs now on the restored (held) inventory, the bag lies at the death spot.
    FS_DeathResolutionResult result;
    result.deathLocation = outcome.deathLocation;
    result.checkpointType = outcome.checkpointType;
    result.dungeonId = outcome.dungeonId;
    const FS_CheckpointRecord* target = findNearestCheckpoint(outcome.deathLocation, outcome.checkpointType, outcome.dungeonId);
    result.targetCheckpointId = target != nullptr ? target->checkpointId : FGuid();
    result.spawnDeathBag = !outcome.bagDetached;
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Dead);
    }
    if(outcome.bagDetached){
        startArrival(player, result);   // the bag already lies at the death spot (S2-F07): only the arrival
    }else{
        resolveRespawn(player, result);   // B20 could not detach the held bag: it is detached now, at the stored spot
    }
}
```

(Add `#include "StatsFramework/AS_CoreVitals.h"`, `"StatsFramework/StatsLibrary.h"` and `"CheckpointRespawnFramework/DownedComponent.h"` if they are not there yet; Section 6 added most.)

### CP9.4 — §12 case 2: health after a load or a handover (CD26)

§12 (S2-F27): after a load, a handover (a capture then a load) or a new session the player comes back Healthy, "with health at DownedRevivePercent if they were Downed". No new save field may be added (§12), and the Stats record is R08's / R13's. So B02 offers the number and the capturing code applies it:

```cpp
    // Header addition to UCheckpointSubsystem (public). Pure for the caller: the HP a Character capture should store for this
    // player. A Downed player is written with at least DownedRevivePercent; everyone else with what they have.
    float getHealthForCapture(const APlayerState* player, float currentHP, float maxHP) const;
```

```cpp
float UCheckpointSubsystem::getHealthForCapture(const APlayerState* player, float currentHP, float maxHP) const{
    if(UPlayerLifeComponent::getLifeStateOf(player) == E_PlayerLifeState::Downed){
        return FMath::Max(currentHP, maxHP * UDA_CheckpointRules::get()->downedRevivePercent / 100.0f);
    }
    return currentHP;
}
```

Handoff to R13 / B20: where the Character state is captured for a handover or a held state, pass the Stats HP through this function. (A normal save of a Downed player keeps the previous file, CD19, so only the capture paths need it.)

### CP9.5 — Start Again (dormant since Dec 2026) and a system-given character (S7-F06, S2-F21)

The life state lives on the PlayerState, which survives a fresh character. Without a reset the new character would start Downed or Restrained with the tag still held, and an arrival or a bag retry would go on.

```cpp
    // Header addition to UCheckpointSubsystem (public). Host. Doc B17 (Start Again), R13 (a character given by the system) and
    // B20 call it next to R01's startNewCharacter, before the new pawn spawns.
    void resetForNewCharacter(APlayerState* player);
```

```cpp
void UCheckpointSubsystem::resetForNewCharacter(APlayerState* player){
    if(player == nullptr){
        return;
    }
    if(FS_ArrivalRun* run = arrivals.Find(player)){
        if(UWorld* world = GetWorld()){
            world->GetTimerManager().ClearTimer(run->timer);
        }
        arrivals.Remove(player);
    }
    if(pendingBagRetries.Remove(player) > 0){
        abandonedBagRetries.Add(player);   // a pending tryDetachBag of the old character stops at its next step
    }
    if(UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player)){
        life->setLifeState(E_PlayerLifeState::Healthy);   // the immunity timer of a release is harmless: it only removes its own count
    }
    if(UDownedComponent* downed = UDownedComponent::findOn(player->GetPawn())){
        downed->DestroyComponent();   // the old body is removed anyway; this stops its bleed-out at once
    }
}
```

Protected additions: `TSet<TWeakObjectPtr<APlayerState>> pendingBagRetries;` and `TSet<TWeakObjectPtr<APlayerState>> abandonedBagRetries;`. In `tryDetachBag`, at the top (after the null check):

```cpp
    if(attempt > 0){
        pendingBagRetries.Remove(playerPointer);
        if(abandonedBagRetries.Remove(playerPointer) > 0){
            return;   // the character was replaced in between (Start Again)
        }
    }
```

and right before `SetTimerForNextTick(retry)`: `pendingBagRetries.Add(playerPointer);`.

### CP9.6 — What Doc B20 must call (handoff; B20 is Mohamed's)

| Moment in B20 | Call |
| --- | --- |
| `runLeave`, step 5, **before** `UnPossess` / `Destroy` | `held.life = UCheckpointSubsystem::get(world)->captureHeldLifeState(playerState)`, stored with the held state |
| The kept Downed pawn's outcome (B02 calls `IBPI_AwayDeathResolver::storeAwayOutcome`) | B20 implements the interface and stores the outcome with the held state of `outcome.playerIdentity` |
| The return inside the hold, after the restored pawn is possessed | if an outcome is stored: `resolveReturnedPlayer(player, outcome)`; else `restoreHeldLifeState(player, held.life)` |
| The hold ends with a Restrained pawn still kept (S2-F07) | remove the pawn, drop the held state (as Start Again, S7-F06); B12 returns the guards to duty |
| Removed or banned (S1-F17) | destroy the pawn: `UDownedComponent::EndPlay` stops the bleed-out, nothing resolves |
| Start Again, a system-given character (S7-F06, S2-F21) | `UCheckpointSubsystem::resetForNewCharacter(player)` next to R01's `startNewCharacter`, then destroy the old pawn |
| A capture of a Downed player (handover, held state) | the Stats HP through `getHealthForCapture` (CP9.4) |

Doc B20's `FSessionRules::shouldKeepPawn(cause, holdStored, isDowned)` already keeps a Downed pawn. Until B20 makes these calls, a player who leaves while Downed or Restrained returns Healthy (the `§12` case 2 outcome), which is safe: nothing is duplicated and no bag is lost.

### Verify (Section 9)
- World test "Save bags": two bags in the registry → `getBagRecordsForSave` gives two records with readable `FS_BagContents` → `restoreBagRecords` into an empty registry gives the same ids, owners, places and two actors.
- World test "Away": a Downed pawn with no PlayerState bleeds out → the away-resolver stub got one `detachHeldBag` request and one outcome (`wasRevived` false, `bagDetached` false, the classification made at the lethal moment). `resolveReturnedPlayer` with that outcome on a fresh player: a bag lies at the stored death spot and the player arrives at the checkpoint.
- `captureHeldLifeState` of a Restrained player + `restoreHeldLifeState` after a teleport away: Restrained again at the same checkpoint, back at the captured spot. A Downed capture restored after the bleed-out end has passed: the respawn runs (no Downed with a negative timer). A capture taken while Arriving: the arrival restarts.
- `Awaken.Save.RoundTrip` (R13) with a bag in the world: equal.

### Handoff
Doc B20: the four calls above. Doc R13: §12 IMPLEMENTATION REQUIRED (bags saved with the owner's CharacterID) is already met by R13's `FS_BagRecord`.

---

# SECTION 10 — Dev Tools, the Debug View, Tests, Acceptance

**Goal:** the B22 commands and debug view, tier-1 and tier-2 automation, and the multiplayer checks.
**Spec:** Doc B22 3.2/3.4 (`Awaken.Death.Force kind`, `Awaken.Bag.DropHere`, `Awaken.Bag.SetBagless`), 3.5 (`Awaken.Debug.Checkpoints`), 3.6 (`LogAwakenCheckpoint`), 3.7 (ClassifyDeath tier 1; Respawn and bag tier 2; Simultaneous deaths tier 3), 3.8.
**Depends on:** Sections 0 to 9.

### Files

```
Private/CheckpointRespawnFramework/DevTools/CheckpointDevCommands.cpp
Private/CheckpointRespawnFramework/DevTools/CheckpointDebugView.cpp
Private/CheckpointRespawnFramework/Tests/CheckpointRulesTests.cpp       (tier 1)
Private/CheckpointRespawnFramework/Tests/CheckpointSpec.cpp             (tier 2)
```

`Awaken.Bag.DropHere`, `Awaken.Bag.SetBagless` and `Awaken.Bag.Recover` already exist in R01's `InventoryDevCommands.cpp` and go through the same `detachBag` / `reattachBag`: with this framework built they create real bags and actors. Nothing to add there.

### CP10.1 — Dev commands (`CheckpointDevCommands.cpp`)

Host only, through the public functions, each logs its result, none saves, compiled out of Shipping, optional last argument `pN`, inside a file-named namespace.

| Command | Does |
| --- | --- |
| `Awaken.Death.Force enemy|friendly|dungeon [dungeonId] [pN]` | B22: the whole co-op respawn of that kind (bag, arrival, guards, Restrained) without a real death |
| `Awaken.Checkpoint.Down [pN]` | Puts the player Downed (as a lethal hit would), even with nobody else connected |
| `Awaken.Checkpoint.Revive [pN]` | Revives a Downed player as if a teammate held the key |
| `Awaken.Checkpoint.Escape [pN]` | Frees a Restrained player (the escape completes) |
| `Awaken.Checkpoint.List` | Every record: id, type, context, zone, game-start flag, placement order, loaded or not; every bag with its owner |
| `Awaken.Checkpoint.Validate` | `UBFL_CheckpointValidation::validateWorld`; prints the error count |
| `Awaken.Checkpoint.BuildList` (editor only) | Fills the `DA_CheckpointList` of the open map from its placed checkpoints (CD6). With World Partition, *Load All* first |

```cpp
// Doc B02 guide CP10.1: the Awaken.Death.Force and Awaken.Checkpoint.* dev commands (Doc B22 3.2, 3.4).
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

namespace CheckpointDevCommands{
namespace{
    bool isPlayerArgument(const FString& argument){
        return argument.Len() > 1 && argument.StartsWith(TEXT("p"), ESearchCase::CaseSensitive) && argument.Mid(1).IsNumeric();
    }

    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments){
        if(world == nullptr || !UBFL_Inventory::isServerWorld(world)){
            CHECKPOINT_LOG(Warning, world, "Host command: refused on a client");
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& argument : arguments){
            if(isPlayerArgument(argument)){
                playerIndex = FCString::Atoi(*argument.Mid(1));
            }
        }
        const AGameStateBase* gameState = world->GetGameState();
        if(gameState == nullptr || !gameState->PlayerArray.IsValidIndex(playerIndex)){
            CHECKPOINT_LOG(Warning, world, "No player %d", playerIndex);
            return nullptr;
        }
        return gameState->PlayerArray[playerIndex];
    }

    TArray<FString> plainArguments(const TArray<FString>& arguments){
        TArray<FString> plain;
        for(const FString& argument : arguments){
            if(!isPlayerArgument(argument)){
                plain.Add(argument);
            }
        }
        return plain;
    }

    void cmdForceDeath(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        const TArray<FString> plain = plainArguments(arguments);
        if(player == nullptr || checkpoints == nullptr || plain.Num() == 0){
            CHECKPOINT_LOG(Warning, world, "Usage: Awaken.Death.Force enemy|friendly|dungeon [dungeonId] [pN]");
            return;
        }
        const FString kind = plain[0].ToLower();
        if(kind == TEXT("dungeon")){
            const FName dungeonId = plain.Num() > 1 ? FName(*plain[1]) : NAME_None;
            checkpoints->forceRespawn(player, E_CheckpointType::Enemy, dungeonId);
        }else{
            checkpoints->forceRespawn(player, kind == TEXT("enemy") ? E_CheckpointType::Enemy : E_CheckpointType::Friendly, NAME_None);
        }
        CHECKPOINT_LOG(Log, world, "Death.Force %s started for %s", *kind, *GetNameSafe(player));
    }

    void cmdDown(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UDownedComponent* downed = player != nullptr ? UDownedComponent::findOn(player->GetPawn()) : nullptr;
        if(downed != nullptr){
            downed->enterDownedState(nullptr, FGameplayTag());
        }
    }

    void cmdRevive(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UDownedComponent* downed = player != nullptr ? UDownedComponent::findOn(player->GetPawn()) : nullptr;
        // A dev revive needs a reviver that is not the player: the world settings actor stands in.
        if(downed != nullptr && !downed->reviveFromDowned(world->GetWorldSettings())){
            CHECKPOINT_LOG(Warning, world, "Revive refused (not Downed, or the bleed-out ended)");
        }
    }

    void cmdEscape(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = resolvePlayer(world, arguments);
        UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
        if(life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained){
            life->setLifeState(E_PlayerLifeState::Healthy);
        }
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(world);
        const UDeathBagSubsystem* bags = UDeathBagSubsystem::get(world);
        if(checkpoints == nullptr || resolvePlayer(world, arguments) == nullptr){
            return;
        }
        for(const FS_CheckpointRecord& record : checkpoints->getRecords()){
            CHECKPOINT_LOG(Log, world, "   %s %s %s zone %s%s order %d %s", *record.checkpointId.ToString(), *UEnum::GetValueAsString(record.checkpointType),
                record.dungeonId.IsNone() ? TEXT("main world") : *record.dungeonId.ToString(), *record.zoneId.ToString(),
                record.isGameStartCheckpoint ? TEXT(" GAME START") : TEXT(""), record.placementOrder,
                checkpoints->findCheckpointActor(record.checkpointId) != nullptr ? TEXT("loaded") : TEXT("unloaded"));
        }
        if(bags != nullptr){
            for(const TPair<FGuid, FS_BagInfo>& bag : bags->getBags()){
                CHECKPOINT_LOG(Log, world, "   bag %s of %s at %s", *bag.Key.ToString(), *bag.Value.ownerCharacterId.ToString(), *bag.Value.location.ToCompactString());
            }
        }
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> errors;
        CHECKPOINT_LOG(Log, world, "Checkpoint data check: %d error(s)", UBFL_CheckpointValidation::validateWorld(world, errors));
    }

#if WITH_EDITOR
    void cmdBuildList(const TArray<FString>& arguments){
        UWorld* world = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
        if(world == nullptr){
            return;
        }
        const FString mapName = world->GetOutermost()->GetName();
        for(const TSoftObjectPtr<UDA_CheckpointList>& pointer : UCheckpointSettings::get()->checkpointLists){
            UDA_CheckpointList* list = pointer.LoadSynchronous();
            if(list == nullptr || list->map.ToSoftObjectPath().GetLongPackageName() != mapName){
                continue;
            }
            list->records.Reset();
            for(TActorIterator<ACheckpointActor> iterator(world); iterator; ++iterator){
                list->records.Add(iterator->makeRecord());
            }
            list->MarkPackageDirty();   // save the asset to keep it
            UE_LOG(LogAwakenCheckpoint, Log, TEXT("BuildList: %d checkpoint(s) written into %s. Save the asset."), list->records.Num(), *list->GetName());
            return;
        }
        UE_LOG(LogAwakenCheckpoint, Warning, TEXT("BuildList: no DA_CheckpointList for %s in Project Settings -> Awaken Checkpoint"), *mapName);
    }
    FAutoConsoleCommand buildListCommand(TEXT("Awaken.Checkpoint.BuildList"), TEXT("Editor: fill the open map's DA_CheckpointList from its placed checkpoints"), FConsoleCommandWithArgsDelegate::CreateStatic(&cmdBuildList));
#endif

    FAutoConsoleCommandWithWorldAndArgs forceCommand(TEXT("Awaken.Death.Force"), TEXT("enemy|friendly|dungeon [dungeonId] [pN]: a respawn of that kind without a real death"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdForceDeath));
    FAutoConsoleCommandWithWorldAndArgs downCommand(TEXT("Awaken.Checkpoint.Down"), TEXT("[pN]: put the player Downed"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdDown));
    FAutoConsoleCommandWithWorldAndArgs reviveCommand(TEXT("Awaken.Checkpoint.Revive"), TEXT("[pN]: revive a Downed player"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRevive));
    FAutoConsoleCommandWithWorldAndArgs escapeCommand(TEXT("Awaken.Checkpoint.Escape"), TEXT("[pN]: free a Restrained player"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdEscape));
    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Checkpoint.List"), TEXT("every checkpoint record and every bag"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Checkpoint.Validate"), TEXT("the Checkpoint data checks"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
```

> `cmdBuildList` uses `GEditor`, so the module must depend on `UnrealEd` in editor builds: if `TheAwaken.Build.cs` has no `if(Target.bBuildEditor){ PrivateDependencyModuleNames.Add("UnrealEd"); }` yet, add it (and only for the editor).

### CP10.2 — Debug view `Awaken.Debug.Checkpoints` (B22 3.5)

"The nearest Enemy and Friendly checkpoint to the player and the straight-line distance used by respawn." Same ticker pattern as R02's `CraftingDebugView.cpp` (a `TAutoConsoleVariable`, an `FTSTicker` only while on, a file-named namespace). For each local player pawn draw:

```cpp
    // inside the ticker function, per world and per PlayerState with a pawn:
    const FVector at = pawn->GetActorLocation();
    const FName context = checkpoints->findDungeonAt(at);
    for(const E_CheckpointType type : {E_CheckpointType::Enemy, E_CheckpointType::Friendly}){
        if(const FS_CheckpointRecord* nearest = checkpoints->findNearestCheckpoint(at, type, context)){
            const FVector target = nearest->transform.GetLocation();
            DrawDebugLine(world, at, target, type == E_CheckpointType::Enemy ? FColor::Red : FColor::Green, false, 0.3f, 0, 2.0f);
            DrawDebugString(world, target + FVector(0.0f, 0.0f, 120.0f), FString::Printf(TEXT("%s %.0f m%s"), *UEnum::GetValueAsString(type),
                FVector::Dist(at, target) / 100.0f, context.IsNone() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *context.ToString())), nullptr, FColor::White, 0.3f, true);
        }
    }
    // plus the life state and, while Downed, the bleed-out left, above the pawn; and a box at each bag the local player owns.
```

On a client it uses the client's subsystem (records come from loaded checkpoint actors there); the host draws from the full list.

### CP10.3 — Tier 1 (`CheckpointRulesTests.cpp`, no world)

```cpp
// Doc B02 guide CP10.3: tier-1 tests (Doc B22 3.7 "ClassifyDeath").
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"

namespace CheckpointRulesTests{
    FS_CheckpointRecord makeRecord(E_CheckpointType type, const FVector& location, FName dungeonId, int32 order, bool isGameStart = false){
        FS_CheckpointRecord record;
        record.checkpointId = FGuid::NewGuid();
        record.checkpointType = type;
        record.transform = FTransform(location);
        record.dungeonId = dungeonId;
        record.placementOrder = order;
        record.isGameStartCheckpoint = isGameStart;
        return record;
    }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointClassifyTest, "Awaken.Checkpoint.Rules.Classify", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointClassifyTest::RunTest(const FString& Parameters){
    TestEqual(TEXT("killed by an enemy: Enemy"), UCheckpointSubsystem::classify(true, false), E_CheckpointType::Enemy);
    TestEqual(TEXT("thirst, a fall, another player: Friendly"), UCheckpointSubsystem::classify(false, false), E_CheckpointType::Friendly);
    TestEqual(TEXT("any death in a dungeon: Enemy"), UCheckpointSubsystem::classify(false, true), E_CheckpointType::Enemy);
    TestEqual(TEXT("an enemy in a dungeon: Enemy"), UCheckpointSubsystem::classify(true, true), E_CheckpointType::Enemy);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointNearestTest, "Awaken.Checkpoint.Rules.Nearest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointNearestTest::RunTest(const FString& Parameters){
    TArray<FS_CheckpointRecord> records;
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(3000.0f, 0.0f, 0.0f), NAME_None, 0));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(1000.0f, 0.0f, 0.0f), NAME_None, 5));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(-1000.0f, 0.0f, 0.0f), NAME_None, 2));   // same distance, placed earlier
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector(100.0f, 0.0f, 0.0f), NAME_None, 1));
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector(50.0f, 0.0f, 0.0f), TEXT("CaveA"), 3));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector(10.0f, 0.0f, 0.0f), NAME_None, 4, true));  // the game start
    TestEqual(TEXT("nearest Friendly, tie to the earliest placed"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Friendly, NAME_None), 2);
    TestEqual(TEXT("the main-world Enemy, not the cave's"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Enemy, NAME_None), 3);
    TestEqual(TEXT("in the cave only the cave's"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Enemy, TEXT("CaveA")), 4);
    TestEqual(TEXT("no Friendly in a dungeon"), UCheckpointSubsystem::pickNearest(records, FVector::ZeroVector, E_CheckpointType::Friendly, TEXT("CaveA")), (int32)INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCheckpointDataCheckTest, "Awaken.Checkpoint.Rules.DataCheck", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCheckpointDataCheckTest::RunTest(const FString& Parameters){
    TArray<FString> errors;
    TArray<FString> warnings;
    TArray<FS_CheckpointRecord> records;
    records.Add(makeRecord(E_CheckpointType::Enemy, FVector::ZeroVector, NAME_None, 0));
    UBFL_CheckpointValidation::validateRecords(records, {}, errors, warnings);
    const bool hasFriendlyError = errors.ContainsByPredicate([](const FString& error){
        return error.Contains(TEXT("S2-F15"));
    });
    TestTrue(TEXT("S2-F15: no Friendly checkpoint in the main world fails"), hasFriendlyError);
    errors.Reset();
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector::ZeroVector, NAME_None, 1));
    records.Add(makeRecord(E_CheckpointType::Friendly, FVector::ZeroVector, TEXT("CaveA"), 2));
    UBFL_CheckpointValidation::validateRecords(records, {TEXT("CaveA")}, errors, warnings);
    TestEqual(TEXT("a Friendly checkpoint inside a dungeon is the one error"), errors.Num(), 1);
    return true;
}

}   // namespace CheckpointRulesTests

#endif
```

Add a fourth tier-1 test for the rules asset: a `NewObject<UDA_CheckpointRules>()` with `respawnHealthPercent = 0` → one S2-F16 error from `validate()`; `bleedOutSeconds = 900` (equal to the away hold) → the S2-F07 error.

### CP10.4 — The tier-2 helper

Reuse R01's fixture and add what B02 needs, in `CheckpointSpec.cpp`:

```cpp
// Builds on FInventoryTestFixture. The fixture put R01's stubs back (CP4.3); B02's own tests need the real services.
struct FCheckpointTestWorld{
    FInventoryTestFixture fixture;
    UCheckpointSubsystem* checkpoints = nullptr;
    UDeathBagSubsystem* bags = nullptr;

    FCheckpointTestWorld(){
        UWorld* world = fixture.world();
        checkpoints = world->GetSubsystem<UCheckpointSubsystem>();
        bags = world->GetSubsystem<UDeathBagSubsystem>();
        UCheckpointServices::get(world)->registerSeams();   // the real player-state query and bag service
        checkpoints->testForceSinglePlayer = false;          // the fixture has no B20 session: co-op rules
        checkpoints->testForceCoopWithOthers = true;
        // The fixture calls only WorldSettings->NotifyBeginPlay, so UWorld::BeginPlay never runs OnWorldBeginPlay: call it here
        // (it registers the two Combat listeners and loads the records).
        checkpoints->OnWorldBeginPlay(*world);
        // A floor that B06's isUsable accepts (top at z = 0).
        const FTransform floorTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, -50.0f), FVector(100.0f, 100.0f, 1.0f));
        AStaticMeshActor* floor = world->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), floorTransform);
        floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
        floor->FinishSpawning(floorTransform);
    }

    // A player with a bag, a stub character standing at `location`, and the starting kit (so the bag holds the Axe and the map).
    AInventoryTestPlayerState* makePlayer(const FVector& location){
        AInventoryTestPlayerState* player = fixture.makePlayer();
        AInventoryTestCharacter* character = fixture.makeCharacterFor(player);
        character->SetActorLocation(location);
        return player;
    }
};
```

The test character is not an `AAwakenCharacter`, so it has no `UDownedComponent`: add one in `AInventoryTestCharacter`'s constructor (`downedComponent = CreateDefaultSubobject<UDownedComponent>(TEXT("Downed"))`), the same R01 test-stub patch B07 and R02 made. An enemy for `isEnemy`: register R03's faction stub (or a test object implementing `IBPI_CombatFaction`) answering true for one spawned actor.

### CP10.5 — Tier 2 (`CheckpointSpec.cpp`, `BEGIN_DEFINE_SPEC(FCheckpointSpec, "Awaken.Checkpoint", …)`)

One `Describe` per section; each row is one `It`, written like the R02/B07 specs (`FInventoryTestFixture::expectForeignStartupErrors(*this)` in `BeforeEach`). The numbers are the Verify rows of the sections:

| Describe | Rows |
| --- | --- |
| Life (4) | `setLifeState(Downed)` raises `Checkpoint.PlayerDowned`; Downed → Healthy with a reviver raises `PlayerRevived` with it; Restrained → Healthy raises `EscapeCompleted`; `isIncapacitated` is true in every state but Healthy; the gate refuses a Downed player's save (`NotAllowedInState`) and a Bagless one (`Bagless`) |
| Downed (5) | the four rows of Section 5 Verify |
| Respawn (6) | the seven rows of Section 6 Verify |
| Escape (7) | the row of Section 7 Verify |
| Bag (8) | the four rows of Section 8 Verify |
| Save and away (9) | the three world rows of Section 9 Verify |
| Data (2) | `validateWorld` on a world whose records have a Friendly checkpoint inside a dungeon → 1 error |

Doc B22 asks for at least three tests of different kinds: tier 1 Classify + Nearest, tier 2 Respawn and bag, tier 3 below.

### CP10.6 — Test map and PIE acceptance

`/Game/Maps/TestMap_Checkpoint` (a copy of `TestMap_Inventory`): one Friendly checkpoint, one main-world Enemy checkpoint with `zoneId`, one underwater Enemy checkpoint in a water volume, a dungeon box with its own Enemy checkpoint, one game-start checkpoint, a Save Point. Run `Awaken.Checkpoint.BuildList` in the editor and save the list.

Offline (`-game`), read the log:
1. `Awaken.Checkpoint.Validate` → 0 errors.
2. Fall to death: `Single-player death … reloading the current slot`.

Listen server + 1 client (Doc B22 3.8):
3. The client is shot to 0: Downed on both machines with the countdown; the host revives with a 5 s hold: 30 % health.
4. The client bleeds out: a bag lies where they fell (only the client sees a prompt on it), the client wakes at the nearest Friendly checkpoint (thirst) or Restrained at the Enemy one (shot by an enemy) with 2 guards requested on Normal; the 3 s escape frees them; health, hunger, thirst are at least 50 %, stamina full.
5. The client walks back, holds the key on the bag: inventory, worn armor in its slots, the hotbar and the Axe and the map are back.
6. `Awaken.Death.Force dungeon CaveA`: the dungeon's own checkpoint, no guards.
7. Kill the host while the client is connected: the host is Downed (co-op rules even for the host).
8. With only the host connected (a hosted session): lethal damage → straight to the respawn (no Downed, S2-F05).
9. Late joiner: sees the client Restrained and the bag lying; `Awaken.Save.RoundTrip` keeps the bag.
10. Four players dying at one checkpoint in the same second (B22 "Simultaneous deaths", tier 3): four bags, four respawns, Restrained on the ring, no player left frozen.

### Verify (Section 10)
`Awaken.Checkpoint` automation all green in its own editor process; `Awaken.Inventory`, `Awaken.Equipment`, `Awaken.Carry`, `Awaken.Crafting` unchanged. Steps 1–10 verified or listed as open in the status file.

### Handoff
The framework is complete on the B02 side. Appendix C lists what other owners must do.

---

# Appendix A — Files

```
Source/TheAwaken/Public/CheckpointRespawnFramework/
    00Enums/E_CheckpointRespawnFramework.h         (TEMPORARY removed; E_CheckpointType, E_ArrivalRung added)
    01Structs/S_CheckpointRespawnFramework.h       (filled)
    02Tags/T_CheckpointRespawnFramework.h          (filled)
    03Interfaces/BPI_CheckpointGuardService.h      03Interfaces/BPI_AwayDeathResolver.h   (new)
    CheckpointLog.h  UCheckpointSettings.h  DA_CheckpointRules.h  DA_CheckpointVibeDefinition.h (filled)  DA_CheckpointList.h
    CheckpointActor.h (filled)  CheckpointSubsystem.h (filled)  BFL_CheckpointValidation.h
    PlayerLifeComponent.h  CheckpointServices.h  DownedComponent.h (filled)
    DeathBagSubsystem.h  DeathBagActor.h (filled)
Source/TheAwaken/Private/CheckpointRespawnFramework/
    02Tags/T_CheckpointRespawnFramework.cpp
    CheckpointLog.cpp  UCheckpointSettings.cpp  DA_CheckpointRules.cpp  CheckpointActor.cpp  BFL_CheckpointValidation.cpp
    CheckpointSubsystem.cpp  CheckpointSubsystemDeath.cpp  PlayerLifeComponent.cpp  CheckpointServices.cpp  DownedComponent.cpp
    DeathBagSubsystem.cpp  DeathBagActor.cpp
    Stubs/CheckpointStubs.h/.cpp  DevTools/CheckpointDevCommands.cpp  DevTools/CheckpointDebugView.cpp
    Tests/CheckpointRulesTests.cpp  Tests/CheckpointSpec.cpp
Outside B02 (patches; each owner told):
    GameFrameworkClassTable/AwakenPlayerState.h/.cpp   (B19: the life component, forwarding accessors)
    GameFrameworkClassTable/AwakenCharacter.h/.cpp     (B19: the revive interaction)
    GameFlowSaveSlotFramework/GameFlowSubsystem.cpp    (B06: the game start, TODO_B02)
    SurvivalTickFramework/SurvivalMeterComponent.cpp   (B03: minimums, CD20)
    ItemInventoryFramework/Stubs/AInventoryTestPlayerState, AInventoryTestCharacter; Tests/InventoryTestFixture.cpp   (R01 test stubs)
    TheAwaken.Build.cs                                 (UnrealEd for editor builds, only if missing)
Content: /Game/Awaken/Checkpoint (rules, vibes, lists), DT_DungeonDefinition, BP_DeathBag, TestMap_Checkpoint
Config: DefaultGame.ini (CheckpointRules asset type), DefaultGameplayTags.ini (more Checkpoint.Vibe.* leaves if wanted)
```

The spec's §15 names `S_DeathResolutionResult.h`, `S_DownedState.h`, `E_CheckpointType.h`: Doc02 §20.3 puts them into the one `S_` and `E_` file of the framework, as the existing shells already do.

# Appendix B — Tags and data to register

| Kind | Name | Owner / note |
| --- | --- | --- |
| Native tags (B02) | `Checkpoint.RespawnResolved`, `.VibeSequenceStarted`, `.DeathBagSpawned`, `.PlayerRestrained`, `.EscapeCompleted`, `.PlayerDowned`, `.PlayerRevived`; `Checkpoint.Vibe.Underwater/EnemyBase/Cave/MonsterNest` | B02 §6, §9, Tag Registry |
| Native tags (guide additions, PROPOSED) | `Checkpoint.Source.Downed/Revive/Respawn`; `Checkpoint.FailReason.NotDowned/BleedOutEnded/NotRestrainedHere/NotOwner/SleepSkip` | add to the Tag Registry |
| Included, not redefined | `Interaction.Revive`, `Interaction.Escape`, `Interaction.WorldObject` (B11); `Player.State.Incapacitated` (R04); `Interaction.FailReason.*` (B18); `Carry.InterruptCause.*` (B07); `Cinematic.Source.Checkpoint` (R17) | — |
| Text keys | `Checkpoint.Prompt.Revive`, `.Escape`, `.PickUpBag`; one per `Checkpoint.FailReason.*` | owner R10 |
| Asset type | `CheckpointRules` | `DefaultGame.ini` |
| Data table | `DT_DungeonDefinition` (row `S_DungeonDefinitionRow`) | 4.2, confirmed in round 4 |
| Save | nothing new; bags go through R13's `FS_BagRecord` | §12 |

# Appendix C — Open points

**Questions for the designer (each has a working default):**

1. CD8 — a new pawn per respawn, the old body lingering 5 s as the corpse.
2. CD10 — the arrival ladder uses only loaded Save Points (unloaded ones come with Doc B01's registry).
3. CD12 — players Restrained at one checkpoint stand on a 1.2 m ring around it.
4. CD16 — a player who bled out while away gets the bag at the death spot when they return (not at the moment of the bleed-out).
5. S2-F33 — a revive clears **all** timed effects except tier debuffs (R04 has no "enemy-started only" clear yet); food buffs go too. Accept until R04 adds a selective clear?
6. The bag uses `Interaction.WorldObject`. A dedicated `Interaction.PickUpBag` tag?
7. §9 "AI aware of the escape, if wanted": no noise in version one.
8. Revive hold 5 s, revive at 30 %, bleed-out 60 s, bag pick-up hold 2 s, arrival wait 20 s: confirm the numbers.

**Handoffs to other owners:**

| Owner | What |
| --- | --- |
| B19 (Mohamed) | Accept the `AAwakenPlayerState` and `AAwakenCharacter` patches; make sure the character's capsule overlaps the interaction channel |
| B20 (Mohamed) | Implement `IBPI_AwayDeathResolver`; the four calls of CP9.4 |
| B12 / R14 | Implement `IBPI_CheckpointGuardService` (zone records; `RequestGuards`: zone types, a few metres away, in sight, never bosses, GuardCount alone); the guards of the first request become residents so later players share them (S2-F18); guards return to duty after Start Again |
| B03 (Mohamed) | Accept the minimum patch of CD20 |
| B06 (Mohamed) | Accept the game-start patch; consider an "underwater checkpoint" flag in `FGameFlowSafeSpot::isUsable` (CD11) |
| R04 | A selective clear of enemy-started timed damage for the revive (S2-F33); `clearTimedEffects` name confirmed |
| R07 | Downed animation; restraint pose and escape animation from the vibe; end a climb with `HealthZero` before Downed / death (A117) |
| B09 | End a rope ride with `HealthZero` before Downed / death (A104) |
| B01 | `resettleBagsNear` when a piece is removed; refuse a piece over a lying bag |
| B14 | `resettleBagsNear` when ice thaws |
| B17 | Downed overlay and countdown, revive prompt, escape prompt, the respawn screen, the owner-only faint bag marker (`isOwnedByLocalPlayer`), ~~Start Again from the pause menu~~ **(removed Dec 2026; the path stays dormant, no UI calls it)** |
| R13 | A character given by the system: `resetForNewCharacter` too; a handover / held capture of a Downed player passes HP through `getHealthForCapture` (CD26) |
| R17 | `Cinematic.Scene.*` content for the vibes |
| Doc02 18.1 | A streaming manager that spawns / removes bag views per area |

# Appendix D — Definition of done

- Clean Editor Development build, no new warnings; whole-module unity stress build clean (`-StressTestUnity -DisableAdaptiveUnity`).
- `Awaken.Checkpoint` automation green; R01 36/36, R05 12/12, B07 10/10, R02 13/13 unchanged.
- `Awaken.Checkpoint.Validate` = 0 errors on the test map.
- CP10.6 steps 1–10 verified from the log, or recorded as open.
- Doc02 §20.7: no PascalCase project names, no `b` prefixes, `E_/FS_/BPI_/FD_/T_` everywhere, braces per 20.4.
- After finishing: add the **Doc B02 Checkpoint & Respawn** section to `Implementation Guide/IMPLEMENTATION_STATUS.md` (sections CP0–CP10, deviations, open/handoffs, build/test log, imported FAB assets), run `graphify update .`, then commit and push to `yasir`.
