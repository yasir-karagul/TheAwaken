# Doc R07 Character & Animation: Mohamed's code compared with ours

**Date:** 2026-12-01
**Compared:**
- **Mohamed's version:** `CharacterAnimation.zip` (65 files and his notes `R07_SetupNotes.md`). His notes say it was written with Claude Sonnet 5.5 at Extra High and was **not compiled**.
- **Our version:** commit `f98b805` on `yasir` ("Character and Animation framework (Doc R07)").
- **Guide:** `Implementation Guide/TheAwaken_DocR07_StepByStep_Implementation_Guide.md`, the same file for both.

**Method:** No project file was changed. Mohamed's code was built in a temporary copy outside the project, and his tests were run there. Both versions were read side by side against the guide.

---

## 1. Verdict

| Question | Answer |
| --- | --- |
| **Is his code correct?** | **Mostly, yes.** It follows the guide closely and the engineering is careful. It does not compile as delivered, but it is only **two trivial fixes** away. After those it builds cleanly, and 10 of his 11 tests pass. The one failure is a bug in the test itself. There are a few real gaps (section 4). |
| **Is it better or worse than ours?** | **Worse as a deliverable for this project. Better in five specific places.** It was written against an old snapshot of the project, so it cannot be dropped in. It would break the build and undo five frameworks' wiring. It also has no player-facing way to start a climb. Ours is integrated, built, tested and has content. But his version gets five things right that ours gets wrong or weaker (section 5). |
| **Recommendation** | Keep ours. **Do not apply his zip.** Port the five improvements in section 5 into our code, as one small follow-up. |

---

## 2. What was measured

### 2.1 His base is an old snapshot

His unchanged lines match commit **`be670e6`** ("Integrate Mohamed's latest framework delivery") exactly. Ours was built on `f98b805^`, which is five frameworks later: B01 Building, B02 Checkpoint, B09 Transport, B10 Processing and B08 Harvest.

If his zip is unzipped over the current project, it overwrites six shared files and drops what those frameworks added:

| File his zip overwrites | What would be lost |
| --- | --- |
| `AwakenCharacter.cpp/.h` | B01 `UBPC_BuildComponent` (back to the removed `UBuildToolComponent`), B09 `TransportRiderComponent`, B10 `ProcessingRequestComponent`, B08 `HarvestRequestComponent`, the whole B02 revive interaction (Interaction.Revive) |
| `CombatComponent.cpp` | B08 harvest hits (`IBPI_HarvestHittable`) and B01 building-piece damage (`IBPI_Buildable::applyDamage`) |
| `AwakenGameMode.cpp` | B09 `handlePlayerLeft` (two places) |
| `AwakenPlayerState.cpp/.h` | B02 life-state changes |

### 2.2 Build results (temporary copy, never in the project)

| Build | Result |
| --- | --- |
| His files over the **current** tree (`f98b805^`) | **Fails at UHT:** `Enum 'E_RideEndReason' shares engine name` with B09's `E_ItemTransportFramework.h`. He declared a stand-in because B09 did not exist on his base. |
| His files over **his own base** (`be670e6`) | **Fails to compile, 2 causes:**<br>(1) `GetLifetimeReplicatedProps(... outLifetimeProps)`: `DOREPLIFETIME` needs the engine's name `OutLifetimeProps`. 9 errors in 4 files. We hit the same error and fixed it the same way.<br>(2) `AwakenMovementComponentWater.cpp:67`: uses `APhysicsVolume` without `#include "GameFramework/PhysicsVolume.h"`. |
| Same, with those two one-line fixes | **Succeeded.** Compiles and links. 3 warnings C4996: `CrouchedHalfHeight` is deprecated, use `SetCrouchedHalfHeight` / `GetCrouchedHalfHeight`. |

Everything his notes listed under "verify first" turned out to be right against 5.8: the prediction types, `SetLooseGameplayTagCount`, `ServerMove_PerformMovement`, `ClientUpdatePositionAfterServerUpdate` and `bIgnoreClientMovementErrorChecksAndCorrection`. So did every project API he called from memory. For uncompiled code that is a very good result.

### 2.3 His tests (`Awaken.CharacterAnimation`, headless, in the fixed copy)

**10 pass, 1 fails.**

The failure is `Locomotion tags.every state has its own valid mirror tag`, with "state 11 has a tag". The test loops to `UEnum::NumEnums()`. UE always appends a hidden `_MAX` entry, so index 11 is not a real state. This is a **test bug**; the production mapping is fine. Fix: loop to `NumEnums() - 1`.

All his tests are tier 1 (math, tags, the tuning data check). None places a character in a world.

### 2.4 Side by side

| | Mohamed | Ours |
| --- | --- | --- |
| Base | `be670e6` (old) | `f98b805^` (current) |
| Builds on the current tree | No (UHT error; reverts 5 frameworks' wiring) | Yes, 0 warnings, plus the unity stress build |
| Builds on its own base | After 2 one-line fixes | Yes |
| Tests | 11 tier-1, 10 pass (1 test bug) | 8 (tier 1 and tier 2 climb tests), 8 pass. 20 other groups re-run |
| Content and config | None (manual setup list) | Tuning, 2 climb kinds and sets, 5 weapon sets, pool, mapping; `DefaultGame.ini` asset types and settings |
| Movement component | 6 `.cpp` files by topic, about 1,590 lines | 1 file, 1,237 lines |
| Player can start a climb | **No** (dev command only) | Yes (B18 `Interaction.Climb`, then the owner's move) |
| Rope ride | Its own replicated `FS_RopeRideState`, `beginRopeRide`, `endRopeRide`. Literal to the guide, but nothing calls it | Implements B09's existing `IBPI_RideMovement` seam (the guide allows it) |
| B01 climbable pieces | Hook only (`notifyPieceLost`, never called) | `AClimbablePieceActor`; ladder and rope assets repointed |
| Save while climbing | `getSaveLocation()` exists, but nothing calls it | Wired into B06 `GameFlowPositionSaveParticipant` |
| Disconnect while climbing | Not handled (see 4.3) | Placed at the bottom (`runLeaveCleanups`) |
| Strong-current strength | B14's real `getRiverStrength` (correct) | Invented scale (wrong, see 5.1) |
| Sprint prediction | Compressed flag (the guide's fallback) | Tag only (corrections not measured) |
| Squeeze | Engine crouch with the squeezed capsule | Custom mode with a manual capsule resize |

---

## 3. Guide coverage (Steps 1–16 and section 8)

Both versions cover every step. The differences are in how each step meets the rest of the project, not in what was attempted.

| Step | Mohamed | Ours |
| --- | --- | --- |
| 1 Enums, structs, tags, log, the move | Done. Plus an `E_RideEndReason` stand-in that now clashes with B09 | Done |
| 2 Data assets, settings | Done. Plus a registry subsystem (PROPOSED). Per-asset `IsDataValid`; no cross-asset check | Done. Plus `Awaken.Character.Validate` |
| 3–4 Character and mesh | Done | Done |
| 5 Speed, tags, state, blocking, stance | Done | Done |
| 6 Prediction | Done, with careful replay handling | Done (replay gap, see 5.4) |
| 7 Water, ice, current, breath | Done (river strength correct) | Done (river strength wrong) |
| 8 Falls | Done | Done |
| 9 Climbing | Logic done; **no input path**, no disconnect end | Done, all seven endings |
| 10 Squeeze, rope ride, dodge | Squeeze better; rope ride does not fit the current tree | Rope ride through B09; squeeze weaker |
| 11–16 Look, anim, death, visuals, montages, notifies | Done | Done |
| 8 Commands, debug view, tests | All 8 commands (Down as a TEMPORARY tag toggle) and the debug view. Tests tier 1 only | 7 commands plus Validate, debug view, tier 1 and tier 2 tests |

---

## 4. Problems in Mohamed's version

### 4.1 Cannot be dropped into the current project (blocker)
Section 2.1: UHT fails on `E_RideEndReason`, and six shared files would lose B01, B02, B08, B09 and B10 code. The R07 parts of those files would have to be merged by hand.

### 4.2 No player-facing way to start a climb (functional gap)
`requestBeginClimb` is called only from the dev command `Awaken.Character.Climb`. `AClimbPointActor` does not implement the interaction interface, and nothing uses `T_Interaction_Climb`. In play, a ladder cannot be climbed.

The guide 9.2 says: "The Interaction.Climb interactable of Doc B18 calls canBeginClimb to show the prompt. On E the owner calls requestBeginClimb". Ours does this, through B18 and a client RPC into the owner's move (`handleClimbPress`).

### 4.3 A disconnect mid-climb leaves the player on the route (guide 9.5)
Nothing ever ends a climb with `E_ClimbEndReason::Disconnected`. `EndPlay` only clears the occupant, and `AwakenGameMode` was not edited for it. The guide's table says Disconnected comes "from Session.PlayerLeft … on the host" and places the player "at the bottom of the route".

### 4.4 `getSaveLocation()` is never called (guide 9.6)
The function exists, but the save participant (B06) was not edited, so a climber is saved mid-air. Ours patches `GameFlowPositionSaveParticipant.cpp`.

### 4.5 The host trusts the client's sprint flag outright (authority hole, minor)
On the host, `isSprintActive()` returns the client's `FLAG_Custom_0` for a remote player and never checks the host's `Action.Sprint` tag. A modified client could get sprint speed without running `GA_Sprint`, and so without its stamina cost or blocking rules. This matters little in a co-op game, but the fix is cheap: accept the flag only while the host's tag is present, or was present within a short window.

### 4.6 Smaller points
- **Test bug:** `NumEnums()` includes `_MAX` (2.3).
- **Deprecated property:** 3 uses of `CrouchedHalfHeight`; use the setter and getter.
- **No `IsInWater()` override.** His water bodies are not engine water volumes, so engine helpers that ask `IsInWater()` (for example, landing straight into swimming) do not see the water. His own check inside the move corrects this one move later, so the effect is small. Ours overrides it.
- **Two threshold scales.** The current threshold falls back to Weather's `getStrongCurrentThreshold()` only when the tuning value is 0. If a designer fills `strongCurrentThreshold` on the other scale, the struggle never or always triggers. One source should own it.
- **Rope ride.** It is literal to the guide (its own replicated state), but B09 now owns the ride through `IBPI_RideMovement`. On the current tree it would be a second owner, and nothing calls `beginRopeRide`.
- **No content, no config.** `DA_MovementTuning` starts at 0 everywhere, and the Asset Manager types must be added by hand (his notes list the steps).

---

## 5. Where Mohamed's version is better than ours (worth porting)

These are real weaknesses in **our** commit `f98b805`, found by comparing.

### 5.1 Our strong-current strength is wrong (defect in ours)
Our report (deviation 8) says Doc B14's `getRiverStrength(BodyId)` "does not exist in the project". **It does:** `UWeatherSubsystem::getRiverStrength(const FGuid&)` is at `WeatherSubsystem.cpp:163`, and `getStrongCurrentThreshold()` is at line 184. Both were already there at `be670e6`.

So `AwakenMovementComponent.cpp:887` invents a second scale: `lastFlow.Size() / currentFullStrength`, with 300 in content. That scale ignores the weather's per-body river strength. Mohamed reads `weather->getRiverStrength(body->bodyId)` against Weather's threshold, which is what the guide meant.

**Fix:** use the Weather API, and remove `currentFullStrength` from `DA_MovementTuning`.

### 5.2 Sprint has no prediction fallback in ours
The guide (Step 6, "Done when") says to measure the correction count for sprint and, if it is high, use a compressed flag. We never measured it (the network checks are still open), and we have no flag. So the host applies sprint speed a round trip after the owner, which is the classic cause of corrections when a sprint starts.

Mohamed ships the flag (`GetCompressedFlags` / `UpdateFromCompressedFlags`, `FLAG_Custom_0`) and replays it from the saved move. Port it with the authority check from 4.5.

### 5.3 Our squeeze is fragile; his uses the engine's crouch
Ours enters a custom mode and calls `SetCapsuleSize` directly (`AwakenMovementComponent.cpp:942–974`). This has two problems:
- **The capsule is not part of the saved move.** If a host correction takes the owner out of Squeeze, `OnMovementModeChanged` does not restore it, and the capsule stays small.
- **`physSqueeze` sets only horizontal velocity.** There is no gravity or floor finding, so a squeezer floats off ledges and does not follow slopes or steps.

Mohamed runs Squeeze inside Walking. The engine's crouch uses the squeezed half height, so the engine owns the resize, prediction, floor finding and the stand-up check. He documents this deviation from the guide's custom mode in his file header. His approach is the better engineering.

### 5.4 Replay of a climb begin (plausible snap in ours)
On the owning client, a correction replays the unacknowledged moves. Our `PrepMoveFor` puts the Begin request back and calls `beginClimbNow`, which calls `canBeginClimb`. By then the climb point's replicated `occupant` can already be **this** character, so the gate answers `InUse` and the replay does not enter the climb. The owner then disagrees with the host until the next correction: a snap under a bad network, which is test 9, not yet run.

Mohamed skips the occupied check while replaying (`!isReplayingMoves`) and keeps refusal messages out of replays. A simpler fix for ours: count the piece as free when its occupant is this character.

### 5.5 The host does not range-check an in-move climb request in ours
Our host validates B18's press (range and line of sight). But the request that later arrives inside the move is checked only by `canBeginClimb`, which has no distance test. A modified client could send a request for any climbable on the map.

Mohamed's `canBeginClimb` also refuses beyond `climbReachDistance` (distance to the route segment). This is cheap and worth adding.

### 5.6 Style (no action needed)
His split of the movement component into six topic files (core, Prediction, Water, Fall, Climb, Modes) is easier to read than our single 1,237-line file. His tier-1 tests also cover more edge cases (11 cases against our 3 math tests). Neither is a defect in ours.

---

## 6. Recommended next step

> **Done 2026-12-01:** items 1–5 below are in our code. Build: clean. Tests: 92/92 across 9 groups. Details: section 10 of `DocR07_CharacterAnimation_Framework_Implementation_Report.md`.

One follow-up on `yasir` that changes **our** code only. Mohamed's zip is not applied.

1. Strong current: read `UWeatherSubsystem::getRiverStrength` and `getStrongCurrentThreshold`; delete `currentFullStrength` (5.1).
2. Sprint: the compressed flag, replayed from the saved move, honoured on the host only while its own Sprint tag is present or was present recently (5.2, 4.5).
3. Squeeze: move it to the engine's crouch with the squeezed half height through `SetCrouchedHalfHeight` (5.3).
4. Climb: count the piece as free when its occupant is this character (replay); add a host reach check on the in-move request (5.4, 5.5).
5. Re-run `Awaken.Character` plus the affected groups, and update the R07 report (deviation 8 is wrong).

Tell Mohamed:
- His version was built on `be670e6`, so it predates B01, B02, B08, B09 and B10.
- The two compile fixes and the test fix.
- The missing climb input path, disconnect handling and save hook.
- That the five points in section 5 are being taken into ours.

---

## 7. Evidence

- Base match: his unchanged lines differ from `be670e6` only in his own R07 edits; they differ from `f98b805^` by B01, B02, B08, B09 and B10 code.
- Build logs (scratch, not in the project): `build_moh.log` (current tree: UHT clash), `build_moh3.log` (his base: errors), `build_moh4.log` (his base plus 2 fixes: Succeeded).
- Test log: `Awaken.CharacterAnimation` gave 10 Success and 1 Fail (`state 11 has a tag`, `CharacterAnimationSpec.cpp:106`).
- Engine and project APIs checked: `CharacterMovementComponent.h` (`SetNetworkMoveDataContainer`, `ServerMove_PerformMovement`, `ClientUpdatePositionAfterServerUpdate`, `bIgnoreClientMovementErrorChecksAndCorrection`), `WeatherSubsystem.cpp:163,184`, `E_ItemTransportFramework.h:29`.
