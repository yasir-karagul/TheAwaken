# Mohamed's delivery of 2026-12-19: integration report

Branch: `yasir`. Integrated on 2026-12-20.

Mohamed sent two folders:

- `TheAwaken/` is a full copy of the `Source/TheAwaken` module (Public, Private, `TheAwaken.Build.cs`, `TheAwaken.cpp/.h`). There is no Config, Content or .uproject change.
- `00DevNotes/` holds 40 step-by-step implementation guides.

## 1. How the delivery was checked

**Code.** Every file in Mohamed's copy was compared with `Source/TheAwaken` (line endings ignored), and each differing file was compared with every earlier git version of the same file.

- 46 files differ, and none of them equals an older version in git. So they are Mohamed's own edits, not stale copies.
- His copy already contains all our latest work: FIX-9, FIX-10, FIX-14, the B20 EOS transport, the K items of 2026-12-12, the B17 HUD warning state (`fe0d68c`), the New Game Setup screen (`8de5a55`) and the R02 craft fix (`f3d39f4`). The only lines his copy removes are lines he replaced on purpose (the seven removed screen tags, the old pause/map code, the old minimap grid defaults).
- 16 files are new. No file of ours is missing from his copy, and `TheAwaken.Build.cs` is unchanged.

So the code was taken over **as delivered**. The module folder is now identical to Mohamed's copy, except for one 4-line rename in our test file `PieceStorageMeasure.cpp`, which the build needed (section 5).

**Guides.** The guides needed a three-way merge, because Mohamed edited **our latest guides with the "Fix pass 2026-12" section taken out**:

- For each guide, the base was the earlier git version closest to Mohamed's copy (following the Dec 11 renames), with and without its fix-pass section. The base was then merged with `git merge-file` (ours = the project's guide, theirs = Mohamed's).
- In **16 guides** Mohamed replaced our fix-pass table with an "**AMENDED Dec 18, 2026 to match the code**" note, and several of them also got the fixes written into their steps or into a new "As built" appendix.
- In **9 guides** (B05, B09, B10, B12, B18, B21, R07, R12, R14) he only removed the fix-pass section and added nothing. Taking that removal would lose the record of FIX-10, OPT-*, SIM-* and the other fix-pass rows.
- **Decision:** our fix-pass sections are **kept in every guide**, and Mohamed's notes and edits are added. Where both touched the top of a guide (8 guides: B02, B04, B16, B19, B20, R08, R13, R16), both blocks are kept: our fix-pass table first, then his AMENDED note(s). No text from either side was lost.
- The 9 guides where he only removed the section are unchanged. Six guides were already identical (B03, B11, B14, B15, R15 and the R01 TestCodes guide). In all, 25 guides change.

## 2. Code: what changed, by framework

### 2.1 Doc B17 UI, HUD and Settings (owner Mohamed): the field tablet (v5), the minimap, the main menu screens

| File | Change |
|---|---|
| `Public/UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h` | New `E_TabletPage` (Blueprints, Map, Settings) and `E_TabletKeyAction` (Ignore, OpenOrSwitch, Lower). |
| `Public/UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h` | New delegate `FD_UITabletPageChanged`. |
| `Public/.../02Tags/T_UIHUDSettingsFramework.h`, `Private/.../02Tags/T_UIHUDSettingsFramework.cpp` | **Removed** seven screen tags: `UI.Screen.ServerInGame`, `Pause`, `StartAgainConfirm`, `Difficulty`, `BuildMenu`, `KnownBlueprints`, `Map`. **Added** `UI.Screen.Tablet`, `UI.HUD.Minimap` and `Reason.UI.TabletPageBlocked`. No code, ini or text asset of the project still names a removed tag. |
| `Public/UIHUDSettingsFramework/LocalUIManager.h`, `Private/.../LocalUIManager.cpp` | The pause menu, the map screen and the build menu become **one screen, `UI.Screen.Tablet`, with a page** kept by the manager. Esc opens Settings, M the Map, B the Blueprints (`blueprintsKeyPressed`, new). The key of the shown page lowers the tablet; another page's key switches the page. New `openTabletPage`, `isTabletOpen`, `getTabletPage`, `onTabletPageChanged`. Pure rules `isTabletPageAllowed`, `isPausePage`, `pickTabletKeyAction`, and one hook `canOpenTabletPage` for D-107 (it allows everything today). Only the Settings page pauses; the HUD hides while the tablet is up on any page; while incapacitated only Settings may open, and Blueprints/Map close. New `getLastJoinFailReason` (set before the join-failed screen opens). Debug view prints the tablet state. |
| `Public/UIHUDSettingsFramework/DA_UIConfig.h` | New `openBlueprintsAction` (IA_OpenBlueprints, the B key), `survivalPollSeconds` (0.5), and the minimap tuning block (range 150 m, texture 64, redraw 4 m, refresh 0.1 s, north yaw, friend ring sizes, rim 0.943, colours, ground colours by tag). |
| `Public/UIHUDSettingsFramework/HUDRootWidget.h`, `Private/.../HUDRootWidget.cpp` | Hunger and thirst are now **read on a timer** (`pollSurvival`, every `survivalPollSeconds`) from `USurvivalMeterComponent`, and fed only when the value or the tier changed. Warning rule split: an element with only a tier limit warns by tier, every other by fraction, so the two feeds no longer switch each other's warning off. Header comment gives the WBP_HUDRoot layout. |
| `Public/UIHUDSettingsFramework/HUDMinimapController.h/.cpp` (new) | The minimap logic (Step 7.13): a helper object the minimap widget creates. Draws the ground picture into one small runtime texture from B21's ground map and water registry, turns the arrow with the view, places friend rings (a far friend is pinned to the rim). `computeMarkerPosition` is pure and tested. |
| `Public/UIHUDSettingsFramework/PlayerMapPositionComponent.h/.cpp` (new) | On the PlayerState: the host writes a quantized pawn position a few times a second, replicated to everyone, so a far friend can be pinned on the minimap. Map hint only, never saved. |
| `Public/UIHUDSettingsFramework/JoinAndHostWidget.h/.cpp` (new) | C++ base of `UI.Screen.JoinAndHost` (Step 12.2.6): server list from `findOpenSessions`, join, password, host. |
| `Public/UIHUDSettingsFramework/ServerRowWidget.h/.cpp` (new) | One server-list row, a `UCommonButtonBase` child (WB_ServerRow is reparented to it). |
| `Public/UIHUDSettingsFramework/ServerLobbyWidget.h/.cpp` (new) | C++ base of `UI.Screen.ServerLobby` (Step 12.2.8): host view (invite link, players, Remove, Ban, Start Server) and the guest's waiting view; refreshes twice a second; closes itself when the lobby ends. |
| `Public/UIHUDSettingsFramework/PlayerRowWidget.h/.cpp` (new) | One player row of the lobby (Remove, Ban). |
| `Public/UIHUDSettingsFramework/JoinFailedWidget.h/.cpp` (new) | `UI.Screen.JoinFailed`: reads the last refusal reason from the manager and shows its text through `DT_ReasonText`. |
| `Public/UIHUDSettingsFramework/NewGameSetupWidget.h`, `Private/.../NewGameSetupWidget.cpp` | D-131: the slot of a new game is chosen at Start, the first free "Slot N" (`findFreeSlotName`, from `FSaveSlotStore::listSlotNames`; an unreadable slot folder still counts as taken). |
| `Private/UIHUDSettingsFramework/DevTools/UIDevCommands.cpp` | `Awaken.UI.Feed hunger/thirst` take a value then a tier; the test path opens the tablet's Settings page instead of the old pause screen; help texts updated. |
| `Private/UIHUDSettingsFramework/Tests/UITests.cpp` | New tests `Awaken.UI.MinimapMarker` and `Awaken.UI.TabletRules`. |
| `Private/UIHUDSettingsFramework/Tests/NewGameSlotNameTest.cpp` (new) | New test `Awaken.UI.NewGameSlotName`. |

### 2.2 Doc B01 Building: families and tiers for the tablet (T-1, T-2, T-3, PROPOSED)

| File | Change |
|---|---|
| `Public/BuildingFramework/DA_BuildingPieceDefinition.h`, `Private/.../DA_BuildingPieceDefinition.cpp` | New `familyId`, `tierNumber` (at least 1), `tabletCategoryTag` (empty = the piece category), `thumbnail`, `technicalDrawing`; `getFamilyId()`. Data check: tierNumber of 1 or more. |
| `Public/BuildingFramework/DA_BlueprintDefinition.h`, `Private/.../DA_BlueprintDefinition.cpp` | The same fields for blueprints. Data check: tierNumber of 1 or more, and **`tabletCategoryTag` is required** for a blueprint. |
| `Public/BuildingFramework/BuildingCatalogSubsystem.h/.cpp` | New struct `FS_BuildTierRef`. The catalog groups definitions into families sorted by tier (`getFamilyTiers`, `getAllFamilyIds`) and records problems (`getTierProblems`: a repeated tier number, a family mixing pieces and blueprints). `resetForTest` clears them. |
| `Public/BuildingFramework/BPC_BuildComponent.h`, `Private/.../BPC_BuildComponent.cpp` | New `getUnlockedTiers(familyId)` and `getBuildableFamilies()`. A locked tier is never returned; the unlock test reads the **live** definition (the "UnlockFix" of 2026-12-17), and a slot-only piece is skipped. |
| `Private/BuildingFramework/BFL_BuildingValidation.cpp` | `Awaken.Build.Validate` reports the tier problems and every blueprint with no `tabletCategoryTag`. |
| `Private/BuildingFramework/Tests/BuildingSpec.cpp` | New "Families and tiers (tablet)" group, five tests. |

### 2.3 Doc B20 Session Lobby: Server Friends (Step 20b, PROPOSED)

| File | Change |
|---|---|
| `Public/SessionLobbyFramework/00Enums/E_SessionLobbyFramework.h` | New `E_FriendStatus` (Online, InAnotherGame). |
| `Public/SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h` | New `FS_FriendEntry`. |
| `Public/SessionLobbyFramework/SessionTransport.h`, `Private/.../SessionTransport.cpp` | New virtual `getOnlineFriends` (base: an empty list). |
| `Public/SessionLobbyFramework/NullSessionTransport.h`, `Private/.../NullSessionTransport.cpp` | `getOnlineFriends` lists the dev friends, sorted. |
| `Public/SessionLobbyFramework/SessionSubsystem.h`, `Private/.../SessionSubsystem.cpp` | New host calls `resetInviteLink` (new secret; old links fail; seated players stay), `getInvitableFriends` (marks friends already seated; an Away slot does not count), `inviteFriend` (only an id the transport listed). New console command `Awaken.Session.ResetLink` (never prints the secret). |
| `Private/SessionLobbyFramework/Tests/SessionServerFriendsTest.cpp` (new) | Tests `Awaken.SessionLobby.ServerFriends` and `ServerFriendsHost`. |

Note: `UEosSessionTransport` (our Step 22) does not override `getOnlineFriends` in this delivery, so with EOS the Invite tab gets the base's empty list. This is on purpose: `ServerFriends` checks that the EOS transport "lists no friends until its SDK part is written". See section 6.

### 2.4 Doc R03 Combat (v1.4) and Doc R07 Character Animation

| File | Change |
|---|---|
| `Public/ItemInventoryFramework/UDA_ItemDefinition.h` | New `explosionRadius` and `explosionDamage` (Weapon / Thrown; names PROPOSED). |
| `Private/CombatFramework/CombatServices.cpp` | OI-14: a thrown item with `explosionRadius` above 0 runs `UCombatLibrary::applyExplosion` where it lands and is spent (no plain impact, no double damage). |
| `Private/CombatFramework/Tests/CombatThrowImpactTests.cpp` | Bomb case added. |
| `Private/CombatFramework/CombatComponentWeapons.cpp` | A melee attack raises `Cosmetic.Event.Combat.Swing`, so other machines play the swing. |
| `Public/.../02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h`, `Private/.../02Tags/T_CosmeticEventsEnvironmentPresentationFramework.cpp` (B21) | New tag `Cosmetic.Event.Combat.Swing`, also in the cosmetic tag list. |
| `Private/CharacterAnimationFramework/AwakenAnimInstance.cpp` (R07) | On `Combat.Swing` from another machine, plays the same random melee attack montage. |

### 2.5 Doc B21 Cosmetic Events and Environment: the minimap's ground data

| File | Change |
|---|---|
| `Public/.../WaterRegistrySubsystem.h`, `Private/.../WaterRegistrySubsystem.cpp` | New bulk call `sampleGroundTypes(center, halfExtent, resolution, northYaw, out)`: a square of ground tags, water first (river/stream, lake, sea), then the ground map. |
| `Public/.../DA_GroundTypeMap.h` | Defaults: cell 500 cm (was 10000), grid 800 x 800 (was 40 x 40), so a lake edge is clean on the minimap. An existing asset keeps its own values: set them in the asset and bake again. |

### 2.6 Doc B19 Class Table and Doc B06 Game Flow

| File | Change |
|---|---|
| `Public/GameFrameworkClassTable/AwakenPlayerState.h`, `Private/.../AwakenPlayerState.cpp` | New default subobject `mapPosition` (`UPlayerMapPositionComponent`). |
| `Private/GameFrameworkClassTable/AwakenPlayerController.cpp` | Binds `openBlueprintsAction` to `blueprintsKeyPressed`. |
| `Private/GameFlowSaveSlotFramework/DevTools/GameFlowDevCommands.cpp` | New dev/support command `Awaken.GameFlow.Unstick` (PROPOSED, B06 Step 11 note): host or standalone only, moves the first local pawn to the nearest usable Save Point, else the game start, with the restore's safe-spot helpers. |
| `Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h` | No content change (end-of-file newline only). |

## 3. Guides: what changed

All 40 guide files in `00DevNotes` map to the 40 guides in `Implementation Guide/` (the "(1)", "_v1.4_progress" and "_v5_1" parts of the names are dropped).

| Guide | Mohamed's change (merged) |
|---|---|
| UIHUDSettings B17 | **v5.1**: the field tablet (Steps 10.10 to 10.19: rules, widgets, Blueprints, Map and Settings pages, Server Friends, themes, `BP_TabletRig`, changes needed in other frameworks); Steps 10.1 to 10.8 marked REPLACED/REMOVED; HUD look v3.9 to v3.13 (rings, no numbers, minimap Steps 7.13 and 7.14); v4 bag and crafting design; the Main Menu work of v3.8.1 (Step 12.2); open flags F-1, F-2 (both closed 2026-12-17); notes that automation tests are deferred until the widgets are built, and a list of editor-data jobs. |
| Combat R03 | **v1.4**: seven cosmetic leaves, the bomb fields (4.3a), the preload (4.3b), the pooled projectile and `UProjectilePoolSubsystem` / `UCombatVisualSubsystem` (D9), other players play the swing (5.2a), new test sections, file list. |
| SessionLobby B20 | Tablet amendment (Start Again dormant, ServerInGame replaced by Server Friends, new Step 20b, D-112 open); "matches the code" amendment (handover, held-life book, SessionWire, friends and links, settings, tests); Appendix X with the as-built headers. |
| GameFrameworkClassTable B19 | New Step 11, the optimization layer as built (wake rule, net rest, net settings, relevance, fan-out router, cut-tree fast array, what the five classes hold now); test code removed. |
| Building B01 | "Matches the code" amendment (D3, D7, D8, FIX-4/5/8/12/13/22/23, SIM-BUILD-001), BU6.1 to BU6.6 amended, new Appendix E; tablet amendment (families and tiers). |
| ItemInventory R01 | "Matches the code" amendment; S11.1, S11.4 (stub removed), S11.5, S11.6 rewritten as built. |
| GameFlowSaveSlot B06 | Both amendments; Step 6 (the cover adapter) rewritten from the code. |
| HarvestCorpse B08 | "Matches the code" amendment; HV10.4 (cut-tree fast array). |
| LoadingScreen B16 | Both amendments; Appendix X (preload, shaders gate). |
| Save R13 | Both amendments (Start Again kept but uncalled); Appendix X (FIX-14). |
| Crafting R02, Cinematic R17, Dialogue R11, AbilityAction R04, CarryEncumbrance B07, Camera B04, NPC R16, Stats R08 | "AMENDED Dec 18, 2026 to match the code" notes and the corrected rows. |
| CheckpointRespawn B02, Difficulty B13, Progression R06, Localization R10, DevTools B22 | Tablet amendments: Start Again removed from the UI (CP9.5 dormant), difficulty chosen only at server creation, new text keys (R10 Step 10.4b), new dev commands and tests in the B22 milestone table. |
| Audio R09, Equipment R05 | Small corrections (one or two lines). |
| B05, B09, B10, B12, B18, B21, R07, R12, R14 | Only the fix-pass section was removed; **not taken** (see section 1). |

## 4. Files changed outside the Source module

| File | Change |
|---|---|
| `Implementation Guide/*_StepByStepImplementationGuide_TheAwaken.md` (25 files) | Merged as in section 3. |
| `Source/TheAwaken/Private/CoopTests/PieceStorageMeasure.cpp` (ours, FIX-22) | The constant `windowSeconds` renamed `measureWindowSeconds`, to fix the unity-build clash (section 5). The only change that was not in the delivery. |
| `Implementation Guide/IMPLEMENTATION_STATUS.md` | Build/test log entry for this delivery. |
| `Implementation Guide/Reports/Mohamed_Delivery_2026-12-19_Integration_Report.md` | This report. |

No Config, Content, `.uproject`, `Build.cs` or tag-registry change was needed: every new tag is native (`UE_DEFINE_GAMEPLAY_TAG`).

## 5. Build and tests

**Build (Editor, Development, `-MaxParallelActions=2`).**

- First try: **failed** with one error, C4459 in `CosmeticEnvironmentMath.cpp`: `declaration of 'windowSeconds' hides global declaration`. Mohamed's 16 new files changed how the unity build groups files, so `CosmeticEnvironmentMath.cpp` (parameter `windowSeconds`) now shares a unit with our `CoopTests/PieceStorageMeasure.cpp` (a file-local constant `windowSeconds`, FIX-22). Neither file is wrong alone.
- Fix: the constant in `PieceStorageMeasure.cpp` is renamed `measureWindowSeconds` (4 lines, our own test file, no change in behaviour).
- Second try: **passes, no warnings.**

**Tests**, headless: `Automation RunTests Awaken.UI+Awaken.SessionLobby+Awaken.Building+Awaken.Combat+Awaken.GameFlow+Awaken.Settings`.

| Group | Pass / run | Notes |
|---|---|---|
| UI | 6/6 | Includes the new `MinimapMarker`, `TabletRules`, `NewGameSlotName`. |
| Session Lobby | 10/10 | Includes the new `ServerFriends` and `ServerFriendsHost`. |
| Building | 7/23 | The 16 failures have **no failed check of their own**. They come from the error logs of missing content in the test world: no difficulty profiles (an ensure in `DifficultySubsystem.cpp:111`) and no survival tuning asset. The five new "Families and tiers" tests are among them, and none of their checks failed. |
| Combat | 3/6 | `DamageTypeTable`, `SelfTest.DamageOrder` and `ThrowImpact` fail because `DT_DamageTypes` is not set (an ensure in `CombatLibrary.cpp:123`) and on the same content logs. The new bomb checks in `ThrowImpact` raised no error. |
| GameFlow | 3/5 | As before: `PositionRoundTrip` and `SafeSpotWorld` fail on the content logs only. |
| Settings | 1/3 | As before: `DA_SettingsConfig` is not set. |

Every error line in the run is one of those content messages: there is no failed `TestTrue` / `TestEqual` anywhere. Not checked: the Building and Combat groups were not run on the code before this delivery, so it was not measured whether their content-log failures are older. The causes (missing difficulty profiles, survival tuning and `DT_DamageTypes`) are older than this delivery. The B17 guide says the designer deferred the run-time tests until the widgets are built, so nothing was tested in a running game.

## 6. Open: editor work and decisions (from the guides and the code)

Editor data (the B17 guide says to do these **after all the widgets are finished**; none needs C++):

1. `DA_UIScreenRegistry`: remove the rows of the seven removed screens (`ServerInGame`, `Pause`, `StartAgainConfirm`, `Difficulty`, `BuildMenu`, `KnownBlueprints`, `Map`) and any old screen Blueprint that uses those tags; add the `UI.Screen.Tablet` row (Screen layer, allowed while incapacitated, pause family). Until this row exists, Esc, M and B open nothing.
2. `IA_OpenBlueprints`: create it, assign it to `openBlueprintsAction` in `DA_UIConfig`, map the B key.
3. `DT_ReasonText`: a row for `Reason.UI.TabletPageBlocked`, and its text in the String Table.
4. Every blueprint asset needs `tabletCategoryTag` (Property Matrix bulk edit, existing `Building.Category.*` tags), or `Awaken.Build.Validate` reports it.
5. `DA_GroundTypeMap` asset: set cell 500 / grid 800 x 800 and bake again (an existing asset keeps its old 10000 / 40 x 40).
6. The widgets: `W_Tablet` and its pages, the minimap widget (`HUDMinimapController`), `WB_ServerRow`, `W_PlayerRow`, `W_JoinAndHost`, `W_ServerLobby`, `W_JoinFailed`, their Class Defaults (row classes), and the text keys of R10 Step 10.4b.

Decisions and follow-ups:

- **EOS friends list:** `UEosSessionTransport` has no `getOnlineFriends` override, so the Invite tab is empty with EOS (it works with the Null transport's dev friends). Our EOS transport already fetches Epic and Steam friends for `isFriendOfHost` (Step 22, refreshed every `friendListRefreshSeconds`), so the override can reuse that set. The `ServerFriends` test's EOS check must then change with it.
- Open designer points named by the guides: D-107 (does the tablet need the Map item), D-112 (single-player exit entry), T-2 (final category list), the bomb field names (R03 v1.4, PROPOSED).
- Start Again: removed from the UI only. `USaveSubsystem::startAgain`, `UCheckpointSubsystem::resetForNewCharacter` and the R06 seeding rule stay in code, uncalled by the UI.
