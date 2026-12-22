# B06 / R06: a loaded world with no Progression record is now seeded (2026-12-22)

Branch `yasir`. Specs: R06 guide Steps 8.1 (last row of the table) and 8.4 (row 3); B06 guide Step 9.3.

## 1. The bug

A World file can have no `Progression` record, for example one written before that framework existed. Loading such a file left the unlocked set unseeded:

1. World step 12 calls `USaveSubsystem::restoreWorldParticipant("Progression")`. With no record in the file, Save returns Ok and does not call the participant.
2. Game Flow called `seedNewWorld()` only for new worlds, so nothing seeded the set.
3. Every `grantUnlock` was refused with `Progression.FailReason.NotReady`, and the starting unlocks were missing.
4. `UProgressionSaveParticipant` does not write an unseeded set, so the next save had no record either. The world stayed broken after every save and load.

## 2. The fix

At the end of `UGameFlowSubsystem::runWorldRestoreSteps()`, after the last World step and before `onWorldRestoreFinished()` releases the players:

| State after the restore | What happens |
|---|---|
| The set is ready (the file had a record) | Nothing. The restored set is kept |
| The set is not ready | `seedNewWorld()`, a Warning in the log and the trace entry `ProgressionSeeded` |
| `seedNewWorld()` fails | Error, and the load is aborted, as for a new world |
| No Progression component on the GameState | Error, and the load continues, as before the fix |

Difficulty is restored in an earlier step, so a Peaceful world is seeded with the Peaceful rule.

**What it cannot do:** bring back unlocks. A file with no record holds none, so the world gets the starting set (on Peaceful, every blueprint, recipe and ability).

## 3. Tests

New test `Awaken.GameFlow.MissingProgressionRecord`. It runs the real restore function on a World file without, then with, a record.

| Run (open editor, Live Coding) | Result |
|---|---|
| New test, before the fix | **Fail**: not ready, starting set missing, grant refused, 0 tags instead of 2, no record for the next save |
| New test, after the fix | **Pass** |
| `Awaken.Progression` after the fix | 6/6 |
| `Awaken.Save` after the fix | 14/14 |
| `Awaken.GameFlow` after the fix | 4/6. `PositionRoundTrip` and `SafeSpotWorld` fail on logged missing content (difficulty profiles, survival tuning) with no failed check, as in earlier runs |

**Limits of these runs**

- **The new test can be marked failed in a freshly started editor.** The missing difficulty profiles raise an `ensure` (`DifficultySubsystem.cpp:111`) once per editor process, and the first test that creates a game instance gets it. It hit the "before" run, so the "after" run was free of it. The test does not hide it, because that could hide a real `ensure`. It stops when the profiles exist. Judge by the `Expected ...` lines.
- **Full build done later the same day**, with the editor closed: succeeded, no warnings. In a new headless process: Progression 6/6, Save 14/14, Game Flow 3/6. The new test was marked failed there by the `ensure` alone, with no failed check.
- **Not tried in play** with a real old save file on disk.

## 4. Files

| File | Change |
|---|---|
| `Source/TheAwaken/Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp` | modified: the fix |
| `Source/TheAwaken/Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h` | modified: one friend line, so the test can call the private function |
| `Source/TheAwaken/Private/GameFlowSaveSlotFramework/Tests/GameFlowFrameworkTests.cpp` | modified: the new test |
| `Implementation Guide/GameFlowSaveSlot_B06_StepByStepImplementationGuide_TheAwaken.md` | modified: Step 9.3 listing, header listing, Step 10 table, DT.4 table and test listing |
| `Implementation Guide/IMPLEMENTATION_STATUS.md` | modified: one entry |
| `Implementation Guide/Reports/DocB06_R06_MissingProgressionRecord_Fix_Report.md` | created: this report |

Deleted: none. No asset was changed.

## 5. Open

- A try in play with a real old save file.
- Done since: the docs hub Game Flow page shows the new code (`DocR06_Progression_Documentation_Corrections_Report.md`).
