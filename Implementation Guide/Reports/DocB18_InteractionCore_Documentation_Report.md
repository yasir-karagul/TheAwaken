# Doc B18 Interaction Core: documentation on the docs site

Date: 2026-12-24. No C++, asset or config file of the game was changed for the documentation.

## 1. What was written

The site is `empty_project/` (not in git). Page: `frameworks/InteractionCoreFramework/preview.html`, following `WRITING_STYLE.md` and Rules 24, 26, 32, 43, 56, 57 and 63.

| Tab | Content |
| --- | --- |
| Framework Overview | What it is, examples, the catch, what we did |
| Framework Architecture | 9 sections, chosen by the owner: What can we use?; What are we looking at?; One press, start to finish; Holding the key; Two players, one object; Who uses it; Settings; Look-up; Blueprint functions |
| How to Extend | Empty. Only the owner can supply it or drop it |
| How To Implement | 8 editor steps, one screenshot each |
| Framework Validation | The 4 test files as downloads, and 4 checks, one screenshot |
| Developer Notes | The guide under its real name, and `TODO_Readme.md` |

Also: `cpp/interaction-core.cpp-files.js` (`InteractionComponent.cpp` was out of date; 16 of 16 now match the source), the notes entries in `manifest.js`.

## 2. Screenshots

Ten, in `assets/images/interaction-core-framework/`, taken in the running editor at the owner's request. The Blueprint graph came from a temporary widget that was deleted and never saved. The editor showed that two steps were worded wrongly (where the key mappings are, how to find Default Mappings); both were corrected.

## 3. Checks

`sync_notes` in sync, `check_project` 0 errors and 0 warnings. Before the screenshots went in, every tab and section was opened at 1500, 1120 and 800 px: nothing cut off, no console error. After that, the three tabs with images were opened at 1500 px: every image loads.

## 4. Approval and what is still open

- Text and images approved by the owner on 2026-12-24. The wording is not changed from here on.
- Validation checks 3 and 4 (by hand, alone and with two players) were not walked through by hand. Their log lines come from the code and the automated tests.
- The Progression page, Framework Validation check 4, says to save at a Save Point. Players cannot use one yet (see `DocB18_InteractionCore_Frontend_Report.md`, section 7).
- The Project Guide's inputs chapter plans `03Blueprints/Inputs` and `IMC_AwakenInputMapping`. The game uses `Content/Awaken/Input` and `IMC_Gameplay`, and the new page describes those.
