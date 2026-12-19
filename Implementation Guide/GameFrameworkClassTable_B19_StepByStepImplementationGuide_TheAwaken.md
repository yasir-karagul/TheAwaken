# Game Framework Class Table: Implementation Guide

Doc B19 contains no gameplay logic: it decides which class owns each piece of state, so you build the five core classes, six carrier components and the wiring between them, and every other framework then plugs into those homes. This guide follows Doc B19, Doc02 (sections 18 to 20), Doc B06 section 3.6 and decision D5 for Unreal Engine 5.8, and its code is a reference skeleton that has not been compiled. This revision applies the recommended resolutions of the ten open points; the last section lists the amendments applied to the specs. Version 4 adds what earlier versions lacked so that every step compiles and every test can run: stub classes, the missing includes, a temporary start-up bootstrap and a few temporary test helpers. Every temporary item is listed in "Temporary code to remove".

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `AwakenNetWake.h` (new) | `AwakenNet::wakeForWrite(actor or component, sendNow)` and `goDormantSoon(actor, cullCm, delay)`. Every write to a replicated value on a sleeping actor wakes it first. | FIX-5 |
| `UAwakenNetRestComponent` (new) | `E_NetRestMode {Sleep, LowRate}`; `configure`, `notifyRested`, `notifyMoving`, physics sleep and wake bindings. Used by loose items, corpses and death bags. | D2, FIX-4 |
| `UAwakenNetSettings` (new) | `playerStateNetRate` (30), `playerStateMinNetRate` (2), `playerCharacterCullDistanceCm` (0 = engine default). | D5, D3, FIX-16 |
| `AwakenPlayerState` | Net rate from `UAwakenNetSettings` instead of 100 Hz. New component `vitalsSave` (`UVitalsSaveParticipant`). | D5, K9 |
| `AwakenCharacter` | Body mesh `OnlyTickMontagesWhenNotRendered` and update rate optimisations; outfit `OnlyTickPoseWhenRendered`; the local body ticks always (set in `NotifyControllerChanged`); cull distance from settings when above 0; ragdoll sleep. | OPT-ANI-001, D3, FIX-15 |
| `UCutTreesCarrierComponent` | The cut-tree list is a fast array (`FS_CutTreeList`); only changed trees are sent. `setCutTrees` / `getCutTrees` keep their signatures; a client applies changes in `onListReceived`. | FIX-17 (OPT-CLS-003) |
| `AwakenGameMode` handshake dev door | `Awaken.Handshake.DevAdmitAll` defaults to 0; the dev identity is `dev-<peerId>` (stable for rejoin); logs use `LogAwakenHandshake` / `LogAwakenGameFlow`. | SIM-HAND-001 |
| `AwakenPlayerController` | `debugRespawn` / `serverDebugRespawn` removed. | SIM-GFC-001 |
| `AwakenServerProbeSubsystem` | Deleted. | K69 |
| `URelevanceSubsystem`, `URelevanceSettings` (new) | One relevance owner on the host and every client. Characters register (`E_RelevanceKind` Player, AI, Corpse); one timer (`updateIntervalSeconds`, 0.25 s) gives each a tier from the nearest player (host: every player's pawn; client: its own players only) and raises `onTierChanged`. AI rows stay in `UAINPCSettings`; `playerTierSettings` and `corpseTierSettings` are new (Project Settings -> Game -> Awaken Relevance). The subsystem applies the pose columns to players, corpses and a client's AI; the host's AI rows are applied by `UAISimulationSubsystem`. Tests: `Awaken.Relevance`, `Awaken.Coop.Relevance.Players`. | FIX-10, D6 |
| `AwakenCharacter` (relevance) | Registers as a Player in `BeginPlay`, leaves in `EndPlay`. `NotifyControllerChanged` calls `URelevanceSubsystem::reapply`: the local body runs at full rate (`AlwaysTickPose`, every frame); another player's pose follows its row and never stops. | FIX-10 |
| `UMessageFanOutSubsystem` (new, `GameFrameworkClassTable/MessageFanOutSubsystem.h`) | One router listener per channel per world; entries are keyed by an actor or an id and only matching entries run, in registration order. `FAwakenFanOutHandle::Unregister` in EndPlay. One key rule per channel. Test `Awaken.Framework.FanOut.VictimOnly`. | FIX-9 |
| `AAwakenCharacter` damage and death listeners | Through the fan-out router, keyed by this character as the victim. | FIX-9 |
| `UAwakenNetSettings::playerCharacterCullDistanceCm` | Default 30000 (300 m, the D3 test value) instead of 0 (engine 150 m). Test with 8 players. | D3 |

---
> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** This guide was last revised on Nov 7 (revision 4.4). Since then the Class Table grew a shared optimization layer and several classes grew new duties. What changed in this guide, and nothing else:
> 1. **New Step 11 (at the end of the steps)** describes the layer as built: `URelevanceSubsystem` and `URelevanceSettings` (D6), `UMessageFanOutSubsystem` (FIX-9), `AwakenNet::wakeForWrite` (FIX-5), `UAwakenNetRestComponent` (FIX-4, D2), `UAwakenNetSettings` (D5, D3), and the fast-array `UCutTreesCarrierComponent` (FIX-17). Every one of those files is shown as it is in the project.
> 2. **Test code removed.** `debugRespawn`, `serverDebugRespawn` and `UAwakenServerProbeSubsystem` are **gone** from the code (SIM-GFC-001, K69). The sections that declared them are replaced by a note. To test a respawn, use the B02 dev command `Awaken.Death.Force` and let the normal respawn run.
> 3. **Names in the code blocks.** The project folder is `GameFrameworkClassTable/` and the export macro is `THEAWAKEN_API`. Where a block below says `ClassTable/` or `AWAKEN_API`, read those.
> 4. **The five classes hold more than Steps 3 to 7 show.** Step 11.9 lists what each one has now (the PlayerState grants the ability loadout, picks the mesh, listens for Progression unlocks and forwards life state; the PlayerController holds the comfort settings, the kick handling and the relays; the GameMode's door and leave pipeline; the GameState's carriers and save participants).
> 5. **Not changed:** the placement rules, the carriers' homes, the start-up order, and the listen-server tests 1 to 10 (except 3 and 5, whose helper code is gone).
> 6. Not yet written into this guide: `UPlayerMapPositionComponent` on the PlayerState (Doc B17 D-93, one quantized position per player for the map). It lives in the UI/HUD folder and is covered by the UI guide.

## Project status (revision 4.4, 7 Nov 2026)

Revision 4.4 records where the TheAwaken project stands against this guide. It also adds the changes of the Doc B21 review (Amendment 7): the Character's `UShelterComponent`, which Weather already built, is now listed, and the guide says where `GameFlow.WorldRestored` is raised and where the cosmetic event relay goes. No built code has to change for it; the B21 items wait until B21 is built. All eight tests in Step 10 have passed, including the Shipping build. The steps below are unchanged unless a note says so. Items marked DONE are built and tested. Because test 5 of the earlier revisions was retired, the old tests 6 to 9 are now tests 5 to 8.

| Part | State | Notes |
| --- | --- | --- |
| Step 1 Project setup | DONE | The project builds. The plugin and module names resolved during the build. |
| Step 2 Files | DONE, with deviations | See "Deviations from the file tree" below. |
| Step 2b Stubs | DONE | Every stub has been replaced by the real class in its owning framework's folder, so no `Stubs/` folder remains. |
| Step 3 GameState and carriers | DONE | Six carriers plus one save participant (see "Count of GameState components"). |
| Step 4 PlayerState | DONE, extended | Adds `IBPI_SavePlayerSubject`, `IBPI_SleepEligibility`, `UPlayerIdentityComponent` and `characterId` (see "Changes made while wiring the other frameworks"). |
| Step 5 Character | DONE, extended | Adds `UShelterComponent` (Weather guide Step 14; see "Changes made while wiring the other frameworks"). |
| Step 6 PlayerController | DONE, extended | Adds input tracking for away detection. The test helper `debugRespawn` was removed (SIM-GFC-001). |
| Step 7 GameMode | DONE, extended | Adds the handshake door and a dev door. Still holds the temporary restore gate. |
| Step 8 Subsystems | DONE | No server-only subsystem exists yet except the probe. `UTimeSubsystem` derives from `UWorldSubsystem`, as 8c says. |
| Step 9 Register the classes | DONE | Blueprints `BP_AwakenCharacter`, `BP_AwakenPlayerController`, `BP_AwakenPlayerState`, `GS_AwakenGameState`, `GM_AwakenGameMode` exist. The GameMode Blueprint points at the four Blueprint classes. `PlayerStart` is in `TestMap`. The GameState Blueprint shows all six carriers and Time Save. |
| Step 10 Tests 1 to 8 | DONE | All eight passed (see "Test results"). |
| **Doc B21 additions (Amendment 7)** | **NOT DONE. Waits for B21 to be built** | Nothing here is in the code yet. See "Not done yet: waits for Doc B21" below. |

### Not done yet: waits for Doc B21

Everything marked PROPOSED in this guide for Doc B21 is a to-do, not built code. Do it when the B21 framework is built, not before:

- [ ] Step 7a2: raise `GameFlow.WorldRestored` as the first lines of `AAwakenGameMode::onWorldRestoreFinished` (needs the tag, owned by B06, and its payload struct).
- [ ] Step 6: add `UCosmeticEventRelayComponent` to `AAwakenPlayerController`.
- [ ] Step 8c: `UWaterRegistrySubsystem` (a B21 class; this guide only records where it lives).
- [ ] Step 8d: `AWaterBody` and `AEnvironmentZoneVolume` (B21 level actors; recorded only).
- [ ] Decision for you: who raises `GameFlow.WorldRestored` on a guest (see "Still open").

Already built and only recorded here: the Character's `UShelterComponent` (Step 5), which the Weather framework added.

### Deviations from the file tree (Step 2)

- The framework folder is `GameFrameworkClassTable`, not `ClassTable`. Includes read `GameFrameworkClassTable/AwakenGameMode.h` and so on.
- The module API macro is `THEAWAKEN_API`, not the placeholder `AWAKEN_API`. This closes the "module name" point under "Still open".
- The carriers sit directly in the framework folder, not in a `Carriers/` subfolder.
- The real classes live in their own framework folders, for example `ProgressionFramework/ProgressionComponent.h`, `StatsFramework/AS_CoreVitals.h`, `DevToolsTestingFramework/AwakenCheatManager.h`.
- Each header file name must be unique in the whole project. Do not copy a Class Table file into another framework's folder. Unreal Build Tool stops with "Two headers with the same name is not allowed" (this happened once during the Save and Handshake work).
- The empty `UnlockedSetCarrierComponent.cpp` was deleted. The unlocked set is `UProgressionComponent`, held by the GameState.

### Count of GameState components (Step 3, Step 9, test 4)

The GameState holds six carriers: Time, Weather, Difficulty, Building registry, Progression (the unlocked set) and Cut trees. It also holds one save participant, `UTimeSaveParticipant` (`timeSave`), which is not a carrier. The Details panel therefore lists seven components. "All six carriers" in Step 9 and test 4 means the six above. Test 4 also expects Time Save to exist on every machine, with Component Replicates ticked on the carriers.

Two other counts in this guide mean something else: the table "Assumed names" lists five carrier classes because `UProgressionComponent` has its own row, and "the seven component classes" in Step 5a are the seven Character components.

### Changes made while wiring the other frameworks

| Class | Change | Why |
| --- | --- | --- |
| `AAwakenGameState` | Added `UTimeSaveParticipant* timeSave` and `getTimeSave()` | The Time save record (World scope, key "Time") was not registered with Save (Time guide step 13) |
| `AAwakenPlayerState` | Implements `IBPI_SavePlayerSubject` (identity, linked ids, `characterId`, `heldBagId`) | Save refuses a player with no identity (Save guide step 5) |
| `AAwakenPlayerState` | Implements `IBPI_SleepEligibility`; has `UPlayerIdentityComponent`; `characterId` replicates `COND_OwnerOnly` | Time sleep adapter (Time guide 11.1); handshake identity (B05) |
| `AAwakenPlayerController` | Added `noteInputActivity()`, `getSecondsSinceLastInput()`, `serverInputHeartbeat()` (unreliable, at most once per 5 s) | Away detection (Doc R12 11.1). The input layer (R04, B17) must call `noteInputActivity()` from its Enhanced Input callbacks |
| `AAwakenGameMode` | Added `PreLogin`, `PostLogin`, `ChangeName`, `Logout` | Engine door for the handshake (handshake guide step 10); `Logout` drops a leaving player from the sleep wait |
| `AAwakenGameMode` | Added the console variable `Awaken.Handshake.DevAdmitAll` (non-shipping, Null provider only, default 1) | Lets PIE clients join until B20 runs the real handshake. Set it to 0 to test the strict door |
| `AAwakenGameMode` | `StartPlay` calls `UTimeSubsystem::initializeNewWorld()` if the clock is not ready (`isClockReady()`) | The Time clock does not run until a new or loaded world is initialised. Temporary until B06 |
| `UTimeSubsystem` | Added `getAwayIdleSeconds()` and `isClockReady()` | Used by the PlayerState adapter and the game mode |
| `USaveSubsystem` | Implements `IBPI_CharacterLookupSource` and registers with the handshake | Returning-player lookup (handshake guide step 13) |
| `AAwakenCharacter` | Added `UShelterComponent* shelter` and `getShelter()` | Per-player shelter value, replicated `COND_OwnerOnly` (Weather guide Step 14, Doc B14 3.7). The Character is the right home: it is transient body state (B19 3.1) |

### Test results

| # | Test | Result (21 Oct 2026) |
| --- | --- | --- |
| 1 | Standalone: the five classes in the Outliner | Passed. All five are the Awaken classes |
| 2 | Client window: no GameMode | Passed. The client world has no GameMode |
| 3 | Listen server, two players: `ServerProbe created` lines | Passed. The host world logged `netMode=2`. No line came from a client world |
| 4 | Client window: GameState components | Passed. All six carriers exist with Component Replicates ticked. `Time Save` exists too and is not a carrier, so it does not need Component Replicates |
| 5 | `debugRespawn` on the host and on the client | Passed when it existed. The helper is removed; repeat the check with `Awaken.Death.Force` (B02) |
| 6 | `showdebug abilitysystem` on the host and the client | Passed. The avatar is the current Character on both, also after the respawn |
| 7 | Restore gate order | Passed. `player held`, `onWorldRestoreFinished`, `beginPlayerRestore`, in that order, once for each of the two players |
| 8 | Shipping build | Passed. `Result: Succeeded`, 172 actions, about 102 seconds, output `TheAwaken-Win64-Shipping.exe` |

### Test notes

- **The old test 5 (late join with `testValue`) is retired.** `UTimeCarrierComponent` already holds the real replicated clock, so the temporary `testValue` was never added. The late-join check for the clock belongs to the Time guide's tests.
- **Time errors in the log are expected until the settings asset exists.** Until `DA_TimeSettings_Default` is created (with `awayIdleSeconds` above 0) and the `TimeSettings` primary asset type is registered, the log shows `LogAwakenTime: DA_TimeSettings_Default is missing. The clock cannot run.` This did not affect any test.
- **Test 6 and the attribute block.** If `showdebug abilitysystem` shows no `ATTRIBUTES` block, the debug target is probably another player's pawn. Press PageUp or PageDown to select your own pawn, then read it again.
- **Test 8 limits.** The Shipping build proves that the code guarded with `#if !UE_BUILD_SHIPPING` and `WITH_DEV_AUTOMATION_TESTS` compiles away. It does not package or run the game, and the cheat manager can only be checked once B22 builds the real one. The build ran before the `serverDebugRespawn` bodies were guarded, so rebuild Development and Shipping once after that change.
- **A Shipping build refuses co-op joins** until a real online provider exists. That is expected.

### Temporary code: current state

All tests have passed, so the code added only for tests is now optional. The note "(Optional) removable Test Codes" in the project documentation lists each piece.

| Item | State |
| --- | --- |
| Stubs in `ClassTable/Stubs/` | Gone: every stub was replaced by its real class |
| `Restore gate` log lines | Optional test code. No effect on the game. May stay or go |
| `debugRespawn`, `serverDebugRespawn` | **Removed** from the code (SIM-GFC-001). Do not add them back |
| `UAwakenServerProbeSubsystem` | **Removed** from the code (K69) |
| `testValue` on the Time carrier | Never added (retired test) |
| `StartPlay` auto-release and `RestartPlayer` in `beginPlayerRestore` | Not test code. Must stay until B06 |
| `StartPlay` clock start (`initializeNewWorld` when the clock is not ready) | Not test code. Must stay until B06 |
| `Awaken.Handshake.DevAdmitAll` (dev door) | Not test code. Must stay until B20. Compiled out of Shipping |

## Before you start

**The rule behind the table.** Ask in this order. Host-only rules go on the GameMode or a server-only subsystem. State every machine must see, including a late joiner, goes on the GameState as a replicated carrier. State that belongs to one player and survives their death goes on the PlayerState. A transient action of the body goes on the Character. Anything only for the local screen and input goes on the PlayerController.

**What you will create.**

1. Five core classes: GameMode, GameState, PlayerState, PlayerController, Character, plus the movement component shell the Character needs.
2. One carrier component per row of B19 section 3.1: Time, Weather, Difficulty, Building registry, Unlocked set, Cut trees.
3. Fifteen temporary stub classes for the classes that other documents own, so the five core classes compile before those documents are built (Step 2b).
4. A server-only base class for world subsystems, and a check that every subsystem named in B19 has the right base class.
5. Registration in Project Settings and a listen-server test, with a few temporary helpers that make the tests runnable (all listed under "Temporary code to remove").

**Assumed names.** B19 names the carrier rows but gives no class names, and it says only "the project's" GameMode, Character and so on. These names are adopted. The Source column still says PROPOSED because no spec names them yet; rename in one pass if you change your mind.

| Role | Class name used here | Source |
| --- | --- | --- |
| GameMode | `AAwakenGameMode` (derives from `AGameModeBase`) | PROPOSED, project prefix as in `UAwakenCheatManager` (B22) |
| GameState | `AAwakenGameState` | PROPOSED |
| PlayerState | `AAwakenPlayerState` | PROPOSED |
| PlayerController | `AAwakenPlayerController` | PROPOSED |
| Character | `AAwakenCharacter` | PROPOSED |
| Movement component | `UAwakenMovementComponent` | PROPOSED; B19 says only "the movement component subclass" (R07, D2) |
| Carriers | `UTimeCarrierComponent`, `UWeatherCarrierComponent`, `UDifficultyCarrierComponent`, `UBuildingRegistryCarrierComponent`, `UCutTreesCarrierComponent` | PROPOSED |
| Unlocked set carrier | `UProgressionComponent` | Named in B19 3.1 and R06 |
| Module API macro | `AWAKEN_API` | Placeholder: no document names the module |
| Stub classes | Folder `ClassTable/Stubs/` | PROPOSED, TEMPORARY: each stub is deleted when its owning document builds the real class |
| Probe subsystem | `UAwakenServerProbeSubsystem` | Removed from the code (K69) |

**Decisions applied.** The five PROPOSED placements in B19 section 5 are kept as recommended. You confirmed them on 18 Oct 2026, and Doc00 7.3 says to log them in the Index in the same pass. Amendment 1 below removes the PROPOSED markers from B19.

| Placement | Decision | Reason |
| --- | --- | --- |
| Equipment (`UEquipmentComponent`) | PlayerState | Worn gear must survive death; the Character only displays it |
| `UDialogueComponent` | PlayerController | A client's choice reaches the host through its controller |
| `UScreenEffectComponent` | PlayerController | Local only, never replicated |
| Cut-tree carrier | GameState | A late joiner must see cut trees correctly |
| `USaveSubsystem` | Game instance | A world subsystem would be torn down by the level change that loading causes |

## Step 1: Project setup

Enable the plugins and modules every later step compiles against, so a missing dependency never blocks a class mid-way.

1. In the `.uproject`, enable `GameplayAbilities` (decision D5 puts the Ability System on the PlayerState) and `EnhancedInput` (decision D7).
2. Open Edit, Plugins and search for `CommonUI` and `GameplayMessageRouter`. Doc02 section 1 names them and the later frameworks need them, but this guide does not use them. Enable each one that is listed. `GameplayMessageRouter` comes from Epic's Lyra sample, so if your 5.8 install does not list it, copy it from Lyra's `Plugins` folder into your project's `Plugins` folder. Its plugin name and its code module name differ: the module is `GameplayMessageRuntime`. Check the module names of both plugins in the plugin folders before you use them.
3. In the module's `Build.cs`, add the modules in the first block below. Add the second block only for a plugin that is installed and enabled, because Unreal stops the build with "Could not find definition for module" when a module name does not exist.
4. In Project Settings, Engine, Input, Default Classes, check that Default Player Input Class is `EnhancedPlayerInput` and Default Input Component Class is `EnhancedInputComponent`. Projects created in recent versions have these set already; a converted project may not, and Step 6 needs them.
5. Regenerate project files and confirm an empty build succeeds before adding any class.

```csharp
PublicDependencyModuleNames.AddRange(new string[]{
    "Core", "CoreUObject", "Engine", "InputCore",
    "EnhancedInput",
    "GameplayAbilities", "GameplayTags", "GameplayTasks"
});
```

```csharp
// Second block: only for plugins that are installed and enabled (check the module names in the plugin folders).
PublicDependencyModuleNames.AddRange(new string[]{
    "CommonUI", "CommonInput",
    "GameplayMessageRuntime"
});
```

## Step 2: Files to create

The same tree goes under `Public/` and `Private/` (Doc02 20.3). The five classes and the carriers sit in the framework folder itself. B19 declares no enum, struct, tag, interface or delegate of its own, so `00Enums` to `04Delegates` stay empty here; the owning frameworks fill their own copies.

The folder is named `ClassTable`, not `GameFramework`, because Unreal's engine headers are included as `GameFramework/Character.h` and `GameFramework/GameModeBase.h`, and a project folder with that name would make your own includes look like Unreal's. Include lookup works per file, so a folder with the same name would not break the build by itself, but it would confuse anyone reading the includes. This is a deviation from the "framework name" folder rule in 20.3, so confirm it.

```text
Source/<Module>/Public/ClassTable/
    00Enums/        (none for B19)
    01Structs/      (none for B19)
    02Tags/         (none for B19)
    03Interfaces/   (none for B19)
    04Delegates/    (none for B19)
    AwakenGameMode.h
    AwakenGameState.h
    AwakenPlayerState.h
    AwakenPlayerController.h
    AwakenCharacter.h
    AwakenMovementComponent.h              (empty shell; Doc R07 fills it)
    AwakenServerWorldSubsystem.h
    Carriers/
        TimeCarrierComponent.h
        WeatherCarrierComponent.h
        DifficultyCarrierComponent.h
        BuildingRegistryCarrierComponent.h
        CutTreesCarrierComponent.h
        (the real UProgressionComponent is built by Doc R06; the GameState only holds it)
    Stubs/                                  (TEMPORARY, Step 2b: one stub per class owned by another document)
        ProgressionComponent.h              (stub until Doc R06 is built)
        AS_CoreVitals.h  SurvivalMeterComponent.h  EquipmentComponent.h
        HeldItemComponent.h  CombatComponent.h  CarryComponent.h  CraftingComponent.h
        BuildToolComponent.h  InteractionComponent.h  DownedComponent.h
        DialogueComponent.h  ScreenEffectComponent.h  AudioListenerComponent.h
        AwakenCheatManager.h

Source/<Module>/Private/ClassTable/   (same tree, one .cpp per header)
```

Each carrier is a shell now: it replicates, and it has nowhere yet to put state. The owning document (R12, B14, B13, B01, B08) adds the replicated properties and their `COND_` rules, as Doc02 19.1 requires of each framework's Networking section.

## Step 2b: Stubs for classes other documents own

Steps 3 to 6 create objects of classes that other documents own and that do not exist yet. Unreal needs the complete class wherever `CreateDefaultSubobject` is used, so without these files the build fails. Create the fifteen stubs below, then the movement component shell. Every stub is TEMPORARY: when its owning document is built, delete the stub's `.h` and `.cpp`, let that document create the real class, and change the `#include` line for it in the file named in the last column. The folder and the stubs are PROPOSED; no document specifies them. A stub's header file is named after the class without its `U`, for example `UHeldItemComponent` is `Stubs/HeldItemComponent.h`.

| Stub class | Owner | Base class | Template | Included by |
| --- | --- | --- | --- | --- |
| `UProgressionComponent` | R06 | `UActorComponent` | B | `AwakenGameState.cpp` |
| `UAS_CoreVitals` | R04, R08 | `UAttributeSet` | C | `AwakenPlayerState.cpp` |
| `USurvivalMeterComponent` | B03 | `UActorComponent` | A | `AwakenPlayerState.cpp` |
| `UEquipmentComponent` | R05 | `UActorComponent` | A | `AwakenPlayerState.cpp` |
| `UHeldItemComponent` | R01 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UCombatComponent` | R03 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UCarryComponent` | B07 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UCraftingComponent` | R02 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UBuildToolComponent` | B01 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UInteractionComponent` | B18 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UDownedComponent` | B02 | `UActorComponent` | A | `AwakenCharacter.cpp` |
| `UDialogueComponent` | R11 | `UActorComponent` | B | `AwakenPlayerController.cpp` |
| `UScreenEffectComponent` | B04 | `UActorComponent` | A | `AwakenPlayerController.cpp` |
| `UAudioListenerComponent` | R09 | `UActorComponent` | A | `AwakenPlayerController.cpp` |
| `UAwakenCheatManager` | B22 | `UCheatManager` | D | `AwakenPlayerController.cpp` |

**Template A: plain component.** Shown for `UHeldItemComponent`; change only the class name and the file names.

```cpp
// Public/ClassTable/Stubs/HeldItemComponent.h (TEMPORARY)
#pragma once
#include "Components/ActorComponent.h"
#include "HeldItemComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class AWAKEN_API UHeldItemComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UHeldItemComponent();
};
```

```cpp
// Private/ClassTable/Stubs/HeldItemComponent.cpp (TEMPORARY)
#include "ClassTable/Stubs/HeldItemComponent.h"

UHeldItemComponent::UHeldItemComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}
```

**Template B: replicated component.** The same as template A with `SetIsReplicatedByDefault(true);` as the first line of the constructor, which is exactly the carrier shell of 3a. `UProgressionComponent` uses it because it sits on the GameState. `UDialogueComponent` uses it because a guest's choice reaches the host as a server call made from that component, and a component only takes part in such calls when it replicates (Step 6).

**Template C: attribute set.** Used for `UAS_CoreVitals`. R04 and R08 add the attributes later.

```cpp
// Public/ClassTable/Stubs/AS_CoreVitals.h (TEMPORARY)
#pragma once
#include "AttributeSet.h"
#include "AS_CoreVitals.generated.h"

UCLASS()
class AWAKEN_API UAS_CoreVitals : public UAttributeSet{
    GENERATED_BODY()
};
```

```cpp
// Private/ClassTable/Stubs/AS_CoreVitals.cpp (TEMPORARY)
#include "ClassTable/Stubs/AS_CoreVitals.h"
```

**Template D: cheat manager.** Used for `UAwakenCheatManager`. Doc B22 replaces it.

```cpp
// Public/ClassTable/Stubs/AwakenCheatManager.h (TEMPORARY)
#pragma once
#include "GameFramework/CheatManager.h"
#include "AwakenCheatManager.generated.h"

UCLASS()
class AWAKEN_API UAwakenCheatManager : public UCheatManager{
    GENERATED_BODY()
};
```

```cpp
// Private/ClassTable/Stubs/AwakenCheatManager.cpp (TEMPORARY)
#include "ClassTable/Stubs/AwakenCheatManager.h"
```

**The movement component shell** is not a stub. It is a real file of this framework, and Doc R07 fills it. It must derive from `UCharacterMovementComponent`, because Step 5 swaps it in for the Character's default movement component.

```cpp
// Public/ClassTable/AwakenMovementComponent.h
#pragma once
#include "GameFramework/CharacterMovementComponent.h"
#include "AwakenMovementComponent.generated.h"

UCLASS()
class AWAKEN_API UAwakenMovementComponent : public UCharacterMovementComponent{
    GENERATED_BODY()
};
```

```cpp
// Private/ClassTable/AwakenMovementComponent.cpp
#include "ClassTable/AwakenMovementComponent.h"
```

Build now. The project should compile with the stubs and the shell before you continue.

## Step 3: GameState and its carriers

The GameState is created on every machine and replicates to every machine, including one that joins late, so it is where shared world state lives (B19 3.1, Doc02 19.1). The rule is that the subsystem owning a domain holds the API and the logic, and the carrier holds the state.

**3a. Write one carrier shell.** The five shells are identical apart from their names. Do not tick: Doc02 section 5 forbids polling, and clients raise their local messages from `OnRep_` functions that the owning framework adds later.

```cpp
// Public/ClassTable/Carriers/TimeCarrierComponent.h
#pragma once
#include "Components/ActorComponent.h"
#include "TimeCarrierComponent.generated.h"

UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class AWAKEN_API UTimeCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UTimeCarrierComponent();
};
```

```cpp
// Private/ClassTable/Carriers/TimeCarrierComponent.cpp
#include "ClassTable/Carriers/TimeCarrierComponent.h"

UTimeCarrierComponent::UTimeCarrierComponent(){
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = false;
}
```

`bCanEverTick` is an engine member and keeps its name (Doc02 20.5). Repeat for Weather, Difficulty, Building registry and Cut trees. `UProgressionComponent` is the same shell. Step 2b makes it as a stub until Doc R06 is built, so the GameState compiles.

**3b. Create the carriers inside the GameState.** Default subobjects exist on every machine from the moment the GameState does, so a late joiner receives their state with the first replication. The header only declares the carrier classes (`class UTimeCarrierComponent;`), so the `.cpp` includes their full headers: `CreateDefaultSubobject` needs the complete class. The same rule applies to every `.cpp` in Steps 4 to 7.

```cpp
// Public/ClassTable/AwakenGameState.h
#pragma once
#include "GameFramework/GameStateBase.h"
#include "AwakenGameState.generated.h"

class UTimeCarrierComponent;
class UWeatherCarrierComponent;
class UDifficultyCarrierComponent;
class UBuildingRegistryCarrierComponent;
class UProgressionComponent;
class UCutTreesCarrierComponent;

UCLASS()
class AWAKEN_API AAwakenGameState : public AGameStateBase{
    GENERATED_BODY()
public:
    AAwakenGameState();

    UTimeCarrierComponent* getTime() const{
        return timeCarrier;
    }

    UWeatherCarrierComponent* getWeather() const{
        return weatherCarrier;
    }

    UDifficultyCarrierComponent* getDifficulty() const{
        return difficultyCarrier;
    }

    UBuildingRegistryCarrierComponent* getBuildingRegistry() const{
        return buildingRegistryCarrier;
    }

    UProgressionComponent* getProgression() const{
        return progression;
    }

    UCutTreesCarrierComponent* getCutTrees() const{
        return cutTreesCarrier;
    }

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UTimeCarrierComponent> timeCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UWeatherCarrierComponent> weatherCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDifficultyCarrierComponent> difficultyCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBuildingRegistryCarrierComponent> buildingRegistryCarrier;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProgressionComponent> progression;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCutTreesCarrierComponent> cutTreesCarrier;
};
```

```cpp
// Private/ClassTable/AwakenGameState.cpp
#include "ClassTable/AwakenGameState.h"
#include "ClassTable/Carriers/TimeCarrierComponent.h"
#include "ClassTable/Carriers/WeatherCarrierComponent.h"
#include "ClassTable/Carriers/DifficultyCarrierComponent.h"
#include "ClassTable/Carriers/BuildingRegistryCarrierComponent.h"
#include "ClassTable/Carriers/CutTreesCarrierComponent.h"
#include "ClassTable/Stubs/ProgressionComponent.h"

AAwakenGameState::AAwakenGameState(){
    timeCarrier = CreateDefaultSubobject<UTimeCarrierComponent>(TEXT("TimeCarrier"));
    weatherCarrier = CreateDefaultSubobject<UWeatherCarrierComponent>(TEXT("WeatherCarrier"));
    difficultyCarrier = CreateDefaultSubobject<UDifficultyCarrierComponent>(TEXT("DifficultyCarrier"));
    buildingRegistryCarrier = CreateDefaultSubobject<UBuildingRegistryCarrierComponent>(TEXT("BuildingRegistryCarrier"));
    progression = CreateDefaultSubobject<UProgressionComponent>(TEXT("Progression"));
    cutTreesCarrier = CreateDefaultSubobject<UCutTreesCarrierComponent>(TEXT("CutTreesCarrier"));
}
```

**3c. Rule for subsystems that read a carrier.** On a client the GameState arrives by replication, so a subsystem must not assume it exists at start-up. Fetch it lazily and check for null, or listen for the world's game-state-set event (confirm the exact event in 5.8). Only the host writes a carrier; a client only reads it.

**Hand-off.** Time and Weather are the first to fill: R12 adds the game clock as a 64-bit whole number, the Snowy flag, the sleep set and the skip state (and a `UTimeSaveParticipant` next to the carrier), and B14 adds weather type and strength. The cut-tree placement is confirmed (see "Before you start"). The cut-tree and building-registry carriers can grow large on a big world, so B08 and B01 should choose an incremental replication structure for them (for example Unreal's fast array serializer) before they fill the carriers; the shells here need no change. This note is PROPOSED guidance, not a spec rule.

## Step 4: PlayerState

The PlayerState exists on every machine, one per player, and outlives the pawn (B19 2). Put on it whatever must survive the player's death: the Ability System, the bag data, survival meters, worn gear, and the identity values used by the save.

| Member | Replication | Saved | Built by |
| --- | --- | --- | --- |
| `UAbilitySystemComponent` + `UAS_CoreVitals` (Mixed mode) | Per Mixed mode | Per R08 | This step (shell), R04 and R08 (content) |
| Personal inventory data (`UInventoryData`) and hotbar bindings | Per R01 | Yes, in the Character file | R01 |
| `USurvivalMeterComponent` | Owner only | Yes | B03 |
| `UEquipmentComponent` (confirmed) | Per R05 | Yes | R05 |
| `playerIdentity` | Server | No (it is the key of the save) | B05 |
| `characterId` | Per R13 | Yes, in the Character save header | R13, B05 |
| `openingSceneDone` | Server | Yes, in the Character file | R13, R17 |
| `cosmeticMeshIndex` | Everyone, `COND_None` | No; chosen again each session | R07 |

**4a. Declare the class.** The Ability System goes in the constructor. `AS_CoreVitals` is written `UAS_CoreVitals` in C++ because the `U` is required in front of the project prefix (Doc02 20.2).

```cpp
// Public/ClassTable/AwakenPlayerState.h
#pragma once
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "AwakenPlayerState.generated.h"

class UAbilitySystemComponent;
class UAS_CoreVitals;
class USurvivalMeterComponent;
class UEquipmentComponent;

UCLASS()
class AWAKEN_API AAwakenPlayerState : public APlayerState, public IAbilitySystemInterface{
    GENERATED_BODY()
public:
    AAwakenPlayerState();

    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const override;

    UFUNCTION()
    void OnRep_cosmeticMeshIndex();

    UPROPERTY(ReplicatedUsing=OnRep_cosmeticMeshIndex)
    int32 cosmeticMeshIndex = 0;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UAbilitySystemComponent> abilitySystem;

    UPROPERTY()
    TObjectPtr<UAS_CoreVitals> coreVitals;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USurvivalMeterComponent> survivalMeters;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UEquipmentComponent> equipment;
};
```

```cpp
// Private/ClassTable/AwakenPlayerState.cpp
#include "ClassTable/AwakenPlayerState.h"
#include "ClassTable/Stubs/AS_CoreVitals.h"
#include "ClassTable/Stubs/SurvivalMeterComponent.h"
#include "ClassTable/Stubs/EquipmentComponent.h"
#include "AbilitySystemComponent.h"
#include "Net/UnrealNetwork.h"

AAwakenPlayerState::AAwakenPlayerState(){
    abilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    abilitySystem->SetIsReplicated(true);
    abilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
    coreVitals = CreateDefaultSubobject<UAS_CoreVitals>(TEXT("CoreVitals"));
    survivalMeters = CreateDefaultSubobject<USurvivalMeterComponent>(TEXT("SurvivalMeters"));
    equipment = CreateDefaultSubobject<UEquipmentComponent>(TEXT("Equipment"));
    SetNetUpdateFrequency(100.0f);
}

UAbilitySystemComponent* AAwakenPlayerState::GetAbilitySystemComponent() const{
    return abilitySystem;
}

void AAwakenPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const{
    Super::GetLifetimeReplicatedProps(lifetimeProps);
    DOREPLIFETIME(AAwakenPlayerState, cosmeticMeshIndex);
}

void AAwakenPlayerState::OnRep_cosmeticMeshIndex(){
    // R07 applies the mesh to this player's pawn.
}
```

`GetAbilitySystemComponent`, `GetLifetimeReplicatedProps`, `SetNetUpdateFrequency` and the `OnRep_` form are names Unreal defines or requires (Doc02 20.5). The default PlayerState update rate is low, and GAS needs it raised so ability state does not lag. Confirm the 100 value and the call name on 5.8.

**4b. Why Mixed mode works here.** Mixed replicates effects only to the owning client and minimal data to others, and it needs the Ability System's owner to be owned by the player's controller. A PlayerState is, which is why decision D5 puts it there and not on the pawn.

**4c. Do not let the PlayerState hold the only copy.** The PlayerState goes away when a player leaves. For the 15-minute away hold, the host keeps the bag data as a held record that `DetachBag` can act on (B19 3.2, Doc B20 3.8), and the save reads and writes through `getSnapshotForSave()` and `restoreFromSnapshot()` (Doc02 section 9). Unreal's own inactive-PlayerState reuse for reconnects exists only on `AGameMode`. This project's GameMode derives from `AGameModeBase`, which has no such list, so there is nothing to switch off. The B20 hold is the only mechanism (Amendment 3). If the base class is ever changed to `AGameMode`, override `AddInactivePlayer` and `FindInactivePlayer` so that the engine neither keeps nor reuses PlayerStates.

## Step 5: Character

The Character is the body: it exists on every machine from spawn to death and holds only actions that are fine to lose when it dies (B19 3.3). Nothing on it is saved. The one job it has beyond holding components is binding the player's Ability System to itself as avatar.

| Component | Holds | Owner doc |
| --- | --- | --- |
| `UAwakenMovementComponent` | Custom modes and the one place that collects speed multipliers (D2) | R07 |
| `UHeldItemComponent` | What is being wielded | R01 3.5 |
| `UCombatComponent` | Resolves attacks | R03 |
| `UCarryComponent` | Carry slots; never saved | B07 |
| `UCraftingComponent` | The crafting session; never saved | R02 |
| Build tool component (`UBuildToolComponent`, PROPOSED name) | The placement tool | B01 |
| `UInteractionComponent` | Interaction focus and holds | B18 |
| `UDownedComponent` | Downed state and the bleed-out | B02 4.4 |
| `UShelterComponent` | Shelter value, indoors and near fire; computed on the host about once a second, replicated to its owner only (`COND_OwnerOnly`); never saved. As built by the Weather framework | B14 3.7 |
| Camera rig | The rig itself is a Character component; the settings live on the controller | B04 2 |

**5a. Declare the class and swap in the movement component.** The components are created in the constructor, like the GameState's carriers. The seven component classes and `UAwakenMovementComponent` must already exist: they are the stubs and the shell from Step 2b.

```cpp
// Public/ClassTable/AwakenCharacter.h
#pragma once
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "AwakenCharacter.generated.h"

class UHeldItemComponent;
class UCombatComponent;
class UCarryComponent;
class UCraftingComponent;
class UBuildToolComponent;
class UInteractionComponent;
class UDownedComponent;

UCLASS()
class AWAKEN_API AAwakenCharacter : public ACharacter, public IAbilitySystemInterface{
    GENERATED_BODY()
public:
    AAwakenCharacter(const FObjectInitializer& objectInitializer);

    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
    virtual void PossessedBy(AController* newController) override;
    virtual void OnRep_PlayerState() override;

private:
    void bindAbilitySystem();

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UHeldItemComponent> heldItem;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCombatComponent> combat;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCarryComponent> carry;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCraftingComponent> crafting;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBuildToolComponent> buildTool;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UInteractionComponent> interaction;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDownedComponent> downed;
};
```

```cpp
// Private/ClassTable/AwakenCharacter.cpp
#include "ClassTable/AwakenCharacter.h"
#include "ClassTable/AwakenMovementComponent.h"
#include "ClassTable/AwakenPlayerState.h"
#include "ClassTable/Stubs/HeldItemComponent.h"
#include "ClassTable/Stubs/CombatComponent.h"
#include "ClassTable/Stubs/CarryComponent.h"
#include "ClassTable/Stubs/CraftingComponent.h"
#include "ClassTable/Stubs/BuildToolComponent.h"
#include "ClassTable/Stubs/InteractionComponent.h"
#include "ClassTable/Stubs/DownedComponent.h"
#include "AbilitySystemComponent.h"

AAwakenCharacter::AAwakenCharacter(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer.SetDefaultSubobjectClass<UAwakenMovementComponent>(ACharacter::CharacterMovementComponentName)){
    heldItem = CreateDefaultSubobject<UHeldItemComponent>(TEXT("HeldItem"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
    carry = CreateDefaultSubobject<UCarryComponent>(TEXT("Carry"));
    crafting = CreateDefaultSubobject<UCraftingComponent>(TEXT("Crafting"));
    buildTool = CreateDefaultSubobject<UBuildToolComponent>(TEXT("BuildTool"));
    interaction = CreateDefaultSubobject<UInteractionComponent>(TEXT("Interaction"));
    downed = CreateDefaultSubobject<UDownedComponent>(TEXT("Downed"));
}
```

**5b. Bind the Ability System where B19 says.** B19 sets it up on the server in `PossessedBy` and on a client when the PlayerState arrives, which is `OnRep_PlayerState`. Both call the same function. On a client that function can run before the PlayerState exists, so it returns quietly when the state is null and runs again when the state arrives.

```cpp
UAbilitySystemComponent* AAwakenCharacter::GetAbilitySystemComponent() const{
    const AAwakenPlayerState* awakenState = GetPlayerState<AAwakenPlayerState>();
    if(awakenState == nullptr){
        return nullptr;
    }
    return awakenState->GetAbilitySystemComponent();
}

void AAwakenCharacter::PossessedBy(AController* newController){
    Super::PossessedBy(newController);
    bindAbilitySystem();
}

void AAwakenCharacter::OnRep_PlayerState(){
    Super::OnRep_PlayerState();
    bindAbilitySystem();
}

void AAwakenCharacter::bindAbilitySystem(){
    AAwakenPlayerState* awakenState = GetPlayerState<AAwakenPlayerState>();
    if(awakenState == nullptr){
        return;
    }
    UAbilitySystemComponent* abilitySystem = awakenState->GetAbilitySystemComponent();
    if(HasAuthority()){
        abilitySystem->CancelAllAbilities();
    }
    abilitySystem->InitAbilityActorInfo(awakenState, this);
}
```

`CancelAllAbilities` is a minimal stand-in for what R04 3.5 requires: when a pawn dies or is replaced, all active abilities end and their tags clear before the new pawn is bound. R04 and R08 own the full sequence, so replace these lines with their call. Only the server cancels: `OnRep_PlayerState` also runs on a client for every other player's Character, and a client must not cancel abilities on another player's Ability System. Clients see the result through replication. `InitAbilityActorInfo` still runs on every machine.

**5c. NPCs are not players.** An NPC keeps its Ability System on the pawn with Minimal replication, and its AI controller exists on the server only (B19 3.8). If NPCs share this Character class, the NPC subclass creates its own Ability System and overrides `GetAbilitySystemComponent`; `bindAbilitySystem` already does nothing without a PlayerState. If R16 and B12 use a separate pawn class, nothing here changes.

## Step 6: PlayerController

The PlayerController exists only on the owning machine and on the host, so it holds what is local to one player's screen and input, plus the channel through which that player talks to the host (B19 3.4). Nothing on it is authoritative.

| Member | Notes | Owner doc |
| --- | --- | --- |
| Enhanced Input mapping contexts | All input goes through Enhanced Input (D7). Added for the local player only | R04, B17 |
| Camera settings and view target logic | Field of view, shake scale, head bob scale. The rig is on the Character | B04 |
| `UScreenEffectComponent` (confirmed) | Blood and low-health screen effects. Local only, never replicated | B04 |
| `UDialogueComponent` (confirmed) | Active node while a conversation is open. The host runs the session and validates each choice (B19 amendment, Index A87) | R11 |
| `UAudioListenerComponent` | Danger estimate, shelter value (read from the Character's `UShelterComponent`) and water closeness for audio | R09 |
| `UCosmeticEventRelayComponent` (**NOT DONE**, PROPOSED, Doc B21 A.3; add it when B21 is built) | The unreliable client call that carries a cosmetic event from the host to this player. Holds no state, never saved | B21 |
| HUD and every screen | Local only | B17 |
| `UAwakenCheatManager` | Non-shipping builds only | B22 |

**6a. Decide which components exist where.** A guest's controller also exists on the host. The dialogue component must exist there too, because the host validates the guest's choices through it. The screen-effect and audio-listener components are purely local, so create them only on the machine that owns the controller. That keeps the host from running a screen effect or an audio listener for every remote player. The dialogue component also has to replicate: the guest's choice reaches the host as a server call made from this component, and a component takes part in such calls only when it replicates. The stub from Step 2b already does this, and the real class from R11 must keep it.

```cpp
// Public/ClassTable/AwakenPlayerController.h
#pragma once
#include "GameFramework/PlayerController.h"
#include "AwakenPlayerController.generated.h"

class UInputMappingContext;
class UDialogueComponent;
class UScreenEffectComponent;
class UAudioListenerComponent;

UCLASS()
class AWAKEN_API AAwakenPlayerController : public APlayerController{
    GENERATED_BODY()
public:
    AAwakenPlayerController();

    virtual void BeginPlay() override;

    // (debugRespawn and serverDebugRespawn were here. Removed, SIM-GFC-001.)

private:
    void addInputMappings();

    UPROPERTY(EditDefaultsOnly, Category="Awaken|Input")
    TArray<TObjectPtr<UInputMappingContext>> defaultMappings;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDialogueComponent> dialogue;

    UPROPERTY()
    TObjectPtr<UScreenEffectComponent> screenEffects;

    UPROPERTY()
    TObjectPtr<UAudioListenerComponent> audioListener;
};
```

```cpp
// Private/ClassTable/AwakenPlayerController.cpp
#include "ClassTable/AwakenPlayerController.h"
#include "ClassTable/AwakenGameMode.h"
#include "ClassTable/Stubs/DialogueComponent.h"
#include "ClassTable/Stubs/ScreenEffectComponent.h"
#include "ClassTable/Stubs/AudioListenerComponent.h"
#include "ClassTable/Stubs/AwakenCheatManager.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

AAwakenPlayerController::AAwakenPlayerController(){
    dialogue = CreateDefaultSubobject<UDialogueComponent>(TEXT("Dialogue"));
#if UE_WITH_CHEAT_MANAGER
    CheatClass = UAwakenCheatManager::StaticClass();
#endif
}

void AAwakenPlayerController::BeginPlay(){
    Super::BeginPlay();
    if(!IsLocalController()){
        return;
    }
    screenEffects = NewObject<UScreenEffectComponent>(this);
    screenEffects->RegisterComponent();
    audioListener = NewObject<UAudioListenerComponent>(this);
    audioListener->RegisterComponent();
    addInputMappings();
}

void AAwakenPlayerController::addInputMappings(){
    UEnhancedInputLocalPlayerSubsystem* inputSubsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if(inputSubsystem == nullptr){
        return;
    }
    for(int32 index = 0; index < defaultMappings.Num(); index++){
        inputSubsystem->AddMappingContext(defaultMappings[index], 0);
    }
}

```

`CheatClass`, `BeginPlay` and `UE_WITH_CHEAT_MANAGER` are Unreal names and stay as defined (Doc02 20.5). The cheat-manager lines compile against the stub from Step 2b until B22 replaces it. (`debugRespawn` and `serverDebugRespawn` were an optional test helper. They are removed from the code, SIM-GFC-001: a server call exists in every build, and a Shipping client could have asked the server to destroy its pawn.)

**6b. Keep input on the controller, actions on the Character.** The mapping contexts bind input to Gameplay Abilities and to the Character's components. A mapping asset stays a data asset, so a new binding needs no C++ (Constitution 2.3). R04 and B17 supply the actual mapping assets and settings screen.

## Step 7: GameMode and the start-up order

The GameMode exists only on the host or the single-player machine, and it is never replicated (B19 2). It owns join approval, the flow that finds a player's Character save and restores the pawn, and the rules of the session. Give it no replicated property and no state a client needs.

**The order B19 section 4 asks for (PROPOSED).**

1. The GameState and its carriers exist.
2. The host restores the carriers: Doc B06 3.6 World restore, steps 1 to 12, which start with difficulty and the clock.
3. The GameMode then runs the Player restore, steps P1 to P6, for each player.
4. The Ability System is set up on the server when the pawn is possessed, and on a client when its PlayerState arrives (Step 5).

Unreal starts a player the moment the map loads, which can be before step 2 is done. So the GameMode holds each starting player until B06 reports that the world restore has finished, and it never lets the engine spawn the pawn at a default start, because B06 P3 spawns it at the saved position.

**Until B06 exists (TEMPORARY).** Nothing calls `onWorldRestoreFinished` yet and `beginPlayerRestore` is empty, so with the gate in place no pawn would ever spawn, and tests 1, 5, 6 and 7 could not pass. The code below therefore has two temporary stand-ins. `StartPlay` calls `onWorldRestoreFinished` right away, and `beginPlayerRestore` calls the engine's `RestartPlayer`, which spawns the pawn at a PlayerStart in the map. When Doc B06 3.6 is built, delete the `StartPlay` override and replace the `RestartPlayer` call with the Player restore steps P1 to P6. The `Restore gate` log lines are for test 7; they have no effect on the game and may stay.

**7a. The class.** `worldRestored` is a plain member, not a reflected property, because the GameMode is host-only.

```cpp
// Public/ClassTable/AwakenGameMode.h
#pragma once
#include "GameFramework/GameModeBase.h"
#include "AwakenGameMode.generated.h"

UCLASS()
class AWAKEN_API AAwakenGameMode : public AGameModeBase{
    GENERATED_BODY()
public:
    AAwakenGameMode();

    virtual void PreLogin(const FString& options, const FString& address, const FUniqueNetIdRepl& uniqueId, FString& errorMessage) override;
    virtual void StartPlay() override; // TEMPORARY, see "Until B06 exists"
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* newPlayer) override;

    // Called by Doc B06 when World restore step 13 is reached, also for a new game with no restore.
    void onWorldRestoreFinished();

private:
    void beginPlayerRestore(APlayerController* player);

    bool worldRestored = false;
    TArray<TWeakObjectPtr<APlayerController>> pendingPlayers;
};
```

```cpp
// Private/ClassTable/AwakenGameMode.cpp
#include "ClassTable/AwakenGameMode.h"
#include "ClassTable/AwakenGameState.h"
#include "ClassTable/AwakenPlayerState.h"
#include "ClassTable/AwakenPlayerController.h"
#include "ClassTable/AwakenCharacter.h"

AAwakenGameMode::AAwakenGameMode(){
    GameStateClass = AAwakenGameState::StaticClass();
    PlayerStateClass = AAwakenPlayerState::StaticClass();
    PlayerControllerClass = AAwakenPlayerController::StaticClass();
    DefaultPawnClass = AAwakenCharacter::StaticClass();
}

void AAwakenGameMode::PreLogin(const FString& options, const FString& address, const FUniqueNetIdRepl& uniqueId, FString& errorMessage){
    Super::PreLogin(options, address, uniqueId, errorMessage);
    if(!errorMessage.IsEmpty()){
        return;
    }
    // B05 checks the build number and the content hash, then B20 checks capacity and bans.
    // Set errorMessage to their reason to refuse the join.
}

// TEMPORARY until Doc B06 3.6 calls onWorldRestoreFinished itself: release the held players at once.
void AAwakenGameMode::StartPlay(){
    Super::StartPlay();
    // TEMPORARY: the host clock does not run until initializeNewWorld or restoreFromSnapshot has been called (Time guide 14.2).
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        if(!time->isClockReady()){
            time->initializeNewWorld();
        }
    }
    onWorldRestoreFinished();
}

void AAwakenGameMode::HandleStartingNewPlayer_Implementation(APlayerController* newPlayer){
    if(!worldRestored){
        UE_LOG(LogTemp, Warning, TEXT("Restore gate: player held")); // optional removable test code
        pendingPlayers.AddUnique(newPlayer);
        return;
    }
    beginPlayerRestore(newPlayer);
}

void AAwakenGameMode::onWorldRestoreFinished(){
    UE_LOG(LogTemp, Warning, TEXT("Restore gate: onWorldRestoreFinished")); // optional removable test code
    worldRestored = true;
    for(int32 index = 0; index < pendingPlayers.Num(); index++){
        if(pendingPlayers[index].IsValid()){
            beginPlayerRestore(pendingPlayers[index].Get());
        }
    }
    pendingPlayers.Reset();
}

void AAwakenGameMode::beginPlayerRestore(APlayerController* player){
    UE_LOG(LogTemp, Warning, TEXT("Restore gate: beginPlayerRestore")); // optional removable test code
    // Doc B06 3.6 P1 to P6 run from here: identity, source (held state, Character file or new),
    // spawn at the saved position, bag reconciliation, per-player restore, loading cover.
    // P3 spawns with RestartPlayerAtTransform, never with the default start.
    // TEMPORARY: until B06 exists, a plain engine start at a PlayerStart in the map.
    RestartPlayer(player);
}
```

`GameStateClass`, `PlayerStateClass`, `PlayerControllerClass`, `DefaultPawnClass`, `HandleStartingNewPlayer_Implementation`, `StartPlay`, `PreLogin` and `RestartPlayer` are Unreal names and keep their form (Doc02 20.5). The hook `onWorldRestoreFinished` is the adopted way to meet B19 section 4; B06 owns when it is called, and Amendment 2 adds it to B06 3.6.

**7a2. The restore message for Doc B21 (PROPOSED, Amendment 7, NOT DONE: add it when B21 is built).** When B21 is built, `onWorldRestoreFinished` also raises the local message `GameFlow.WorldRestored` on the host. Put the call first in the function, before the loop that releases the held players, so the environment manager snaps to the restored time and weather before any pawn exists. The tag belongs to B06 (declare it in the GameFlow tag files) and the payload struct name is PROPOSED. The temporary `StartPlay` already calls `onWorldRestoreFinished`, so the message fires today and B21 can be tested before B06 exists. A guest has no restore of its own; B20 raises the same message at join step 7 (PROPOSED).

```cpp
// First lines of onWorldRestoreFinished, once the tag and struct exist (PROPOSED)
UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_GameFlow_WorldRestored.GetTag(), FS_GameFlowWorldRestored());
```

**7b. Join approval.** Override `PreLogin` to refuse a join before the player is admitted. A non-empty error string rejects the join. B05 owns the build-number and content-hash check, and B20 owns the capacity and ban rules, so `PreLogin` only forwards to them and returns their reason. The skeleton is in 7a. As far as is known, `PreLogin` runs only for players who connect over the network, so the host's own player is not screened by it; confirm this on 5.8 (see "Still open").

**7c. What stays out of the GameMode.** No carrier state, and no per-player data that must survive the pawn. The save subsystem writes the files, and the GameMode only triggers the restore.

## Step 8: Subsystems

B19 does not ask you to write the subsystems; each owning framework does. It asks that each one has the right base class and exists on the right machines. The base-class choice follows Doc00 section 3: state that must exist before any world and survive level changes goes in a game instance subsystem, and shared world-level runtime state goes in a world subsystem.

**8a. Game instance subsystems** derive from `UGameInstanceSubsystem` and exist once per machine for the whole run. Nothing needs to be written for the game instance class itself, because subsystems are created automatically on the default `UGameInstance`. The list is `UGameFlowSubsystem`, `USessionHandshakeSubsystem`, `ULoadingScreenSubsystem`, `UMoviePlayerBridgeSubsystem`, `USaveSubsystem` (confirmed), `UDifficultySubsystem`, `UAudioSubsystem`, `ULocalizationService` and `USessionSubsystem` (B20). `UDifficultySubsystem` is here, not a world subsystem, because B06 applies difficulty before the level opens; the host's value is mirrored to clients through the Difficulty carrier on the GameState.

**8b. Server-only world subsystems** should not exist on a client at all. Unreal creates a world subsystem on every machine unless the class declines, so write one small base class and derive the server-only subsystems from it. Offline play and the host both count as the server; only a pure client is excluded.

```cpp
// Public/ClassTable/AwakenServerWorldSubsystem.h
#pragma once
#include "Subsystems/WorldSubsystem.h"
#include "AwakenServerWorldSubsystem.generated.h"

UCLASS(Abstract)
class AWAKEN_API UAwakenServerWorldSubsystem : public UWorldSubsystem{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
};
```

```cpp
// Private/ClassTable/AwakenServerWorldSubsystem.cpp
#include "ClassTable/AwakenServerWorldSubsystem.h"
#include "Engine/World.h"

bool UAwakenServerWorldSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }
    const UWorld* world = Cast<UWorld>(outer);
    if(world == nullptr){
        return false;
    }
    return world->GetNetMode() != NM_Client;
}
```

Derive these from it: `UWeatherSubsystem`, `UBuildingSubsystem`, `UCheckpointSubsystem`, `UTransportSubsystem`, `USpawnSubsystem`, `UFactionRelationshipSubsystem`. Whether `UAwarenessRegistry` and the tree registry are subsystems is not stated in B19, so follow their own documents (B12, B08).

The net mode of a client world may not be known when subsystems are created. Test 3 in Step 10 checked this on UE 5.8 and it passed: the probe logged only in the host world. If it ever fails, create the subsystem everywhere and make every public function return early without authority.

**8c. World subsystems that exist on every machine** derive from `UWorldSubsystem` directly. Most are local presentation: `UCinematicSubsystem`, `UVFXSubsystem`, `UCosmeticEventSubsystem`, `UWaterRegistrySubsystem` (PROPOSED, Doc B21 C.2: the loaded water bodies by BodyId, local, never saved) and the non-shipping `UAwakenDevSubsystem`. **`UTimeSubsystem` is the exception** (Doc R12 7, added after the R12 review): it is not presentation, but a client must extrapolate the replicated clock and raise the local Time messages from the Time carrier's OnRep functions (Doc02 19.2), so it exists everywhere. Only the host changes state: every function that writes returns early without authority. Do not derive it from `UAwakenServerWorldSubsystem`. `AEnvironmentManager` is a local actor, one per world.

`UAwakenDevSubsystem` must not exist in a Shipping build. Doc B22 gives it this override (PROPOSED rule), with `virtual bool ShouldCreateSubsystem(UObject* outer) const override;` declared in its header:

```cpp
bool UAwakenDevSubsystem::ShouldCreateSubsystem(UObject* outer) const{
#if UE_BUILD_SHIPPING
    return false;
#else
    return Super::ShouldCreateSubsystem(outer);
#endif
}
```

**8d. Level actors** (B19 3.7) are placed objects or are created from records as an area streams in: `ACheckpointActor`, `ASpawnPoint`, `AEnemyZoneActor`, `ASavePoint`, trigger volumes, `ABuildingPieceActor`, `ABlueprintSiteActor`, `ATransportLinkActor`, `ADeathBagActor`, `AHarvestableCorpseActor`, `AWaterBody` (Doc B21 Part C) and `AEnvironmentZoneVolume` (Doc B21 B.7; client-local, not replicated, PROPOSED). Each holds no state that is not also in a record, so streaming an area out loses nothing (Doc02 18.1).

**8e. The probe for test 3 was removed (K69).** `UAwakenServerProbeSubsystem` is no longer in the code. Test 3 is checked with the log lines of the real server-only subsystems that now exist.

The net mode numbers are 0 Standalone, 1 dedicated server, 2 listen server and 3 client.

## Step 9: Register the classes

1. Build and open the editor. Create one Blueprint subclass of each core class with your project's naming, so designers set data such as input mapping contexts without touching C++.
2. On the gameplay map, set the World Settings GameMode override to the GameMode Blueprint, or set it under Project Settings, Maps & Modes. The C++ constructor already points the GameMode at the other four classes, so point its Blueprint at the Blueprint versions of them.
3. Leave the game instance class as the default. Every subsystem in Step 8 is created automatically.
4. Open the GameState Blueprint and confirm all six carriers show in its component list (Time, Weather, Difficulty, Building registry, Progression and Cut trees). The list also shows Time Save, which is a save participant and not a carrier (see "Count of GameState components").
5. The main menu map belongs to B06's flow, so decide there whether it uses this GameMode. If it does, the restore gate in Step 7 will hold the player until B06 calls `onWorldRestoreFinished`.
6. Place one `PlayerStart` actor in the test map. The temporary bootstrap in Step 7 spawns the pawn there; without it no pawn appears.

## Step 10: Test on a listen server

Place a `PlayerStart` in the map first (Step 9). Run in the editor with Play as Listen Server and two players, then repeat once as Standalone. Each test names what you should see. You can read most results without code in the World Outliner while playing: use the world picker at the top of the Outliner to switch between the server and client worlds, read the Type column, and select an actor to see its components in the Details panel (the label of the picker may differ on 5.8). Tests 3 and 7 read the Output Log, and test 8 is a command-line build.

| # | Test | Expected result |
| --- | --- | --- |
| 1 | Standalone, with a PlayerStart in the map: read the classes of GameMode, GameState, PlayerState, controller and pawn in the World Outliner during play | All five are the Awaken classes |
| 2 | Client window: check the GameMode | It does not exist on the client |
| 3 | Listen server, two players: read the Output Log for `ServerProbe created` lines (Step 8e) | At least one line with `netMode=2` for the host's world, and no line with `netMode=3` (a client world). A client world name has a different `UEDPIE_<number>_` prefix. A line for the editor's own map when the editor starts can be ignored |
| 4 | Client window: select the GameState in the World Outliner and read its components in the Details panel | All six carriers exist and each has Component Replicates ticked. `Time Save` also exists (a save participant, not a carrier) |
| 5 | (Amended Dec 18: `debugRespawn` is removed.) Kill a player with `Awaken.Death.Force` and let the normal respawn run, on the host and then on the client | The PlayerState is the same object before and after (same name in the Outliner), and the pawn is a new one |
| 6 | `showdebug abilitysystem` on the host and on the owning client | The avatar is the current pawn on both, after possession and after every respawn |
| 7 | In a listen-server run, read the three `Restore gate` lines in the Output Log | The first line is `player held` for the host's own player, then `onWorldRestoreFinished`, then `beginPlayerRestore` for each player. `beginPlayerRestore` never comes first. The GameState exists before the first player logs in, so the first line also proves it |
| 8 | Close the editor, then build the Shipping game target from a Command Prompt: `Build.bat TheAwaken Win64 Shipping -Project="<project folder>\TheAwaken.uproject" -WaitMutex`. Also compile the Development Editor target | Both end with `Result: Succeeded`. The cheat manager itself can only be checked once B22 builds the real one: it must exist on the controller in Development and not in Shipping |

All eight passed on 21 Oct 2026 (see "Test results"). The old test 5 (late join with a temporary `testValue`) is retired and needs no code.

**Done when** all eight pass and the Doc02 20.7 checklist holds:

- No project-declared variable or function is PascalCase, and no boolean has a `b` prefix. Engine names such as `bCanEverTick`, `GetAbilitySystemComponent` and `OnRep_` functions are the 20.5 exceptions.
- Every `}` stands alone on its line, `else` is written `}else{`, and braces are present everywhere.
- The Files To Create tree in Step 2 matches the disk.
- Format-on-save is off, or configured to reproduce 20.4 exactly (Doc02 20.6).
- Every item in "Temporary code to remove" is either removed or still listed there with the document that will replace it.

## Step 11: The optimization layer, as built (added Dec 18, 2026)

This step was written from the code after the optimization pass (cards FIX-3 to FIX-23 and decisions D2 to D10). Every block is the file as it is in the project. The other frameworks call these; none of them is optional. The numbers in them are **starting values to be tested** (D3, D5), not final.

### 11.1 The rule every writer follows

A replicated value on an actor that may be network dormant is **never sent** unless the actor is woken first. So every function that writes such a value calls `AwakenNet::wakeForWrite(actor, ...)` before the write (FIX-5). Placed pieces, lines, blueprint sites, Save Points, climb points, loose items, corpses, death bags, crafting and processing stations, transport lines and interaction locks all follow it.

### 11.2 `AwakenNetWake.h` (FIX-5, FIX-4)

`Public/GameFrameworkClassTable/AwakenNetWake.h`

```cpp
// Public/GameFrameworkClassTable/AwakenNetWake.h
// FIX-5 (wake before write). One helper for every write to a replicated value on an actor that may be network dormant (placed pieces, loose
// items, corpses, bags, lines, Save Points). A write while the channel sleeps is never sent, so other players keep the old value. Call it
// FIRST, then change the value. FlushNetDormancy sends the actor once and leaves its dormancy as it was, so it goes back to sleep by itself.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace AwakenNet{
    /** Host only. Wakes a dormant actor for one update before a replicated value changes. sendNow also asks for the update this frame. */
    inline void wakeForWrite(AActor* actor, bool sendNow = false){
        if(actor == nullptr || !actor->HasAuthority()){
            return;
        }
        if(actor->NetDormancy > DORM_Awake){
            actor->FlushNetDormancy();
        }
        if(sendNow){
            actor->ForceNetUpdate();
        }
    }

    /** FIX-4: a placed, rarely changing actor (a line, a Save Point, a climb point, a blueprint site) goes network dormant a moment after it
     *  spawns, as a placed piece does (B01-07). Every later write must use wakeForWrite first. cullDistanceCm 0 = keep the actor's. */
    inline void goDormantSoon(AActor* actor, float cullDistanceCm = 0.0f, float delaySeconds = 2.0f){
        if(actor == nullptr || !actor->HasAuthority() || actor->GetWorld() == nullptr){
            return;
        }
        if(cullDistanceCm > 0.0f){
            actor->SetNetCullDistanceSquared(FMath::Square(cullDistanceCm));
        }
        FTimerHandle handle;
        actor->GetWorld()->GetTimerManager().SetTimer(handle, FTimerDelegate::CreateWeakLambda(actor, [actor](){
            actor->SetNetDormancy(DORM_DormantAll);
        }), delaySeconds, false);
    }

    /** The same for a replicated value on a component: its owner's channel is the one that sleeps. */
    inline void wakeForWrite(UActorComponent* component, bool sendNow = false){
        wakeForWrite(component != nullptr ? component->GetOwner() : nullptr, sendNow);
    }
}
```

### 11.3 `UAwakenNetRestComponent` (FIX-4, D2, D3)

How a numerous world object replicates once it comes to rest. Loose items, corpses and death bags create one in their constructor and configure it from their own settings class. `Sleep` is network dormant once at rest; `LowRate` is never dormant, with a low update rate while at rest (the per-class fallback of D2). Host only.

`Public/GameFrameworkClassTable/AwakenNetRestComponent.h`

```cpp
// Public/GameFrameworkClassTable/AwakenNetRestComponent.h
// FIX-4 (D2, D3): how a numerous world object replicates once it comes to rest. Loose items, corpses and death bags create one in their
// constructor and configure it from their settings class. Sleep = network dormant once the body rests, woken by any write (FIX-5) or a
// physics wake. LowRate = never dormant, a low update rate while at rest (the per-class fallback of D2). The host only.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AwakenNetRestComponent.generated.h"

class UPrimitiveComponent;

UENUM(BlueprintType)
enum class E_NetRestMode : uint8{
    Sleep,     // dormant once at rest (D2 default)
    LowRate    // never dormant: a low rate at rest
};

UCLASS(ClassGroup = (Net), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UAwakenNetRestComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UAwakenNetRestComponent();

    /** Call once on the host (BeginPlay). movingHz: rate while moving. restHz: rate at rest in LowRate mode. cullDistanceCm: 0 = keep the actor's.
     *  watchPhysics: follow the root body's sleep and wake events (loose items); false = the owner reports rest itself (corpses, bags). */
    void configure(E_NetRestMode inMode, float movingHz, float restHz, float cullDistanceCm, bool watchPhysics);

    /** The owner came to rest (or was placed and does not move). */
    void notifyRested();
    /** The owner moves again, or is about to change a replicated value. */
    void notifyMoving();

    E_NetRestMode getMode() const{
        return mode;
    }

protected:
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
    UFUNCTION()
    void onBodySleep(UPrimitiveComponent* sleepingComponent, FName boneName);
    UFUNCTION()
    void onBodyWake(UPrimitiveComponent* wakingComponent, FName boneName);

    E_NetRestMode mode = E_NetRestMode::Sleep;
    float movingRate = 10.0f;
    float restRate = 2.0f;
    bool isResting = false;
    FTimerHandle restTimer;
    TWeakObjectPtr<UPrimitiveComponent> watchedBody;
};
```

### 11.4 `UAwakenNetSettings` (D5, D3, FIX-16)

Project Settings, network numbers of the class-table actors that have no settings class of their own: the PlayerState rate (was 100 Hz, above the frame rate; now a data value, 30 to start, never below a floor) and the player character's net cull distance (300 m to start; the engine default was 150 m).

`Public/GameFrameworkClassTable/AwakenNetSettings.h`

```cpp
// Public/GameFrameworkClassTable/AwakenNetSettings.h
// D5 and D3 (FIX-16, FIX-4): network numbers of the B19 class-table actors that have no settings class of their own. Project Settings ->
// Game -> Awaken Net, saved in DefaultGame.ini. Every value is a starting value, to be tested.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenNetSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Net"))
class THEAWAKEN_API UAwakenNetSettings : public UDeveloperSettings{
    GENERATED_BODY()
public:
    UAwakenNetSettings(){
        CategoryName = TEXT("Game");
    }

    /** D5 (OPT-CLS-001): how often each PlayerState is considered for every guest. Was 100 Hz (above the frame rate). Start at 30, lower toward
     *  10 after testing. Discrete changes (a hit, equip, life state) call ForceNetUpdate and stay immediate. */
    UPROPERTY(Config, EditAnywhere, Category = "PlayerState", meta = (ClampMin = "2", Units = "Hz")) float playerStateNetRate = 30.0f;
    /** D5: never lower than this, so nothing goes stale. */
    UPROPERTY(Config, EditAnywhere, Category = "PlayerState", meta = (ClampMin = "1", Units = "Hz")) float playerStateMinNetRate = 2.0f;

    /** D3: the net cull distance of a player character. Starting value 300 m (the D3 test value; the engine default was 150 m).
     *  0 = the engine default. Players never sleep, so a longer distance costs the host movement updates for every player to every
     *  guest: test it with 8 players before release. */
    UPROPERTY(Config, EditAnywhere, Category = "Player Character", meta = (ClampMin = "0", Units = "cm")) float playerCharacterCullDistanceCm = 30000.0f;

    static const UAwakenNetSettings* get(){
        return GetDefault<UAwakenNetSettings>();
    }
};
```

### 11.5 Relevance: `URelevanceSettings` and `URelevanceSubsystem` (D6, FIX-3, FIX-10, FIX-21)

One owner of "how relevant is this character to the players". Every game world has one. A timer assigns each player, AI and corpse a tier and broadcasts changes. On the host every player's pawn counts as a viewer; on a client only the local players count. AI rows are applied by the AI simulation (Doc B12); pose rows for players and corpses are applied here. A tier is applied at registration (FIX-3). A remote player's pose slows with distance and never stops; the local player's own body always animates. `areFootstepsAllowed` is the gate for footstep sound and traces (FIX-21).

`Public/GameFrameworkClassTable/RelevanceSettings.h`

```cpp
// Public/GameFrameworkClassTable/RelevanceSettings.h
// D6 (FIX-10): the project-wide relevance table. Project Settings -> Game -> Awaken Relevance, saved in DefaultGame.ini. The AI rows stay in
// UAINPCSettings (hostileTierSettings, friendlyTierSettings); this class holds the update rate and the rows of players and corpses. Every
// value is a starting value, to be tested.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "RelevanceSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Relevance"))
class THEAWAKEN_API URelevanceSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    URelevanceSettings();

    static const URelevanceSettings* get(){
        return GetDefault<URelevanceSettings>();
    }

    /** How often URelevanceSubsystem assigns every registered character a tier. One timer per world, on the host and on every client. */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance", meta = (ClampMin = "0.05", Units = "s")) float updateIntervalSeconds = 0.25f;

    /** Rows of a player character that is not controlled on this machine (the local player's own body always runs at full rate). Only the
     *  pose columns (poseTickEnabled, poseTickInterval, skipPoseWhenNotRendered) and footstepsEnabled are used: a remote player's movement
     *  is driven by its own machine, and no player is ever frozen at a distance. The AI-only columns are ignored. */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance") TMap<E_SimulationTier, FS_TierSettings> playerTierSettings;

    /** Rows of a harvestable corpse (B08). Only the pose columns are used (the corpse body is a ragdoll with no animation). */
    UPROPERTY(Config, EditAnywhere, Category = "Relevance") TMap<E_SimulationTier, FS_TierSettings> corpseTierSettings;

    // A tier applies up to its maxDistanceCm (inclusive); Dormant beyond Far. Same rule as UAINPCSettings::pickTier.
    static E_SimulationTier pickTierFromRows(const TMap<E_SimulationTier, FS_TierSettings>& rows, float distanceCm);
    static const FS_TierSettings& getRow(const TMap<E_SimulationTier, FS_TierSettings>& rows, E_SimulationTier tier);
};
```

`Public/GameFrameworkClassTable/RelevanceSubsystem.h`

```cpp
// Public/GameFrameworkClassTable/RelevanceSubsystem.h
// D6 (FIX-10, OPT-ALL-002, OPT-AI-005, OPT-ANI-001): the one owner of "how relevant is this character to the players". Every game world has
// one, on the host and on every client. Players, AI and corpses register; one timer at URelevanceSettings::updateIntervalSeconds assigns each
// a tier (E_SimulationTier) from its distance to the nearest player, and broadcasts the changes. Readers (the AI simulation, the footstep
// gate) ask this subsystem instead of measuring distances themselves.
//
// Which players count:
// - host (and standalone): every player's pawn. The AI rows decide gameplay cost (perception, think rate), so an AI near any guest stays Near.
// - client: only this machine's own players. A client applies presentation only (the pose and footsteps), so what matters is its own view.
//
// Who applies a tier:
// - AI on the host: UAISimulationSubsystem (it listens to onTierChanged and applies the whole AI row: perception, think rate, movement,
//   net rate, pose).
// - Everything else (players, corpses, AI on a client): this subsystem, the pose columns of the row (applyPoseRow).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "RelevanceSubsystem.generated.h"

class USkeletalMeshComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenRelevance, Log, All);

// Which table a registered actor reads its rows from.
UENUM(BlueprintType)
enum class E_RelevanceKind : uint8{
    Player,   // URelevanceSettings::playerTierSettings
    AI,       // UAINPCSettings hostile or friendly rows (hostility read at every pass)
    Corpse    // URelevanceSettings::corpseTierSettings
};

// actor, previous tier, new tier
DECLARE_MULTICAST_DELEGATE_ThreeParams(FD_RelevanceTierChanged, AActor*, E_SimulationTier, E_SimulationTier);

UCLASS()
class THEAWAKEN_API URelevanceSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static URelevanceSubsystem* get(const UObject* worldContext);

    // Picks the tier now and applies it (except AI on the host, which UAISimulationSubsystem applies). Returns the tier. No broadcast.
    E_SimulationTier registerActor(AActor* actor, E_RelevanceKind kind);
    void unregisterActor(const AActor* actor);
    bool isRegistered(const AActor* actor) const;
    // Near for an actor that is not registered: nothing unknown is ever skipped.
    E_SimulationTier getTier(const AActor* actor) const;
    // The row of the actor's current tier (a default row, everything on, when not registered).
    const FS_TierSettings& getTierSettings(const AActor* actor) const;
    int32 getRegisteredCount() const{
        return entries.Num();
    }

    // FIX-21 / D6: may this walker's footstep notify play a sound and trace? True when nothing says otherwise.
    static bool areFootstepsAllowed(const AActor* walker);

    // One pass over every registered actor (the timer; public for tests and Awaken.AI.Tiers).
    void updateTiers();
    // Re-applies the actor's current tier, for example after its controller changed (the local player's own body runs at full rate).
    void reapply(AActor* actor);

    // The pose columns of a row on one mesh: tick on or off, tick interval, skip the pose when not drawn.
    static void applyPoseRow(USkeletalMeshComponent* mesh, const FS_TierSettings& row);
    // The full-rate pose of the local player's own body.
    static void applyFullRatePose(USkeletalMeshComponent* mesh);

    // Tests: the player locations a pass uses instead of the player pawns.
    void setPlayerLocationsOverrideForTest(const TArray<FVector>& locations){
        playerLocationsOverride = locations;
        hasPlayerLocationsOverride = true;
    }
    void clearPlayerLocationsOverrideForTest(){
        playerLocationsOverride.Reset();
        hasPlayerLocationsOverride = false;
    }

    FD_RelevanceTierChanged onTierChanged;

private:
    struct FRelevanceEntry{
        E_RelevanceKind kind = E_RelevanceKind::Player;
        E_SimulationTier tier = E_SimulationTier::Near;
    };
    struct FPlayerPoint{
        FVector location = FVector::ZeroVector;
        const AActor* pawn = nullptr;   // the player's own pawn: never measured against itself
    };

    TArray<FPlayerPoint> getPlayerPoints() const;
    float distanceToNearestPlayer(const AActor& actor, const TArray<FPlayerPoint>& players) const;
    E_SimulationTier pickTier(const AActor& actor, E_RelevanceKind kind, const TArray<FPlayerPoint>& players) const;
    static const FS_TierSettings& rowFor(const AActor& actor, E_RelevanceKind kind, E_SimulationTier tier);
    static bool isLocalPlayerBody(const AActor& actor, E_RelevanceKind kind);
    // What this subsystem applies itself (see the header comment).
    void applyLocal(AActor& actor, E_RelevanceKind kind, E_SimulationTier tier) const;

    TMap<TWeakObjectPtr<AActor>, FRelevanceEntry> entries;
    TArray<FVector> playerLocationsOverride;
    bool hasPlayerLocationsOverride = false;
    FTimerHandle updateTimer;
};
```

### 11.6 `UMessageFanOutSubsystem` (FIX-9, OPT-ALL-001)

One listener per channel per world instead of one per character. It computes the key of each message (the victim, the player's pawn, a building piece id) and calls only the entries waiting for that key. A hit on one character no longer runs a call on every character. The handles unregister through the game instance's router and are safe after the world is gone (SIM-CARRY-001, SIM-AI-001).

`Public/GameFrameworkClassTable/MessageFanOutSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "MessageFanOutSubsystem.generated.h"

class UMessageFanOutSubsystem;

// FIX-9 (OPT-ALL-001): what a fan-out entry waits for. An actor (the victim, the player's pawn) or an id (a building piece).
struct THEAWAKEN_API FS_FanOutKey{
    FObjectKey object;
    FGuid id;

    static FS_FanOutKey ofObject(const UObject* object){
        FS_FanOutKey key;
        key.object = FObjectKey(object);
        return key;
    }
    static FS_FanOutKey ofId(const FGuid& id){
        FS_FanOutKey key;
        key.id = id;
        return key;
    }
    bool isSet() const{
        return id.IsValid() || object != FObjectKey();
    }
    friend bool operator==(const FS_FanOutKey& a, const FS_FanOutKey& b){
        return a.object == b.object && a.id == b.id;
    }
    friend uint32 GetTypeHash(const FS_FanOutKey& key){
        return HashCombine(GetTypeHash(key.object), GetTypeHash(key.id));
    }
};

// Returned by UMessageFanOutSubsystem::listen. Used like FGameplayMessageListenerHandle: Unregister in EndPlay.
struct THEAWAKEN_API FAwakenFanOutHandle{
    FGameplayTag channel;
    FS_FanOutKey key;
    int32 entryId = 0;
    TWeakObjectPtr<UMessageFanOutSubsystem> router;

    bool IsValid() const{
        return entryId != 0;
    }
    // Safe after the world is gone (the router is a weak pointer, SIM-CARRY-001).
    void Unregister();
};

// FIX-9: one listener per channel per world instead of one per character. The router registers ONCE with the Gameplay Message
// router, works out the key of each message (its victim, its player's pawn, its piece id) and calls only the entries waiting for
// that key, in the order they registered. A message about one character no longer runs a call on every character.
// One key rule per channel: every caller of a channel passes the same keyOf (the first one wins; see the call sites).
// Local messages only (Doc02 19.2): nothing here replicates.
UCLASS()
class THEAWAKEN_API UMessageFanOutSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UMessageFanOutSubsystem* get(const UObject* worldContext);

    virtual void Deinitialize() override;

    template<typename TPayload, typename TOwner>
    FAwakenFanOutHandle listen(FGameplayTag channel, const FS_FanOutKey& key, TOwner* owner, void (TOwner::*function)(FGameplayTag, const TPayload&),
        TFunction<FS_FanOutKey(const TPayload&)> keyOf){
        FAwakenFanOutHandle handle;
        if(owner == nullptr || !key.isSet() || !channel.IsValid()){
            return handle;
        }
        FS_FanOutChannel* channelData = channels.Find(channel);
        if(channelData == nullptr){
            if(!UGameplayMessageSubsystem::HasInstance(this)){
                return handle;
            }
            channelData = &channels.Add(channel);
            TWeakObjectPtr<UMessageFanOutSubsystem> weakThis(this);
            channelData->routerHandle = UGameplayMessageSubsystem::Get(this).RegisterListener<TPayload>(channel,
                [weakThis, keyOf](FGameplayTag tag, const TPayload& payload){
                    if(UMessageFanOutSubsystem* self = weakThis.Get()){
                        self->dispatch(tag, keyOf(payload), &payload);
                    }
                });
        }
        TWeakObjectPtr<TOwner> weakOwner(owner);
        TSharedRef<FS_FanOutEntry> entry = MakeShared<FS_FanOutEntry>();
        entry->entryId = ++lastEntryId;
        entry->owner = owner;
        entry->call = [weakOwner, function](FGameplayTag tag, const void* payload){
            if(TOwner* strongOwner = weakOwner.Get()){
                (strongOwner->*function)(tag, *static_cast<const TPayload*>(payload));
            }
        };
        channelData->entries.FindOrAdd(key).Add(entry);
        handle.channel = channel;
        handle.key = key;
        handle.entryId = lastEntryId;
        handle.router = this;
        return handle;
    }

    void unlisten(const FAwakenFanOutHandle& handle);

    // Tests and the dev counter: how many entries wait on a channel (all keys), and how many calls were made since start.
    int32 countEntries(FGameplayTag channel) const;
    int64 getDeliveredCalls() const{
        return deliveredCalls;
    }

private:
    struct FS_FanOutEntry{
        int32 entryId = 0;
        bool isRemoved = false;   // set by unlisten, so a dispatch already under way skips it
        TWeakObjectPtr<UObject> owner;
        TFunction<void(FGameplayTag, const void*)> call;
    };
    struct FS_FanOutChannel{
        FGameplayMessageListenerHandle routerHandle;
        TMap<FS_FanOutKey, TArray<TSharedRef<FS_FanOutEntry>>> entries;
    };

    void dispatch(FGameplayTag channel, const FS_FanOutKey& key, const void* payload);

    TMap<FGameplayTag, FS_FanOutChannel> channels;
    int32 lastEntryId = 0;
    int64 deliveredCalls = 0;
};
```

### 11.7 The cut-tree carrier (FIX-17, OPT-CLS-003)

`UCutTreesCarrierComponent` on the GameState holds the cut trees as a fast array: a cut or a regrowth stage replicates only the trees that changed. The two files are in the Harvest guide (Doc B08), step HV10.4. The carrier's home and its `COND_None` rule (a late joiner needs the whole list) are unchanged.

### 11.8 Verify

| Test | Expect |
| --- | --- |
| Run the automation tests `RelevanceTests` and `MessageFanOutTests` | all pass; the relevance test shows a player's pose never stops |
| Two players, a third machine far away: watch the PlayerState rate with `stat net` | about the data rate (30 Hz to start), not 100 Hz |
| A loose item at rest, then a pick-up | it goes dormant at rest; the pick-up still replicates (the writer wakes it) |
| Cut a tree on the host with a client connected, then check the client | only the changed tree is sent (watch the carrier's delta); a late joiner receives all cut trees |

### 11.9 What the five classes hold now

| Class | Holds, beyond Steps 3 to 7 |
| --- | --- |
| `AAwakenPlayerState` | A random character mesh (`assignRandomMesh`, `cosmeticMeshIndex`, R07), the ability loadout granted once (`grantLoadoutOnce`, R04) and re-granted on `Progression.UnlockGranted` (`onUnlockGranted`), `devGrantLoadout`, the life component (`life`, `getLifeState` and `setLifeState` forward to it, B02), the identity component, the interfaces `IBPI_SavePlayerSubject`, `IBPI_SleepEligibility` (R12) and `IBPI_OpeningSceneState` (R17), the vitals, regen, survival meters, equipment and inventory components, and the participants `survivalSave` and `vitalsSave` (K9). Its net rate comes from `UAwakenNetSettings` (D5). |
| `AAwakenPlayerController` | The comfort settings (`readComfortSettings`, `applyComfortSettings`, B04), the interaction setting (`applyInteractionSettings`, B17), the kick text (`ClientWasKicked`, B20), `PawnLeavingGame`, the input heartbeat (`serverInputHeartbeat`, every 5 s), `serverRunDevCommand` (client dev commands run on the host, K62), and the relay components for the cosmetic channel, scenes, the session and the dialogue, the action input component and the screen effects. |
| `AAwakenGameMode` | The door (`PreLogin`, `PostLogin`, `ChangeName` stay together, B05), `Logout`, `StartPlay` handing the level to Game Flow, `HandleStartingNewPlayer`, `beginPlayerRestore`, `onWorldRestoreFinished` and `isWorldRestored` (B12 waits for it), the `Cinematic.SceneStarted` listener (R17), and the session's leave pipeline (`onSessionPlayerLeft`, `runLeaveCleanups`, `runStandInCleanups`, B20). `Awaken.Handshake.DevAdmitAll` is **off by default** (SIM-HAND-001). |
| `AAwakenGameState` | Carriers: time, weather, difficulty, building registry, progression, cut trees, enemy zones. World save participants: time, weather, progression, difficulty, session, dialogue, carry (K23) and building. |
| `AAwakenCharacter` | Message fan-out handles keyed by this character (FIX-9), relevance registration for every body on every machine (FIX-10), the cull distance from `UAwakenNetSettings` (D3), the pose update rate set explicitly (OPT-ANI-001), and the animation graph stopping under the simulating body, with ragdoll bodies put to sleep after a while (FIX-15). |

## Temporary code to remove

Everything added only to make the steps compile or the tests run. Remove each item when the "Remove when" condition is met, and keep this table up to date.

| Item | Where | Remove when |
| --- | --- | --- |
| The fifteen stubs in `ClassTable/Stubs/` | Step 2b | Done: every stub was replaced by its real class |
| `StartPlay` override that calls `onWorldRestoreFinished`, and the clock start in it | `AAwakenGameMode` | Doc B06 3.6 calls `onWorldRestoreFinished` and starts the clock itself |
| `RestartPlayer(player)` call in `beginPlayerRestore` | `AAwakenGameMode` | B06 Player restore P1 to P6 replace it |
| `Awaken.Handshake.DevAdmitAll` (dev door) | `AAwakenGameMode` | Doc B20 runs the handshake before the engine connection opens |
| `Restore gate` log lines | `AAwakenGameMode` | Optional. Test 7 has passed; they have no effect on the game |
| `debugRespawn` and `serverDebugRespawn` | `AAwakenPlayerController` | Already removed from the code (SIM-GFC-001) |
| `UAwakenServerProbeSubsystem` (both files) | `ClassTable/` | Already removed from the code (K69) |

## Placement audit

Use this table in code review: for any new member, find its row, and a change of home needs a change to Doc B19 first. It condenses B19 sections 3.1 to 3.8 with the amendments, and "All" means every machine.

| Thing | Lives on | Exists on | Step |
| --- | --- | --- | --- |
| Time, Weather, Difficulty, Building registry carriers | GameState | All; the host writes | 3 |
| Unlocked set (`UProgressionComponent`) | GameState | All; the host writes | 3 |
| Cut trees carrier | GameState | All; the host writes | 3 |
| Ability System, `UAS_CoreVitals` (players, Mixed) | PlayerState | All | 4 |
| Personal inventory data and hotbar bindings | PlayerState | All, per R01 | 4 |
| Survival meters and blood amount | PlayerState | All; owner-only properties | 4 |
| Equipment | PlayerState | All | 4 |
| `playerIdentity`, `characterId`, `openingSceneDone` | PlayerState | Per B05, R13, R17 | 4 |
| Cosmetic mesh index | PlayerState | All; not saved | 4 |
| Movement subclass, held item, combat, carry, crafting, build tool, interaction, downed, shelter | Character | All; shelter is owner-only | 5 |
| Camera rig | Character | All | 5 |
| NPC Ability System (Minimal) | The NPC pawn | All; AI on the server only | 5 |
| Enhanced Input mappings, camera settings, HUD and screens | PlayerController | Owner only | 6 |
| Screen effects and audio listener | PlayerController | Owner only | 6 |
| Cosmetic event relay (PROPOSED, Doc B21) | PlayerController | Owner and host | 6 |
| Dialogue component | PlayerController | Owner and host | 6 |
| Cheat manager | PlayerController | Non-shipping only | 6 |
| Join approval and Player restore | GameMode | Host or single player | 7 |
| Game flow, handshake, loading, movie bridge, save (confirmed), difficulty, audio, localization, session | Game instance subsystems | Each machine | 8a |
| Weather, building, checkpoint, transport, spawn, faction relations | Server-only world subsystems | Host and offline | 8b |
| Cinematic, VFX, cosmetic events, water registry, dev tools, environment manager | Local world subsystem or actor | All | 8c |
| Time | World subsystem on every machine; only the host changes state (Doc R12 7) | All | 8c |
| Checkpoints, spawn points, zones, Save Points, building pieces, lines, bags, corpses, water bodies, environment zone volumes (client-local) | Level actors | As placed or streamed | 8d |

## Resolved points and spec amendments

All ten points found in the B19 spec are resolved below as recommended, and this guide already follows each resolution. The amendments have been applied to the spec files B19, B06, B20, R05 and Doc02, each under its own filename as Doc00 7.4 requires. The text under the table is what was added. The Unresolved Items Index and the Game Design Source were not in the archive, so I could not log the decisions there.

| # | Point | Decision | Recorded in |
| --- | --- | --- | --- |
| 1 | D5 "progression mirror" versus the GameState | Unlocks live only on the GameState. Delete the phrase from D5 | Amendment 4 |
| 2 | B19 3.6 title does not match its rows | Retitle it and say which rows are server-only | Amendment 1 |
| 3 | `USessionSubsystem` missing from B19 3.5 | Add the row | Amendment 1 |
| 4 | Cheat manager and dev subsystem only in an amendment note | Add rows to 3.4 and 3.6 | Amendment 1 |
| 5 | "The Four Questions" lists five | Rename it "The Five Questions" | Amendment 1 |
| 6 | Sleep as its own carrier domain | One Time carrier that includes the sleep set | Amendments 1 and 4 |
| 7 | Equipment: Character or PlayerState | PlayerState | Amendments 1 and 4 |
| 8 | No names for module, movement, build tool, carriers | The guide's names are adopted. The module name is still open | Names table at the top |
| 9 | No hook from B06 to the GameMode | Adopt `onWorldRestoreFinished` | Amendment 2 |
| 10 | Engine inactive-PlayerState reuse versus the B20 hold | The B20 hold is the only mechanism. The engine reuse exists only on `AGameMode`; the GameMode here derives from `AGameModeBase`, so nothing needs switching off | Amendment 3 |

### Amendments applied

**Amendment 1: Doc B19.**

- Section 1: rename "The Four Questions" to "The Five Questions".
- Sections 3.1, 3.2, 3.4 and 3.5: remove PROPOSED from the cut-tree carrier, `UEquipmentComponent`, `UScreenEffectComponent`, `UDialogueComponent` and `USaveSubsystem`. Add "RESOLVED (confirmed 2026-10-18): equipment state lives on the PlayerState; the Character shows it."
- Section 3.1, Time row: add "The sleep set is part of the Time carrier; there is no separate Sleep carrier."
- Section 3.4: add the row `UAwakenCheatManager`, "Created by each PlayerController, non-shipping builds only, holds no game state", Doc B22.
- Section 3.5: add the row `USessionSubsystem`, "Session settings, the password hash and the ban list. The list of connected players is the engine's PlayerArray", Doc B20.
- Section 3.6: retitle it "Subsystems and local services". Add a line: "Unless a row says it exists on every machine or on the game instance, it is a server-only world subsystem." Add the row `UAwakenDevSubsystem`, "World subsystem, non-shipping, on every machine: debug view switches and the net emulation profile", Doc B22.
- Section 4: add "The GameMode holds each starting player until Doc B06 calls `onWorldRestoreFinished`, and runs the Player restore for each held player after it."
- Section 5: remove the five confirmed items from the PROPOSED list.

**Amendment 2: Doc B06, section 3.6.** After World restore step 13, add: "When step 13 is reached, or at once for a new game that has no restore, this framework calls `onWorldRestoreFinished` on the GameMode (Doc B19 4). The GameMode holds every starting player until then and starts the Player restore, steps P1 to P6, afterwards."

**Amendment 3: Doc B20, section 3.8.** Add: "The away-player hold is the only mechanism that keeps a player's state after the player leaves. The engine's own reuse of an inactive PlayerState on reconnect exists only on `AGameMode`; the project's GameMode derives from `AGameModeBase`, so it has none, and it must stay unused if the base class ever changes."

**Amendment 4: Doc02 and Doc R05.**

- Doc02 section 18, decision D5: change "Inventory, survival meters and the progression mirror sit on the PlayerState" to "Inventory and survival meters sit on the PlayerState".
- Doc02 19.1: change "Time, Weather, Difficulty, Sleep, and the building registry" to "Time (which includes the sleep set), Weather, Difficulty, and the building registry".
- Doc R05: change "UEquipmentComponent, a Character/PlayerState component" to "UEquipmentComponent, a PlayerState component. The Character shows it."

**Amendment 6: Doc B19 3.1 and 3.6 (added after the Doc R12 review).**

- Section 3.6, `UTimeSubsystem` row: add "Exists on every machine, like `UCinematicSubsystem`: only the host changes state; every machine extrapolates the clock and raises the local Time messages from the carrier (Doc02 19.2, Doc R12 7)." This is the exception to the line added by Amendment 1 ("unless a row says it exists on every machine...").
- Section 3.1, Time row: add "The Time carrier also holds the skip state, None or FadingOut (Doc R12 3.7)."
- Step 8b of this guide no longer derives `UTimeSubsystem` from `UAwakenServerWorldSubsystem`; Step 8c lists it instead.

**Amendment 5: Unresolved Items Index.** Add one Part 0 entry for the five placements in "Before you start" and the ten resolutions above, with an "Amended into" list of B19, B06, B20, R05 and Doc02 (Doc00 7.1). Not applied: the Index was not in the archive, so the entry and its number still have to be added from the Index itself.

**Amendment 7: Doc B19 (review of Doc B21, PROPOSED).** These are in the updated B19 file.

- Section 3.3: add the row `UShelterComponent` on the Character, "Shelter value, indoors and near fire; computed on the host about once a second, replicated to its own player only (`COND_OwnerOnly`); transient, never saved", Doc B14 3.7. The Weather build already added it; the earlier idea of a shelter byte on the PlayerState is dropped.
- Section 3.4: add the row `UCosmeticEventRelayComponent`, the client call that carries a cosmetic event to its owner (Doc B21 A.3).
- Section 3.6: add the row `UWaterRegistrySubsystem`, local on every machine, the loaded water bodies by BodyId (Doc B21 C.2).
- Section 3.7: add `AWaterBody` and the client-local `AEnvironmentZoneVolume` to the level actors.
- Section 4: add "`GameFlow.WorldRestored` is raised from inside `onWorldRestoreFinished`, so the environment manager of Doc B21 snaps to the restored state before any player is released."

### Still open

- ~~The project module name.~~ Closed: it is `TheAwaken`, API macro `THEAWAKEN_API`.
- The Doc B19 section 4 start-up order stays PROPOSED until it has been tested with Building and Survival Tick together (B06 3.6).
- ~~The net-mode check in Step 8b.~~ Closed: test 3 passed on 5.8. The `SetNetUpdateFrequency` call compiles on 5.8; its value of 100 still needs a runtime check.
- `PreLogin` is believed to run only for remote joins, so the host's own player is not screened by it. Confirm on 5.8 (Step 7b). `PostLogin` handles both cases: a local controller goes through `applyLocalPlayer`, a remote one needs a live admission.
- Confirm that the Unlocked set on the GameState is meant to be shared by every player in the world and saved with the world, and decide what a player brings into another host's world (B19 3.1, R06).
- Who raises `GameFlow.WorldRestored` on a guest. This guide covers the host only. B20 join step 7 is the proposed owner, and B16 3.3 names B05 as the opener of `Loading.Gate.WorldStateReceived`, which does not match (decision for you).
- ~~The plugin and module names of `CommonUI` and `GameplayMessageRouter`.~~ Closed: the project builds with them.
