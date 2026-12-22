# R06 Progression: documentation corrections (2026-12-22)

Branch `yasir`. Follows the documentation review and the load fix of the same day (`DocB06_R06_MissingProgressionRecord_Fix_Report.md`). No code or asset was changed. No Difficulty (B13) work.

## 1. R06 guide

| Place | Was | Now |
|---|---|---|
| Whole guide | table named `DA_StoryChain` | `DT_StoryChain`, the real asset. The old name stays only where the text says that R06, R11 and B15 still use it |
| Steps 5.2 and 8.3, decision 18, open items 7 and 9 | the two Difficulty reads are stubs | real reads of the difficulty profile, printed as built |
| Steps 8.1 and 8.4, open items 6 and 11 | the seeding calls are open | built in Game Flow. Only Start Again has no caller; it was removed from the UI |
| Step 11.1 | temporary GameMode block, eight components, save participant missing | the real `StartPlay`, fifteen components, participant in place |
| Header listing (4.1), Step 5.1 | `isGrantableTag` private and `const` | public and `static`, as in the source |
| Dependency table | Equipment calls `isUnlocked` | Building and Crafting do; no Equipment code does |

A fifth amendment note at the top of the guide lists these changes.

## 2. Docs hub (`empty_project/`, not in git)

| Page | Change |
|---|---|
| Progression, Framework Overview | Equipment no longer named as a caller; how Climbing really works; what already uses Progression; the case of a file with no record |
| Progression, Framework Architecture and How To Implement | `seedNewWorld` row; the note on the table name |
| Progression, notes | guide copy replaced; `TODO_README.md` checked box by box against the code |
| Game Flow, C++ tab | `GameFlowSubsystem.h`, `GameFlowSubsystem.cpp` and `GameFlowDevCommands.cpp` regenerated. The last one was already out of date before the fix |
| Game Flow, test download | replaced with the current test file |

Some Overview sentences were the owner's approved wording. Only the parts that were factually wrong were changed.

**Files to send to Mohamed** (under `empty_project/frameworks/`):

- `ProgressionFramework/preview.html`
- `ProgressionFramework/notes/Progression_Framework_Implementation_Guide.md` and `.md.js`
- `ProgressionFramework/notes/TODO_README.md` and `.md.js`
- `GameFlowSaveSlotFramework/cpp/game-flow.cpp-files.js`
- `GameFlowSaveSlotFramework/downloads/GameFlowFrameworkTests.cpp` and `.cpp.js`

## 3. Checks

| Check | Result |
|---|---|
| R06 guide C++ lines against the source | all match, except the short usage examples that are not project code |
| Hub listings against the source, both pages | 28 of 28 match |
| `check_project.py` | 0 errors, 0 warnings |
| Pages opened in a browser | the new Overview text, the updated TODO and the new Game Flow listing show; no console errors |
| Full editor build, editor closed | succeeded, no warnings |
| Tests on that build, new headless process | Progression 6/6, Save 14/14, Game Flow 3/6 |

The three Game Flow failures (`MissingProgressionRecord`, `PositionRoundTrip`, `SafeSpotWorld`) have no failed check. They are marked failed by logged errors from missing content. For `MissingProgressionRecord` it is the Difficulty `ensure`, which fires once per process and hits the first test that starts a game instance.

## 4. Files in git

| File | Change |
|---|---|
| `Implementation Guide/Progression_R06_StepByStepImplementationGuide_TheAwaken.md` | modified |
| `Implementation Guide/Reports/DocB06_R06_MissingProgressionRecord_Fix_Report.md` | modified: full build and hub refresh done |
| `Implementation Guide/IMPLEMENTATION_STATUS.md` | modified: one entry |
| `Implementation Guide/Reports/DocR06_Progression_Documentation_Corrections_Report.md` | created |

Deleted: none.

## 5. Open

- Decided later the same day: Equipment does not check unlocks. A found item can be used before its blueprint is unlocked, but not crafted.
- Decided later the same day: Discovery unlocks show no "New Blueprint Learned" notice (`LocalUIManager.cpp`, R06 open item 16, B17 guide). The unlock sound still plays for them.
- The R06, R11 and B15 specs still say `DA_StoryChain`.
- "How to Extend" on the Progression page is empty; it waits for the owner's text.
- The load fix has not been tried in play with a real old save.
