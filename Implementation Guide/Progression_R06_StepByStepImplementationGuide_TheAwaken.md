# Progression Framework — Implementation Guide (UE 5.8)

> **AMENDED Dec 2026 for the field tablet (Doc B17 v5).** Two points. (1) **Start Again is removed from the UI**, so the "Start Again by the host" row of the seeding table is **dormant**: keep `seedNewWorld`'s rule for a new WorldID, but no menu reaches it now. (2) **Unlocking is per definition** (one `requiredBlueprintTag` each, Doc B01). The tablet's tiers are separate definitions with their own tags (B01, option A), so unlocking a building does not unlock its higher tiers; each tier needs its own `Progression.Blueprint.*` tag. If the designer wants a building and tier I to arrive together, they share one tag. No code in this guide changes.

Oct 15, 2026

**Amended Oct 17, 2026, after review.** Every change is listed, with old and new text, in `Progression_Guide_Change_Report.md`. Two new PROPOSED decisions (14, 15) and two new open items (15, 16) were added. **Second amendment, Oct 17, 2026:** a Peaceful world now gets unlocks that were added after release (PROPOSED decision 16, Step 9.1), and the Start Again row of Step 8.1 and open items 5, 6 and 15 were updated. Every change of the second amendment is in `Progression_Guide_Change_Report_2.md`.

**Third amendment, Oct 23, 2026**, after the framework specs moved to v6 and the Save, Time, Class Table and Session Handshake frameworks were built (Documentation_v25). (1) Step 9.2 now follows the built Save code: camelCase members and overrides, no `SAVE-V3-NAME` markers, and the old 9.3 rename table is replaced by a short "if you pasted the earlier revision" table. (2) A new Step 8.4 states where `seedNewWorld` sits in the start-up order: Time's new-world call, then `seedNewWorld`, then `onWorldRestoreFinished` (B06 §3.4 step 6 and §3.6, B19 §4, R12-IG14). (3) Time is built, so `readDaysPassed` (Step 5.2) now calls it, and tests 5 and 7 and open item 7 changed with it. (4) Step 11.1 matches the built `AAwakenGameState`, which is C++ and already creates the Progression component, and adds the `progressionSave` member that the Save notes list as missing. (5) The Dev Tools section says what exists today: `UAwakenCheatManager` is a shell, and Time registers its commands directly. (6) Open items 1, 6, 7, 11 and 12 were updated. The source specs are now the v6 set.

**Fourth amendment, Oct 25, 2026**, after the code of this guide was written and **compiled and built successfully** in Rider (UE 5.8). The guide now matches the built source, file for file. (1) Open items 5, 8 and 9 were decided and built: a fifth tag root, `Progression.Discovery`, for NPC and location discoveries (decision 17, Steps 2 and 5.1); story grants are refused while quests are off, with the new tag `Progression.FailReason.QuestsDisabled` and a second swap point, `readQuestsEnabled()` (decision 18, Steps 5.2 and 8.3); and the starting set is joined into a restored world through the new `addStartingTags()` (decision 19, Steps 8.2 and 9.1). (2) New Step 11.2 wires `AAwakenPlayerState::onUnlockGranted` to `Progression.UnlockGranted` and adds the catch-up of unlock-gated abilities for a player who joins late (decision 20). The test plan is now Step 11.3, with four more tests (18 to 21). (3) The tag headers omit `THEAWAKEN_API`, as every built tag header in the project does (Step 2). (4) `Engine/EngineBaseTypes.h` is included in the component source (Step 4.2). (5) The dev commands and the automated tests now exist as code: `ProgressionCheatCommands.cpp` is printed in Dev Tools and Testing, and `ProgressionFrameworkTests.cpp` is a separate file (Files to create). (6) The Verify on 5.8 table has a status column. (7) Decisions 6, 11 and 14, the Step 8 and 9 notes, the Dev Tools tables and open items 1, 3, 5, 7, 8, 9 and 12 were updated.

This guide builds Doc R06 (Progression Framework) as one replicated C++ component on the GameState with a three-node Blueprint surface. It is written to Doc02 §20 (camelCase names, no `b` prefix, `){` braces, the 00Enums to 04Delegates layout), in the same shape as the Localization guide.

## Scope and ground rules

The source is **Doc R06 (Progression Framework)** from your Framework\_v6 archive (the first revision of this guide was written from v2), read together with Doc00, Doc02, Doc B06 (Game Flow), Doc B19 (class table), Doc B13 (Difficulty), Doc B15 (trigger volumes), Doc R11 (Dialogue), Doc R12 (Time), Doc R13 (Save) and Doc B22 (dev tools). Where a framework is already built (Save, Time, Class Table, Session Handshake: Documentation_v25), the code below was checked against the built source, not only against the spec.

**What this framework owns** (Doc R06 §0.1)

- The unlocked set: one flat set of Gameplay Tags, shared by every player, stored in the World save.
- Granting an unlock (`grantUnlock`) and answering "is it unlocked?" (`isUnlocked`).
- The story chain rule: a story part is refused unless its prerequisite part is unlocked (Doc R06 §3.1a).
- The starting unlocked set, the Peaceful bulk grant, and the `Progression.UnlockGranted` message.

**What it does not own**

- What triggers an unlock (volumes in Doc B15, conversations in Doc R11, items, NPCs). They call `grantUnlock`.
- What a tag gates. Building (B01), Crafting (R02) and Equipment (R05) call `isUnlocked` for their own checks.
- The list of unlocks and story beats. That is content, entered as data (Doc R06 §4.1).
- Who may advance a story part. Only the host does (Index A87). That check lives in the callers (B15 volumes, R11 trees), not here.
- Writing files. Doc R13 Save asks this framework for a snapshot and hands one back.

**Placeholders to replace.** The module is written as `TheAwaken` (API macro `THEAWAKEN_API`), as in the Localization guide.

**Built.** The code of this guide compiled and built successfully in Rider on UE 5.8 (Oct 25, 2026). That settles the compile questions only. What needs a running game (replication, the messages, the Peaceful rules, the late join) is still proven by the tests of Step 11.3 and the two-player check; "Verify on 5.8" at the end says which item each one settles.

### Doc02 §20 at a glance

| Thing | Rule | Example in this guide |
| --- | --- | --- |
| Variables, parameters, members, functions | camelCase, no prefix, no underscores (§20.1) | `unlockedTags`, `grantUnlock()` |
| Booleans | Same as any variable, no `b` prefix | `isSeeded`, `isLastPart` |
| Struct | `FS_Name` (shown as `S_Name`) | `FS_ProgressionResult` |
| Tag variable / tag string | `T_Domain_Noun_Verb` / `Domain.Noun.Verb` | `T_Progression_UnlockGranted` / `"Progression.UnlockGranted"` |
| Classes, components, data assets | Unchanged: `U…`, `A…`, `DA_` | `UProgressionComponent`, `UDA_StartingUnlocks` |
| Braces (§20.4) | `if(x){`, `}` alone on its line, `}else{`, braces always, 4 spaces | every code block below |
| Names Unreal defines (§20.5) | Used exactly as Unreal spells them | `BeginPlay`, `GetLifetimeReplicatedProps`, `OutLifetimeProps` (the macro reads it), `OnRep_unlockedTags`, `Super::`, `GENERATED_BODY()` |

Three honest exceptions, each named where it happens: R06 writes `GrantUnlock` / `IsUnlocked` with capitals while Doc02 §20.1 makes them `grantUnlock` / `isUnlocked`; the parameter `OutLifetimeProps` in Step 4 is spelled the way the replication macros need (§20.5); and the log category `LogAwakenProgression` in Step 4 is PascalCase because Doc B22 §3.6 fixes the name `LogAwaken` plus the topic. The Save glue in Step 9 needs no exception any more: it uses the built Save framework's camelCase names, and the only forced name is the `_Implementation` suffix of a `BlueprintNativeEvent` (§20.5).

## How it is split: C++ and Blueprint

| Layer | What lives there | Why |
| --- | --- | --- |
| **C++** | The set, replication, the story chain rule, seeding, the Peaceful grant, the message, the save snapshot | Everything that must be correct. The "first sync is silent" rule needs a replication callback that compares the old set with the new one, which is awkward in Blueprint and easy in C++. |
| **Blueprint** (three nodes) | `isUnlocked` and `getAllUnlocked` (pure queries), `grantUnlock` (callable, host only) | Widgets and level scripts need to read and, rarely, grant. Nothing else is exposed. |
| **Data** | `DA_StoryChain` (a DataTable), `DA_StartingUnlocks` (a Data Asset), the content tags | Doc00 §2.3: content is data. Adding an unlock or a story part changes no code. |

There are no overridable events. Nothing here has behavior a Blueprint needs to change. UI and Audio react by listening to the `Progression.UnlockGranted` message (Doc00 §4.3).

## Dependencies and ownership

`UProgressionComponent` lives on the **GameState** (Doc R06 §2, Doc B19 §3.1), because the set is world state that every machine must see, that is the same for everyone including a late joiner, and that survives any player's death or disconnect (Doc00 §5 ownership test, Doc02 §19.1).

### Dependency manifest (Doc00 §7)

| Framework | Kind | Relationship |
| --- | --- | --- |
| GameplayMessageRouter plugin | Hard | The one broadcast mechanism (Doc02 §11). |
| Save (Doc R13) | Hard for persistence | Asks for the snapshot, restores it through `IBPI_SaveParticipant`. Step 9 is one small component on the GameState, built the same way as the built `UTimeSaveParticipant`. |
| Difficulty (Doc B13) | Soft | `bUnlockEverything` for the Peaceful bulk grant (Step 8.3) and `bQuestsEnabled` for the refusal of story grants (Step 5.2). Two swap points, one function each. |
| Time (Doc R12) | Soft | `getDaysPassed()` for a story row's minimum days, read in one function (Step 5.2). Time is built. |
| Game Flow (Doc B06) | Calls in | Calls `seedNewWorld` for a new world, after Time's new-world call and before `onWorldRestoreFinished` (Step 8.4); calls Save's `restoreWorldParticipant` for a loaded one (Step 9). |
| Building, Crafting, Equipment (B01, R02, R05) | Depend on this | Call `isUnlocked`. |
| Trigger volumes, Dialogue (B15, R11) | Call in | Call `grantUnlock`. Listen to `Progression.UnlockGranted`. |
| Ability and Action (Doc R04) | Listens, and reads | The host-side `AAwakenPlayerState` listens to `Progression.UnlockGranted`, calls its `onUnlockGranted`, and reads `isUnlocked` to catch up a late joiner (Step 11.2). |
| Dev tools (Doc B22) | Call in | `Awaken.Unlock.All`, `Awaken.Unlock.Grant`, `Awaken.Story.SetPart` (Dev Tools and Testing, open item 12). |

This framework never calls up into UI or Audio. It broadcasts, and they listen.

## Decisions I made where the spec is silent

Everything marked **PROPOSED** also goes in the Index (Doc00 §2.6). The first two are the ones you approved in this session; the rest are mine and are listed again, with their consequences, under "Open items".

| # | Question | Decision | Status |
| --- | --- | --- | --- |
| 1 | How does Blueprint reach the component? | A small static function library, three nodes (Step 10) | **PROPOSED** (approved by you) |
| 2 | Where does the starting set live? R06 §4.1 says "data" and names no asset | `DA_StartingUnlocks`, a Data Asset holding a tag container (Step 3) | **PROPOSED** (approved by you) |
| 3 | What is `DA_StoryChain`? | A **DataTable** with the C++ row struct `FS_StoryChainRow : FTableRowBase`. The component holds a soft reference, assigned in the editor. Not a Blueprint struct. Name kept because R06, R11 and B15 cite it | Your decision. The `DA_` vs DataTable naming mismatch is an open note |
| 4 | Is there a subsystem? | No. The component is both the carrier and the logic, because R06 §2 and B19 §3.1 name only `UProgressionComponent`. The library hides this from Blueprints, so a later split would not break them | Follows R06 |
| 5 | Does `isUnlocked` use `HasTag` or `HasTagExact`? | `HasTagExact`. `HasTag` also matches parents, so a held `Progression.Blueprint.Building.Sawmill` would make `Progression.Blueprint.Building` count as unlocked (Step 6) | **PROPOSED** (a correctness choice R06 never states) |
| 6 | What does a refused grant return? | `FS_ProgressionResult` with a `Progression.FailReason.*` tag (Doc02 §6). Eight new tags (Step 2): the seven refusal reasons of the first revision and `QuestsDisabled` (decision 18) | **PROPOSED** |
| 7 | A story tag with no row in `DA_StoryChain`, or a direct grant of `Progression.Story.Complete` | Refused (`UnknownStoryPart`). R06 §3.1a says nothing about either | **PROPOSED** |
| 8 | A grant before the set is seeded | Refused (`NotReady`), so a restore cannot wipe it and the first-sync silence cannot swallow it | **PROPOSED** |
| 9 | A second grant of the same tag | Returns `AlreadyUnlocked` (not a success, not an error, logged at Verbose only, Doc B22 §3.6). Callers treat it as benign ("an unlock is granted once", R06 A87) | **PROPOSED** |
| 10 | Who starts a new world's set? | `seedNewWorld()`, called by Game Flow (B06) after the difficulty is applied. The name and the call are not in R06 or B06 | **PROPOSED** |
| 11 | What does the Peaceful bulk grant take? | Every **leaf** tag under `Progression.Blueprint`, `.Recipe` and `.Ability`. Never a story tag and never a discovery tag (decision 17). Helper NPCs are not covered, because Spawn places them from the difficulty profile (open item 8) | **PROPOSED** |
| 12 | How is the set saved? | A list of tag **names** (`FName`), so a tag that no longer exists is skipped with a log line naming it (Doc R13 §3.11) | **PROPOSED** |
| 13 | How does Save reach the component? | A separate small `UProgressionSaveParticipant` on the GameState, like the built `UTimeSaveParticipant` (`TimeFramework/TimeSaveParticipant.h`, held by the GameState as `timeSave`). The core compiles without Save | **PROPOSED** |
| 14 | What may `grantUnlock` grant? | Any tag *below* `Progression.Blueprint`, `.Recipe`, `.Ability`, `.Discovery` or `.Story`. An empty tag, a root itself, or any other tag is refused `InvalidTag` (Step 5.1). R06 §6 lists the four roots without Discovery; the fifth is decision 17 | **PROPOSED** |
| 15 | Is there a dev command to read the set? | `Awaken.Unlock.List`, a Local read command (Dev Tools and Testing). B22 §3.4 lists `Awaken.Unlock.All`, `Awaken.Unlock.Grant` and `Awaken.Story.SetPart`, and lets the owner add commands in its own guide. The two-player check needs each machine to print its own set | **PROPOSED** |
| 16 | Does a Peaceful world get unlocks added in a later patch? | Yes. When a World file is restored on Peaceful, the saved set is joined silently with `getEveryUnlockTag()` (Step 9.1). R06 §3.3 says everything is available from the start on Peaceful, and Doc02 §19.8 (Index A117) says new content after release is data, so a blueprint, recipe or ability added in a patch has to reach existing Peaceful worlds. It runs only on Peaceful, so a normal world never receives an unlock it has not found | **PROPOSED** (approved by you) |
| 17 | Where do NPC and location discoveries live? | A fifth root, `Progression.Discovery`, with `.NPC.*` and `.Location.*` below it. B15 §3.1 and R14 §3.6 speak of such a "discovery tag" and R06 §6 gave it no root, so the first discovery volume would have been refused. `grantUnlock` accepts a tag below it. The Peaceful bulk grant does not take it: Peaceful places helper NPCs through the difficulty profile, and a discovery records where it was found (R14 §3.6) | **PROPOSED** (approved by you) |
| 18 | Are story grants refused on Peaceful? | Yes, inside `grantUnlock`, so the rule has one place and no caller can forget it. `checkStoryGrant` reads the swap point `readQuestsEnabled()` first and refuses with `Progression.FailReason.QuestsDisabled`. The stub returns true until Difficulty (B13) exists, so nothing is refused today | **PROPOSED** (approved by you) |
| 19 | Does a saved world get starting unlocks that were added after release? | Yes. `restoreFromSnapshot` joins the starting set into the restored set, silently, with the same `addStartingTags()` that seeds a new world. It only adds, because there is no revoke. The cost: the starting list is now a standing rule, every world holds it | **PROPOSED** (approved by you) |
| 20 | Who gives a player the abilities gated by an unlock? | The host-side `AAwakenPlayerState`. It listens to `Progression.UnlockGranted` and calls `onUnlockGranted`. Because `grantLoadout` skips every gated entry, and the message is raised only for a tag that enters the set later, `grantLoadoutOnce` also grants the gated entries whose unlock is already in the set (a late joiner, a loaded or a Peaceful world). R06 names no such caller (Step 11.2) | **PROPOSED** (approved by you) |

## What you build, in order

| Piece | Kind | Job | Step |
| --- | --- | --- | --- |
| Project setup, folders | Setup | Modules and folders | 1 |
| `T_Progression_*` | Native gameplay tags | Five roots, `UnlockGranted`, `Story.Complete`, `FailReason.*` | 2 |
| `FS_ProgressionResult`, `FS_StoryChainRow`, `FS_ProgressionUnlockMessage`, `FS_ProgressionSaveRecord` | Structs | Results, the story table row, the message payload, the save record | 3 |
| `DA_StoryChain`, `DA_StartingUnlocks` | DataTable, Data Asset | The two data assets | 3 |
| `UProgressionComponent` (header, state, replication) | Component | The carrier | 4 |
| `grantUnlock`, story chain, chain checker | Command | The rule | 5 |
| `isUnlocked`, `getAllUnlocked` | Queries | What everyone reads | 6 |
| `Progression.UnlockGranted` | Message | Raised on every machine, silent on first sync | 7 |
| `seedNewWorld`, bulk grant | Commands | Starting set and Peaceful | 8 |
| `UProgressionSaveParticipant` | Component | World-scope snapshot | 9 |
| `UProgressionBlueprintLibrary` | Function library | The three Blueprint nodes | 10 |
| Editor wiring, Ability wiring, tests | Test | Wire the GameState and the PlayerState, prove it | 11 |
| Dev commands, log lines, tests, two-player check | Test | The closing section Doc B22 §3.10 asks for | Last section: Dev Tools and Testing |

Steps 1 to 3 compile on their own. Steps 4 to 8 build one class in several passes: write the header once in Step 4, then add each step's functions to the same `.cpp`. A linker error for a function from a later step is expected until you also add the two short save functions of Step 9.1, so compile after Step 9.1. Step 10 compiles on top of that.

## Step 1 — Project setup

Do this once, before any class exists.

**1. Plugin and modules.** If you already did the Localization or Save guide, all of this is done. Otherwise confirm the Gameplay Message Router plugin is enabled (Doc02 §1) and add the modules to `TheAwaken.Build.cs`. Names that Unreal defines stay as the engine spells them (§20.5). In the built project `TheAwaken.Build.cs` already lists all of these (and `GameplayAbilities`, `DeveloperSettings`, `Json` and more), so there is nothing to add. The built Save and Time code include `StructUtils/InstancedStruct.h` with no extra module, so Step 9 needs none either.

```csharp
PublicDependencyModuleNames.Add("Core");
PublicDependencyModuleNames.Add("CoreUObject");
PublicDependencyModuleNames.Add("Engine");
PublicDependencyModuleNames.Add("GameplayTags");
PublicDependencyModuleNames.Add("GameplayMessageRuntime");
```

`GameplayTags` gives the native tag macros and the tag manager. `GameplayMessageRuntime` is the module of the Gameplay Message Router plugin. Replication (`DOREPLIFETIME`) and data tables are in `Engine`. Nothing new is needed.

**2. No Asset Manager entry.** The Localization settings asset needed one because it is a Primary Data Asset (Doc02 §19.8: a definition that points at assets). `DA_StartingUnlocks` only holds tags and `DA_StoryChain` is a small table, so both are plain assets reached by a soft reference on the component. There is nothing to register.

**3. Create the folders** under `Source/TheAwaken/Public/ProgressionFramework/` and mirror them under `Private/ProgressionFramework/` where a `.cpp` needs one (Doc02 §20.3):

```
Public/ProgressionFramework/
    01Structs/
    02Tags/
    (00Enums, 03Interfaces and 04Delegates are not used by this framework)
```

There are no enums: nothing here is a closed set that drives branching. What can fail is a tag, not an enum (Doc02 §3).

**4. Regenerate project files** and build once. You should see no errors; there is nothing to compile against yet.

## Step 2 — Native gameplay tags

Doc02 §2 says to extend an existing tag root before creating a new one. The Tag Registry already lists `Progression.*`, the four roots, `Progression.Story.Complete` and `Progression.UnlockGranted` for R06. This guide adds one root, `Progression.Discovery`, for the NPC and location discoveries that B15 and R14 describe (decision 17, PROPOSED, approved by you). The tag string stays `Domain.Noun.Verb`. Only the C++ variable gets the `T_` form (§20.2).

Two kinds of tag live here, and only the first kind is in C++:

- **Framework tags** (this step): the five roots, `Story.Complete`, `UnlockGranted` and the refusal reasons. The code needs to name these.
- **Content tags** (`Progression.Blueprint.Building.Sawmill`, `Progression.Story.Part1` and so on): added in the editor wherever your project keeps its content tags, the same way B01 and R02 already did. The code never names them. That is what lets a new unlock be data only.

**Header.** Create `Public/ProgressionFramework/02Tags/T_ProgressionFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Roots. A grant must be a tag below one of these five (not the root itself).
// Discovery holds the NPC and location discoveries (Progression.Discovery.NPC.*, .Location.*). It is not part of the Peaceful bulk grant.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Blueprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Recipe);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Ability);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Discovery);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Story);

// The story-complete flag and the message channel.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Story_Complete);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_UnlockGranted);

// Refusal reasons (PROPOSED, Doc02 section 6).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_NotReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_InvalidTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_AlreadyUnlocked);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_UnknownStoryPart);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_PrerequisiteMissing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_TooEarly);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_FailReason_QuestsDisabled);
```

**Source.** Create `Private/ProgressionFramework/02Tags/T_ProgressionFramework.cpp`:

```cpp
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Progression_Blueprint, "Progression.Blueprint");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_Recipe, "Progression.Recipe");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_Ability, "Progression.Ability");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_Discovery, "Progression.Discovery");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_Story, "Progression.Story");

UE_DEFINE_GAMEPLAY_TAG(T_Progression_Story_Complete, "Progression.Story.Complete");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_UnlockGranted, "Progression.UnlockGranted");

UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_NotAuthority, "Progression.FailReason.NotAuthority");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_NotReady, "Progression.FailReason.NotReady");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_InvalidTag, "Progression.FailReason.InvalidTag");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_AlreadyUnlocked, "Progression.FailReason.AlreadyUnlocked");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_UnknownStoryPart, "Progression.FailReason.UnknownStoryPart");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_PrerequisiteMissing, "Progression.FailReason.PrerequisiteMissing");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_TooEarly, "Progression.FailReason.TooEarly");
UE_DEFINE_GAMEPLAY_TAG(T_Progression_FailReason_QuestsDisabled, "Progression.FailReason.QuestsDisabled");
```

| Tag string | C++ variable | Used for |
| --- | --- | --- |
| `Progression.Blueprint` / `.Recipe` / `.Ability` / `.Discovery` / `.Story` | `T_Progression_Blueprint` and so on | The roots. `grantUnlock` accepts only a tag *below* one of them (Step 5). The Peaceful grant reads Blueprint, Recipe and Ability only (Step 8). `Discovery` holds `.NPC.*` and `.Location.*` (decision 17). |
| `Progression.Story.Complete` | `T_Progression_Story_Complete` | Set by the grant of the part marked last (R06 §3.1a). Nobody grants it directly. |
| `Progression.UnlockGranted` | `T_Progression_UnlockGranted` | The message channel (Step 7). |
| `Progression.FailReason.NotAuthority` | … | `grantUnlock` was called on a machine that is not the host. |
| `Progression.FailReason.NotReady` | … | The set is not seeded yet, or the story table is not set or not loaded. The log line says which. |
| `Progression.FailReason.InvalidTag` | … | An empty tag, a tag outside the five roots, or a root itself. |
| `Progression.FailReason.AlreadyUnlocked` | … | The tag is already in the set. Benign. |
| `Progression.FailReason.UnknownStoryPart` | … | A story tag with no row in `DA_StoryChain`, including a direct grant of `Story.Complete`. |
| `Progression.FailReason.PrerequisiteMissing` | … | The row's prerequisite part is not unlocked (R06 §3.1a). |
| `Progression.FailReason.TooEarly` | … | `DaysPassed` is below the row's minimum days. |
| `Progression.FailReason.QuestsDisabled` | … | A story part was granted while quests are off in this world (Peaceful, B13). Checked before the table is read (decision 18). |

To use a tag in code call `.GetTag()` on the variable, as the later steps do. Native tags show up in the editor's tag picker by themselves, so no `DefaultGameplayTags.ini` edit is needed.

**No export macro.** Every tag header the project has already built (Time, Save, Class Table and the rest) declares its tags without `THEAWAKEN_API`, and this one follows them. All the code is in one module, so it links. Add the macro in front of `UE_DECLARE_GAMEPLAY_TAG_EXTERN` only if a tag is ever read from another module.

**Same pass (Doc00 §7.1):** add the eight `Progression.FailReason.*` leaves and the `Progression.Discovery` root to the Tag Registry and list them in R06 §6. They are PROPOSED until you approve them.

## Step 3 — Structs and the two data assets

### 3.1 Structs

Doc02 §7: a USTRUCT is for single-owner, point-in-time data. Every struct is `FS_` and lives in one file. Create `Public/ProgressionFramework/01Structs/S_ProgressionFramework.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "S_ProgressionFramework.generated.h"

// Result of a command (Doc02 section 6: explained rejection, never a bare false).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProgressionResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    bool success = false;

    // Empty on success. A Progression.FailReason.* tag otherwise.
    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    FGameplayTag failReason;
};

// One row of DA_StoryChain (Doc R06 3.1a). Defined in C++, never as a Blueprint struct.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_StoryChainRow : public FTableRowBase{
    GENERATED_BODY()

    // The story part this row describes, for example Progression.Story.Part2.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (Categories = "Progression.Story"))
    FGameplayTag partTag;

    // The part that must already be unlocked. Leave empty for the first part (there is no Part 0).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (Categories = "Progression.Story"))
    FGameplayTag prerequisiteTag;

    // Smallest DaysPassed (Doc R12) at the moment of the grant. 0 means no minimum.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ClampMin = "0"))
    int32 minimumDays = 0;

    // True on the final story part. Granting it also grants Progression.Story.Complete.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
    bool isLastPart = false;
};

// Payload of the Progression.UnlockGranted message (Step 7).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProgressionUnlockMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Progression")
    FGameplayTag unlockedTag;
};

// What Save stores (Doc R13, Step 9). Tag NAMES, so a tag that no longer exists can be skipped and named in the log.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProgressionSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Progression")
    TArray<FName> unlockedTags;
};
```

| Struct | Why it exists | Notes |
| --- | --- | --- |
| `FS_ProgressionResult` | Every refused grant says why (Doc02 §6) | Same shape as `FS_LocalizationResult`. |
| `FS_StoryChainRow` | One story part per row | `FTableRowBase` is what makes a struct usable as a DataTable row. `EditAnywhere` is what lets you edit the field in the table editor. `meta = (Categories = ...)` filters the tag picker to story tags, so a wrong tag is hard to pick. |
| `FS_ProgressionUnlockMessage` | The payload type of the message | `BlueprintType`, so a widget Blueprint can listen with the *Listen For Gameplay Messages* node. |
| `FS_ProgressionSaveRecord` | The snapshot | `SaveGame` on the field is required, or the field silently comes back empty (the Save guide's Step 2 warning). |

**Why `FName` in the save record and not a tag container.** A saved tag that no longer exists in the project (a retired unlock, a typo that was fixed) cannot be turned back into a tag. With names, Step 9.1 can say *which* name was skipped. Doc R13 §3.11 says an id that no longer exists is skipped with one log line and the load continues; it is written for item ids, and this guide applies the same rule to tags. A patch should never remove a tag that a save can hold, so a missing tag means a bug or damage, and a log line naming it is what you want.

### 3.2 `DA_StartingUnlocks` (PROPOSED, approved)

R06 §4.1 and A93 decide that the Save Point, the bed, a basic shelter, a Pot and a campfire start unlocked (A106 added the last two). That is data, but R06 names no asset for it. This small Data Asset holds it.

**Header:** `Public/ProgressionFramework/DA_StartingUnlocks.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_StartingUnlocks.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_StartingUnlocks : public UDataAsset{
    GENERATED_BODY()

public:
    // Unlocked at the start of every new world, silently (Doc R06 7). Story tags are ignored here:
    // a story part only ever comes through the story chain.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (Categories = "Progression"))
    FGameplayTagContainer startingTags;
};
```

No `.cpp` is needed. It is a plain `UDataAsset`, not a Primary Data Asset (Step 1, point 2). The same list is also joined into a saved world when it loads (decision 19), so a tag you add after release reaches existing saves too.

### 3.3 `DA_StoryChain` (a DataTable)

After the project builds:

1. Content Browser, right-click, **Miscellaneous > Data Table**.
2. For the row structure choose **`S_StoryChainRow`** (that is `FS_StoryChainRow` with the `F` dropped, Doc02 §20.2).
3. Name it `DA_StoryChain` and save it, for example in `/Game/Progression/Data/`.

The name stays `DA_StoryChain` because R06 §3.1a, R11 §3.7 and B15 all cite it and a rename means ripple edits. Doc02 reserves `DA_` for Data Assets and a DataTable is not one; this is logged as an open note (open item 2). The code never uses the name, only a soft reference, so renaming it later changes no code.

For the test plan (Step 11), add these rows. The row name is free and is not read by the code. The tags need to exist first:

| Row name | `partTag` | `prerequisiteTag` | `minimumDays` | `isLastPart` |
| --- | --- | --- | --- | --- |
| `Part1` | `Progression.Story.Part1` | *(empty)* | 0 | off |
| `Part2` | `Progression.Story.Part2` | `Progression.Story.Part1` | 0 | off |
| `Part3` | `Progression.Story.Part3` | `Progression.Story.Part2` | 1 | on |

### 3.4 `DA_StartingUnlocks` instance and test tags

1. Content Browser, right-click, **Miscellaneous > Data Asset**, choose class **`DA_StartingUnlocks`**, name it `DA_StartingUnlocks`.
2. Open it and add the tags your B01 and R02 data already use for the Save Point, the bed, the basic shelter, the Pot and the campfire. For the first test add at least one tag you can recognize, for example `Progression.Blueprint.Building.Sawmill`.
3. Add the test tags `Progression.Story.Part1`, `Part2`, `Part3` wherever your project keeps content tags.

Compile. Steps 1 to 3 build with no errors.

## Step 4 — The component: state and replication

This step writes the whole header once and the first part of the `.cpp`. Steps 5 to 8 add functions to the same `.cpp`.

### 4.1 The header

**Header:** `Public/ProgressionFramework/ProgressionComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/DA_StartingUnlocks.h"
#include "ProgressionComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenProgression, Log, All);

// The shared unlocked set (Doc R06). Lives on the GameState, so every machine reads the same set.
UCLASS(ClassGroup = (Progression), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProgressionComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UProgressionComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // ---- Queries: never change anything, work on every machine (Doc02 section 4) ----
    bool isUnlocked(const FGameplayTag& tag) const;
    FGameplayTagContainer getAllUnlocked() const;
    bool isReady() const;
    FGameplayTagContainer getEveryUnlockTag() const;

    // ---- Commands: host only ----
    FS_ProgressionResult grantUnlock(const FGameplayTag& tag);
    bool seedNewWorld();

    // ---- Save contract (Doc02 section 9, Doc R13) ----
    FS_ProgressionSaveRecord getSnapshotForSave() const;
    bool restoreFromSnapshot(const FS_ProgressionSaveRecord& record);

    // C++ callers (volumes, dialogue, building, crafting) find the component here.
    // Returns nullptr when there is no world or no GameState yet (a client that is still joining).
    static UProgressionComponent* findProgression(const UObject* worldContextObject);

protected:
    virtual void BeginPlay() override;

private:
    // ---- State every machine receives (Doc02 section 19.1) ----
    UPROPERTY(ReplicatedUsing = OnRep_unlockedTags)
    FGameplayTagContainer unlockedTags;

    // False until the host has finished filling the set (new world, load). See Step 7.
    UPROPERTY(ReplicatedUsing = OnRep_isSeeded)
    bool isSeeded = false;

    // ---- Assets, assigned on the component in the GameState Blueprint ----
    UPROPERTY(EditDefaultsOnly, Category = "Progression")
    TSoftObjectPtr<UDataTable> storyChainTable;

    UPROPERTY(EditDefaultsOnly, Category = "Progression")
    TSoftObjectPtr<UDA_StartingUnlocks> startingUnlocks;

    // The loaded copies. Host only, filled on first use.
    UPROPERTY(Transient)
    TObjectPtr<UDataTable> loadedStoryChain;

    UPROPERTY(Transient)
    TObjectPtr<UDA_StartingUnlocks> loadedStartingUnlocks;

    // ---- Bookkeeping for the client side of the message (Step 7). Not replicated, not saved. ----
    FGameplayTagContainer knownTags;
    bool hasSynced = false;

    UFUNCTION()
    void OnRep_unlockedTags();

    UFUNCTION()
    void OnRep_isSeeded();

    bool isServer() const;
    const TCHAR* roleName() const;
    bool isGrantableTag(const FGameplayTag& tag) const;
    void ensureAssetsLoaded();
    const FS_StoryChainRow* findStoryRow(const FGameplayTag& tag) const;
    FGameplayTag checkStoryGrant(const FGameplayTag& tag, bool& grantsComplete) const;
    void validateStoryChain() const;
    int32 readDaysPassed() const;
    bool readUnlockEverything() const;
    bool readQuestsEnabled() const;
    int32 addStartingTags();
    void announce(const FGameplayTag& tag) const;
    void handleReplicatedChange();
    void finishSeeding();
};
```

How to read this, since several lines are Unreal-specific:

- **`UCLASS(... BlueprintSpawnableComponent)`** is what lets you click *Add Component* in the GameState Blueprint and pick this class.
- **`ReplicatedUsing = OnRep_unlockedTags`** says: this variable is copied from the host to every client, and when a client receives a new value Unreal calls `OnRep_unlockedTags` on that client. It is **not** called on the host when the host changes the variable in C++. That matters in Step 7.
- **`FGameplayTagContainer`** is Unreal's set of tags. It replicates efficiently, because tags travel as small indexes, not as text.
- **`const` after a function** (`isUnlocked(...) const`) promises that the function does not change the object. It is how the header shows Doc02 §4's "a Query never mutates".
- **`TSoftObjectPtr`** is a reference to an asset that is not loaded until you ask. **`TObjectPtr`** is the normal reference to a loaded one. `UPROPERTY(Transient)` keeps the loaded copy from being saved with the component and stops the garbage collector from freeing it.
- The component functions are plain C++, not `UFUNCTION`. Blueprint reaches them only through the library in Step 10, so there is exactly one Blueprint surface.

### 4.2 The first part of the source

**Source:** `Private/ProgressionFramework/ProgressionComponent.cpp`

```cpp
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "TimeFramework/TimeSubsystem.h"   // readDaysPassed (Step 5.2). Time is built; this is a soft dependency (Doc00 §7)
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagsManager.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY(LogAwakenProgression);

namespace{
    // Finds the row whose partTag equals the given tag. Used by the grant and by the checker.
    const FS_StoryChainRow* findRowIn(const TArray<FS_StoryChainRow*>& rows, const FGameplayTag& partTag){
        for(const FS_StoryChainRow* row : rows){
            if(row != nullptr && row->partTag.MatchesTagExact(partTag)){
                return row;
            }
        }
        return nullptr;
    }
}

UProgressionComponent::UProgressionComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // Doc02 section 5: nothing here polls
    SetIsReplicatedByDefault(true);
}

void UProgressionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    // The parameter must be spelled OutLifetimeProps: DOREPLIFETIME_CONDITION reads that exact name (Doc02 section 20.5).
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    // Every client gets the set (Doc R06 8). COND_None means "no condition: send to everyone".
    DOREPLIFETIME_CONDITION(UProgressionComponent, unlockedTags, COND_None);
    DOREPLIFETIME_CONDITION(UProgressionComponent, isSeeded, COND_None);
}

void UProgressionComponent::BeginPlay(){
    Super::BeginPlay();

    // Only the host evaluates grants, so only the host needs the tables.
    if(isServer()){
        ensureAssetsLoaded();
        validateStoryChain();
    }
}

bool UProgressionComponent::isServer() const{
    // Offline, the local machine has authority (Doc00 5.1). In co-op only the host does.
    const AActor* owner = GetOwner();
    return owner != nullptr && owner->HasAuthority();
}

const TCHAR* UProgressionComponent::roleName() const{
    // Doc B22 3.6: every log line names the role of this machine, so two machines in one editor session can be told apart.
    const ENetMode netMode = GetNetMode();
    if(netMode == NM_Standalone){
        return TEXT("Offline");
    }
    if(netMode == NM_Client){
        return TEXT("Client");
    }
    return TEXT("Host");
}

bool UProgressionComponent::isReady() const{
    return isSeeded;
}

UProgressionComponent* UProgressionComponent::findProgression(const UObject* worldContextObject){
    if(worldContextObject == nullptr || GEngine == nullptr){
        return nullptr;
    }
    const UWorld* world = GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull);
    if(world == nullptr){
        return nullptr;
    }
    const AGameStateBase* gameState = world->GetGameState();
    if(gameState == nullptr){
        return nullptr;
    }
    return gameState->FindComponentByClass<UProgressionComponent>();
}

void UProgressionComponent::ensureAssetsLoaded(){
    // Both assets are tiny (a table of a few dozen rows, a list of tags), so a synchronous load once is fine.
    if(loadedStoryChain == nullptr && !storyChainTable.IsNull()){
        loadedStoryChain = storyChainTable.LoadSynchronous();
    }
    if(loadedStartingUnlocks == nullptr && !startingUnlocks.IsNull()){
        loadedStartingUnlocks = startingUnlocks.LoadSynchronous();
    }
}
```

Names Unreal forces (§20.5): `BeginPlay`, `GetLifetimeReplicatedProps`, `Super::`, `GetOwner`, `HasAuthority`, `GetWorld`, `GEngine`, `LoadSynchronous`, `IsNull`, `PrimaryComponentTick`, `bCanEverTick`, `SetIsReplicatedByDefault`, `GetNetMode`, `ENetMode`, `NM_Standalone`, `NM_Client` and the `DOREPLIFETIME_CONDITION` macro. The parameter of `GetLifetimeReplicatedProps` is spelled `OutLifetimeProps` because that macro reads that exact identifier. It is the one forced name in this guide that looks like a project name, so it is named here as a §20.5 exception. The source includes `Engine/EngineBaseTypes.h` so that `ENetMode` and the `NM_` values are visible without relying on another header.

**Why the server check is `HasAuthority` and not "is this a client".** Offline play has no server, and the rule in Doc00 §5.1 is that the local machine then has authority. `HasAuthority` is true offline, true on the listen-server host, and false on a guest. One test covers all three cases.

The editor wiring (adding the component to the GameState Blueprint and assigning the two assets) comes in Step 11, after the Save glue exists.

## Step 5 — `grantUnlock` and the story chain

This is the rule at the heart of R06. Two ideas from Doc02 §6 shape the code: **validate everything first, change state last**, and **a refusal says why** (a tag, never a bare `false`).

### 5.1 The grant

Add to `ProgressionComponent.cpp`:

```cpp
FS_ProgressionResult UProgressionComponent::grantUnlock(const FGameplayTag& tag){
    FS_ProgressionResult result;

    // 1. Validate everything first. Nothing changes until every check has passed.
    if(!isServer()){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] grantUnlock('%s') refused (Progression.FailReason.NotAuthority): only the host grants."), roleName(), *tag.ToString());
        result.failReason = T_Progression_FailReason_NotAuthority.GetTag();
        return result;
    }
    if(!isSeeded){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] grantUnlock('%s') refused (Progression.FailReason.NotReady): the unlocked set is not seeded yet."), roleName(), *tag.ToString());
        result.failReason = T_Progression_FailReason_NotReady.GetTag();
        return result;
    }
    if(!isGrantableTag(tag)){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] grantUnlock('%s') refused (Progression.FailReason.InvalidTag): it is empty, is one of the five roots, or is not below Progression.Blueprint, Recipe, Ability, Discovery or Story."), roleName(), *tag.ToString());
        result.failReason = T_Progression_FailReason_InvalidTag.GetTag();
        return result;
    }
    if(unlockedTags.HasTagExact(tag)){
        // Benign: an unlock is granted once (Doc R06, Index A87). Verbose only, because callers may repeat it (Doc B22 3.6).
        UE_LOG(LogAwakenProgression, Verbose, TEXT("[%s] grantUnlock('%s') refused (Progression.FailReason.AlreadyUnlocked)."), roleName(), *tag.ToString());
        result.failReason = T_Progression_FailReason_AlreadyUnlocked.GetTag();
        return result;
    }

    bool grantsComplete = false;
    if(tag.MatchesTag(T_Progression_Story.GetTag())){
        ensureAssetsLoaded();
        const FGameplayTag storyRefusal = checkStoryGrant(tag, grantsComplete);
        if(storyRefusal.IsValid()){
            result.failReason = storyRefusal;
            return result;
        }
    }

    // 2. Change state last. Add both tags first, so a listener that reacts to the part already sees Story.Complete.
    unlockedTags.AddTag(tag);
    UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Unlocked '%s'."), roleName(), *tag.ToString());
    const bool addsComplete = grantsComplete && !unlockedTags.HasTagExact(T_Progression_Story_Complete.GetTag());
    if(addsComplete){
        unlockedTags.AddTag(T_Progression_Story_Complete.GetTag());
        UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Unlocked '%s' (the last story part is done)."), roleName(), *T_Progression_Story_Complete.GetTag().ToString());
    }

    // 3. Tell this machine's listeners (Step 7). Clients are told by their own replication callback.
    announce(tag);
    if(addsComplete){
        announce(T_Progression_Story_Complete.GetTag());
    }

    result.success = true;
    return result;
}
```

```cpp
bool UProgressionComponent::isGrantableTag(const FGameplayTag& tag) const{
    if(!tag.IsValid()){
        return false;
    }
    const FGameplayTag roots[] = {
        T_Progression_Blueprint.GetTag(),
        T_Progression_Recipe.GetTag(),
        T_Progression_Ability.GetTag(),
        T_Progression_Discovery.GetTag(),
        T_Progression_Story.GetTag()
    };
    for(const FGameplayTag& root : roots){
        // MatchesTag is true for the root itself and for anything below it. A root is not an unlock, so exclude it.
        if(tag.MatchesTag(root) && !tag.MatchesTagExact(root)){
            return true;
        }
    }
    return false;
}
```

Things worth knowing:

- **Order of the checks.** Authority first (a guest gets a clear answer), then readiness, then "is this a real unlock tag", then "already have it", then the story rules. Cheap checks come before the table lookup.
- **`AlreadyUnlocked` is a failure result but not an error.** B15 volumes already test `isUnlocked` before they call (B15 §3.2), and an R11 node says "granted once". A caller that does not care ignores it.
- **The host-only rule for story parts is not here.** R06 A87 says only the host advances a story part. That is decided by the caller (B15 checks that the host entered the volume, R11 uses HostOnly trees). This function only knows "is this machine the authority".
- **`Story.Complete` is added in the same call** as the last part (R06 §3.1a, S6-F10). Two messages are raised, the part first and `Story.Complete` second, so a listener can react to either.
- **A discovery tag is an ordinary grant.** A tag below `Progression.Discovery` passes the same checks as any unlock and is announced like one. The tag list decides what exists, and no code names a discovery (decision 17). The Peaceful grant does not take them (Step 8.3).

### 5.2 The story rules

```cpp
const FS_StoryChainRow* UProgressionComponent::findStoryRow(const FGameplayTag& tag) const{
    if(loadedStoryChain == nullptr){
        return nullptr;
    }
    TArray<FS_StoryChainRow*> rows;
    loadedStoryChain->GetAllRows<FS_StoryChainRow>(TEXT("UProgressionComponent::findStoryRow"), rows);
    return findRowIn(rows, tag);
}

// Returns an empty tag when the grant is allowed, otherwise the refusal reason (Doc R06 3.1a).
FGameplayTag UProgressionComponent::checkStoryGrant(const FGameplayTag& tag, bool& grantsComplete) const{
    grantsComplete = false;

    // Quests are off on Peaceful (Doc B13, Doc R06 3.3): no story part is granted there, whoever calls. Checked first, so it also answers when the table is missing.
    if(!readQuestsEnabled()){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Story part '%s' refused (Progression.FailReason.QuestsDisabled): quests are off in this world."), roleName(), *tag.ToString());
        return T_Progression_FailReason_QuestsDisabled.GetTag();
    }

    if(loadedStoryChain == nullptr){
        UE_LOG(LogAwakenProgression, Error, TEXT("[%s] Story part '%s' refused (Progression.FailReason.NotReady): the story chain table is not set on the component or did not load."), roleName(), *tag.ToString());
        return T_Progression_FailReason_NotReady.GetTag();
    }

    const FS_StoryChainRow* row = findStoryRow(tag);
    if(row == nullptr){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Story tag '%s' refused (Progression.FailReason.UnknownStoryPart): it has no row in the story chain table."), roleName(), *tag.ToString());
        return T_Progression_FailReason_UnknownStoryPart.GetTag();
    }

    // A first part has an empty prerequisite and always passes this check (there is no Part 0).
    if(row->prerequisiteTag.IsValid() && !unlockedTags.HasTagExact(row->prerequisiteTag)){
        UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Story part '%s' refused (Progression.FailReason.PrerequisiteMissing): its prerequisite '%s' is not unlocked."), roleName(), *tag.ToString(), *row->prerequisiteTag.ToString());
        return T_Progression_FailReason_PrerequisiteMissing.GetTag();
    }

    // The minimum days are read from Time at this moment. It is a read, not a new event (XQ-S6-04).
    // The limit is inclusive: a value exactly at the minimum is allowed (Doc02 section 19.9, Index A103, S4-F26).
    if(row->minimumDays > 0 && readDaysPassed() < row->minimumDays){
        UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Story part '%s' refused (Progression.FailReason.TooEarly): it needs day %d and the game is on day %d."), roleName(), *tag.ToString(), row->minimumDays, readDaysPassed());
        return T_Progression_FailReason_TooEarly.GetTag();
    }

    grantsComplete = row->isLastPart;
    return FGameplayTag();
}
```

```cpp
int32 UProgressionComponent::readDaysPassed() const{
    // Doc R12 (built). Time is a world subsystem and getDaysPassed() answers its replicated calendar, so this is right on the host and on a client.
    // Time starts at day 0 (R12 §3.3a), and a row's minimumDays is compared inclusive.
    // No Time subsystem (a bare test world) answers 0, so a row with minimumDays above 0 is refused (TooEarly). That fails closed.
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    return time != nullptr ? static_cast<int32>(time->getDaysPassed()) : 0;
}
```

What each piece does:

- **`GetAllRows<FS_StoryChainRow>`** copies pointers to every row of the table into a list. The struct type in the angle brackets must be the table's row structure, or the engine logs an error and returns nothing. That is why the table must be created with `S_StoryChainRow` (Step 3.3).
- **`const FS_StoryChainRow*`** is a pointer to a row that you may read but not change. `row == nullptr` means "no row found". Always test a pointer before you use it.
- **Fails closed.** If the table is missing, every story grant is refused with a loud `Error` log. Non-story unlocks still work, because the table is only read on the story branch.
- **Quests off on Peaceful (decision 18).** `checkStoryGrant` asks `readQuestsEnabled()` first, before the table is touched, and refuses with `QuestsDisabled` (Warning), whoever the caller is. B15 volumes and R11 trees already skip story grants there, so this is the one place that also stops a dev command or a stray Blueprint node. The stub returns true until B13 exists; its real body is in the comment (Step 8.3).

### 5.3 The chain checker

R06 §3.1a trusts the table. A table you fill by hand can contain mistakes: a typo that breaks the chain, two rows for one part, a loop. This function logs each problem once when the host starts. It changes nothing. B15's validator (B15 §3.3) compares volumes against the same table, and B22's build check can call the same rules later (open item 12).

```cpp
void UProgressionComponent::validateStoryChain() const{
    if(loadedStoryChain == nullptr){
        return;   // No table yet is fine while the story content is not written (Doc R06 4.1).
    }

    TArray<FS_StoryChainRow*> rows;
    loadedStoryChain->GetAllRows<FS_StoryChainRow>(TEXT("UProgressionComponent::validateStoryChain"), rows);

    const FGameplayTag storyRoot = T_Progression_Story.GetTag();
    TSet<FGameplayTag> seenParts;
    int32 lastPartCount = 0;

    // Pass 1: each row on its own.
    for(const FS_StoryChainRow* row : rows){
        if(row == nullptr){
            continue;
        }
        const bool partIsUsable = row->partTag.IsValid()
            && row->partTag.MatchesTag(storyRoot)
            && !row->partTag.MatchesTagExact(storyRoot)
            && !row->partTag.MatchesTagExact(T_Progression_Story_Complete.GetTag());
        if(!partIsUsable){
            UE_LOG(LogAwakenProgression, Error, TEXT("[%s] Story chain: a row has an empty or unusable part tag '%s'."), roleName(), *row->partTag.ToString());
            continue;
        }
        if(seenParts.Contains(row->partTag)){
            UE_LOG(LogAwakenProgression, Error, TEXT("[%s] Story chain: '%s' has more than one row."), roleName(), *row->partTag.ToString());
        }
        seenParts.Add(row->partTag);
        if(row->prerequisiteTag.IsValid()){
            if(row->prerequisiteTag.MatchesTagExact(row->partTag)){
                UE_LOG(LogAwakenProgression, Error, TEXT("[%s] Story chain: '%s' lists itself as its own prerequisite."), roleName(), *row->partTag.ToString());
            }else if(findRowIn(rows, row->prerequisiteTag) == nullptr){
                UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Story chain: '%s' has a prerequisite '%s' that is not a row of the table."), roleName(), *row->partTag.ToString(), *row->prerequisiteTag.ToString());
            }
        }
        if(row->isLastPart){
            lastPartCount++;
        }
    }
    if(lastPartCount > 1){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Story chain: %d rows are marked as the last part. A story has one."), roleName(), lastPartCount);
    }

    // Pass 2: loops only. Walk back from each row. The row is in a loop when the walk returns to it.
    // A loop is reported once: every row of the loop is remembered, so none of them reports it again.
    // A self-prerequisite was already reported in Pass 1.
    TSet<FGameplayTag> reportedInLoop;
    for(const FS_StoryChainRow* row : rows){
        if(row == nullptr || !row->partTag.IsValid() || reportedInLoop.Contains(row->partTag) || row->prerequisiteTag.MatchesTagExact(row->partTag)){
            continue;
        }
        TArray<FGameplayTag> walked;
        const FS_StoryChainRow* current = row;
        for(int32 steps = 0; steps < rows.Num() && current != nullptr && current->prerequisiteTag.IsValid(); steps++){
            walked.Add(current->partTag);
            current = findRowIn(rows, current->prerequisiteTag);
            if(current != nullptr && current->partTag.MatchesTagExact(row->partTag)){
                UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Story chain: '%s' is in a prerequisite loop and can never be granted."), roleName(), *row->partTag.ToString());
                for(const FGameplayTag& member : walked){
                    reportedInLoop.Add(member);
                }
                break;
            }
        }
    }
}
```

Zero last parts is **not** reported: R06 A100 says the first area is filled first, so an unfinished story has no last part yet. One line per problem: a missing prerequisite is reported by the row that names it (Pass 1), so a chain that hangs below it adds no second line. Pass 2 only looks for loops. It reports a loop once, when the walk returns to the row it started from, and remembers every row of that loop. A row that merely leads into a loop is not in it and says nothing. The `steps < rows.Num()` limit is what stops the walk from running forever on a loop it is not part of. A self-prerequisite is reported in Pass 1 only.

## Step 6 — `isUnlocked` and `getAllUnlocked`

These are the two functions Building, Crafting and Equipment already call. They never change anything and work on every machine, because every machine holds the same replicated set.

```cpp
bool UProgressionComponent::isUnlocked(const FGameplayTag& tag) const{
    return tag.IsValid() && unlockedTags.HasTagExact(tag);
}

FGameplayTagContainer UProgressionComponent::getAllUnlocked() const{
    return unlockedTags;   // a copy, so a caller cannot change the set
}
```

**Why `HasTagExact`, not `HasTag`.** Tags are a hierarchy. `HasTag` asks "do I hold this tag *or anything below it*?" so a parent matches when a child is held:

| The set holds | `HasTag(Progression.Blueprint.Building)` | `HasTagExact(Progression.Blueprint.Building)` |
| --- | --- | --- |
| `Progression.Blueprint.Building.Sawmill` | **true** | false |
| `Progression.Blueprint.Building` | true | true |

If B01 ever checked a category tag, `HasTag` would unlock the whole category when one piece was found. `HasTagExact` answers only "was exactly this tag granted". This is decision 5 (PROPOSED): R06 never states which one it means, and exact is the one that cannot leak an unlock.

Before the first sync on a client, or before the host has seeded, the set is empty and `isUnlocked` returns `false`. `isReady()` tells a caller which of the two it is, when that matters.

## Step 7 — The message: `Progression.UnlockGranted`

R06 §7 and S6-F04: the message is **local on every machine**, and a machine fills its set **silently the first time**. Only a tag that enters the set *after* that first sync raises the message, the notification and the stinger. Loading a save, joining a game, starting a world, the Peaceful grant and the starting set must not pop up "New blueprint learned" fifty times.

There are three paths:

| Where | What happens |
| --- | --- |
| The host, in `grantUnlock` | Changes the set, then calls `announce` itself (Step 5). Unreal does not call `OnRep` on the machine that made the change. |
| The host, while seeding or restoring | Fills the set and sets `isSeeded`. Never announces. |
| A client | `OnRep` fires when the set changes. The first time, the client copies the set silently. After that it compares the new set with `knownTags` and announces only the difference. |

```cpp
void UProgressionComponent::announce(const FGameplayTag& tag) const{
    // Broadcast on this machine only (Doc02 sections 11 and 19.2).
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    UGameplayMessageSubsystem* messageSubsystem = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messageSubsystem == nullptr){
        return;
    }
    FS_ProgressionUnlockMessage message;
    message.unlockedTag = tag;
    messageSubsystem->BroadcastMessage(T_Progression_UnlockGranted.GetTag(), message);
}

void UProgressionComponent::OnRep_unlockedTags(){
    handleReplicatedChange();
}

void UProgressionComponent::OnRep_isSeeded(){
    handleReplicatedChange();
}

void UProgressionComponent::handleReplicatedChange(){
    // The host has not finished filling the set. Nothing to announce yet.
    if(!isSeeded){
        return;
    }

    // First sync on this machine: copy silently (R06 7, S6-F04).
    if(!hasSynced){
        knownTags = unlockedTags;
        hasSynced = true;
        UE_LOG(LogAwakenProgression, Log, TEXT("[%s] First sync: %d unlocked, no messages raised."), roleName(), unlockedTags.Num());
        return;
    }

    // Later changes: announce each tag this machine has not announced yet, in the order they were added.
    for(const FGameplayTag& tag : unlockedTags){
        if(!knownTags.HasTagExact(tag)){
            knownTags.AddTag(tag);
            UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Unlocked '%s' (received from the host)."), roleName(), *tag.ToString());
            announce(tag);
        }
    }
}
```

**Why `isSeeded` is replicated as well as the set.** If a client's first update carried an *empty* set (a world started with nothing unlocked), `OnRep_unlockedTags` would never fire, `hasSynced` would stay `false`, and the first real unlock would be swallowed as "first sync". `isSeeded` flips from `false` to `true` exactly once, so it always triggers the first-sync step, even for an empty set. The host sets the set and `isSeeded` in the same frame, and a client receives them in one update, so by the time either `OnRep` runs both values are in.

**Listening in Blueprint (UI, Audio).** Use the **Listen For Gameplay Messages** node: Channel `Progression.UnlockGranted`, Payload Type `S_ProgressionUnlockMessage`. The payload's `Unlocked Tag` tells the notification which unlock to name. The text shown is a key from the Localization framework, never a typed sentence (R06 A89).

**Listening in C++** (the signature is the Gameplay Message Router's; see "Verify on 5.8"):

```cpp
UGameplayMessageSubsystem& messageSubsystem = UGameplayMessageSubsystem::Get(this);
listenerHandle = messageSubsystem.RegisterListener(T_Progression_UnlockGranted.GetTag(), this, &UMyListener::onUnlockGranted);

void UMyListener::onUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
    // react to message.unlockedTag
}
```

**Story tags are on this channel too.** Every tag that enters the set raises the message, story parts and `Story.Complete` included, because B15 re-checks its volumes on `Progression.UnlockGranted` (B15 §3.2). R06 §7 names the listener as "UI ('New Blueprint Learned' notification)", so that notification must look at the root of `unlockedTag` and show only Blueprint, Recipe and Ability tags (open item 16).

There is no delegate in the component. Doc02 §11 allows one broadcast mechanism, and this is it.

The first C++ listener in the project is the host-side `AAwakenPlayerState` (Step 11.2). It uses the `TFunction` overload of `RegisterListener` with a weak pointer, and releases the handle in `EndPlay`.

## Step 8 — Seeding a new world and the Peaceful bulk grant

A world's set has to be **seeded** once, before anything can be granted: from the starting set (and the Peaceful bulk grant) for a new world, or from the save for a loaded one (Step 9). Both ends call `finishSeeding`.

### 8.1 What B06 calls

Game Flow (B06) starts a new world. R06 and B06 do not name the call, so this guide adds `seedNewWorld()` (decision 10, PROPOSED). It runs once, on the host, **after** the difficulty has been applied (B06 §3.4 step 6 and §3.6 step 2: no system that reads difficulty may run before it; B13 §3.5 names the call that applies it) and after the GameState exists.

```cpp
// In Game Flow (B06). Host only, a NEW world only. A loaded world is seeded by Save's restore (Step 9).
UProgressionComponent* progression = UProgressionComponent::findProgression(this);
if(progression != nullptr){
    progression->seedNewWorld();
}
```

**Where it must be called.** A world is new in more places than the first menu click, and a loaded world can arrive with no record for this framework. Until each of these calls `seedNewWorld`, the set stays unseeded and every grant is refused with `NotReady`:

| Moment | Source | What Game Flow does |
| --- | --- | --- |
| New game | B06 §3.4 steps 2 and 6 | Call `seedNewWorld` after the difficulty is applied (the snippet above). |
| Continue of a slot that was never saved | B06 §3.4 steps 5 and 6, B13 §3.5 | The same call: it starts exactly as a new game. |
| Reload after a death in a slot that was never saved | B06 §3.5 | The same call: the death restarts at the opening state. |
| **Dormant (Dec 2026: Start Again is removed from the UI).** Start Again by the host, or in single player | B17 §3.15 | The world returns to its starting state under a new WorldID, and the difficulty and the Peaceful options stay (B17 §3.15, B20 §3.12). B20 §3.12 calls the logic "a new path in Doc B06 (PROPOSED)", so it is B06's to write. The path must give the new world a **new GameState** and call `seedNewWorld` on it. That also reapplies the Peaceful grant, because the Peaceful options survive. If the GameState survived instead, `seedNewWorld` would refuse (it is already seeded) and the old unlocks would stay, and this guide builds no reset because R06 has no revoke (open item 6). |
| A World file with no `Progression` record | B06 §3.6 step 12 | Save restores only what the file holds: the built `USaveSubsystem::restoreWorldParticipant` returns Ok without calling the participant when the file has no snapshot for the key. After step 12, and before `onWorldRestoreFinished`, call `seedNewWorld` when `isReady()` is still false (the snippet below). |

```cpp
// In Game Flow (B06), host only, after the World restore (B06 3.6) has run.
UProgressionComponent* progression = UProgressionComponent::findProgression(this);
if(progression != nullptr && !progression->isReady()){
    progression->seedNewWorld();
}
```

The `isReady()` test makes this safe for a world that the restore already seeded. It is also needed, not only a safety net: the built Save does not call a participant whose record is missing from the file (it logs at Verbose and returns Ok), so an old World file written before this framework existed leaves the set unseeded until this call. Where this call sits in the start-up order is Step 8.4.

### 8.2 The code

Add to `ProgressionComponent.cpp`:

```cpp
void UProgressionComponent::finishSeeding(){
    // Replicated. Clients treat their first receipt of the set as silent (Step 7).
    isSeeded = true;
}

int32 UProgressionComponent::addStartingTags(){
    // Adds every tag of DA_StartingUnlocks that the set does not hold yet, silently, and returns how many it added. Used by the seeding of a new world
    // and by the restore of a saved one (open item 5). A story tag, or any tag that is not grantable, is skipped with one log line:
    // a story part only ever comes through the story chain.
    int32 added = 0;
    if(loadedStartingUnlocks == nullptr){
        return added;
    }
    for(const FGameplayTag& tag : loadedStartingUnlocks->startingTags){
        if(!isGrantableTag(tag) || tag.MatchesTag(T_Progression_Story.GetTag())){
            UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Starting unlock '%s' skipped: it is not a tag below Progression.Blueprint, Recipe, Ability or Discovery. A story part comes only through the story chain."), roleName(), *tag.ToString());
            continue;
        }
        if(!unlockedTags.HasTagExact(tag)){
            unlockedTags.AddTag(tag);
            added++;
        }
    }
    return added;
}

bool UProgressionComponent::seedNewWorld(){
    if(!isServer()){
        return false;
    }
    if(isSeeded){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] seedNewWorld ignored: the unlocked set is already seeded."), roleName());
        return false;
    }
    ensureAssetsLoaded();

    // 1. The starting set: data, silent (R06 4.1, A93, A106).
    if(loadedStartingUnlocks != nullptr){
        addStartingTags();
    }else{
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] No DA_StartingUnlocks is assigned. The world starts with nothing unlocked."), roleName());
    }

    // 2. Peaceful: everything a normal game can give, at the start, with no exploration (R06 3.1a, B13).
    if(readUnlockEverything()){
        unlockedTags.AppendTags(getEveryUnlockTag());
    }

    finishSeeding();
    UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Seeded a new world: %d unlocked."), roleName(), unlockedTags.Num());
    return true;
}
```

**`addStartingTags`** is the one place the starting set is applied. `seedNewWorld` calls it for a new world, and `restoreFromSnapshot` calls it for a saved one (Step 9.1, decision 19). It adds only the tags the set does not hold yet, skips a story tag or an ungrantable tag with one Warning line, returns how many it added, and never announces.

### 8.3 The Peaceful bulk grant

```cpp
FGameplayTagContainer UProgressionComponent::getEveryUnlockTag() const{
    FGameplayTagContainer result;
    const UGameplayTagsManager& tagManager = UGameplayTagsManager::Get();

    // Blueprint, Recipe and Ability only. Never Story (R06 3.1a, Index A111). Discovery is left out on purpose: Peaceful places every helper NPC through the
    // difficulty profile, and a discovery records where it was found (R14 3.6), so a bulk grant would skip that.
    const FGameplayTag roots[] = {
        T_Progression_Blueprint.GetTag(),
        T_Progression_Recipe.GetTag(),
        T_Progression_Ability.GetTag()
    };
    for(const FGameplayTag& root : roots){
        const FGameplayTagContainer children = tagManager.RequestGameplayTagChildren(root);
        for(const FGameplayTag& child : children){
            // Leaves only: a grouping tag such as Progression.Blueprint.Building is not an unlock (decision 11, PROPOSED).
            if(tagManager.RequestGameplayTagChildren(child).IsEmpty()){
                result.AddTag(child);
            }
        }
    }
    return result;
}

bool UProgressionComponent::readUnlockEverything() const{
    // SWAP POINT (Doc B13). When UDifficultySubsystem exists, replace the body with a read of the Peaceful flag.
    // B13 lists GetProfile() and a flag named bUnlockEverything; both become camelCase under Doc02 section 20:
    //     const UDifficultySubsystem* difficulty = GetWorld()->GetGameInstance()->GetSubsystem<UDifficultySubsystem>();
    //     return difficulty != nullptr && difficulty->getProfile() != nullptr && difficulty->getProfile()->unlockEverything;
    // Until then this returns false. To try the Peaceful path before B13 exists, return true here for one test run.
    return false;
}

bool UProgressionComponent::readQuestsEnabled() const{
    // SWAP POINT (Doc B13). When UDifficultySubsystem exists, replace the body with a read of the quests flag. B13 names it bQuestsEnabled; under Doc02 section 20 it becomes questsEnabled:
    //     const UDifficultySubsystem* difficulty = GetWorld()->GetGameInstance()->GetSubsystem<UDifficultySubsystem>();
    //     return difficulty == nullptr || difficulty->getProfile() == nullptr || difficulty->getProfile()->questsEnabled;
    // Until then this returns true, so no story grant is refused. To try the Peaceful refusal before B13 exists, return false here for one test run.
    return true;
}
```

- **The list is read from the tag list itself**, not from a copy you keep. A new blueprint tag added tomorrow is covered by Peaceful with no code change and no second list to forget.
- **`RequestGameplayTagChildren`** returns every tag below the given one that is explicitly defined, however deep. It does not include the tag you ask about.
- **Silent.** `seedNewWorld` never calls `announce`, and the set and `isSeeded` reach clients together, so Peaceful shows no notifications.
- **Helper NPCs and discoveries are not covered, on purpose (decisions 11 and 17).** R06 says the Peaceful grant also covers "every helper NPC a normal game can give". Spawn already places every friendly NPC at the start on Peaceful from the difficulty profile (`FriendlyNPCRespawnRule` `AllAtStart`, B13 §3.2 and R14 §3.6), so presence needs no tag. `Progression.Discovery.*` tags are left out of the bulk grant because a discovery records where it was found (R14 §3.6), which a bulk grant would skip (open item 8).
- **Two swap points, one function each.** `readUnlockEverything` (the bulk grant) returns false and `readQuestsEnabled` (the story refusal, Step 5.2) returns true until Difficulty (B13) exists, so today nothing is granted and nothing is refused. The real code is in each function's comment.
- **`getEveryUnlockTag` is public** so Doc B22's `Awaken.Unlock.All` can loop over it and call `grantUnlock` for each tag. Those grants announce, which is right for a dev command that runs mid-game.

### 8.4 The start-up order

Three documents now fix the order the host runs at world start (B06 §3.4 step 6 and §3.6, B19 §4, R12-IG14). This framework sits inside it like this:

| # | Host, new game (and Continue of a never-saved slot) | Host, loaded world |
| --- | --- | --- |
| 1 | Difficulty applied (B13 §3.5) | Difficulty comes from the World file |
| 2 | Time `initializeNewWorld()` (R12-IG14, B06 §3.4 step 6) | World restore steps 1 to 12 of B06 §3.6: Time is step 3, **`Progression` is step 12** (Save's `restoreWorldParticipant("Progression")`) |
| 3 | **`seedNewWorld()`** (this guide) | If the file had no `Progression` record, `isReady()` is still false: **`seedNewWorld()`** |
| 4 | `onWorldRestoreFinished()` on the GameMode (B19 §4) | `onWorldRestoreFinished()` on the GameMode |
| 5 | The GameMode releases the held players and runs the Player restore P1 to P6 (B06 §3.6) | the same |

Why the set must be seeded before row 4: the built `AAwakenGameMode` holds every starting player until `onWorldRestoreFinished`, so nothing a player does (a trigger volume, a conversation) can call `grantUnlock` before the set is ready. A grant that did arrive earlier would be refused with `NotReady`.

The order of rows 2 and 3 relative to each other does not matter to this framework: seeding reads the starting set and the Peaceful flag, not the clock. It matters only that both finish before row 4. Start Again (B17 §3.15, B20 §3.12) creates a new world, so it repeats rows 1 to 5 on a new GameState. That path is B06's to write (PROPOSED, B20 §3.12).

Until B06 makes these calls, the built `AAwakenGameMode::StartPlay` has a TEMPORARY block that starts Time and then calls `onWorldRestoreFinished()`. Step 11.1 shows the block to add there.

Do not compile yet. `getSnapshotForSave` and `restoreFromSnapshot` are declared in the header and defined in Step 9.1, which is a few lines. Add them, then compile.

## Step 9 — Save: the World snapshot

Doc R13 §3.7: every framework with state offers a snapshot and a restore, and Save never looks inside. The unlocked set is **World scope** (R13 §3.4, R06 §2): it is shared, so it goes in the World file, not in a player's Character file.

**The Save framework is built** (Documentation v25) and already follows Doc02, so this step uses its real names. It is in two parts:

- The framework's own snapshot code (`getSnapshotForSave`, `restoreFromSnapshot`, the record struct) lives on `UProgressionComponent`, as Doc02 §9 says. Save never sees it.
- The only code that touches Save is one small class, `UProgressionSaveParticipant`. It is a copy of the shape of the built `UTimeSaveParticipant`: the base class `USaveParticipantComponent` implements `IBPI_SaveParticipant` (R13 §3.7) and registers itself with `USaveSubsystem` on the host in its `BeginPlay`, so this class only sets three values and overrides two functions.

### 9.1 The component's two functions

Add to `ProgressionComponent.cpp`. This is also what lets Steps 4 to 8 compile.

```cpp
FS_ProgressionSaveRecord UProgressionComponent::getSnapshotForSave() const{
    // Query: reads, never changes (Doc02 section 4).
    FS_ProgressionSaveRecord record;
    for(const FGameplayTag& tag : unlockedTags){
        record.unlockedTags.Add(tag.GetTagName());
    }
    return record;
}

bool UProgressionComponent::restoreFromSnapshot(const FS_ProgressionSaveRecord& record){
    // Command: host only, once, and silent. It never raises a message and never triggers a save.
    if(!isServer()){
        return false;
    }
    if(isSeeded){
        UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] restoreFromSnapshot ignored: the unlocked set is already seeded."), roleName());
        return false;
    }

    FGameplayTagContainer restored;
    for(const FName& name : record.unlockedTags){
        // The second argument false means: do not log an error engine-side, return an empty tag instead.
        const FGameplayTag tag = FGameplayTag::RequestGameplayTag(name, false);
        if(!tag.IsValid()){
            // Doc R13 3.11 (written for item ids, applied here to tags): an id that no longer exists is skipped with one log line, and the load continues.
            UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Saved unlock '%s' skipped: the tag no longer exists."), roleName(), *name.ToString());
            continue;
        }
        restored.AddTag(tag);
    }

    unlockedTags = restored;   // replaces the set with what the file says
    // The starting set is the baseline every world has (R06 4.1, A93, A106), so a tag a patch adds to it reaches saves made before the patch (open item 5, approved).
    // Silent like the seeding, and it only adds: nothing is revoked.
    ensureAssetsLoaded();
    const int32 startingAdded = addStartingTags();
    if(readUnlockEverything()){
        // Peaceful only (decision 16, PROPOSED): everything a normal game can give is available from the start (R06 3.3),
        // including a tag added in a later patch. Silent, like the seeding. The difficulty is restored first (B06 3.6 step 2).
        unlockedTags.AppendTags(getEveryUnlockTag());
    }
    finishSeeding();
    UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Restored %d unlocked from the save (%d of them added from the starting set)."), roleName(), unlockedTags.Num(), startingAdded);
    return true;
}
```

**The Peaceful union.** On a Peaceful world the restore adds `getEveryUnlockTag()` to the saved set, silently, so a blueprint, recipe or ability tag added in a later patch reaches an existing Peaceful world (decision 16). It never adds a story tag, because `getEveryUnlockTag()` reads only the three non-story roots. On Normal, Hard and Survival nothing is added. Until Difficulty (B13) exists, `readUnlockEverything` returns false (Step 8.3), so this branch does nothing yet. Test 17 covers it.

**The starting-set join (decision 19).** After the saved set is put back, `addStartingTags()` adds every tag of `DA_StartingUnlocks` that the file does not hold, silently. A starting unlock added in a later patch therefore reaches saves made before it. It only adds: nothing is revoked, and a tag the player already holds is untouched. The log line says how many were added. Test 18 covers it.

Compile now. Steps 4 to 9.1 should build with no errors.

### 9.2 The participant

R13 §3.7 asks each framework to register with Save through `IBPI_SaveParticipant`: a stable save key, a scope, a snapshot version, `getSnapshotForSave`, `restoreFromSnapshot` and a migration step. The built Save framework gives you `USaveParticipantComponent`, which implements all of it with safe defaults (the default snapshot writes nothing and keeps the old record; the default migration refuses). A framework derives from it, sets `saveKey`, `scope` and `snapshotVersion` in its constructor, and overrides the two functions it needs. This one sits on the GameState **next to** `UProgressionComponent` and calls it, exactly as the built `UTimeSaveParticipant` calls `UTimeSubsystem`.

**Header:** `Public/ProgressionFramework/ProgressionSaveParticipant.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "ProgressionSaveParticipant.generated.h"

class UProgressionComponent;

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UProgressionSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UProgressionSaveParticipant();

    // BlueprintNativeEvent overrides. The _Implementation suffix is Unreal's (Doc02 §20.5).
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

private:
    UProgressionComponent* findProgressionComponent() const;
};
```

**Source:** `Private/ProgressionFramework/ProgressionSaveParticipant.cpp`

```cpp
#include "ProgressionFramework/ProgressionSaveParticipant.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "GameFramework/Actor.h"

UProgressionSaveParticipant::UProgressionSaveParticipant(){
    saveKey = TEXT("Progression");   // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;      // shared by all players, Doc R13 3.4
    snapshotVersion = 1;
}

UProgressionComponent* UProgressionSaveParticipant::findProgressionComponent() const{
    // Found through the owner, not through AAwakenGameState: this framework does not depend on the Class Table (Doc00 §7).
    const AActor* owner = GetOwner();
    return owner != nullptr ? owner->FindComponentByClass<UProgressionComponent>() : nullptr;
}

bool UProgressionSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const UProgressionComponent* progression = findProgressionComponent();
    if(progression == nullptr || !progression->isReady()){
        // false means "keep the record the file already has" (IBPI_SaveParticipant). A set that is not seeded yet is empty,
        // and writing it would erase a real set.
        return false;
    }
    snapshot = FInstancedStruct::Make(progression->getSnapshotForSave());
    return true;
}

bool UProgressionSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct returns null and refuses the restore instead of crashing.
    const FS_ProgressionSaveRecord* record = snapshot.GetPtr<FS_ProgressionSaveRecord>();
    UProgressionComponent* progression = findProgressionComponent();
    if(record == nullptr || progression == nullptr){
        return false;
    }
    return progression->restoreFromSnapshot(*record);
}
```

What it relies on, and what it deliberately does not do:

- **No migration step.** Version 1 is the first layout, so there is nothing to migrate from. Save chains `migrateSnapshotStep(fromVersion, oldSnapshot, newSnapshot)` from the file's version up to `snapshotVersion`, and a missing step refuses the set (R13 §3.11). When you add a field to `FS_ProgressionSaveRecord`, bump `snapshotVersion` to 2 and override `migrateSnapshotStep_Implementation` to answer `fromVersion == 1` (Save guide, Step 13, "Migrating"). The base class default answers false.
- **No `contributeToSlotHeader`.** That optional hook fills the slot list (day, season) and the built Time participant uses it. Progression adds nothing to the slot list, so the base class default (false) stands.
- **The restore order.** B06 owns the order and calls `USaveSubsystem::restoreWorldParticipant("Progression")` at World step 12, with nothing it must come after (B06 §3.6). The key string must match `saveKey`. If the file holds a `Progression` record but this component has not registered, Save fails the step with `ParticipantNotRegistered` (it never returns Ok for that). The GameState creates this component in its constructor and the component registers in its `BeginPlay` on the host, so it is registered before B06 runs the restore. If the file has no record, Save returns Ok without calling this class (see Step 8.4).
- **Never rename or move `FS_ProgressionSaveRecord`.** The struct's path is stored inside the file, so a rename breaks old saves even when the key did not change (Save guide, Step 13).
- **The snapshot checklist** (Save guide, Step 13; Doc02 §9; Doc00 §9) is met: every field has `SaveGame`; ids and tags only, no object pointers; no derived values; nothing transient; no timestamps (so no clock issue between World and Character files); the query does not mutate; the restore does not save; unknown tags are skipped with one line.

### 9.3 If you pasted the earlier revision of this step

The first revision of this step was written against an earlier Save design and marked its Save lines `SAVE-V3-NAME`. The built Save framework kept the base class and the include path and changed only the names below. Search the Progression files for `SAVE-V3-NAME` and `SaveKey`; there should be none left.

| Earlier revision | Built Save framework |
| --- | --- |
| `SaveKey = TEXT("Progression");` | `saveKey = TEXT("Progression");` |
| `Scope = E_SaveScope::World;` | `scope = E_SaveScope::World;` |
| `SnapshotVersion = 1;` | `snapshotVersion = 1;` |
| `GetSnapshotForSave_Implementation` | `getSnapshotForSave_Implementation` |
| `RestoreFromSnapshot_Implementation` | `restoreFromSnapshot_Implementation` |
| `#include "SaveFramework/SaveParticipantComponent.h"` and base class `USaveParticipantComponent` | unchanged |

`UProgressionComponent`, the structs, the tags, the message and the library did not change.

## Step 10 — The Blueprint library

The component functions are plain C++, so Blueprint needs a way in. This thin library gives it exactly three nodes. It holds no logic, so the component stays the single owner (Doc00 §2.2). It is PROPOSED (decision 1, approved).

**Header:** `Public/ProgressionFramework/ProgressionBlueprintLibrary.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionBlueprintLibrary.generated.h"

UCLASS()
class THEAWAKEN_API UProgressionBlueprintLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Pure queries: no execution pin, so a widget can call them in a binding or in Construct.
    UFUNCTION(BlueprintPure, Category = "Progression", meta = (WorldContext = "worldContextObject"))
    static bool isUnlocked(const UObject* worldContextObject, FGameplayTag tag);

    UFUNCTION(BlueprintPure, Category = "Progression", meta = (WorldContext = "worldContextObject"))
    static FGameplayTagContainer getAllUnlocked(const UObject* worldContextObject);

    // Callable, host only. On a guest it returns NotAuthority and changes nothing.
    UFUNCTION(BlueprintCallable, Category = "Progression", meta = (WorldContext = "worldContextObject"))
    static FS_ProgressionResult grantUnlock(const UObject* worldContextObject, FGameplayTag tag);
};
```

**Source:** `Private/ProgressionFramework/ProgressionBlueprintLibrary.cpp`

```cpp
#include "ProgressionFramework/ProgressionBlueprintLibrary.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

bool UProgressionBlueprintLibrary::isUnlocked(const UObject* worldContextObject, FGameplayTag tag){
    const UProgressionComponent* progression = UProgressionComponent::findProgression(worldContextObject);
    return progression != nullptr && progression->isUnlocked(tag);
}

FGameplayTagContainer UProgressionBlueprintLibrary::getAllUnlocked(const UObject* worldContextObject){
    const UProgressionComponent* progression = UProgressionComponent::findProgression(worldContextObject);
    if(progression == nullptr){
        return FGameplayTagContainer();
    }
    return progression->getAllUnlocked();
}

FS_ProgressionResult UProgressionBlueprintLibrary::grantUnlock(const UObject* worldContextObject, FGameplayTag tag){
    UProgressionComponent* progression = UProgressionComponent::findProgression(worldContextObject);
    if(progression == nullptr){
        FS_ProgressionResult result;
        result.failReason = T_Progression_FailReason_NotReady.GetTag();   // no GameState yet: nothing was attempted
        return result;
    }
    return progression->grantUnlock(tag);
}
```

What a designer sees: **Is Unlocked**, **Get All Unlocked** and **Grant Unlock** under the *Progression* category. The result of Grant Unlock breaks open with *Break S_ProgressionResult* (Success, Fail Reason).

- **`meta = (WorldContext = ...)`** names the parameter Unreal fills in for you, so the node needs no wire. The value `worldContextObject` is the project's camelCase parameter name.
- **Why not `BlueprintAuthorityOnly` on Grant Unlock.** That specifier makes Unreal *silently skip* the call on a guest. Doc02 §6 wants an explained refusal, so the call runs, `isServer()` refuses it, and the caller gets `NotAuthority`.
- **Nothing else is exposed.** No seeding, no restore, no bulk grant, no way to remove an unlock. R06 has no revoke, and the set only grows.

Compile.

## Step 11 — Editor wiring and tests

### 11.1 Wire the GameState

The project's GameState is already a C++ class, `AAwakenGameState` (`GameFrameworkClassTable/AwakenGameState.h/.cpp`, Class Table guide v4.3). It already creates `UProgressionComponent` in its constructor (member `progression`, accessor `getProgression()`, include `ProgressionFramework/ProgressionComponent.h`), so building Steps 4 to 8 replaces the Class Table's temporary stub. If a stub file for `ProgressionComponent` is still in the project (`ClassTable/Stubs/`), delete it: two headers with the same name stop the build (Class Table guide, "Deviations from the file tree"). The real constructor must keep `SetIsReplicatedByDefault(true)`, as the stub did (Step 4.2 has it).

What is **not** there yet is the save participant: the Save notes list it as open ("the class holds `UProgressionComponent`, but creates no participant for it"). Add it the way `timeSave` was added.

1. In `AwakenGameState.h` add a forward declaration `class UProgressionSaveParticipant;`, an accessor and a private member, next to the `timeSave` ones:

```cpp
    UProgressionSaveParticipant* getProgressionSave() const{
        return progressionSave;
    }
```

```cpp
    // World-scope save participant of Doc R06 (Progression guide, Step 9). It exists on every machine and registers with Save on the host only.
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UProgressionSaveParticipant> progressionSave;
```

2. In `AwakenGameState.cpp` add `#include "ProgressionFramework/ProgressionSaveParticipant.h"` and, in the constructor, `progressionSave = CreateDefaultSubobject<UProgressionSaveParticipant>(TEXT("ProgressionSave"));`.
3. Open `GS_AwakenGameState`, select the **Progression** component and set **Story Chain Table** to `DA_StoryChain` and **Starting Unlocks** to `DA_StartingUnlocks`.
4. Compile and save. The Details panel now lists eight components: the six carriers (Time, Weather, Difficulty, Building registry, Progression, Cut trees) and two save participants (Time Save, Progression Save). The Class Table guide's count of seven and its test 4 should say eight.

For a first run before B06 makes the calls, the built `AAwakenGameMode::StartPlay` already has a TEMPORARY block that starts Time and then releases the held players. Add the seeding between them (Step 8.4). `seedNewWorld` is deliberately not a Blueprint node (Step 10), so this is C++:

```cpp
void AAwakenGameMode::StartPlay(){
    Super::StartPlay();
    // TEMPORARY: the host clock does not run until initializeNewWorld or restoreFromSnapshot has been called (Time guide 14.2).
    // B06 calls initializeNewWorld for a new game and the Time save participant for a loaded one. Remove this with the line below.
    if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
        if(!time->isClockReady()){
            time->initializeNewWorld();
        }
    }
    // TEMPORARY (Progression guide, Step 8.4): the set must be seeded before any player is released. New worlds only:
    // if a save is loaded afterwards, the restore is refused because the set is already seeded. Remove this with the block above when B06 makes the calls.
    UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    if(progression != nullptr && !progression->isReady()){
        progression->seedNewWorld();
    }
    onWorldRestoreFinished();
}
```

`AwakenGameMode.cpp` also needs `#include "ProgressionFramework/ProgressionComponent.h"`. Use it on new worlds only: if a save is loaded afterwards, the restore is refused because the set is already seeded, and test 12 cannot pass. Remove the block when B06 makes the calls.

### 11.2 Wire the Ability framework (PlayerState)

`AAwakenPlayerState::onUnlockGranted(tag)` already exists (Ability guide, A5 step 1): it grants every ability whose loadout entry is gated by that exact unlock tag. R06 does not say who calls it (decision 20, PROPOSED, approved by you). Two things are needed, both in `AwakenPlayerState`, and nothing else in the Ability framework changes.

**1. On unlock.** On the host, each `AAwakenPlayerState` listens to `Progression.UnlockGranted` and calls its own `onUnlockGranted`. A client never registers: it has no authority, and abilities are granted on the host only.

**2. Catch-up.** `UAbilityLibrary::grantLoadout` skips every loadout entry that has an `unlockTag`, and the message is raised only for a tag that enters the set after the first sync (Step 7). So a player who joins after an unlock, or into a world that was loaded or seeded with the tag already in the set (a Peaceful world, a starting unlock), would never receive that ability. `grantLoadoutOnce` therefore grants, right after `grantLoadout`, every gated entry whose unlock is already in the set. `grantEntry` skips an ability the player already has, so a repeat is harmless. `grantLoadoutOnce` runs when the pawn is bound, after the world was seeded and the players were released (Step 8.4), so the set is ready when it is read.

In `AwakenPlayerState.h` add the include, the `EndPlay` override and the handle:

```cpp
#include "GameFramework/GameplayMessageSubsystem.h"
...
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
...
    // The host-side listener of Progression.UnlockGranted. Registered in BeginPlay on the authority, released in EndPlay.
    FGameplayMessageListenerHandle progressionListener;
```

In `AwakenPlayerState.cpp` add the includes:

```cpp
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
```

At the end of the `if(HasAuthority()){ ... }` block of `BeginPlay`, add the listener:

```cpp
        // Doc R06 7: the host hears every unlock raised on this machine and gives this player the abilities gated by it.
        // A client never registers: it has no authority, and the abilities are granted on the host only.
        const TWeakObjectPtr<AAwakenPlayerState> weakThis(this);
        TFunction<void(FGameplayTag, const FS_ProgressionUnlockMessage&)> onUnlock = [weakThis](FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
            if(AAwakenPlayerState* state = weakThis.Get()){
                state->onUnlockGranted(message.unlockedTag);
            }
        };
        progressionListener = UGameplayMessageSubsystem::Get(this).RegisterListener<FS_ProgressionUnlockMessage>(T_Progression_UnlockGranted.GetTag(), MoveTemp(onUnlock));
```

Add the `EndPlay` function:

```cpp
void AAwakenPlayerState::EndPlay(const EEndPlayReason::Type endPlayReason){
    progressionListener.Unregister();
    Super::EndPlay(endPlayReason);
}
```

At the end of `grantLoadoutOnce`, after the `grantLoadout` call, add the catch-up:

```cpp
    // Catch-up (Doc R06). grantLoadout skips every unlock-gated entry, and the unlock message is raised only for a tag that enters the set later.
    // So a player who joins after an unlock, or into a loaded or Peaceful world, gets the gated entries whose unlock is already in the set here.
    // grantEntry skips an ability the player already has, so this is safe to repeat.
    const UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    if(progression != nullptr){
        for(const FS_AbilityLoadoutEntry& entry : abilityLoadout->entries){
            if(entry.unlockTag.IsValid() && progression->isUnlocked(entry.unlockTag)){
                UAbilityLibrary::grantEntry(abilitySystem, entry);
            }
        }
    }
```

Compile. Test 21 proves it.

### 11.3 Test plan

Doc B22 owns the functional tests (save round trip, late join, the B15 prerequisite test). The tests below are the extra ones this design needs, plus the four added by the fourth amendment (18 to 21). Most need only a small test world with one actor that carries a bare `UProgressionComponent`, in an Automation Spec (an actor spawned in a test world has authority). Tests 5 and 10 listen for messages. `announce` finds the message subsystem through the world's game instance and returns quietly without one, so give the test world a game instance (`UWorld::SetGameInstance`) or run those two in a test map. Run them with `Automation RunTests Awaken.Progression`.

| # | Test | What it proves | How |
| --- | --- | --- | --- |
| 1 | Seed from the starting set | After `seedNewWorld`, every tag of `DA_StartingUnlocks` is unlocked and `isReady()` is true. A story tag put in the asset is skipped with one log line. | Spec with a test `DA_StartingUnlocks` |
| 2 | Exact match | With only `Progression.Blueprint.Building.Sawmill` granted, `isUnlocked(Progression.Blueprint.Building)` is false and `isUnlocked(...Sawmill)` is true. | Spec |
| 3 | Every refusal | A guest gives `NotAuthority`. Before seeding gives `NotReady`. An empty tag, a tag outside the five roots and a root itself (the Discovery root included) give `InvalidTag`. A second grant gives `AlreadyUnlocked`. After any refusal the set is unchanged and no message is raised. | Spec, one case per row |
| 4 | Story chain order | With the test rows: `Part2` before `Part1` gives `PrerequisiteMissing` and changes nothing. `Part1`, then `Part2` succeed. | Spec with the Step 3.3 table |
| 5 | Last part and Complete | `Part3` (needs `Part2` and day 1) grants `Story.Complete` in the same call, and two messages arrive in order: `Part3`, then `Story.Complete`. | Spec with a message listener. A bare test world has no `UTimeSubsystem`, so `readDaysPassed` answers 0 and the real `Part3` row gives `TooEarly` (test 7). Use a copy of the table with `minimumDays` 0 on `Part3`, or run it in a PIE world and move the clock with `Awaken.Time.SetDay 1` |
| 6 | Unknown story tags | A story tag with no row gives `UnknownStoryPart`. A direct grant of `Progression.Story.Complete` gives `UnknownStoryPart`. | Spec |
| 7 | Minimum days | With no Time subsystem (a bare test world) `readDaysPassed` returns 0 and `Part3` gives `TooEarly`. With Time running, day 0 gives `TooEarly` and the minimum day itself is allowed (inclusive). | Spec for the first case; PIE with the built `Awaken.Time.SetDay N` for the second (it moves the clock forward only, so run `SetDay 1` after the first check) |
| 8 | No table | With no `Story Chain Table` assigned, a story grant gives `NotReady` with an `Error` log, and a Blueprint grant still works. | Spec |
| 9 | Chain checker | One bad table gives exactly one log line per problem, not per row: an empty part tag, a duplicate part, a self-prerequisite, a missing prerequisite (also when it sits in the middle of a chain), a loop of any length, two last parts. A good table, and an empty table, give none. | Spec with hand-made tables |
| 10 | Messages | One message per tag that really enters the set. None for a refusal, an `AlreadyUnlocked`, seeding or restoring. | Spec with a listener |
| 11 | Peaceful | With `readUnlockEverything` returning true: every leaf of the three roots is unlocked, no `Progression.Story.*` tag, no `Progression.Discovery.*` tag, no grouping tag (such as `Progression.Blueprint.Building`), and no message. | Spec with a temporary `true` |
| 12 | Save round trip | `getSnapshotForSave`, then `restoreFromSnapshot` into a fresh component: the two sets are equal tag for tag. A name that is not a tag is skipped and named once. A snapshot from an unseeded component is not written (the participant returns false). | Spec on the component, plus Save's generic round-trip test #6 |
| 13 | Blueprint nodes | A Blueprint widget calls the three nodes. On a guest, Grant Unlock returns `NotAuthority`. *Listen For Gameplay Messages* receives the payload. | A test widget Blueprint |
| 14 | Late join | A client joins a world with unlocks, sees them all and gets **no** messages. The host then grants one, and the client gets exactly one. A world with an **empty** set behaves the same: the first real grant after the join is announced, not swallowed. | Two-process PIE, a listen server and one client |
| 15 | Co-op sharing | A guest triggers a discovery volume: the host and every client get the unlock. A guest in a story volume changes nothing (B15). | Two-process PIE with a B15 volume |
| 16 | Peaceful over the network | A Peaceful world's client joins and shows every unlock with no notification burst. | Two-process PIE with the Peaceful stub on |
| 17 | Peaceful restore joins new unlocks | With `readUnlockEverything` returning true, restore a snapshot that lacks one Blueprint, Recipe or Ability tag that exists in the tag list. After the restore that tag is unlocked, no story tag was added, and no message was raised. With it returning false, the same snapshot restores exactly as saved. | Spec with a hand-made snapshot and a temporary `true` |
| 18 | The starting set joins a saved world | Restore a snapshot that does not hold a tag of `DA_StartingUnlocks`: after the restore that tag is unlocked, nothing else was added, and no message was raised. A tag the file already holds is untouched. | Spec with a hand-made snapshot. Automated: `Awaken.Progression.StartingSetOnRestore` |
| 19 | Discovery tags | A tag below `Progression.Discovery` is granted and announced like any unlock. The root itself gives `InvalidTag`. `getEveryUnlockTag()` (and so the Peaceful grant and `Awaken.Unlock.All`) never holds a `Progression.Discovery` tag. | Spec. The root and the bulk-grant checks are automated; the grant itself runs if you add the content tag `Progression.Discovery.NPC.TestSurvivor` |
| 20 | Story grants on Peaceful | With `readQuestsEnabled` returning false: every story grant gives `QuestsDisabled`, also with no table assigned, a Blueprint grant still works, and nothing changes. | Spec with a temporary `false` |
| 21 | Abilities follow unlocks | A loadout entry gated by tag T is not granted at spawn. `Awaken.Unlock.Grant T` on the host gives the ability to every player on the host. A player who joins after the grant, and a player in a world loaded or seeded with T already in the set, has it at spawn. | PIE for the host, then two-process PIE for the late joiner |

**What the automated file covers.** `Private/ProgressionFramework/Tests/ProgressionFrameworkTests.cpp` needs no world: one bare actor owns one bare component (a transient actor has authority). It registers six tests under `Awaken.Progression`: `Refusals` (tests 2 and 3 except the guest case, and the Discovery root of test 19), `StartingSet` (1), `StartingSetOnRestore` (18), `StoryChain` (4, 6, and the first case of 7), `EveryUnlockTag` (the selection of 11, and the bulk-grant check of 19) and `SaveRoundTrip` (12). A test whose content tag or `DA_StoryChain` is missing skips itself with a warning. Not in the file, so done by hand or in PIE: 5, the second case of 7, 8 (needs an expected Error line), 9 (needs the log), 10, 13 to 17, 20 and 21.

By hand, once per build until it is boring: unlock something, save at a Save Point, quit to the menu, load, and confirm the unlock is still there and no notification appears.

## Files to create

Layout per Doc02 §20.3 and the §20.7 checklist: all five category folders are shown. The three this framework does not use hold no file.

```
Public/ProgressionFramework/
    00Enums/                         (not used: no enums)
    01Structs/S_ProgressionFramework.h
    02Tags/T_ProgressionFramework.h
    03Interfaces/                    (not used: no interfaces)
    04Delegates/                     (not used: the one broadcast is a Gameplay Message, Doc02 §11)
    DA_StartingUnlocks.h
    ProgressionComponent.h
    ProgressionSaveParticipant.h
    ProgressionBlueprintLibrary.h

Private/ProgressionFramework/
    02Tags/T_ProgressionFramework.cpp
    ProgressionComponent.cpp
    ProgressionSaveParticipant.cpp
    ProgressionBlueprintLibrary.cpp
    ProgressionCheatCommands.cpp                (non-shipping dev commands, Dev Tools and Testing)
    Tests/ProgressionFrameworkTests.cpp         (automated tests, Step 11.3)

Content (editor):
    /Game/Progression/Data/DA_StoryChain        (DataTable, row struct S_StoryChainRow)
    /Game/Progression/Data/DA_StartingUnlocks   (Data Asset)

Edited:
    GameFrameworkClassTable/AwakenGameState.h/.cpp   (add progressionSave and getProgressionSave, Step 11.1)
    GameFrameworkClassTable/AwakenGameMode.cpp       (TEMPORARY seeding block in StartPlay, removed when B06 exists)
    GameFrameworkClassTable/AwakenPlayerState.h/.cpp (listener, EndPlay and the catch-up, Step 11.2)
    GS_AwakenGameState (Blueprint)                    (assign the two assets)
    TheAwaken.Build.cs   (nothing to add: the modules are already listed)
    ClassTable/Stubs/ProgressionComponent.h/.cpp      (delete if still present)
```

**Doc02 §20.7 checklist.** No PascalCase variable or function declared by the project. The only PascalCase project-side names are the log category `LogAwakenProgression` (Doc B22 §3.6) and the parameter `OutLifetimeProps` (forced by the replication macros, §20.5); all are named as exceptions in "Doc02 §20 at a glance". No `b` prefix and no `in` or `out` prefix on any variable the project names. Structs are `FS_`, tag variables `T_`, and the framework uses no enums, interfaces or delegates, so `00Enums`, `03Interfaces` and `04Delegates` are listed above as not used and hold no file. Enum values: none. Every block uses `){`, `}` alone on its line, `}else{` and always-present braces. Names Unreal forces are listed in Step 4.2 and Step 9.2 (the `_Implementation` suffix).

## Open items

These are the points this guide could not settle from the spec set alone. None of them blocks starting.

1. **PROPOSED items to log in the Index** (Doc00 §2.6): the function library and `DA_StartingUnlocks` (you approved them in this session), and my decisions 5 to 20 in the table at the top. Until they are in the Index, R06 §10 (Files to Create) still lists only the component and the tags. When you approve them, R06 also needs: the result type on `grantUnlock`, the story rules of decisions 7 to 9, `seedNewWorld`, and the Blueprint surface.
2. **`DA_` versus DataTable naming.** `DA_StoryChain` is a DataTable, but Doc02 §2 gives `DA_` to Data Assets, and Localization already names a table `DT_ReasonText`. The name is kept because R06 §3.1a, R11 §3.7 and B15 cite it. If you rename it to `DT_StoryChain` later, only the asset and those documents change, because the component holds a soft reference and no code uses the name.
3. **Eight new tags and one new root.** `Progression.FailReason.NotAuthority`, `NotReady`, `InvalidTag`, `AlreadyUnlocked`, `UnknownStoryPart`, `PrerequisiteMissing`, `TooEarly`, `QuestsDisabled` and the root `Progression.Discovery` are PROPOSED. They need Tag Registry entries and a line in R06 §6 before anyone relies on the names. Localization needs a reason text key for each one that a player can see (`DT_ReasonText`), which in practice is none of them: a story refusal is never shown, it is only logged.
4. **Story-tag rules R06 does not state** (decision 7): a story tag with no row is refused, and `Progression.Story.Complete` cannot be granted directly. Confirm both. The alternative for the first is to allow a story tag that has no row, which would skip the order check entirely.
5. **The starting set reaches saved worlds too. Decided and built** (decision 19, approved by you). `restoreFromSnapshot` joins `DA_StartingUnlocks` into the restored set with `addStartingTags()` (Step 9.1). The cost is that the starting list is now a standing rule: a tag in it is in every world. Test 18 covers it. A Peaceful world is covered as well, by its own rule (decision 16, open item 15).
6. **Who calls `seedNewWorld`.** B06 owns new-game and Continue. B13 §3.5 applies the difficulty "at a new game, and at Continue of a never-saved slot", and the set needs those two moments and three more: a reload after a death in a never-saved slot (B06 §3.5), Start Again (B17 §3.15) and a World file with no `Progression` record (table in Step 8.1). Confirm the call points with B06's owner and name the function there. B06 §3.4 step 6 now names Time's new-world call (R12-IG14) and `onWorldRestoreFinished` (B19 §4) but still not `seedNewWorld`, so the name stays PROPOSED; Step 8.4 gives the order it must sit in. What Start Again does is decided (B17 §3.15, B20 §3.12: the world returns to its starting state and the Peaceful options stay). How the set gets there is the new B06 path of B20 §3.12. This guide expects that path to give the new world a new GameState and call `seedNewWorld` on it (Step 8.1). If it keeps the GameState instead, the component needs a host-only reset, which this guide does not have because R06 has no revoke. Confirm with B06's owner.
7. **Two swap points left.** `readDaysPassed` now calls the built Time subsystem (Step 5.2). `readUnlockEverything` and `readQuestsEnabled` (both Difficulty, B13) are still stubs until that framework is built, one function each with the real code in a comment. R12 §3.3a (Index A106, Q-S3-05) settles what `DaysPassed` is on the first day: it starts at 0, and the first 05:00 after the world starts is the first new day, so a `minimumDays` of 1 means "after the first 05:00". A row's `minimumDays` is compared inclusive (Doc02 §19.9, Index A103).
8. **Helper NPCs and discoveries. Decided and built** (decisions 11 and 17, approved by you). Discovery tags live under a fifth root, `Progression.Discovery` (`.NPC.*`, `.Location.*`), which `grantUnlock` accepts and the Peaceful bulk grant leaves out. Helper NPCs need no tag: on Peaceful, Spawn places every friendly NPC at the start from the difficulty profile (`FriendlyNPCRespawnRule` `AllAtStart`, B13 §3.2 and R14 §3.6). Still to do outside this guide: add the root to R06 §6 and the Tag Registry (item 3), and make B15 and R14 name `Progression.Discovery.*` as the discovery tag.
9. **Story parts on Peaceful. Decided and built** (decision 18, approved by you). `grantUnlock` refuses a story part with `Progression.FailReason.QuestsDisabled` when `readQuestsEnabled()` is false (Step 5.2). The function returns true until Difficulty (B13) exists, so nothing is refused yet. When B13 is built, replace its body with the real read (the code is in the comment). Test 20 covers it.
10. **The host-only rule for story parts** (R06 A87) is in the callers. B15 checks that the host entered the volume and R11 uses HostOnly trees. Confirm both do, because `grantUnlock` accepts a story grant from any code on the host.
11. **Save.** Settled. Save is built and Doc02-style, and Step 9.2 uses its real names (`USaveParticipantComponent`, `saveKey`, `scope`, `snapshotVersion`, camelCase overrides). What stays open is only B06's side: it must call `restoreWorldParticipant("Progression")` at World step 12 (B06 §3.6) and then `seedNewWorld` when the set is still unseeded (Step 8.4). A Progression save file written under the earlier revision keeps loading, because the key `Progression` and the struct `FS_ProgressionSaveRecord` did not change.
12. **Doc B22.** `UAwakenCheatManager` exists as a shell and does not mention any framework yet; the built Time framework registers its `Awaken.Time.*` commands directly with the console in `TimeCheatCommands.cpp` (non-shipping) and says to move them behind the cheat manager when B22 builds it. This guide's commands follow the same pattern and are written (`ProgressionCheatCommands.cpp`, printed in Dev Tools and Testing). B22's dev commands map to this framework like this: `Awaken.Unlock.All` loops `getEveryUnlockTag()` and calls `grantUnlock` for each, `Awaken.Unlock.Grant tag` calls `grantUnlock` for one tag, and `Awaken.Story.SetPart N` calls `grantUnlock` for parts 1 to N in order, as the host. B22 §3.6's log table already names `LogAwakenProgression`, which this guide defines. B22's build-time data check (Doc02 §19.8, Index A110) does not yet include the story chain rules of Step 5.3. Those same rules should fail the build, not only log at runtime.
13. **Replication size.** The whole container is sent again each time it changes. Tags travel as compact indexes, so this is small, but the Peaceful set is the largest one and nobody has measured it. Tag indexes also assume the host and the client have the same tag list; B05's build and content hash check at join is what guarantees that.
14. **Component or subsystem.** Doc02 §19.1 says "the subsystem is the API, the carrier is the state", but R06 §2 and B19 §3.1 name only the component, so the logic is on it (decision 4). If you want the split later, the library hides it from Blueprints, and C++ callers use `findProgression`, so a split changes one lookup function.
15. **Peaceful worlds and tags added after release.** R06 §3.3 says every Blueprint, Recipe and Ability unlock is available from the start on Peaceful. The bulk grant runs once, when the world is seeded, and a restore replaces the set with what the file says (item 5). A blueprint, recipe or ability tag added in a later patch is therefore missing from an existing Peaceful world, and Peaceful can never be switched to or from (B13 §3.5), so starting over is the only other way to get it. **Decided (PROPOSED decision 16, approved by you) and built in Step 9.1:** a silent union of the saved set with `getEveryUnlockTag()` at restore when `readUnlockEverything()` is true (the difficulty is restored at B06 §3.6 step 2, before this set at step 12). It does nothing until Difficulty exists (Step 8.3). Test 17 covers it.
16. **Story tags on the notification channel.** `Progression.UnlockGranted` carries every tag that enters the set (Step 7), as B15 §3.2 needs for its re-check. R06 §7 names the listener only as "UI ('New Blueprint Learned' notification)". Confirm with B17 §3.8 that the notification shows Blueprint, Recipe and Ability tags only, or give story tags their own presentation. No text is built from a story tag today (R06 A89).
17. **Ability wiring in the other documents.** The PlayerState listener and the catch-up (Step 11.2, decision 20) are not in R04 or R06. When you approve decision 20, add the listener to R06 §7 (the list of listeners of `Progression.UnlockGranted`) and a line to the Ability guide's A5 step 1, so the next person who reads A5 knows who calls `onUnlockGranted`.

## Verify on 5.8

The places most likely to need a fix on the first compile, and what to confirm. **The code compiled and built on Oct 25, 2026**, so every "Compiles" below is settled. A "Run" entry is something the build cannot prove; it needs a running game.

| Item | Step | What to confirm | Status |
| --- | --- | --- | --- |
| `UGameplayMessageSubsystem::RegisterListener`, `BroadcastMessage`; header `GameFramework/GameplayMessageSubsystem.h`; module `GameplayMessageRuntime` | 7, 11.2 | Header path and listener signature. | Compiles. The component broadcasts, and `AwakenPlayerState` listens with the `TFunction` overload. Run: tests 10 and 21 |
| `UGameplayTagsManager::RequestGameplayTagChildren` | 8 | That it returns every explicitly defined descendant, and not the tag you ask about. | Compiles. Run: test 11 (automated: `EveryUnlockTag`) |
| Range-based `for` over a `FGameplayTagContainer` | 7, 8, 9 | That the container supports it in 5.8. | Compiles |
| `UDataTable::GetAllRows<T>(const TCHAR*, TArray<T*>&)` | 5 | Signature and the error it logs when the row struct does not match. | Compiles. Run: test 8 |
| `meta = (Categories = "Progression.Story")` on a `FGameplayTag` and on a `FGameplayTagContainer` | 3 | That it filters the tag picker in 5.8. | Compiles. Check in the editor: the picker of `DA_StoryChain` shows story tags only |
| `UWorld::GetGameState()` | 4 | Return type `AGameStateBase*`. | Compiles |
| The export macro in front of `UE_DECLARE_GAMEPLAY_TAG_EXTERN(...)` | 2 | The export macro position. | Settled: omitted, as in every built tag header of the project (Step 2) |
| `DOREPLIFETIME_CONDITION` on private members of a component, and a component added in a GameState Blueprint replicating | 4 | That the set reaches a client. | Compiles. Run: test 14 |
| `OnRep_` is not called on the host for a C++ write | 7 | That the host announces through `announce` and does not announce twice. | Run: test 10 |
| `FInstancedStruct` in a `SaveGame` property, include `StructUtils/InstancedStruct.h` | 9 | Already in use by the built Save and Time code. | Compiles |
| `OutLifetimeProps` as the parameter name of `GetLifetimeReplicatedProps` | 4 | That the file compiles. | Compiles |
| `UActorComponent::GetNetMode()`, `ENetMode`, `NM_Standalone`, `NM_Client` | 4 | That they are visible through the includes of Step 4.2. | Compiles, with `Engine/EngineBaseTypes.h` included explicitly |
| The game-instance lookup in `announce`, and `UWorld::SetGameInstance` in a test world | 7, 11.3 | That a test world with a game instance reaches `UGameplayMessageSubsystem`. | Run: tests 5 and 10 |
| `FGameplayTag::RequestGameplayTag(name, false)` | 9 | That an unknown name returns an invalid tag without an engine error. | Compiles. Run: test 12 (automated: `SaveRoundTrip`) |
| The row-structure name in the Create Data Table dialog | 3 | That a C++ `FS_StoryChainRow` shows as `S_StoryChainRow`. | Check in the editor |
| `FObjectPropertyBase::SetObjectPropertyValue_InContainer` and `FindFProperty`, used by the automated tests to set private members | 11.3 | That the test file compiles. | Compiles |

## Dev Tools and Testing

Doc B22 §3.10 asks every implementation guide to end with this section. The commands, log categories and tiers below are B22's (all PROPOSED there). Doc B22 is not built yet (`UAwakenCheatManager` is a shell that does not mention any framework). This section names what each command calls. The built Time framework shows the interim pattern: its commands are standalone console commands in a non-shipping file (`TimeCheatCommands.cpp`), so moving them behind B22's cheat extension later changes only the registration. The Progression commands follow it in `ProgressionCheatCommands.cpp` (printed below). Unlike Time's, they need no `dev…` functions: the component's public functions are enough. A command typed on a client does nothing there until B22's cheat manager forwards it to the host. One command is added by this guide (decision 15).

### Commands

Rules from B22 §3.2: a command runs on the host, goes through the owner's public functions, writes one line to `LogAwakenProgression` with its result (and the reason tag when it was refused), and never saves.

| Command | Runs | What it does and what it calls |
| --- | --- | --- |
| `Awaken.Unlock.All` | Host | Loops `getEveryUnlockTag()` and calls `grantUnlock` for each tag. It takes no `Progression.Discovery` tag (decision 17). These grants announce, which is right for a command run mid-game (the Peaceful grant at seeding is silent). Safe to repeat: a tag already in the set answers `AlreadyUnlocked`. Logs how many were granted. |
| `Awaken.Unlock.Grant tag` | Host | Calls `grantUnlock(tag)` and logs the result, with the reason tag when refused. This is the command that puts the framework in the situation most likely to break: a story part out of order, a root, an unknown tag, a tag twice, a grant before the set is seeded. |
| `Awaken.Story.SetPart N` | Host | Calls `grantUnlock` for `Progression.Story.Part1` to `PartN` (the names R06 §6 gives), in order, and stops at the first refusal, which it logs. A part that is already unlocked is not a refusal. It does not skip a day gate: use `Awaken.Time.SetDay` first. Time is built, so a part with a minimum day answers `TooEarly` until the clock reaches that day. |
| `Awaken.Unlock.List` (PROPOSED, decision 15) | Local (read) | Logs every tag in this machine's set, and the count. The two-player check below uses it to compare what the host holds with what a client holds. |

**Source:** `Private/ProgressionFramework/ProgressionCheatCommands.cpp`

```cpp
// Non-shipping dev commands of the Progression guide (section "Dev Tools and Testing").
// NOT in the guide's code: the guide describes these four commands in a table only. Written from that table, in the pattern of
// TimeCheatCommands.cpp: they register straight with the console and use only the component's public functions, so nothing else changes.
// When Doc B22's cheat manager exists, move the registration there. Delete this file to remove the commands.
// B22 3.2: a command runs on the host, goes through the owner's public functions, logs one line with its result, and never saves.
#include "ProgressionFramework/ProgressionComponent.h"

#if !UE_BUILD_SHIPPING

#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/IConsoleManager.h"

namespace{
    UProgressionComponent* progressionOf(UWorld* world){
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return gameState != nullptr ? gameState->FindComponentByClass<UProgressionComponent>() : nullptr;
    }

    const TCHAR* roleOf(const UWorld* world){
        const ENetMode netMode = world->GetNetMode();
        if(netMode == NM_Standalone){
            return TEXT("Offline");
        }
        if(netMode == NM_Client){
            return TEXT("Client");
        }
        return TEXT("Host");
    }

    // For the commands that change the set. A client does nothing until B22's cheat manager forwards the command to the host.
    UProgressionComponent* hostProgressionOf(UWorld* world, const TCHAR* command){
        UProgressionComponent* progression = progressionOf(world);
        if(progression == nullptr){
            UE_LOG(LogAwakenProgression, Warning, TEXT("%s: there is no Progression component (no GameState yet)."), command);
            return nullptr;
        }
        if(world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenProgression, Warning, TEXT("[Client] %s ignored: run it on the host."), command);
            return nullptr;
        }
        return progression;
    }

    // "granted", or the Progression.FailReason.* tag of the refusal.
    FString outcomeOf(const FS_ProgressionResult& result){
        return result.success ? FString(TEXT("granted")) : result.failReason.ToString();
    }

    bool isAlreadyUnlocked(const FS_ProgressionResult& result){
        return result.failReason.MatchesTagExact(T_Progression_FailReason_AlreadyUnlocked.GetTag());
    }

    FAutoConsoleCommandWithWorldAndArgs cmdUnlockGrant(TEXT("Awaken.Unlock.Grant"), TEXT("Awaken.Unlock.Grant <tag>. Host. Calls grantUnlock for one tag and logs the result, with the reason tag when it was refused."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(args.Num() < 1){
                UE_LOG(LogAwakenProgression, Warning, TEXT("Usage: Awaken.Unlock.Grant <tag>"));
                return;
            }
            UProgressionComponent* progression = hostProgressionOf(world, TEXT("Awaken.Unlock.Grant"));
            if(progression == nullptr){
                return;
            }
            // A name that is not a tag gives an empty tag on purpose: grantUnlock refuses it with InvalidTag, one of the cases this command exists to try.
            const FGameplayTag tag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
            const FS_ProgressionResult result = progression->grantUnlock(tag);
            UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Awaken.Unlock.Grant '%s': %s"), roleOf(world), *args[0], *outcomeOf(result));
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdUnlockAll(TEXT("Awaken.Unlock.All"), TEXT("Awaken.Unlock.All. Host. Calls grantUnlock for every Blueprint, Recipe and Ability leaf tag. These grants announce. Safe to repeat."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UProgressionComponent* progression = hostProgressionOf(world, TEXT("Awaken.Unlock.All"));
            if(progression == nullptr){
                return;
            }
            const FGameplayTagContainer everything = progression->getEveryUnlockTag();
            int32 granted = 0;
            for(const FGameplayTag& tag : everything){
                const FS_ProgressionResult result = progression->grantUnlock(tag);
                if(result.success){
                    granted++;
                }else if(!isAlreadyUnlocked(result)){
                    UE_LOG(LogAwakenProgression, Warning, TEXT("[%s] Awaken.Unlock.All: '%s' refused (%s)."), roleOf(world), *tag.ToString(), *outcomeOf(result));
                }
            }
            UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Awaken.Unlock.All: %d granted, %d tags in the list."), roleOf(world), granted, everything.Num());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdStorySetPart(TEXT("Awaken.Story.SetPart"), TEXT("Awaken.Story.SetPart N. Host. Grants Progression.Story.Part1 to PartN in order and stops at the first refusal. Does not skip a day gate: use Awaken.Time.SetDay first."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(args.Num() < 1){
                UE_LOG(LogAwakenProgression, Warning, TEXT("Usage: Awaken.Story.SetPart N"));
                return;
            }
            UProgressionComponent* progression = hostProgressionOf(world, TEXT("Awaken.Story.SetPart"));
            if(progression == nullptr){
                return;
            }
            const int32 lastPart = FCString::Atoi(*args[0]);
            for(int32 part = 1; part <= lastPart; part++){
                const FString partName = FString::Printf(TEXT("Progression.Story.Part%d"), part);
                const FGameplayTag tag = FGameplayTag::RequestGameplayTag(FName(*partName), false);
                const FS_ProgressionResult result = progression->grantUnlock(tag);
                if(result.success || isAlreadyUnlocked(result)){
                    continue;   // a part that is already unlocked is not a refusal
                }
                UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Awaken.Story.SetPart %d stopped at '%s': %s"), roleOf(world), lastPart, *partName, *outcomeOf(result));
                return;
            }
            UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Awaken.Story.SetPart %d: done."), roleOf(world), lastPart);
        }));

    // Local read command: works on every machine, so the two-player check can compare the host's set with a client's.
    FAutoConsoleCommandWithWorldAndArgs cmdUnlockList(TEXT("Awaken.Unlock.List"), TEXT("Awaken.Unlock.List. Logs every tag in this machine's unlocked set, and the count."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            UProgressionComponent* progression = progressionOf(world);
            if(progression == nullptr){
                UE_LOG(LogAwakenProgression, Warning, TEXT("Awaken.Unlock.List: there is no Progression component (no GameState yet)."));
                return;
            }
            TArray<FGameplayTag> tags;
            progression->getAllUnlocked().GetGameplayTagArray(tags);
            tags.Sort([](const FGameplayTag& left, const FGameplayTag& right){
                return left.ToString() < right.ToString();
            });
            UE_LOG(LogAwakenProgression, Log, TEXT("[%s] Awaken.Unlock.List: %d unlocked, ready: %s."), roleOf(world), tags.Num(), progression->isReady() ? TEXT("yes") : TEXT("no"));
            for(const FGameplayTag& tag : tags){
                UE_LOG(LogAwakenProgression, Log, TEXT("[%s]   %s"), roleOf(world), *tag.ToString());
            }
        }));
}

#endif
```

The three commands that change the set refuse to run on a client and say so in one Warning line. `Awaken.Unlock.List` runs everywhere. An unknown tag name gives an empty tag on purpose, so that `Awaken.Unlock.Grant` shows the `InvalidTag` refusal.

### Debug view

None. B22 §3.5 lists no Progression view, and the set is a flat list that `Awaken.Unlock.List` prints. A view would have nothing to draw in the world.

### Log category

`LogAwakenProgression` (B22 §3.6), declared in Step 4. Every line starts with the role of the machine, `[Host]`, `[Client]` or `[Offline]`, taken from `roleName()` (Step 4.2). The Log-level line for each state change:

| State change | Line | Where |
| --- | --- | --- |
| A tag enters the set on the host | `Unlocked '<tag>'.` (and once more for `Progression.Story.Complete` when the last part adds it) | Step 5.1 |
| A client receives a tag | `Unlocked '<tag>' (received from the host).` | Step 7 |
| A client receives its set for the first time | `First sync: N unlocked, no messages raised.` | Step 7 |
| A new world is seeded | `Seeded a new world: N unlocked.` | Step 8.2 |
| A save is restored | `Restored N unlocked from the save (M of them added from the starting set).` | Step 9.1 |

Every refusal logs its reason tag (B22 §3.6). `NotAuthority`, `NotReady`, `InvalidTag`, `UnknownStoryPart` and `QuestsDisabled` are Warning (a request that should not have been sent), a missing story table is Error, `PrerequisiteMissing` and `TooEarly` are Log (R06 §3.1a asks for a refused story grant to be logged), and `AlreadyUnlocked` is Verbose because callers may repeat it.

### Automated tests

The 21 tests of Step 11.3, with B22 §3.7 tiers. Tests 1 to 13 and 17 to 20 are tier 2: each needs a small test world with one actor, or none (the automated file of Step 11.3 uses a bare actor). Tests 14 to 16 and 21 are tier 3 (a listen server and one client). There is no tier 1 test, because the rules live on a component that needs an owner. B22 asks for one test of the normal case, one of a refusal or an edge, and one of save and restore or replication:

| Kind | Test | Tier |
| --- | --- | --- |
| Normal case | 4, story chain order | 2 |
| Refusal | 3, every refusal | 2 |
| Save and restore | 12, save round trip | 2 |
| Replication | 14, late join (including a world with an empty set) | 3 |

### Two-player check (Doc B22 §3.8)

Run it on a listen server with one client, and once in plain offline play.

1. Start a new world and join one client. On the host run `Awaken.Unlock.List`: it shows the starting set. On the client run it too: the same list, the log shows `First sync`, and no notification appeared.
2. On the host run `Awaken.Unlock.Grant` with a blueprint tag. The client must show exactly one notification, one `Unlocked ... (received from the host)` line, and the tag in its list.
3. Join a second client afterwards. It must show every unlock and raise no notification.
4. Repeat steps 1 and 2 on a world whose starting set is empty (an empty `DA_StartingUnlocks`). The first grant after the client joined must be announced, not swallowed.
5. On the client, type `Awaken.Unlock.Grant` with a tag. With B22's cheat manager the command is forwarded to the host (B22 §3.3) and the result is the same as in step 2. Until it exists (like the built Time commands), a client does nothing, so run the command on the host. A Blueprint that calls Grant Unlock on the client gets `NotAuthority`.
6. When Difficulty exists: create a Peaceful world and join a client. It must show every Blueprint, Recipe and Ability unlock, no story tag, and no notification burst.
7. When a loadout entry is gated by a tag (for example Climbing): on the host, `Awaken.Unlock.Grant` that tag and check that the host player gets the ability. Then join a client after the grant: its player has the ability at spawn (Step 11.2, test 21).

### Done when

The four commands run on the host (`Awaken.Unlock.List` on every machine), tests 1 to 21 pass (14 to 16 and 21 need two processes), and the two-player check has been done, offline and on a listen server.

