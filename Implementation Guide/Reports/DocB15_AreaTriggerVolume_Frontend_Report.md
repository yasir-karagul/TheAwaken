# B15 Area Trigger Volume: frontend (editor) phase (2026-12-25)

Guide: `AreaTriggerVolume_B15_StepByStepImplementationGuide_TheAwaken.md`. Frontend phase only: the editor steps (1 and 11) and the testing checklist. The C++ of Steps 2 to 10 and the optional Step 13 was already built and matches the guide. **No gameplay code changed.**

## 1. Files changed

| File | Change |
|---|---|
| `Config/DefaultGameplayTags.ini` | new tag `Progression.Discovery.Location.TestCave` (Step 1, test content) |
| `Content/Awaken/Tests/TestMap_AreaTrigger.umap` | new test map with five volumes |
| `Content/Awaken/Tests/TestMap_AreaTrigger_Streamed.umap` | new, one volume; it streams into the map above |
| `Source/TheAwaken/Private/AreaTriggerVolumeFramework/Tests/AreaTriggerVolumeTests.cpp` | new, editor-only tests: Data Validation, copy and paste |
| `Source/TheAwaken/Private/CoopTests/AreaTriggerCoopTests.cpp` | new, editor-only tests: the play checks |
| `Source/TheAwaken/Private/CoopTests/CoopTestHarness.h`, `.cpp` | test only: a standalone session, a guest who joins late, the first level's GameMode |
| `Source/TheAwaken/Private/CoopTests/InteractionCoopTests.cpp` | test only: a constant renamed (section 5) |
| `Implementation Guide/IMPLEMENTATION_STATUS.md` | log line for this pass |

## 2. Editor steps

| Guide step | What the guide asks | Found | State |
|---|---|---|---|
| 1 | Tags `Progression.Story.Part1`, `Part2` | there, and `Part3` | in place |
| 1 | Tag `Progression.Discovery.Location.TestCave` | missing | added |
| 1 | `DT_StoryChain`: Part1 with no prerequisite, Part2 after Part1; assigned in the GameState Blueprint | as asked. Part3 needs Part2 and day 1, and is the last part | in place |
| 9 | One check after a player is restored | `AAwakenGameMode::beginPlayerRestore`, after step P6. This is the final place Doc B15 3.4 names, not the temporary one | in place |
| 10 | The recovery hook | `AAwakenPlayerState::handleLifeStateChanged`, called by B02's life component | in place |
| 11 | Place a volume, set its fields, validate the map, play | no volume existed anywhere | done, `TestMap_AreaTrigger` |

**The test map.** The PlayerStart is in the middle. Each volume has a pad and a sign.

| Volume | Kind | Grants | Needs | For |
|---|---|---|---|---|
| `AT_Start_Discovery_StoneWall` | Discovery | `Progression.Blueprint.Building.StoneWall` | nothing | a PlayerStart inside a volume |
| `AT_Discovery_TestCave` | Discovery | `Progression.Discovery.Location.TestCave` | nothing | the guide's cave |
| `AT_Story_Part1` | Story | `Progression.Story.Part1` | nothing | the first part |
| `AT_Story_Part2` | Story | `Progression.Story.Part2` | Part1 | the guide's Part 2 |
| `AT_Story_Part3` | Story | `Progression.Story.Part3` | Part2 (and day 1, from the table) | the day gate, Step 13 |
| `AT_Streamed_Discovery_StoneSpear` | Discovery | `Progression.Recipe.StoneSpear` | nothing | a volume that streams in. A Level Streaming Volume on its pad loads it |

StoneWall and StoneSpear are existing tags, used so that no more test tags are needed. On this map StoneWall is therefore unlocked from the start.

## 3. The testing checklist

| Guide check | How | Result |
|---|---|---|
| Data Validation passes a correct volume and fails the seven mistakes | `Awaken.AreaTrigger.Validation`; also Unreal's own validation on the map: 3 of 3 assets valid, and invalid with the right message when Part 1 was removed from the Part 2 volume (in memory only) | pass |
| Copy and paste gives a new triggerId | `Awaken.AreaTrigger.CopyPaste`, paste and duplicate | pass |
| Discovery: the guest walks in, granted and spent; the host gets nothing afterwards | `Awaken.Coop.AreaTrigger.Volumes` | pass |
| Part 1: a guest does nothing and one line says why | `.Volumes` | pass |
| Part 1: the host walks in and it is granted | `.LateGuest` | pass |
| Part 2 before Part 1: nothing, and no warning or error | `.Volumes` | pass |
| Standing in Part 2 when Part 1 arrives: granted without moving | `.Volumes` | pass |
| Step 13: refused as too early, sleep inside the volume, granted on the new day without leaving | `.Volumes`, with Part 3 and a real group sleep | pass |
| Save and load: still spent, nothing granted twice | `.SaveLoad`, a real slot written and read back. **Not through a Save Point actor** (section 6) | pass |
| A PlayerStart inside a volume | `.LateGuest` | pass |
| A guest whose start is inside a Discovery volume | `.LateGuest`, a guest who joins a running world | pass |
| A volume streams in around a player who stands still | `.Volumes` | pass |
| Downed inside a volume: nothing. Healthy again: it fires | `.LateGuest` | pass |
| Play Standalone: a Story volume fires for the one player | `.SaveLoad` | pass |
| The guest window: `Awaken.Trigger.List` is ignored, no volume is loaded | `.Volumes`, also after the streamed level | pass |
| Peaceful: a Story volume does nothing | **not done**: no difficulty profile exists in Content | blocked |

Notes:

- In the tests, walking uses the player's own movement and other moves are teleports. Section 7 is the same map played with the keyboard.
- The late guest uses the volume at the PlayerStart with a fresh tag, because the host has already spent it by starting there.
- `.SaveLoad` uses its own slot, `AutoTest_AreaTrigger`, and deletes it at the end.

## 4. Build and other tests

- Editor build (DebugGame configuration, with the editor open): succeeded. The normal Development build was not run; it will compile these test files the next time the editor is closed and the project is built.
- `Awaken.AreaTrigger` 2/2, `Awaken.Coop.AreaTrigger` 3/3.
- After the change to the shared test harness: `Awaken.Coop.Interaction` 3/3, `Awaken.Coop.Framework.Session` 1/1, `Awaken.Progression` 6/6.
- `Awaken.GameFlow` 3/6, the same three with and without this change (content logs only: no difficulty profiles, no survival tuning).

## 5. A build error from the Interaction Core pass, fixed

`InteractionCoopTests.cpp` (committed 2026-12-24) and `CoopTests.cpp` both defined `replicateTimeout`. Unreal compiles a changed file on its own but groups unchanged files together, so the first build after the commit would have stopped with "ambiguous symbol". The constant is now `interactionTimeout`. The new test files keep all their names inside their own namespace.

## 6. Open

- **R13 / B01:** a Save Point a player can aim at (B18 report, section 7). Then the save check once more through it.
- **B13:** the difficulty profiles, then the Peaceful check.
- **B06 / B17:** `/Game/04Maps/MainMenu` still opens with the game's own GameMode, so it starts a world instead of a menu, and New Game is refused there. It needs a GameMode based on `AAwakenMainMenuGameMode`.
- **Optional Step 12:** the scene after a grant can be built now (`UCinematicSubsystem::playScene` and `Cinematic.Source.Volume` exist). The dialogue still waits for a scripted start without an NPC (Doc R11).
- **B22:** the `Awaken.Debug.Triggers` view is not built (the guide leaves it out).
- **Content design:** the real story parts and discoveries. The map and the `TestCave` tag are test content.
- The spec amendments of the guide's "Open items for other documents" are not part of this pass.

## 7. Played in the open editor (2026-12-25)

`TestMap_AreaTrigger`, listen server, by Claude with the keyboard in the real game windows, on foot. All as the guide asks.

| Who | What | Result |
|---|---|---|
| Host | starts inside the volume at the PlayerStart | StoneWall granted |
| Host | Part 2 before Part 1; then Part 1, Part 2, Part 3 on foot | waits; granted; granted; refused, too early |
| Guest | walks through Part 2 and Part 1 | one line each: only the host counts |
| Guest | `Awaken.Trigger.List` in its console | ignored |
| Guest | walks into the cave, then onto the streamed pad | both granted, and both reached the guest |
| Host | stands in Part 2, `Awaken.Unlock.Grant Progression.Story.Part1` | Part 2 granted without moving |
| Both | evening, both asleep, the host in Part 3 | day 1, Part 3 and `Story.Complete` granted without moving |
| Host | `Awaken.Trigger.List` at the end | six volumes, all spent |

Not played by hand: save and load, Downed and Healthy (both are in the tests).

**To play with a guest in the editor.** With Play As Listen Server and two players, the guest is refused at the start (`Session.JoinFailReason.NotAccepting`) and its window shows the `MainMenu` map: no session is open yet (B20). This is not a fault of the volumes. After pressing Play:

1. In the host's console: `Awaken.Session.DevHost`, then `Awaken.Handshake.DevAdmitAll 1`.
2. In the guest's console: `open 127.0.0.1:17777`.
3. At the end, in the host's console: `Awaken.Handshake.DevAdmitAll 0`.
