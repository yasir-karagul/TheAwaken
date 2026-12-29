# B18 Interaction Core: frontend (editor) phase (2026-12-24)

Guide: `InteractionCore_B18_StepByStepImplementationGuide_TheAwaken.md`. Frontend phase only: the editor and content steps (1, 4, 5, 11 "Text", 12) and the 25 cases of Step 12. The C++ was built earlier. No gameplay code changed.

## 1. Files changed

| File | Change |
|---|---|
| `Content/Awaken/Input/IMC_Gameplay.uasset` (B17 / R04) | `IA_Chat` mapped to **Enter** (the key of Doc B17 Step 5.2). The other mappings are unchanged |
| `Content/LocalizationAndMedia/Localization/Data/DT_ReasonText.uasset` (R10) | 11 rows, one per `Interaction.FailReason.*` tag (section 3) |
| `Content/LocalizationAndMedia/Localization/StringTables/ST_Reasons.uasset` (R10) | 10 texts (`Reason.Interaction.BagFull` was already there) |
| `Source/TheAwaken/Private/CoopTests/InteractionCoopTests.cpp` | new, editor-only test: the 25 cases with a host and two guests |
| `Source/TheAwaken/Private/CoopTests/CoopTestInteractables.h`, `.cpp` | new, test only: a hold object whose tag and lock policy the test chooses, and an ear that records noise calls |
| `Implementation Guide/IMPLEMENTATION_STATUS.md` | log line for this pass |

## 2. Editor steps

| Guide step | What the guide asks | Found | State |
|---|---|---|---|
| 1, 4.1 | `IA_Interact`, Digital, on **E** in the gameplay context | as asked | in place |
| 4.2 | `IA_OpenMap` (M) and `IA_Chat`, with their mappings | `IA_OpenMap` on M. `IA_Chat` existed with **no mapping** | fixed: Enter |
| 4.3 | `IA_Interact` in no Menu, Dialogue, Scene or Loading context | only `IMC_Gameplay` uses it. Those contexts do not exist yet (B17) | in place |
| 4 | The context in `defaultMappings` of the controller Blueprint | `BP_AwakenPlayerController` has `IMC_Gameplay` | in place |
| 5 | `DA_InteractionSettings`, obvious test values, `interactAction` set | range 300, sweep 20, focus 0.1 s, slack 50, reason line 2 s, lock watch 0.25 s, action `IA_Interact` | in place, **test values** |
| 5 | `allowedWhileCarrying` | Door, Placeable, Rope, Deposit, Machine | in place |
| 5 | Interaction trace channel, solids Block | `ECC_GameTraceChannel1`, default Block | in place |
| 11 | One `DT_ReasonText` row per `Interaction.FailReason.*` tag | **none of the 11** was there: players would have seen `[Interaction.FailReason...]` | fixed |
| 12 | A test map with the three test actors | `TestMap_Interaction`: `TestPress` (front, behind a wall, far, broken), `TestHold`, `TestShared` | in place |

The guide asks to label the settings asset "TEST ONLY". The code loads it by its exact name, so it was not renamed; the header says it.

## 3. Reason texts

Row names are `Interaction<Reason>`, keys `Reason.Interaction.<Reason>` (R10 10.3, 10.5).

| Reason | Text | Source |
|---|---|---|
| BagFull | Your bag cannot hold any more of this. | R10 10.4, already there |
| HostOnly | Only the host can talk to this person. | R11 guide |
| Busy | This person is busy. | R11 guide |
| Cooldown | Wait a moment before talking again. | R11 guide |
| EnemyAware | You cannot do that while enemies are nearby. | **PROPOSED**. R11 suggests "You cannot talk while an enemy is hunting you.", but the Save gate (R13) and the sleep gate (R12) use the same tag |
| OutOfRange | That is too far away. | **PROPOSED** |
| NoLineOfSight | Something is in the way. | **PROPOSED** |
| InUse | Someone is already using this. | **PROPOSED** |
| NotAllowedInState | You cannot do that right now. | **PROPOSED** |
| HandsFull | Your hands are full. | **PROPOSED** |
| Bagless | You need a bag to use this. | **PROPOSED** |

## 4. The 25 cases

Automated, on the real `TestMap_Interaction`, listen server with two guests, `IMC_Gameplay` and `DA_InteractionSettings` from the project. Where a case is about the key, E goes through the guest's own player controller. A forged request is sent from the guest's client past its focus.

| Test | Cases | Result |
|---|---|---|
| `Awaken.Coop.Interaction.Focus` | 1, 2, 3, 4, 5, 6, 16, 21, 22, 23, and that all 11 reasons have a text | pass |
| `Awaken.Coop.Interaction.Holds` | 7, 8, 9, 10, 11, 17, 18, 19, 20, 24, 25 | pass |
| `Awaken.Coop.Interaction.Locks` | 12, 13, 14, 15 | pass |

Notes:

- **10, 11, 25** (the guide's "run first"): the hit is placed in the exact completion frame, before or after that frame's timers. A probe timer started with the hold confirms on which side it landed.
- **5, 6, 14, 18**: the state is set with the real tags (`Player.State.Incapacitated`, `Carry.State.Active`) on the host, not by being shot or picking up a log. Case 11 uses a real drop to 0 HP.
- **14**: Downed frees the lock in the same call. A closed connection cancels the hold with `Disconnected`.
- **15**: freed after 0.25 s, the value of `lockWatchInterval`.
- **17, 24**: done by removing `IMC_Gameplay` from the guest and by calling the scene lock. The real bag screen and a real scene were **not** used: `DA_UIConfig` and its contexts (B17) and `IMC_SceneBlock` (R17) do not exist yet.
- **23**: the refusal reaches the guest and asks for the reason line. Drawing it for `reasonLineSeconds` is B17's.

The first run of Focus failed on the test's own setup (a guest was sent to a spot beside the player start, where another player pushed it away). The test now moves the others aside first. No game fault was found.

## 5. Build and other tests

- Editor Development build: succeeded.
- `Awaken.Interaction` and `Awaken.InteractionExtension` 9/9, `Awaken.UI` 6/6, `Awaken.Coop.Framework.Session` 1/1, `Awaken.Localization` 2/2 (run after the content change, before the new test was built).
- Unreal data validation: 5 of 5 valid, no warnings (`DA_InteractionSettings`, `IMC_Gameplay`, `ST_Reasons`, `DT_ReasonText`, `DA_LocalizationSettings`).

## 6. Open

- **Designer:** the seven PROPOSED texts of section 3; the real numbers in `DA_InteractionSettings`.
- **B17 (UI, HUD & Settings):** the prompt widget and the reason line on screen; `DA_UIConfig` with a context per input mode, then cases 17 and 24 once more with the real bag screen.
- **R17:** `IMC_SceneBlock`, then case 17 with a real scene.
- **B11:** the three test actors (`Testing/TestInteractables`) are to be deleted once real doors and stations exist. `InteractionCoopTests.cpp` uses them, so it must move to the real objects at the same time.
- The spec amendments of the guide's "Open points" (B18, B11, Index) are not part of this pass.

## 7. Second check, in the open editor (2026-12-24)

Asked for by the owner before the documentation. Every item the guide names was looked up again, in the source and in the running editor.

**Present:** all 17 files of Step 1, the functions of the Appendix and the interface functions of Step 3; 38 of 38 tags the guide names; the component `Interaction` on `BP_AwakenCharacter`; the three Input Actions and their keys; `DA_InteractionSettings`; the 11 reason rows with their texts; `TestMap_Interaction` with its six test actors, the wall and the lock components. In a play session on that map the front object takes the focus.

**Missing or not usable:**

| Guide | Found | Owner |
|---|---|---|
| Step 3 and 12, "First real customer": the Save Point | `ASavePoint` is wired in code (Hold, Exclusive, `Interaction.Save`), but **a player cannot use one**. `DA_Piece_SavePoint` spawns the plain C++ class as its companion. That class has only the lock component: no root, no mesh, no collision, so the focus sweep cannot hit it and it has no position of its own. The visible mesh belongs to the building piece, which is not an interactable. The Blueprint subclass the Save guide mentions does not exist | R13 / B01 |
| Before you start, Step 5: the camera's aim | `BP_AwakenCharacter` has no first-person camera component (the log asks for `BPC_FirstPersonCameraComponent`). Interaction falls back to the controller's view point, so it works | B04 |
| Step 4: E, M and chat are "rebindable" | the three Input Actions have no player-mappable key settings, so no Settings page can list them yet (B17 Step 13.9) | B17 |

**The guide is behind the code** (the code is right): the stub table of "Before you start" and several "Still open" rows. The aim comes from the camera component when there is one, scenes lock the player through R17's messages, noise goes through Combat's hearing seam to B12, press-once is read from the settings, and `Session.PlayerLeft` frees the locks.
