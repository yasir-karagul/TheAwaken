# Implementation Report — Doc R07 Character & Animation Framework

**Guide:** `Implementation Guide/TheAwaken_DocR07_StepByStep_Implementation_Guide.md` (Steps 1–16, sections 5 and 8)
**Date:** 2026-11-30 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

This guide is different from the B-series guides: it gives the design, the order and code fragments, not whole files. Most of the code was written here from its steps, and checked against the 5.8 engine headers wherever the guide says **verify**. It was also written before Building (B01), Checkpoint (B02), Harvest (B08) and Transport (B09) existed. Where those frameworks now give a better answer, R07 uses them (section 4).

What R07 now provides:
- **Movement component** (`UAwakenMovementComponent`, moved from `GameFrameworkClassTable`; the class path is unchanged):
  - **Speed:** one speed stack (carry from B07 plus tag rules from data). Walk, sprint and crouch speeds come from data; Sprint and Crouch follow the Action tags. Input is locked during a dialogue and while Downed.
  - **Locomotion state:** replicated `COND_SkipOwner` and mirrored as a replicated `Locomotion.State.*` tag. `Locomotion.StateChanged` is raised on every machine.
  - **Prediction:** the climb request rides inside the owner's move (custom saved move and network move data), and the jump key lets go of a climb inside the predicted move.
  - **Custom modes:** Climb, Squeeze and Dodge, plus RopeRide through B09's ride seam.
  - **Swimming:** the engine's swimming mode, driven by the water registry (`IsInWater` / `ImmersionDepth` overrides), with Dive as a state inside it. Includes the ice rule, the ice lift and the strong current (push, slowdown, struggle).
  - **Falling:** fall tracking and fall damage through Combat (DamageType.Fall), and `isDropAhead`.
  - **Body yaw:** the body follows the camera when moving and turns in place past `turnInPlaceAngle` when standing. The look offset is replicated as a byte.
  - **Noise and save:** a movement-noise timer through `UCombatServices::reportNoise`, and `getSaveLocation` / `getLookConstraint`.
- **Climbing:** `IBPI_Climbable`, with two implementers:
  - `AClimbPointActor` for level-placed routes and tests.
  - `AClimbablePieceActor` for B01's ladders and climbing ropes; it marks the piece in use so hand demolition is refused.

  The gate follows the guide's table (Downed or dialogue, already climbing, hands full, unlock, `InUse`). A climb ends in all seven ways: top, bottom, jump, attack hit, piece lost, zero health or Downed, disconnect.
- **Breath:** `UBreathComponent` (base 30 s, extended 120 s, about 10 s refill, drowning ticks as DamageType.Drowning with no instigator). The state replicates to the owner only.
- **Death presentation:** the host captures the last hit and writes `FS_DeathPresentation` on `AAwakenCharacter`; every machine ragdolls from it.
- **Visuals:**
  - `UCharacterVisualsComponent` handles the outfit mesh (leader pose), armor at the R05 stack positions, and the held item at a hand socket.
  - The owner's head is hidden on the body and the outfit.
  - The cosmetic mesh index is picked at join, applied on every machine, and never saved.
- **Animation:** `UAwakenAnimInstance` (a C++ base: state cached from delegates and messages, continuous values read in the update). It covers weapon sets by type, climb mount and dismount, the attack, shot and break montages, ability cues (`UGCN_ActionAnimation`), context montages and the local bag montage.
- **Tools and tests:** `Awaken.Player.Teleport`, `Awaken.Character.State/SetMesh/Climb/EndClimb/SetBreath/Fall/Validate`, the `Awaken.Debug.Locomotion` view, and tier-1 and tier-2 tests.

| Result | State |
| --- | --- |
| Editor Development build | Clean, 0 warnings (fixes in section 4.3) |
| Whole-module unity stress build | Clean |
| `Awaken.Character` automation | **8 / 8** (Math 3, Data check 1, spec 4) |
| Groups re-run | 20 groups: all pass except the pre-existing Environment.NightMinimum (section 6). Awaken.Action has no tests |
| Content | Movement tuning, 2 climb kinds and 2 climb anim sets, 5 weapon sets, mesh pool, context mapping; B01 ladder and climbing rope repointed (section 5) |
| Art | **None in the project**: no skeletal mesh, no animation, no animation Blueprint. The pool, the anim sets and the weapon sets are empty, so the visual steps cannot be seen yet |
| Two-player check (8.5) and network tests 6–10 | Not done |

---

## 2. Files

### Created / filled — `Source/TheAwaken/Public|Private/CharacterAnimationFramework/` (4,314 lines)

| File | What it is |
| --- | --- |
| `00Enums/E_CharacterAnimationFramework.h` (was empty) | `E_LocomotionState`, `E_ClimbEndReason`, `E_CustomMoveMode`, `E_ClimbRequest`, `E_BreathMode` |
| `01Structs/S_CharacterAnimationFramework.h` | Climb route, state-changed, mesh-assigned, fall info, death presentation, speed rule, look constraint, breath state, movement noise, context-montage row |
| `02Tags/T_CharacterAnimationFramework.h/.cpp` (were empty) | `Locomotion.State.*`, `Locomotion.StateChanged`, `Locomotion.ClimbKind.Ladder/Rope`, `Character.MeshAssigned`; `Progression.Ability.Climbing` (TEMPORARY here, owner R06) |
| `03Interfaces/BPI_Climbable.h` (was empty) | `UBPI_Climbable` / `IBPI_Climbable` |
| `04Delegates/D_CharacterAnimationFramework.h` | `FD_LocomotionStateChanged` (native) |
| `CharacterAnimationLog.h/.cpp` | `LogAwakenCharacter`, `CHARACTER_LOG` |
| `UCharacterAnimationSettings.h/.cpp` | Project Settings → Game → Awaken Character Animation (pool, tuning, mapping); finds climb kinds and weapon sets through the Asset Manager |
| `DA_CharacterMeshPool`, `DA_WeaponAnimSet`, `DA_ClimbKind`, `DA_ClimbAnimSet` (.h were empty), `DA_MovementTuning`, `DA_ContextMontageMapping` (.h + .cpp) | The six data assets, each with `IsDataValid` |
| `CharacterAnimationMath.h/.cpp` | The pure rules: speed product, fall severity and damage, route alpha, breath value |
| `CharacterAnimationValidation.h/.cpp` | The cross-asset data check (`Awaken.Character.Validate`) |
| `AwakenMovementComponent.h/.cpp` | The movement component plus `FAwakenSavedMove`, `FAwakenNetworkMoveData` / container, `FAwakenPredictionData` |
| `BreathComponent.h/.cpp` | Breath |
| `CharacterVisualsComponent.h/.cpp` | Outfit, armor, held item, head hiding |
| `AwakenAnimInstance.h/.cpp` | The AnimInstance base |
| `ClimbPointActor.h/.cpp` | A level-placed climbable (and `Interaction.Climb` target) |
| `ClimbablePieceActor.h/.cpp` | B01's climbable piece actor |
| `AwakenRideMovement.h/.cpp` | R07's `IBPI_RideMovement` (RopeRide), replacing B09's TEMPORARY default |
| `GCN_ActionAnimation.h/.cpp` | The generic ability-cue notify |
| `DevTools/CharacterCheatCommands.cpp` | Dev commands and the debug view |
| `Stubs/CharacterAnimationTestActors.h/.cpp` | Test character (R07 movement and breath only) |
| `Tests/CharacterAnimationMathTests.cpp`, `Tests/CharacterAnimationSpec.cpp` | Tests |

### Moved / deleted

| File | Change |
| --- | --- |
| `GameFrameworkClassTable/AwakenMovementComponent.h/.cpp` (B19 stub) | Deleted; the class now lives in `CharacterAnimationFramework/` (problem 22). Class path `/Script/TheAwaken.AwakenMovementComponent` unchanged |
| `CharacterAnimationFramework/AwakenCharacterMovementComponent.h/.cpp` | Deleted (empty placeholder pair) |
| `Content/Awaken/Building/Climb/DA_ClimbKind_Placeholder` | Deleted (B01's TEMPORARY placeholder; the pieces point at the real kinds now) |

### Changed outside R07

| File | Owner | Change |
| --- | --- | --- |
| `GameFrameworkClassTable/AwakenCharacter.h/.cpp` | B19 (Mohamed) | Outfit mesh, visuals and breath components; `bUseControllerRotationYaw = false`; `getAwakenMovement`; `refreshCosmeticMesh` (from PossessedBy and OnRep_PlayerState); the movement component's ability-system binding; the death presentation (last hit, `Combat.Death` → replicated struct → ragdoll); `EndPlay`; replicated props |
| `GameFrameworkClassTable/AwakenPlayerState.h/.cpp` | B19 | `assignRandomMesh`, `setCosmeticMeshIndex`; the `OnRep_cosmeticMeshIndex` body (`Character.MeshAssigned`, applies the mesh); `bindGatingEvents` cancels actions when a climb or rope ride starts |
| `GameFrameworkClassTable/AwakenGameMode.cpp` | B19 / B20 | The random mesh is picked in `PostLogin` before `Super::PostLogin`; a leaving climber is placed at the bottom (`runLeaveCleanups`) |
| `AbilityActionFramework/GA_Sprint/Crouch/Dodge/Block/Reload/WeaponCharge.cpp` | R04 (Mohamed) | `Locomotion.State.Climb` and `Locomotion.State.RopeRide` added to `ActivationBlockedTags` |
| `AbilityActionFramework/GA_Dodge.cpp/.h`, `DA_ActionDefinition.h` | R04 | `ActivateAbility` calls `beginDodge(…, dashDistance, seconds)` on the host; both comments updated |
| `CombatFramework/CombatComponent.cpp` | R03 (Mohamed) | `canAttack` refuses while climbing or riding; `getStance` maps `getLocomotionState()` through the Camera's `stanceByLocomotionState`, falling back to the old rule |
| `CameraFramework/FirstPersonCameraComponent.h/.cpp` | B04 (Mohamed) | `applyOwnerHeadHidingToMeshes(body, outfit)` (the guide's two-argument overload; UHT forbids an overloaded UFUNCTION); `clearOwnerHeadHiding` also clears the outfit; `getConfig` made public |
| `CosmeticEventsEnvironmentPresentationFramework/AwakenWaterBody.cpp` | B21 (Mohamed) | `liftSwimmersOntoIce` calls `applyIceLift` (gap G8); the old lift stays as a fallback for a pawn without R07's component |
| `GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.cpp` | B06 (Mohamed) | A climber is saved at the bottom of the route (`getSaveLocation`); B09's rider rule still wins after it |
| `BuildingFramework/DA_BuildingPieceDefinition.h` | B01 (Yasir) | `climbKind` narrowed from `UDataAsset` to `UDA_ClimbKind` (the field's own comment asked for it) |
| `BuildingFramework/Tests/BuildingSpec.cpp` | B01 | The ladder test assigns a `UDA_ClimbKind` soft path (it reads only `IsNull`) |
| `Config/DefaultGame.ini` | shared | Asset types `ClimbKind` (`/Game/Awaken/Character/Climb`) and `WeaponAnimSet` (`/Game/Awaken/Character/Weapons`); the `[/Script/TheAwaken.CharacterAnimationSettings]` section |

Patches to Mohamed's frameworks are applied directly (no approval needed). They are checked by the build and the groups in section 6.

---

## 3. Steps

| Step | State |
| --- | --- |
| 1 Folders, log, enums, structs, tags | done |
| 2 Data assets, settings, data check | done (per-asset `IsDataValid` + `Awaken.Character.Validate`) |
| 3 The Character's R07 parts | done |
| 4 Cosmetic mesh assignment | done (code); the pool is empty (no meshes) |
| 5 Speed, tags, locomotion state, ability blocking, getLocomotionState / getStance | done |
| 6 Prediction (saved move, network move data, host read in `MoveAutonomous`) | done (compiled); the bad-network correction measurement is not run |
| 7 Water, ice, current, breath | done |
| 8 Falling, fall damage, drop-ahead | done |
| 9 Climbing | done |
| 10 Squeeze, RopeRide (B09 seam), Dodge | done |
| 11 Look and turning in place | done |
| 12 AnimInstance | done (C++ base); no animation Blueprint or animations |
| 13 Death presentation and ragdoll | done for players; Downed / Restrained poses read B02's replicated life state (`lifeState` in the AnimInstance) but have no animation |
| 14 Outfit, armor, held item, head hiding | done (code) |
| 15 Context montages, bag montage, movement noise | done (context montages: Cosmetic.Received and Interaction.Hold* rows only, section 4) |
| 16 Notifies never decide | rule kept: no gameplay code binds a notify. `VisibilityBasedAnimTickOption` not set (no mesh yet) |

---

## 4. Deviations from the guide

### 4.1 Because the project has moved on since the guide's source check
1. **RopeRide through B09's seam.** B09 already owns the ride, with its own replicated start time and duration and its `IBPI_RideMovement` seam. So R07 implements that seam (`UAwakenRideMovement`, registered in place of B09's TEMPORARY `UDefaultRideMovement`) instead of `beginRopeRide(rideState)` plus a second replicated `FS_RopeRideState`. The guide allows this ("If Doc B09 can offer an accessor, read from it and drop this copy"). B09's mode byte clash (B09 used `MOVE_Custom` sub-mode 1, which is R07's Climb) is gone because B09's mover is replaced.
2. **B01 climbing pieces exist.** `AClimbablePieceActor` is the B01 implementer (the guide expected only `AClimbPointActor` until B01 existed), following B10's station-actor pattern, so B01's base class is untouched.
3. **B02's life state is replicated** (`UPlayerLifeComponent`): the AnimInstance reads it for the Downed, Restrained and Arriving poses.
4. **Enemy ragdoll:** B08 already spawns its own ragdolling corpse from `Combat.Death` and removes the victim, so R07's death presentation is applied to `AAwakenCharacter` (players) only. That settles problem 18 in B08's favour.

### 4.2 Choices where the guide left room
5. **The climb press:** B18 runs `interact` on the host, so a press reaches the host first. The climbable then sends a Client RPC to the owner, which writes the request into its next move (`handleClimbPress`). The begin is predicted from there, one round trip after the press, and B18 is not changed.
6. **Jump lets go** of a climb through the jump flag inside the predicted move, not a separate Release request. `requestReleaseClimb` still exists for code. On a rope ride the jump asks B09 (`releaseRide`) on the host.
7. **Swimming:** `AAwakenWaterBody` is not an engine water volume, so `IsInWater` and `ImmersionDepth` are overridden from the water registry; the engine's swimming mode does the rest. The overlap count uses the body's `SwimVolume` component tag.
8. **Strong current strength:** ~~the flow speed divided by `currentFullStrength`, because B14's `getRiverStrength` does not exist~~. **Corrected 2026-12-01 (section 10):** that function does exist (`UWeatherSubsystem::getRiverStrength`), and the strength and threshold now come from Weather.
9. **Context montages:** the message router's untyped listener is private, so only payloads R07 knows can start a montage. That means `Cosmetic.Received` rows (matched on `matchEventTag`) and `Interaction.HoldStarted` / `HoldCancelled` rows (matched on the target's interaction tag). This covers harvest, the escape hold, the build gesture and weapon break; any other row logs a Warning.
10. **The speed rules** in content are PROPOSED: Hunger T2 0.95, Thirst T2 0.95, Fatigue T2 0.9, Illness T3 0.9, LowHealth 0.85, WeaponCharge 0.6 (the designer's numbers to confirm, problem 7).
11. **Movement noise tags** are empty in content (Doc B12 has not named the `Noise.*` leaves).
12. **`Progression.Ability.Climbing`** is declared in R07's tag file as TEMPORARY (R06 has only the root tag).

### 4.3 Compile fixes
- `DOREPLIFETIME` needs the engine's parameter name `OutLifetimeProps` (an engine-forced name).
- `getClimbRoute` (B01) and `getClimbRoute` (the interface) collide on `AClimbablePieceActor`, so the B01 call is qualified.
- The Camera's `getConfig` was private (made public for Combat's `getStance`).
- `AWorldSettings::IsInsideWorld` does not exist in 5.8; the teleport refuses below `KillZ` instead.
- A missing include in the validation file.

---

## 5. Content

| Asset | Path | Values |
| --- | --- | --- |
| `DA_MovementTuning` | `/Game/Awaken/Character` | Walk 300, sprint 600, crouch 150; turn in place 70° at 360°/s, moving turn 720°/s; rope look 90°; current threshold 0.85, factor 0.6, full strength 300, push 1; safe fall 400 cm / 1000 cm/s, damage curve 0 → 40 → 100 by severity 0/1/2; climb ends on Melee and Projectile; squeeze half height 50, speed 120, trace 60; breath 30 / 120 / 10 s, drowning 5 per 1 s; death impulse 300; hand socket `hand_r`; six speed rules; noise for Walk, Sprint, Crouch, Climb, Swim |
| `DA_CharacterMeshPool` | same | **Empty** (no skeletal meshes in the project) |
| `DA_ContextMontageMapping` | same | **Empty** (no montages) |
| `DA_ClimbKind_Ladder` / `_Rope` | `/Game/Awaken/Character/Climb` | Speeds 150/200 and 100/150 cm/s, look 60° / 75°, mount and landing offsets |
| `DA_ClimbAnimSet_Ladder` / `_Rope` | same | Authored speeds set; **animation slots empty** |
| `DA_WeaponAnimSet_Melee/Bow/Crossbow/Firearm/Thrown` | `/Game/Awaken/Character/Weapons` | Weapon type set; **no layer or montages** |
| `DA_Piece_Ladder`, `DA_Piece_ClimbingRope` (changed) | `/Game/Awaken/Building/Pieces` | `climbKind` → the real kinds, `pieceActorClass` → `ClimbablePieceActor` |

`Awaken.Character.Validate` therefore reports the art gaps as errors: the empty mesh pool, empty anim slots and weapon layers, and the empty context mapping. That is correct until the art is delivered.

---

## 6. Tests

| Group | Result |
| --- | --- |
| Awaken.Character | **8 / 8**. Math: Speed, Fall, RouteAndBreath. Data.Check. Spec: climb from the bottom, one climber, save at the bottom, ends once, placed on the top landing; ends on melee and zero health, not on a blocked hit or starvation; disconnect places at the bottom; fall damage only past the safe limit, breath drains and refills |
| Awaken.Combat | 4 / 4 (canAttack, getStance) |
| Awaken.Inventory | 36 / 36 |
| Awaken.Carry | 10 / 10 |
| Awaken.Building | 18 / 18 (climbKind narrowed) |
| Awaken.Transport | 16 / 16 (R07 ride mover) |
| Awaken.Interaction | 9 / 9 |
| Awaken.Environment | 7 / 8: only NightMinimum fails, pre-existing (status file, 2026-11-26) |
| Awaken.Weather | 7 / 7 |
| Awaken.Survival | 6 / 6 |
| Awaken.Equipment | 12 / 12 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Checkpoint | 16 / 16 |
| Awaken.Processing | 13 / 13 |
| Awaken.Harvest | 12 / 12 |
| Awaken.GameFlow | 5 / 5 (save position) |
| Awaken.Save | 8 / 8 |
| Awaken.Time | 3 / 3 |
| Awaken.Cosmetic | 2 / 2 |
| Awaken.Dialogue | 6 / 6 |
| Awaken.Progression | 6 / 6 |

Standalone `-game -nullrhi` on TestMap_Building: `Awaken.Character.Validate` reports **20 errors, all the art gaps** of section 5 (the empty pool, 5 weapon layers, 14 climb animation slots); the tuning, the climb kinds and the settings pass. `Awaken.Build.Validate` 0 errors.

Not covered by automation: guide 8.4 tests 4 (river map), 5 (ragdoll), and 6–10 (listen server, bad network, off-screen notify), plus the two-player check 8.5.

---

## 7. Build log

- Editor Development (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`): **Result: Succeeded**, 0 warnings (after the fixes in 4.3; one B01 test C4996 warning was fixed).
- Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`): **Result: Succeeded**.

---

## 8. Open / handoffs

- **Art (content owner):**
  - A skeletal mesh on the project skeleton (fills the pool), an animation Blueprint child of `UAwakenAnimInstance` set on `BP_AwakenCharacter`.
  - Climb loops and montages, weapon layers and montages, outfit and armor meshes.
  - One `GCN_ActionAnimation` Blueprint per `GameplayCue.Action.*` tag.
- **Network checks:**
  - Bad-network correction counts for climb, sprint, crouch and ride (Step 6 "Done when").
  - The two-player check (8.5).
- **Designer decisions (guide 7.2):**
  - Firearm aim slowdown.
  - Explosion ending a climb.
  - The diving tool (`hasBreathExtension` returns false).
  - The full-body view pass.
  - Falling into water does no damage.
  - The `isStrugglingInCurrent` rename.
  - The movement component move.
  - The melee swing for other players: `Cosmetic.Event.Combat.Swing` is not built; other players see no melee swing.
- **Other owners:**
  - B12: the `Noise.*` tags and the shared noise seam.
  - B17: `isDropAhead`, `playLocalMontage`, the bag check via `getLocomotionState`, the breath indicator.
  - B14: `getRiverStrength`.
  - R06: own `Progression.Ability.Climbing`.
  - R10: the prompt key `Character.Prompt.Climb`.
  - B21: `Cosmetic.Event.Combat.Swing`.
- **Unbound key:** the climb press has no input of its own; it goes through B18's `Interaction.Climb`. A climb can also be started with `Awaken.Character.Climb`.

## 9. Imported FAB assets

None.

---

## 10. Follow-up 2026-12-01: five fixes taken from the comparison with Mohamed's version

Source: `Reports/DocR07_Comparison_Mohamed_vs_Yasir.md`, section 5. Mohamed's zip itself was **not** applied. Only our code changed.

| # | Fix | Where |
| --- | --- | --- |
| 1 | **Strong current:** the strength is `UWeatherSubsystem::getRiverStrength(body->bodyId)` against `getStrongCurrentThreshold()` (Doc B14 3.7, replicated). This corrects deviation 8; `currentFullStrength` and R07's own `strongCurrentThreshold` are removed. The push is unchanged (`getFlowAt` × `currentPushScale`) | `AwakenMovementComponent.cpp` `CalcVelocity` |
| 2 | **Sprint prediction:** the saved move carries the owner's `Action.Sprint` as `FLAG_Custom_0`, and a move with a different sprint is never merged. The host honours the flag for a remote player only while its own `Action.Sprint` is present, or for `sprintFlagGraceSeconds` after the flag rose, because the tag arrives a round trip late. A flag without the ability (no stamina, blocked) is refused once the grace ends. A replay uses the saved flag | `FAwakenSavedMove::GetCompressedFlags`, `UpdateFromCompressedFlags`, `isSprintActive` |
| 3 | **Squeeze:** Walking plus the engine's crouch at `squeezeCapsuleHalfHeight`, through `SetCrouchedHalfHeight`, instead of a custom mode with a manual `SetCapsuleSize`. The engine now owns the capsule, its prediction, floor finding, steps and the stand-up check. The speed is `squeezeSpeed`, and the locomotion state is still Squeeze. The saved move keeps the squeeze it started from, so a replay restores the height. A Crouch tag change cannot drop a squeeze. `physSqueeze` is deleted; `E_CustomMoveMode::Squeeze` is kept but unused | squeeze block, `computeLocomotionState`, `GetMaxSpeed`, `onWatchedTagChanged` |
| 4 | **Replay guard:** the owner's replay after a correction skips the occupied check, because the replicated occupant can already be this character. It logs no refusal and raises no state change mid-replay; the state is settled once after the replay (`ClientUpdatePositionAfterServerUpdate`) | `canBeginClimb`, `beginClimbNow`, `OnMovementUpdated` |
| 5 | **Host reach check:** a climb request that rides in the move skips B18's range check, so `canBeginClimb` refuses with `Interaction.FailReason.OutOfRange` beyond `climbReachDistance` from the route | `canBeginClimb` |

### Files

| File | Change |
| --- | --- |
| `Public/CharacterAnimationFramework/AwakenMovementComponent.h` | `savedSprint` and `savedSqueezing` on the saved move, plus `GetCompressedFlags`; `UpdateFromCompressedFlags` and `ClientUpdatePositionAfterServerUpdate` overrides; `isSprintActive`, `doesCapsuleFitAt`, `applySqueezeHeight`; members `squeezing`, `defaultCrouchedHalfHeight`, `moveSprintFlag`, `sprintFlagRoseAt` and `isReplayingMoves`; `physSqueeze` and `standingHalfHeight` removed |
| `Private/CharacterAnimationFramework/AwakenMovementComponent.cpp` | The five fixes above; includes `AwakenWaterBody.h` and `WeatherSubsystem.h` |
| `Public/CharacterAnimationFramework/DA_MovementTuning.h` | Removed `strongCurrentThreshold` and `currentFullStrength`. Added `sprintFlagGraceSeconds` (Prediction) and `climbReachDistance` (Climb), both PROPOSED |
| `Private/CharacterAnimationFramework/DA_MovementTuning.cpp` | The data check requires the two new fields and no longer the two removed ones |
| `Content/Awaken/Character/DA_MovementTuning.uasset` | `sprintFlagGraceSeconds` 0.5, `climbReachDistance` 300 (B18's `interactionRange`), set headlessly (`UnrealEditor-Cmd -run=pythonscript`) |

### Build and tests
- Editor Development build: **Succeeded**, 0 warnings. The unity stress build was not re-run.
- Each group in its own process, logged foreign errors suppressed (see the status file): Character 8/8, Combat 4/4, Transport 16/16, Building 18/18, GameFlow 5/5, Carry 10/10, Interaction 9/9, Checkpoint 16/16, Survival 6/6.
- Still not measured: the bad-network correction counts (Step 6), which are what fixes 2–4 are for, and a squeeze through a real gap in a map.

