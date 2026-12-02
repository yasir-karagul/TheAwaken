# Implementation Report — Doc R16 NPC Framework

**Guide:** `Implementation Guide/TheAwaken_DocR16_StepByStep_Implementation_Guide.md` (Steps 1–11, sections 5–8)
**Date:** 2026-12-02 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The NPC framework is built in the existing `NPCFramework` folder. The six empty placeholders are filled, and the rest is created beside them. About 1,500 lines. R16 is a thin layer on B12: behavior stays B12's, content R11's, sound R09's and spawning R14's.

- **`ANPC_Base` : `ABaseAICharacter`, `IBPI_Interactable`, `IBPI_DialogueNpc`, `IBPI_LookTargetSource` (Steps 3–7, 9).**
  - Its id is B12's `npcId`.
  - `dialogueTree` and `displayNameKey` are class defaults on one Blueprint per NPC, so the copies R14 spawns keep them (problem 28).
  - The host keeps the tree loaded (R11 G12).
  - **Talk:** the nine B18 functions, including `Interaction.Talk`. `canInteract` refuses with `Busy` while a scene holds the NPC; on a client it reads B12's replicated `AI.State.Suspended` and `talkingPawn`, so a guest sees no prompt. It then asks R11's `canStartDialogue`.
  - **The talk lock** is host only. `talkingPawn` replicates for barks and facing. A scene-held NPC refuses `tryTakeTalkLock` too, so a scripted start cannot take it.
  - **Scene hand-off:** host listeners on `Cinematic.SceneStarted` / `SceneEnded`. Records are matched by scene tag and player, and the first one ends an open conversation with `SceneTookNPC`. B12 counts the holds through `suspendForScene` / `resumeAfterScene`.
  - **Death and removal:** `onDeathConfirmed` (now called first by B12's `handleDeath`) and `EndPlay` (Destroyed / RemovedFromWorld, before `Super`) end the conversation with `NPCDied`, so R11's F4 warning never fires.
  - **Story-only NPCs on Peaceful:** an NPC whose tree is `HostOnly` removes itself through `shouldExistInWorld` when quests are off. R14's Peaceful start asks `ANPC_Base::shouldClassExist` for each roster class.
- **Barks (Step 8).**
  - `UNPCAmbientVoiceComponent`: on every machine, local, one timer and no tick.
  - It checks eligibility first: a voice tag, alive, not hidden, not talking, not Suspended, not Fleeing / Warning / Defending / Retreating / Hiding, and the local player within `barkEligibilityRadius` (inclusive).
  - Then `UNPCBarkSubsystem` applies the shared gate (2 s within 20 m, `UNPCSettings`) and the per-area limit (2 playing within 20 m, R09's `UDA_AudioTuning`).
  - Then `UAudioSubsystem::playVoice(..., Ambient)`. A refusal from Audio is `NoValidVoiceLine`.
  - Gating is logged at Verbose. The timer stops when the NPC dies.
- **Settings:** `UNPCSettings` (Project Settings → Game → Awaken NPC): `gateSeconds`, `gateRadiusCm`, `barkRetrySeconds`, `faceTalker`, `talkPromptVerbKey`.
- **Dev tools and tests (section 8):** 7 `Awaken.NPC.*` commands, the `Awaken.Debug.NPC` view, R16's lines in B12's Streaming and Navigation views, and the `Awaken.NPC` spec (8 tests).

| Result | State |
| --- | --- |
| Editor Development build | Clean, **0 warnings** (first build: two ambiguous `getNpcId` calls, section 6) |
| `Awaken.NPC` automation | **8 / 8** |
| Regression groups (each in its own process, logged foreign errors suppressed) | AI 13/13, Spawn 9/9, Dialogue 6/6, Interaction 9/9, InteractionExtension 2/2, Character 8/8, Combat 4/4, Save 8/8, GameFlow 5/5, Checkpoint 16/16, Time 3/3, Carry 10/10, Harvest 12/12, Cosmetic 2/2. Cinematic 4/5: `HostRecord` (test scene tag missing, already listed as failing in IMPLEMENTATION_STATUS). Audio 9/11: `Mix.Engine` and `Settings.Volumes` assert "the engine knows the sound class", which needs an audio device these headless runs do not have; R16 only added two data fields to `UDA_AudioTuning`. Not re-run on the pre-R16 build to confirm |
| `TODO_R16` / `PLACEHOLDER: R16` in Source/ | none left |
| Guide test 7 (listen server + client) and section 8.5 two-player check | Not done |

---

## 2. Files created / filled (R16 framework)

### Public — `Source/TheAwaken/Public/NPCFramework/`

| File | What it is |
| --- | --- |
| `NPC_Base.h` | (was empty) `ANPC_Base` |
| `NPCAmbientVoiceComponent.h` | (was empty) `UNPCAmbientVoiceComponent` |
| `02Tags/T_NPCFramework.h` | (was empty) NPC.FailReason.NotEligibleToSpeak, AmbientVoiceGated, NoValidVoiceLine, AreaLimitReached (PROPOSED) |
| `01Structs/S_NPCFramework.h` | new: FS_BarkRecord, FS_SceneControlRecord |
| `NPCBarkSubsystem.h` | new: the gate and the area limit (world subsystem, every machine) |
| `UNPCSettings.h`, `NPCLog.h` | new: settings; `LogAwakenNPC` / `NPC_LOG` |

### Private — `Source/TheAwaken/Private/NPCFramework/`

| File | What it is |
| --- | --- |
| `NPC_Base.cpp`, `NPCAmbientVoiceComponent.cpp`, `02Tags/T_NPCFramework.cpp` | (were empty) |
| `NPCBarkSubsystem.cpp`, `UNPCSettings.cpp`, `NPCLog.cpp` | new |
| `NPCCheatCommands.cpp` | new: Awaken.NPC.State, Bark, BarkStorm, TakeScene, ReleaseScene, Kill, Validate (file-named namespace) |
| `NPCDebugDraw.cpp` | new: `Awaken.Debug.NPC`, plus R16's lines in `Awaken.Debug.Streaming` and `Awaken.Debug.Navigation` |
| `Tests/NPCFrameworkTests.cpp` | new: `Awaken.NPC` spec |

---

## 3. Files changed outside R16 (Step 11)

| File | Owner | Change |
| --- | --- | --- |
| `Public/InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h`, `Private/.../T_InteractionFrameworkExtension.cpp` | B11 | `Interaction.Talk` beside `Interaction.WorldObject` (problem 6, closes Q8) |
| `Public/AINPCFramework/BaseAICharacter.h`, `Private/.../BaseAICharacter.cpp` | B12 | `handleDeath` calls `onDeathConfirmed` first (the hook existed but was never called); new `hasStateTag` (any machine) and `ownsSceneHandOff` hook |
| `Private/AINPCFramework/GoalComponent.cpp` | B12 | the Cinematic listener returns early when the owner `ownsSceneHandOff` (an ANPC_Base); its TEMPORARY label replaced (problem 30) |
| `Public/AudioFramework/DA_AudioTuning.h` | R09 | `barkAreaRadiusCm` 2000, `maxBarksInArea` 2 (problem 16, grey-box) |
| `Public/CharacterAnimationFramework/03Interfaces/BPI_LookTargetSource.h` | R07 | new: `getLookTarget()` (problem 19) |
| `Public/CharacterAnimationFramework/AwakenAnimInstance.h`, `Private/.../AwakenAnimInstance.cpp` | R07 | `lookTargetYaw`, `lookTargetPitch`, `lookTargetAlpha` from the owner's look target, yaw clamped to `lookTargetYawLimitDegrees` (70, class default), blended by `lookTargetBlendSpeed` |
| `Private/DialogueFramework/DevTools/DialogueDevCommands.cpp` | R11 | `Awaken.Dialogue.Start` iterates every actor that implements `UBPI_DialogueNpc` |
| `Public/DialogueFramework/Testing/DialogueTestNpc.h`, `Private/DialogueFramework/Testing/DialogueTestNpc.cpp` | R11 | **deleted** (TEMPORARY stand-in; no content referenced it) |
| `Public/DialogueFramework/03Interfaces/BPI_DialogueNpc.h` | R11 | comment: "Implemented by ANPC_Base (Doc R16)" |
| `Public/CombatFramework/01Structs/S_CombatFramework.h` | R03 | comment: the NPC id is `ABaseAICharacter::npcId` |
| `Private/SpawnFramework/SpawnSubsystemFriendly.cpp` | R14 | the Peaceful start skips story-only roster classes (`ANPC_Base::shouldClassExist`) |
| `Config/DefaultGameplayTags.ini` | shared | `Audio.Voice.Bark.Survivor` |

GameFlow restore row 10 already named B12's `AI.NPCs` with no `TODO_R16`, so it needed no change. R16 saves nothing. Mohamed's frameworks touched: B11's tag file, R09's tuning, R07's anim instance, R11's dev command and stand-in, and the R03 comment. All changes are additive and final; each owner's test group is listed in section 1.

---

## 4. Content created (`/Game/Awaken/NPC`, headless `-run=pythonscript`)

| Asset | Notes |
| --- | --- |
| `Dialogue/DA_Dialogue_NPCTest` | tree `NPCTest`, Anyone, two nodes (Hello → Bye) |
| `Dialogue/DA_Dialogue_NPCTestStory` | tree `NPCTestStory`, HostOnly |
| `BP_NPC_Test` | ANPC_Base child: tree NPCTest, name key `NPC.Name.Test`, profile DA_NPC_Survivor |
| `BP_NPC_TestStory` | ANPC_Base child: the HostOnly tree, name key `NPC.Name.TestStory` |
| `/Game/Awaken/AI/Profiles/DA_NPC_Survivor` (B12 content) | `ambientVoiceTag` = `Audio.Voice.Bark.Survivor` |

No mesh, no voice pool and no TestMap_AI scene yet (section 7).

---

## 5. Deviations from the guide

1. **Death hook signature:** B12 already declared `onDeathConfirmed(AActor* instigator)`, so R16 overrides that signature. The hook was never called, so B12's `handleDeath` now calls it right after setting its death flag.
2. **Scene listener ownership:** instead of R16 code in B12's `UGoalComponent` (a cast to `ANPC_Base`), B12 gets a virtual `ownsSceneHandOff()` that ANPC_Base answers true. B12 keeps no dependency on R16.
3. **`talkingPawn`** is a replicated `TObjectPtr<APawn>` (the guide's own fallback for the weak-pointer verify note).
4. **`questsEnabled` with no profile:** Mohamed's difficulty profile assets are missing, so when `getProfile()` is null, quests count as off on Peaceful and on for every other difficulty.
5. **Look target:** R07's AnimInstance exposes the yaw, pitch and alpha. The aim-offset node in the animation Blueprint is content and is not authored. The designer decision (head and upper body only) is open (guide 7.2).
6. **Test 8** loads the content Blueprints. A native class does not copy runtime changes to its default object into a spawn, so only a Blueprint class can test problem 28.
7. **`UNPCSettings`** has no `DefaultGame.ini` section: every field uses its code default.

---

## 6. Build / test log

- Build 1: `getNpcId` was ambiguous on `ANPC_Base` (B12's accessor and the interface's generated function share the name). The two callers now read `npcId` → fixed.
- Build 2 onwards: clean, 0 warnings.
- `Awaken.NPC` first run 7/8: test 8 changed the native default object (see deviation 6). Rewritten on BP_NPC_Test / BP_NPC_TestStory → 8/8.
- Test 4 runs a real R11 conversation (a controller with `UDialogueComponent`, `AAwakenPlayerState`, a pawn): Talk opens it, a second player is refused with Busy, and the NPC's death ends it and frees the lock. Test 4b: a scene listing the NPC ends the conversation.
- The content run exits 1 only because of the pre-existing GameFeatureData asset-manager errors.

---

## 7. Open / handoffs

- **Two-player:** guide test 7 and the section 8.5 listen-server check are not done.
- **Content:** BP_NPC_Test has no mesh. There is no `Audio.Voice.*` sound pool, so every bark ends in `NoValidVoiceLine`. A `TestMap_AI` with a placed NPC and a scene tagged on it, and an aim offset in the animation Blueprint fed by `lookTargetYaw` / `lookTargetPitch` / `lookTargetAlpha`, are still to make.
- **B12 StateTrees:** an NPC still runs no tree (the "no behaviorStateTree" error), as in the B12 report.
- **B13 / Mohamed:** the difficulty profile assets (deviation 4).
- **R11:** choice effects that call B12's `requestOrder` / `requestWeaponPriority` (problem 25).
- **Ripple edits and Index entries (guide 7.1, 7.3)** go to the owning documents; the Tag Registry should drop `NPC.Behavior.*` and add `Interaction.Talk` and `NPC.FailReason.AreaLimitReached`.
- **Designer decisions (guide 7.2):** facing (head and upper body), the bark area size (20 m, 2 barks), and removing story-only NPCs on Peaceful. All stay at the guide's defaults.

## 8. Imported FAB assets

None.
