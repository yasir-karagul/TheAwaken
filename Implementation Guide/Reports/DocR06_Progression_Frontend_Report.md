# R06 Progression: frontend (editor) phase (2026-12-20)

Guide: `Progression_R06_StepByStepImplementationGuide_TheAwaken.md`. Frontend phase only: the editor and content steps (3.3, 3.4, 11.1 points 3 and 4, 11.3) and the play checks (Dev Tools and Testing, two-player check). The C++ was built earlier (Mohamed's frameworks, integrated 2026-11-26). Done through the editor MCP on branch `yasir`.

**Files changed: none.** Every editor step was already in place. Nothing in `Content`, `Config` or `Source` was written. The only temporary changes were in editor memory and were put back (section 3).

## 1. Editor steps

| Guide step | What the guide asks | Found in the project | State |
|---|---|---|---|
| 3.3 | DataTable `DA_StoryChain`, row struct `S_StoryChainRow`, in `/Game/Progression/Data/`, rows Part1 to Part3 | `/Game/Progression/Data/DT_StoryChain`, row struct `S_StoryChainRow`. Part1: Part1, no prerequisite, 0 days, not last. Part2: Part2, needs Part1, 0, not last. Part3: Part3, needs Part2, 1 day, last part | matches. Name is `DT_` (the rename of open item 2); the code holds a soft reference, so the name does not matter |
| 3.4 | Data Asset `DA_StartingUnlocks`; the tags for Save Point, bed, basic shelter, Pot and campfire; a recognisable test tag; test tags `Progression.Story.Part1` to `Part3` | `DA_StartingUnlocks` with `startingTags` = `Progression.Blueprint.Building.Sawmill`. Story tags Part1 to Part3 exist (`DefaultGameplayTags.ini`) | test tag done. The five real starting tags: **not added**. No such tag exists and no B01 / R02 data uses one (only Sawmill, StoneWall, StoneSpear exist). Nothing real to add |
| 11.1 points 3 and 4 | In `GS_AwakenGameState`, Progression: Story Chain Table = the table, Starting Unlocks = `DA_StartingUnlocks` | `storyChainTable` = `DT_StoryChain`, `startingUnlocks` = `DA_StartingUnlocks`. `GM_AwakenGameMode` uses `GS_AwakenGameState` | matches. The guide's count of eight components is out of date: 15 now (7 carriers, 8 save participants), added by later frameworks |
| 11.1 temporary seeding block | `AAwakenGameMode::StartPlay` seeds the set | not needed: B06 is built. `UGameFlowSubsystem::runNewWorldSetup` calls `seedNewWorld` after Time and Weather. Log: `[Host] Seeded a new world: 1 unlocked.` then `New-world setup done: Time, Weather, Progression.` | superseded, as the guide foresaw |

Tags checked in the editor: the five roots, `Progression.UnlockGranted`, `Progression.Story.Complete` and the eight `Progression.FailReason.*` tags all exist. `Progression.Discovery.NPC.TestSurvivor` (optional content tag for test 19) was not added.

## 2. Tests and play checks

**Automated, `Awaken.Progression`: 6 of 6 pass**, both headless (`UnrealEditor-Cmd -nullrhi`) and in the editor's automation controller: `EveryUnlockTag`, `Refusals`, `SaveRoundTrip`, `StartingSet`, `StartingSetOnRestore`, `StoryChain`. `StoryChain` loads the real `DT_StoryChain`, so it also proves the order of Part1 and Part2 and Part3's day 1.

**Single player (PIE, `TestMap1`, Standalone):**

| Command | Result in the log |
|---|---|
| `Awaken.Unlock.List` | `1 unlocked, ready: yes.` `Progression.Blueprint.Building.Sawmill` |
| `Awaken.Unlock.Grant Progression.Story.Part2` | `PrerequisiteMissing` |
| `Awaken.Unlock.Grant Progression.Story.Part1`, then `Part2` | both `granted` |
| `Awaken.Unlock.Grant Progression.Story.Part3` (day 0) | `TooEarly`: "it needs day 1 and the game is on day 0" |
| `Awaken.Time.SetDay 1`, then `Part3` again | `Unlocked 'Progression.Story.Part3'.` then `Unlocked 'Progression.Story.Complete' (the last story part is done).` |
| `Awaken.Unlock.Grant Progression.Story.Complete` | `AlreadyUnlocked` |
| `Awaken.Unlock.Grant Progression.Blueprint.Building.StoneWall` | `granted` |
| `Awaken.Unlock.List` | 6 unlocked: Sawmill, StoneWall, Story.Complete, Part1, Part2, Part3 |

Covers tests 4, 5 (order of the two unlock lines), the second case of 7, and the AlreadyUnlocked case of 3.

**Two-player check (PIE listen server and one client, in one process):**

| Check | Result |
|---|---|
| 1. New world, a client joins | host `Seeded a new world: 1 unlocked.`; client `First sync: 1 unlocked, no messages raised.` |
| 2. Host grants a blueprint tag | host `Unlocked 'Progression.Blueprint.Building.StoneWall'.`; client one line, `Unlocked '...StoneWall' (received from the host).` |
| 4. Empty starting set | host `Seeded a new world: 0 unlocked.`; client `First sync: 0 unlocked`; the first grant (Sawmill) reached the client, announced once. A second grant: `AlreadyUnlocked`, nothing on the client |
| 3. A second client joins later | **not done**: the MCP can start PIE but cannot add a client to a running session |
| 5. Grant typed on the client | **not done**: the editor's Cmd box runs on the host's world |
| 6. Peaceful world | **blocked**: no difficulty profiles in Content (`No difficulty profile exists for ...` at start) |
| 7. Ability gated by an unlock | **blocked**: no ability loadout entry has an `unlockTag` (Climbing is checked directly by the movement code) |

## 3. Temporary changes, all put back

- Two-player PIE needs a hosted session: the first try was refused, `Session.JoinFailReason.NotAccepting` (B20 engine door). Used the project's dev switch `Awaken.Handshake.DevAdmitAll 1` (non-shipping, Null provider only, "for quick everyday co-op testing"), set back to `0` afterwards. A console variable, not saved.
- Level Editor Play Settings: Net Mode set to Play As Listen Server with 2 players, put back to Standalone and 1.
- Check 4: `DA_StartingUnlocks.startingTags` emptied in memory (not saved), then set back to Sawmill. The asset on disk is unchanged (last written 2026-11-20). The editor may still mark it as modified; saving it writes the same content.

## 4. Open

- The five real starting unlocks (Save Point, bed, basic shelter, Pot, campfire) wait for their B01 / R02 definitions and tags.
- Checks 3 and 5 of the two-player check: by hand, in two processes (one listen server, then a late client).
- Check 6 waits for the difficulty profiles; check 7 for an unlock-gated loadout entry.
- Tests 8, 9, 13 to 17, 20 and 21 of Step 11.3 are not automated and were not run in this pass.
- Optional: the content tag `Progression.Discovery.NPC.TestSurvivor` for the grant part of test 19.
