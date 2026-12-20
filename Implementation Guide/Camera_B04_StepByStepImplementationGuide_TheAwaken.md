# Camera Framework — Implementation Guide

Oct 24, 2026 · @silver

**Updated 2026-11-04 for the full-body first-person view** (Doc B04 amendment, Doc R07 3.13; designer request in chat, Index entry to be assigned). The owner now sees their own full-body mesh, with only the head hidden from the owner's own camera. Changed places: Overview, Before you start, steps 3, 4 and 12, Dev Tools and Testing, and Open items (rows 16, 17, 18 and 19).

**Updated 2026-11-08: integrated into the TheAwaken project and the project builds in Unreal 5.8.** The Character, PlayerController and `Build.cs` edits are applied, the first build found one error (a delegate alone in a header, Open items row 29) and it is fixed. Nothing has been run in the editor yet. **Updated 2026-11-09: the code side is finished.** What remains waits for assets and frameworks that do not exist yet, mainly the **skeletal mesh and a playable Character Blueprint** (the project has none), so the camera cannot be tried in play. See "Done and left to do" below. Changed places: Implementation status, the status note of every step, the "Confirm when you compile" paragraph, Dev Tools and Testing (status) and Open items (rows 29 to 34).

**Updated 2026-11-15: the character exists and the camera hookup was put back.** The project zip of 2026-11-15 did not contain the Character and PlayerController edits that the notes below call applied (Open items row 36), so they were applied again and the owner confirmed the project builds. The main character skeletal mesh, its skeleton with a `CameraSocket`, `BP_AwakenCharacter`, `BPC_FirstPersonCameraComponent` and `DA_FirstPersonCameraConfig` now exist (Open items row 37). Nothing has been played yet: the owner does not plan input mapping now, so the first play test and every in-play check wait (Open items row 39). Changed places: the status rows of steps 3, 4, 5 and 8, the status notes of steps 4, 5 and 8, the code package table, Done and left to do, and Open items (intro, rows 33 and 35, new rows 36 to 40).

## Fix pass 2026-12: read before the steps

This section was added by the fix pass of 2026-12 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**.

| Where (class / file) | What is different now | From |
|---|---|---|
| `Tests/CameraTests.cpp` (new) | First automated test: `Awaken.Camera.EyeHeight` (stance height, Standing fallback, no config). | SIM-TEST-003 |

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** The status table below is dated Nov 8 to Nov 15. Rows corrected: 5 (comfort settings are read from the user settings), 6 (the eye-height test exists), 7 and 12 (what is wired and what is still not) and Dev Tools. What changed in this guide, and nothing else:
> 1. **Wired since the table:** `Cinematic.SceneStarted/Ended` (the view yields to a scene, for the player this machine controls), the comfort settings, and the eye-height test.
> 2. **Still not wired** (the code logs this through `reportUnwired`): `Cosmetic.Received` shake, `UI.Screen.Opened/Closed`, the survival tiers and blood effects, and the B21 left-water droplets (a `Locomotion.StateChanged` adapter).
> 3. **Not changed:** the rig, the head hiding, the recoil and look limits, the host eye check, the screen-effect layer and the mapping, the view states.
> 4. The Open items table is the guide's own history. I did not rewrite it; read the rows against the code before relying on one.

## Implementation status (2026-11-05, B21 review edits 2026-11-07, integration and first build 2026-11-08)

**B21 review edits (2026-11-07, PROPOSED).** Three places changed, none of them in written code: the optional "Left water" row of step 11 now listens to `Locomotion.StateChanged` of R07 (the splasher never receives the splash event); the cosmetic message notes in the seam, step 7 and Open items 6, 9 and 26 describe the B21 payload as amended (instigator is an `FGuid`, one optional `DetailTag`, and the server-side `OwnerPlayer` and `ExcludePlayer`); and Open item 9 now names where the shelter value lives. The code package needs one change, **not done yet**: wire the `Locomotion.StateChanged` adapter when you wire the other sources.

**The C++ for steps 1 to 12 is written, integrated into the project and BUILDS (Unreal 5.8, 2026-11-08).** It was written from this guide alone, without sight of the project source or the 5.8 headers, so the first build was the real test: it found one error, a dynamic delegate that sat alone in its own header (Open items row 29), now fixed. No other compile error came up. "Builds" means it compiles and links. **Nothing has been run in the editor or in play yet**, so every "Check:" line of the steps below is still to do. The next agent should not write the code again: continue with "Done and left to do" below.

Code package layout (copy `Public/CameraFramework` and `Private/CameraFramework` into the game module):

| File | Holds |
| --- | --- |
| `Public/CameraFramework/CameraFramework.h`, `Private/.../CameraFramework.cpp` | `LogAwakenCamera`, `lookupExternalTag`, `viewModeToString` |
| `00Enums/E_CameraFramework.h` | `E_CameraViewMode` and the delegate `FD_CameraViewModeChanged` (moved here, Open items row 29) |
| `01Structs/S_CameraFramework.h` | `FS_ScreenEffectParameterState`, `FS_CameraComfortSettings`, `FS_CameraShakeEntry`, `FS_CameraShakeRow` |
| `02Tags/T_CameraFramework.h`, `Private/.../02Tags/T_CameraFramework.cpp` | all tags of step 2 and `Camera.FailReason.OriginOutsideTolerance`. The `.cpp` is under `Private`, like Stats and Weather (Open items row 30) |
| `04Delegates/D_CameraFramework.h` | Empty forwarding header (no `.generated.h`); the delegate lives in `E_CameraFramework.h` |
| `DA_ScreenEffectMapping.h`, `DA_FirstPersonCameraConfig.h` and their `.cpp` | the two data assets with their data checks |
| `FirstPersonCameraComponent.h/.cpp` | the camera rig (steps 4 to 8, 12) |
| `ScreenEffectComponent.h/.cpp` | the screen-effect layer (steps 9 and 10) |
| `Private/.../CameraMessageBindings.h/.cpp` | the seam: the only file that knows other frameworks' payload structs |
| `Integration/*.txt` (original package only) | paste-in code for the PlayerController and the Character, and the `Build.cs` dependencies. **Applied to the project on 2026-11-08, found missing from the project on 2026-11-15, and applied again on 2026-11-15** (`AwakenPlayerController`, `AwakenCharacter`, `TheAwaken.Build.cs`; Open items row 36); the text files are no longer needed |

| Step | Status (2026-11-08) |
| --- | --- |
| 1 Skeleton, log category | **Done, builds.** Dependencies in `TheAwaken.Build.cs` (`AssetRegistry` added). The `Log LogAwakenCamera Verbose` console check is not run |
| 2 Tags | **Done, builds.** `.cpp` is under `Private`. The `TheAwaken_TagRegistry` comparison and the tag-picker check are not done |
| 3 Data | **Done, builds.** `DA_FirstPersonCameraConfig` was created in the editor on 2026-11-15 (Content/01Character/Camera). Its data check was run once on the empty asset and listed one message per missing field, as designed; the result after filling it in was not reported to the author of this note. The Asset Manager type `ScreenEffectMapping` is not registered yet |
| 4 Camera rig, head hiding | **Code done, builds, applied to `AwakenCharacter` (applied again on 2026-11-15, row 36).** The skeletal mesh, `BP_AwakenCharacter` and the Blueprint child `BPC_FirstPersonCameraComponent` exist (row 37). The checks wait for the first play test (row 39) |
| 5 Controller settings | **Done, builds, applied to `AwakenPlayerController`** (`ScreenEffects` is now a default subobject; applied again on 2026-11-15, row 36). `readComfortSettings()` now reads `UAwakenGameUserSettings` (field of view, camera shake scale, head bob scale, screen effect intensity; the struct defaults only when the store has no ranges yet) and `applyComfortSettings()` pushes them to the camera and the screen effects (code, Dec 18, Doc B17). A `Settings.Changed` listener is not named in the camera files |
| 6 Host eye check | **Done, builds.** The unit test exists: `Awaken.Camera.EyeHeight` in `Tests/CameraTests.cpp` (code, Dec 18) |
| 7 Shake | **Done, builds.** `Cosmetic.Received` listener is **still not wired**: `CameraMessageBindings.cpp` calls `reportUnwired` for it (the Cosmetic framework exists now, Doc B21, but its payload adapter is not written here) |
| 8 Recoil, look limits | **Done, builds, `UpdateRotation` applied to `AwakenPlayerController` (applied again on 2026-11-15, row 36).** The unit tests are not written |
| 9 Screen-effect component | **Code done, builds.** `cameraConfig` and `screenEffectMaterial` are not set yet (editor); the effects cannot be seen until a Character with a camera exists (row 35) |
| 10 Mapping | **Partly wired.** `Stats.HPChanged` (low health) and `Weather.Changed` (wetness) are wired, and the start-up snapshot applies low health only. Survival tiers and blood are not wired: the Survival structs and tags are empty files |
| 11 Mapping rows | Not done (editor work). The low-health and wetness rows can be authored now; testing them waits for the Character |
| 12 View states | **Done, builds.** `Cinematic.SceneStarted/Ended` are **wired now** (own-player filter: only the machine that controls that Character yields, R17 decision 4; the lambdas hold a weak pointer). `UI.Screen.Opened/Closed` are **still not wired** (`reportUnwired`) |
| 13 Hand-off to other frameworks | Not started (other frameworks' work) |
| Dev Tools and Testing | Mostly not done (checked in the code, Dec 18): no `Awaken.Camera.*` command and no camera debug view exists. One automated test exists, `Awaken.Camera.EyeHeight` |
| **B21 review: left-water droplets** | **NOT DONE.** Needs a `Locomotion.StateChanged` adapter in `CameraMessageBindings.cpp` and the mapping row of step 11. R07's animation framework is empty files in the project, so it waits for R07 |

### Done and left to do (2026-11-09)

**Update 2026-11-15 (character setup).** The text below this block is the state of 2026-11-09. Where it says the project has no skeletal mesh and no Character Blueprint, it is out of date. What happened since, from the owner's screenshots and messages:

Done:

- **Code.** The Character and PlayerController camera edits were missing from the project and were applied again (row 36). The project builds. `TheAwaken.Build.cs` has `AssetRegistry` as a private dependency (row 38).
- **Skeleton** `AwakenMainCharacter_v1_Skeleton`: the head bone is `head`, and the socket `CameraSocket` is on it, moved to between the eyes (row 37).
- **`BP_AwakenCharacter`** (parent `AwakenCharacter`): mesh `AwakenMainCharacter_v1`, capsule half height 100 and radius 35, mesh location Z -100. The owner reported the rest of the Character Blueprint setup (facing direction, Crouched Half Height 60, Use Controller Rotation Yaw) as done.
- **`BPC_FirstPersonCameraComponent`** created from `UFirstPersonCameraComponent` with `headSocketName` = `CameraSocket`, and added to `BP_AwakenCharacter` as a child of the Mesh.
- **`DA_FirstPersonCameraConfig`** created in Content/01Character/Camera, with the starting values of row 37.
- **`GM_AwakenGameMode`** already uses `BP_AwakenPlayerController`, `BP_AwakenPlayerState` and `BP_AwakenCharacter` (it comes from an earlier framework, so no new Game Mode was made).

Not confirmed to the author of this note: the final data check of the config asset (the two maps `stanceByLocomotionState` and `materialParameterByEffect` were still being filled in by hand), `cameraConfig` set on the `ScreenEffects` component of `BP_AwakenPlayerController`, and the Game Mode Override and a Player Start on `TestMap1`.

Waiting:

- **The first play test and every in-play check.** The project has no look or move input and the owner does not plan input mapping now (row 39). The temporary test rig and the checks are kept in `TODO_ReadMe.md`, outside this guide.
- Everything under "Can be done now" and "Waiting for other frameworks" below is unchanged, except that the Asset Manager type, the shake assets, `M_ScreenEffects` and the mapping rows are still open.

**The code is finished.** All the C++ the guide asks for in steps 1 to 12 is written, integrated into the project and builds. Everything that remains is editor work, assets, checks, or work in other frameworks, and most of it is waiting for something that does not exist yet. The project has **no skeletal mesh and no playable Character Blueprint** (Open items row 35), and the first-person camera needs both.

**Done**

- The camera code is in the project and **the project builds** in Unreal 5.8.
- `TheAwaken.Build.cs`: `AssetRegistry` added; `GameplayTags`, `GameplayAbilities` and `GameplayMessageRuntime` were already there.
- `AwakenPlayerController`: `ScreenEffects` created as a default subobject, `readComfortSettings`, `applyComfortSettings`, `AcknowledgePossession`, `UpdateRotation` (look clamp).
- `AwakenCharacter`: `BeginPlay` attaches the camera to the head socket; `NotifyControllerChanged` starts listening, applies the settings and hides the owner's head on the owner's machine only. It finds the camera with `FindComponentByClass`.
- `CameraMessageBindings.cpp`: adapters for `Stats.HPChanged` and `Weather.Changed`, and the low-health snapshot.
- Build error fixed: `FD_CameraViewModeChanged` moved into `E_CameraFramework.h` (row 29).
- File moves: `T_CameraFramework.cpp` now under `Private` (row 30); the two empty `BPC_FirstPersonCameraComponent` C++ files removed (that class is a Blueprint child, not a C++ file).

**Can be done now (no Character needed)**

1. Project Settings, Asset Manager: register the Primary Asset Type `ScreenEffectMapping`, base class `UDA_ScreenEffectMapping`, with the folder of the rows.
2. Create `DA_FirstPersonCameraConfig` (eye heights, tolerance, `stanceByLocomotionState`, shake assets and table, bag FOV and blend time, near clip, `headBoneName`, `bagSwayScale`, intensity floor above 0, scalar names) and run its data check.
3. Make the four camera shake assets (LightHit, HeavyHit, Explosion, Footstep).
4. Art: build `M_ScreenEffects` with the seven scalars.
5. Controller Blueprint: set `cameraConfig` and `screenEffectMaterial` on `ScreenEffects`.
6. Check the tags in the editor tag picker (step 2) and the data checks of step 3.
7. Step 11: author the mapping rows for low health and wetness, whose sources are wired. They can be tested later.

**Waiting for the skeletal mesh and a Character Blueprint**

- A skeletal mesh with a head bone and a head socket (the Unreal mannequin is enough for testing).
- A Blueprint child of `AwakenCharacter` using that mesh, and a game mode that uses `AwakenPlayerController`.
- Then, on the Character Blueprint: add `BPC_FirstPersonCameraComponent` (child of `UFirstPersonCameraComponent`), set `headSocketName`, set hair and headgear components owner-no-see, and bind `onViewModeChanged` to hide and show the held item.
- Then the PIE checks of steps 4, 5, 6, 8, 9 and 12 (aim origin and direction, head hiding when looking straight down, field of view on respawn, recoil, look limits, view states, screen effects visible on the camera), and the engine behaviours listed under "Confirm when you compile".

**Waiting for other frameworks (not built yet in the project)**

- Wire the remaining message sources in `CameraMessageBindings.cpp`: Cosmetic (B21), Cinematic (R17), UI screens (B17), Survival tiers and blood (B03), `Locomotion.StateChanged` (R07, which also finishes the B21 left-water droplets). Each still logs one Warning at start-up.
- Dev tools, debug view and the nine tests: they need `UAwakenCheatManager` and the B22 conventions (the cheat manager is an empty stub today).
- Step 13: Interaction, Building, Combat and R07 call the aim functions, `applyRecoil` and the look limits.

**Decisions still open:** rows 16 and 17, then send every PROPOSED name to the Index (Doc00 2.6, 7.3).

**The seam.** A Gameplay Message listener is typed by the sender's payload struct, and the senders (Survival B03, Stats R08, Cosmetic B21, Weather B14, Cinematic R17, UI B17) were not visible when the code was written, so no struct names were guessed. On 2026-11-08 the project was visible: Stats (`FS_HPChangedMessage`) and Weather (`FS_WeatherChangedMessage`) exist and are wired; Cosmetic, Cinematic, UI and Survival are still empty files, so those sources are not. `CameraMessageBindings.cpp` logs one Warning per unwired source. The handlers behind it are finished and callable: `onCosmeticEvent`, `onSceneStarted`, `onSceneEnded`, `onBagScreenOpened`, `onBagScreenClosed` on the camera, `handleSourceValue` on the screen-effect component. The file's header comment holds the listener pattern and the adapter rule for each message. Wiring a source touches only that file. For the cosmetic message the struct is B21's `S_CosmeticEvent` (event tag, location, instigator as an `FGuid`, magnitude, and an optional `DetailTag` that the camera ignores; B21 section 6, PROPOSED B21-IG-4 and IG-11). Left-water droplets are wired to `Locomotion.StateChanged` of R07, not to a cosmetic event (step 11).

**Where the code differs from this guide** is recorded as Open items rows 20 to 28 at the end.

**Confirm when you compile (checked 2026-11-08).** The build succeeded, so every engine name the guide listed exists in 5.8 and compiles: `FMinimalViewInfo::PerspectiveNearClipPlane`, `HideBoneByName` and `UnHideBoneByName`, `AddOrUpdateBlendable`, `SetTimerForNextTick`, `GameplayMessageRuntime` as the module name, and `FDataValidationContext` with `AddError` and `AddWarning`. The one real finding was the delegate-only header: UHT did not register `FD_CameraViewModeChanged` from `D_CameraFramework.h`, so it moved into `E_CameraFramework.h` (Open items row 29). **Still to confirm in the editor**, because a build cannot show it: whether the renderer honours `PerspectiveNearClipPlane`; that `Super::GetCameraView` still copies the control rotation onto the component; and how `HideBoneByName` behaves with the camera on the head socket.

**Editor work still to do:** register the Asset Manager primary asset type `ScreenEffectMapping` (base class `UDA_ScreenEffectMapping`), or no rows load; build `M_ScreenEffects` with the seven scalars; author `DA_FirstPersonCameraConfig` and the shake assets; set `cameraConfig` and `screenEffectMaterial` on the controller's `ScreenEffects` component; add `BPC_FirstPersonCameraComponent` to the Character and bind `onViewModeChanged` to hide and show the held item; author the mapping rows of step 11; decide Open items rows 16 and 17.

## Overview

The Camera Framework gives the game one aim origin and one screen-effect layer, and both are local to the player's own machine. Nothing in it replicates.

- It owns the first-person rig on the Character, the single aim origin and direction every other framework reads, camera shake and recoil, and `UScreenEffectComponent`.
- The owner sees their own full-body mesh in first person (Doc R07 3.13). This framework only hides the owner's head from the owner's own camera and sets the near clip; the body, its animations and its clothes belong to Doc R07 and Doc R05.
- It does not own what triggers a screen effect (Survival, Stats, Combat and Weather raise their own messages and a data mapping decides) or what an interact trace hit means (Doc B11 and B18).

&#91;embedded content: Camera Framework architecture · 2 components, 6 message sources\]

The frameworks on the left raise messages the camera listens to, and the frameworks on the right read the aim origin and direction. The highlighted component is the one origin every framework traces from.

## Before you start

The Camera Framework (Doc B04) is two components, one mapping data asset and two tag roots; everything else is wiring to contracts other frameworks already own. Read the rules below first, because they change how the spec's own names are written.

| Doc | Sections | Why you need it |
| --- | --- | --- |
| Doc02 Conventions | 2, 4, 5, 8, 11, 19.2, 19.6, 20 | Naming, commands vs queries, tick philosophy, local-only screen effects, one message mechanism, host checks the aim origin, code style |
| Doc00 Constitution | 4.3 | Presentation listens; nothing calls up into it |
| Doc B19 Class Table | 3.4 | The camera settings and `UScreenEffectComponent` live on the PlayerController |
| Doc B21 Cosmetic Events | A.2, A.5, A.6 | `Cosmetic.Received`, the owner exemption, what is local-only |
| Doc B03 Survival Tick | 3.5, 3.6, 3.7, 9 | `Survival.Meter.TierChanged` (3.5, 9), the blood amount (3.7) and the meters Peaceful can switch off (3.6) |
| Doc R08 Stats | 3.5, 6 | `Stats.State.LowHealth` and the `Stats.HPChanged` message |
| Doc R07 Character & Animation | 3.13, 3.16 | The owner's full-body view, and the bag animation that plays on the owner's body |
| Doc R17 Cinematic | 3.5 | The scene takes the view and gives it back |
| Doc B22 Dev Tools | 3.10 | The closing section every implementation guide must carry |

Ground rules for every step:

- Engine is Unreal 5.8 with GAS and the Gameplay Message Subsystem (GameplayMessageRouter plugin). Messages are the only broadcast mechanism (Doc02 11); enable the plugin and add it to the module's `Build.cs`.
- Camera and screen effects are purely local. Nothing replicates, and the screen-effect component runs only on the locally controlled controller (B04 section 7, Doc02 8).
- Names follow Doc02 20, not the spec's wording. The spec writes `GetAimTraceOrigin()`; this guide writes `getAimTraceOrigin()`. Doc B18, B01 and R03 still quote the PascalCase names and adopt the camelCase ones when they are built.
- Braces follow Doc02 20.4: `){` on one line, `}` alone on its line, braces always present. Turn format-on-save off for these files (20.6).
- Names Unreal defines keep their exact spelling (Doc02 20.5). These are the exceptions in this guide: `GetCameraView`, `TickComponent`, `BeginPlay`, `EndPlay`, `UpdateRotation`, `AcknowledgePossession`, `IsDataValid`, `GetPrimaryAssetId` and engine calls such as `StartCameraShake`. Every name the guide declares is camelCase. Another framework's functions that its spec writes in PascalCase (for example B03's `GetBloodAmount()`) are written camelCase here, for the same reason as the aim queries.
- Where the spec is silent the guide proposes an answer and marks it PROPOSED. Each one is listed under Open items at the end and must also go to the Index (Doc00 2.6).
- Engine function names come from the stable engine API and were not checked against 5.8 headers. Confirm them when you compile.

## Step-by-step implementation

Build in this order; every step ends with a check you can run before moving on. Steps 1 to 6 give Interaction, Building and Combat a trusted aim origin. Steps 7 to 11 add shake, recoil and the screen effects. Steps 12 and 13 cover the view states and the hand-off to the other frameworks.

### 1. Create the module skeleton

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `CameraFramework.h/.cpp` (log category `LogAwakenCamera`, `lookupExternalTag`, `viewModeToString`) and the whole folder tree. No module API macro is used.
> `TheAwaken.Build.cs` is edited: `AssetRegistry` added (private); the other three dependencies were already there. The project builds. The `Log LogAwakenCamera Verbose` console check is not run.

Lay the files out as Doc02 20.3 shows for the Save framework: one file per category, headers in `Public/`, the same tree under `Private/`. The framework defines no interface, so `03Interfaces/` stays empty. Doc02 20.7 still wants the full layout listed.

```
Public/CameraFramework/
    00Enums/E_CameraFramework.h
    01Structs/S_CameraFramework.h
    02Tags/T_CameraFramework.h  (+ T_CameraFramework.cpp)
    03Interfaces/               (none)
    04Delegates/D_CameraFramework.h
    CameraFramework.h           (log category)
    FirstPersonCameraComponent.h
    ScreenEffectComponent.h
    DA_ScreenEffectMapping.h
    DA_FirstPersonCameraConfig.h   (PROPOSED, step 3)
Private/CameraFramework/
    CameraFramework.cpp
    FirstPersonCameraComponent.cpp
    ScreenEffectComponent.cpp
    DA_ScreenEffectMapping.cpp
    DA_FirstPersonCameraConfig.cpp
```

In `Build.cs` depend on `GameplayTags`, `GameplayAbilities` (step 10 reads one tag from the Ability System Component) and the GameplayMessageRouter runtime module (named `GameplayMessageRuntime` in the common distribution; confirm). Declare the log category from Doc B22 3.6:

```cpp
// CameraFramework.h
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCamera, Log, All);

// CameraFramework.cpp
DEFINE_LOG_CATEGORY(LogAwakenCamera);
```

Log rules to follow from the start: every line names the machine role (Host, Client or Offline; a line that can come from any machine may write Local), anything that repeats is Verbose, and a refusal logs the same reason tag the UI would use.

**Check:** the module compiles empty, and `Log LogAwakenCamera Verbose` in the editor console raises no unknown-category message.

### 2. Declare the tags

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `02Tags/T_CameraFramework.h/.cpp`, all leaves of the table plus `Camera.FailReason.OriginOutsideTolerance` (step 6). The `.cpp` is in `Private/CameraFramework/02Tags/`, like Stats and Weather, not next to its header in `Public` as the step 1 tree shows (Open items row 30).
> Other frameworks' tags are not declared; `CameraFramework::lookupExternalTag` looks them up by name and logs a Warning when one is missing. The `TheAwaken_TagRegistry` comparison was not done.

The spec owns two roots, `ScreenEffect.*` and `Camera.Shake.*`. Doc02 2 says to extend a root before creating a new one, so every new leaf below sits under a root that already exists. Tag strings stay `Domain.Noun.Verb`; only the C++ variable takes the `T_` form (Doc02 20.2).

| Tag string | C++ variable | Source |
| --- | --- | --- |
| `ScreenEffect.BloodCoverage` | `T_ScreenEffect_BloodCoverage` | Spec section 5 |
| `ScreenEffect.IllnessBlur` | `T_ScreenEffect_IllnessBlur` | Spec section 5 |
| `ScreenEffect.FatigueVignette` | `T_ScreenEffect_FatigueVignette` | Spec section 5 |
| `ScreenEffect.WetnessDroplets` | `T_ScreenEffect_WetnessDroplets` | Spec section 5 |
| `ScreenEffect.BagBackdrop` | `T_ScreenEffect_BagBackdrop` | PROPOSED in the spec (Index A115) |
| `ScreenEffect.LowHealth` | `T_ScreenEffect_LowHealth` | PROPOSED here: the low-health warning needs a parameter, and the spec names none |
| `ScreenEffect.HitFlash` | `T_ScreenEffect_HitFlash` | PROPOSED here: the "short hit flash" of spec 3.4 |
| `Camera.Shake.LightHit`, `HeavyHit`, `Explosion`, `Footstep` | `T_Camera_Shake_LightHit` and so on | Spec section 5 |
| `Camera.Stance.Standing`, `Crouched`, `Swimming`, `Riding` | `T_Camera_Stance_Standing` and so on | PROPOSED here: keys for the eye heights of step 6 |

```cpp
// 02Tags/T_CameraFramework.h
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_ScreenEffect_BloodCoverage);

// 02Tags/T_CameraFramework.cpp
UE_DEFINE_GAMEPLAY_TAG(T_ScreenEffect_BloodCoverage, "ScreenEffect.BloodCoverage");
```

Tags that other frameworks own are listened to, never declared here: `Survival.Meter.TierChanged` (B03), `Cosmetic.Received` and `Cosmetic.Event.Combat.Hit` (B21), `Locomotion.StateChanged` (R07), `Stats.HPChanged` and `Stats.State.LowHealth` (R08, both PROPOSED), `Weather.Changed` (B14), `Cinematic.SceneStarted` and `Cinematic.SceneEnded` (R17). Look each up by name at start-up without the not-found error, and log a Warning when one is missing, so a framework that is not built yet does not stop this one (Doc00 4.2).

**Check:** all new leaves appear in the tag picker under their roots, and none is declared twice (compare with `TheAwaken_TagRegistry`).

### 3. Define the data

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `DA_ScreenEffectMapping`, `DA_FirstPersonCameraConfig`, `E_CameraFramework.h`, `S_CameraFramework.h`, `D_CameraFramework.h`, with the `IsDataValid` checks (the duplicate-id and equal-priority checks use the Asset Registry).
> Differences: Open items rows 20, 21, 23, 24 and 29 (`FD_CameraViewModeChanged` now lives in `E_CameraFramework.h`). The Asset Manager type `ScreenEffectMapping` still has to be registered in the editor, and the data checks are not tried yet.

Three pieces of data, all authored in the editor and never compiled in (Doc00 2.3, 2.7).

**`UDA_ScreenEffectMapping`** (shown as `DA_ScreenEffectMapping`). The spec says one instance per effect channel, so one asset is one mapping row. Make it a `UPrimaryDataAsset` with a `PrimaryAssetId`, so the component can load every row through the Asset Manager (Doc02 19.8).

```cpp
UCLASS(BlueprintType)
class UDA_ScreenEffectMapping : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag sourceMessageTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag sourceFilterTag;   // PROPOSED: for example the Illness meter
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="ScreenEffect"))
    FGameplayTag effectTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TObjectPtr<UCurveFloat> valueCurve;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float defaultBlendTime;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 priority;
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float pulseSeconds;             // PROPOSED: above 0 clears the effect after this long
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float maxPawnDistance;          // PROPOSED: above 0 ignores a Cosmetic.Received event farther than this from the local pawn

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

The first five fields are the spec's (6.1). `sourceFilterTag` is needed because the spec's own example is `Survival.Meter.TierChanged` "filtered to Illness", and the message carries the meter type. `pulseSeconds` is what makes a hit flash a flash rather than a standing effect. `maxPawnDistance` exists because a cosmetic event has no victim field (B21 A.1) and goes to every player in range: without it, a hit on a teammate or a splash across a lake would flash this player's screen.

Add an `IsDataValid` check that fails the build on an empty `sourceMessageTag`, `effectTag` or `valueCurve`, on a negative `pulseSeconds` or `maxPawnDistance`, and on a duplicate asset id (Doc02 19.8). Two rows that target one parameter are legal, because priority resolves them.

**`UDA_FirstPersonCameraConfig`** (PROPOSED). The spec says the eye heights and the tolerance are data but names no asset, and the bag pose and shake assets need a home too. One asset on the PlayerController holds them:

| Field | Holds |
| --- | --- |
| `eyeHeightByStance` | `Camera.Stance.*` tag to eye height above the pawn position |
| `eyeTolerance` | Largest allowed distance between a client's origin and the host's eye (Doc02 19.6) |
| `shakeByTag` | `Camera.Shake.*` tag to a soft `UCameraShakeBase` class and a base scale |
| `bagViewBlendTime`, `bagViewFov` | The local bag pose of spec 3.5 |
| `firstPersonNearClip` | The near clip for the bag and for the owner's body (renamed from `bagNearClip`; spec 3.5 rule 2, PROPOSED) |
| `headBoneName`, `headCastsShadow` | The bone hidden from the owner's own camera, and whether the hidden head still casts the owner's shadow (spec 3.5 rules 1 and 3, PROPOSED) |
| `bagSwayScale` | Multiplier on sway and bob while the bag animates or is open |
| `stanceByLocomotionState` | `E_LocomotionState` value (R07 section 5) to a `Camera.Stance.*` tag. Every state needs an entry (step 6) |
| `shakeTable` | Rows of event tag, minimum magnitude, `Camera.Shake.*` tag and hit radius, plus the explosion falloff (step 7) |
| `screenEffectIntensityFloor` | Lowest value the intensity setting can take, above zero (step 5) |
| `materialParameterByEffect` | `ScreenEffect.*` tag to the scalar name in `M_ScreenEffects` (step 9) |

The look limits for RopeRide and Climb are not stored here. They belong to Doc R07 (`RopeRideLookLimit`, `ClimbLookLimit` of `DA_ClimbKind`); the camera only reads them (step 8). The data check also fails when a stance has no height, a locomotion state has no stance entry, `headBoneName` is empty, `firstPersonNearClip` is zero or less, the tolerance is zero or less, or `screenEffectIntensityFloor` is zero or less. The last one is a designer-confirmed rule: illness, tiredness and low health appear only as screen effects, so the setting must never be able to hide them (B04 ripple edit A89, B17 3.13).

**Structs, enum and delegate** (one file each, Doc02 20.3):

| File | Holds |
| --- | --- |
| `E_CameraFramework.h` | `E_CameraViewMode`: `FirstPerson`, `SceneYielded`, `BagView` (PROPOSED; a closed set that drives branching, so an enum, Doc02 3) |
| `S_CameraFramework.h` | `FS_ScreenEffectParameterState` (effect tag, current, target, start value, blend time, elapsed, winning priority) and `FS_CameraComfortSettings` (step 5) |
| `D_CameraFramework.h` | Empty forwarding header. `FD_CameraViewModeChanged` (old mode, new mode, used by the debug view) is declared in `E_CameraFramework.h`, because UHT does not register a delegate that sits alone in a header (Open items row 29) |

**Check:** create one asset per channel, leave `effectTag` empty on one, and confirm the validation fails with a readable message.

### 4. Build the camera rig

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `FirstPersonCameraComponent.h/.cpp`: `getAimTraceOrigin/Direction`, `GetCameraView` with recoil and near clip, `applyOwnerHeadHiding`, `clearOwnerHeadHiding`, plus the convenience functions of row 28.
> The Character wiring is **applied** in `AwakenCharacter`: `BeginPlay` attaches the camera to the head socket, and `NotifyControllerChanged` calls `setLocalListening`, the settings and the head hiding on possession (and the opposite on release). The Character finds the camera with `FindComponentByClass`, so the Blueprint child `BPC_FirstPersonCameraComponent` still has to be added in the editor. Head hiding is bone hiding only: the separate head mesh for `headCastsShadow` is not built.
> 2026-11-15: the Character wiring was missing from the project and was applied again (row 36). The Blueprint child exists and is a child of the Mesh on `BP_AwakenCharacter` with `headSocketName` = `CameraSocket`; the head bone is `head` (row 37). The check below has not been run.

The rig is a component of the Character, attached to its head socket (spec section 2). The spec calls it `BPC_FirstPersonCameraComponent` and lists `.h/.cpp` files for it, but Doc02 2 reserves `BPC_` for Blueprint components and `U...Component` for C++ ones. This guide therefore writes the C++ base `UFirstPersonCameraComponent` and a Blueprint child `BPC_FirstPersonCameraComponent` that the Character uses for tuning (PROPOSED, see Open items).

```cpp
UCLASS(ClassGroup=(Camera), Blueprintable, meta=(BlueprintSpawnableComponent))
class UFirstPersonCameraComponent : public UCameraComponent{
    GENERATED_BODY()
public:
    UFirstPersonCameraComponent();

    UFUNCTION(BlueprintPure)
    FVector getAimTraceOrigin() const;

    UFUNCTION(BlueprintPure)
    FVector getAimTraceDirection() const;

    UFUNCTION(BlueprintCallable)
    void playCameraShake(TSubclassOf<UCameraShakeBase> shakeAsset, float scale);

    UFUNCTION(BlueprintCallable)
    void applyRecoil(FRotator rotationDelta, float recoverySpeed);

    // PROPOSED, spec 3.5: hide the owner's head from the owner's own camera. Local only.
    UFUNCTION(BlueprintCallable)
    void applyOwnerHeadHiding(USkeletalMeshComponent* bodyMesh, FName headBoneName);

    UFUNCTION(BlueprintCallable)
    void clearOwnerHeadHiding();

    UPROPERTY(EditDefaultsOnly)
    FName headSocketName;           // data, set on the Blueprint child

protected:
    virtual void GetCameraView(float deltaTime, FMinimalViewInfo& desiredView) override;

private:
    FRotator recoilOffset;
    TWeakObjectPtr<USkeletalMeshComponent> hiddenHeadMesh;
    FName hiddenHeadBone;
};
```

1. In the constructor set `bUsePawnControlRotation = true` and do not enable the component tick here. Step 8 turns it on only while a recoil is recovering.
2. On the Character, attach the component to the head socket of the body mesh with `SnapToTargetNotIncludingScale`. The first-person view shows the owner's full-body mesh (spec 3.5, Doc R07 3.13), so the owner's head has to be hidden from the owner's own camera; see "Hide the owner's head" below. Because the camera is attached without scale, a head bone that is hidden by scaling it to zero does not scale the camera (confirm in 5.8).
3. `getAimTraceOrigin()` returns `GetComponentLocation()`. There is deliberately no eye socket and no second reference point (spec 3.1).
4. `getAimTraceDirection()` and the rendered view must use one rotation, or a shot lands where the crosshair is not. Compose the component rotation with `recoilOffset` in both places:

```cpp
FVector UFirstPersonCameraComponent::getAimTraceDirection() const{
    return (GetComponentQuat() * recoilOffset.Quaternion()).GetForwardVector();
}

void UFirstPersonCameraComponent::GetCameraView(float deltaTime, FMinimalViewInfo& desiredView){
    Super::GetCameraView(deltaTime, desiredView);
    desiredView.Rotation = (desiredView.Rotation.Quaternion() * recoilOffset.Quaternion()).Rotator();
}
```

Camera shake is applied later by the player camera manager and is not part of this rotation, so a shake never moves the aim. Recoil does (spec 3.2). This is a deliberate trade (PROPOSED, Open items): while a shake plays, the rendered view differs from the aim by the shake's rotation. The alternative, adding the shake to the aim, would let a cosmetic effect change where shots go, and the shake scale is a player setting that may be zero, so two players would aim differently. To keep the gap small, author the `Camera.Shake.*` assets with small rotation amplitudes and let translation carry the weight (spec 3.3 already asks for lower first-person amplitudes). `Super::GetCameraView` is also where the engine copies the control rotation onto the component, so confirm that behaviour in 5.8 when you compile.

**Hide the owner's head (PROPOSED, spec 3.5).** The full-body view puts the camera inside the head, so the owner must not see it. The Character calls `applyOwnerHeadHiding` when the local controller possesses it, at the same moment as `setLocalListening(true)`, and `clearOwnerHeadHiding` when the controller releases it. Nothing else calls them, so a remote Character, and the host's copy of a client's Character, always show the head. Nothing here replicates.

```cpp
void UFirstPersonCameraComponent::applyOwnerHeadHiding(USkeletalMeshComponent* bodyMesh, FName headBoneName){
    if(bodyMesh == nullptr || headBoneName.IsNone()){
        UE_LOG(LogAwakenCamera, Warning, TEXT("Local: head hiding refused, no body mesh or no head bone"));
        return;
    }
    clearOwnerHeadHiding();
    bodyMesh->HideBoneByName(headBoneName, PBO_None);
    hiddenHeadMesh = bodyMesh;
    hiddenHeadBone = headBoneName;
    UE_LOG(LogAwakenCamera, Log, TEXT("Local: owner head hidden"));
}

void UFirstPersonCameraComponent::clearOwnerHeadHiding(){
    if(hiddenHeadMesh.IsValid()){
        hiddenHeadMesh->UnHideBoneByName(hiddenHeadBone);
        UE_LOG(LogAwakenCamera, Log, TEXT("Local: owner head shown"));
    }
    hiddenHeadMesh.Reset();
    hiddenHeadBone = NAME_None;
}
```

- The character has one mesh on one skeleton, so hiding the head bone on the owner's machine is the simplest way and needs no second mesh. Anything on the head that is a separate component (hair, headgear) is set to owner-no-see by the same Character code (spec 3.5 rule 1).
- A hidden bone also drops the head's shadow. Spec 3.5 rule 3 proposes that the hidden head still casts the owner's shadow. When `headCastsShadow` is true, split the head into its own mesh component that follows the body (leader pose) and set it owner-no-see with cast-hidden-shadow, and use bone hiding on the body mesh only. When it is false, bone hiding alone is enough. The first build decides (Open items, row 17).
- `firstPersonNearClip` is set so the neck, the shoulders and the inside of the head never show in the view (spec 3.5 rule 2, step 12 item 4).
- `HideBoneByName`, `UnHideBoneByName`, owner-no-see and cast-hidden-shadow are engine names that were not checked against 5.8 headers. Confirm them when you compile.

**Check:** in PIE, print `getAimTraceOrigin()` and `getAimTraceDirection()` every second. The origin equals the camera location and the direction equals the view forward vector, with `recoilOffset` at zero. Then look straight down: the body and the worn clothes show, no part of the head is seen from inside, and a second machine still shows that character's whole head.

### 5. Put the camera settings on the PlayerController

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `FS_CameraComfortSettings` is written. The controller side (`readComfortSettings`, `applyComfortSettings`, `AcknowledgePossession`) is **applied** in `AwakenPlayerController`. `ScreenEffects` is now created as a default subobject in the constructor (it was created with `NewObject` in `BeginPlay`, which left `cameraConfig` and `screenEffectMaterial` impossible to set in the Blueprint, Open items row 31).
> `readComfortSettings()` returns defaults. The `Settings.Changed` listener is not written.
> 2026-11-15: the controller side was missing from the project and was applied again (row 36). `ScreenEffects` shows in `BP_AwakenPlayerController` after the rebuild. Setting its `cameraConfig` there is an editor step and was not confirmed to the author of this note.

Doc B19 3.4 puts the camera settings and the view-target logic on the PlayerController, so they survive a respawn while the rig itself is replaced with each new Character. The settings come from the menu: camera shake scale, head bob scale, field of view and screen-effect intensity (Doc B17 3.13).

1. Add an `FS_CameraComfortSettings` struct (`fieldOfView`, `shakeScale`, `headBobScale`, `screenEffectIntensity`) to `S_CameraFramework.h`, and one instance on the controller.
2. Add `screenEffectIntensityFloor` to `UDA_FirstPersonCameraConfig` (PROPOSED). It must be above zero, because illness, tiredness and low health appear only as screen effects and are the player's only warning (designer-confirmed, B17 3.13). Clamp the intensity to it: the effective intensity is `max(screenEffectIntensity, screenEffectIntensityFloor)`, and the data check of step 3 fails when the floor is zero or less. Shake and bob scale may reach zero.
3. Read the values when the controller starts and again on every local `Settings.Changed` message (Doc B17 3.13). The settings store is built outside Doc B17 and has no API yet, so hide it behind one function, `readComfortSettings()`, that returns defaults today and calls the store later.
4. Apply the field of view to the rig on every new possession, not only once. Override `AcknowledgePossession` on the controller and call the camera component's `SetFieldOfView`; the new Character has a fresh component after a respawn.

**Check:** change the field of view, die and respawn in co-op, and the new Character still uses the chosen value.

### 6. Add the host-side eye check

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Written: static `validateAimOrigin` and `getEyeHeight` on `UFirstPersonCameraComponent`. Difference: Open items row 22 (fails closed on a null config). The unit test of the check is not written.

In first person the camera is the eye, but the host must never read a client's camera. It works out where a player's eye should be and compares (spec 3.1, Doc02 19.6).

- Host eye position = pawn position plus an eye height that depends on the stance: standing, crouched, swimming or riding. Heights and the tolerance are data in `UDA_FirstPersonCameraConfig`. For a `ACharacter` the pawn position is the capsule centre, so author the heights from there.
- A request carries an origin and a direction. The host refuses the request when the origin is farther from the host eye than `eyeTolerance`. Checks at the limit are inclusive (Doc02 19, session 11 rule), so a distance equal to the tolerance passes.
- A refusal returns a reason tag, never a bare false (Doc02 6). Add `Camera.FailReason.OriginOutsideTolerance` under the existing `Camera.*` root (PROPOSED).

```cpp
// Declared in the class. Both are static queries, so the shared validator can call them without a component instance.
static FGameplayTag validateAimOrigin(const ACharacter* character, const FGameplayTag& stance, const FVector& clientOrigin, const UDA_FirstPersonCameraConfig* config);
static float getEyeHeight(const FGameplayTag& stance, const UDA_FirstPersonCameraConfig* config);

float UFirstPersonCameraComponent::getEyeHeight(const FGameplayTag& stance, const UDA_FirstPersonCameraConfig* config){
    const float* height = config->eyeHeightByStance.Find(stance);
    if(height == nullptr){
        UE_LOG(LogAwakenCamera, Error, TEXT("Host: no eye height for the stance, using Standing"));
        return config->eyeHeightByStance.FindRef(T_Camera_Stance_Standing);
    }
    return *height;
}

FGameplayTag UFirstPersonCameraComponent::validateAimOrigin(const ACharacter* character, const FGameplayTag& stance, const FVector& clientOrigin, const UDA_FirstPersonCameraConfig* config){
    const FVector hostEye = character->GetActorLocation() + FVector(0.0f, 0.0f, getEyeHeight(stance, config));
    if(FVector::Dist(hostEye, clientOrigin) > config->eyeTolerance){
        UE_LOG(LogAwakenCamera, Warning, TEXT("Host: aim origin refused, outside eye tolerance"));
        return T_Camera_FailReason_OriginOutsideTolerance;
    }
    return FGameplayTag();
}
```

This is a static query. The shared validator layer of Doc02 19.6 calls it for every request that carries an aim (Combat, Building, Interaction); the Camera Framework does not know about those requests. The caller passes the current stance as a `Camera.Stance.*` tag. Doc R07 has eleven locomotion states (`E_LocomotionState`: Idle, Walk, Sprint, Crouch, Jump, Dodge, Climb, Swim, Dive, Squeeze, RopeRide) and the spec names four stances, so the Character maps its locomotion state to a stance tag with `stanceByLocomotionState` in the config. Idle and Walk map to Standing, Crouch to Crouched, Swim to Swimming and RopeRide to Riding. The spec does not place Sprint, Jump, Climb, Dive and Squeeze, so the guide proposes defaults (Open items, row 3). Dodge is an enemy ability in version one (R07 amendment IG31), so a player never enters it, but the table still needs an entry for it, because the data check wants one per state.

Pick the tolerance with latency in mind: the client origin and the host pawn position are a few frames apart, and the gap grows with speed, because a sprinting player moves farther in the same round trip. Check it with the Bad profile of `Awaken.Net.Emulate` (Doc B22) for a crouched stationary shot and for a sprinting shot. If no single value refuses the skewed origin of the two-player check and also accepts the sprinting shot, do not widen the tolerance for everyone. Raise a speed-scaled tolerance (data) through Open items instead.

**Check:** a unit test with a client origin exactly at the tolerance passes, and one just beyond it is refused with the reason tag, for each stance.

### 7. Add camera shake

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Written: `setLocalListening`, `onCosmeticEvent` (shake table, distance test, falloff), `playCameraShake`, `playFootstepShake`, async preload of the shake classes. Differences: rows 23 and 26.
> Not done: the `Cosmetic.Received` listener itself (seam, `CameraMessageBindings.cpp`). The Cosmetic framework is still empty files in the project, so it cannot be wired yet.

A shake is triggered by `Cosmetic.Received`, not by a server-local broadcast (spec 3.3, Doc B21 A.5). The event carries a tag, a location, an instigator and a magnitude, and an event aimed at the receiving player is never dropped by the distance limit. B21 amends this (PROPOSED): the instigator is an `FGuid`, and there is one optional fifth field, `DetailTag`, which the camera ignores.

1. Give the camera component a `setLocalListening(bool)` function. The Character calls it with `true` when it is possessed by the local controller and with `false` when it is released or destroyed. Register one `Cosmetic.Received` listener only while listening, so remote Characters register nothing.
2. In the listener, ignore any event whose tag is not in the shake table. Add that table to the config (PROPOSED): rows of event tag, minimum magnitude and `Camera.Shake.*` tag. The row with the highest matching minimum magnitude wins, which is how `LightHit` and `HeavyHit` are chosen.
3. Look up the shake class in `shakeByTag` and call `playCameraShake(shakeClass, scale)`, where scale is the row's base scale times `shakeScale` from the settings.
4. Hits shake the camera only when they land on the local player. The event has no victim field. B21 adds a server-side `OwnerPlayer` so the victim always receives the event, but it is not sent over the wire, so the client still cannot tell who the victim is: compare its location with the local pawn using a data radius (PROPOSED, see Open items). The mapping rows of step 10 use the same test through `maxPawnDistance`, so a hit flash follows the same rule as a shake. An explosion scales its shake down with distance, with the falloff in data.
5. Footstep shake is the exception. Footsteps are local, from the animation notify that Doc R09 3.6 already uses, and need no event (Doc B21 A.6). Map that notify to `Camera.Shake.Footstep` and scale it by `headBobScale`, not `shakeScale` (PROPOSED reading of the "head bob scale" setting).

```cpp
void UFirstPersonCameraComponent::playCameraShake(TSubclassOf<UCameraShakeBase> shakeAsset, float scale){
    if(shakeAsset == nullptr || scale <= 0.0f){
        return;
    }
    const APawn* pawn = Cast<APawn>(GetOwner());
    APlayerController* controller = pawn != nullptr ? Cast<APlayerController>(pawn->GetController()) : nullptr;
    if(controller != nullptr && controller->IsLocalController() && controller->PlayerCameraManager != nullptr){
        controller->PlayerCameraManager->StartCameraShake(shakeAsset, scale);
    }
}
```

First-person shake needs a clearly lower default amplitude than a third-person camera (spec 3.3). That is a tuning task for whoever authors the `UCameraShakeBase` assets, not a code change.

**Check:** `Awaken.Cosmetic.Fire` (Doc B22) raises its event at the cursor, so put the cursor on the player's feet and raise a hit event: the camera shakes; with `shakeScale` at 0 it does not; the same event far away does nothing (no shake and, once the hit-flash row of step 11 exists, no flash).

### 8. Add recoil and the look limits

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Written: `applyRecoil`, `TickComponent`, `setLookLimit`, `clearLookLimit`, `clampYaw`. The controller's `UpdateRotation` override is **applied** in `AwakenPlayerController` (applied again on 2026-11-15, row 36; it keeps a weak pointer to the camera, because it runs every frame). The unit tests are not written.

**Recoil.** Weapon recoil is a rotation offset on the camera, not a weapon-mesh animation, so the next shot goes where the camera now points (spec 3.2). Doc R03 calls `applyRecoil` once per firearm shot with values from the item.

- Add a `recoveryRate` member beside `recoilOffset`. In the constructor set `PrimaryComponentTick.bCanEverTick = true` and `bStartWithTickEnabled = false`.
- `applyRecoil` adds the delta, stores the rate and switches the tick on. The tick moves the offset back to zero and switches itself off when it gets there. Nothing ticks while the player is not firing (Doc02 5).
- A recovery speed of 0 or less is refused with a Warning. A constant interpolation at that speed could snap the offset away or never finish, and the tick would stay on. The firearm item data of R03 should carry a check that rejects it too.

```cpp
void UFirstPersonCameraComponent::applyRecoil(FRotator rotationDelta, float recoverySpeed){
    if(recoverySpeed <= 0.0f){
        UE_LOG(LogAwakenCamera, Warning, TEXT("Local: recoil refused, recovery speed must be above zero"));
        return;
    }
    recoilOffset += rotationDelta;
    recoveryRate = recoverySpeed;
    SetComponentTickEnabled(true);
}

void UFirstPersonCameraComponent::TickComponent(float deltaTime, ELevelTick tickType, FActorComponentTickFunction* thisTickFunction){
    Super::TickComponent(deltaTime, tickType, thisTickFunction);
    recoilOffset = FMath::RInterpConstantTo(recoilOffset, FRotator::ZeroRotator, deltaTime, recoveryRate);
    if(recoilOffset.IsNearlyZero()){
        recoilOffset = FRotator::ZeroRotator;
        SetComponentTickEnabled(false);
    }
}
```

**Look limits.** While the player rides a rope the camera yaw is limited to about 90 degrees each side of the direction of travel. While climbing it is limited to `ClimbLookLimit` each side of the route's facing. Pitch is free in both, and the player cannot look behind (spec, Index A97 and A117). Doc R07 owns the state and the numbers; this framework owns the clamp (R07 3.14).

1. Add `setLookLimit(referenceYaw, limitDegrees)` and `clearLookLimit()` to the camera component (PROPOSED names; the spec lists only four functions) and a `clampYaw(newYaw)` query that returns the yaw limited to the reference plus or minus the limit.
2. In the project's PlayerController, override `UpdateRotation`, call `Super`, then replace the yaw with `clampYaw` of the result. Leave pitch alone.
3. Doc R07's movement component calls `setLookLimit` when it enters RopeRide or Climb and `clearLookLimit` when the state ends.

**Check:** a unit test applies a recoil of 5 degrees pitch and sees `getAimTraceDirection()` move by 5 degrees, then recover to the original direction with the tick switched off. In play, a rope ride stops the camera at the limit on both sides and a climb does the same.

### 9. Build the screen-effect component

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Files: `ScreenEffectComponent.h/.cpp`: local-only switch-off, dynamic material, short-lived blend timer, blendable weight 0 at rest, intensity floor on output, `setHold`. The material and the config are properties of this component (row 21).

`UScreenEffectComponent` is a post-process parameter layer. It lives on the PlayerController so effect state survives a respawn (spec section 2, Doc B19 3.4), and it runs only for the locally controlled controller. On a listen-server host the other players' controllers also exist, so the component must switch itself off unless `IsLocalController()` is true.

```cpp
UCLASS(ClassGroup=(Camera), Blueprintable, meta=(BlueprintSpawnableComponent))
class UScreenEffectComponent : public UActorComponent{
    GENERATED_BODY()
public:
    // Used by the mapping and by the dev tools only. No other framework calls it, so both
    // functions are C++ only and deliberately not BlueprintCallable (spec 4.2, S7-F12).
    void setEffectParameter(FGameplayTag effectTag, float targetValue, float blendTime);
    void clearEffectParameter(FGameplayTag effectTag, float blendTime);

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type reason) override;

private:
    void resolveEffect(const FGameplayTag& effectTag, float releaseBlendTime);

    TMap<FGameplayTag, FS_ScreenEffectParameterState> parameters;
    FTimerHandle blendTimer;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> effectMaterial;

    // The loaded mapping rows. This array is what keeps them alive: a pointer that is stored
    // only in a plain TMap is not seen by the garbage collector. Keep the Asset Manager handle too.
    UPROPERTY()
    TArray<TObjectPtr<UDA_ScreenEffectMapping>> loadedRows;
    TSharedPtr<FStreamableHandle> rowsHandle;
    TMap<const UDA_ScreenEffectMapping*, float> rowTargets;
};
```

1. **One post-process material, one dynamic instance.** Art builds `M_ScreenEffects` (the look of blood, blur, vignette and droplets is an art task, spec 9). It has one scalar per channel and adds the channels together, so a bloodied and dizzy player sees both (spec 3.4). Create the dynamic instance in `BeginPlay`.
2. **Name the scalars in data.** Add `materialParameterByEffect` (effect tag to scalar name) to the config asset (PROPOSED). The spec names `BloodCoverageAmount`, `IllnessBlurAmount`, `FatigueVignetteAmount` and `WetnessDropletAmount`; the tag leaf `WetnessDroplets` does not match its scalar `WetnessDropletAmount`, so an explicit table is safer than a naming rule. Add `LowHealthAmount`, `HitFlashAmount` and `BagBackdropAmount` (PROPOSED).
3. **Attach the material to the current camera.** Push the instance into the rig with `AddOrUpdateBlendable` on the camera component, and repeat it from the controller's `AcknowledgePossession` for each new Character. If the effects must also show on a scene camera, use a camera modifier on the camera manager instead.
4. **Blend with a short-lived timer.** Each parameter keeps a start value, a target and an elapsed time. `setEffectParameter` with a blend time of 0 snaps. Otherwise it records the target and, if no timer is running, arms one with `SetTimerForNextTick`. Each step moves every blending parameter, writes the scalar, and arms the next step only while something is still blending. When everything has arrived the timer is not re-armed, so an idle screen costs nothing on the CPU (Doc02 5; spec 3.4). The material is a separate cost: while it stays in the post-process stack its full-screen pass runs every frame, even with every channel at 0. So when every parameter is at rest, set the blendable weight to 0 (`AddOrUpdateBlendable` with weight 0), and set it back to 1 as soon as any parameter leaves rest.
5. **Apply the intensity setting on output.** The value pushed to the material is the parameter value times the effective intensity, which is `max(screenEffectIntensity, screenEffectIntensityFloor)` from step 5. The floor applies to the intensity and never to the pushed value: a channel at rest stays at 0, and an active channel can never be scaled down to nothing. Keep the unscaled value in the state, so a `Settings.Changed` message only re-pushes.
6. `clearEffectParameter` is `setEffectParameter` to the resting value, which is 0 for every channel here.

**Check:** a dev command (see Dev Tools and Testing below) sets `ScreenEffect.IllnessBlur` to 1 over two seconds. The screen blurs smoothly, and once the blend ends `IsTimerActive(blendTimer)` is false.

### 10. Drive the parameters from the mapping

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Written: asset loading, `handleSourceValue` (filter, `maxPawnDistance`, curve, clamp), `resolveEffect`, pulses, the snapshot retry timer, cleanup in `EndPlay`.
> **Wired 2026-11-08** in `CameraMessageBindings.cpp`: the `Stats.HPChanged` adapter (value from the `Stats.State.LowHealth` tag), the `Weather.Changed` adapter (value is the `E_WeatherType` index) and the low-health part of the start-up snapshot. These add a dependency on the Stats and Weather headers (Open items row 32).
> Not done: the adapters and snapshot readers for blood amount and meter tiers (Survival structs and tags are empty files in the project), and the adapters for `Cosmetic.Received` and the rest. The snapshot logs a Warning that it applied low health only.

Other frameworks never set an effect. They raise their message and the mapping decides (spec 3.4, S7-F12). This step is the whole of that rule.

1. **Load the rows.** In `BeginPlay`, ask the Asset Manager for every `DA_ScreenEffectMapping` and index the rows by `sourceMessageTag`.
2. **Listen once per source tag.** Register one Gameplay Message listener per distinct source tag. Each listener has a small adapter that turns its payload into a source value and an optional filter tag: `Survival.Meter.TierChanged` gives the new tier index with the meter's `Survival.Meter.*` tag as the filter, `Cosmetic.Received` gives the magnitude with the event tag as the filter, after dropping any event that is farther from the local pawn than the row's `maxPawnDistance` (the test of step 7 item 4), `Locomotion.StateChanged` gives 1 when the local pawn leaves Swim or Dive for any other state and 0 otherwise (PROPOSED; the payload is R07's, check that it is raised for the local pawn), and `Stats.HPChanged` gives 1 while the `Stats.State.LowHealth` tag is on the Ability System Component and 0 otherwise. The tag stays the single truth of R08 3.5 and the message is only the trigger, which needs R08 to grant or remove the tag before it raises the message (Open items, row 5). A new row on a message that already has an adapter is a data change. A message with a new payload needs one adapter function, which is the honest reading of "a data change, not a new class" (PROPOSED).
3. **Turn a source value into a target.** Run it through the row's `valueCurve` and clamp to 0..1. Store it in a map of row to current target.
4. **Resolve one winner per parameter.** Only rows holding a target above zero compete. The higher priority wins. On a tie the larger target wins and its blend time is used (spec 3.4). Different parameters combine additively and never compete. When no row holds a target above zero any more, the parameter blends back to rest using the `defaultBlendTime` of the row that just dropped to zero; that value is the `releaseBlendTime` below.

```cpp
void UScreenEffectComponent::resolveEffect(const FGameplayTag& effectTag, float releaseBlendTime){
    const UDA_ScreenEffectMapping* winner = nullptr;
    float winnerTarget = 0.0f;
    for(const TPair<const UDA_ScreenEffectMapping*, float>& entry : rowTargets){
        const UDA_ScreenEffectMapping* row = entry.Key;
        if(row->effectTag != effectTag || entry.Value <= 0.0f){
            continue;
        }
        const bool higherPriority = winner == nullptr || row->priority > winner->priority;
        const bool tieWithLarger = winner != nullptr && row->priority == winner->priority && entry.Value > winnerTarget;
        if(higherPriority || tieWithLarger){
            winner = row;
            winnerTarget = entry.Value;
        }
    }
    if(winner != nullptr){
        setEffectParameter(effectTag, winnerTarget, winner->defaultBlendTime);
    }else{
        clearEffectParameter(effectTag, releaseBlendTime);
    }
}
```

5. **Pulses.** When a row has `pulseSeconds` above zero, set its target to 0 after that time with a one-shot timer. This is how the hit flash fades out.
6. **Start-up snapshot.** When the component starts (join, load, first possession) it reads the current blood amount, the meter tiers and the tags once and applies every driven parameter with a blend time of 0, so a change that happened before it started never leaves a clean screen (spec 3.4, S7-F11). A respawn does not need it, because the component survives on the controller. The state arrives late on a client: the PlayerState and the owner-only meters replicate after the controller starts. Retry the snapshot from a short-lived timer until the state is valid, run it once, and stop. Read the blood amount and tiers with the Survival queries `getBloodAmount()` and `getMeterState()` (B03 3.8 and 4.1, written `GetBloodAmount()` and `GetMeterState()` there) and the low-health state from the `Stats.State.LowHealth` tag on the Ability System Component (R08 3.5). A meter that Peaceful has switched off (B03 3.6) is skipped, not treated as an error. Because Doc00 4.2 forbids a hard class reference, ask Doc B03 to expose these two reads behind a small interface, or reach them through reflection (Open items).
7. **Clean up.** Unregister every listener in `EndPlay` and clear every timer.

The data check should also warn when two rows target one parameter with equal priority and the same source. The tie rule makes it legal, but it is almost always an authoring mistake.

**Check:** an automated functional test (the "Effects after load" test in Dev Tools and Testing below) loads a character with blood and an Illness tier already set and sees the matching parameters at their target on the first frame, with no blend.

### 11. Author the mapping rows

> **Status 2026-11-08: no C++ written for this step.**
> Not done: editor work. No code is needed; the rows are `DA_ScreenEffectMapping` assets.

One asset per row, no code. This is the table of channels the spec confirms (spec 3.4, the round 5 answers and the Index A89 ripple edit). Hunger and thirst have no screen effect; they are on the HUD.

| Row | Source message | Filter | Effect tag | Curve input | Notes |
| --- | --- | --- | --- | --- | --- |
| Blood | Blood amount message (name open, see Open items) | none | `ScreenEffect.BloodCoverage` | Blood amount | Follows the amount, not only recent damage (designer-confirmed) |
| Illness | `Survival.Meter.TierChanged` | `Survival.Meter.Illness` | `ScreenEffect.IllnessBlur` | New tier index |  |
| Fatigue | `Survival.Meter.TierChanged` | `Survival.Meter.Fatigue` | `ScreenEffect.FatigueVignette` | New tier index |  |
| Low health | `Stats.HPChanged` | none | `ScreenEffect.LowHealth` | 0 or 1 (the adapter reads the tag) | Tag is granted at 20 percent health or less (R08 3.5). The message is only the trigger (see Open items, row 5) |
| Hit flash | `Cosmetic.Received` | `Cosmetic.Event.Combat.Hit` | `ScreenEffect.HitFlash` | Magnitude | Short pulse. Set `maxPawnDistance`, so only hits near the local pawn count. The spec allows dropping this row |
| Wetness | `Weather.Changed` | none | `ScreenEffect.WetnessDroplets` | Weather type | One row, driven by the Weather message (spec 3.4) |
| Left water (optional, **NOT DONE**: adapter and row still to write) | `Locomotion.StateChanged` (R07) | none | `ScreenEffect.WetnessDroplets` | 1 when the local pawn leaves Swim or Dive, else 0 | Short pulse; uses the same parameter as wetness, so priority decides. It cannot use `Cosmetic.Event.World.Splash`: B21 never sends that event to the player who splashed (`ExcludePlayer`), and `Water.Exited` is server only. PROPOSED (B21-IG-12) |
| Bag backdrop | `UI.Screen.Opened` (PROPOSED, see Open items) | the bag screen's `UI.Screen.*` tag | `ScreenEffect.BagBackdrop` | 0 or 1 | Local only, never a replicated message. A row has one source tag, so this row's adapter also listens to `UI.Screen.Closed` and gives 0 for it (PROPOSED). The adapter gives 1 on Opened |

Priorities, blend times and curves are tuning values and stay in the assets (Doc00 2.7). The Index A89 note applies to the settings: because these effects are the only warning for illness, tiredness and low health, the intensity floor from step 5 must keep every one of them visible.

**Check:** open each asset, run the data check, and then raise each source with the dev commands. Each row moves only its own parameter, and the hit-flash row ignores events beyond its `maxPawnDistance`. The left-water row pulses once when the local player leaves Swim or Dive, and not for another player's pawn.

### 12. Handle the view states

> **Status 2026-11-08: C++ written and BUILDS in Unreal 5.8. The check below is not run yet.**
> Written: the derived view mode (`refreshViewMode`, scene flag and bag flag), enter and exit work, the bag FOV blend, the scene hold of effects and recoil, putting the view target back on the Character, `onViewModeChanged`.
> Not done: the `Cinematic.SceneStarted/Ended` and `UI.Screen.Opened/Closed` listeners (seam; the Cinematic and UI frameworks are empty files in the project); hiding and showing the held item (the Character Blueprint binds `onViewModeChanged`, editor work); the first-person render layer of item 4 and Open items rows 16 and 17.

The camera has three modes, held in `E_CameraViewMode`, and the component broadcasts `FD_CameraViewModeChanged` when it changes. Nothing in this step replicates.

**The mode is derived, never set directly (PROPOSED).** Two signals can overlap. The bag does not pause the world (B17 3.1), so a trigger volume can start a scene while the bag is open, and B17 3.2 then closes every screen-stack entry, the bag included. The bag-closed signal and `Cinematic.SceneStarted` can arrive in either order. So keep two flags, `sceneHoldActive` and `bagOpen`, and one function `refreshViewMode()`. The mode is `SceneYielded` while `sceneHoldActive`, otherwise `BagView` while `bagOpen`, otherwise `FirstPerson`. Every signal below only flips its flag and calls `refreshViewMode()`, and the enter and exit work of a mode runs when the derived mode changes, so nothing depends on the order the signals arrive in.

**A scene is playing (Doc R17 3.5, PROPOSED).** The camera yields to the Level Sequence camera cuts and takes the first-person view back when the scene ends. Listen to `Cinematic.SceneStarted` and `Cinematic.SceneEnded`; both arrive on the machine of the player the scene is for (R17, message delivery amendment, Index A89). R17's own integration table says R17 calls into B04 to yield and restore the view. This guide listens to the two messages instead, because a framework never calls up into presentation (Doc00 4.3). The mismatch is in Open items.

1. On start: set `sceneHoldActive` and refresh the mode. It becomes `SceneYielded`, and if the bag was open the `BagView` exit work runs at once. Zero the recoil, stop running camera shakes, and tell `UScreenEffectComponent` to hold. While held it keeps tracking the target of every row but stops changing the pushed values. While `sceneHoldActive` is set, ignore the bag-opened signal, because a scene locks input.
2. On end: clear `sceneHoldActive` and refresh the mode (it becomes `FirstPerson`), make the Character the view target again if the scene left it elsewhere, and release the hold. The component then blends every parameter to its current target with the normal blend time.

**Downed, Restrained, dead and asleep (spec section 7).** The camera stays on the head in all of them and is never moved to another view. A dead player's view drops with the body and fades to black (R07 3.11; the fade itself belongs to B02 and B17). There is no third-person or spectator camera in version one. So the work here is to avoid adding one: nothing in the death path may call `SetViewTarget` to another actor, and the rig must stay attached to the head socket while the body ragdolls.

**The bag is open (spec 3.5, Index A115).** The first-person view shows the owner's full body (B04 amendment of 2026-11-04). The bag is a local pose: attached to the camera and the hands like a held weapon, never placed on the ground.

1. Listen for a local notification that the bag screen has really opened or closed. B17 has `UI.Request.OpenScreen` and `UI.Request.CloseScreen`, but those are requests that `CanOpenBag` can refuse, so the camera must not react to them. This guide assumes two local notifications, `UI.Screen.Opened` and `UI.Screen.Closed`, that carry the screen's `UI.Screen.*` tag and are raised by the bag screen once it is open or closed (PROPOSED names, Open items). Filter them to the bag screen's tag. Opened sets `bagOpen` and closed clears it, and each calls `refreshViewMode()`.
2. When the derived mode becomes `BagView`, enter it: blend the field of view to `bagViewFov` over `bagViewBlendTime` with the same short-lived timer as step 9, and hide the held item locally. The `ScreenEffect.BagBackdrop` row follows the same signal through the mapping of step 11, so it needs no code here. When the mode leaves `BagView` for any reason (the player closes the bag, or a scene or a Downed state closes it), blend back and show the held item. Skip the blend when the new mode is `SceneYielded`, because the scene camera is in charge. The server still treats the player as holding the item (B17 3.6).
3. Limit sway and bob while the bag animation plays and while it is open. Multiply the footstep shake scale of step 7 by `bagSwayScale`, so the cursor and the items stay readable.
4. Draw the bag on a first-person layer so it never pokes through walls or rocks. Unreal's first-person rendering (a first-person primitive type with its own field of view and scale on the camera component) is designed for this; confirm its exact names in 5.8. Whether the owner's full body also uses that pass, so that it does not clip into walls, is not decided (Open items, row 16). The near clip is normally a project-wide render setting, so confirm whether it can vary per view. If not, `firstPersonNearClip` is the single project value, set once. It must also keep the owner's neck, shoulders and the inside of the head out of the view (spec 3.5), so one value has to suit both the bag and the body.

The bag animation itself is Doc R07 3.16 and plays on the owner's body, on the owning machine only. The Character's replicated locomotion state does not change when the bag opens.

**Check:** play a scene and see the effects freeze, then resume after it ends. Kill the player and confirm the view target is still the Character. Open and close the bag and confirm the field of view blends and nothing is sent over the network. Start a scene while the bag is open, once with the bag-closed signal delayed until after `SceneStarted` and once with it before, and confirm that both times the mode ends at `FirstPerson`, the held item is visible and the backdrop is gone.

### 13. Hand the aim queries to the other frameworks

> **Status 2026-11-08: no C++ written for this step.**
> Not started: this is the other frameworks' work. The functions they call exist: `getAimTraceOrigin`, `getAimTraceDirection`, `validateAimOrigin`, `applyRecoil`, `setLookLimit`, `clearLookLimit`.

The camera owns the one aim origin and direction. These frameworks call it instead of computing their own (spec 3.1, section 8).

| Framework | What changes |
| --- | --- |
| Interaction (B18, B11) | The focus trace starts at `getAimTraceOrigin()` and runs along `getAimTraceDirection()`, with a short sweep, at a data rate and not every frame (B18 3.1). The host re-checks the request when the player acts. |
| Building (B01) | The ghost preview and the placement raycast start at `getAimTraceOrigin()`. B01 still says "camera/head socket"; the camera alone is correct (Open items). The ghost is client-local and never replicates. |
| Combat (R03) | Its own `GetAimTraceOrigin` and `GetAimTraceDirection` call through to the camera. A client sends origin and direction with a shot, and the host calls `validateAimOrigin` with the shooter's stance tag before it accepts it (Doc02 19.6). Each firearm shot calls `applyRecoil`. |
| Character and Animation (R07) | Calls `setLookLimit` and `clearLookLimit` on entering and leaving RopeRide and Climb. |
| Settings (B17) | Feeds the comfort scales of step 5 through `Settings.Changed`. |

**Check:** search the whole code base for any other trace origin in gameplay code, for example `GetActorEyesViewPoint`, `GetPawnViewLocation` and socket-location calls feeding a trace. There should be none. Then stand at a wall in a crouch and confirm that the interaction prompt, the build ghost and a bow shot all agree on what is under the crosshair.

## Dev Tools and Testing

> **Status 2026-11-08: no C++ written for this section.**
> Not done: none of the commands (`Awaken.Camera.*`), the debug view or the nine automated tests exist yet. They depend on `UAwakenCheatManager` and the B22 command and test conventions. In the project (2026-11-08) `UAwakenCheatManager` is only an empty TEMPORARY stub and `DevToolsTestingFramework` has no commands to follow, so this waits for B22. The getters they need already exist: `getParameterStates`, `isBlendTimerActive`, `getRecoilOffset`, `isOwnerHeadHidden`, `runStartupSnapshot`, `clearAllEffectParameters`.

This is the closing section Doc B22 3.10 requires of every implementation guide. All of it exists only in non-shipping builds. The commands live in this module's extension of `UAwakenCheatManager`, and each one follows the naming and path rules of B22 3.2 and 3.3.

### Commands

Every command below changes only the machine that runs it, so each runs Local and never needs the host. The last two rows of the table are the situations most likely to break this framework.

| Command | Arguments | What it does | Runs |
| --- | --- | --- | --- |
| `Awaken.Camera.SetEffect` | effectTag, value, blendTime | Calls `setEffectParameter` on the local screen-effect component and logs the result | Local |
| `Awaken.Camera.ClearEffect` | effectTag (omit for all), blendTime | Blends one parameter, or all of them, back to rest | Local |
| `Awaken.Camera.Shake` | shakeTag, scale | Plays a `Camera.Shake.*` asset now, with the comfort scales applied | Local |
| `Awaken.Camera.Recoil` | pitch, yaw, recoverySpeed | Calls `applyRecoil`. A recoverySpeed of 0 or less is refused with a Warning | Local |
| `Awaken.Camera.Snapshot` | none | Runs the start-up snapshot again, to check join, load and first possession | Local |
| `Awaken.Camera.Stress` | none | Worst case: every parameter to 1 with no blend, a hit shake, the bag view and a scene hold in turn, with intensity at its floor. Run it twice in a row | Local |
| `Awaken.Camera.SkewAimOrigin` | centimetres | The next request this machine sends carries an origin moved by that distance, so the host refusal can be seen | Local |
| `Awaken.Camera.ToggleOwnerHead` | 0 or 1 | PROPOSED. Calls `clearOwnerHeadHiding` (0) or `applyOwnerHeadHiding` (1) on the local Character, to inspect clipping and the head shadow | Local |

The existing commands of B22 3.4 drive the rows end to end: `Awaken.Player.SetMeter` (illness, fatigue, blood, health), `Awaken.Cosmetic.Fire`, `Awaken.Scene.Play` and `Awaken.Net.Emulate`. Two of them are not Local. `Awaken.Player.SetMeter` and `Awaken.Scene.Play` are Host with target commands (B22 3.2 and 3.4): in a co-op test they are typed on the host with `player=<client>`, and a client that types them is refused. `Awaken.Cosmetic.Fire` and `Awaken.Net.Emulate` are Local, and `Awaken.Cosmetic.Fire` raises its event at the cursor.

### Debug view

`Awaken.Debug.Camera 0|1` (PROPOSED addition to the list in B22 3.5, owned by B04). It draws locally and never replicates. It shows the aim ray from `getAimTraceOrigin()`, the current `E_CameraViewMode`, the recoil offset, whether the owner's head is hidden, the host eye position with the tolerance sphere for the local pawn, and one line per screen-effect parameter: current value, target, winning row, its priority, and whether the blend timer is running.

### Log category

`LogAwakenCamera` (B22 3.6). Every line names the machine role. At Log level, one line for each of these state changes:

- a view-mode change (`FirstPerson`, `SceneYielded`, `BagView`)
- a screen-effect parameter reaching a new target, with the winning row
- the start-up snapshot applied
- the screen-effect hold and release around a scene
- entering and leaving the bag view
- the owner's head hidden or shown (Local)
- a mapping row loaded, and a source tag that is missing (Warning)
- an aim origin refused, with its reason tag (Warning)

Shakes, blend steps and recoil steps are Verbose, because they repeat.

### Automated tests

The spec has no save and no replication, so the third kind of test checks that nothing leaks across machines. The set below has four Tier 1 tests, three Tier 2 tests and two Tier 3 tests (B22 3.7).

| Test | Tier | Sets up | Checks |
| --- | --- | --- | --- |
| Eye tolerance | 1 | One origin exactly at the tolerance, one just beyond, for each stance | The first passes, the second is refused with `Camera.FailReason.OriginOutsideTolerance`, and each stance uses its own eye height |
| Mapping priority | 1 | Two rows on one parameter at different priorities, then at equal priority with different targets, then one row at zero, then a `Cosmetic.Received` event beyond a row's `maxPawnDistance` | The higher priority wins; on a tie the larger target and its blend time win; a row at zero does not compete; different parameters combine; the distant event sets no target |
| Look clamp | 1 | Reference yaw near 180 degrees and a limit of 90 | Yaw stays within the limit across the wrap, and pitch is untouched |
| Intensity floor | 1 | Settings with `screenEffectIntensity` at 0 and a floor of 0.2 (data), one channel at target 1 and one at rest | The active channel is pushed at 0.2, the channel at rest is pushed at 0, shake and bob scale at 0 still change nothing else, and a floor of 0 fails the data check |
| Recoil and aim | 2 | A rig in a test map, a recoil of 5 degrees pitch, then a camera shake | `getAimTraceDirection()` equals the view forward vector before shake and moves 5 degrees; a shake moves the rendered view but not `getAimTraceDirection()`; the offset recovers, and the component tick is off afterwards |
| Effects after load | 2 | A character with blood and an Illness tier already set before the component starts | Every driven parameter is at its target on the first frame with no blend (B22 starter list, S7-F11) |
| Blend timer and scene hold | 2 | A blend, then a scene start in the middle of it, then a scene end; then a scene start while the bag is open, with the bag-closed signal before and after `SceneStarted` | The timer is idle when blends finish; values freeze during the scene; the screen reaches the current targets after it; in both orders the mode ends at `FirstPerson` with the held item visible and no backdrop target left |
| Screen effects are local | 3 | Listen server plus one client, blood and illness set on the client | Only the client's own controller has an active component and listeners; the host's screen does not change; the component has no replicated properties |
| Owner head hiding | 3 | Listen server plus one client; the client's Character is possessed, released, destroyed and respawned | Only the owner's machine hides the head bone; the host's copy and every other machine show the whole head; the state is correct after the release and on the new Character after the respawn; with `headCastsShadow` true the head's shadow remains on the owner's machine |

### Two-player check

Run on a listen server with one client (B22 3.8), then once offline.

1. On the host, run `Awaken.Player.SetMeter` for illness and then for blood with `player=<client>`. It is a Host with target command, so it cannot be typed on the client. The client's screen blurs and shows blood. The host's screen is unchanged.
2. On the client, set `Awaken.Net.Emulate Bad`. The client fires a bow at a mark on a wall while crouched, then again while sprinting. Both times the arrow lands where the crosshair was on both machines, and the host accepts the shot. If only the sprinting shot is refused, the tolerance is too tight for speed under latency; follow the note in step 6.
3. On the client run `Awaken.Camera.SkewAimOrigin` with a distance above the tolerance and fire again. The host refuses the shot and logs the reason tag.
4. The client dies and respawns. The blood coverage is gone, because a respawn removes blood (B03), and the chosen field of view is still in force.
5. Rejoin the client while it still has illness set. The effect appears at once, without a blend.
6. On the host, run `Awaken.Scene.Play <id> player=<client>`. The client's camera yields and returns; the host keeps its first-person view. Repeat it with the bag open on the client: the bag closes, the mode ends at first person and the held item is visible.
7. The client opens the bag. The host sees the character unchanged.
8. The client looks straight down. They see their own body and the clothes they wear, and no part of their head from inside. At the same moment the host sees the client's Character with a whole head. After the client dies and respawns, the new Character hides the head again.

### Done when

Every command above runs and writes its log line, all nine tests pass, and the two-player check has been done on a listen server and offline. Steps 1 to 6 are what Interaction, Building and Combat need first; the screen effects of steps 9 to 11 can follow with the presentation work.

## Open items

The spec and its neighbours disagree or say nothing in seventeen places, and the guide adds names and rules of its own (rows 18 and 19; rows 20 to 28 were added on 2026-11-05 while writing the code; rows 29 to 34 on 2026-11-08 while integrating and building; row 35 on 2026-11-09; rows 36 to 40 on 2026-11-15). The guide picked a working answer for each, marked PROPOSED, but none of them is a designer decision (Doc00 2.6). Each answer needs confirming, and each new name goes to the Index (Doc00 7.3) and the Tag Registry.

| # | Gap or mismatch | Where it shows | What the guide assumed |
| --- | --- | --- | --- |
| 1 | Class name: the spec lists `BPC_FirstPersonCameraComponent.h/.cpp`, but `BPC_` means a Blueprint component | B04 section 10 and Doc02 2 | C++ base `UFirstPersonCameraComponent` and a Blueprint child with the `BPC_` name |
| 2 | Eye heights, tolerance, shake table and bag pose are "data" but no asset is named | B04 3.1, 3.3, 3.5 | One `DA_FirstPersonCameraConfig` on the PlayerController |
| 3 | R07 has eleven locomotion states; the spec names four stances. Idle, Walk, Crouch, Swim and RopeRide map naturally. The spec does not place Sprint, Jump, Climb, Dive and Squeeze, and Dodge is an enemy ability in version one (R07 amendment IG31) | B04 3.1 and R07 section 5 | `Camera.Stance.*` tags and `stanceByLocomotionState` in the config, with these defaults to confirm: Sprint, Jump, Climb and Dodge to Standing, Dive to Swimming, Squeeze to Crouched |
| 4 | Blood has a query but no message when the amount changes | B03 3.7 and B04 6a | A local message raised from the replicated amount, name still to be chosen |
| 5 | R08 grants the loose tag `Stats.State.LowHealth` but raises no message when the tag toggles. R08 does define `Stats.HPChanged` (owner-local, PROPOSED) and names the camera as a listener | R08 3.5 and 6, B04 round 5 | The low-health row listens to `Stats.HPChanged`, and its adapter reads the tag, so the tag stays the single truth and the 20 percent threshold is not copied into a curve. R08 is asked to grant or remove the tag before it raises the message. Alternatives: a curve on `NewValue` over `MaxValue`, which needs no ordering but duplicates the threshold, or an Ability System Component tag event |
| 6 | The cosmetic event has four fields and no victim, yet B21 speaks of an event whose victim is the receiving player | B21 A.1 and A.5 | A distance test against the local pawn, with the radius in data, for shakes (step 7) and for the hit-flash row (`maxPawnDistance`, step 10). B21 (PROPOSED, IG-4) adds `OwnerPlayer` as a server-side parameter so the victim always receives the event, but still sends no victim field, so the test stays |
| 7 | B04 listens for explosion events, but B21 lists no explosion tag | B04 3.3 and B21 A.4 | A new leaf under `Cosmetic.Event.*`, owned by B21 |
| 8 | B04 says footstep shake comes from `Cosmetic.Received`; B21 and R09 say footsteps are local animation notifies | B04 3.3, B21 A.6, R09 3.6 | The animation notify drives `Camera.Shake.Footstep`, scaled by head bob scale |
| 9 | Wetness follows `Weather.Changed`, which carries a type and no shelter state, so droplets would show under cover | B04 3.4 and B14 | One row on the Weather message, as the spec says. B14 3.7 already gives each player a shelter value from 0 to 1, and the Weather build keeps it on the Character's `UShelterComponent` (`getShelterState()`: value, indoors, near fire; owner only, updated about once a second). B21 no longer reads it (EF2). Scaling the droplets by it in the `Weather.Changed` adapter is possible, but nothing specifies it, so it is not done here |
| 10 | B17 has `UI.Request.OpenScreen`, `UI.Request.CloseScreen` and `UI.Screen.*`, but those are requests that `CanOpenBag` can refuse. Nothing tells the camera the bag is really open or closed | B04 3.5 and B17 3.6 | Two local notifications, `UI.Screen.Opened` and `UI.Screen.Closed`, carrying the screen tag and raised by the bag screen; B17 picks the final names |
| 11 | Settings are "built outside" B17 and have no read API | B17 3.13 | `readComfortSettings()` returns defaults until a store exists |
| 12 | Doc00 4.2 forbids hard class references, but the snapshot must read B03 queries and listeners need payload structs | B04 section 1 and Doc00 4.2 | Owners expose a small interface and their payload struct headers |
| 13 | B01 says the ghost raycast starts at "the camera/head socket"; B04 says the camera, with no socket | B01 0.2 and B04 3.1 | B01 wording changes to the camera alone |
| 14 | Peaceful lets the player switch Hunger, Thirst, Fatigue or Illness off, and a switched-off meter does not tick. The spec does not say whether switching Illness or Fatigue off at a high tier raises a `TierChanged` back to the lowest tier, so a blur or vignette could stay on | B03 3.6 and B04 3.4 | The snapshot skips meters that are off. B03 is asked to raise `TierChanged` to the lowest tier when it switches a meter off; until then `Awaken.Camera.Snapshot` re-applies the true state |
| 15 | R17 says it calls into B04 to yield and restore the view (hard dependency); B04 only says the camera yields, and a framework must not be called from below (Doc00 4.3) | R17 integration table and 3.5, B04 amendment R15 to R17 | The camera listens to `Cinematic.SceneStarted` and `Cinematic.SceneEnded`, and R17 makes no call into B04 |
| 16 | With the owner's full body visible, B04 leaves two things open: whether the body is drawn in the normal world pass or on a first-person layer so it does not clip into walls, and how head bob and camera sway relate to the moving body (the camera follows the head socket, so a camera shake rotates the view while the body does not) | B04 amendment of 2026-11-04 (UNRESOLVED), R07 3.13 | Not decided here. Steps 4 and 12 leave both for the first build and the grey-box test. Until then keep the shake rotation amplitudes small (step 4) |
| 17 | Hiding the head: with one skeletal mesh, hiding the head bone on the owner's machine also removes the head's shadow, but B04 3.5 proposes that the shadow stays | B04 3.5 rule 3 | `headCastsShadow` in the config. True means a separate head mesh component that is owner-no-see with cast-hidden-shadow; false means bone hiding alone. Confirm the names and the cost in 5.8 |
| 18 | Names added by this guide: tags `ScreenEffect.LowHealth`, `ScreenEffect.HitFlash`, `Camera.Stance.*`, `Camera.FailReason.OriginOutsideTolerance`; enum `E_CameraViewMode`, delegate `FD_CameraViewModeChanged` and struct `FS_CameraComfortSettings`; config fields `stanceByLocomotionState`, `shakeTable`, `screenEffectIntensityFloor` and `materialParameterByEffect`; row fields `sourceFilterTag`, `pulseSeconds` and `maxPawnDistance`; functions `validateAimOrigin`, `getEyeHeight`, `setLookLimit`, `clearLookLimit`, `clampYaw`, `setLocalListening`, `refreshViewMode`; the per-message adapters of step 10; `applyOwnerHeadHiding`, `clearOwnerHeadHiding`, `headBoneName`, `headCastsShadow` and `firstPersonNearClip` (renamed from `bagNearClip`); the commands (including `Awaken.Camera.ToggleOwnerHead`) and the debug view of the last section | Throughout | All PROPOSED |
| 19 | Rules added by this guide: the view mode is derived from two flags with the order Scene, then Bag, then First person (step 12); a shake does not move the aim, and the rendered view may differ from it while a shake plays (step 4); a hit-flash or splash row ignores events beyond `maxPawnDistance` (step 10); the low-health row uses `Stats.HPChanged` as a trigger and the tag as the truth (row 5); the owner's head is hidden on the owner's machine only, by hiding the head bone (step 4) | Steps 4, 10 and 12 | All PROPOSED |
| 20 | `E_LocomotionState` is R07's enum and was not visible when the code was written, so the config cannot be keyed by it | Step 3 `stanceByLocomotionState`, R07 section 5 | `stanceByLocomotionState` is `TMap<FName, FGameplayTag>`, keyed by the enum's entry names. The data check holds the eleven names itself. Switch to the enum when R07 is built. PROPOSED |
| 21 | The guide says one config asset sits on the PlayerController but names no place for the `M_ScreenEffects` reference, and the camera on the Character needs the controller's config | Steps 3, 5 and 9 | `cameraConfig` and `screenEffectMaterial` are properties of `UScreenEffectComponent`, set on the controller Blueprint. The comfort settings are mirrored in that component (the controller still owns them and pushes them in), and the camera component reads both through its controller. PROPOSED |
| 22 | The `validateAimOrigin` snippet dereferences the config without a check | Step 6 | With no character or no config it fails closed and returns `Camera.FailReason.OriginOutsideTolerance`, so a missing config can never accept an origin |
| 23 | "The explosion falloff is in data" but no field is named | Step 7 | `scaleByDistance` on a shake table row (`FS_CameraShakeRow`) and `explosionFalloffCurve` in the config. PROPOSED |
| 24 | The data check lists a few conditions only | Step 3 | Also fails on a shake table row with a missing tag, a shake tag not in `shakeByTag`, or a hit radius of 0 or less, and on a `shakeByTag` entry with no class; fails when a channel has no scalar name. PROPOSED |
| 25 | The start-up snapshot retries "until the state is valid" with no limit | Step 10 item 6 | At most 40 tries, 0.25 seconds apart, then a Warning and stop. PROPOSED |
| 26 | The message payload structs of B03, R08, B21, B14, R17, R07 and B17 were not visible, and a listener is typed by the sender's struct | Steps 7, 10, 12; row 12 above | Listeners and the snapshot readers are not wired. `CameraMessageBindings.cpp` is the one place to do it and logs a Warning per unwired source. Since 2026-11-08 the Stats and Weather ones are wired (row 32); the rest wait for their frameworks (row 34) |
| 27 | The per-view near clip is only "to confirm" | Step 12 item 4 | `GetCameraView` sets `FMinimalViewInfo::PerspectiveNearClipPlane` from `firstPersonNearClip`. Confirm the member and that the renderer honours it in 5.8 |
| 28 | Functions and behaviour added while writing the code | Steps 4, 5, 7, 9, 12 | `attachToHeadSocket`, `applyOwnerHeadHidingFromConfig`, `playFootstepShake`, `applyControllerSettings` (camera); `setHold`, `setComfortSettings`, `refreshCameraAttachment`, `handleSourceValue`, `clearAllEffectParameters`, `runStartupSnapshot` and debug getters (screen effects). While a scene holds the effects, targets are recorded but nothing is pushed; on release each parameter blends to its recorded target with its own blend time. PROPOSED |
| 29 | A header that holds only a dynamic delegate is not read by UHT: the first build failed with "Unable to find 'class', 'delegate', 'enum', or 'struct' with name 'FD_CameraViewModeChanged'" | Step 3, `D_CameraFramework.h` | `FD_CameraViewModeChanged` is declared in `E_CameraFramework.h`, next to `E_CameraViewMode`. `D_CameraFramework.h` stays as an empty forwarding header with no `.generated.h`, so the Doc02 20.3 layout is complete. The Save framework does the same with `FD_SaveEvent`. Fixed, project builds. PROPOSED |
| 30 | The step 1 tree puts `T_CameraFramework.cpp` in `Public`; the project keeps every tags `.cpp` under `Private/<Framework>/02Tags/` and already held an empty placeholder there | Steps 1 and 2 | Moved to `Private/CameraFramework/02Tags/T_CameraFramework.cpp`. Update the step 1 tree and Doc02 20.3 if the project rule is meant to hold. PROPOSED |
| 31 | The project's controller created `UScreenEffectComponent` with `NewObject` in `BeginPlay`, so `cameraConfig` and `screenEffectMaterial` (row 21) could never be set in the controller Blueprint and the component stayed off with an Error | Steps 5 and 9, `AwakenPlayerController` | `ScreenEffects` is a default subobject created in the constructor (as the guide's paste-in code had it) and is public, `BlueprintReadOnly`. It still switches itself off on a controller that is not local. PROPOSED |
| 32 | `CameraMessageBindings.cpp` now includes Stats and Weather headers, a dependency the guide does not name: `S_StatsFramework.h`, `T_StatsFramework.h`, `S_WeatherFramework.h`, `T_WeatherFramework.h`, plus the Ability System headers to read `Stats.State.LowHealth`. R08 must still grant or remove the low-health tag before it raises `Stats.HPChanged`, or the row is one change late (row 5) | Step 10, `CameraMessageBindings.cpp` | Wired as one-way, Camera to Stats and Camera to Weather, and only in that one file. Confirm with the Stats and Weather owners and add to the Index. PROPOSED |
| 33 | The Character holds no pointer to the camera, because the camera is a Blueprint child added in the editor | Step 4, `AwakenCharacter` | `BeginPlay` and `NotifyControllerChanged` find it with `FindComponentByClass<UFirstPersonCameraComponent>()`. If a Character that this machine controls has no such component, `NotifyControllerChanged` logs one Warning (*no UFirstPersonCameraComponent on this Character Blueprint*, added 2026-11-15) and does nothing else, so add the Blueprint child before testing. PROPOSED |
| 34 | Most frameworks the camera listens to are empty placeholder files in the project (Cosmetic, Cinematic, UI, Survival structs and tags, R07 animation, `UAwakenCheatManager`) | Steps 7, 10, 11, 12 and Dev Tools | Their sources stay unwired and log one Warning each. Wire them in `CameraMessageBindings.cpp` when the owners are built (the list is under "Done and left to do") |
| 35 | **Resolved for the setup on 2026-11-15; the play checks are still open (row 39).** Before, the project had no skeletal mesh and no playable Character Blueprint, so steps 4, 5, 6, 8, 9 and 12 could not be tried in play | Steps 4 to 12, all "Check:" lines | The main character mesh, its skeleton, `BP_AwakenCharacter`, `BPC_FirstPersonCameraComponent` and the config asset now exist (row 37). Still open: the Asset Manager type, the shake assets, `M_ScreenEffects` and the mapping rows, which need no Character |
| 36 | The Character and PlayerController camera edits that the 2026-11-08 and 2026-11-09 notes call applied were not in the project zip of 2026-11-15: no attach to the head socket, no head hiding, no listening, `ScreenEffects` created with `NewObject` (so `cameraConfig` could not be set in the Blueprint), no `AcknowledgePossession`, no `UpdateRotation`. The most likely cause is that the Interaction work replaced the two files | Steps 4, 5 and 8, `AwakenCharacter`, `AwakenPlayerController` | Applied again on 2026-11-15, and the owner confirmed the project builds. `AwakenCharacter`: `BeginPlay` (attach to the head socket), `NotifyControllerChanged` (listening, settings and head hiding for the local owner, the opposite on release), `findCamera`. `AwakenPlayerController`: `ScreenEffects` as a default subobject, `getScreenEffects`, `readComfortSettings`, `applyComfortSettings`, `AcknowledgePossession`, `UpdateRotation` with a weak pointer to the camera. Any later change to these two files must keep these parts. PROPOSED |
| 37 | Values and names of the first character | Steps 3, 4 and 6 | The rig comes from Character Creator: head bone `head` (its children `cc_base_facialbone`, jaw, eyes and teeth are hidden with it, the neck bones stay visible; if the open neck shows when looking down, set `headBoneName` to `neck_02`), socket `CameraSocket` on `head`. Mesh 201 cm tall, capsule half height 100 and radius 35, mesh Z -100, Crouched Half Height 60. Starting config: `eyeHeightByStance` Standing 90, Crouched 75, Swimming 75, Riding 90 (above the capsule centre), `eyeTolerance` 60, `firstPersonNearClip` 5, `screenEffectIntensityFloor` 0.2, `bagViewFov` 75, `bagViewBlendTime` 0.3, `bagSwayScale` 0.25. All are tuning values to confirm in play. PROPOSED |
| 38 | `AssetRegistry` was missing from `TheAwaken.Build.cs`, although the notes of 2026-11-08 call it added | Step 1 | Added as a private dependency on 2026-11-15, because `DA_ScreenEffectMapping` uses the Asset Registry in its data check |
| 39 | The project has no look or move input in C++ (the input framework is not built), and the owner does not plan input mapping now | Every "Check:" line that needs play | The first play test is deferred. A temporary Blueprint test rig (Enhanced Input `IA_Look`, `IA_Move` and `IMC_Test`) is kept in `TODO_ReadMe.md`, outside this guide. Without input the game can still be started to read the two start-up log lines (`Local: camera listening started` and `Local: owner head hidden`). PROPOSED |
| 40 | Other frameworks still compute their own eye: Interaction's `getAimTraceOrigin` and `getAimTraceDirection` are marked TEMPORARY and read `GetPlayerViewPoint` (which now returns the camera), and the host-side eye of Interaction and the inventory request check use `GetPawnViewLocation` | Step 13, `UInteractionComponent`, `UInventoryRequestComponent` | Left as they are. The step 13 check (no other trace origin in gameplay code) fails until they call `getAimTraceOrigin()`, `getAimTraceDirection()` and `validateAimOrigin`. Not changed here |

Three more things need checking in the editor (the build compiled, but it cannot show behaviour): the first-person rendering names and per-view near clip in 5.8 (step 12), whether `Super::GetCameraView` still copies the control rotation onto the component (step 4), and how `HideBoneByName` behaves with a camera attached to the head socket and with the head's shadow (step 4). The R17 scene amendment is itself PROPOSED, so the freeze-and-catch-up behaviour in step 12 is this guide's reading of "holds its overlay changes".
