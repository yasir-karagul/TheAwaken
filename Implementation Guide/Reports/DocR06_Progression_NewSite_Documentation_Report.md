# Doc R06 Progression: documentation on the new docs site

Date: 2026-12-23. No C++, asset or config file of the game was changed.

## 1. Editor steps of the guide, checked in the running editor

| Guide step | Result |
| --- | --- |
| 2, 3.4 Tags | Five roots, `UnlockGranted`, `Story.Complete`, eight `FailReason.*`, Story Part1 to Part3 and Sawmill exist |
| 3.3 `DT_StoryChain` | Part1 (no prerequisite, 0 days), Part2 (needs Part1, 0 days), Part3 (needs Part2, 1 day, last) |
| 3.4 `DA_StartingUnlocks` | Holds `Progression.Blueprint.Building.Sawmill` |
| 11.1 GameState | `GS_AwakenGameState` points at both assets; `GM_AwakenGameMode` uses it |
| 11.3 Automated tests | `Awaken.Progression` 6 of 6 pass |

Nothing in the editor part was missed. Open, because the content does not exist yet:

- The five real starting unlocks. The Save Point, campfire and shelter assets have no `requiredBlueprintTag`, so they are available from the start already. No bed asset was found.
- `DA_Piece_Sawmill` has no `requiredBlueprintTag`, so the Sawmill tag locks nothing today.
- No difficulty profile asset (tests 11, 16, 17, 20). No entry with an `unlockTag` in `DA_AbilityLoadout_Player` (test 21). `Progression.Discovery.NPC.TestSurvivor` does not exist (part of test 19).
- Not run: 5, 8, 9, 10, 13, 14, 15.

## 2. The site

- The old `empty_project/` went to the Recycle Bin. The new one was copied from Downloads (820 files).
- Carried over from the old site: seven real Progression screenshots (the new site had stubs or nothing) and three Game Flow files that were newer than the new site's (`cpp/game-flow.cpp-files.js`, `downloads/GameFlowFrameworkTests.cpp` and its twin). The `GameFlowSubsystem.cpp` listing was regenerated from source; 17 of 17 match.

## 3. Progression documentation, written again

- Follows `WRITING_STYLE.md` and Rules 24, 26, 32, 43, 57 and 63. Owner's choices: eight Architecture sections, reviewed all at once.
- Overview, Architecture (What can be unlocked; One unlock, start to finish; The story chain; New world and loading; Who uses it; Settings; Look-up; Blueprint functions), How To Implement (5 steps), Framework Validation (4 checks). How to Extend stays empty: only the owner can supply it or drop it.
- Notes: the current guide under its real name, and a new `TODO_Readme.md`.
- C++ listings: 11 of 11 match the source.

## 4. Checks

`sync_notes` in sync, `check_project` 0 errors and 0 warnings. Every tab and section opened in a browser at 1500, 1120 and 800 px: no broken image, no overflow, no console error.

## 5. Approval and what is still open

- Text approved by the owner on 2026-12-23. Its wording is not changed from here on.
- The Blueprint functions screenshot is in place (2026-12-24): `assets/images/progression-framework/blueprint-functions.png`. Taken in the editor on the owner's request, from a temporary Blueprint that was deleted afterwards.

## 6. The three Blueprint nodes and test 13 (2026-12-23)

- `isUnlocked`, `getAllUnlocked` and `grantUnlock` were already in the project (`UProgressionBlueprintLibrary`, same code as Step 10). No Blueprint used them yet.
- Added for test 13: `/Game/Progression/Test/WBP_ProgressionTest` (calls the three nodes and listens to `Progression.UnlockGranted`) and `/Game/Progression/Test/BP_ProgressionTest` (an actor that opens the widget one second after play starts). The actor is not placed in any level.
- Test tag: `Progression.Blueprint.Building.StoneWall`.

| Machine | Action | Result |
| --- | --- | --- |
| Host | Start | StoneWall locked, 1 unlocked (Sawmill) |
| Host | Grant Unlock | Success, message received, 2 unlocked |
| Host | Grant Unlock again | `AlreadyUnlocked` |
| Guest (joined after the grant) | Start | 2 unlocked, no message |
| Guest | Grant Unlock | `NotAuthority`, nothing changes |
| Host grants `Progression.Recipe.StoneSpear` | Both widgets | Message received, 3 unlocked |

- Run in PIE, listen server and one guest in one process, with the buttons pressed by script. The guest was let in with `Awaken.Handshake.DevAdmitAll 1` and `Awaken.Session.DevHost`; the switch is back to 0.
- This also shows the late-join half of test 14 in one process. The guide asks for two processes, so test 14 stays open.
