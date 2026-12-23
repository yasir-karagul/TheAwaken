# The Awaken — UI, HUD and Settings Framework (Doc B17)
# Step-by-Step Implementation Guide (UE 5.8, C++ module TheAwaken)

**Current version: v5.1 (2026-12-17) = v5 (2026-12-16) plus the Main Menu work of v3.8.1 (merged, see the v5.1 edits), and the OPEN FLAGS below.** Older version note: **Guide version:** v3.1 (v3 plus the correction that **keeps the Reference Project's proven settings code and Blueprints as built**: `ProjectGameUserSettings.cpp` ported line by line, the Graphics, Audio and Controls Blueprint panels wired node by node, the real preset values; every change is listed in `UI_HUD_Settings_Guide_v1_to_v2_ChangeReport.md`, `UI_HUD_Settings_Guide_v2_to_v3_ChangeReport.md` and `UI_HUD_Settings_Guide_v3_to_v3.1_ChangeReport.md`, project rule: every change to a guide goes in a separate change report)
**Written from:** `TheAwaken_DocB17_UIHUDSettingsFramework_ImplementationSpec.docx` (all amendments through Index A115 and the Doc R12 guide-review amendment), read together with Doc00 (Constitution), Doc02 (Conventions, section 20 code style), Docs B16, B18, B19, B20, B22, R10, R12 and the Tag Registry from `Framework_v9.zip`.
**Status of this guide:** everything the spec marks PROPOSED stays PROPOSED here and is labelled so. Where this guide adds an implementation choice that the spec does not state, it is labelled **GUIDE CHOICE (PROPOSED)** and listed in Appendix D for the designer to approve or change. Nothing is decided silently (Doc00 2.6, 2.8).

**v3.2 edits (2026-12-08):** the Options panels have **no description or preview column** (designer's word; the documentation hub's Section 3 is correct). `W_OptionPanel` is rewritten to match the hub page and wired node by node (Step 13.17). Decisions D-37 and D-38 in Appendix D.

**v5.1 edits (2026-12-17): MERGE OF THE MAIN MENU WORK.** v5 (HUD, bag, field tablet) and the Main Menu guide v3.8.1 were two branches of v3.8 and neither contained the other. This version is v5 with the Main Menu work added. **(1)** Step 12.2 is replaced by the v3.8.1 text (the old v5 text still said "New Game is offered only on an empty slot"): Steps 12.2.0 to 12.2.8 with the build status, the AS BUILT notes and the NOT DONE lists; 12.2.7 and 12.2.8, which stood after Checkpoint 12 in v3.8.1, now stand before Step 12.3, followed by the `W_MainMenu` notes (AS BUILT, the Load Game decision, the handlers and `OpenMenuScreen`, the Load Game plan). **(2)** The twelve Main Menu decisions D-68 to D-79 of v3.8.1 are **renumbered D-119 to D-130** (Appendix D), because D-68 to D-79 are HUD decisions in this guide; every reference inside the moved text was renumbered. **(3)** Appendix C gets the Main Menu text keys (all PROPOSED, **not added to `ST_UI` yet**). **(4)** **Open flag F-1 is corrected but stays OPEN:** `W_PlayerRow` and `W_ServerLobby` are built (Player mode only), so the sentence "no Blueprint built yet" was wrong; `W_PlayerRow` is marked NOT FINISHED and the differences from the tablet preview are written down (Step 10.15). **(5)** One note on `GetSelectedIndex` of `W_OptionCycle` (Step 13.18.2), one checklist bullet for the slot screen (Checkpoint 13), and one sentence on the hub page count (12.2.0). Nothing of the HUD, bag, tablet or Options text is changed. The change is listed in `UI_HUD_Settings_Guide_v5_to_v5.1_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**Main Menu edits of v3.8.1 (2026-12-13 to 2026-12-17), carried over unchanged except the decision numbers:** work on the six Main Menu widgets starts, in the designer's order (**W_SlotSelection, W_NewGameSetup, W_JoinAndHost, W_JoinFailed, W_ServerLobby, and `W_MainMenu` last**, D-119). `WB_SlotRow` is **built and graph-checked** (`Populate`, `ResolveKey`, the click override; one fault found and fixed). `W_SlotSelection` has its **design settled; three functions are built and graph-checked (`RefreshSlots` and `OnRowPicked` correct after one fix, `UpdateButtons` correct after one fix)**, the rest is not built. New **Step 12.2.1 to 12.2.3** (AS BUILT, the plan, and a **NOT DONE YET list that is kept current**), Appendix C (new text keys, **not added to `ST_UI` yet**) and Appendix D (D-119 to D-125). **Three designer decisions are written into the Step 12.2 slot-selection bullet, which is rewritten** (no placeholder slots, New Game always on, a generic delete question). The change is listed in `UI_HUD_Settings_Guide_v3.8_to_v3.8.1_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v5 edits (2026-12-16): THE FIELD TABLET.** The pause menu, the map screen, the build menu, the known-blueprints screen and the in-game server widget are **replaced by one 3D in-world field tablet** with three pages: **Blueprints** (left), **Map** (middle) and **Settings** (right, the old pause menu). New **Step 10.10 to 10.19** describe it in full (rules, widgets, groups, pages, themes, 3D actor, deletions, tests); Steps 10.1 to 10.5, 10.7 and the known-blueprints part of 10.8 are rewritten; Steps 2.1, 2.3, 4.1, 5.2, 5.3, 5.5, 5.6 and 9.1 change; Appendix A items 6, 9, 11 and 12 are changed; test 4, 7 and 9 and the two-player checks change; Appendix D gets **D-101 to D-118** and the cross-document list in the new **Appendix G**. **Decided with the designer in v5:** Start Again is **removed**; Difficulty is chosen **only when the server is created** (it is removed from the in-game UI and nothing in game shows it); a **Restart Checkpoint** was proposed and **dropped**; tiers (UI word **Variants**) are separate definitions grouped by a family id, locked tiers are **never shown**, a higher tier is a **fresh build**; the bottom-right button is **Build**; one **`WB_IconButton`** (styles Tab, Action, Row) replaces `WB_TabButtonVertical`; **`W_ServerFriends`** (Players, Invite, Banned) replaces `W_ServerInGame`; the invite link can be **reset** by the host. The documentation hub pack that goes with this guide is `empty_project_LEAN_Field.zip` (group **Field Tablet**). Nothing in this version has been compiled.

> ## OPEN FLAGS — every agent that uses this guide MUST point at these until the designer closes them
>
> Two things were changed in the hub pages that the designer **did not ask for by name**. They are **OPEN** until the designer has confirmed, in writing in this block, that each one was checked and fixed or modified. **Until then, every agent must (1) name both flags in its first reply of a session, (2) name them again at the end of every Checkpoint report (Phase 10 and Phase 13 especially), and (3) never treat either as decided.** An agent may not close a flag itself. To close one, the designer changes its line below to `CLOSED` with the date and a short note.
>
> | Flag | Status | What it is | What the agent must do while it is OPEN |
> |---|---|---|---|
> | **F-1** `W_PlayerRow` | **CLOSED 2026-12-17** (designer) | The hub page `W_PlayerRow` was edited so that **one row widget serves four jobs**: the lobby (Remove, Ban), Server Friends Players (Kick, Ban), Server Friends Banned (Unban) and Server Friends Invite (Invite). It has a **Mode** setting (Player, Banned, Invite) and extra buttons `Btn_Unban`, `Btn_Invite` and a `Txt_Tag` for the platform tag, instead of a new friend-row widget. **Correction (2026-12-17):** the Blueprint and the C++ of `W_PlayerRow` **are built** for the lobby, in Player mode only (Step 12.2.8: `Txt_PlayerName`, `Btn_Remove`, `Btn_Ban`, one `Select` on `canModerate`), together with `W_ServerLobby`. **`W_PlayerRow` is NOT finished:** the Mode, `Btn_Unban`, `Btn_Invite`, `Txt_Tag` and the other differences from the approved tablet preview (Step 10.15) are not built. The designer is ready to change the built row if the tablet needs it. | Before building `W_ServerFriends`, or before changing the built `W_PlayerRow` or `W_ServerLobby`, **ask the designer** whether to extend the built row with a Mode or to make a separate friend-row widget. Do not build either until the answer is written here. **Do not treat `W_PlayerRow` as done.** **CLOSED 2026-12-17 (designer, written by the agent at the designer's instruction): Option A. One `W_PlayerRow` with a Mode (Player, Banned, Invite) serves the lobby and Server Friends; there is no separate friend-row widget.** **STANDING NOTE FOR AGENTS:** (1) Extend the built row, do not replace it. Mode defaults to Player, so the built lobby row and `UServerLobbyWidget` keep working unchanged. The extension is `UPlayerRowWidget` (a Mode, the extra texts, the unban and invite requests with their delegates) and the Blueprint `W_PlayerRow`. (2) The six differences from the approved `Awaken Tablet Preview` (v14) listed in the F-1 note at Step 10.15 are still to be fixed when the row is finished; the preview is the truth for the look and the layout. (3) The row takes its look from `DA_UITheme` (F-2): Menu in the lobby, Tablet in Server Friends. (4) Extending the row is a separate task: an agent does it only when the designer asks for it. The original F-1 text is kept unchanged to the left. |
> | **F-2** Options in the tablet | **CLOSED 2026-12-17** (designer) | `W_TabletSettings` **hosts the five Options panels itself**, under its own `W_TabList` (Graphics, Display, Audio, Controls, Language). The main-menu shell `W_Settings` and its background image are **not used inside the tablet**. The panels are shared with the main menu and get a theme (Menu or Tablet) from a new data asset `DA_UITheme`; `W_OptionPanel` gets a theme setting and a Back behaviour setting (in the tablet, Back returns to the entries list instead of closing a screen). The built widgets (`WB_PrimaryButton`, `WB_TabButton`, the option rows and panels) are **not changed in the hub pack**; the theme changes exist only in this guide. | Before touching any built Options widget, **ask the designer** to confirm the approach (one theme asset, two instances) and to check that no built row sets a colour by hand (row hover, separators). Do not change a built widget until the answer is written here. **CLOSED 2026-12-17 (designer, written by the agent at the designer's instruction):** the approach is confirmed: one `DA_UITheme` asset with two instances (Menu, Tablet), `applyTheme(theme)` on the shared widgets, and the Back behaviour setting on `W_OptionPanel`. Designer's reason: no texture or material is applied yet, so nothing is hand-set and there is no reason against it. **STANDING NOTE FOR AGENTS:** the look of every shared Options widget comes from `DA_UITheme` (and the Common UI style assets it holds), never from a colour, texture or material set by hand inside a widget. If at any point this guide, or the designer, asks for a manual or hand-set colour, texture or material on a shared widget (a brush, a tint, a hover or separator colour set in Details or in a graph), **the agent must tell the designer before doing it**, say that it bypasses `DA_UITheme`, and offer the theme route (a Common UI style, or a new `DA_UITheme` field marked GUIDE CHOICE (PROPOSED)). The "check the built rows for hand-set colours" step (Steps 10.16 and 10.19) is satisfied for now by the designer's statement that no material is applied; **re-check when materials are applied**. The original F-2 text is kept unchanged to the left. |
>
> **Update 2026-12-17:** F-2 and F-1 are both **CLOSED** (see their rows and the standing notes). **No flag is open.** Agents no longer have to name flags in replies; the standing notes stay in force. Mentions of "open flag F-1" and "open flag F-2" further down are superseded by this block.
>
> **NOTE 2026-12-17 (designer): the automation tests and run-time tests are DEFERRED until all the widgets are built.** Compiling is not deferred: code is still built as it arrives and compile errors are fixed at once. Agents do not wait for a test result before starting the next step, and do not ask the designer to run these tests until the designer says the widgets are done. Tests waiting to be run (Unreal Editor: Tools, Session Frontend, Automation tab, filter `Awaken`; or the console command `Automation RunTests <name>`):
> - `Awaken.Building` (Step A, B01 tablet tiers; five of its tests are new). Also run the console command `Awaken.Build.Validate`: every blueprint asset now needs a `tabletCategoryTag` (T-2) or it is reported as an error. *(2026-12-17, designer: set them with Asset Actions, Bulk Edit via Property Matrix, using the existing `Building.Category.*` tags; the final category list stays open, T-2.)*
> - `Awaken.UI.NewGameSlotName` (D-131, the slot name chosen at Start).
> - `Awaken.SessionLobby.ServerFriends` and `Awaken.SessionLobby.ServerFriendsHost` (Step B, in the merged zip).
> - Tests added by Steps B to D that are not listed here: not reviewed by the agent that wrote this note; add them when they are.
> - Resolved 2026-12-17: the merged `getUnlockedTiers` read a copy of the unlock tag taken at registration, so a tag set after registration did not lock a tier. The designer chose to restore the live-definition check; it is in `UnlockFix_Cpp.zip` with two new tests in `Awaken.Building` (a tag set after registration; blueprint families). Compile it; the tests stay deferred.
>
> **NOTE 2026-12-17 (designer): these editor-data jobs are done AFTER all the widgets are finished.** None of them needs C++.
> 1. Set `tabletCategoryTag` on every blueprint asset (Asset Actions, Bulk Edit via Property Matrix; existing `Building.Category.*` tags; the final list stays open, T-2).
> 2. Clean up the registry rows of the seven removed screens (`UI.Screen.ServerInGame`, `Pause`, `StartAgainConfirm`, `Difficulty`, `BuildMenu`, `KnownBlueprints`, `Map`) in the **`DA_UIScreenRegistry`** asset (its `screens` array), and any old screen Blueprint that still uses one of those tags. *(The registry is `DA_UIScreenRegistry`, not `DA_UIConfig`: `DA_UIConfig` holds the input actions.)*
> 3. Create `IA_OpenBlueprints`, assign it to `openBlueprintsAction` in `DA_UIConfig`, and add the B key to the mapping context.
>
> **Also later, because they need the tablet widget (agent's note, not a designer instruction):**
> 4. A row in `DA_UIScreenRegistry` (the asset assigned as `screenRegistry` in the Awaken UI settings; open it, `screens` array, add an element): `screenTag` = `UI.Screen.Tablet`; `widgetClass` = the tablet screen widget (hub page `W_Tablet`); `layer` = Screen; `allowedWhileIncapacitated` = true; `isPauseFamily` = true; `hostOnly` = false (the host-only entry is inside the Settings page). `inputMode`: the guide's test row (Step 5.1) uses Menu; confirm against Step 10.11 when `W_Tablet` is built.
> 5. A row in `DT_ReasonText` (the table assigned as `reasonTextTable` in `DA_LocalizationSettings`; row struct `FS_ReasonTextRow`): `reasonTag` = `Reason.UI.TabletPageBlocked`, `textKey` = `Reason.UI.TabletPageBlocked`. Then add the player-facing text for that key to the String Table that table routes to. The guide gives no wording for it.

**v4 edits (2026-12-14):** the **bag and crafting design** is changed by the designer (Appendix D, **D-95 to D-100**). The bag is a **3D backpack** that opens with a local animation: inventory on the left page, crafting on the right page. **No grid:** a slot is only a hand-placed position and size, and an empty slot draws **nothing** (the bag's own texture shows). **No number and no flat picture** in a slot: only 3D piles, the exact count on hover. **Extra staged items no longer block a craft:** the craft buttons have **two states, green and red** (no white). **No crafting animation for now:** crafting is instant and the crafted item appears at once, as a 3D pile unit, in its own slot. Step 11.1, Step 11.5, Step 11.6, Step 11.8 and the text-key table are edited; Doc R01 3.1a and Doc R02 3.4 and 3.7 changed with them (their guides and the C++ are updated). **Not part of this edit:** the field tablet (Map, Blueprints and Settings tabs) that replaces the pause menu, the map and the build menu; Steps 10.x and Step 11.4 still describe the old screens until that pass. **How this version was made:** these bag and crafting edits are added to the HUD edits of v3.9 to v3.13, which are unchanged. The decisions are numbered **D-95 to D-100** because D-75 to D-94 are the HUD decisions.

**v3.12 edits (2026-12-13):** the HUD design is **changed by the designer** (Steps 7.7 to 7.13 are still a PLAN, not AS BUILT). **(1)** Hunger, thirst and external armor are **small full 360 degree rings** with the icon in the middle, not icons with dots and a bar (D-85); they still follow the value one point at a time (D-79). **(2)** **No numbers on the HUD** (D-86): the health and stamina numbers and the divider are gone, which retires D-77 and D-82. **(3)** A **minimap** fills the inside of the big ring (Step 7.13, D-88): always shown, north fixed, no zoom or controls, ground around the player, the player's arrow, friends as rings, far friends pinned to the rim. **This reverses "no minimap" in Doc B17 3.4 and 3.12**; the bag map becomes the full map with pins, zoom and panning (D-90, a separate job). **The data source of the minimap is PENDING** the designer's implementation guide. **(4)** The health arc **stays red and changes gradually**: a light red at full health, the normal red by 40 percent and a brighter vivid red by 25 percent, from a Curve Linear Color asset (D-87, new tokens `HUD_HealthFull`, a brighter `HUD_HealthWarning`). **(5)** The four ring ticks sit at the **limits of the two arcs**, not at 12, 3, 6 and 9 (D-89). **(6)** **D-74 is decided**: low health reaches the player through the health arc **and** the screen effects together. **(7)** `elementPanel` and every element widget are **240 x 200** (were 340 x 200). **(8)** The **Hide HUD setting has no row in any Options panel** (the guide stored the value but never put it in a tab): a PROPOSED Display row is added in Step 13.19 (D-91); the other comfort values (screen effect intensity, camera shake, head bob, field of view, press once, subtitles) have the same gap and stay open. **Reading rule:** wherever this guide says "the five HUD elements" in a HUD context, read **"the five meter elements and the minimap"**. **No C++ changes in this version** except what Step 7.13 lists as not yet written. Steps 2.3 (one tag), 7.3, 7.4, 7.5, 7.7 to 7.13, Checkpoint 7, Step 13.19, Appendix C, Appendix D (D-74, D-77, D-79, D-82 updated; D-85 to D-91 new) and Appendix F.2 are updated. The change is listed in `UI_HUD_Settings_Guide_v3.11_to_v3.12_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.13 edits (2026-12-14):** checked against the new `TheAwaken.zip` (2026-12-14) and the **B21 guide** (Cosmetic Events & Environment). **(1)** The minimap data source is **decided** (it was PENDING): the ground comes from B21's `UDA_GroundTypeMap` and the water registry; the friends come from the player list, with a small replicated position for a friend who is far away (Step 7.13, D-88 closed, D-92 to D-94). **(2)** New **Step 7.14**: the minimap C++ (one helper class, one PlayerState component, a bulk ground query, config values, tests), with the data set-up (a finer ground grid, the bake, the assets). **(3)** **Step 7.11 is re-based**: the project already has the warning-state code (`warnsAtFraction`, `warnsAtTier` in `DA_HUDElement`), and the hunger and thirst feed (`pollSurvival`, `survivalPollSeconds`) is **not in the project yet**; it is added again on top of the current files (the earlier changed-files zip of v3.10 must **not** be used any more, it would undo the warning-state code). **(4)** The tag `UI.HUD.Minimap` is a native tag now (Step 2.3). Everything in 7.13 and 7.14 is **written but not compiled**.

**v3.11 edits (2026-12-12):** the designer **accepted the five open HUD points** that v3.10 left PROPOSED. D-81 (the HUD reads hunger and thirst on a timer, not from a message), D-82 (health number grey when healthy, red in the warning state) and D-83 (ring track 20 percent white) are now **DESIGNER-CONFIRMED**. New **D-84**: in the warning state the hunger and thirst dots **keep their tier colors** (blue-green at tier 0, amber at 1 and 2, red at 3); they do not all turn red. This is a text change only: no step, no code and no number changes. **D-74** (warning state against Doc B17 3.4) is **still open**, and **Doc B17 3.4 still says "by tier" for hunger and thirst** (D-79); both stay on the designer's list. The change is listed in `UI_HUD_Settings_Guide_v3.10_to_v3.11_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.10 edits (2026-12-12):** the HUD design is **refined from the designer's pictures** (Steps 7.7 to 7.12 are still a PLAN, not AS BUILT). **(1)** The three icons (hunger, thirst, external armor) sit **on an arc around the right side of the ring**, not in a straight column (D-80). **(2)** Hunger and thirst are **four dots that follow the value one point at a time** (25 points per dot, the last dot empties first, a dot shrinks smoothly), not four whole pips from a tier; this replaces D-73 (D-79), and a second small material `M_UI_HUD_Dot` draws a dot (Step 7.9). The color and the warning of the two meters still follow the tier. **(3)** Because the survival code announces only tier changes, the HUD **reads the two values on a short timer** (`pollSurvival`, `survivalPollSeconds` in `DA_UIConfig`, D-81). **(4)** The health number is grey when healthy and red only in the warning state (D-82), and the ring track is 20 percent white instead of 8 (D-83), both read from the S5 picture. **(5)** A small fix in the warning code: `feedNumbers` and `feedTier` tell the root about a warning only when the asset has a rule for that feed, so a meter fed both a value and a tier no longer gets two opposite warning events. The C++ edits of Step 7.11 grow from four files to six (`DA_UIConfig.h` and `UIDevCommands.cpp` are new in the list); Step 7.2 (code), 7.3, 7.5, 7.7 to 7.12, Checkpoint 7, Step 14.2 (Feed row), Appendix D (D-73 superseded, D-79 to D-83) and Appendix F.2 are updated. The change is listed in `UI_HUD_Settings_Guide_v3.9_to_v3.10_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.9 edits (2026-12-12):** the **look of the always-there HUD is decided and written down** (designer-confirmed): the chosen concept is the **V10 ring** (health and stamina in one ring, three rows for hunger, thirst and armor) drawn in the **stealth style** (S1 layout with S5 colors, small icons kept), so the HUD is almost invisible until the player looks at the bottom right corner. New **Steps 7.7 to 7.12**: the look and its numbers (7.7), the textures (7.8), the radial arc material (7.9), the UMG layout (7.10), the **one small C++ change** for the warning state (7.11) and the Blueprint events (7.12). The C++ blocks of Step 2.5 (`DA_HUDElement`: `warningFraction`, `warningTier`), Step 7.1 (`onWarningChanged`) and Step 7.2 (`updateWarning`, `feedNumbers`, `feedTier`, `feedArmor`) are updated; **in the real project these are four small edits, not file replacements** (Step 7.11, checked against `TheAwaken.zip`); the Step 7.2 Blueprint note now says `elementPanel` is an **Overlay**, not a vertical box. Step 7.3 gets the priority and warning values, Checkpoint 7, Step 14.2 (Feed row), Appendix C (one text key), Appendix D (D-68 to D-78) and Appendix F.2 are updated. **Nothing of the HUD art or its widgets is built yet at the time of this edit; Steps 7.8 to 7.12 are a PLAN, not AS BUILT.** The change is listed in `UI_HUD_Settings_Guide_v3.8_to_v3.9_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.8 edits (2026-12-12):** `W_TabList` and `W_Settings` are **built in the editor and graph-checked** (every graph pasted as Blueprint text and traced node by node). `W_TabList` (the Common Tab List) had **no logic** and could not show a button: the new **Step 13.17.1** writes down its two overrides, `HandleTabCreation` and `HandleTabRemoval`, which place the tab buttons in `HB_Tabs` (D-65). `W_Settings` is written **AS BUILT** (Step 13.17.2): re-parent onto `UScreenBaseWidget`, `PreConstruct` with the five tab ids that are the text keys themselves (D-64), `SelectTabByID` after the loop (D-66), `GetDesiredFocusTarget`. The guide's `W_TabListWidgetBase` and `W_StyledButton` are replaced by the project's `W_TabList` and `WB_TabButton`. **No compile result, no registry row and no run-time test yet: the designer builds every widget first and tests the Options screen at the end (D-67).** Step 13.11 table, Step 13.22.2 (D-59 finding), Checkpoint 13, Appendix C, Appendix D (D-64 to D-67) and Appendix F.2 are updated. The change is listed in `UI_HUD_Settings_Guide_v3.7_to_v3.8_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.7 edits (2026-12-12):** `W_LanguageOptions` is **built in the editor and graph-checked, both functions** (`InitializeOptions` and `OnLanguageChanged`, each pasted as Blueprint text and traced node by node). The guide had **no wiring step for the Language panel**; the new **Step 13.22** is written from the built graphs (AS BUILT, a NOT DONE YET list in 13.22.2, and a run-time test list). **The run-time test is left to the end, together with the other panels** (D-63). Search of `TheAwaken.zip` found **no C++ listener of `Localization.CultureChanged` in the UI module**, so the Options-screen rebuild promised in Step 6.1 does not exist yet; the Language panel closes and reopens the Options screen instead (D-59). Step 13.11 table, Step 13.14, Step 13.10, Appendix C (one new text key), Appendix D (D-59 to D-63), Appendix F.2 and Checkpoint 13 are updated. The change is listed in `UI_HUD_Settings_Guide_v3.6_to_v3.7_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.6 edits (2026-12-12):** `W_GraphicsOptions` is **built in the editor and graph-checked, every function** (each one pasted as Blueprint text and traced node by node, and the faults found were fixed before the final paste). **The only thing left for the Graphics panel is the run-time tests; the designer decided to do them at the end, together with the other panels** (D-58). Step 13.16 gets an **AS BUILT** section and a **NOT DONE YET** list (13.16.1 and 13.16.2, written at the end of the step); Step 13.3 records that the two data tables now exist; Appendix D gets D-55 to D-58; Checkpoint 13 notes the deferral. The change is listed in `UI_HUD_Settings_Guide_v3.5_to_v3.6_ChangeReport.md` (project rule: every change to a guide goes in a separate change report).

**v3.5 edits (2026-12-11):** `W_AudioOptions` is **built in the editor and graph-checked** (every function pasted as Blueprint text and traced; **no compile result and no run-time test yet; the designer decided to do the audio test later, together with the other panels**). 13.18.3 now describes the panel **as built** (functions instead of custom events, `CreateVolumeRows`, the engine `Swap Audio Output Device` with the empty function `SwapDevice`, the device row created first). 13.18.5 is rewritten. Appendix D gets D-52 to D-54.

**v3.4 edits (2026-12-10):** the audio panel is now **planned in detail from the editor state**: Step 13.18 is rewritten as 13.18.1 (`W_OptionSlider` as built), 13.18.2 (`W_OptionCycle` as built), 13.18.3 (the plan for `W_AudioOptions`: variables, functions, order), 13.18.4 (what the old project had and what is NOT ported) and 13.18.5 (NOT DONE YET, keep current). Appendix D gets D-48 to D-51. **Nothing of `W_AudioOptions` is built or compiled yet** at the time of this edit; the plan was checked against the C++ (`TheAwaken.zip`), the Lean documentation hub, the old project's pasted graphs and Doc R09 / Doc B17 (Framework_v14).

**v3.3 edits (2026-12-10):** the Controls rows are now written down **as built in the editor**: `W_KeyBinding` (one Input Key Selector per row, with an `IsGamePad` boolean), `W_ControlCategory` (a plain Common User Widget with a `Populate` function) and `W_ControlOptions` (`RefreshAll`, `Construct`, `Reset`). Step 13.20 is rewritten; Step 13.9 gets a note on what the C++ does and does not have yet; Step 13.11, Appendix C, Appendix D (D-41 to D-47) and Appendix F.1 are extended. The old `W_Category` and the two-key-buttons row of v3.2 are replaced. Run-time test and the key-conflict code are still open; the list of what is not done is Step 13.20.4 (and D-46, D-47).

---

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UITests.cpp` | The test local player is `NewObject<ULocalPlayer>(GEngine)`, with the manager inside it. | SIM-UI-002 |
| Config | The viewport uses `CommonGameViewportClient`; `GameUserSettingsClassName` = `AwakenGameUserSettings` (`DefaultEngine.ini`). | Common UI setup |

---

## READ THIS FIRST — REFERENCE PROJECT NOTICE (mandatory for every agent who uses this guide)

The designer has a **second project** (the "Reference Project") that already contains:

1. **Its settings screens: Graphics, Audio and Display** (the Blueprint/UMG assets, their data tables and enums, and the way the rows are built; a Controls panel exists there as Blueprints only), and
2. **Its C++ source code** (the game-user-settings class, the UI helper classes, the module build file, and whatever else the settings and UI need).

That project **compiled and built successfully**, so its logic is proven. Doc B17 section 3.13 already says that the Options screen and its graphics, audio and other settings are **built outside this framework** because the designer already has that code. The Reference Project is that code. It may also contain better solutions than this guide for parts of the UI itself (layers, the confirm/discard dialog, option rows, base option panel, loading cover wiring, Common UI input handling).

### What the agent MUST do

**A. Ask before starting.** Before Phase 1 of this guide, and again before Phase 13 (the settings seam), the agent must ask the designer for **both** of the following, and must not guess their content:

| # | Ask for | Why |
|---|---|---|
| R1 | The Reference Project's **settings assets**: the Graphics, Audio and Display option screens (exported as `.t3d` text or screenshots plus the asset list), their DataTables (as CSV), their enums and structs, and the base option panel and row widgets they reuse | The Options screen is built outside this framework (B17 3.13). The agent must see what already exists so the seam (Phase 13) fits it |
| R2 | The Reference Project's **C++ source**: the whole module folder (zip), at least the game-user-settings class, any UI manager or subsystem, any modal or confirm dialog class, and the `*.Build.cs` and `.uproject` | It is compiled code that works on UE 5.8. Its engine API calls, module dependencies and plugin list are verified. The agent uses it to avoid compile errors and to reuse proven logic |
| R3 | The **engine version, plugin list and any notes on what failed and was fixed** while that project was built | Saves repeated compile errors |

If the designer cannot supply them yet, the agent records "reference material not supplied, designer chose to proceed" in the Reference Review (Appendix E) and goes on. The agent asks again at Phase 13. The designer's answer decides; the agent never stalls the whole build on it.

**B. Treat it as a read-only reference.** The agent reads it and reports what it found. It does not paste its files into The Awaken unchanged.

**C. Review and report.** After reading, the agent fills the **Reference Review** (Appendix E): what the Reference Project has, what this guide has, where the Reference Project is **better**, where it conflicts with Doc B17, and a recommendation for each point.

**D. The framework may change.** If the Reference Project's code is better than something in this guide or in Doc B17, the agent **proposes** the change. A proposal is a separate `.md` change report with the old text and the new text (project rule: every change to a guide goes in a separate change report), marked PROPOSED. The designer approves it **before** the guide or Doc B17 is edited. Doc B17's designer-confirmed decisions (Appendix A) never change without the designer's word.

**E. Port, do not copy.** Anything taken from the Reference Project is rewritten to **The Awaken's rules** before it is used:
- Doc02 section 20 code style (camelCase variables and functions, no `b` prefix on booleans, `FS_`, `E_`, `FD_`, `T_` prefixes, braces as in 20.4, the `00Enums` to `04Delegates` folder layout).
- Doc00 and Doc02 rules (messages through the Gameplay Message Subsystem only, text through localization keys, tuning in data, presentation listens and is never called).
- **The Awaken's project files must never mention the Reference Project by name, its document numbers, or compare against it** (standing project rule). No class, tag, asset, folder, code comment, log line, text key or change report that ships in The Awaken may name it. In this guide and in chat it is called only "the Reference Project".

**F. Re-ask when something changes.** If the designer later adds more settings or fixes the Reference Project, the agent asks for the updated settings and C++ again. (v3 status: the designer supplied the Graphics, Audio, Controls and Display material and the C++ on 2026-11-07; Appendix E.1 lists what is still missing.)

### Where this guide points at the Reference Project

Steps that depend on it carry the tag **REFERENCE POINT**. At each one the agent reads the matching Reference Project code first and says in one line what it found. The list of reference points is in Appendix E.

---

## How to use this guide

- **Read the OPEN FLAGS block at the top first** and name the open flags (F-1, F-2) in your first reply and at every Checkpoint, until the designer closes them. *(2026-12-17: F-2 and F-1 are both closed; no flag is open. See the OPEN FLAGS block.)*
- Work **one phase at a time**. Each phase ends with a **Checkpoint** (compile, then an editor check). Do not start the next phase until the Checkpoint passes and the designer has seen the result.
- **STOP** boxes mean: ask the designer, or wait for a missing framework. Do not invent an answer.
- Code in this guide follows Doc02 section 20 exactly. It was written from the specification and **has not been compiled**. Engine and plugin API names (Common UI, Enhanced Input, Gameplay Message Router) must be confirmed against the UE 5.8 headers while building. If a call differs, **change the call, not the design**, and add a row to the *Verified Engine API* table in Appendix F. The Reference Project's working calls win over this guide's calls.
- Names marked PROPOSED in the spec (class names, tag names, text keys) can be renamed by the designer. Rename in one place (the tag file or the class) and fix the table in Appendix C.
- Art is the designer's. This guide builds the **structure and behaviour**; widgets are created as Blueprint children of the C++ base classes so the designer's existing UMG designs can be dropped in.
- Everything is local. **No widget, subsystem or class in this framework replicates** (B17 section 6).

---

## 0. What this framework is, in ten lines

1. The UI belongs to the **local player**. One `ULocalUIManager` (a local-player subsystem) per machine and per local player owns the layers, the input mode and the notice queue.
2. Screens live on five layers: **Loading** (top), **Menu**, **HUD**, **Screen**, **Overlay**. Every screen is registered by a **tag** in `DA_UIScreenRegistry`. Other frameworks ask for a screen by tag through a message, never by class.
3. A screen **asks**, it never decides. The owning framework checks on the host and answers with a reason tag that the screen turns into text.
4. The UI **listens**; no framework ever holds a widget pointer or calls into the UI (Doc00 4.3).
5. **No polling.** Widgets refresh from a Gameplay Message or from replicated state raised as a local message (Doc02 19.1, 19.2). A message sent on the host is never received on a client, so screens read state, not host-side messages.
6. **Nothing pauses** except the single-player Settings page of the field tablet (v5).
7. Every string is a **text key** resolved by Doc R10. Only a chat message a player typed and a player's platform name are shown as received.
8. Every number on screen comes from its owning framework. A widget never calculates a limit or a cost.
9. The always-there HUD shows **only** health, stamina, hunger, thirst and external armor, bottom right, hideable in settings. The hotbar and the notifications are not on the HUD.
10. Settings live in their own framework folder (Phase 13, built from the Reference Project) and are **local to the machine**. This UI framework reaches them (the tablet's Settings page, Main Menu; v5), hosts the Options screen and the confirm overlay, reads the Hide HUD value, and listens to `Settings.Changed`.

---

## Phase 0 — Preflight (no code)

### Step 0.1 — Reference request (gate)

Do the Reference Project request of the notice above. Record the answer in Appendix E, "Supply status" (E.1 lists what the designer has supplied and what is still missing). Continue only when the designer has supplied the material or said to proceed without it.

> **STOP 0.1** The designer must answer: reference material supplied / not supplied yet, proceed anyway.

### Step 0.2 — Take stock of the current project

Ask for the current `TheAwaken.zip` (or read the project folder you are given) and fill this table. The UI is built so it works **before** most owners exist: every HUD element and screen has a development feed (Phase 7, Step 7.6) so you can see it without the owner framework.

| Needed by the UI | Owner doc | Check in the source | If missing |
|---|---|---|---|
| `UGameplayMessageSubsystem` plugin (Gameplay Message Router) | Doc02 11 | Plugin enabled in `.uproject`; module `GameplayMessageRuntime` in `Build.cs` | Enable it in Phase 1 |
| Common UI plugin | Doc02 1, 16 | Plugin enabled; Game Viewport Client class set | Phase 1 |
| Enhanced Input and the input action assets | Doc02 18 (D7), Doc B18 3.4 | `IA_*` and `IMC_*` assets, `IA_OpenMap`, `IA_Chat` | Create the placeholders of Step 5.2 |
| `ULocalizationService`, `ST_UI`, `ST_Reasons`, `DT_ReasonText` | Doc R10 | Class and tables exist | Use a temporary key-to-text stub (Step 6.1) and mark it |
| `ULoadingScreenSubsystem` | Doc B16 | Class exists | Build the layout layers only; B16 pushes into them later |
| `UGameFlowSubsystem`, `GameFlow.*` messages | Doc B06 | Class and tags exist | Menu layer works with a dev button |
| `UInteractionComponent`, `FS_InteractionPrompt` | Doc B18 | Struct exists | Dev feed for the prompt |
| Stats, Survival, Equipment, Checkpoint, Time, Progression, Save, Session, Cinematic, Dialogue, Difficulty messages | R08, B03, R05, B02, R12, R06, R13, B20, R17, R11, B13 | Tags and payload structs exist | Dev feeds |
| `AAwakenPlayerController` (or the project's PlayerController) | Doc B19 3.4 | Class exists | Create a minimal one (Step 3.6) |

> **STOP 0.2** If a payload struct is not in the source yet, do not invent its shape. Use the spec's field list (given in Appendix B) and mark it PROPOSED until the owner's code exists.

### Step 0.3 — Open decisions to settle first

The designer answers these in one batch (Appendix D has the full list; these four block code):

| # | Question | Recommended default |
|---|---|---|
| D-1 | Are the layer enum `E_UILayer`, the HUD rule enum `E_HUDVisibilityRule` and the notice enum `E_UINoticeKind` accepted (small, closed enums, Doc02 3)? | Yes |
| D-2 | `DA_UIConfig` (a Primary Data Asset holding every UI tuning number) reached from a Project Settings page **Awaken > UI**, like the other frameworks' settings pages? | Yes |
| D-3 | Does `Settings.Changed` carry a payload (which setting changed)? R10 says "None". | No payload; listeners re-read what they need |
| D-4 | Where do the five HUD elements and the notice line live relative to the Common UI stacks (Step 3.2 explains the HUD and Overlay "free layers")? | As written in Step 3.2 |

---

## Phase 1 — Project setup

**Goal:** the module builds with Common UI, Enhanced Input and the Gameplay Message Subsystem, and the framework has its folder, log category and settings page.

### Step 1.1 — Plugins

Enable in the `.uproject` (or Edit > Plugins), if not already enabled:

- **Common UI** (`CommonUI`)
- **Enhanced Input** (engine built-in, normally already on)
- The **Gameplay Message Subsystem plugin** the project already uses for messaging (Doc02 11). Use the same plugin and module the other frameworks use; do not add a second one.
- For the settings (Phase 13, all at launch): the **NVIDIA DLSS** plugin, the **NVIDIA DLSS Frame Generation (Streamline)** plugin, the **NVIDIA Image Scaling (NIS)** plugin and the **AMD FidelityFX Super Resolution (FSR)** plugin. Copy the exact plugin names from the Reference Project's `.uproject` (the `.uproject` was **not** supplied in v3; ask for it, Appendix E.1). A PC without an RTX card still runs: the DLSS entries are hidden at run time, not removed from the build.
- Enhanced Input needs **Project Settings > Engine > Enhanced Input > Enable User Settings** on (Step 13.9) so the player's rebindings can be saved.

> **REFERENCE POINT R2** Open the Reference Project's `.uproject` and `*.Build.cs`. Copy its exact plugin names and module names for Common UI, Enhanced Input and messaging. They are proven on UE 5.8.

### Step 1.2 — Build file

Add the modules below to the module's `TheAwaken.Build.cs` (only the ones not already there). If the Reference Project's `Build.cs` lists a different module name for the same job, the Reference Project's name wins and goes in Appendix F.

```csharp
PublicDependencyModuleNames.AddRange(new string[]{
    "Core",
    "CoreUObject",
    "Engine",
    "InputCore",
    "EnhancedInput",
    "GameplayTags",
    "GameplayMessageRuntime",
    "DeveloperSettings",
    "UMG",
    "Slate",
    "SlateCore",
    "CommonUI",
    "CommonInput",
    "ApplicationCore",
    "DLSSBlueprint",
    "StreamlineDLSSGBlueprint",
    "AudioMixer"
});
```

The last four are used by the settings framework (Phase 13): `ApplicationCore` for the monitor list (`FDisplayMetrics`), `DLSSBlueprint` and `StreamlineDLSSGBlueprint` for the DLSS and frame-generation capability checks, and `AudioMixer` for the output device subsystem (Step 13.8, v3.1). The first three are the names the Reference Project's `Build.cs` uses; `AudioMixer` is new (the Reference Project did the device swap in Blueprints), so confirm the module that holds `UAudioMixerBlueprintLibrary` and `UAudioDeviceNotificationSubsystem` (Appendix F.1). The NIS plugin and the AMD FidelityFX FSR plugin are **plugins**, not modules: enable them in the `.uproject` (Step 1.1).

### Step 1.3 — Project settings Common UI needs

1. **Project Settings > Engine > General Settings > Game Viewport Client Class** = `CommonGameViewportClient` (Common UI does not route input without it).
2. **Project Settings > Game > Common Input Settings**: set the **Input Data** (a Blueprint child of `CommonUIInputData` with the default Click and Back actions, rows of a `CommonInputActionDataBase` table). Set **Enable Enhanced Input Support** on, so Back and the toggle actions are Enhanced Input actions. **Pause and UI Back are fixed and never rebindable** (Escape; Start; B or Circle; Step 13.9, D-25). Only the actions the player may rebind are marked player-mappable (Step 13.9). Also add the gamepad controller data (Common UI controller data for Xbox, PlayStation and generic) so a button prompt shows the right glyph (Step 5.8).
3. **Project Settings > Input > Default Classes**: Default Player Input Class = `EnhancedPlayerInput`, Default Input Component Class = `EnhancedInputComponent`.

> **REFERENCE POINT R2** The Reference Project already solved the Back action and Click action wiring. Read its Common Input Settings and its Back/Close handling in its widgets before building yours. Reuse the approach, ported to Doc02 section 20.

### Step 1.4 — Folders

Create exactly this layout (Doc02 20.3). One file per category, never more than three.

```
Source/TheAwaken/Public/UIFramework/
    00Enums/E_UIFramework.h
    01Structs/S_UIFramework.h
    02Tags/T_UIFramework.h
    03Interfaces/            (none: reserved, left empty on purpose)
    04Delegates/D_UIFramework.h
    AwakenUILog.h
    LocalUIManager.h
    GameLayoutWidget.h
    ScreenBaseWidget.h
    HUDRootWidget.h
    HUDElementWidget.h
    DA_UIScreenRegistry.h
    DA_HUDElement.h
    DA_UIConfig.h
    AwakenUISettings.h
    BagOpenCheck.h
    BagBlockVolume.h
    BagAllowVolume.h
Source/TheAwaken/Private/UIFramework/
    02Tags/T_UIFramework.cpp
    AwakenUILog.cpp
    LocalUIManager.cpp
    GameLayoutWidget.cpp
    ScreenBaseWidget.cpp
    HUDRootWidget.cpp
    HUDElementWidget.cpp
    AwakenUISettings.cpp
    BagOpenCheck.cpp
    BagBlockVolume.cpp
    BagAllowVolume.cpp
    UIDebugCommands.cpp      (non-shipping only, Phase 14)
Content/UI/
    Layout/WBP_GameLayout
    HUD/            (the element widgets and the root)
    Screens/        (one widget per screen of Phase 10 to 12)
    Overlays/
    Data/           DA_UIConfig, DA_UIScreenRegistry, DA_HUDElement_* (one per element)
    Input/          IMC_* and IA_* placeholders (Step 5.2)
```

> **v3:** the settings code is a second framework folder, `Source/TheAwaken/Public/SettingsFramework` (and `Private/SettingsFramework`), laid out the same way (Step 13.3, D-26). It holds `UAwakenGameUserSettings`, the display-grade, audio-output-device and controls subsystems and their enums, structs and delegates; the confirm overlay and the Options widgets stay in `UIFramework` (Appendix F.2).

> The folder names under `Content/UI` are a GUIDE CHOICE. If the designer's existing UMG files already sit in a different structure, keep theirs and note it in Appendix F.

### Step 1.5 — Log category

`Public/UIFramework/AwakenUILog.h`

```cpp
#pragma once

#include "CoreMinimal.h"

class UWorld;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenUI, Log, All);

FString getUIRoleName(const UWorld* world);
```

`Private/UIFramework/AwakenUILog.cpp`

```cpp
#include "UIFramework/AwakenUILog.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogAwakenUI);

FString getUIRoleName(const UWorld* world){
    if(world == nullptr || world->GetNetMode() == NM_Standalone){
        return FString(TEXT("Offline"));
    }
    if(world->GetNetMode() == NM_Client){
        return FString(TEXT("Client"));
    }
    return FString(TEXT("Host"));
}
```

`LogAwakenUI` is the category Doc B22 3.6 fixes for this framework. Every state change this framework makes writes one `Log` line (Phase 14 lists them). Doc B22 3.6 also says that **every log line names the role of the machine** (Host, Client or Offline) and that **a refusal logs the same reason tag the UI would show**. `getUIRoleName` gives the role; every `UE_LOG` of this guide starts with `[%s]` for it, and the refusal lines of Step 3.7 print the reason tag. `NM_Standalone` is "Offline" here for the same reason it is "single player" in Step 5.6 (D-12).

### Checkpoint 1

- The project compiles with the new `Build.cs` (no new source yet except the log files).
- In the editor, **Project Settings** shows Common Input Settings with Enhanced Input support on.
- Report to the designer: plugin names used, module names used, any difference from the Reference Project.

---

## Phase 2 — Types, tags, data assets and the settings page

**Goal:** every enum, struct, tag, delegate and data asset class of the framework exists and compiles. No behaviour yet.

### Step 2.1 — Enums (`00Enums/E_UIFramework.h`)

Small, closed, ordinal sets that drive code branching (Doc02 3). Enum values are PascalCase (Doc02 20.1).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_UIFramework.generated.h"

UENUM(BlueprintType)
enum class E_UILayer : uint8{
    Loading,
    Menu,
    Hud,
    Screen,
    Overlay
};

UENUM(BlueprintType)
enum class E_TabletPage : uint8{
    Blueprints,
    Map,
    Settings
};

UENUM(BlueprintType)
enum class E_UIInputMode : uint8{
    Gameplay,
    Build,
    Screen,
    Dialogue,
    Menu,
    Scene,
    Loading
};

UENUM(BlueprintType)
enum class E_HUDVisibilityRule : uint8{
    Always,
    WhenChanged,
    WhenBelowFull,
    WhileActive
};

UENUM(BlueprintType)
enum class E_UINoticeKind : uint8{
    SaveFailed,
    Refusal,
    WorldOlderThanCharacter,
    ItemDidNotFit,
    Unlocked,
    SaveSucceeded
};
```

Notes:
- `E_UIInputMode` is the spec's list (B17 4). `E_UILayer`, `E_HUDVisibilityRule` and `E_UINoticeKind` are **GUIDE CHOICE (PROPOSED)** (decision D-1). The spec says the HUD visibility rule "is data" and names the four values; an enum is the closed form of that list.
- `E_UINoticeKind` lists exactly the four notice events of B17 3.8 (save succeeded or failed, item did not fit, something unlocked, the world is older than the character) plus **Refusal** (a refusal reason line). The values are listed in the default display order so that the fallback of Step 6.3 (the ordinal) gives the same order as the data. The real display order is still a data number per kind (`noticeOrderByKind`, Step 2.5).

### Step 2.2 — Structs (`01Structs/S_UIFramework.h`)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Misc/Guid.h"
#include "UObject/SoftObjectPtr.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "S_UIFramework.generated.h"

class UCommonActivatableWidget;
class UInputMappingContext;

USTRUCT(BlueprintType)
struct FS_UIScreenEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag screenTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UCommonActivatableWidget> widgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UILayer layer = E_UILayer::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool allowedWhileIncapacitated = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool takesInput = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hostOnly = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool isPauseFamily = false;
};

USTRUCT(BlueprintType)
struct FS_UIOpenScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGuid subjectId;
};

USTRUCT(BlueprintType)
struct FS_UICloseScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;
};

USTRUCT(BlueprintType)
struct FS_UIShowRefusalMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;
};

USTRUCT(BlueprintType)
struct FS_SettingsChangedMessage{
    GENERATED_BODY()
};

USTRUCT(BlueprintType)
struct FS_UINoticeRequest{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_UINoticeKind kind = E_UINoticeKind::Refusal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName textKey;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 count = 1;
};

USTRUCT(BlueprintType)
struct FS_UIModeContexts{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<UInputMappingContext>> contexts;
};
```

Notes:
- `FS_UIModeContexts` is the list of Enhanced Input mapping contexts of one input mode; `DA_UIConfig` (Step 2.5) holds one per mode. It lives **here**, not in the data asset header, because Doc02 20.3 keeps every struct of a framework in `S_UIFramework.h`.
- `FS_UIScreenEntry` is one row of `DA_UIScreenRegistry`. The columns are exactly those of B17 3.14: widget class (soft), layer, input mode, allowed while Downed/Restrained, takes input, host only. `isPauseFamily` is **GUIDE CHOICE (PROPOSED)**: it marks the pause menu and the screens opened from it, so "close every screen except the pause menu and the screens opened from it" (B17 3.2) is data, not code. **(v5)** The pause menu is now the Settings page of `UI.Screen.Tablet`, the only pause-family row.
- `FS_UIOpenScreenMessage.subjectId` is **GUIDE CHOICE (PROPOSED)**. The container screen (Doc B11) and the station screen (Doc B10) need to know **which** container or station. Stable ids are GUIDs (Doc02 19.3). A zero GUID means "no subject".
- `FS_UIShowRefusalMessage` and the tag `UI.Request.ShowRefusal` are **GUIDE CHOICE (PROPOSED)** and fill a **gap in the spec**: B17 3.1 says a refusal "comes back as a reason tag the screen turns into text", and B18 3.3 says a short reason line appears when the player presses the key anyway, but **no message carries that reason to the UI** (it is not in B17 section 5 or B18's contract). A request message follows the same pattern as open and close (a framework asks the UI by tag, never by class). The owning framework's client-side code broadcasts it with the reason tag. This is listed in Appendix D (D-5) for the designer.
- `FS_SettingsChangedMessage` is empty on purpose (R10 lists `Settings.Changed` with no payload; decision D-3). If the designer wants a payload later, add one field here and nowhere else.
- `FS_UINoticeRequest` is **not** the old `S_UINotification` of earlier drafts (B17 3.8 says that structure is not built). It is the small internal request the notice queue takes: a kind, a text key or a reason tag, and a count so that "several unlocks" become one line.

### Step 2.3 — Tags (`02Tags/T_UIFramework.h` and `.cpp`)

Extend the existing roots (Doc02 2). The `UI.*` root (with `UI.HUD.*`, `UI.Screen.*`, `UI.Request.OpenScreen` and `UI.Request.CloseScreen`) is registered to B17 in the Tag Registry. **`Settings.Changed` is not in the Tag Registry**: it is named in B17 section 4 and in R09 and R10 only, so it is added to the registry through the change report (owner B17). Declare as native tags (Doc02 20.2). v3 adds `UI.Request.ShowConfirm`, `UI.Confirm.Answered` and `UI.Screen.Confirm` for the generic confirm overlay (Step 13.7); the key-reserved reason tag of the Controls tab is declared with the settings framework (Step 13.9):

`Public/UIFramework/02Tags/T_UIFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_OpenScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_CloseScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowRefusal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Confirm_Answered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Settings_Changed);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_MainMenu);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SlotSelection);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_NewGameSetup);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinAndHost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ServerLobby);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Tablet);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SavesPendingPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Options);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Confirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Bag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Container);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Station);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Dialogue);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ChatEntry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Reconnecting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_HandoverConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DeathScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DownedOverlay);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_RestrainedPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SleepCounter);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Reason_UI_TabletPageBlocked);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Health);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Stamina);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Hunger);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Thirst);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ExternalArmor);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Minimap);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_InteractionPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_PlayerName);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ChatBox);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_BuildFeedback);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_NoticeLine);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Subtitles);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Inventory_FailReason_CannotOpenHere);
```

`Private/UIFramework/02Tags/T_UIFramework.cpp` defines **every** declared tag (one line per tag; the string is the tag name, the C++ name with the underscores after `T_` turned into dots):

```cpp
#include "UIFramework/02Tags/T_UIFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_OpenScreen, "UI.Request.OpenScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_CloseScreen, "UI.Request.CloseScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_ShowRefusal, "UI.Request.ShowRefusal");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Request_ShowConfirm, "UI.Request.ShowConfirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Confirm_Answered, "UI.Confirm.Answered");
UE_DEFINE_GAMEPLAY_TAG(T_Settings_Changed, "Settings.Changed");

UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_MainMenu, "UI.Screen.MainMenu");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SlotSelection, "UI.Screen.SlotSelection");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_NewGameSetup, "UI.Screen.NewGameSetup");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_JoinAndHost, "UI.Screen.JoinAndHost");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_JoinFailed, "UI.Screen.JoinFailed");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_ServerLobby, "UI.Screen.ServerLobby");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Tablet, "UI.Screen.Tablet");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SavesPendingPrompt, "UI.Screen.SavesPendingPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Options, "UI.Screen.Options");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Confirm, "UI.Screen.Confirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Bag, "UI.Screen.Bag");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Container, "UI.Screen.Container");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Station, "UI.Screen.Station");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Dialogue, "UI.Screen.Dialogue");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_ChatEntry, "UI.Screen.ChatEntry");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_Reconnecting, "UI.Screen.Reconnecting");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_HandoverConfirm, "UI.Screen.HandoverConfirm");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_DeathScreen, "UI.Screen.DeathScreen");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_DownedOverlay, "UI.Screen.DownedOverlay");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_RestrainedPrompt, "UI.Screen.RestrainedPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_Screen_SleepCounter, "UI.Screen.SleepCounter");
UE_DEFINE_GAMEPLAY_TAG(T_Reason_UI_TabletPageBlocked, "Reason.UI.TabletPageBlocked");   // v5, PROPOSED: needs a DT_ReasonText row and the text key Reason.UI.TabletPageBlocked (Doc R10)

UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Health, "UI.HUD.Health");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Stamina, "UI.HUD.Stamina");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Hunger, "UI.HUD.Hunger");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Thirst, "UI.HUD.Thirst");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_ExternalArmor, "UI.HUD.ExternalArmor");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Minimap, "UI.HUD.Minimap");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_InteractionPrompt, "UI.HUD.InteractionPrompt");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_PlayerName, "UI.HUD.PlayerName");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_ChatBox, "UI.HUD.ChatBox");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_BuildFeedback, "UI.HUD.BuildFeedback");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_NoticeLine, "UI.HUD.NoticeLine");
UE_DEFINE_GAMEPLAY_TAG(T_UI_HUD_Subtitles, "UI.HUD.Subtitles");

UE_DEFINE_GAMEPLAY_TAG(T_Inventory_FailReason_CannotOpenHere, "Inventory.FailReason.CannotOpenHere");
```

Notes:
- **`UI.Screen.*` and `UI.HUD.*` leaf names are GUIDE CHOICE (PROPOSED).** The spec fixes only the roots and the screen list (B17 3.5, 3.4). Add the new tags to Appendix C and to the Tag Registry through the change report.
- `Inventory.FailReason.CannotOpenHere` is the spec's PROPOSED name (B17 3.6). It maps to the text key `Reason.Inventory.CannotOpenHere` (R10).
- If another framework already declares any of these tags natively, **do not declare them twice** (duplicate definition error). Search the source for the tag string first and reuse the existing variable.

### Step 2.4 — Delegates (`04Delegates/D_UIFramework.h`)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "D_UIFramework.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UITopScreenChanged, FGameplayTag, topScreenTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UIInputModeChanged, E_UIInputMode, newMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UINoticeShown, FText, lineText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_UINoticeCleared);
```

These are for **widgets of this framework** to follow the manager (for example the HUD hiding itself while a screen is open). They are not a second event system for gameplay (Doc02 11): gameplay frameworks still use only Gameplay Messages.

### Step 2.5 — Data asset classes

Data assets are Primary Data Assets with a `PrimaryAssetId` (Doc02 19.8). The class names follow Doc02 20.2 (`UDA_...`); the content instances are named `DA_...`.

`Public/UIFramework/DA_UIScreenRegistry.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "DA_UIScreenRegistry.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIScreenRegistry : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_UIScreenEntry> screens;

    const FS_UIScreenEntry* findScreen(const FGameplayTag& screenTag) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

`Private` source (put it in `LocalUIManager.cpp` or its own file; one small function each):

```cpp
const FS_UIScreenEntry* UDA_UIScreenRegistry::findScreen(const FGameplayTag& screenTag) const{
    for(int32 index = 0; index < screens.Num(); index++){
        if(screens[index].screenTag == screenTag){
            return &screens[index];
        }
    }
    return nullptr;
}

FPrimaryAssetId UDA_UIScreenRegistry::GetPrimaryAssetId() const{
    return FPrimaryAssetId(FPrimaryAssetType("UIScreenRegistry"), GetFName());
}
```

`UDA_HUDElement` and `UDA_UIConfig` below each get the same one-line `GetPrimaryAssetId` (asset types `UIHUDElement` and `UIConfig`).

`Public/UIFramework/DA_HUDElement.h` (one asset per HUD element, B17 3.14)

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "DA_HUDElement.generated.h"

class UHUDElementWidget;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HUDElement : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag elementTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UHUDElementWidget> widgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag feedMessageTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_HUDVisibilityRule visibilityRule = E_HUDVisibilityRule::Always;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 priority = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hiddenByHideHudSetting = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag hideWhenMeterOffTag;

    // v3.9: the element is in its warning state when current / maximum is at or below this
    // (health, stamina) or the remaining condition is at or below this (armor). 0 = never.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float warningFraction = 0.0f;

    // v3.9: the element is in its warning state when the tier index is at or above this
    // (hunger, thirst). -1 = never.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 warningTier = -1;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

`feedMessageTag` is the "message tag or query that feeds it" of B17 3.14 (a query-fed element leaves it empty and the widget class reads the query). `hideWhenMeterOffTag` is **GUIDE CHOICE (PROPOSED)**: it is how Hunger and Thirst "hide when a Peaceful switch turns the meter off" (B17 3.4, Doc B13) without code in the widget. **v3.9, GUIDE CHOICE (PROPOSED, D-74):** `warningFraction` and `warningTier` are the thresholds of the **warning state** of Step 7.7 (the element turns slightly clearer and its color shifts). They are numbers, so they are data, not Blueprint values (Doc00 2.7); the widget only draws the state.

`Public/UIFramework/DA_UIConfig.h` (every UI tuning number; "Numbers are data")

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "DA_UIConfig.generated.h"

class UGameLayoutWidget;
class UHUDRootWidget;
class UInputMappingContext;
class UInputAction;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UGameLayoutWidget> layoutClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UHUDRootWidget> hudRootClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<E_UIInputMode, FS_UIModeContexts> contextsByMode;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<UInputMappingContext>> alwaysOnContexts;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 mappingContextPriority = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> pauseAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> openBagAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> openMapAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UInputAction> chatAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 noticeQueueLength = 8;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float noticeSeconds = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float noticeMergeWindowSeconds = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<E_UINoticeKind, int32> noticeOrderByKind;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float nameVisibleDistanceCentimeters = 5000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float chatBoxFadeSeconds = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float screenEffectIntensityMinimum = 0.25f;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

Notes on the numbers (all are **starting data, tuned later**; none is architecture, Doc00 2.7):
- `nameVisibleDistanceCentimeters = 5000` is the confirmed 50 m (B17 3.4).
- `noticeQueueLength`, `noticeSeconds`, `noticeMergeWindowSeconds`, `chatBoxFadeSeconds` are PROPOSED numbers; the spec says only that they are data.
- `noticeOrderByKind` default (set in the asset): SaveFailed 0, Refusal 1, WorldOlderThanCharacter 2, ItemDidNotFit 3, Unlocked 4, SaveSucceeded 5. The spec's order is "failures first (save failed, refusal reason, item did not fit, unlocked, save succeeded)". Where the world-older notice sits is **not stated**; position 2 is a GUIDE CHOICE (PROPOSED).
- `screenEffectIntensityMinimum` (above zero) is the lower limit of the screen effect intensity setting (B17 3.13, S7-F27, D12). It lives here so the settings seam (Phase 13) reads it from data.
- `contextsByMode`, `alwaysOnContexts` and the four action pointers hold the Enhanced Input assets of Step 5.2. `IA_OpenMap` and `IA_Chat` are owned by Doc B18 (rebindable data); the pause and bag actions are placeholders until their owners exist.

### Step 2.6 — Settings page (Project Settings > Awaken > UI)

`Public/UIFramework/AwakenUISettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenUISettings.generated.h"

class UDA_UIConfig;
class UDA_UIScreenRegistry;
class UDA_SettingsConfig;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="UI"))
class THEAWAKEN_API UAwakenUISettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIConfig> config;

    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIScreenRegistry> screenRegistry;

    // Phase 13: the data asset of the settings framework (option rows, presets, upscalers, ranges).
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_SettingsConfig> settingsConfig;

    virtual FName GetCategoryName() const override;
};
```

`Private/UIFramework/AwakenUISettings.cpp`

```cpp
#include "UIFramework/AwakenUISettings.h"

FName UAwakenUISettings::GetCategoryName() const{
    return FName("Awaken");
}
```

This is **GUIDE CHOICE (PROPOSED)** (decision D-2), matching the "Awaken > ..." settings pages the other frameworks use (for example Awaken > Session Handshake). `settingsConfig` is empty until Phase 13 (Step 13.3 creates the asset); until then the settings code is not compiled in or returns defaults.

### Step 2.7 — Register the asset types

**Project Settings > Game > Asset Manager > Primary Asset Types to Scan**: add `UIScreenRegistry`, `UIConfig` and `UIHUDElement` (base classes `DA_UIScreenRegistry`, `DA_UIConfig`, `DA_HUDElement`, directory `/Game/UI/Data`). Doc02 19.8 requires every content definition that points at heavy assets to be registered with the Asset Manager.

### Checkpoint 2

- Compile. No warnings about missing includes or duplicate tags.
- In the editor, create `DA_UIConfig` and `DA_UIScreenRegistry` under `Content/UI/Data` (right-click > Miscellaneous > Data Asset) and set them in **Project Settings > Awaken > UI**. Open the tag picker and confirm all `UI.Screen.*` and `UI.HUD.*` tags appear.
- Report: list of tags created, any tag that already existed elsewhere.

---

## Phase 3 — The layout widget, the screen base and the local UI manager

**Goal:** a game layout with five layers appears on screen, the manager opens and closes screens by tag, and the stack rules work. Screens are still empty placeholders.

### Step 3.1 — Understand the layer problem before coding

Common UI's `UCommonActivatableWidgetStack` shows **only its top widget**. B17 3.2 needs **several** elements at once on the HUD layer and on the Overlay layer (a sleep counter and the notice line, for example). So:

- **Loading, Menu and Screen** are real Common UI stacks.
- **HUD and Overlay** are *free layers* (a plain `UOverlay` that can hold several children). The HUD layer holds one `UHUDRootWidget` that itself holds the five elements. The Overlay layer holds each overlay as its own child widget, and the notice line is one permanent child of it.

This is a **GUIDE CHOICE (PROPOSED)** (decision D-4). It keeps every rule of B17 3.2 (not modal, no focus, several at once, drawn above the Screen stack). An overlay with buttons is an activatable widget that activates itself and takes Common UI input while it shows.

> **REFERENCE POINT R2** If the Reference Project already built a layered layout (a base widget with named layers, a push function, and layers that hold more than one widget), read it first. If it is cleaner, adopt its shape and record the change in Appendix D as a proposal.

### Step 3.2 — The layout widget

`Public/UIFramework/GameLayoutWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "GameLayoutWidget.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UOverlay;

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UGameLayoutWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);
    void removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget);
    UCommonActivatableWidget* getTopOfLayer(E_UILayer layer) const;
    UCommonActivatableWidgetStack* getStack(E_UILayer layer) const;

protected:
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> loadingStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> menuStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> screenStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> hudLayer;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> overlayLayer;
};
```

`Private/UIFramework/GameLayoutWidget.cpp`

```cpp
#include "UIFramework/GameLayoutWidget.h"
#include "CommonActivatableWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Components/Overlay.h"
#include "UIFramework/AwakenUILog.h"

UCommonActivatableWidgetStack* UGameLayoutWidget::getStack(E_UILayer layer) const{
    if(layer == E_UILayer::Loading){
        return loadingStack;
    }
    if(layer == E_UILayer::Menu){
        return menuStack;
    }
    if(layer == E_UILayer::Screen){
        return screenStack;
    }
    return nullptr;
}

UCommonActivatableWidget* UGameLayoutWidget::pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] pushToLayer called with an empty widget class"), *getUIRoleName(GetWorld()));
        return nullptr;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->AddWidget(widgetClass);
    }

    UOverlay* freeLayer = nullptr;
    if(layer == E_UILayer::Hud){
        freeLayer = hudLayer;
    }else if(layer == E_UILayer::Overlay){
        freeLayer = overlayLayer;
    }
    if(freeLayer == nullptr){
        return nullptr;
    }

    UCommonActivatableWidget* widget = CreateWidget<UCommonActivatableWidget>(GetOwningPlayer(), widgetClass);
    if(widget == nullptr){
        return nullptr;
    }
    freeLayer->AddChild(widget);
    widget->ActivateWidget();
    return widget;
}

void UGameLayoutWidget::removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget){
    if(widget == nullptr){
        return;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        stack->RemoveWidget(*widget);
        return;
    }

    widget->DeactivateWidget();
    widget->RemoveFromParent();
}

UCommonActivatableWidget* UGameLayoutWidget::getTopOfLayer(E_UILayer layer) const{
    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->GetActiveWidget();
    }
    return nullptr;
}
```

Names Unreal defines and this code uses as defined (Doc02 20.5): `AddWidget`, `RemoveWidget`, `GetActiveWidget`, `ActivateWidget`, `DeactivateWidget`, `AddChild`, `CreateWidget`, `GetOwningPlayer`, `RemoveFromParent`.

**Blueprint:** create `WBP_GameLayout` as a child of `UGameLayoutWidget`. The widget names must be **exactly** `loadingStack`, `menuStack`, `screenStack` (type *Common Activatable Widget Stack*), `hudLayer`, `overlayLayer` (type *Overlay*). Draw order, bottom to top: `menuStack`, `hudLayer`, `screenStack`, `overlayLayer`, `loadingStack` (later children draw on top). Every child fills the whole screen. Set `hudLayer` and `overlayLayer` to **Self Hit Test Invisible** so the HUD never takes the mouse.

### Step 3.3 — The screen base widget

Every screen of Phase 10 to 12 is a Blueprint child of this class. It carries its own tag and gives Common UI its input config.

`Public/UIFramework/ScreenBaseWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "ScreenBaseWidget.generated.h"

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UScreenBaseWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    FGameplayTag screenTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    UFUNCTION(BlueprintCallable, Category="Screen")
    void requestClose();

    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
};
```

`Private/UIFramework/ScreenBaseWidget.cpp`

```cpp
#include "UIFramework/ScreenBaseWidget.h"
#include "UIFramework/LocalUIManager.h"

TOptional<FUIInputConfig> UScreenBaseWidget::GetDesiredInputConfig() const{
    if(inputMode == E_UIInputMode::Menu || inputMode == E_UIInputMode::Dialogue){
        return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
    }
    if(inputMode == E_UIInputMode::Screen){
        return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture);
    }
    return TOptional<FUIInputConfig>();
}

void UScreenBaseWidget::requestClose(){
    ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    if(localPlayer == nullptr){
        return;
    }
    ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
    if(manager != nullptr){
        manager->closeScreen(screenTag);
    }
}
```

Mapping used here (GUIDE CHOICE, PROPOSED; confirm in the editor): **Menu and Dialogue** screens give Common UI the *Menu* input mode (cursor shown, nothing reaches the world; Dialogue's advance, choose and Back are UI actions). **Screen** screens give *All* (cursor shown, game input still flows, and which game actions flow is decided by the mapping contexts of Step 5.2, so look is off and interaction is not read). `Gameplay`, `Build`, `Scene` and `Loading` have no activatable screen on top, so Common UI falls back to its game mode and the **mapping contexts** do the blocking.

Engine names used as defined: `GetDesiredInputConfig`, `FUIInputConfig`, `ECommonInputMode`, `EMouseCaptureMode`, `GetOwningLocalPlayer`, `GetSubsystem`.

> **REFERENCE POINT R2** If the Reference Project already has an activatable base with a Back/Close handler and an input config, compare it here and keep the better one.

### Step 3.4 — The local UI manager (header)

`Public/UIFramework/LocalUIManager.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIFramework/00Enums/E_UIFramework.h"
#include "UIFramework/01Structs/S_UIFramework.h"
#include "UIFramework/04Delegates/D_UIFramework.h"
#include "LocalUIManager.generated.h"

class UGameLayoutWidget;
class UCommonActivatableWidget;
class UDA_UIConfig;
class UDA_UIScreenRegistry;
class APlayerController;

UCLASS()
class THEAWAKEN_API ULocalUIManager : public ULocalPlayerSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category="UI")
    void attachToController(APlayerController* controller);

    UFUNCTION(BlueprintCallable, Category="UI")
    bool openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeScreen(FGameplayTag screenTag);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeTopScreen();

    UFUNCTION(BlueprintPure, Category="UI")
    FGameplayTag getTopScreenTag() const;

    UFUNCTION(BlueprintPure, Category="UI")
    bool isScreenOpen(FGameplayTag screenTag) const;

    UFUNCTION(BlueprintPure, Category="UI")
    E_UIInputMode getInputMode() const;

    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);

    UPROPERTY(BlueprintAssignable)
    FD_UITopScreenChanged onTopScreenChanged;

    UPROPERTY(BlueprintAssignable)
    FD_UIInputModeChanged onInputModeChanged;

private:
    void registerMessageListeners();
    void unregisterMessageListeners();
    void handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message);
    void handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message);
    void handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message);

    void refreshTop();
    E_UIInputMode computeMode() const;
    void applyMode(E_UIInputMode newMode);
    void closeScreensForIncapacitation();
    bool isPauseOpen() const;
    bool isLocalHost() const;
    FString getRoleName() const;

    const UDA_UIConfig* getConfig() const;
    const UDA_UIScreenRegistry* getRegistry() const;

    TWeakObjectPtr<UGameLayoutWidget> layout;
    TMap<FGameplayTag, TWeakObjectPtr<UCommonActivatableWidget>> openWidgets;

    TArray<FGameplayTag> screenOrder;
    TArray<FGameplayMessageListenerHandle> listenerHandles;

    FGameplayTag topScreenTag;
    E_UIInputMode currentMode = E_UIInputMode::Gameplay;

    bool loadingActive = false;
    bool sceneActive = false;
    bool dialogueActive = false;
    bool buildToolActive = false;
    bool incapacitated = false;
    bool singlePlayerPaused = false;
};
```

Why each member exists:
- `layout` is a **weak** pointer (no `UPROPERTY`: a weak pointer needs no garbage-collection tracking). Common UI widgets are destroyed when the map changes (Doc B06 3.2 amendment); the manager survives and attaches a new layout to the next controller.
- `openWidgets` and `screenOrder` are the manager's **own bookkeeping** of what is open and in which order. The rules of B17 3.2 (the pause family, "the open key of a screen that is not on top does nothing") need the order, and the widget list of a Common UI stack should not be trusted for it.
- `loadingActive`, `sceneActive`, `dialogueActive`, `buildToolActive`, `incapacitated` are the owner states that the manager follows (Phase 5). They are set only from messages and state reads, never by a gameplay framework calling in.

### Step 3.5 — The local UI manager (core functions)

`Private/UIFramework/LocalUIManager.cpp` (first part; the rest comes in Phases 5, 6 and 9)

```cpp
#include "UIFramework/LocalUIManager.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/DA_UIConfig.h"
#include "UIFramework/DA_UIScreenRegistry.h"
#include "UIFramework/GameLayoutWidget.h"
#include "UIFramework/02Tags/T_UIFramework.h"
#include "CommonActivatableWidget.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"

void ULocalUIManager::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    registerMessageListeners();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] ULocalUIManager initialized"), *getRoleName());
}

void ULocalUIManager::Deinitialize(){
    unregisterMessageListeners();
    Super::Deinitialize();
}

const UDA_UIConfig* ULocalUIManager::getConfig() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->config.LoadSynchronous();
}

const UDA_UIScreenRegistry* ULocalUIManager::getRegistry() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->screenRegistry.LoadSynchronous();
}

void ULocalUIManager::registerMessageListeners(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(localPlayer == nullptr || localPlayer->GetGameInstance() == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = localPlayer->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Gameplay Message Subsystem not found: the UI cannot listen"), *getRoleName());
        return;
    }

    listenerHandles.Add(router->RegisterListener(T_UI_Request_OpenScreen, this, &ULocalUIManager::handleOpenRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_CloseScreen, this, &ULocalUIManager::handleCloseRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_ShowRefusal, this, &ULocalUIManager::handleRefusalRequest));
}

void ULocalUIManager::unregisterMessageListeners(){
    for(int32 index = 0; index < listenerHandles.Num(); index++){
        listenerHandles[index].Unregister();
    }
    listenerHandles.Reset();
}

void ULocalUIManager::attachToController(APlayerController* controller){
    if(controller == nullptr || !controller->IsLocalController()){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] No DA_UIConfig set in Project Settings > Awaken > UI"), *getRoleName());
        return;
    }

    TSubclassOf<UGameLayoutWidget> layoutClass = config->layoutClass.LoadSynchronous();
    if(layoutClass == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] DA_UIConfig has no layout class"), *getRoleName());
        return;
    }

    openWidgets.Reset();
    screenOrder.Reset();
    topScreenTag = FGameplayTag();

    UGameLayoutWidget* newLayout = CreateWidget<UGameLayoutWidget>(controller, layoutClass);
    if(newLayout == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Could not create the game layout widget"), *getRoleName());
        return;
    }
    newLayout->AddToPlayerScreen(0);
    layout = newLayout;

    applyMode(computeMode());
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Layout attached to controller %s"), *getRoleName(), *controller->GetName());
}

UCommonActivatableWidget* ULocalUIManager::pushToLayer(E_UILayer layerToUse, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(!layout.IsValid()){
        return nullptr;
    }
    return layout->pushToLayer(layerToUse, widgetClass);
}
```

> **Engine API to confirm:** `RegisterListener(Channel, this, &Member)` deduces the payload struct from the member function's second parameter; the member function must be `void f(FGameplayTag, const FPayload&)`. Confirm the header path `GameFramework/GameplayMessageSubsystem.h` and the module name in the source (Appendix F). In the manager the layer parameter of `pushToLayer` is called `layerToUse` only because the member `layout` already exists; any non-clashing camelCase name is fine.

### Step 3.6 — Hook the PlayerController

A controller exists for every local player in the game level, and also in the Main Menu level. Attach the layout when a **local** controller begins play (B17 section 2). In the project's PlayerController class (create a minimal `AAwakenPlayerController` if none exists yet; Doc B19 3.4):

```cpp
void AAwakenPlayerController::BeginPlay(){
    Super::BeginPlay();

    if(IsLocalController()){
        ULocalPlayer* localPlayer = GetLocalPlayer();
        if(localPlayer != nullptr){
            ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
            if(manager != nullptr){
                manager->attachToController(this);
            }
        }
    }
}
```

`BeginPlay`, `IsLocalController`, `GetLocalPlayer` are engine names (Doc02 20.5). Set this PlayerController as the default in the Game Mode of both the Main Menu level and the game level.

### Step 3.7 — Open and close (the stack rules)

Add to `LocalUIManager.cpp`. Read B17 3.2 and 3.5 beside this code; each rule below is one sentence there.

```cpp
bool ULocalUIManager::isLocalHost() const{
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(localPlayer == nullptr || localPlayer->GetWorld() == nullptr){
        return true;
    }
    return localPlayer->GetWorld()->GetNetMode() != NM_Client;
}

FString ULocalUIManager::getRoleName() const{
    ULocalPlayer* localPlayer = GetLocalPlayer();
    return getUIRoleName((localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr);
}

bool ULocalUIManager::isPauseOpen() const{
    // v5: the old pause menu is the Settings page of the field tablet.
    return screenOrder.Contains(T_UI_Screen_Tablet) && tabletPage == E_TabletPage::Settings;
}

bool ULocalUIManager::openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();

    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return false;
    }

    const FS_UIScreenEntry* entry = registry->findScreen(screenTag);
    if(entry == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] openScreen: %s is not in DA_UIScreenRegistry"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    if(entry->hostOnly && !isLocalHost()){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.HostOnly"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    if(entry->layer == E_UILayer::Screen && incapacitated && !entry->allowedWhileIncapacitated){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.NotAllowedInState"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    if(screenOrder.Contains(screenTag)){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s already open, nothing to do"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    TSubclassOf<UCommonActivatableWidget> widgetClass = entry->widgetClass.LoadSynchronous();
    UCommonActivatableWidget* widget = pushToLayer(entry->layer, widgetClass);
    if(widget == nullptr){
        return false;
    }

    openWidgets.Add(screenTag, widget);
    if(entry->layer == E_UILayer::Screen || entry->layer == E_UILayer::Menu){
        screenOrder.Add(screenTag);
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen opened: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();
    return true;
}

void ULocalUIManager::closeScreen(FGameplayTag screenTag){
    TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenTag);
    if(found == nullptr){
        return;
    }
    UCommonActivatableWidget* widget = found->Get();
    openWidgets.Remove(screenTag);

    const UDA_UIScreenRegistry* registry = getRegistry();
    const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(screenTag) : nullptr;
    if(entry != nullptr && layout.IsValid() && widget != nullptr){
        layout->removeFromLayer(entry->layer, widget);
    }

    screenOrder.Remove(screenTag);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen closed: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();
}

void ULocalUIManager::closeTopScreen(){
    if(screenOrder.Num() > 0){
        closeScreen(screenOrder.Last());
    }
}

FGameplayTag ULocalUIManager::getTopScreenTag() const{
    return topScreenTag;
}

bool ULocalUIManager::isScreenOpen(FGameplayTag screenTag) const{
    return openWidgets.Contains(screenTag);
}

E_UIInputMode ULocalUIManager::getInputMode() const{
    return currentMode;
}

void ULocalUIManager::refreshTop(){
    FGameplayTag newTop = (screenOrder.Num() > 0) ? screenOrder.Last() : FGameplayTag();
    if(newTop != topScreenTag){
        topScreenTag = newTop;
        onTopScreenChanged.Broadcast(topScreenTag);
    }
    applyMode(computeMode());
}

void ULocalUIManager::handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message){
    FGameplayTag refusal;
    openScreen(message.screenTag, message.subjectId, refusal);
}

void ULocalUIManager::handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message){
    closeScreen(message.screenTag);
}
```

Temporary stubs so Phase 3 links (Phase 5 replaces the first two, Step 9.1 replaces the third, Step 6.4 replaces the fourth; delete these bodies when you write the real ones):

```cpp
E_UIInputMode ULocalUIManager::computeMode() const{
    return E_UIInputMode::Gameplay;
}

void ULocalUIManager::applyMode(E_UIInputMode newMode){
    currentMode = newMode;
}

void ULocalUIManager::closeScreensForIncapacitation(){
}

void ULocalUIManager::handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message){
}
```

Rules this code already enforces: one entry per tag; a Screen-stack entry refused for a state returns a **reason tag** (Phase 6 turns it into the refusal line). The "allowed while Downed or Restrained" flag is read **only for Screen-layer entries** (B17 3.14: it is the Screen-stack entry whose flag is false that closes), so the death screen, the Downed overlay, the Restrained prompt and the session overlays can open while the player is incapacitated, and the Main Menu can open after a death. Host-only screens do not open for a guest and return `Interaction.FailReason.HostOnly`. Every refusal logs the reason tag (Doc B22 3.6). The manager keeps the order itself. Rules still to add in later phases: the Back key pops only the top (Step 5.4), the open key of a screen that is not on top does nothing (Step 5.4), incapacitation closing (Step 9.1), scene and cover closing (Step 9.2).

Notes:
- `isLocalHost()` is a **local convenience check only**. The real host check is the owning framework's (Doc02 19.6; B17 section 6). `USessionSubsystem::IsHost()` (Doc B20) may replace it once that class exists.
- `FGameplayTag::RequestGameplayTag(..., false)` avoids an error if the tag is not registered yet. Replace the literals `Interaction.FailReason.NotAllowedInState` and `Interaction.FailReason.HostOnly` with the owner's native tag variables (`T_Interaction_FailReason_NotAllowedInState`, `T_Interaction_FailReason_HostOnly`) as soon as Doc B18 is in the source.
- `LoadSynchronous` on first open is the simple start. The spec says widgets are loaded when first opened and released when closed (B17 3.14). If the bag opens with a visible hitch, switch to an async load in Phase 11.

### Step 3.8 — A first visible test

1. Create `WBP_GameLayout` (Step 3.2).
2. Create `WBP_TestScreen`, a child of `UScreenBaseWidget` with a text block and a Close button calling `requestClose`. Set its `screenTag` to `UI.Screen.Tablet` and its `inputMode` to `Menu`.
3. In `DA_UIConfig` set `layoutClass = WBP_GameLayout`. In `DA_UIScreenRegistry` add one row: tag `UI.Screen.Tablet`, widget class `WBP_TestScreen`, layer `Screen`, input mode `Menu`, `allowedWhileIncapacitated` true, `isPauseFamily` true.
4. Temporary: in the PlayerController, on a key press call `openScreen(T_UI_Screen_Tablet, FGuid(), refusal)`.

### Checkpoint 3

- Compile clean.
- Play in editor: the layout attaches (Output Log shows `Layout attached to controller ...`), the test screen opens and closes, the mouse cursor shows while it is open, and the log lines `Screen opened` / `Screen closed` appear.
- Travel to another map (or stop and play again): the layout attaches again to the new controller.
- Report to the designer with the log lines. Remove the temporary key press once Phase 5 gives the real pause key.

---

## Phase 4 — The screen registry rows and the request path

**Goal:** every screen of B17 3.5 has a row in `DA_UIScreenRegistry`, and any framework can open or close one by sending a message.

### Step 4.1 — Fill `DA_UIScreenRegistry`

One row per screen tag. Values come from B17 3.5 (layer, who opens, who closes) and the input table at the end of 3.3 (mode). The widget class column stays empty until the screen exists (Phases 9 to 12); an empty class is allowed and logs a warning when opened.

| Tag | Layer | Mode | Allowed while Downed / Restrained | Takes input | Host only | Pause family |
|---|---|---|---|---|---|---|
| `UI.Screen.MainMenu` | Menu | Menu | n/a (no world) | no | no | no |
| `UI.Screen.SlotSelection` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.NewGameSetup` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.JoinAndHost` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.JoinFailed` | Menu | Menu | n/a | no | no | no |
| `UI.Screen.ServerLobby` | Menu | Menu | n/a | no | yes | no |
| `UI.Screen.Tablet` (v5: the field tablet, replaces Pause, Difficulty, ServerInGame, KnownBlueprints, BuildMenu, Map and StartAgainConfirm; see note 9) | Screen | Menu | **yes, but only the Settings page** (note 9) | no | no (the Server Friends entry inside it is host only) | **yes while the Settings page is shown** (note 9) |
| `UI.Screen.Options` (the **Main Menu** opens it; the tablet does **not**, it hosts the Options panels itself, Step 10.14, open flag F-2) | Screen | Menu | n/a (never opened in the world now) | no | no | no |
| `UI.Screen.Bag` | Screen | Menu (UI only) | no | no | no | no |
| `UI.Screen.Container` | Screen | Screen | no | no | no | no |
| `UI.Screen.Station` | Screen | Screen | no | no | no | no |
| `UI.Screen.Dialogue` | Screen | Dialogue | no | no | no | no |
| `UI.Screen.ChatEntry` | Screen | Menu | **yes** (designer-confirmed, D5) | no | no | no |
| `UI.Screen.Confirm` (the generic confirm overlay, Step 13.7, v3) | Overlay | Screen | **yes** | **yes** | no | no |
| `UI.Screen.SavesPendingPrompt` | Overlay | Screen | **yes** | **yes** | no | no |
| `UI.Screen.Reconnecting` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.HandoverConfirm` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.DeathScreen` | Overlay | Screen | n/a | **yes** | no | no |
| `UI.Screen.DownedOverlay` | Overlay | Gameplay | n/a | no | no | no |
| `UI.Screen.RestrainedPrompt` | Overlay | Gameplay | n/a | no | no | no |
| `UI.Screen.SleepCounter` | Overlay | Gameplay | n/a | no | no | no |

Notes:
1. **(v5: no longer applies, the in-game server widget is now the Server Friends pane inside the tablet, Step 10.15.)** Old text: B17 3.3 listed the in-game server widget as *Screen* mode (movement and combat stay), yet it is reached from the pause menu, which is *Menu* mode and in single player paused. If movement keys move the player behind the server widget, ask the designer whether it should be *Menu*. The row above follows the spec as written. Listed as Appendix D, D-6.
2. **(v5)** The Map is now a page of the tablet; the tablet's input mode is **Menu** (look off, cursor on, the mouse ray works on the 3D screen, Step 10.17).
3. The **Options** screen uses layer *Screen*. **(v5)** Only the Main Menu opens it now; the tablet hosts the same option panels in its own shell. B17 3.5 says "Screen or Menu"; this is a **GUIDE CHOICE (PROPOSED)**. Close it before the Menu layer is removed on `GameFlow.ReadyForGameplay` (Step 12.4).
4. **Dialogue, the Downed overlay, the Restrained prompt and the sleep counter** are driven by their owners' states (Phases 5 and 9). Their rows exist so the screens are registered in one place and so a request by tag works.
5. **Station** is a *processing station* screen (Doc B10). A **crafting** station opens the **bag** (B17 3.5 as amended in Index A115), not this screen.
6. Overlay rows with *Takes input = yes* are the "overlay with buttons" of B17 3.2: they show the cursor and turn look off while they are open.
7. **Intentionally not in the table:** the HUD (it has no tag, it is created by the manager, Step 7.2), the loading cover (Doc B16 pushes its own widget, Step 12.1) and the Scene (no widget; it is a mode).
8. The column **Allowed while Downed / Restrained** is read **only for Screen-layer rows** (B17 3.14). For Menu and Overlay rows "n/a" means the flag is ignored, so leave it false: the death screen, the Downed overlay, the Restrained prompt, the Reconnecting and Handover overlays open while the player is incapacitated, which is the whole point of them.

9. **(v5) The tablet row.** `UI.Screen.Tablet` is one screen with a **page** (`E_TabletPage`: Blueprints, Map, Settings) kept by the manager (Step 5.5). The registry flag `allowedWhileIncapacitated` is **true**, but the manager adds one rule on top: while the player is Downed, Restrained, Arriving or dead, **only the Settings page may be open or opened** (Blueprints and Map are closed or refused). `isPauseFamily` is true, and the **single-player world pause is on only while the Settings page is shown** (Step 5.6). The tablet needs **no `hostOnly`**: the host-only entry is inside the Settings page.
10. **(v5) Overlays inside the tablet.** The generic confirm and the saves-pending prompt are drawn **inside the tablet screen** by instances hosted in `W_Tablet` (Step 10.11), because an overlay on the normal screen stack would appear on the monitor and not on the 3D tablet. Their registry rows stay (a request by tag still works when the tablet is **not** open, for example from the lobby); when the tablet is open, the manager routes the same request to the tablet's own instance. **GUIDE CHOICE (PROPOSED).**

### Step 4.2 — The three request messages

Another framework asks for a screen by sending one of these through the Gameplay Message Subsystem on the local machine (Doc02 11, B17 section 4):

| Message | Payload | Example sender |
|---|---|---|
| `UI.Request.OpenScreen` | `FS_UIOpenScreenMessage` (screenTag, subjectId) | Doc B11 opens `UI.Screen.Container` with the container's stable id (on `Interaction.Container`) |
| `UI.Request.CloseScreen` | `FS_UICloseScreenMessage` (screenTag) | Doc R11 closes `UI.Screen.Dialogue` |
| `UI.Request.ShowRefusal` | `FS_UIShowRefusalMessage` (reasonTag) | Doc B18 client code, when the player presses the key on a refused object |

The sender uses the **same struct and tag**; it never includes a widget header. The request is local. The owning framework still validates on the host (Doc02 19.6; B17 section 6).

The code that receives them is already in the manager (Step 3.5 and 3.7). `handleRefusalRequest` gets its body in Step 6.4.

### Checkpoint 4

- With the Phase 3 test screen, send an `UI.Request.OpenScreen` message from a temporary Blueprint (or a console command, Step 14.2) and see the screen open. Send `UI.Request.CloseScreen` and see it close.
- Output Log shows `Screen opened` / `Screen closed` lines.
- Report: the filled table with the widget classes you already have.

---

## Phase 5 — Input modes, keys, Back and the single-player pause

**Goal:** the manager owns one input mode, switches Enhanced Input mapping contexts with it, the pause / blueprints / map / bag / chat keys toggle their screens by the rules of B17 3.2 (v5: the pause, map and blueprints keys open the one tablet on three pages), and the tablet's Settings page pauses the world in single player only.

### Step 5.1 — The mode rules (what must be true)

B17 3.3 in one table. "Contexts" means the Enhanced Input mapping contexts the manager adds. Names of contexts are PROPOSED (Step 5.2).

| Mode | Cursor / look | What reaches the world | Contexts added by the manager |
|---|---|---|---|
| Gameplay | hidden, look on | everything; interaction is read | `IMC_UIGlobal`, `IMC_GameplayCore`, `IMC_Look`, `IMC_Interaction` |
| Build | hidden, look on | gameplay plus build | the Gameplay set plus `IMC_Build` |
| Screen | shown, look off | movement and combat; interaction **not** read | `IMC_UIGlobal`, `IMC_GameplayCore` |
| Dialogue | shown, look off | advance, choose and Back only; no item use | `IMC_UIGlobal`, `IMC_Dialogue` |
| Menu | shown | nothing | `IMC_UIGlobal` |
| Scene | hidden | nothing; the camera belongs to the scene | none (the pause, map and chat keys are not read) |
| Loading | hidden | nothing; the pause key is not read | none |

Every context carries **keyboard and mouse keys and gamepad keys of the same actions** (a gamepad is supported at launch, D-24; Step 5.8). There is no separate "gamepad context".

Priority when several apply (B17 3.3): **Loading, then Scene, then the Chat entry (an exception: it takes Menu mode even in a dialogue), then Dialogue, then an overlay with buttons (Screen), then the top of the Screen stack, then Build or Gameplay.** The mode is never set by a gameplay framework directly; owners raise their state and the manager follows it.

### Step 5.2 — Create the input assets (placeholders are fine)

In `Content/UI/Input`, create (right-click > Input):

- Input Actions: `IA_Pause`, `IA_OpenBag`, `IA_OpenBlueprints` (v5), and the UI actions `IA_UIBack`, `IA_UIConfirm`, `IA_UINavigate`. (`IA_OpenMap` and `IA_Chat` are Doc B18's; reuse them if they exist, create placeholders if not.)
- Mapping Contexts: `IMC_UIGlobal`, `IMC_GameplayCore`, `IMC_Look`, `IMC_Interaction` (Interact = E, confirmed in Doc B18), `IMC_Build`, `IMC_Dialogue`.

**What is fixed and what is rebindable (v3, designer-confirmed, D-25):**

| Action | Keyboard / mouse | Gamepad (PROPOSED) | Player may rebind? |
|---|---|---|---|
| `IA_Pause` | Escape | Start | **No, fixed** |
| `IA_UIBack` | Escape | B (Circle) | **No, fixed** |
| `IA_UIConfirm`, `IA_UINavigate` | Enter, left click, arrows | A (Cross), D-pad and left stick | **No, fixed** |
| `IA_OpenBag` | I | Y (Triangle) | Yes (data) |
| `IA_OpenMap` | M | View (Touchpad) | Yes (data) |
| `IA_OpenBlueprints` (v5, new) | B | D-pad Up (PROPOSED, see the gamepad note) | Yes (data) |
| `IA_Chat` | Enter | none: **chat entry is keyboard-only on PC** | Yes (keyboard only) |

**(v5) The tablet keys.** `IA_OpenBlueprints` (B), `IA_OpenMap` (M) and `IA_Pause` (Escape) each open the **same** screen, `UI.Screen.Tablet`, on a different page (Blueprints, Map, Settings). Pressing the key of the page that is open lowers the tablet; pressing another page's key while it is up switches the page. **Gamepad (PROPOSED, none of this exists yet; only the keyboard keys are built):** Start opens the tablet on Settings (as Pause did); View opens it on Map (as before); D-pad Up opens it on Blueprints; while it is open, **LB and RB switch the page** (the Common UI tab list's previous and next tab actions) and **B (Circle) lowers it** (`IA_UIBack`, fixed). **Y (Triangle) stays the bag** (`IA_OpenBag`): an earlier proposal to use Y for the tablet was dropped because it collides with the bag. Focus inside a widget drawn on a 3D object is a known risk and must be tested on a bare tablet first (Step 10.17).

The fixed actions sit in `IMC_UIGlobal` as plain mappings **without** the player-mappable setting, so the Controls tab never lists them (Step 13.9). The rebindable defaults are **PROPOSED** and are the designer's to change; B17 3.3 said "Keys are not fixed here" and that stays true for them. Doc B17 3.3 says "everything else is a data mapping that the player may rebind" (the guide's v1 and v2 also listed Pause = Escape as a rebindable default): Pause and Back become two named exceptions to that sentence (D-25). E for interaction is the only confirmed default; other gameplay gamepad defaults belong to Doc B18 and the other owners. If the project already has its gameplay mapping contexts (Doc R04), **split or reuse them**; do not duplicate actions.

Then fill `DA_UIConfig`: `contextsByMode` (the table above), `alwaysOnContexts` empty (the global context is already in each mode's list), `mappingContextPriority`, and the four action pointers.

> **REFERENCE POINT R2** The Reference Project already switches input between menu and gameplay. Read how it adds and removes mapping contexts and how it sets the Common UI input mode; port what works.

### Step 5.3 — Header additions

Add to `LocalUIManager.h` (forward declare `class UInputMappingContext;`):

```cpp
public:
    void pauseKeyPressed();
    void bagKeyPressed();
    void mapKeyPressed();
    void blueprintsKeyPressed();
    void chatKeyPressed();
    bool openTabletPage(E_TabletPage page);
    bool isTabletOpen() const;
    E_TabletPage getTabletPage() const{ return tabletPage; }
    void setSceneActive(bool active);
    void setLoadingActive(bool active);
    void setDialogueActive(bool active);
    void setBuildToolActive(bool active);
    void setIncapacitated(bool active);
    void setSleepSkipActive(bool active);

private:
    void toggleByKey(FGameplayTag screenTag);
    void toggleTabletByKey(E_TabletPage page);
    void updatePause();
    E_TabletPage tabletPage = E_TabletPage::Settings;

    TArray<FGameplayTag> inputOverlayOrder;
    TArray<TWeakObjectPtr<UInputMappingContext>> appliedContexts;
    bool sleepSkipActive = false;
```

### Step 5.4 — Replace the stubs and the refresh function

In `LocalUIManager.cpp`, delete the two Phase 3 stubs and write:

```cpp
E_UIInputMode ULocalUIManager::computeMode() const{
    if(loadingActive){
        return E_UIInputMode::Loading;
    }
    if(sceneActive){
        return E_UIInputMode::Scene;
    }
    if(screenOrder.Contains(T_UI_Screen_ChatEntry)){
        return E_UIInputMode::Menu;
    }
    if(dialogueActive){
        return E_UIInputMode::Dialogue;
    }
    if(inputOverlayOrder.Num() > 0){
        return E_UIInputMode::Screen;
    }
    if(topScreenTag.IsValid()){
        const UDA_UIScreenRegistry* registry = getRegistry();
        const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(topScreenTag) : nullptr;
        if(entry != nullptr){
            return entry->inputMode;
        }
    }
    return buildToolActive ? E_UIInputMode::Build : E_UIInputMode::Gameplay;
}

void ULocalUIManager::applyMode(E_UIInputMode newMode){
    if(newMode == currentMode && appliedContexts.Num() > 0){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UEnhancedInputLocalPlayerSubsystem* input = (localPlayer != nullptr) ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(localPlayer) : nullptr;
    if(config == nullptr || input == nullptr){
        currentMode = newMode;
        return;
    }

    for(int32 index = 0; index < appliedContexts.Num(); index++){
        if(appliedContexts[index].IsValid()){
            input->RemoveMappingContext(appliedContexts[index].Get());
        }
    }
    appliedContexts.Reset();

    if(newMode != E_UIInputMode::Scene && newMode != E_UIInputMode::Loading){
        for(int32 index = 0; index < config->alwaysOnContexts.Num(); index++){
            UInputMappingContext* context = config->alwaysOnContexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    const FS_UIModeContexts* set = config->contextsByMode.Find(newMode);
    if(set != nullptr){
        for(int32 index = 0; index < set->contexts.Num(); index++){
            UInputMappingContext* context = set->contexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    if(newMode != currentMode){
        currentMode = newMode;
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Input mode changed to %d"), *getRoleName(), static_cast<int32>(newMode));
        onInputModeChanged.Broadcast(newMode);
    }
}
```

Replace `refreshTop` (it now also drops entries whose widget has gone, for example after a level change) and extend `openScreen` / `closeScreen`:

```cpp
void ULocalUIManager::refreshTop(){
    for(int32 index = screenOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenOrder[index]);
        if(found == nullptr || !found->IsValid()){
            openWidgets.Remove(screenOrder[index]);
            screenOrder.RemoveAt(index);
        }
    }
    for(int32 index = inputOverlayOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(inputOverlayOrder[index]);
        if(found == nullptr || !found->IsValid()){
            inputOverlayOrder.RemoveAt(index);
        }
    }

    FGameplayTag newTop = (screenOrder.Num() > 0) ? screenOrder.Last() : FGameplayTag();
    if(newTop != topScreenTag){
        topScreenTag = newTop;
        onTopScreenChanged.Broadcast(topScreenTag);
    }
    updatePause();
    applyMode(computeMode());
}
```

In `openScreen`, after `openWidgets.Add(...)`, add:

```cpp
    if(entry->layer == E_UILayer::Overlay && entry->takesInput){
        inputOverlayOrder.Add(screenTag);
    }
```

In `closeScreen`, next to `screenOrder.Remove(screenTag);`, add `inputOverlayOrder.Remove(screenTag);`.

Why the extra `appliedContexts.Num() > 0` test in `applyMode`: the first call after a new layout is attached must still add the contexts even when the mode did not change. If you see held keys stick after a mode change, switch to adding and removing only the difference between the old and new sets.

### Step 5.5 — The keys

`toggleByKey` is the one rule of B17 3.2: "The open key of a screen that is not on top does nothing, and Back pops only the top." Keys are not read in a scene or a loading cover (B17 3.3). The pause key is also not read during the sleep fade (B17 3.9, designer-confirmed D11).

```cpp
void ULocalUIManager::toggleByKey(FGameplayTag screenTag){
    if(loadingActive || sceneActive){
        return;
    }

    if(isScreenOpen(screenTag)){
        if(topScreenTag == screenTag){
            closeScreen(screenTag);
        }
        return;
    }

    FGameplayTag refusal;
    if(!openScreen(screenTag, FGuid(), refusal) && refusal.IsValid()){
        FS_UINoticeRequest request;
        request.kind = E_UINoticeKind::Refusal;
        request.reasonTag = refusal;
        queueNotice(request);
    }
}

void ULocalUIManager::pauseKeyPressed(){
    if(sleepSkipActive){
        return;
    }
    toggleTabletByKey(E_TabletPage::Settings);
}

void ULocalUIManager::bagKeyPressed(){
    toggleByKey(T_UI_Screen_Bag);
}

void ULocalUIManager::mapKeyPressed(){
    toggleTabletByKey(E_TabletPage::Map);
}

void ULocalUIManager::blueprintsKeyPressed(){
    toggleTabletByKey(E_TabletPage::Blueprints);
}

bool ULocalUIManager::isTabletOpen() const{
    return screenOrder.Contains(T_UI_Screen_Tablet);
}

// One key per page. Same page key while it is up lowers the tablet; another page key switches the page.
void ULocalUIManager::toggleTabletByKey(E_TabletPage page){
    if(loadingActive || sceneActive){
        return;
    }
    if(isTabletOpen() && tabletPage == page){
        closeScreen(T_UI_Screen_Tablet);
        return;
    }
    openTabletPage(page);
}

bool ULocalUIManager::openTabletPage(E_TabletPage page){
    // While Downed, Restrained, Arriving or dead only the Settings page is allowed (Step 9.1).
    if(incapacitated && page != E_TabletPage::Settings){
        FS_UINoticeRequest request;
        request.kind = E_UINoticeKind::Refusal;
        request.reasonTag = T_Reason_UI_TabletPageBlocked;   // v5, PROPOSED (Step 2.3)
        queueNotice(request);
        return false;
    }
    tabletPage = page;
    if(!isTabletOpen()){
        FGameplayTag refusal;
        if(!openScreen(T_UI_Screen_Tablet, FGuid(), refusal)){
            if(refusal.IsValid()){
                FS_UINoticeRequest request;
                request.kind = E_UINoticeKind::Refusal;
                request.reasonTag = refusal;
                queueNotice(request);
            }
            return false;
        }
    }
    // The tablet widget follows the page through its own switch (Step 10.11); the manager only stores the page.
    refreshTop();
    updatePause();
    return true;
}

void ULocalUIManager::chatKeyPressed(){
    toggleByKey(T_UI_Screen_ChatEntry);
}
```

`queueNotice` is written in Step 6.3; until then comment that call out. **Two checks are added later:** the bag key gets `canOpenBag` (Phase 11) and, **in v5**, the tablet keys follow the rules of Step 10.10 (the Map page needs no item and the Blueprints page needs a Bag-carrying player only if the designer decides so, D-107). The state setters are plain one-liners that store the flag and call `refreshTop()`:

```cpp
void ULocalUIManager::setSceneActive(bool active){
    sceneActive = active;
    refreshTop();
}
```

Write the same body for `setLoadingActive`, `setDialogueActive`, `setBuildToolActive`, `setSleepSkipActive` (this one does not need `refreshTop`, it only stores the flag). `setIncapacitated` is written in Step 9.1.

Bind the four keys in the PlayerController (the Enhanced Input component belongs to it). The action assets come from `DA_UIConfig`:

```cpp
void AAwakenPlayerController::SetupInputComponent(){
    Super::SetupInputComponent();

    UEnhancedInputComponent* enhanced = Cast<UEnhancedInputComponent>(InputComponent);
    ULocalPlayer* localPlayer = GetLocalPlayer();
    if(enhanced == nullptr || localPlayer == nullptr){
        return;
    }
    ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    if(manager == nullptr || config == nullptr){
        return;
    }

    UInputAction* pause = config->pauseAction.LoadSynchronous();
    if(pause != nullptr){
        enhanced->BindAction(pause, ETriggerEvent::Started, manager, &ULocalUIManager::pauseKeyPressed);
    }
    UInputAction* bag = config->openBagAction.LoadSynchronous();
    if(bag != nullptr){
        enhanced->BindAction(bag, ETriggerEvent::Started, manager, &ULocalUIManager::bagKeyPressed);
    }
    UInputAction* map = config->openMapAction.LoadSynchronous();
    if(map != nullptr){
        enhanced->BindAction(map, ETriggerEvent::Started, manager, &ULocalUIManager::mapKeyPressed);
        // v5: also bind IA_OpenBlueprints to &ULocalUIManager::blueprintsKeyPressed the same way (Step 5.2).
    }
    UInputAction* chat = config->chatAction.LoadSynchronous();
    if(chat != nullptr){
        enhanced->BindAction(chat, ETriggerEvent::Started, manager, &ULocalUIManager::chatKeyPressed);
    }
}
```

`SetupInputComponent`, `BindAction`, `ETriggerEvent` are engine names (Doc02 20.5).

**Closing with the same key while a Menu-mode screen is open.** In Menu mode (bag, pause) game input does not reach the player controller, so the open key cannot also be the close key through the code above. Two parts handle it in the screen base (`ScreenBaseWidget`): the **Back** action (Common UI's back handler) and an optional **close action** that is the same Enhanced Input action as the open key, bound through Common UI. Replace `ScreenBaseWidget` with this version:

Header: add these two lines under the existing includes and above `UCLASS`:

```cpp
#include "Input/UIActionBindingHandle.h"

class UInputAction;
```

Header additions (inside the class):

```cpp
public:
    UScreenBaseWidget(const FObjectInitializer& objectInitializer);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    bool backCloses = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    TObjectPtr<UInputAction> closeAction;

protected:
    virtual bool NativeOnHandleBackAction() override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    FUIActionBindingHandle closeBindingHandle;
```

Source: add these includes under the existing ones:

```cpp
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "Input/CommonUIInputTypes.h"
```

Source additions:

```cpp
UScreenBaseWidget::UScreenBaseWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    bIsBackHandler = true;
}

bool UScreenBaseWidget::NativeOnHandleBackAction(){
    if(backCloses){
        requestClose();
    }
    return true;
}

void UScreenBaseWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(closeAction != nullptr){
        FBindUIActionArgs args(closeAction, FSimpleDelegate::CreateUObject(this, &UScreenBaseWidget::requestClose));
        closeBindingHandle = RegisterUIActionBinding(args);
    }
}

void UScreenBaseWidget::NativeOnDeactivated(){
    closeBindingHandle.Unregister();
    Super::NativeOnDeactivated();
}
```

> **Engine API to confirm in 5.8 (and in the Reference Project):** the `FBindUIActionArgs` constructor that takes an Enhanced Input action, the property name `bIsBackHandler`, and the signature of `NativeOnHandleBackAction`. If any differs, change the call, not the behaviour: *Back closes the top screen; the open key closes its own screen when that screen is on top.* Screens that must not close with Back (the death screen) set `backCloses` to false in their Blueprint defaults. Dialogue's Back asks Doc R11 to end the conversation instead (Step 10.8).

### Step 5.6 — The single-player pause

B17 3.5: "In single player it pauses the world (the only pause); in co-op the world keeps running." Add `updatePause()`:

```cpp
void ULocalUIManager::updatePause(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UWorld* world = (localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr;
    if(world == nullptr){
        return;
    }

    const bool shouldPause = isPauseOpen() && world->GetNetMode() == NM_Standalone;
    if(shouldPause != singlePlayerPaused){
        singlePlayerPaused = shouldPause;
        UGameplayStatics::SetGamePaused(world, shouldPause);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] World paused: %d"), *getRoleName(), shouldPause ? 1 : 0);
    }
}
```

Include `Kismet/GameplayStatics.h`. In `attachToController` add `singlePlayerPaused = false;` (a new world starts unpaused).

Notes:
- `NM_Standalone` as "single player" is a **GUIDE CHOICE (PROPOSED)**: the designer chooses offline or co-op before the server starts (B17 3.5, B20), and offline runs as a standalone game. Doc B20 has no "is offline" query (offline means no session object, B20 3.1), so if offline later runs as a listen server, replace the test with the query the B20 owner adds (Appendix D, D-12).
- The HUD is hidden while the **tablet is up on any page** (v5; the old rule hid it only in the pause menu, B17 3.5): Step 7.4 does that, and `isTabletOpen()` is the test. **GUIDE CHOICE (PROPOSED, D-110).**
- **(v5)** The world pauses (single player only) **only while the tablet's Settings page is shown**: `isPauseOpen()` checks the page. Blueprints and Map **never** pause. Switching from Settings to another page resumes the world; switching to Settings pauses it again, so call `updatePause()` after every page change (done in `openTabletPage`). In co-op nothing ever pauses.
- A Downed or Restrained player keeps the tablet **on the Settings page only** (Step 9.1).

### Step 5.7 — Following the owners' states (template)

The mode of Dialogue, Scene and Loading is set by their owners (B17 3.3). The manager follows **messages that already exist**, with the **owner's payload struct**. You cannot name a struct that is not in your source yet. The pattern is always the same; here it is for the scene. Add the handler declaration to the header, then one registration and one body:

```cpp
// in registerMessageListeners()
listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneStarted, this, &ULocalUIManager::handleSceneStarted));
listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneEnded, this, &ULocalUIManager::handleSceneEnded));

void ULocalUIManager::handleSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    setSceneActive(true);
    closeAllScreensForScene();
}

void ULocalUIManager::handleSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    setSceneActive(false);
}
```

`FS_CinematicSceneMessage` and `T_Cinematic_SceneStarted` are **illustrative names**: use the real struct and tag variable from Doc R17's code. `closeAllScreensForScene` is written in Step 9.2.

Do the same for each row (the spec's field lists are in Appendix B):

| State | Messages that set it | Calls |
|---|---|---|
| Scene | `Cinematic.SceneStarted`, `Cinematic.SceneEnded` (R17) | `setSceneActive` |
| Loading | `GameFlow.LoadStarted`, `GameFlow.LoadCompleted` and Doc B16's cover (the cover lives in the Loading layer) | `setLoadingActive` |
| Dialogue | `Dialogue.NodeReached`, `Dialogue.Completed` (R11), or the state tag `Dialogue.State.Active` | `setDialogueActive` |
| Build | the Building tool in/out message of Doc B01 (read B01's code for the name) | `setBuildToolActive` |
| Sleep skip | `Time.SkipStarted`, `Time.SkipEnded` (R12) | `setSleepSkipActive` |

> **STOP 5.7** If an owner framework is not in the source yet, leave its row out and add the line when it appears. Use the dev command of Step 14.2 (`Awaken.UI.Mode`) to test each mode meanwhile.

### Step 5.8 — Gamepad and focus (new in v3, PROPOSED)

A gamepad is supported at launch (designer's decision, D-24): it serves players who use a controller on a PC and is the base for a console version later. B17 3.3 and Decision D7 said "no gamepad at launch"; the designer reversed that for v3. This step adds only what the UI needs; the owners of look, movement and interaction add their own gamepad keys to the contexts of Step 5.2.

1. **One focus target per screen.** Common UI moves focus with the D-pad and left stick. Every `UScreenBaseWidget` child overrides `GetDesiredFocusTarget()` and returns its first usable widget (the first slot or button). The Options screen `W_Settings` returns the first row of the **active panel** (Step 13.17; a panel is a Common User Widget and has no `GetDesiredFocusTarget` of its own). The confirm overlay returns its **safe** button (Step 13.7).
2. **The cursor follows the device.** While the last input was a gamepad the cursor is hidden and the focused widget shows a focus ring; a mouse move shows the cursor again. Do this from the Common UI input-type change event (`UCommonInputSubsystem`, "input method changed"), **not** by polling each frame. There is **no virtual cursor**: the designer chose focus-based navigation (D-33 explains how the bag works with it).
3. **Button glyphs.** A prompt that names a key (Step 8.1) shows the glyph of the **current device**: use Common UI's action widget bound to the action asset, so Xbox, PlayStation and keyboard glyphs come from the controller data of Step 1.3, and the label follows a rebound key. The hold ring is the same for both devices.
4. **Hold actions** (Save, Sleep, Escape, Harvest) work on a gamepad button the same way. "Press once instead of hold" (Step 13.10) applies to both devices.
5. **Chat entry is keyboard-only** on PC. A gamepad player still **sees** the chat; typing needs a keyboard (a platform on-screen keyboard is console-version work, outside this guide).
6. **Look, deadzone, invert Y and vibration** are settings (Step 13.10): the look values are read by Doc B04, the deadzone by the input setup, vibration by whoever plays force feedback.

> **Engine API to confirm in 5.8 (F.1):** `UCommonInputSubsystem::GetCurrentInputType` and its input-method-changed delegate, `UCommonActivatableWidget::GetDesiredFocusTarget`, the Common UI action widget and its controller data classes.

### Checkpoint 5

- Compile.
- In the editor: Escape opens and closes the test pause screen; the cursor shows in Menu mode and hides again; in single player (Standalone) the world stops while the pause screen is open, and in a listen-server session (Play as Listen Server) it does not.
- `Awaken.UI.Mode Scene` (Step 14.2) removes movement and look; `Awaken.UI.Mode Gameplay` restores them.
- Press the open key of a screen twice: the second press closes it only when it is on top.
- Report with the Output Log lines (`Input mode changed to ...`).
- Pause and Back work from the keyboard **and** from a gamepad (Start; B). The screens of Step 5.8 take focus on a gamepad.

---

## Phase 6 — Text, refusal reasons and notices

**Goal:** every string on screen is a text key; the one notice line shows the four notice events and refusal reasons, queued, merged and ordered; nothing else is shown as a notification.

### Step 6.1 — Text access

Text comes only from Doc R10 (`ULocalizationService`, a game-instance subsystem; B17 section 1, R10 3.9). The UI never holds text. Add two small helpers to the manager; until the service exists, they return a visible marker so a missing text is never silent:

```cpp
FText ULocalUIManager::resolveText(FName textKey) const{
    return FText::FromString(FString::Printf(TEXT("[%s]"), *textKey.ToString()));
}

FText ULocalUIManager::resolveReason(FGameplayTag reasonTag) const{
    return FText::FromString(FString::Printf(TEXT("[%s]"), *reasonTag.ToString()));
}
```

Declare both in the **public** section of the header (`FText resolveText(FName textKey) const;` `FText resolveReason(FGameplayTag reasonTag) const;`, both `UFUNCTION(BlueprintPure)`); the HUD root of Step 8.1 and the screens call them. **When `ULocalizationService` exists**, replace the two bodies:

- `resolveText` calls the service's text lookup for the key (R10 lists `GetText`, `FormatText`; use the casing the real code has).
- `resolveReason` looks the reason tag up in `DT_ReasonText` (one table from a reason tag to a key, B17 3.14, R10 3.9) and then calls `resolveText` with the key found. A missing row returns the marker and writes a `Warning` line.

Every screen Blueprint shows text through these two functions (or through the service directly), **never** a literal string. Rebuild cached text on `Localization.CultureChanged` (R10 3.5): widgets bound to text objects refresh by themselves; a screen that builds its text once listens to that message and rebuilds. The language switch itself is part of the settings (Phase 13).

### Step 6.2 — The text keys this framework needs

All keys live in `ST_UI` (screen titles, buttons, notices) or `ST_Reasons` (refusals), owned by Doc R10. Confirmed or listed by R10 already: `UI.SlotList.NeverSaved`, `UI.Coop.SaveNote` (with the argument Minutes), `Reason.Interaction.BagFull`, `UI.Crafting.DropHere`, `UI.Crafting.NeedsStation`, `UI.Inventory.Page.Weapons`, `.Tools`, `.Consumables`, `.Materials`, `.Others`, `UI.Inventory.Hover.Specs`, `UI.Inventory.Hover.Durability`, `Reason.Inventory.CannotOpenHere`, and the four sleep reasons `Reason.Time.WindowClosed`, `NotCounted`, `InScene`, `SkipRunning`.

**GUIDE CHOICE (PROPOSED), the keys for the notice lines** (R10 names none; the wording is the designer's): `UI.Notice.SaveSucceeded`, `UI.Notice.SaveFailed`, `UI.Notice.ItemDidNotFit`, `UI.Notice.ItemsDidNotFit` (plural, with `{Count}`), `UI.Notice.Unlocked`, `UI.Notice.UnlockedMany` (with `{Count}`), `UI.Notice.WorldOlderThanCharacter`. Plural keys are owned by R10 (B17 3.8). Ask the designer for the English wording and have it added to `ST_UI`; never write the text into code.

Also needed and not yet keyed: the tablet entries and pages (`UI.Tablet.*`, `UI.Blueprints.Variants`, `UI.Blueprints.Build`, `UI.Blueprints.Materials`, `UI.Map.Location`, `UI.Map.Nearby`, `UI.Server.Tab.Players`, `UI.Server.Tab.Invite`, `UI.Server.Tab.Banned`, the Server Friends buttons, `Reason.UI.TabletPageBlocked`; all PROPOSED, v5), the saves-still-writing prompt (Cancel / Leave anyway), the death screen and the lobby texts. Collect them as the screens are built (Phases 9 to 12) and send the list to the R10 owner as one batch.

### Step 6.3 — The notice queue

Rules (B17 3.8, all numbers are data in `DA_UIConfig`):
- One place, one line at a time.
- Order: failures first. The order number per kind is `noticeOrderByKind`.
- Events that arrive together (inside `noticeMergeWindowSeconds`) with the same kind and key make **one line with a count**.
- A **failed-save line is never dropped or hidden** behind a later line.
- When the queue is full, drop the waiting line with the highest order number that is not a failed save.
- A message about an unreadable save file is **not** a notice (it is shown on the loading cover, Doc B16).
- No Save in progress refusal exists (saves queue, R13 3.11).

Header additions:

```cpp
public:
    void queueNotice(const FS_UINoticeRequest& request);

    UFUNCTION(BlueprintCallable, Category="UI")
    void showRefusal(FGameplayTag reasonTag);

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeShown onNoticeShown;

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeCleared onNoticeCleared;

private:
    void showNextNotice();
    int32 getNoticeOrder(E_UINoticeKind kind) const;
    FText buildNoticeText(const FS_UINoticeRequest& request) const;

    TArray<FS_UINoticeRequest> noticeQueue;
    FS_UINoticeRequest currentNotice;
    bool noticeShowing = false;
    double currentNoticeShownAt = 0.0;
    FTimerHandle noticeTimerHandle;
```

Source:

```cpp
int32 ULocalUIManager::getNoticeOrder(E_UINoticeKind kind) const{
    const UDA_UIConfig* config = getConfig();
    if(config != nullptr){
        const int32* found = config->noticeOrderByKind.Find(kind);
        if(found != nullptr){
            return *found;
        }
    }
    return static_cast<int32>(kind);
}

void ULocalUIManager::showRefusal(FGameplayTag reasonTag){
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::Refusal;
    request.reasonTag = reasonTag;
    queueNotice(request);
}

void ULocalUIManager::queueNotice(const FS_UINoticeRequest& request){
    const UDA_UIConfig* config = getConfig();
    const int32 maxLength = (config != nullptr) ? config->noticeQueueLength : 8;
    const double mergeWindow = (config != nullptr) ? config->noticeMergeWindowSeconds : 0.5;

    if(noticeShowing && currentNotice.kind == request.kind && currentNotice.textKey == request.textKey && currentNotice.reasonTag == request.reasonTag){
        if(FPlatformTime::Seconds() - currentNoticeShownAt <= mergeWindow){
            currentNotice.count += request.count;
            onNoticeShown.Broadcast(buildNoticeText(currentNotice));
            return;
        }
    }

    for(int32 index = 0; index < noticeQueue.Num(); index++){
        FS_UINoticeRequest& waiting = noticeQueue[index];
        if(waiting.kind == request.kind && waiting.textKey == request.textKey && waiting.reasonTag == request.reasonTag){
            waiting.count += request.count;
            return;
        }
    }

    int32 insertAt = noticeQueue.Num();
    for(int32 index = 0; index < noticeQueue.Num(); index++){
        if(getNoticeOrder(request.kind) < getNoticeOrder(noticeQueue[index].kind)){
            insertAt = index;
            break;
        }
    }
    noticeQueue.Insert(request, insertAt);

    while(noticeQueue.Num() > maxLength){
        int32 dropIndex = -1;
        int32 dropOrder = -1;
        for(int32 index = 0; index < noticeQueue.Num(); index++){
            if(noticeQueue[index].kind == E_UINoticeKind::SaveFailed){
                continue;
            }
            const int32 order = getNoticeOrder(noticeQueue[index].kind);
            if(order >= dropOrder){
                dropOrder = order;
                dropIndex = index;
            }
        }
        if(dropIndex < 0){
            break;
        }
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice dropped: kind %d, queue full"), *getRoleName(), static_cast<int32>(noticeQueue[dropIndex].kind));
        noticeQueue.RemoveAt(dropIndex);
    }

    if(!noticeShowing){
        showNextNotice();
    }
}

FText ULocalUIManager::buildNoticeText(const FS_UINoticeRequest& request) const{
    if(request.kind == E_UINoticeKind::Refusal){
        return resolveReason(request.reasonTag);
    }
    return resolveText(request.textKey);
}

void ULocalUIManager::showNextNotice(){
    ULocalPlayer* localPlayer = GetLocalPlayer();
    UGameInstance* gameInstance = (localPlayer != nullptr) ? localPlayer->GetGameInstance() : nullptr;
    if(gameInstance == nullptr){
        return;
    }

    if(noticeQueue.Num() == 0){
        noticeShowing = false;
        onNoticeCleared.Broadcast();
        return;
    }

    currentNotice = noticeQueue[0];
    noticeQueue.RemoveAt(0);
    noticeShowing = true;
    currentNoticeShownAt = FPlatformTime::Seconds();
    onNoticeShown.Broadcast(buildNoticeText(currentNotice));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice shown: kind %d, key %s, reason %s"), *getRoleName(), static_cast<int32>(currentNotice.kind), *currentNotice.textKey.ToString(), *currentNotice.reasonTag.ToString());

    const UDA_UIConfig* config = getConfig();
    const float seconds = (config != nullptr) ? config->noticeSeconds : 2.5f;
    gameInstance->GetTimerManager().SetTimer(noticeTimerHandle, this, &ULocalUIManager::showNextNotice, seconds, false);
}
```

Notes:
- The timer is on the **game instance**, not on a world, so it survives a map change (the manager does too).
- The plural text for a merged line (count above 1) is chosen by `resolveText` through the plural key of R10. Until R10's plural helper exists the line shows the single key; that is acceptable for the first test.
- The merge test uses the real clock (`FPlatformTime::Seconds`) on purpose: a notice is presentation, not a game timer (Doc02 19.4).
- Include `TimerManager.h`, `Engine/GameInstance.h`, `HAL/PlatformTime.h`.

### Step 6.4 — The refusal body and the notice events

Replace the empty `handleRefusalRequest` stub:

```cpp
void ULocalUIManager::handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message){
    showRefusal(message.reasonTag);
}
```

Now follow the **four notice events** (B17 3.8, 9). Each is a listener in `registerMessageListeners()` with the owner's payload, plus a small handler. **Read the owner's struct from the source.** The fields the spec lists:

| Message | Owner | Payload fields (spec) | Notice |
|---|---|---|---|
| `Save.Completed` | R13 | scope, player | `SaveSucceeded`, key `UI.Notice.SaveSucceeded` |
| `Save.Failed` | R13 | scope, player | `SaveFailed`, key `UI.Notice.SaveFailed` (never dropped) |
| `Inventory.GrantDropped` | R01 | player, item id, quantity | `ItemDidNotFit`, key `UI.Notice.ItemDidNotFit`; several together merge into one line with a count |
| `Progression.UnlockGranted` | R06 | (the unlock tag) | `Unlocked`, key `UI.Notice.Unlocked`; the "New Blueprint Learned" notification **ignores story and discovery tags** (R06 guide review; discovery decided Dec 22, 2026) |
| `Save.WorldOlderThanCharacter` (PROPOSED) | R13 | none | `WorldOlderThanCharacter`, once at join |

`Save.Started` shows **nothing** (B17: no Save in progress line). Every other notification of earlier drafts (weapon broke, station ready, harvest popup, critical-meter warning) stays **hidden** unless the designer decides otherwise (B17 3.8, section 9): do not add listeners for them.

Delivery check (Doc02 19.2): `Inventory.GrantDropped` is "Server only, then local to the owning player" and `Save.*` is "Server, then local to the owning player": raise the notice **only** for the local owner's own events (compare the payload's player with the local player), so a listen-server host does not see a guest's notices.

### Checkpoint 6

- Compile.
- `Awaken.UI.Notice SaveFailed` then `Awaken.UI.Notice SaveSucceeded` (Step 14.2) while the first still shows: the failed line shows first, the succeeded line waits, each shows for `noticeSeconds`, and nothing overlaps.
- Send the same notice three times within the merge window: one line, count 3.
- Send nine different notices at once: the queue keeps at most `noticeQueueLength`, and a failed-save line is never the one dropped.
- A `UI.Request.ShowRefusal` message with a reason tag shows one line (the marker text until R10 exists).
- Report to the designer with the key list for R10.

---

## Phase 7 — The always-there HUD

**Goal:** the five meter elements and the minimap (v3.12) show in the bottom right, fed by their owners' messages, hideable by a setting, hidden while the field tablet (any page) or a scene is up. Nothing else is on the HUD all the time.

### Step 7.1 — The element widget base

`Public/UIFramework/HUDElementWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "GameplayTagContainer.h"
#include "HUDElementWidget.generated.h"

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDElementWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category="HUD")
    FGameplayTag elementTag;

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onNumbersChanged(float current, float maximum);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onTierChanged(int32 tier);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onArmorChanged(bool equipped, float wearFraction);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptChanged(const FText& verbText, const FText& objectName, const FText& keyText, bool isHold);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptCleared();

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldStarted(float durationSeconds);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldCancelled(const FText& reasonText);

    // v3.9: raised by the root when the element enters or leaves its warning state (Step 7.11).
    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onWarningChanged(bool warning);
};
```

The base declares **events only**; the designer's UMG draws the bar, the icon or the ring. One Blueprint child per element: `WBP_HUD_Health`, `WBP_HUD_Stamina`, `WBP_HUD_Hunger`, `WBP_HUD_Thirst`, `WBP_HUD_ExternalArmor`, and later `WBP_HUD_InteractionPrompt`. **v3.9:** the five element widgets share one Blueprint parent, `WBP_HUD_ElementBase` (a child of `UHUDElementWidget`, Step 7.12), so the opacity rule is written once. The `.cpp` file only needs the class to exist (an empty translation unit with `#include "UIFramework/HUDElementWidget.h"`).

The hold ring is **time-based** (a start time and a duration), not a per-frame value (Doc02 8: cosmetic progress is computed from a start time plus a duration): `onHoldStarted` hands over the duration, the widget animates itself, and `onHoldCancelled` resets it.

### Step 7.2 — The HUD root widget

It creates the elements from the `DA_HUDElement` assets, lives on the HUD layer for the session (B17 3.14), and never takes input focus.

`Public/UIFramework/HUDRootWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "GameplayTagContainer.h"
#include "HUDRootWidget.generated.h"

class UPanelWidget;
class UHUDElementWidget;
class UDA_HUDElement;

UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDRootWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    void feedNumbers(const FGameplayTag& elementTag, float current, float maximum);
    void feedTier(const FGameplayTag& elementTag, int32 tier);
    void feedArmor(bool equipped, float wearFraction);
    void setElementActive(const FGameplayTag& elementTag, bool active);
    void setMeterOff(const FGameplayTag& meterTag, bool isOff);
    void setHiddenBySetting(bool hidden);
    void setHiddenByContext(bool hidden);
    UHUDElementWidget* findElement(const FGameplayTag& elementTag) const;

protected:
    virtual void NativeOnActivated() override;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UPanelWidget> elementPanel;

private:
    void buildElements();
    void refreshElement(const FGameplayTag& elementTag);
    void refreshAll();
    void updateWarning(const FGameplayTag& elementTag, bool warning);

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UHUDElementWidget>> elements;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_HUDElement>> definitions;

    TMap<FGameplayTag, bool> ruleStateByElement;
    TSet<FGameplayTag> metersOff;
    TMap<FGameplayTag, bool> warningState;
    bool hiddenBySetting = false;
    bool hiddenByContext = false;
};
```

`Private/UIFramework/HUDRootWidget.cpp`

```cpp
#include "UIFramework/HUDRootWidget.h"
#include "UIFramework/HUDElementWidget.h"
#include "UIFramework/DA_HUDElement.h"
#include "UIFramework/AwakenUILog.h"
#include "Components/PanelWidget.h"
#include "Engine/AssetManager.h"

void UHUDRootWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(elements.Num() == 0){
        buildElements();
    }
    refreshAll();
}

void UHUDRootWidget::buildElements(){
    if(elementPanel == nullptr){
        return;
    }

    UAssetManager& manager = UAssetManager::Get();
    TArray<FPrimaryAssetId> ids;
    manager.GetPrimaryAssetIdList(FPrimaryAssetType("UIHUDElement"), ids);

    TArray<UDA_HUDElement*> sorted;
    for(int32 index = 0; index < ids.Num(); index++){
        UDA_HUDElement* definition = Cast<UDA_HUDElement>(manager.GetPrimaryAssetPath(ids[index]).TryLoad());
        if(definition == nullptr){
            continue;
        }
        int32 insertAt = sorted.Num();
        for(int32 position = 0; position < sorted.Num(); position++){
            if(definition->priority < sorted[position]->priority){
                insertAt = position;
                break;
            }
        }
        sorted.Insert(definition, insertAt);
    }

    for(int32 index = 0; index < sorted.Num(); index++){
        UDA_HUDElement* definition = sorted[index];
        TSubclassOf<UHUDElementWidget> widgetClass = definition->widgetClass.LoadSynchronous();
        if(widgetClass == nullptr){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s has no widget class"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
            continue;
        }
        UHUDElementWidget* element = CreateWidget<UHUDElementWidget>(GetOwningPlayer(), widgetClass);
        if(element == nullptr){
            continue;
        }
        element->elementTag = definition->elementTag;
        elementPanel->AddChild(element);
        elements.Add(definition->elementTag, element);
        definitions.Add(definition->elementTag, definition);
        ruleStateByElement.Add(definition->elementTag, definition->visibilityRule == E_HUDVisibilityRule::WhileActive ? false : true);
        if(definition->visibilityRule == E_HUDVisibilityRule::WhenChanged){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] HUD element %s uses WhenChanged, which is not implemented (all five launch elements use Always)"), *getUIRoleName(GetWorld()), *definition->elementTag.ToString());
        }
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD built with %d elements"), *getUIRoleName(GetWorld()), elements.Num());
}

UHUDElementWidget* UHUDRootWidget::findElement(const FGameplayTag& elementTag) const{
    const TObjectPtr<UHUDElementWidget>* found = elements.Find(elementTag);
    return (found != nullptr) ? found->Get() : nullptr;
}

void UHUDRootWidget::feedNumbers(const FGameplayTag& elementTag, float current, float maximum){
    UHUDElementWidget* element = findElement(elementTag);
    if(element == nullptr){
        return;
    }
    element->onNumbersChanged(current, maximum);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(definition != nullptr && definition->Get()->visibilityRule == E_HUDVisibilityRule::WhenBelowFull){
        ruleStateByElement.Add(elementTag, current < maximum);
    }
    if(definition != nullptr && definition->Get()->warningFraction > 0.0f){
        updateWarning(elementTag, maximum > 0.0f && (current / maximum) <= definition->Get()->warningFraction);
    }
    refreshElement(elementTag);
}

void UHUDRootWidget::feedTier(const FGameplayTag& elementTag, int32 tier){
    UHUDElementWidget* element = findElement(elementTag);
    if(element == nullptr){
        return;
    }
    element->onTierChanged(tier);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(definition != nullptr && definition->Get()->warningTier >= 0){
        updateWarning(elementTag, tier >= definition->Get()->warningTier);
    }
}

void UHUDRootWidget::feedArmor(bool equipped, float wearFraction){
    UHUDElementWidget* element = findElement(T_UI_HUD_ExternalArmor);
    if(element == nullptr){
        return;
    }
    element->onArmorChanged(equipped, wearFraction);

    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(T_UI_HUD_ExternalArmor);
    if(definition != nullptr){
        const float limit = definition->Get()->warningFraction;
        updateWarning(T_UI_HUD_ExternalArmor, equipped && limit > 0.0f && wearFraction <= limit);
    }
}

void UHUDRootWidget::updateWarning(const FGameplayTag& elementTag, bool warning){
    const bool* known = warningState.Find(elementTag);
    if(known != nullptr && *known == warning){
        return;
    }
    warningState.Add(elementTag, warning);
    UHUDElementWidget* element = findElement(elementTag);
    if(element != nullptr){
        element->onWarningChanged(warning);
    }
}

void UHUDRootWidget::setElementActive(const FGameplayTag& elementTag, bool active){
    ruleStateByElement.Add(elementTag, active);
    refreshElement(elementTag);
}

void UHUDRootWidget::setMeterOff(const FGameplayTag& meterTag, bool isOff){
    if(isOff){
        metersOff.Add(meterTag);
    }else{
        metersOff.Remove(meterTag);
    }
    refreshAll();
}

void UHUDRootWidget::setHiddenBySetting(bool hidden){
    hiddenBySetting = hidden;
    refreshAll();
}

void UHUDRootWidget::setHiddenByContext(bool hidden){
    hiddenByContext = hidden;
    SetVisibility(hidden ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void UHUDRootWidget::refreshElement(const FGameplayTag& elementTag){
    UHUDElementWidget* element = findElement(elementTag);
    const TObjectPtr<UDA_HUDElement>* definition = definitions.Find(elementTag);
    if(element == nullptr || definition == nullptr){
        return;
    }

    bool show = true;
    if(definition->Get()->hiddenByHideHudSetting && hiddenBySetting){
        show = false;
    }
    if(definition->Get()->hideWhenMeterOffTag.IsValid() && metersOff.Contains(definition->Get()->hideWhenMeterOffTag)){
        show = false;
    }
    const bool* ruleState = ruleStateByElement.Find(elementTag);
    if(ruleState != nullptr && !*ruleState){
        show = false;
    }
    element->SetVisibility(show ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UHUDRootWidget::refreshAll(){
    for(const TPair<FGameplayTag, TObjectPtr<UHUDElementWidget>>& pair : elements){
        refreshElement(pair.Key);
    }
}
```

(The range-for loop at the end is the one place the file uses the engine's container iteration; its braces follow Doc02 20.4. `T_UI_HUD_ExternalArmor` needs `#include "UIFramework/02Tags/T_UIFramework.h"`.)

Rules this code gives (B17 3.4, 3.14): each element is data; the visibility rule is data (`Always`, `WhenBelowFull` and `WhileActive` are implemented; `WhenChanged` is **not used at launch** and logs a warning if a data asset picks it, a GUIDE CHOICE listed as D-7); `hiddenByHideHudSetting` and the Peaceful meter switch are data on the element.

**Blueprint:** create `WBP_HUDRoot` as a child of `UHUDRootWidget`. Put a panel named `elementPanel` anchored **bottom right** (designer-confirmed, Index A87). **v3.9:** `elementPanel` is an **Overlay** with a fixed size (Step 7.10), not a vertical box: the chosen design draws health and stamina as one ring, so the five elements are drawn on top of each other in one shared box, each in its own part of it (D-71). The C++ needs no change for this: `elementPanel` is a `UPanelWidget` and `AddChild` works on an Overlay. Set the root's visibility to *Self Hit Test Invisible* so it never takes the mouse.

### Step 7.3 — The element data assets (five meters; the minimap is a sixth, v3.12)

Create five `DA_HUDElement` assets in `Content/UI/Data` (one per element) with these values. All use `Always` (designer-confirmed, Index A87, item 93).

| Asset | `elementTag` | `feedMessageTag` | `visibilityRule` | `hideWhenMeterOffTag` | `hiddenByHideHudSetting` |
|---|---|---|---|---|---|
| `DA_HUDElement_Health` | `UI.HUD.Health` | `Stats.HPChanged` | Always | none | yes |
| `DA_HUDElement_Stamina` | `UI.HUD.Stamina` | `Stats.StaminaChanged` | Always | none | yes |
| `DA_HUDElement_Hunger` | `UI.HUD.Hunger` | none (v3.10: read on a timer, Step 7.11) | Always | the Hunger meter tag (Doc B03) | yes |
| `DA_HUDElement_Thirst` | `UI.HUD.Thirst` | none (v3.10: read on a timer, Step 7.11) | Always | the Thirst meter tag (Doc B03) | yes |
| `DA_HUDElement_ExternalArmor` | `UI.HUD.ExternalArmor` | `Equipment.ArmorEquipped` (and `ArmorUnequipped`) | Always | none | yes |

Shows (B17 3.4): health = current out of the fixed 100; stamina = current and maximum; hunger and thirst = the meter as a **small full ring that follows its value** (v3.12, D-85 and D-79; the tier only sets the color and the warning; the spec text of B17 3.4 says "by tier" and is to follow the designer's change); **health and stamina show no numbers** (D-86); external armor = the armor worn and its wear, **no clothes**. Nothing else is added: **no hotbar, no illness/fatigue/low-health icons, no blood indicator, no carry or ammo display, no boss bar, no damage numbers, no hit markers, no clock** (B17 3.4, "Not shown at all"; **v3.12: that list also said "no minimap"; the designer has decided on a minimap, Step 7.13, D-88**).

**v3.9, GUIDE CHOICE (PROPOSED, D-74):** set these two columns on the same five assets. `priority` is the draw order (the elements are drawn on top of each other in one Overlay, Step 7.10); `warningFraction` and `warningTier` are the thresholds of the warning state (Step 7.7). All are starting data, tuned in playtest (Doc00 2.7).

| Asset | `priority` | `warningFraction` | `warningTier` |
|---|---|---|---|
| `DA_HUDElement_Health` | 0 | 0.25 | -1 |
| `DA_HUDElement_Stamina` | 1 | 0.20 | -1 |
| `DA_HUDElement_Hunger` | 2 | 0 | 2 |
| `DA_HUDElement_Thirst` | 3 | 0 | 2 |
| `DA_HUDElement_ExternalArmor` | 4 | 0.20 | -1 |

**v3.10:** hunger and thirst are fed **both** a value (`feedNumbers`, for the ring) and a tier (`feedTier`, for the color and the warning). Their `warningFraction` stays 0 on purpose: the warning of these two comes from `warningTier` (tier 2 or worse), and the tier limits stay in the survival data (`DA_SurvivalMeterDefinition.tierThresholds`), so the HUD does not hold a copy.

**v3.12:** a **sixth asset**, `DA_HUDElement_Minimap` (`elementTag` `UI.HUD.Minimap`, `feedMessageTag` none, rule `Always`, `hideWhenMeterOffTag` none, `hiddenByHideHudSetting` yes, `priority` 5, `warningFraction` 0, `warningTier` -1), is added when the minimap is built (Step 7.13; it needs the new tag of Step 2.3).

The element widgets and their assets go in the `Primary Asset Types to Scan` of Step 2.7 (directory `/Game/UI/Data`).

### Step 7.4 — Show and hide rules

Add to the manager (`TWeakObjectPtr<UHUDRootWidget> hudRoot;`, forward declare the class):

```cpp
public:
    void showHud();
    void hideHudForContext(bool hidden);

void ULocalUIManager::showHud(){
    if(hudRoot.IsValid()){
        return;
    }
    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        return;
    }
    TSubclassOf<UHUDRootWidget> hudClass = config->hudRootClass.LoadSynchronous();
    UCommonActivatableWidget* widget = pushToLayer(E_UILayer::Hud, hudClass);
    hudRoot = Cast<UHUDRootWidget>(widget);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD shown"), *getRoleName());
}
```

Set `hudRootClass` in `DA_UIConfig` (already declared in Step 2.5) to `WBP_HUDRoot`.

When the HUD appears: on `GameFlow.ReadyForGameplay` (B06, local) **after** the cover has fully gone (`OnLoadingFinished`, B16: "HUD may start its first update"). On `GameFlow.ReadyForGameplay` also remove the Menu layer (Step 12.4).

When the HUD is hidden (the whole root, `setHiddenByContext`): while the **field tablet** is up on any page (v5; was: the pause menu, B17 3.5), while a **scene** plays (B17 3.9), and while the loading cover is up. Call it from `refreshTop()`:

```cpp
    if(hudRoot.IsValid()){
        hudRoot->setHiddenByContext(isPauseOpen() || sceneActive || loadingActive);
    }
```

The **Hide HUD setting** (B17 3.4: "the player can hide them in the game settings, a local setting kept per machine") is read through one function in the manager, `bool readHideHudSetting() const`, which returns false until the settings framework exists (Phase 13, Step 13.12 replaces it with a read of the local settings). The HUD calls `setHiddenBySetting(readHideHudSetting())` when it appears and again on `Settings.Changed` (Step 13.12). The setting hides **only these five elements and the minimap** (v3.12), not the prompt, overlays or chat.

For Hunger and Thirst, read once when the HUD appears whether the Peaceful options switched each meter off (Doc B13, stored in the world and carried by the Difficulty carrier, read as state): call `setMeterOff(meterTag, true)` for a switched-off meter. They are fixed before the server is created, so they do not change during a session; if the designer's Peaceful options can change later, also follow `Difficulty.Changed`.

### Step 7.5 — Feeding an element (worked example: health)

Every feed follows the same rule: **read the current state once when the HUD appears** (a client that joins late, a respawn or a reload has missed earlier messages), **then follow the message**. The message is raised on the owning player's machine only (R08 delivery), so no player check is needed for health and stamina.

In `UHUDRootWidget` add (header: the handler declaration and `TArray<FGameplayMessageListenerHandle> feedHandles;`; source: register in `NativeOnActivated`, unregister in a new `NativeOnDeactivated`):

```cpp
// registration, after buildElements()
UGameInstance* gameInstance = GetGameInstance();
UGameplayMessageSubsystem* router = (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
if(router != nullptr){
    feedHandles.Add(router->RegisterListener(T_Stats_HPChanged, this, &UHUDRootWidget::handleHealthChanged));
}

void UHUDRootWidget::handleHealthChanged(FGameplayTag channel, const FS_StatChangedMessage& message){
    feedNumbers(T_UI_HUD_Health, message.newValue, message.maxValue);
}
```

`FS_StatChangedMessage`, `T_Stats_HPChanged` and the field names `newValue`, `maxValue` are **illustrative**: Doc R08 lists the payload as `NewValue, MaxValue, SourceTag, PlayerId`; use the real struct, tag variable and field names from the R08 code. Then the initial read: call the Stats owner's public query for current and maximum health and pass it to `feedNumbers`.

The other four elements, same pattern:

| Element | Message(s) | Fields (spec) | Call |
|---|---|---|---|
| Stamina | `Stats.StaminaChanged` (R08) | NewValue, MaxValue, PlayerId | `feedNumbers(T_UI_HUD_Stamina, ...)` |
| Hunger / Thirst | **No message carries the value** (v3.10, D-81): `Survival.Meter.TierChanged` (B03) fires only when the tier changes. The HUD **reads the meter on a timer** (`pollSurvival`, Step 7.11) from the survival component on the PlayerState | `currentValue`, `currentTierIndex` of `FS_SurvivalMeterState`, and `maxValue` of the meter definition | `feedNumbers(T_UI_HUD_Hunger or T_UI_HUD_Thirst, value, maxValue)` and `feedTier(..., tier)`, each only when it changed |
| External armor | `Equipment.ArmorEquipped` / `ArmorUnequipped` (R05) | StackIndex, ItemInstanceID | read the wear from the equipment query, then `feedArmor(equipped, wearFraction)` |
| Minimap (v3.13) | **No message.** The widget reads on a short timer (Step 7.13 and 7.14): the water registry's `sampleGroundTypes` for the ground, the controller's view yaw, the player list for the friends, `UPlayerMapPositionComponent` for a far friend | the player's position and yaw, the friends' positions, the ground around | `UHUDMinimapController` (written, not compiled) |

External armor shows the wear, which the message does not carry (only the stack index and the instance id): read the wear from Doc R05's query when the message arrives. The armor stack cap is 14 and the last stacked absorbs first (designer ruling); the HUD shows what the owner reports, it never works that out.

### Step 7.6 — A development feed

So the HUD is testable before the owners exist, each feed function (`feedNumbers`, `feedTier`, `feedArmor`, `setElementActive`) is public. The console commands of Step 14.2 call them directly (`Awaken.UI.Feed health 70 100`). Use it for the first on-screen check.

### Step 7.7 — The HUD look (designer-confirmed in v3.9, reworked in v3.12)

**Why the look is decided first:** the goal of a clean HUD is that the player is immersed in the world. At normal values the HUD must be so faint that the player does not see it unless he looks at the bottom right corner, and it must still read clearly when he does. Nothing glows, flashes or pulses.

| Item | Decision |
|---|---|
| Concept | **The V10 ring with a minimap** (v3.12): one big ring with the health arc (left) and the stamina arc (right and bottom), **no numbers in it**, and a **circular minimap filling the inside** (Step 7.13). Three **small full 360 degree rings**, hunger, thirst and external armor, each with its icon in the middle, sit **on an arc around the right side of the big ring** (D-80, D-85). |
| Style | **Stealth**: the S1 layout with the S5 colors. About 50 percent opacity, thin lines, no filled panels, no glow, no shadow, muted colors close to the scene's own colors. |
| Icons | **Kept**, small and low contrast, so the player knows what each stat is. The icon is only the picture (no circle of its own): the small ring around it is the circle. |
| Text | **There is no number text on the HUD any more** (D-86). Health, stamina, hunger, thirst and armor are read from the arcs. |
| Visual reference | The designer-approved **HUD preview page** (an HTML page, version 12, 2026-12-13) is the visual reference for every number below. The older concept images (`Cinematic_Forest_HUD_Evolution_Sheet.png`, `Stealth_HUD_Forest_UI_Showcase.png`, `Survival_Game_HUD_Asset_Sheet.png`) are art reference only. The game art is made in Step 7.8. |

**Layout** (design units at the 1080p reference; **starting values**, tuned in the editor against the preview page):

| Part | Value |
|---|---|
| `elementPanel` (Overlay) | size **240 x 200** (v3.11 said 340 x 200: the dots and the bar are gone); anchor bottom right; alignment (1, 1); position (-48, -40) |
| Big ring (track and both arcs, same rectangle) | 180 x 180 at (0, 10); center (90, 100) |
| Ring ticks | four short lines (8 long, across the track) at the **limits of the two arcs** (D-89): turns 0.625 and 0.96 (health starts and ends), 0.08 and 0.58 (stamina starts and ends). They are part of `T_UI_HUD_RingTrack` and stay fixed while the arcs shrink |
| Minimap | a circle of diameter 140 centered on the ring center: rectangle (20, 30, 140 x 140); about 7 units of gap to the arcs (Step 7.13) |
| Small rings | an image of **60 x 60** with a ring of radius 26 and a line of 3.5 (a ring about 52 across) |
| Small ring arc (D-80) | the centers lie on a circle around the **ring center (90, 100)** with radius **118**, at the angles -32 degrees (hunger), 0 degrees (thirst, 3 o'clock) and +32 degrees (external armor), measured from 3 o'clock, positive downward |
| Small ring centers | hunger (190, 37), thirst (208, 100), armor (190, 163); the 60 x 60 images have their top left corners at (160, 7), (178, 70) and (160, 133). The gap between two neighbouring rings is about 10 |
| Icon in the small ring | 28 x 28 centered in the ring: top left corners (176, 23), (194, 86), (176, 149) |

**Why an arc (D-80):** the three rings follow the big ring, as if they orbit it. This is on purpose and it is what makes the HUD read as one object. Because the rings no longer carry dots or a bar, they sit much closer to the big ring than the icons did in v3.10 (radius 118 instead of 136).

Use the project's DPI scale rule for resolutions other than 1080p. Keep the margin from the screen edge (48 right, 40 bottom) so the HUD stays inside the safe area on a TV.

**Color tokens** (STARTING values from the preview page; create them in the project's Style Tokens, section 4 of the UI template, and never type a color into a widget; if the project keeps its tokens in another form, keep that form):

| Token | Value | Used for |
|---|---|---|
| `HUD_HealthFull` | `#B8706A` (new in v3.12) | health arc at full health, down to the blend start (75 percent); the light red |
| `HUD_Health` | `#9E4A45` | health arc, the fully red point (40 percent) |
| `HUD_HealthWarning` | `#E2584C` (v3.12: brighter, was `#C2574F`) | health arc at the danger point (25 percent) and below; the vivid red |
| `HUD_Stamina` | `#4F8F94` | stamina arc |
| `HUD_Track` | white, **20 percent** (D-83) | the tracks of the big ring and of the three small rings, and the ring ticks |
| `HUD_MapBorder` | white, 28 percent (new in v3.12) | the thin border of the minimap |
| `HUD_Text` | `#C9C2B6` | icons, the armor ring, the player arrow and the friend rings on the minimap, normal |
| `HUD_PipNormal` | `#5FA3A8` | hunger and thirst ring at tier 0 (the name is kept from v3.9) |
| `HUD_PipAmber` | `#B58A52` | hunger and thirst ring at tiers 1 and 2 |
| `HUD_PipRed` | `#B0504A` | hunger and thirst ring at tier 3; armor ring and icon in warning |

**Opacity:** `OpacityNormal` = 0.50 and `OpacityWarning` = 0.65, set on **each element widget** (Step 7.12), not on `elementPanel`. A child can never be more opaque than its parent, so an opacity on the panel would stop the warning state from being clearer (D-76).

**The health color (D-87, designer-confirmed in v3.12):** the health arc **stays red** and changes **gradually**, never in a jump. It is the light red `HUD_HealthFull` from full health down to 75 percent, blends into `HUD_Health` by 40 percent and into the vivid `HUD_HealthWarning` by 25 percent, and stays that color below. The rule is **data**, a Curve Linear Color asset `CC_HUD_HealthColor` (X = health in percent, 0 to 100; linear between keys): keys (100, `HUD_HealthFull`), (75, `HUD_HealthFull`), (40, `HUD_Health`), (25, `HUD_HealthWarning`), (0, `HUD_HealthWarning`). The widget reads the curve at the health value (Step 7.12), so changing a blend point is an edit of the asset, not of a Blueprint. Stamina stays `HUD_Stamina`.

**The small rings (D-85, replaces the dots of D-79):** each of hunger, thirst and external armor is a **full 360 degree ring**: a track in `HUD_Track` and an arc that **starts at 12 o'clock and runs clockwise**. The arc length is the value (`Fill` = `Clamp(value / maxValue, 0, 1)`), so it shrinks **smoothly, one point at a time** (the designer's rule of D-79 is kept; only the picture changed from four dots to a ring). Hunger and thirst: the arc **color follows the tier** of the survival data, which arrives through `feedTier`: tier 0 `HUD_PipNormal`, tiers 1 and 2 `HUD_PipAmber`, tier 3 `HUD_PipRed`; the tier limits are data in `DA_SurvivalMeterDefinition.tierThresholds` and the HUD never holds a copy of them. In the warning state the ring **keeps its tier colors** (D-84: amber at tier 2, red only at tier 3) and the icon takes the same color. External armor: the arc is the wear (1 = new), `HUD_Text` normally and `HUD_PipRed` in warning; the whole ring and icon are hidden while no armor is worn.

**The warning state (D-74, decided 2026-12-13):** an element is in its warning state when health is at or below 25 percent, stamina at or below 20 percent, hunger or thirst at tier 2 or worse, or the worn armor has 20 percent or less condition left (PROPOSED values, data on the assets of Step 7.3; for hunger and thirst the tier comes from the survival data). In the warning state **only the color and the opacity of that element change** (opacity to `OpacityWarning`; the colors above). **No icon is added, nothing flashes or pulses and there is no sound.** **Decision (designer, 2026-12-13):** low health reaches the player through the **health arc and the screen effects (Doc B04) together**. Doc B17 3.4 still says "only through screen effects" and is to be changed to match (D-74).

### Step 7.8 — The textures (PLAN)

All textures are **white shapes with a real alpha channel** (the game tints them with the color tokens, so one image serves every state). Folder: `Content/UI/HUD/Textures/`.

| Texture | Size | Content |
|---|---|---|
| `T_UI_HUD_RingTrack` | 512 x 512 | the thin full circle of the big ring with **four small tick marks at the limits of the two arcs** (turns 0.625, 0.96, 0.08 and 0.58 clockwise from the top; Step 7.7) |
| `T_UI_HUD_IconHunger` | 256 x 256 | fork and knife, **no circle around it** |
| `T_UI_HUD_IconThirst` | 256 x 256 | water drop, no circle |
| `T_UI_HUD_IconArmor` | 256 x 256 | chest armor, no circle |
| `T_UI_HUD_PlayerArrow` | 64 x 64 | the minimap arrow that shows where the player looks (Step 7.13) |
| `T_UI_HUD_FriendRing` | 32 x 32 | a thin hollow ring, the minimap mark of a friend |

**Not needed:** the arcs and the tracks of the three small rings and the border of the minimap (drawn by the material of Step 7.9), and any dot, bar or divider image of v3.10 (`T_UI_HUD_Divider`, `T_UI_HUD_ArmorBarFrame`, `T_UI_HUD_ArmorBarFill` are no longer used). Import settings for all: Compression **UserInterface2D (RGBA8)**, Mip Gen Settings **NoMipmaps**, Texture Group **UI**, sRGB on.

**About the sheet that exists** (`Survival_Game_HUD_Asset_Sheet.png`): it is light grey shapes on a white background with no alpha, so it cannot be cut out cleanly. Use it as a shape reference only. Make a new sheet of **white shapes on pure black**, one part per cell, no labels inside the picture, and convert the brightness to alpha (black becomes transparent).

### Step 7.9 — The radial arc material (PLAN)

UMG has no radial progress bar. The designer's rule is no hand-built Material Editor material unless a UI effect cannot be done with textures or normal colors; **a ring that fills by a value is such an effect** (D-72). One master material draws every arc and every ring of the HUD. Fallback if the designer still refuses a material: cut each arc into about 20 segment images and show or hide them (less smooth, no material).

`M_UI_RadialArc` (folder `Content/UI/HUD/Materials/`): Material Domain **User Interface**, Blend Mode **Translucent**.

| Parameter | Type | Default | Meaning |
|---|---|---|---|
| `Fill` | Scalar | 1 | 0 to 1, the only value the game changes |
| `StartTurn` | Scalar | 0 | where the arc starts, in turns clockwise from the top (0.25 = 3 o'clock) |
| `EndTurn` | Scalar | 0.5 | where the arc ends |
| `Direction` | Scalar | 0 | 0 = the arc fills from `StartTurn`, 1 = it fills from `EndTurn` |
| `Radius` | Scalar | 0.44 | ring radius, in UV units (the image edge is 0.5) |
| `Thickness` | Scalar | 0.025 | ring thickness |
| `Softness` | Scalar | 0.004 | edge softness |
| `Color` | Vector | `HUD_Health` | arc color (alpha = 1) |

Nodes (in this order):
1. `p` = `TexCoord[0]` minus (0.5, 0.5).
2. `dist` = the length of `p` (a `Distance` node between `TexCoord[0]` and (0.5, 0.5) does the same).
3. `ringMask` = 1 minus `SmoothStep(Thickness/2 - Softness, Thickness/2, Abs(dist - Radius))`.
4. `turn` = `Frac( Arctangent2(Y = p.x, X = -p.y) / 6.2831853 )`. This is 0 at the top and grows clockwise (the image's V axis points down).
5. `s` = `Frac(turn - StartTurn)`; `span` = `Frac(EndTurn - StartTurn)`; `u` = `s / span`.
6. `inArc` = 1 where `s <= span`, else 0 (an `If` node).
7. `u2` = `Lerp(u, 1 - u, Direction)`.
8. `filled` = 1 where `u2 <= Fill`, else 0 (an `If` node).
9. `alpha` = `ringMask * inArc * filled`.
10. **Emissive Color** = `Color`; **Opacity** = `alpha`.

> **Engine nodes to confirm in 5.8:** the pin order of `Arctangent2` (the guide writes Y then X; if the arc starts at the wrong place, swap the pins), `If` and `SmoothStep`. Record the result in Appendix F.1. The arc has square ends (no round cap); that is accepted.

Material instances (`Content/UI/HUD/Materials/`):

| Instance | `StartTurn` | `EndTurn` | `Direction` | `Radius` | `Thickness` | `Softness` | `Color` | Used for |
|---|---|---|---|---|---|---|---|---|
| `MI_UI_HUD_ArcHealth` | 0.625 | 0.96 | 0 | 0.44 | 0.025 | 0.004 | `HUD_HealthFull` (the widget changes it, Step 7.12) | health arc |
| `MI_UI_HUD_ArcStamina` | 0.08 | 0.58 | 1 | 0.44 | 0.025 | 0.004 | `HUD_Stamina` | stamina arc |
| `MI_UI_HUD_MeterRing` | 0 | 0.9999 | 0 | 0.4333 | 0.0583 | 0.012 | `HUD_PipNormal` | the arc **and** the track of the three small rings (the track uses `Fill` 1 and `HUD_Track`) |
| `MI_UI_HUD_MapBorder` | 0 | 0.9999 | 0 | 0.495 | 0.01 | 0.004 | `HUD_MapBorder` | the thin border of the minimap (`Fill` 1) |

The two big arcs are starting values read from the concept image (health on the left from about 7:30 up to about 11:30, stamina from about 1 o'clock clockwise to about 7 o'clock). With these directions **both arcs shrink from their top end** as the value falls. **A full circle** uses `EndTurn` 0.9999 and not 1, because `span` in the nodes is `Frac(EndTurn - StartTurn)` and `Frac(1)` is 0. The small ring numbers come from the layout of Step 7.7: radius 26 and line 3.5 in a 60 x 60 image give 0.4333 and 0.0583 (and `Softness` about one pixel). The small rings start at the top (`StartTurn` 0) and fill clockwise (`Direction` 0), so the arc is anchored at 12 o'clock and shortens from its end. Tune all of them in the editor. In a widget, `Get Dynamic Material` on the Image gives a dynamic instance; the widget sets `Fill` and `Color` on it (Step 7.12).

**v3.12:** the dot material of v3.10 (`M_UI_HUD_Dot`, `MI_UI_HUD_Dot`) is **no longer needed**; the dots are gone (D-85). **To confirm in 5.8:** the same engine nodes as before (`Arctangent2` pin order, `If`, `SmoothStep`).

### Step 7.10 — The UMG layout (PLAN, the designer builds this first)

Build the layout before any graph. Widget names below are **exact** (the graphs of Step 7.12 use them).

`WBP_HUDRoot` (child of `UHUDRootWidget`, Step 7.2): a Canvas Panel containing one **Overlay** named `elementPanel`. Anchor bottom right, alignment (1, 1), position (-48, -40), size **240 x 200** (Step 7.7), Size To Content **off**. Root visibility **Self Hit Test Invisible**.

Each element widget has a Canvas Panel root named `Content` and is **240 x 200** in design size, so every element uses the same coordinate system and the parts line up when the Overlay stacks them:

| Widget | Children of `Content` | Position |
|---|---|---|
| `WBP_HUD_Health` | `Img_RingTrack` (`T_UI_HUD_RingTrack`, tint `HUD_Track`) | ring rectangle (0, 10, 180 x 180) |
| | `Img_Arc` (material `MI_UI_HUD_ArcHealth`) | same rectangle |
| `WBP_HUD_Stamina` | `Img_Arc` (material `MI_UI_HUD_ArcStamina`) | ring rectangle |
| `WBP_HUD_Hunger` | `Img_Track` (material `MI_UI_HUD_MeterRing`) | 60 x 60 at (160, 7) |
| | `Img_Arc` (material `MI_UI_HUD_MeterRing`) | same rectangle |
| | `Img_Icon` (`T_UI_HUD_IconHunger`) | 28 x 28 at (176, 23) |
| `WBP_HUD_Thirst` | `Img_Track`, `Img_Arc` (both `MI_UI_HUD_MeterRing`) | 60 x 60 at (178, 70) |
| | `Img_Icon` (`T_UI_HUD_IconThirst`) | 28 x 28 at (194, 86) |
| `WBP_HUD_ExternalArmor` | `Armor_Group` (a Canvas Panel, anchors fill) holding `Img_Track`, `Img_Arc` (both `MI_UI_HUD_MeterRing`, 60 x 60 at (160, 133)) and `Img_Icon` (`T_UI_HUD_IconArmor`, 28 x 28 at (176, 149)) | |
| `WBP_HUD_Minimap` | see Step 7.13 | the 140 x 140 circle at (20, 30) |

There are **no number texts, no divider, no dots and no bar** any more. Rules: the ring track and the ticks belong to `WBP_HUD_Health` only (the stamina widget draws only its arc). Every image starts with the tint of its token. `elementPanel` children are added by the C++ in `priority` order (Step 7.3), so health is drawn first and the others on top. A collapsed element (a Peaceful meter that is off, or the Hide HUD setting) leaves its part of the box empty and moves nothing else.

### Step 7.11 — The small C++ changes: the warning state and the hunger and thirst feed

**v3.13, re-based (2026-12-14, checked against the new `TheAwaken.zip`):** the project **already has** the warning-state code: `DA_HUDElement::warnsAtFraction` and `warnsAtTier` (in `DA_UIFramework.cpp`), `HUDElementWidget::onWarningChanged`, `updateWarning` and the three warning lines. It does **not** have the hunger and thirst feed: no `survivalPollSeconds`, no `pollSurvival`. Add **only** those (the table below lists them: `DA_UIConfig.h`, `HUDRootWidget.h` and `.cpp`, and the `Awaken.UI.Feed hunger 38 2` change in `UIDevCommands.cpp`), **on top of the current files**. Do **not** copy the files of the old v3.10 changed-files zip over the project: they were written before the `warnsAt...` functions and would remove them. The v3.13 changed-files zip carries the current versions.

The look needs a few small additions so the thresholds stay data (Doc00 2.7) and no widget decides a number. **Checked against the real project (`TheAwaken.zip`, 2026-12-12):** the project folder is `UIHUDSettingsFramework` (this guide writes `UIFramework`), and `HUDRootWidget` already holds much more than the Step 7.2 block (the prompt, the chat box, the name tags, the message listeners). So **do not replace your files with the blocks of this guide. Make these edits in your files** (the warning edits are also shown in Steps 2.5, 7.1 and 7.2):

| File (project path) | Edit |
|---|---|
| `Public/UIHUDSettingsFramework/DA_HUDElement.h` | after `hideWhenMeterOffTag` add `float warningFraction = 0.0f;` and `int32 warningTier = -1;` (both `UPROPERTY(EditAnywhere, BlueprintReadOnly)`) |
| `Public/UIHUDSettingsFramework/HUDElementWidget.h` | after `onHoldCancelled` add `UFUNCTION(BlueprintImplementableEvent, Category="HUD") void onWarningChanged(bool warning);` |
| `Public/UIHUDSettingsFramework/DA_UIConfig.h` | **v3.10.** after `chatBoxFadeSeconds` add `float survivalPollSeconds = 0.5f;` (`UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD", meta=(ClampMin="0.1"))`) |
| `Public/UIHUDSettingsFramework/HUDRootWidget.h` | private: after `void refreshAll();` add `void updateWarning(const FGameplayTag& elementTag, bool warning);`; after `float getChatFadeSeconds() const;` add `float getSurvivalPollSeconds() const;` and `void pollSurvival();`; after `TSet<FGameplayTag> metersOff;` add `TMap<FGameplayTag, bool> warningState;`, `TMap<FGameplayTag, float> lastMeterValue;` and `TMap<FGameplayTag, int32> lastMeterTier;`; after `FTimerHandle chatFadeHandle;` add `FTimerHandle survivalPollHandle;` |
| `Private/UIHUDSettingsFramework/HUDRootWidget.cpp` | the warning lines in `feedNumbers`, `feedTier` and `feedArmor` (Step 7.2), and the new function `updateWarning` after `feedArmor`; **v3.10:** the three includes, `getSurvivalPollSeconds`, `pollSurvival` (below), the start of the timer at the end of `NativeOnActivated` and its `ClearTimer` in `NativeOnDeactivated` |
| `Private/UIHUDSettingsFramework/DevTools/UIDevCommands.cpp` | **v3.10.** in `runFeed`, `hunger` and `thirst` call `feedNumbers(tag, first, 100.0f)` and then `feedTier(tag, third argument or 0)`; update the two help lines |

Close the editor before building: a header change that adds a `UPROPERTY` or a `UFUNCTION` is not safe with Live Coding. Existing `DA_HUDElement` assets get the defaults (no warning) until Step 7.3's values are set. The element widgets already built keep compiling, because the new event is an optional override.

**Why the two guards (v3.10).** Hunger and thirst receive both a value (`feedNumbers`) and a tier (`feedTier`). Their asset has `warningFraction` 0 and `warningTier` 2. Without a guard, `feedNumbers` would tell the root "no warning" (no fraction rule) and `feedTier` would then say "warning" in the same call, so the Blueprint would receive two opposite events. So `feedNumbers` calls `updateWarning` only when `warningFraction > 0`, and `feedTier` only when `warningTier >= 0`.

**Hunger and thirst: the timer read (v3.10, D-79, D-81).** The survival code (`T_Survival_Meter_TierChanged`, payload `FS_SurvivalTierChangedMessage`) announces **only tier changes**, so the HUD would never see a value go from 88 to 87. The meter state is replicated to the owning client (`USurvivalMeterComponent` on the PlayerState, `getMeterState`, fields `currentValue` and `currentTierIndex`), and the maximum is `maxValue` of the meter definition (`USurvivalServices::findDefinition`, both public). So the HUD **reads the two meters every `survivalPollSeconds` (0.5)** and feeds the value and the tier **only when they changed**. This needs no change in the survival code. Decided (D-81, designer-confirmed): the timer. A message on every value change from Doc B03 stays a possible later change.

```cpp
float UHUDRootWidget::getSurvivalPollSeconds() const{
    const UDA_UIConfig* config = loadUIConfig();
    return (config != nullptr) ? config->survivalPollSeconds : 0.5f;
}

void UHUDRootWidget::pollSurvival(){
    const APlayerController* controller = GetOwningPlayer();
    const APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
    const USurvivalMeterComponent* meters = playerState != nullptr ? playerState->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    const USurvivalServices* services = USurvivalServices::get(this);
    if(meters == nullptr || services == nullptr){
        return;
    }

    const E_SurvivalMeterType types[2] = { E_SurvivalMeterType::Hunger, E_SurvivalMeterType::Thirst };
    const FGameplayTag tags[2] = { T_UI_HUD_Hunger.GetTag(), T_UI_HUD_Thirst.GetTag() };
    for(int32 index = 0; index < 2; index++){
        const UDA_SurvivalMeterDefinition* definition = services->findDefinition(types[index]);
        if(definition == nullptr){
            continue;
        }
        const FS_SurvivalMeterState state = meters->getMeterState(types[index]);

        const float* lastValue = lastMeterValue.Find(tags[index]);
        if(lastValue == nullptr || !FMath::IsNearlyEqual(*lastValue, state.currentValue)){
            lastMeterValue.Add(tags[index], state.currentValue);
            feedNumbers(tags[index], state.currentValue, definition->maxValue);
        }
        const int32* lastTier = lastMeterTier.Find(tags[index]);
        if(lastTier == nullptr || *lastTier != state.currentTierIndex){
            lastMeterTier.Add(tags[index], state.currentTierIndex);
            feedTier(tags[index], state.currentTierIndex);
        }
    }
}
```

At the end of `NativeOnActivated` (after `updateNameTracking();`): `lastMeterValue.Reset(); lastMeterTier.Reset();`, then `getUIGameInstance(this)->GetTimerManager().SetTimer(survivalPollHandle, this, &UHUDRootWidget::pollSurvival, getSurvivalPollSeconds(), true);` (with the null check the file already uses for `chatFadeHandle`) and one direct call of `pollSurvival();` so the rings are right on the first frame. In `NativeOnDeactivated`, `ClearTimer(survivalPollHandle)` next to the existing `ClearTimer(chatFadeHandle)`. The includes are `SurvivalTickFramework/SurvivalMeterComponent.h`, `SurvivalTickFramework/SurvivalServices.h` and `SurvivalTickFramework/DA_SurvivalMeterDefinition.h`. A development feed (`Awaken.UI.Feed hunger 38 2`) stays on screen until the real meter changes the next time.

**Armor wear (D-75, FACT):** the project's `refreshArmor` already sends `wearFraction` as the **remaining durability of the whole stack over its maximum, 1 = new**, and `1.0` when nothing breakable is worn. The warning rule (`wearFraction <= warningFraction`) therefore fits as written.

### Step 7.12 — The Blueprint events (PLAN, not yet built)

**`WBP_HUD_ElementBase`** (child of `UHUDElementWidget`; the element widgets are children of **this**, not of `UHUDElementWidget`; GUIDE CHOICE D-78). Variables (Instance Editable): `OpacityNormal` (float, 0.50), `OpacityWarning` (float, 0.65); `IsWarning` (bool, false). Graphs:
1. `Event Construct`: `Set Render Opacity` (target self) = `OpacityNormal`.
2. `onWarningChanged(warning)`: set `IsWarning`; `Set Render Opacity` (target self) = `OpacityWarning` if `warning`, else `OpacityNormal`. The children **call the parent** first, then do their own color change.

**`WBP_HUD_Health`** (v3.12, D-87): variables `ArcMID` (Material Instance Dynamic) and `HealthColorCurve` (a Curve Linear Color, Instance Editable, set to `CC_HUD_HealthColor`). `Event Construct`: call parent; `Get Dynamic Material` on `Img_Arc`, store in `ArcMID`. `onNumbersChanged(current, maximum)`: if `maximum` is not above 0, return; `Fraction` = `Clamp(current / maximum, 0, 1)`; `Set Scalar Parameter Value (Fill)` on `ArcMID` = `Fraction`; `Set Vector Parameter Value (Color)` on `ArcMID` = `Get Linear Color Value` of `HealthColorCurve` at `Fraction * 100`. That is **all** the color logic: the gradual blend is in the curve. `onWarningChanged(warning)`: call parent only (the opacity); the color already comes from the curve and reaches `HUD_HealthWarning` at the warning point. There is no `Txt_Value`.

**`WBP_HUD_Stamina`:** same as health, without the curve: `Fill` from `current / maximum` on `MI_UI_HUD_ArcStamina`. Its warning changes only the opacity (call parent; no color change).

**`WBP_HUD_Hunger` and `WBP_HUD_Thirst`** (the same graph in both; v3.12, D-85): variables `ArcMID` (Material Instance Dynamic), `TrackMID` and `LastTier` (integer). `Event Construct`: call parent; `Get Dynamic Material` on `Img_Arc` and `Img_Track`; on the track set `Fill` 1 and `Color` `HUD_Track`. `onNumbersChanged(current, maximum)`: if `maximum` is not above 0, return; `Set Scalar Parameter Value (Fill)` on `ArcMID` = `Clamp(current / maximum, 0, 1)`. `onTierChanged(tier)`: store `LastTier`; `Set Vector Parameter Value (Color)` on `ArcMID` = `HUD_PipNormal` for tier 0, `HUD_PipAmber` for tiers 1 and 2, `HUD_PipRed` for tier 3. `onWarningChanged(warning)`: call parent; tint `Img_Icon` with `HUD_PipAmber` (`LastTier` 2) or `HUD_PipRed` (`LastTier` 3) while `warning`, else `HUD_Text`.

**`WBP_HUD_ExternalArmor`:** variable `ArcMID`. `onArmorChanged(equipped, wearFraction)`: `Set Visibility` of `Armor_Group` = `Hidden` if not `equipped`, else `SelfHitTestInvisible`; `Set Scalar Parameter Value (Fill)` on `ArcMID` = `Clamp(wearFraction, 0, 1)` and `Color` = `HUD_Text`. `onWarningChanged(warning)`: call parent; `Color` of the arc and the tint of `Img_Icon` = `HUD_PipRed` while `warning`, else `HUD_Text`. The element itself stays visible (its rule is `Always`); only its content hides when no armor is worn.

**The numbers text is retired (D-86):** the key `UI.HUD.NumbersFormat` and the decision D-77 are no longer used, and the health number of D-82 does not exist. `feedNumbers` still feeds the arcs; only the text is gone.

### Step 7.13 — The minimap (v3.13: the look and the data source are decided)

**Decided by the designer (2026-12-13):** a **minimap** sits in the middle of the big ring. It is **always shown** (it is not tied to carrying the map item) and it **hides with the rest of the HUD** (`hiddenByHideHudSetting` yes). It only helps the player see where he is, so it has **no zoom, no pins and no controls**: all of that belongs to the map the player opens from the bag (D-90). It shows: the **kind of ground around the player** (for example "there is a lake next to you": grass, mountain, lake, river, sea), **the player** in the middle, and **his friends**. **North is always up** (the map never turns, so the player cannot mistake south for north). A friend inside the range is drawn where he stands; a friend **outside the range is pinned to the rim of the circle** in his direction, smaller.

**Decided with the designer's answer "yes, go with the recommendations" (2026-12-14), the data source (D-92 to D-94):**
- **The ground** comes from **B21**, which already owns it: `UDA_GroundTypeMap` (a grid of ground tags `Environment.Ground.Grass`, `.Mountain`, `.Lake`, `.River`, `.Sea`) and `UWaterRegistrySubsystem::getGroundTypeAt`. A point in water answers with the water's kind; otherwise the grid is sampled. This confirms the "terrain layer from Doc B21" of the older text. **Two things were missing and are added here:** (1) the default grid was **40 x 40 cells of 100 m**, far too coarse for a map about 300 m across, so the default becomes **5 m cells (800 x 800)** and the map must be **baked again**; (2) the bulk call that B21 announced for the B17 map, `sampleGroundTypes`, now exists (one call fills the whole picture).
- **The picture** is one small **runtime texture** (64 x 64 texels by default, a circle cut out with transparent corners), made in C++ from the ground tags and put on `Img_Map`. It is redrawn **only after the player has moved 4 m** (or when a water body streams in or out), not every frame. North is up: the picture's top is world +X (data: `minimapNorthYawDegrees`, default 0; +Y is east).
- **The friends**: the widget loops over the other players (the same loop the name tags use). A friend's position comes from the **pawn** when the pawn exists on this machine, otherwise from a new small replicated value (`UPlayerMapPositionComponent` on the PlayerState: the host copies the pawn location into one quantized vector at most twice a second, and only when the pawn moved 1 m). Without it a friend who is far away has no pawn on the client and could not be pinned to the rim. It is a map hint: never saved and never read by gameplay.
- Everyone else in the session is a friend (co-op), so there is no team filter. Single player has no other players and shows none.

**GUIDE CHOICE (PROPOSED), the details (D-88):**
- The player is an **arrow that turns to show where the player looks** (the controller's view yaw; the map stays fixed). Friends are **hollow rings** (9 units across, 6 when out of range), **no names**, in the color of `HUD_Text`.
- The range is **150 m** from the player to the rim (data, `DA_UIConfig.minimapRangeMeters`). A far friend is pinned at 66 units from the center (data: `minimapRimFraction` 0.943 of the radius).
- **The colors of the ground picture are stand-ins, not decided:** grass `#34402F`, mountain `#5B5F5D`, lake and river `#3C6670`, sea `#2F5560` (the colors of the preview page). They are data (`DA_UIConfig.minimapGroundColors`, by ground tag; a tag with no entry uses the stand-in), so the designer changes them without code.
- The widget `WBP_HUD_Minimap` is 240 x 200 like the others and contains: `Img_Map` (140 x 140 at (20, 30); the C++ puts the texture on it), `Img_Border` (material `MI_UI_HUD_MapBorder`, same rectangle; decoration only), `Img_PlayerArrow` (`T_UI_HUD_PlayerArrow`, 12 x 14, Alignment (0.5, 0.5), centered on (90, 100); the C++ rotates it), and `Canvas_Friends` (a Canvas Panel, same rectangle as `Img_Map`; the C++ adds one ring image per friend). **`Img_Map`, `Img_PlayerArrow` and `Canvas_Friends` must be variables** (Is Variable), so the graph can hand them to the C++ helper.
- **Parent class (designer, 2026-12-14: under `WBP_HUD_ElementBase`):** `WBP_HUD_Minimap` is a child of **`WBP_HUD_ElementBase`** like the other five, so D-78 holds and the opacity comes from the parent. A Blueprint has one parent, so the minimap logic is **not** a widget parent class: it is a small helper object, **`UHUDMinimapController`**, that the widget makes and starts. Graph of `WBP_HUD_Minimap`: a variable `Minimap` (type `HUDMinimapController`, Object Reference). `Event Construct`: call parent (sets the opacity); `Construct Object from Class` (class `HUDMinimapController`, Outer = self) > store in `Minimap`; call `Start` on it with `Owner` = self, `Map Image` = `Img_Map`, `Player Arrow` = `Img_PlayerArrow`, `Friends Canvas` = `Canvas_Friends`. `Event Destruct`: call `Stop` on `Minimap`, then call parent. `onWarningChanged`: call parent only (the minimap has no warning).
- Element data: a sixth asset `DA_HUDElement_Minimap`, tag `UI.HUD.Minimap`, rule `Always`, `hiddenByHideHudSetting` yes, `priority` 5. The minimap is drawn **under** the arcs (priority order: minimap first, so it is the first child of the Overlay). **Where it sits in the priority order is a GUIDE CHOICE.**

The pin-to-rim rule (now code: `UHUDMinimapWidget::computeMarkerPosition`, with an automation test): for a friend at world offset `d` from the player, turned so that north is up, `dist` = `|d|`; if `dist <= range` the mark is at `center + d / range * 70` (screen units, north is screen up), but never farther than the rim (66); otherwise it is at `center + d / dist * 66`, drawn at the far size. A friend between 141 and 150 m is inside the range but already at the rim band, so he is pinned and drawn at the normal size.

**Cost.** The picture is 64 x 64 = 4,096 ground samples per redraw, a redraw at most every 4 m of walking, and one box test per water body per sample (a body far away is rejected by its bounds). The friends are updated on a 0.1 second timer (data, `minimapRefreshSeconds`); the host sends one quantized vector per player at most twice a second. If the redraw ever shows in a profile, raise `minimapRedrawDistanceMeters` or lower `minimapTextureSize` (both data).

**Not built yet:** the Blueprint (Step 7.12 and the structure of Step 7.10), the data assets, the bake. The C++ is **written but not compiled**.

### Step 7.14 — The minimap C++ and its set-up (v3.13, written, not compiled)

**New files** (project paths; copy from the changed-files zip, then add them to the editor's solution by regenerating the project files):

| File | What it is |
|---|---|
| `Public/UIHUDSettingsFramework/HUDMinimapController.h` and `Private/UIHUDSettingsFramework/HUDMinimapController.cpp` | `UHUDMinimapController` (a helper object started by `WBP_HUD_Minimap`, not a widget parent): the timer, the ground texture, the arrow, the friend rings, and the pure function `computeMarkerPosition`. Blueprint functions `Start` and `Stop` |
| `Public/UIHUDSettingsFramework/PlayerMapPositionComponent.h` and `Private/UIHUDSettingsFramework/PlayerMapPositionComponent.cpp` | `UPlayerMapPositionComponent`: the replicated position of a player (PlayerState component, host writes, everyone reads) |

**Changed files:**

| File | Edit |
|---|---|
| `Public/CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h` and `Private/.../WaterRegistrySubsystem.cpp` | the new `sampleGroundTypes(center, halfExtentCm, resolution, northYawDegrees, out)` (bulk call announced by B21); a small helper `groundTagForWaterKind`. Water is tested at `surfaceHeight - 10` of each body, so the answer does not depend on the caller's height. |
| `Public/CosmeticEventsEnvironmentPresentationFramework/DA_GroundTypeMap.h` | the default grid is now **500 cm cells, 800 x 800** (was 10000 and 40 x 40). An existing asset keeps its own values: set them in the asset |
| `Public/GameFrameworkClassTable/AwakenPlayerState.h` and `.cpp` | a component `mapPosition` (`UPlayerMapPositionComponent`) created in the constructor, next to `playerIdentity` |
| `Public/UIHUDSettingsFramework/DA_UIConfig.h` | the Minimap group: `minimapRangeMeters` 150, `minimapTextureSize` 64, `minimapRedrawDistanceMeters` 4, `minimapRefreshSeconds` 0.1, `minimapNorthYawDegrees` 0, `minimapFriendSize` 9, `minimapFriendFarSize` 6, `minimapRimFraction` 0.943, `minimapCanvasFallbackSize` 140, `minimapFriendTexture`, `minimapMarkerColor`, `minimapGroundColors`, `minimapDefaultGroundColor` |
| `Public/UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h` and `Private/.../T_UIHUDSettingsFramework.cpp` | the native tag `T_UI_HUD_Minimap` = `UI.HUD.Minimap` |
| `Private/UIHUDSettingsFramework/Tests/UITests.cpp` | the automation test `Awaken.UI.MinimapMarker` (center, north up, east right, far friend pinned, the rim band, a different north yaw) |

**The data set-up (in the editor, after the build):**
1. **The ground grid.** Open `DA_GroundTypeMap_Default` and set `cellSizeCm` 500, `gridWidth` 800, `gridHeight` 800, `originCm` to the corner of the world (the default (-200000, -200000) assumes the 4 x 4 km world centered on the origin, decision D1 of the world), `defaultGround` `Environment.Ground.Grass`. Fill `physicalMaterialTags` (which physical material of the landscape layers means which ground tag: grass, mountain). Water needs no entry: it comes from the water bodies at run time. Run **`Awaken.Ground.Bake`** in the editor and save the asset. It makes 640,000 downward traces, so it takes a while; run it once the landscape layers have physical materials. **If a landscape layer has no physical material the cell stays unset and shows as the default ground.** The validator of the asset fails the data check when a tag is not in the Tag Registry, so add `Environment.Ground.*` to the Tag Registry first (B21 lists this as not done).
2. **The water.** The rivers, streams, lakes and the sea must be placed as `AAwakenWaterBody` (B21, level work). The minimap shows water only where a body exists.
3. **`DA_UIConfig`**: the Minimap values above (the defaults are fine), `minimapFriendTexture` = `T_UI_HUD_FriendRing`.
4. **`DA_HUDElement_Minimap`** (Primary Asset Type `UIHUDElement`): tag `UI.HUD.Minimap`, `widgetClass` `WBP_HUD_Minimap`, rule `Always`, `priority` 5, `hiddenByHideHudSetting` yes, no warning values.
5. **`WBP_HUD_Minimap`**: parent `WBP_HUD_ElementBase`; the parts of Step 7.13; the graph of Step 7.13 (`Start` in Construct, `Stop` in Destruct).

**Check (Checkpoint 7 has the play tests):** build; the test `Awaken.UI.MinimapMarker` passes; `Awaken.Ground.Bake` reports a number of mapped cells above zero.

### Checkpoint 7

- Compile (after closing the editor, Step 7.11).
- Play: the HUD appears bottom right after the cover lifts and looks like the preview page: one big ring with a minimap in it, three small rings, faint (about 50 percent), no glow, **no numbers**. `Awaken.UI.Feed health 100 100` shows the light red arc (`HUD_HealthFull`); `health 75 100` still the light red; `health 60 100`, `50`, `40`, `30` move it smoothly towards the normal red and then the vivid red, with no jump at any value; `health 20 100` shows the vivid `HUD_HealthWarning` and the element clearer (about 65 percent). `Awaken.UI.Feed stamina 10 100` moves the stamina arc.
- The four ticks of the big ring stay at the arc limits whatever the values.
- `Awaken.UI.Feed hunger 100` shows a full ring; `hunger 50` shows half a ring starting at 12 o'clock and running clockwise; `hunger 0` shows an empty track; moving the value one point at a time shortens the arc smoothly. In play, eating or drinking moves the ring within `survivalPollSeconds` (about half a second), and the ring shrinks slowly as the meter drains.
- Warning state: `hunger 38 2` (value 38, tier 2) shows an amber arc and a clearer, amber icon; `thirst 12 3` shows a red arc and a red icon; `hunger 100 0` shows a normal ring. `armor 1 0.15` turns the armor ring red; `armor 0 0` hides the armor ring and nothing else moves.
- Nothing flashes, pulses or gets a new icon in the warning state (D-74).
- A meter switched off by Peaceful hides its ring; the other rings stay where they are.
- Readability: look at the HUD on a dark forest scene (it must not draw the eye) and on a bright sunset or snow scene (the arcs, the light red and the rings must still be readable when looked at). Adjust `OpacityNormal`, `OpacityWarning` and the curve in the editor if not.
- Open the test pause screen: the HUD hides; close it: the HUD returns.
- `Awaken.UI.Mode Scene` hides the HUD (once Step 5.7's scene flag is the real one, a real scene does too).
- With the setting stub changed to true, the **five meter elements and the minimap** hide and nothing else does.
- **The minimap (Step 7.13 and 7.14):** the ground picture shows grass, mountain and water in the right places around the player; walking up to a lake shows the lake edge moving into the circle with a clean edge (not a block). Turning the view turns only the arrow; north stays up. Walking more than 4 m redraws the picture (no redraw while standing still). A second player (or `-game` with two clients) near you shows a ring where he stands; walking him more than 150 m away pins a smaller ring to the rim in his direction, and it follows him around the rim. With him far enough that his pawn is not loaded on your machine the ring still appears (the replicated map position). Closing the HUD (the Hide HUD setting) hides the minimap too. The test `Awaken.UI.MinimapMarker` passes.
- Report with a screenshot of the HUD in the designer's own UMG, one in the normal state and one in the warning state.

---

## Phase 8 — Contextual HUD items

**Goal:** the interaction prompt, the names above other players, the chat box and the build feedback appear only when needed. Subtitles stay off.

### Step 8.1 — The interaction prompt

Rules (B17 3.4, 3.7, all designer-confirmed unless marked PROPOSED):
- One prompt at a time, for the one focused object. It follows `Interaction.FocusChanged` and disappears when focus is lost.
- It appears **only when the player can interact** (`blockedReason` empty). A refused object shows **no prompt**. If the player presses the key anyway, a short reason line appears for a moment (through `UI.Request.ShowRefusal`, Step 4.2).
- It shows the verb, the object name and the key, for example "Press E to interact, climb or take loot". Verb and object are **text keys** resolved by the UI; the key is the bound key, so a rebound key shows correctly. **On a gamepad it shows the button glyph of the current device** instead of a key name (Step 5.8, point 3).
- A hold shows a ring that fills over the hold duration (`Interaction.HoldStarted`) and resets on `Interaction.HoldCancelled`; the cancel reason may show briefly (PROPOSED).
- It hides while a screen is open and while a scene plays.

Steps:
1. Create `DA_HUDElement_InteractionPrompt`: tag `UI.HUD.InteractionPrompt`, rule **WhileActive**, feed `Interaction.FocusChanged`, `hiddenByHideHudSetting` **no**.
2. Create `WBP_HUD_InteractionPrompt` (child of `UHUDElementWidget`) implementing `onPromptChanged`, `onPromptCleared`, `onHoldStarted`, `onHoldCancelled`.
3. In `UHUDRootWidget` register `Interaction.FocusChanged`, `Interaction.HoldStarted`, `Interaction.HoldCancelled` (payloads from Doc B18; the prompt data is `S_InteractionPrompt`: verb text key, object name key, key, hold flag, hold progress, blocked reason).
4. In the focus handler:

```cpp
void UHUDRootWidget::handleFocusChanged(FGameplayTag channel, const FS_InteractionPromptMessage& message){
    UHUDElementWidget* element = findElement(T_UI_HUD_InteractionPrompt);
    if(element == nullptr){
        return;
    }

    const FS_InteractionPrompt& prompt = message.prompt;
    if(!message.hasFocus || prompt.blockedReason.IsValid()){
        setElementActive(T_UI_HUD_InteractionPrompt, false);
        element->onPromptCleared();
        return;
    }

    ULocalUIManager* manager = GetOwningLocalPlayer()->GetSubsystem<ULocalUIManager>();
    element->onPromptChanged(manager->resolveText(prompt.verbText), manager->resolveText(prompt.objectName), prompt.key.GetDisplayName(), prompt.isHold);
    setElementActive(T_UI_HUD_InteractionPrompt, !promptSuppressed);
}
```

`FS_InteractionPromptMessage`, `message.hasFocus` and `message.prompt` are **illustrative**: Doc B18 only fixes the fields of `S_InteractionPrompt` (VerbText, ObjectName, Key, bHold, HoldProgress, BlockedReason; the guide-style names are `verbText`, `objectName`, `key`, `isHold`, `holdProgress`, `blockedReason`). Read how B18's code sends focus and its loss, and adapt. `FKey::GetDisplayName()` is an engine call.

5. `promptSuppressed` (a bool on the root with `setPromptSuppressed(bool)`) is set by the manager from `refreshTop()`: true while **any Screen-stack screen is open or a scene plays**; it hides the prompt and the ring without touching other elements.

### Step 8.2 — Names above other players (co-op)

Rules: every **other** player's name shows above them within **50 m** (data, `nameVisibleDistanceCentimeters`) and hides beyond it; the name is the **platform name** written to the PlayerState at join (Doc B05); the player list is Doc B20's (`Session.PlayerJoined`, `PlayerLeft`, the engine's PlayerArray); there is **no name entry** widget; offline there are none.

This is local presentation with no replication. A **GUIDE CHOICE (PROPOSED)** way:
1. `WBP_PlayerNameTag` (a small widget showing text).
2. A tracker in the HUD root that exists only while other players exist: a **short, repeating low-rate timer** (a data value, for example 0.1 s; Doc02 5 allows short timers that run only while something is active) that, for each other player, projects the head position to the screen (`UGameplayStatics::ProjectWorldToScreen`), shows the tag when the distance is within `nameVisibleDistanceCentimeters` and the player is in front of the camera, and hides it otherwise. The timer is cleared when no other player remains.
3. Create and destroy tags on `Session.PlayerJoined` / `Session.PlayerLeft`.
4. The text is the PlayerState's player name, shown **as received** (one of the two allowed exceptions to "every text is a key", B17 3.1). When two names are identical, add the short identity suffix B20 describes.

If the designer prefers a widget component on each other character, that is an equal alternative; record the choice in Appendix F.

### Step 8.3 — The chat box (display only)

Rules (B17 3.4, 3.11; B20 3.13): a short chat box appears when a message arrives **or** when the player opens the chat, then **fades**; no muting for now; the message length and rate are data (checked on the host); offline there is **no chat**. Typing is a Screen-stack entry (Step 10.9); this box only shows messages.

1. `DA_HUDElement_ChatBox` (tag `UI.HUD.ChatBox`, rule **WhileActive**, `hiddenByHideHudSetting` no).
2. `WBP_HUD_ChatBox` with a scrolling list of lines (sender name, text), both shown **as received**.
3. The root listens to `Session.Chat.Message` (B20: sender, text; "server, then local on every machine"), appends the line, calls `setElementActive(T_UI_HUD_ChatBox, true)` and starts a timer of `chatBoxFadeSeconds`; the timer end calls `setElementActive(..., false)`. Opening the chat entry also activates the box.
4. Do not store a history for a late joiner (B20: none).

### Step 8.4 — Build feedback

Rules (B17 3.4, 3.10): shown **only in Build mode**: the red preview and its reason (`Building.Placement.Rejected`), the next requirement of a prebuilt blueprint (`GetBlueprintNextRequirement`, advances on `Building.Blueprint.StepAdvanced`), piece health (`Building.Piece.DurabilityChanged`) and the total materials for **unfinished blueprints** (`GetTotalRemainingMaterials`). There is **no snapping**. A Bagless player cannot enter Build mode, so none of this shows. The build menu itself is a screen (Step 10.7).

1. `DA_HUDElement_BuildFeedback` (`UI.HUD.BuildFeedback`, **WhileActive**).
2. The manager's `onInputModeChanged` activates it when the mode becomes `Build` and deactivates it otherwise.
3. Wire the Doc B01 messages when Doc B01 exists. Until then use `Awaken.UI.Feed` style dev feeds.

### Step 8.5 — Subtitles: do nothing yet

B17 3.4: subtitles are **on hold until the audio and dialogue update**. Create the tag `UI.HUD.Subtitles` (done in Step 2.3) and **no widget, no listener, no data asset**. Do not wire `Audio.Voice.Started` now.

### Checkpoint 8

- Compile.
- With a dev feed for the prompt (Step 14.2, `Awaken.UI.Prompt`): the prompt appears with verb, object and key; a blocked prompt shows nothing; the ring fills and resets.
- Open the test pause screen: the prompt hides.
- In a listen-server test with a second client: names appear above the other player within 50 m and hide beyond it; chat lines appear in the box and fade.
- Report with screenshots.

---

## Phase 9 — Player state on screen: Downed, Restrained, death, sleep, reconnect

**Goal:** the manager follows the local player's life state, closes the right screens when it changes, and shows the overlays of B17 3.9. The UI **follows** replicated state; it never decides it.

### Step 9.1 — Closing screens when the player is incapacitated

B17 3.2: when the player becomes **Downed, Restrained, Arriving (Doc B02 3.6) or dead**, every Screen-stack entry closes **except the tablet's Settings page** (the old pause menu and the screens inside it; designer-confirmed Q3, Index A109 S7-F04, D4; **v5:** the pause menu is now the Settings page of `UI.Screen.Tablet`, and Options, Server Friends and the exit confirmations are panes **inside** that page, so they stay with it; Difficulty and Known Blueprints no longer exist as screens). The tablet's **Blueprints and Map pages close** (the tablet itself stays up and switches to Settings only if the player had it on Settings already; otherwise it closes). An open **chat entry stays open** (designer-confirmed, D5). A refused open shows the short refusal line `Reason.UI.TabletPageBlocked` (done by `openTabletPage`, Step 5.5).

Write the real body (replacing the Phase 3 stub) and `setIncapacitated`:

```cpp
void ULocalUIManager::setIncapacitated(bool active){
    if(incapacitated == active){
        return;
    }
    incapacitated = active;
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Incapacitated: %d"), *getRoleName(), active ? 1 : 0);
    if(active){
        closeScreensForIncapacitation();
    }
    refreshTop();
}

void ULocalUIManager::closeScreensForIncapacitation(){
    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return;
    }

    bool pauseBelow = false;
    TArray<FGameplayTag> toClose;
    for(int32 index = 0; index < screenOrder.Num(); index++){
        const FGameplayTag tag = screenOrder[index];
        if(tag == T_UI_Screen_Tablet){
            // v5: the tablet stays only on its Settings page; Blueprints and Map close with it.
            if(tabletPage != E_TabletPage::Settings){
                toClose.Add(tag);
            }
            pauseBelow = true;
            continue;
        }
        const FS_UIScreenEntry* entry = registry->findScreen(tag);
        const bool keep = (entry != nullptr) && entry->allowedWhileIncapacitated && (pauseBelow || !entry->isPauseFamily);
        if(!keep){
            toClose.Add(tag);
        }
    }

    for(int32 index = 0; index < toClose.Num(); index++){
        closeScreen(toClose[index]);
    }
}
```

Meaning of the test: a screen stays if the registry allows it while incapacitated **and** (the pause menu is below it, **or** it is not a pause-family screen, such as the chat entry). **(v5)** The only pause-family screen left is the tablet itself, so `pauseBelow` is true for anything opened above it (the generic confirm, the saves-pending prompt). A screen opened from the bag has no tablet below it, so it closes with the bag.

**Where the flag comes from.** `setIncapacitated(true)` for `Downed`, `Restrained`, `Arriving` and `Dead` of `E_PlayerLifeState` (Doc B02 5: Healthy, Downed, Restrained, Arriving, Dead); `false` for `Healthy`. Follow the messages `Checkpoint.PlayerDowned`, `PlayerRevived`, `PlayerRestrained`, `EscapeCompleted`, `Checkpoint.RespawnResolved` (all "local on every machine, raised from replicated state", so **compare the payload's character with the local player's pawn** and ignore the others). B17 section 5 names **no message for Arriving**: read the state (`E_PlayerLifeState` replicates `COND_None`, B02) when the pawn is possessed and on each change. Doc B02 also grants the replicated loose tag `Player.State.Incapacitated` (PROPOSED name, in the Tag Registry, Doc B02 and R04 3.3) for Downed, Restrained and Arriving; a scene lock grants it too (Doc R03, R17). It does not cover Dead. It is a second state read for the same flag. Ask the Doc B02 owner for the local message or the state read; do not poll. Listed as Appendix D, D-10.

**Read the state once at attach.** A machine that reconnects while the player is Dead must show the death screen (designer-approved, Index A114, S7-Q1), and a joining client may start Downed. At the end of `attachToController`, read the local player's current life state and call the same handlers.

### Step 9.2 — A scene or a loading cover closes everything

B17 3.2: a **scene start or a loading cover** also closes the tablet (every page) and the panes inside it, **and** the open chat entry; the pause key and the menu are not read there. Screens closed by a scene are **not reopened** afterwards.

```cpp
void ULocalUIManager::closeAllScreensForScene(){
    TArray<FGameplayTag> toClose = screenOrder;
    for(int32 index = toClose.Num() - 1; index >= 0; index--){
        closeScreen(toClose[index]);
    }
}
```

Declare it. Call it from `handleSceneStarted` (Step 5.7) and from `setLoadingActive` when `active` is true (add the call to that setter). Overlay-layer entries are **not** closed here: only the Screen stack and Menu stack entries tracked in `screenOrder`. A Downed or Restrained overlay stays until its state ends.

### Step 9.3 — Downed overlay

B17 3.9: while Downed, an overlay shows the **bleed-out countdown**; a nearby teammate sees a marker and the same countdown so they can revive (PROPOSED). A Downed player cannot move (Doc B02). Downed only exists in co-op.

1. `WBP_DownedOverlay` (a child of `UCommonActivatableWidget`, so it can be a free-layer overlay) with a countdown text. Registry row `UI.Screen.DownedOverlay` (Step 4.1).
2. On `Checkpoint.PlayerDowned` for the **local** character: `openScreen(T_UI_Screen_DownedOverlay)`. On `PlayerRevived` or when the life state leaves Downed: `closeScreen`.
3. The countdown: ask Doc B02's `GetBleedOutTimeRemaining()` **once** when the overlay opens (and once more on a reconnect) and let the widget count down on its own with a UMG animation or a short widget timer. **No polling of the query** (Doc02 5; the bleed-out is a short real-time timer, Doc02 19.4). The text is a key (`UI.Downed.*`, PROPOSED).
4. Teammate marker: reuse the screen-position tracker of Step 8.2 for a **Downed teammate within range** and show the same countdown. The query backs the countdown "for both the Downed player and any nearby teammate" (B02).

### Step 9.4 — Restrained prompt

B17 3.9: an escape prompt: **hold the interact key** (a 3-second tuning value on the checkpoint's data). Nothing can hurt the player and the meters are frozen (that is Doc B02's job, not the UI's).

1. `WBP_RestrainedPrompt` (overlay, no input). Row `UI.Screen.RestrainedPrompt`.
2. Open on `Checkpoint.PlayerRestrained` for the local character; close on `EscapeCompleted`.
3. The hold ring reuses the interaction hold events (`Interaction.HoldStarted` with the escape duration, `HoldCancelled`) that Step 8.1 already forwards. The accessibility option "press once instead of holding" (B17 3.13) applies here too and is supported by the interaction framework (Doc B18 3.6).

### Step 9.5 — Death screen

B17 3.5, 3.9: on `Checkpoint.RespawnResolved` an overlay shows **where the player will wake and the way to continue**, or the **choice of a fresh start instead of respawning** (designer answer A47). It **takes input** (overlay with buttons; the death screen takes focus). In single player a death reload uses the loading cover (Doc B16).

1. `WBP_DeathScreen` as a child of `UScreenBaseWidget` with `backCloses = false`. Row `UI.Screen.DeathScreen` (layer Overlay, takes input).
2. Content comes from the payload (`DeadCharacter`, `S_DeathResolutionResult`): read its fields from Doc B02's code. The screen **asks** for the choice (Continue, or fresh start) by calling the Doc B02 function that takes it; B02 validates on the host.
3. It follows the **replicated Dead state**, so a machine that reconnects while Dead shows it too (Index A114): open it from the attach-time state read (Step 9.1) as well as from the message.
4. It closes when control returns (`E_PlayerLifeState` back to Healthy or the cover takes over).

### Step 9.6 — Sleep counter and the sleep fade

B17 3.9, as amended (S3-F05): while players are **only registered and waiting**, the screen shows the counter **n of N** and nothing else; the player keeps moving freely and the pause key still works. The **fade starts only when the group skip runs**.

1. `WBP_SleepCounter` (overlay, no input, row `UI.Screen.SleepCounter`). Listen to `Time.SleepWaitingForGroup` (`WaitingCount`, `RequiredCount`, local on every machine). Open the overlay when waiting starts, update the numbers, close it when the waiting set is empty or the skip starts. Example text "6/7" from a key with two arguments (R10).
2. `WBP_SleepFade` (a full-screen black widget with a fade animation, on the overlay layer, no input). On `Time.SkipStarted` (payload `FadeOutSeconds`, R12 3.7): start the fade-out over those seconds so the screen is dark when the clock jumps. On `Time.SkipEnded`: fade in.
3. Call `setSleepSkipActive(true)` on `Time.SkipStarted` and `false` on `Time.SkipEnded`. While it is true the **pause key is not read** (Step 5.5).
4. The skipped span is not shown as text unless the designer asks (B17 3.9).
5. Screen effects (blur, vignette, blood) are **not** drawn by this framework (Doc B04).
6. **Read the skip state once at attach.** A machine that joins or reconnects while the group skip runs has missed `Time.SkipStarted`. Read Doc R12's `IsGroupSleepSkipRunning()` (true on every machine from the moment the group is complete until `Time.SkipEnded`, R12 3.7) when the layout attaches and set `setSleepSkipActive` from it, so the pause key stays off. No fade is needed for that machine: a guest joining during a skip is held under the loading cover by the gate `Loading.Gate.SleepSkipDone` (B16, R12 3.7).

### Step 9.7 — Session overlays: reconnecting and host handover

1. **Reconnecting** (`UI.Screen.Reconnecting`, overlay, takes input): opens on `Session.Reconnecting` (payload: attempt number, local on the guest who lost connection). It shows the attempt number. After 2 to 3 failed tries (`Session.ReconnectFailed`, B20 3.8) it shows "connection failed" and **one button, Leave Server**, which calls `USessionSubsystem::LeaveSession()` (Doc B20) and returns to the Main Menu behind a `WorldToMenu` cover (B16). Closes on reconnect.
2. **Host handover confirmation** (`UI.Screen.HandoverConfirm`, overlay, takes input): opens on `Session.HandoverRequested`. **Accept** / **Decline** call `RespondToHandover(true/false)` (B20 3.10). The UI only asks.
3. Texts are keys. A button on an overlay uses the generic confirm overlay of Step 13.7 (see the next note).

> **REFERENCE POINT R2 (corrected in v3).** The Reference Project **designed** a generic confirm-or-discard dialog (a text, up to three buttons, an optional countdown and a default button) but **never built it**, so there is no code to port. B16 also calls for "the existing Common UI confirmation widget". Build the **one** generic confirm overlay of Step 13.7 (`UI.Screen.Confirm`, request `UI.Request.ShowConfirm`, answer `UI.Confirm.Answered`) and make `UI.Screen.StartAgainConfirm`, `SavesPendingPrompt` and `HandoverConfirm` **configurations of it** (a message key, the button keys, no timeout) instead of separate widgets. `Reconnecting` stays its own screen because it has a changing state and one button. The wording of the Reference Project's notes is the starting design; the rest is new, PROPOSED (D-32).

### Checkpoint 9

- Compile.
- `Awaken.UI.Life Downed`, `Restrained`, `Dead`, `Healthy` (Step 14.2) set the manager's incapacitated flag **and** drive the overlays: open the bag, then set `Downed`: the bag closes; the tablet stays **only if it is on the Settings page** (with the Server Friends pane and Options panels inside it); an open chat entry stays.
- Set `Scene`: the tablet closes, the HUD hides, and nothing reopens afterwards.
- Dev-send `Time.SleepWaitingForGroup` 3/5: the counter shows; dev-send `Time.SkipStarted` 2 s: the screen fades to black over 2 s; the pause key does nothing until `Time.SkipEnded`.
- Report with the Output Log.

---

## Phase 10 — The Screen-stack screens

**Goal:** each screen of B17 3.5 exists as a Blueprint child of `UScreenBaseWidget`, is registered (Step 4.1), opens and closes by the rules, and **asks** instead of deciding. Art is the designer's; content is owned by the framework named in each step.

Common rules for every screen below:
- Text is keys only. Numbers come from the owner. A refusal arrives as a reason tag and is shown through `showRefusal`.
- A screen never changes the world itself. A button calls the **owner's public function** (a command), which validates on the host (Doc02 19.6).
- No screen pauses the world (except the **Settings page of the field tablet in single player**, v5).
- A screen whose object disappears closes (Step 10.6).

### Step 10.1 — Pause menu: REPLACED in v5 by the Settings page of the field tablet

There is **no separate pause menu screen** any more (`UI.Screen.Pause` is removed). The pause menu is the **Settings page** of `UI.Screen.Tablet` (Step 10.14). Entries confirmed by the designer in v5: **Continue, Options, Server Friends (co-op host only), Exit Server (co-op only), Exit Game**. **Removed:** Start Again (designer: "unneeded"), Difficulty (chosen only when the server is created), Known Blueprints (the Blueprints page replaces it), and a proposed **Restart Checkpoint** (designer: "a lot of headache", dropped; if a stuck-player way out is wanted later, the cheapest design was a move-only request in Doc B02, no save or item change). The HUD is hidden while the tablet is up. **There is no save button** (confirmed). In single player the world is paused **only while the Settings page is shown** (Step 5.6); co-op never pauses.

| Entry | Does |
|---|---|
| Continue | lowers the tablet (`closeScreen(T_UI_Screen_Tablet)`) |
| Options | shows the Options pane inside the page (Step 10.14; **open flag F-2**) |
| Server Friends | host only, co-op only; shows `W_ServerFriends` (Step 10.15; **open flag F-1**) |
| Exit Server | co-op only in the designer's preview: a guest leaves and returns to the Main Menu; the host ends the server for everyone (`Session.EndReason.HostQuit`). Asks a confirmation first (the tablet's own confirm, Step 10.11) and honours the pending-saves prompt (Step 10.2). **Open point D-112:** B20 3.12 says that **in single player the same entry returns to the Main Menu with a data label**; the preview hides Exit Server in single player, which leaves **no way back to the Main Menu** except quitting the game. Ask the designer before building. |
| Exit Game | closes the application, after a confirmation. A host who does this ends the server like Exit Server (B20 3.12). If saves are still being written show the prompt of Step 10.2 first |

Also in co-op: the plain line `UI.Coop.SaveNote` with the argument Minutes (designer-approved, Index A98 and A100; the lobby shows the same line, Step 12.3). The page also shows a small status line: **"World paused"** in single player and **"World keeps running"** in co-op (`UI.Tablet.WorldPaused`, `UI.Tablet.WorldRunning`, PROPOSED).

A Downed or Restrained player may open **only the Settings page** (Step 9.1); Continue, Options, Exit Server and Exit Game stay available; Server Friends stays available to a Downed host.

### Step 10.2 — "A save is still being written" (Start Again is removed)

- **Start Again is removed in v5** (designer: "remove the start again then, it is unneeded"). `UI.Screen.StartAgainConfirm` and the new path it needed in Doc B06 and Doc B20 3.12 are **not built**. B17 3.15 and Index A110 no longer apply (see Appendix G).
- **Pending saves:** if the host chooses Exit Server, Exit Game or Change Host while save requests are pending, `UI.Screen.SavesPendingPrompt` says a save is still being written and offers **Cancel** or **Leave anyway** (designer-approved, ST-07). *Leave anyway* drops the waiting requests, never the write already running (Doc R13 3.11). The pending state is read from Doc R13's query, not guessed. **There is no warning about unsaved progress** (confirmed). Inside the tablet this prompt is drawn by the tablet's own overlay instance (Step 10.11).
- Single player also asks a confirmation before Exit Game and before returning to the Main Menu.

### Step 10.3 — Difficulty: REMOVED from the game UI in v5

Difficulty is chosen **only when the server is created**: the Main Menu's New Game Setup already has the row (`Opt_Difficulty` in `W_NewGameSetup`). **It cannot be changed in game and nothing in game shows it** (designer, v5: no read-only label). Consequences: `UI.Screen.Difficulty` and `W_Difficulty` are removed; Doc B13's in-game `RequestChangeDifficulty` is **not called by the UI** (B13 may keep the function, but no screen uses it); the old rule "Difficulty is changed by the host only" (Appendix A item 12) becomes "Difficulty is fixed when the server is created"; the test of a host changing Normal to Hard is removed; the "shared difficulty label" in the two-player check is removed. Peaceful options are chosen before the server is created, as before.

### Step 10.4 — Server widget in game: REPLACED in v5 by Server Friends

See **Step 10.15** (`W_ServerFriends`: Players with Kick and Ban, Invite with the link and a friends list, Banned with Unban). `UI.Screen.ServerInGame` and `W_ServerInGame` are removed. Change Host is **not** in the new widget (not asked for); `requestHostHandover` still exists in B20 (D-116).

### Step 10.5 — Map: REPLACED in v5 by the Map page of the tablet

See **Step 10.13**. `UI.Screen.Map` and `W_Map` are removed.

### Step 10.6 — Container (`UI.Screen.Container`) and Station (`UI.Screen.Station`)

- **Container** opens on `Interaction.Container` (Doc B11) with the container's stable id in `subjectId`. It closes when the player closes it, goes **too far away** (PROPOSED), or the container is **destroyed or its area unloads** (designer-confirmed, S7-F04, D4). Content is Doc R01's. Some containers have no screen and give a quick take or store (Doc R01): those never send the open request. The same chest can be viewed by two players at once (B18).
- **Station** (processing, Doc B10) has no design yet in any document (review B10-04). PROPOSED: reuse the container screen with an input slot, an output slot and the job state. Implement it **last**, after the designer decides.
- Closing-on-distance and closing-on-destroy need a **message**, not a poll: Doc B18 3.7 releases the lock when the player moves out of range or the piece is destroyed; when that raises a local message, close the screen from it. If no such message exists, ask the Doc B18 owner (Appendix D, D-11).

### Step 10.7 — Build menu: REPLACED in v5 by the Blueprints page of the tablet

See **Step 10.12**. `UI.Screen.BuildMenu`, `W_BuildMenu`, `WB_BlueprintRow` and `WB_BuildPiece` are removed. The old rules stay in force: the page lists **only what the player has unlocked** and never something the player cannot use (B17 3.10); the data is Doc B01's; the unlock test is Doc R06's `IsUnlocked`.

### Step 10.8 — Dialogue (`UI.Screen.Dialogue`); the Known blueprints screen is removed in v5

- **Dialogue** opens on the Talk hand-off (Doc R16 to R11) and closes on `Dialogue.Completed`. Input mode `Dialogue`: advance, choose and **Back only**; no item use. **Back closes it at any time**: make the screen's `NativeOnHandleBackAction` ask Doc R11 to end the conversation (not just close the widget), then close. The pause menu stays available. Nothing pauses (B17 3.1). While a dialogue is open the player is protected and cannot fight (Doc R11). Lines are `Dialogue.NodeReached` content (keys, R10).
- **Known blueprints (v5: removed).** `UI.Screen.KnownBlueprints` and `W_KnownBlueprints` no longer exist: the **Blueprints page** of the tablet lists what is unlocked (Step 10.12). Recipes are shown by the bag's crafting page (Phase 11), not here.

### Step 10.9 — Chat entry (`UI.Screen.ChatEntry`)

B17 3.11, designer-confirmed: typing a message is a **Screen-stack entry opened by its own key** (`IA_Chat`), in **Menu mode**; closed by **Send** or **Back**. It is allowed in every state **except a scene and a loading cover**, including when Downed, Restrained or Arriving; it takes Menu mode even while a dialogue is open (already in `computeMode`). **Offline there is no chat** (the key is not read, add a check to `chatKeyPressed`). Send calls `USessionSubsystem::SendChat(text)` (B20 3.13: the host checks length and rate, both data). The text is the one other place (besides the platform name) shown **as typed**. The chat box on the HUD (Step 8.3) shows messages.

### Step 10.10 — The field tablet: what it is and the rules (new in v5)

**What it is.** One 3D tablet the player holds up in the world, with three pages in this order: **Blueprints (left), Map (middle), Settings (right)**. It replaces the pause menu, the map screen, the build menu and the known-blueprints screen. It is **one screen**, `UI.Screen.Tablet`, with a page (`E_TabletPage`) kept by the manager (Step 5.5). The look is in the preview `Awaken Tablet Preview` (the designer's reference; its spec section lists what is decided and what is open) and in the hub pack `empty_project_LEAN_Field.zip` (group **Field Tablet**).

**Rules (designer-confirmed in v5 unless marked):**
1. **Keys:** B opens Blueprints, M opens Map, Esc opens Settings. The key of the open page lowers the tablet; another page's key switches the page. Gamepad bindings are PROPOSED (Step 5.2).
2. **Pause:** in single player the world pauses **only while the Settings page is shown**; in co-op the world never pauses; Blueprints and Map never pause (Step 5.6).
3. **Input mode:** Menu (look off, cursor on); the mouse reaches the 3D screen through a widget interaction ray (Step 10.17).
4. **Incapacitated:** only the Settings page (Step 9.1).
5. **Local only:** nothing here replicates (B17 section 6). The raise and lower animation and the page are local to the player.
6. **A scene or a loading cover** closes it (Step 9.2).
7. **HUD:** hidden while the tablet is up (GUIDE CHOICE, PROPOSED, D-110).
8. **Does the tablet need an item or the bag?** The old map needed the **Map item in the bag** (Index A98) and the old build menu refused a **Bagless** player. **Open point D-107:** is the tablet always carried, or do the Map and Blueprints pages still need those conditions? Until the designer answers, build the pages with **no item check** and keep the check behind one function (`canOpenTabletPage(page, reason)`) so it can be added in one place.

### Step 10.11 — The widgets and where they live (new in v5)

All names follow the project convention: `W_` for screens and containers, `WB_` for small reusable widgets. The hub pack `empty_project_LEAN_Field.zip` has one page per widget with its hierarchy and properties; **build from those pages**.

**Group "Field Tablet" (new):**

| Widget | Role |
|---|---|
| `BP_TabletRig` | The actor: tablet mesh, the widget component and the mouse ray (Step 10.17) |
| `W_Tablet` | The shell: top bar (brand, tabs, status), a switcher for the three pages, and the tablet's own confirm and saves-pending overlays |
| `WB_TabletStatus` | The battery and clock block in the top bar (display only) |
| `W_TabletBlueprints` | The Blueprints page: category list, piece list, detail |
| `W_BlueprintDetail` | Drawing, dimensions, the **Variants** row, In-Game Preview, Build button |
| `W_BlueprintMaterials` | Materials Required (one column up to 4 materials, two compact columns from 5, scrolls after 8) |
| `WB_MaterialRow` | One material (renamed from the other agent's `W_MaterialRow`) |
| `WB_BlueprintEntry` | One entry of the piece list |
| `WB_VariantButton` | One tier tile in the Variants row |
| `W_TabListVertical` | The vertical tab list for the categories (`W_TabList` stays as it is) |
| `W_TabletMap` | The Map page: map plus two cards |
| `W_MapView` | The local map drawing |
| `WB_InfoRow` | A label-and-value row |
| `W_TabletSettings` | The Settings page: entries on the left, panes on the right |

**Other groups:** `WB_IconButton` in **Core Components** (Step 10.16); `W_ServerFriends` in **In-Game Screens** (Step 10.15); `DA_UITheme` is a **data asset**, not a widget (Step 10.16).

**Reused unchanged:** `W_TabList`, `WB_TabButton` (Main Menu look), `WB_PrimaryButton` (the plain text button for the Settings entries and the Server Friends buttons), `W_Confirm`, the Options panels and rows, `W_NewGameSetup`.

**Edited hub page:** `W_PlayerRow` (**open flag F-1**).

**Deleted from the hub pack:** `W_Pause`, `W_Map`, `W_BuildMenu`, `W_KnownBlueprints`, `W_Difficulty`, `W_ServerInGame`, `WB_BlueprintRow`, `WB_BuildPiece`. **The agent's `WB_TabButtonVertical` is not built** (`WB_IconButton` replaces it). **Delete these eight pages from the designer's master project by hand**: the merge tool never deletes. Stale pages that are not in the manifest (`WB_BackPrompt`, `WB_ControlCategory`, `WB_OptionCycle`, `WB_OptionSlider`, `WB_OptionToggle`, `WB_PlayerRow`) are left alone until the designer checks that nothing still uses them. **Open point D-115:** the hub lists `Btn_Back` of `W_OptionPanel` as `WB_BackPrompt`, while this guide (Step 13.17) says `WB_BackPrompt` is not built and the button is a `WB_PrimaryButton`; ask which one is in the editor.

**Confirm and saves-pending inside the tablet.** The screen stack draws on the monitor, not on the 3D tablet. `W_Tablet` therefore holds **its own instances** of the generic confirm (`Ov_Confirm`) and of the saves-pending prompt, both Collapsed. When the tablet is open, a request for `UI.Screen.Confirm` or `UI.Screen.SavesPendingPrompt` is routed to those instances (GUIDE CHOICE, PROPOSED, D-109); when it is not open, the normal overlay is used. The confirm widget class must therefore be usable as a child widget, not only as a stack screen; check this against Step 13.7 before building.

### Step 10.12 — The Blueprints page (new in v5)

**Layout (see the preview and the hub pages):** a vertical category list (`W_TabListVertical`, buttons `WB_IconButton` Style = Row), the list of entries (`WB_BlueprintEntry`), and the detail (`W_BlueprintDetail`): a dimensioned drawing, the Variants row, Materials Required, the In-Game Preview and the Build button. A hint bar sits along the **bottom** of the page. The "!" badge of the reference image means nothing and is not built.

**Tiers and the word "Variants".** The game has **tiers**; the UI word stays **"Variants"** (`UI.Blueprints.Variants`). A tier is an upgraded, better-looking, sturdier version of the same building that needs more refined or harder-to-find materials. Rules (designer-confirmed):
- A higher tier is a **fresh build**: the button always says **Build** (`UI.Blueprints.Build`); there is **no Upgrade** state and no "replace the placed piece" path.
- **Locked tiers are never shown** (no greyed tile, no "???"). The Variants row shows one `WB_VariantButton` per tier whose blueprint tag is unlocked, and the **whole row (title included) is hidden when only one tier is unlocked**. The tile label is the **tier number** (I, II, III) from the data, not the position in the row.
- **Decision D-101 (option A, designer):** each tier is **its own definition with its own unlock tag** (the code unlocks one definition per tag: `requiredBlueprintTag`). Doc B01 gets **two new fields on both `UDA_BuildingPieceDefinition` and `UDA_BlueprintDefinition`: a family id (`familyId`, for example `shelter`) and a tier number (`tierNumber`)**, and the catalog gets a function that lists a family (`getFamilyDefinitions(familyId)`, name PROPOSED). The existing `materialTier` (Wood, Stone, Metal) on pieces is **not** the tier of this page; keep both.

**Data the page needs** (from Doc B01; checked in the code of 2026-12-16):
| Need | Source | Status |
|---|---|---|
| Which entries exist | `UBuildingCatalogSubsystem` plus `BPC_BuildComponent::getBuildablePieces()` and `getBuildableBlueprints()` (unlocked ids) | exists |
| Family and tier | `familyId`, `tierNumber` | **new fields (D-101)** |
| Materials needed | pieces: `materialCost`; blueprints: `getTotalMaterials()` | exists |
| Materials held | Doc R01's inventory query | exists (check name) |
| Dimensions | blueprints: `siteBounds`; pieces: the piece extent | blueprints exist; pieces to check |
| In-Game Preview | blueprints: `previewMesh` (render to a texture or a scene capture) | exists for blueprints |
| Thumbnail for the list | none | **new `thumbnail` texture field (D-102)** |
| Technical drawing | none | **new `drawing` texture field (D-102)** |

**Build button.** Label "Build". It calls the build component of the local player: for a blueprint `selectBlueprint(blueprintId)` then `enterBuildMode()`; for a piece `selectPiece(definitionId)` then `enterBuildMode()`; then it lowers the tablet. The player then places it with the existing build flow. **Open point D-106:** the preview greys Build out until every material is held, which is **only the preview's guess**. A blueprint site in Doc B01 is placed first and filled later (`serverDepositToBlueprint`), so the designer must decide whether Build stays enabled and the site is filled afterwards, or Build waits for all materials. Build the button **enabled** and ask.

**Materials Required layout.** Up to 4 materials: one column of large `WB_MaterialRow`. **5 or more:** a two-column grid of compact rows (`Compact` on), names may wrap to two lines; seven materials fit without scrolling; the list scrolls after eight. Each row shows icon, name and `held / needed`.

### Step 10.13 — The Map page (new in v5)

**Look:** the local map on the left (`W_MapView`), two cards on the right: a card titled with the **player name** (for example "Awaken 17") with one row **Location** written `x, y` (comma, for example `1240, 872`), and a **Nearby** card (the other players in co-op, name and distance; empty in single player). **There is no third note card.** North is up; the player is an arrow; in co-op the other players are rings; a scale bar ("100 m") and a north marker; no zoom and no pins.

**Spec change (D-108):** B17 3.12 and Appendix A item 9 said the map shows only the player's position and the ground type, with **no other players and no compass**. The designer's tablet preview (approved in v5) adds a north marker, the other players as rings and the Nearby list. Treat the preview as the newer word and update B17 3.12 accordingly (Appendix G).

**Data:** the ground kind comes from Doc B21: `UDA_GroundTypeMap::getGroundTypeAt` and the bulk `sampleGroundTypes` that the HUD minimap already uses (Steps 7.13 and 7.14); the water registry gives lakes, rivers and sea. The page only draws what the query returns. The other players' positions follow the minimap's rule (the player list, with the small replicated position for a friend who is far away, D-88). **Open point D-111:** share one `W_MapView` with the HUD minimap or keep two widgets? Default (PROPOSED): **two widgets, one shared sampling function**; decide when the minimap code of Step 7.14 is compiled.

### Step 10.14 — The Settings page (new in v5; open flags F-1 and F-2)

`W_TabletSettings`: entries on the left (`WB_PrimaryButton`: Continue, Options, Server Friends, Exit Server, Exit Game, see Step 10.1), a switcher on the right (Options pane, Server Friends pane), and a status line.

**Options inside the tablet (open flag F-2).** The Options pane is a `Pnl_Options` that holds a `W_TabList` (Graphics, Display, Audio, Controls, Language, the same five tabs as `W_Settings`) and a switcher with the **same five panels** as the Main Menu (`W_GraphicsOptions`, `W_DisplayOptions`, `W_AudioOptions`, `W_ControlOptions`, `W_LanguageOptions`). The Main Menu's shell `W_Settings` and its **background image are not used here** (so the old "hide the hosted-screen background" flag is not needed for Options). Two things in the shared base `W_OptionPanel` change: a **theme** (Step 10.16) and a **Back behaviour** setting: in the Main Menu Back closes the screen by tag (`requestClose`); in the tablet Back **returns to the entries list**. **The built Options widgets are not changed by this guide until the designer closes F-2.**

**Looks.** In the tablet the panels use the **Tablet** look (navy, glossy, gold); in the Main Menu they keep the **Menu** look (flat, `#0D0F11` panels, `#33373A` outlines, cream `#E0D3B0` accent, tab row with an underline). Both are driven by `DA_UITheme` (Step 10.16).

**Exit Server and Exit Game** ask a confirmation through the tablet's own confirm (Step 10.11). Text: Exit Server for a guest "You leave the server", for the host "This ends the server for everyone" (`UI.Tablet.ExitServer.*`, PROPOSED).

### Step 10.15 — Server Friends (new in v5; replaces the in-game server widget; open flag F-1)

`W_ServerFriends` is **one host-only widget** for kick, ban and invite. Guests and single player never see it (the entry is Collapsed). It has three tabs (`W_TabList`, ids `UI.Server.Tab.Players`, `.Invite`, `.Banned`):

| Tab | Content | Calls |
|---|---|---|
| **Players** | The players on the server; each row has **Kick** and **Ban** (the host row has none) | `USessionSubsystem::removePlayer(identityId)`, `banPlayer(identityId)`; list from `getConnectedPlayers()` |
| **Invite** | The invite link with **Copy link** and **Reset link**, then a list of online friends with an **Invite** button (button becomes "Invited" once sent; a friend who is in another game is listed but cannot be invited) | `getInviteLink()`; reset and friend invite are **new** (below) |
| **Banned** | The banned players, each with **Unban**; a line when the list is empty | `getBannedIds()`, `unbanPlayer(identityId)` |

When two players share a display name show the short identity suffix; the actions use the **identity**, never the name (B20 3.4, Index A105 Q-S1-01). The lobby widget (Step 12.3) is the same content before the server starts.

**How the invite link works (B20, read for v5).** The link is `awaken://join/ROOMID/SECRET`. The secret is random, so nobody can guess it or fake having used a link to skip the password. It works for **every server type**: Open, Locked (friends of the host only) and Hidden (link only), and it **skips the password**. The session runs on EOS (Epic Online Services); the Steam and Epic friend lists are mapped to EOS ids, so one link works for **Steam players and Epic players** alike. When a guest clicks it, Windows starts the game with the link in its start arguments and the game calls `joinByLink` once it reaches the Main Menu; this needs a link handler registered on Windows and launch arguments set on Steam and Epic (B20 Step 22).

**New work in Doc B20 (not in the guide today):**
- **Reset link** (D-103, designer: "yes"): a new function (name PROPOSED `resetInviteLink()`, host only) that creates a **new secret**; the old link stops working; players already in the server are not affected.
- **Invite an online friend** (D-104, designer: "the current design is good with both existing"): Steam and Epic invite calls, plus the friends list with their platform and in-game status. The guide's design uses friends only to decide who may join a Locked server. **Corrected after reading B20 Step 6:** the transport already has `sendInvite(peerId)` (EOS_Lobby_SendInvite); what is new is the list of online friends (`getOnlineFriends`) and the two wrappers `getInvitableFriends()` and `inviteFriend()`. They are written in the amended B20, Step 20b.

**`W_PlayerRow` (open flag F-1).** The hub page `W_PlayerRow` now has a **Mode** (Player = Kick or Remove and Ban; Banned = Unban; Invite = Invite), a `Txt_Tag` for the platform tag and status, and buttons `Btn_Unban` and `Btn_Invite` (Collapsed unless the mode needs them). It serves `W_ServerLobby` and `W_ServerFriends`. **An agent must ask the designer before building it** (one row with a Mode, or a separate friend-row widget). *(2026-12-17: decided, Option A, one row with a Mode; see the F-1 row in the OPEN FLAGS block.)*

**F-1 note (2026-12-17, designer): `W_PlayerRow` is built in Player mode only and is NOT finished.** The Main Menu work built it for the lobby (Step 12.2.8) before this flag was seen. The designer is ready to change it. The approved `Awaken Tablet Preview` (v14) is the truth for the look and the layout of the Server Friends rows. The hub page differs from it in these points, to fix when the row is finished: (1) the Invite row has **two** texts, the platform (Steam or Epic) and a status (for example Online or In another game), and the hub page has one `Txt_Tag`; (2) after Invite is pressed the button is **replaced by an "Invited" tag**, the hub page keeps a disabled button; (3) the host row shows a **"Host" tag** and no buttons; (4) the buttons have **different styles** (Ban red outline, Invite gold, Kick and Unban plain), the hub page uses one `WB_PrimaryButton` style for all; (5) the row height is **72** in the preview and 52 on the hub page (check the units against the 1920 by 960 screen); (6) a friend who is in another game gets **no button**. The lobby row is in the Menu look and Server Friends is in the Tablet look, so one widget for both needs the theme of F-2. The decision (one row with a Mode, or a separate friend row) is still the designer's. *(2026-12-17: decided, Option A, one `W_PlayerRow` with a Mode. See the F-1 row in the OPEN FLAGS block.)*

### Step 10.16 — Two looks: `WB_IconButton` and `DA_UITheme` (new in v5; open flag F-2)

**`WB_IconButton`** (Common Button Base, group Core Components): icon on the left, label, an optional chevron on the right and an optional key badge (B, M, Esc). **One widget with a `Style` enum: Tab** (the hexagonal top tab of the tablet), **Action** (the gold-outlined Build button) and **Row** (the category row). The shared parts (icon, label, chevron, badge, and the states normal, hovered, selected, disabled and focus) are built **once**; the Style only changes shape, fills and sizes. `WB_TabButtonVertical` is not built. `WB_PrimaryButton` stays the plain text button. (Designer: option 1, one widget, v5.)

**`DA_UITheme`** (a data asset, not a widget; two instances, **Menu** and **Tablet**) holds the Common UI style assets for buttons, borders, text and tab buttons. The screen that hosts the panels applies a theme to them: the Main Menu's `W_Settings` applies **Menu**; `W_TabletSettings` applies **Tablet**. Each shared widget gets one function `applyTheme(theme)`: `WB_PrimaryButton`, `WB_TabButton`, `W_OptionCycle`, `W_OptionSlider`, `W_OptionToggle`, `W_OptionPanel` (plus the Back behaviour). This works because the existing widgets take their look from Common UI style assets (Asset Driven). **Not verified:** the Blueprint graph images in the hub pack are blank, so it is not known whether any built row sets a colour by hand (the row hover and the separators are the likely places). Check them before relying on the swap (flag F-2).

**Colours.** The tablet's screen palette (designer's look, from the preview): screen `#0E1925`, panels `#132334` and `#1A2E42`, borders `#34495E`, text `#D5DCE3`, secondary text `#9DB0C2`, blueprint lines `#B9C8D6`, gold `#D9AD50` (dark gold `#A77A2D`), selected background `#554324`. The gold has a soft glow on selected tabs, categories, entries and the Build button. The glossy digital screen has **no scratches**; scratches and brushed metal belong only on the physical tablet case.

### Step 10.17 — `BP_TabletRig` and the 3D screen (new in v5)

- **The actor:** a static or skeletal mesh for the case, a `UWidgetComponent` that draws `W_Tablet`, and a `UWidgetInteractionComponent` (the mouse ray) so the cursor reaches the 3D screen. It exists **only for the owning player** (local presentation, no replication) and is attached in front of the camera while the tablet is up. The raise and lower motion is a local animation (Doc B04 and Doc R07 3.13 own animations; this framework does not start a montage).
- **Draw size:** the hub pages carry a **placeholder of 1600 by 900** on `W_Tablet` and `BP_TabletRig`. The designer's reference screen is closer to 2:1 (the preview uses 1920 by 960). **Keep the sizes until the tablet mesh exists, then re-space everything inside.**
- **Gamepad focus on a world-space widget is a known risk** and there is **no Background Blur on 3D widgets**. **First build a bare tablet** (mesh, widget component, ray, three empty pages) and test mouse and gamepad focus; build the buttons only after that works (the hub notes call this the "prototype first" rule).
- Input mode while up: Menu. The tablet is not a Common UI activatable on the viewport; the manager opens `UI.Screen.Tablet`, and `BP_TabletRig` spawns, shows and hides with it (`NativeOnActivated` and `NativeOnDeactivated` of the screen's host widget raise the rig's show and hide).

### Step 10.18 — Changes needed in other frameworks (new in v5)

| Doc | Change |
|---|---|
| B01 Building | `familyId` and `tierNumber` on both definitions; `thumbnail` and `drawing` texture fields; a catalog function that lists a family; the piece extent for dimensions (check) |
| B20 Session | `resetInviteLink()` (new secret, old link stops); invite an online friend (Steam and Epic); the Exit Server entry in single player (D-112) |
| B13 Difficulty | the in-game `RequestChangeDifficulty` request is no longer used by the UI |
| B06 / B20 | the Start Again path is **not** built |
| B17 spec | 3.5 (pause entries), 3.12 (map), 3.15 (Start Again, removed), Appendix A items 6, 9, 11, 12 |
| R10 Text | new keys (Step 6.2 list): `UI.Tablet.*`, `UI.Blueprints.*`, `UI.Map.*`, `UI.Server.*` and the reason `Reason.UI.TabletPageBlocked` |

### Step 10.19 — What the agent must check before building the tablet (new in v5)

- [ ] The OPEN FLAGS block at the top is named in the reply: **F-1 `W_PlayerRow`** and **F-2 Options in the tablet** are still OPEN unless the designer has written CLOSED there.
- [ ] The designer answered D-106 (Build enabled or waiting), D-107 (item or Bagless conditions), D-112 (the Exit entry in single player), D-115 (`WB_BackPrompt` or `WB_PrimaryButton`).
- [ ] The bare-tablet prototype (Step 10.17) passes the mouse and the gamepad focus test.
- [ ] The Blueprint graphs of the built option rows were checked for hand-set colours (F-2). *(2026-12-17: the designer states no texture or material is applied yet; see the F-2 standing note. Re-check when materials are applied.)*
- [ ] The eight old pages are deleted from the master project by hand, and nothing references them.

### Checkpoint 10

- Compile.
- Open and close each screen with its key or request. **v5:** open the tablet with B, M and Esc: the right page shows, the same key lowers it, another key switches the page; in single player the world pauses only on Settings. In a listen-server test, a guest does not see the Server Friends entry.
- Check the rules: only the top closes with Back; the open key of a screen not on top does nothing; Downed keeps only the tablet's Settings page and chat.
- Report with screenshots in the designer's UMG, the open points D-11 and D-106, D-107, D-112, D-115, **and the open flags F-1 and F-2**. *(2026-12-17: F-1 and F-2 are both closed; nothing to report.)*

---

## Phase 11 — The bag screen (inventory and crafting) and where it can open

**Goal:** the bag screen, `CanOpenBag`, the two level volumes and the local-only presentation. This is the largest screen. **It depends on Docs R01 (items, bag) and R02 (crafting)**; build the structure and rules now and fill the data as those exist. Rules are in B17 3.6 (as amended in Index A115).

> **STOP 11** Before building the bag, confirm that Doc R01 and R02 exist in the source (item definitions, the bag inventory, `Crafting.*` messages). If they do not, build only Steps 11.2 to 11.4 now (they have no dependency) and leave 11.5 to 11.9 for later.

### Step 11.1 — What the bag is (rules to keep in mind)

- **One screen**, opened by the inventory key: the bag is a **3D backpack** that opens with a local animation of the bag object (never a character montage, D-95); the inventory is the left page and the crafting side the right page. One entry in the Screen stack. Never opens while Bagless.
- **Input mode: UI only** (registry mode `Menu`): no movement, look, hotbar, attack or interaction; the cursor is shown. **The world keeps running**, so the player can still be hurt, and a hit changes nothing but health (Doc R02 3.8).
- **Five pages** (Weapons, Tools, Consumables, Materials, Others), **no All page**. The page of an item comes from its `CategoryTag` through the mapping of Doc R01 3.1a. Switch pages by clicking a tab. Nothing scrolls inside a page, nothing needs sorting.
- **Fixed slots, 3D piles.** Every item has **one fixed slot** on its page and nothing moves. A slot shows its item as small low-poly 3D objects, one per unit, a pile that grows unit by unit up to the end of the stack layout (Doc R01 3.1a). **There is no grid and no row layout** (D-96): a slot is only a **position and a size** placed by hand on the page, so slots can sit far apart or very close together. **An empty slot draws nothing**: the bag's own texture shows and items simply sit on it. **No flat picture of an item** is drawn in a slot (D-97). The exact number shows **only on hover**; **no number is drawn on or beside a pile**. PROPOSED: at the per-type limit (data) the hover number changes colour. While items are staged, the bag shows the **available** quantity (held minus reserved, Doc R01 3.6).
- **Variants:** spoiled and fresh food share one slot (two piles, the spoiled one tinted; PROPOSED: the pocket split in two halves), and so do clean and unclean water. A weapon, armor or container type shows its copies as one pile (two spears show as two spears).
- **Hover card:** a weapon shows type, attack, attack speed, damage, armor penetration percent and durability; with several copies, each copy's durability and a mark on the copy used next. Armor shows protection and wear; clothes show protection and warmth. Hover buttons: assign to hotbar (existing), discard one stack, wear (clothes). **Display only.**
- **Armor and clothes** are shown on the **Others** page; clothes are worn from a hover button (the HUD still shows no clothes).
- **No dragging to reposition.** Dragging exists **only** from the bag into the crafting area; **Alt + click** also stages. One drag or Alt+click stages **one unit**; **Shift** stages the whole stack. **On a gamepad there is no drag:** a focused slot plus a button does the same as Alt+click (Step 11.8, PROPOSED, D-33).
- **Staged widget:** a separate panel (own frame and background) at the bottom of the crafting side, showing what is staged as small 3D piles in their own premade slots, organised by category; **only the staged items of the open page's category** show. PROPOSED: a small mark on every page tab that holds staged items. Clicking a staged item returns one unit, Shift+click the whole staged stack.
- **Crafting area:** a dashed empty drop zone; it does **not** show the result. **Crafting is instant for now** (D-99): the crafted item appears **at once** in its own slot in the bag, as a new unit of its 3D pile; there is no crafting animation. Empty state: a plus sign and the key `UI.Crafting.DropHere`.
- **Craft buttons** (a list instead of a recipe menu): green (nothing missing; a staged item type the recipe does not use is **ignored**: it stays staged and is not consumed, D-98), red (something missing, an ingredient quantity or the station). **A second cue** (a check mark on green, a lock on red) so colour is not the only cue. Only green is pressable and crafts one recipe's worth. At most **15** entries (data); green always listed, red fills the rest; the list scrolls if green alone exceeds the cap; order: green, then red with the fewest missing first; a locked blueprint is never listed; a station recipe is red away from the station.
- **Recipe hover card:** the result's name and its ingredient icons with count badges; for red the missing ingredients are highlighted. PROPOSED: the card names the category of the missing item; the station line uses `UI.Crafting.NeedsStation`.
- **Crafting session:** exists only from the first staged ingredient until the bag closes; **closing returns every staged item** (Doc R02 3.8). The new unit shows in its slot on `Crafting.ItemCrafted` (or the inventory change message), at once.
- **Local presentation only.** Opening the bag is **not replicated**: no state, no montage, no network message. Other players see the character as it was. The held item is hidden locally while the bag is open, and the server still treats the player as holding it.

All numbers (15 entries, the pile layouts) are data. The screen **never calculates** a limit, a cost or whether a recipe can be made: the colour comes from Doc R02's answer (Doc R02 3.4, 3.5), not from the widget.

### Step 11.2 — `CanOpenBag`

`Public/UIFramework/BagOpenCheck.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "BagOpenCheck.generated.h"

class ACharacter;

UCLASS()
class THEAWAKEN_API UBagOpenCheck : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="UI|Bag")
    static bool canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason);
};
```

Add to `DA_UIConfig` (all **PROPOSED starting values, tuned later**; the spec says the distances, the depth and the state list are data): `TArray<float> bagWaterProbeForwardCentimeters = {0, 60, 120}`, `float bagDropAheadDistanceCentimeters = 120`, `float bagDropDepthCentimeters = 200`, and the list of blocked locomotion states.

`Private/UIFramework/BagOpenCheck.cpp` follows the order of B17 3.6. It runs **once, at the key press, before any animation**; because the player cannot move while the bag is open there is **no continuous check**.

```cpp
#include "UIFramework/BagOpenCheck.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/DA_UIConfig.h"
#include "UIFramework/BagBlockVolume.h"
#include "UIFramework/BagAllowVolume.h"
#include "UIFramework/02Tags/T_UIFramework.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

static bool ownerIsBagless(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: Bagless query not wired yet (Doc R01 HasBag)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsCarryingHeavy(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: carry query not wired yet (Doc B07)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsInBlockedState(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: locomotion state query not wired yet (Doc R07)"), *getUIRoleName(character->GetWorld()));
    return false;
}

static bool ownerIsWaterAt(UWorld* world, const FVector& location){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: IsLocationInWater not wired yet (Doc B21)"), *getUIRoleName(world));
    return false;
}

static bool ownerIsDropAhead(ACharacter* character){
    UE_LOG(LogAwakenUI, Warning, TEXT("[%s] canOpenBag: IsDropAhead not wired yet (Doc R07, PROPOSED)"), *getUIRoleName(character->GetWorld()));
    return false;
}

bool UBagOpenCheck::canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();
    if(character == nullptr){
        return false;
    }

    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->config.LoadSynchronous();
    UWorld* world = character->GetWorld();

    if(ownerIsBagless(character)){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.Bagless"), false);
        return false;
    }

    if(ownerIsCarryingHeavy(character)){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.HandsFull"), false);
        return false;
    }

    if(fromStation){
        return true;
    }

    const FVector location = character->GetActorLocation();
    const FVector forward = character->GetActorForwardVector();

    bool automaticBlock = ownerIsInBlockedState(character) || ownerIsDropAhead(character);
    if(!automaticBlock && config != nullptr){
        for(int32 index = 0; index < config->bagWaterProbeForwardCentimeters.Num(); index++){
            const FVector probe = location + forward * config->bagWaterProbeForwardCentimeters[index];
            if(ownerIsWaterAt(world, probe)){
                automaticBlock = true;
                break;
            }
        }
    }

    bool insideAllow = false;
    bool insideBlock = false;
    TArray<AActor*> volumes;
    UGameplayStatics::GetAllActorsOfClass(world, ABagAllowVolume::StaticClass(), volumes);
    for(int32 index = 0; index < volumes.Num(); index++){
        if(Cast<ABagAllowVolume>(volumes[index])->EncompassesPoint(location)){
            insideAllow = true;
        }
    }
    volumes.Reset();
    UGameplayStatics::GetAllActorsOfClass(world, ABagBlockVolume::StaticClass(), volumes);
    for(int32 index = 0; index < volumes.Num(); index++){
        if(Cast<ABagBlockVolume>(volumes[index])->EncompassesPoint(location)){
            insideBlock = true;
        }
    }

    if(insideAllow){
        automaticBlock = false;
    }
    if(insideBlock || automaticBlock){
        refusalReason = T_Inventory_FailReason_CannotOpenHere;
        return false;
    }
    return true;
}
```

The five `ownerIs...` helpers are **deliberate stubs**: each returns the safe default and logs a warning until you replace its body with the owner's real query (R01 `HasBag`, B07's carry state, R07's `E_LocomotionState` list from the data plus "airborne jump", B21's `IsLocationInWater`, R07's `IsDropAhead`). Replace them one by one; the Output Log tells you which are still stubs.

Notes:
- Refusal reasons: a **Bagless** player gets `Interaction.FailReason.Bagless` (already in the Tag Registry, owner R13, PROPOSED; Doc R10 needs a row for it in `DT_ReasonText` and a key such as `Reason.Interaction.Bagless`, because R10 3.9 lists none). A **blocked place** uses `Inventory.FailReason.CannotOpenHere` (text key `Reason.Inventory.CannotOpenHere`, the wording is the designer's): "You can't open your bag here" is the wrong line for a player who has no bag. A heavy item uses the **existing** `Interaction.FailReason.HandsFull`. For Downed or Restrained, `openScreen` already returns `NotAllowedInState`. Whether Bagless and blocked place should be one tag is open (Appendix D, D-9); B17 only says "a short reason, not a silent nothing".
- This is a **client-side convenience, not a server security rule**: opening is local, a cheater gains nothing (B17 3.6, S12b-D10).
- `AVolume::EncompassesPoint` is an engine call; confirm it in 5.8. Looking up all volumes once per key press is fine because the check runs once per press, not per frame.

### Step 11.3 — The two level volumes

PROPOSED names (B17 4). Level content, **not saved**, placed like the climbable surfaces of Doc R07 3.7. Whether both kinds are needed is settled when the first level is built (B17 3.6).

`Public/UIFramework/BagBlockVolume.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "BagBlockVolume.generated.h"

UCLASS()
class THEAWAKEN_API ABagBlockVolume : public AVolume{
    GENERATED_BODY()
};
```

`BagAllowVolume.h` is identical with `ABagAllowVolume`. Each `.cpp` contains only its `#include`. Neither volume replicates and neither holds state.

### Step 11.4 — Wire the key

In `ULocalUIManager::bagKeyPressed()` run the check **before** `toggleByKey` when the bag is being **opened**:

```cpp
void ULocalUIManager::bagKeyPressed(){
    if(loadingActive || sceneActive){
        return;
    }
    if(isScreenOpen(T_UI_Screen_Bag)){
        toggleByKey(T_UI_Screen_Bag);
        return;
    }

    ULocalPlayer* localPlayer = GetLocalPlayer();
    APlayerController* controller = (localPlayer != nullptr) ? localPlayer->GetPlayerController(localPlayer->GetWorld()) : nullptr;
    ACharacter* character = (controller != nullptr) ? controller->GetCharacter() : nullptr;
    FGameplayTag reason;
    if(!UBagOpenCheck::canOpenBag(character, false, reason)){
        showRefusal(reason);
        return;
    }
    toggleByKey(T_UI_Screen_Bag);
}
```

No animation plays and nothing opens when blocked; the player gets the short message and a sound (the sound is Doc R09's through the refusal; the UI only shows the line). **A crafting station** opens the bag by sending `UI.Request.OpenScreen` with `UI.Screen.Bag`; that path calls `canOpenBag(character, true, reason)` so **only the place checks are skipped**: a Bagless player, or one carrying a heavy item, still cannot open it. Add that branch to `handleOpenRequest` for the bag tag. Include `UIFramework/BagOpenCheck.h` and `GameFramework/Character.h` in `LocalUIManager.cpp`.

The open animation and camera pose are Doc B04 and Doc R07 3.13 (local montage, never replicated). **Do not** start any montage from this framework.

### Step 11.5 — The bag widget structure

Create (all Blueprint children of `UScreenBaseWidget` or `UCommonUserWidget`):

| Widget | Job |
|---|---|
| `WBP_Bag` (screen, `UI.Screen.Bag`, mode `Menu`, `closeAction` = the open-bag action) | The frame: the page tabs (a vertical column on the left), the bag side (left page), the crafting side (right page) |
| `WBP_BagPageTab` | One tab (name key `UI.Inventory.Page.*`), a staged-items mark |
| `WBP_BagSlot` | One fixed slot, placed from its position and size in the page layout: the 3D pile, the hover card, the hover buttons. It has no frame and no grid cell; in the 3D bag it is only a hit area (D-96) |
| `WBP_StagedPanel` | The separate staging widget |
| `WBP_CraftButtonList`, `WBP_CraftButton` | The list of craft buttons with the colour and the second cue |
| `WBP_RecipeHoverCard` | The recipe card |
| `WBP_ItemHoverCard` | The item card |

Data flow: **read** the bag's contents from Doc R01's inventory query, **follow** `Hotbar.Changed`, `Crafting.SessionOpened`, `SessionClosed`, `ItemCrafted` (and R01's inventory change message), and **send requests** (assign to hotbar, discard stack, wear, stage one, stage stack, unstage, craft) to R01 and R02. Every one is validated on the host. A refused request returns a reason tag shown as a line (for example a missing ingredient or station).

### Step 11.6 — 3D piles (implementation hint, PROPOSED)

The cost of a menu with many 3D objects is mostly the number of separate draws. B17's hint: draw **all slots of the open page in one shared 3D scene** and show **one live, rotating model** only for the slot under the pointer. If the performance test shows live 3D is too heavy, the **same slots show pictures made from the same models**. This is a **measured task**, not a test with a pass mark (Doc B22 3.7): record the frame time of opening the bag with a full page on the test machine (8 GB video memory, 16 GB memory, RTX 3060-class). Slots are **free positions** on the 3D bag, not grid cells, so the shared scene places each pile from its slot's position and size (Doc R01 `FS_InventorySlotDef`). Keep the pile **layout** as data: unit *n* of a pile is always at the same place and rotation, adding a unit moves no other unit, and a count above the layout length shows a full pile (Doc R01 3.1a).

> **REFERENCE POINT R1/R2** If the Reference Project has an inventory or option screen that draws 3D previews, a render-target preview or a pooled scene capture, read it before building your own.

### Step 11.7 — Page loading

First open may hitch because of `LoadSynchronous` (Step 3.7). If the bag opens with a visible hitch, switch the registry load to an **async** load: request the widget class with the Asset Manager's streamable manager when the bag key is pressed, and push when ready. Release the class when the screen closes (B17 3.14: widgets are loaded when first opened and released when closed).

### Step 11.8 — Gamepad crafting and the bag (new in v3, PROPOSED, D-33)

The bag and the crafting side must work **with a gamepad alone** (designer's decision). The designer chose **focus-based navigation, not a virtual cursor**: the focus moves from slot to slot with the D-pad or left stick (slots are free positions, so the next slot is the nearest one in the pressed direction unless the page layout names one, D-100), and a button does what Alt+click does with a mouse. Doc R02 3.3 and B17 3.3 already have a way to stage that is not a drag (Alt+click for one unit, Shift for the whole stack), and B17 says a gamepad would need "a second way to stage"; this is that second way, so no new rule is invented.

| Action | Mouse and keyboard (unchanged) | Gamepad (PROPOSED) |
|---|---|---|
| Move over the slots, the staged panel and the craft buttons | pointer | D-pad or left stick moves the focus |
| Stage one unit | drag to the crafting area, or Alt+click | focus the slot, press **X** (Square) |
| Stage the whole stack | Shift+drag or Shift+click | hold the **modifier** (left trigger), press **X** |
| Return one staged unit | click the staged item | focus the staged item, press **X** |
| Return the whole staged stack | Shift+click the staged item | modifier + **X** on the staged item |
| Craft | click a green button | focus a green button, **A** |
| Page left and right | click a tab | **LB** and **RB** |
| Hover card | pointer over a slot | the card shows for the **focused** slot |
| Hover buttons (assign to hotbar, discard stack, wear) | click the button | **A** on a focused slot opens its action row; **B** closes the row |
| Close the bag | the open key or Back | the bag button again, or **B** |

The widget raises the **same requests** as the mouse (stage one, stage stack, unstage, craft, Step 11.5): the host validates and Doc R01 and R02 behave exactly as before. A mouse drag still works. The modifier and the page buttons are **PROPOSED**; the designer may move them, and they are data of the input setup (not hard-coded in the widget).

**Changes owned by other documents (go in the v2 to v3 change report, the owners approve):**
- **Doc B17 3.3** (line that says a gamepad would need a second way to stage) is replaced by the table above.
- **Doc R02 3.3** gets one added sentence: "On a gamepad, a focused item plus a button stages one unit and the modifier plus the button stages the whole stack."

### Checkpoint 11

- Compile.
- With the five `ownerIs...` stubs replaced where the owner exists: the bag key is **refused with no animation and the message shown** in each blocked state, with water at the feet or ahead, with a drop ahead, and inside a block box; it is **allowed inside an allow box that overlaps an automatic block**; and opening through a crafting station skips **only** the place checks.
- While the bag is open: no movement, look, hotbar, attack or interact reach the world, the cursor is visible, and an enemy can still hit the player.
- Opening and closing the bag sends **no replicated state and no network message**; a remote client sees no change in the character.
- With a gamepad only (no mouse): move the focus over the slots, stage one unit and a whole stack, return both, craft a green recipe and close the bag, with the hover card following the focus.
- Report with screenshots, the measured open time, and which `ownerIs...` helpers are still stubs.

---

## Phase 12 — The Menu layer, the loading cover and the HUD hand-over

**Goal:** the Main Menu flow works on the Menu layer, the Loading layer takes the cover, and on `GameFlow.ReadyForGameplay` the Menu layer goes away and the HUD appears.

### Step 12.1 — The Loading layer

Doc B16 owns the cover and its gates. The UI gives it the **top-most layer** (`E_UILayer::Loading`) and nothing more. Doc B16 only says that the cover is a Common UI widget on its own top-most layer; it does not say how the widget gets there. This guide proposes (**GUIDE CHOICE, PROPOSED**, D-23) that `ULoadingScreenSubsystem` pushes its widget with `ULocalUIManager::pushToLayer(E_UILayer::Loading, ...)`. Because **Common UI widgets are destroyed when the map changes** (Doc B06 3.2), the cover is created again after the engine post-load-map event and the engine hand-off (the MoviePlayer bridge, B16 3.7) covers the gap; that is B16's work. The UI's part:
- Call `setLoadingActive(true)` when the cover shows and `false` after `OnLoadingFinished` (B16, a local event after the cover is fully gone). This gives the `Loading` input mode and closes every screen (Step 9.2).
- The layout is attached again to the new controller (Step 3.6), so the Loading layer exists in the new world before B16 asks for it.
- A failed load shows **one dialogue** (the existing confirmation widget) with **Try Again** and **Return To Main Menu** (B16 3.6). The UI hosts it; the choices call B16.

### Step 12.2 — Main Menu and slot selection

- **Main Menu** (`UI.Screen.MainMenu`) opens on boot (`Loading.Reason.BootToMenu`), closes on Start, Continue or Join. Content is Doc B06's. The designer already has **finished** designs for the slot selection screen; reuse them.
- **Slot selection** (`UI.Screen.SlotSelection`, **rewritten in v3.8.1 to the designer's decisions of 2026-12-13, D-120 and D-121; the build is Step 12.2.1 to 12.2.3**): the list shows **only slots that exist on disk**, each as a `WB_SlotRow` (name, date, difficulty). **There is no placeholder row** for a slot never saved: a slot exists only after the player has created a new game (`SaveSubsystem::listSlotHeaders` returns only existing slot folders). Picking a row calls `SelectSaveSlot` (Doc B06); committing is a later step. **New Game is always enabled**: it creates the next free slot name ("Slot 1", "Slot 2", ...), selects it and opens `UI.Screen.NewGameSetup`; `startNewGame` is called later from there. **Continue** is enabled only on a selected slot that has files and can be read. **Delete Slot** is enabled only on a selected slot that has files; it asks **one generic question** ("Do you want to delete this slot?", through `W_Confirm`, **Yes and No, No is the safe default**) that does **not** name the slot, then deletes and refreshes the list. `UI.SlotList.NeverSaved` stays an approved key but is **not used on this screen**. When the latest save could not be read and the previous save was loaded, the **loading cover** shows a one-time notice, **not** the notice line (PROPOSED, S1-F10). A slot that cannot be loaded offers **try again, delete this slot (with the same question) or start a new game in this slot** (ST-08; **not built yet**).
- The designer's existing widgets (slot selection, loading, confirmation) are **not in the package**; B17 assumes they can be reused where it says so and replaces nothing. Ask for them (Step 0.2 and the Reference request).

#### 12.2.0 Build status of the six Main Menu widgets (v3.8.1, keep current)

Build order is the designer's (D-119): `W_MainMenu` is **last**, because its buttons open the other five.

| # | Widget | UMG (Designer) | Blueprint logic | Status |
|---|---|---|---|---|
| 1 | `W_SlotSelection` | Part A shell **not confirmed** by the designer (the variables `VB_Slots` exist, so the Designer is at least partly built) | `RefreshSlots`, `OnRowPicked`, `UpdateButtons` pasted and checked (12.2.2.1); all graphs built and checked (handlers, `GetNextFreeSlotName`, `Construct`, `GetDesiredFocusTarget`); open: text keys, Part A shell, `Selectable`, registry row, compile and run-time test (12.2.3) | In progress |
| 1a | `WB_SlotRow` (its row) | Built | Built, graph-checked (12.2.1) | **Done** except text keys, compile result and run-time test |
| 2 | `W_NewGameSetup` | Built (hierarchy in 12.2.4): `VB_Peaceful` now holds the four `W_OptionToggle` rows (`Opt_Hunger`, `Opt_Thirst`, `Opt_Tiredness`, `Opt_Illness`) | C++ class `UNewGameSetupWidget` written and compiled; `W_NewGameSetup` reparented; all Blueprint wiring built and traced (2026-12-16); `W_OptionToggle` built and traced | **Built and compiles.** Open: only the deferred items (12.2.5) and the hub page |
| 3 | `W_JoinAndHost` (row: `WB_ServerRow`) | `WB_ServerRow` UMG built | **no Blueprint on the row** | Not started |
| 4 | `W_JoinFailed` | not checked | not built | C++ and steps delivered (12.2.7), not built |
| 5 | `W_ServerLobby` (row: `W_PlayerRow`) | `W_PlayerRow` UMG built | C++ and steps delivered (12.2.8), no Blueprint yet | Not built |
| 6 | `W_MainMenu` | not checked | not built | **Last** (D-119) |

**Hub audit (designer's `empty_project_LEAN.zip`, checked 2026-12-16):** the hub has 58 pages in `frameworks/UIHUDSettingsFramework/umg/` and 20 in `.../blueprint/`. A page with **no `blueprint` file has no logic written**. Main Menu scope: **no Blueprint page** for `W_JoinAndHost`, `W_JoinFailed`, `W_ServerLobby`, `WB_ServerRow`, `W_PlayerRow` (and a twin `WB_PlayerRow`); **Blueprint pages exist** for `W_MainMenu`, `W_NewGameSetup`, `W_SlotSelection`, `WB_SlotRow`, `W_Confirm`, `WB_PrimaryButton`, `W_OptionToggle` (the first three and the toggle are **out of date** against the editor, see 12.2.5). Also with no Blueprint page (not Main Menu work): `W_Bag`, `W_BuildMenu`, `W_ChatEntry`, `W_CraftButtonList`, `W_DeathScreen`, `W_Dialogue`, `W_Difficulty`, `W_DownedOverlay`, `W_HUDRoot`, `W_ItemHoverCard`, `W_KnownBlueprints`, `W_Map`, `W_Pause`, `W_RecipeHoverCard`, `W_RestrainedPrompt`, `W_ServerInGame`, `W_SleepCounter`, `W_SleepFade`, `W_StagedPanel`, `W_Base`, and the `WB_` pages `BackPrompt`, `BagPageTab`, `BagSlot`, `BlueprintRow`, `BuildPiece`, `CraftButton`, `DialogueChoice`, `IngredientIcon`. The hub has **both** `WB_` and `W_` pages for the option rows (`OptionCycle`, `OptionSlider`, `OptionToggle`, `ControlCategory`); only the `W_` ones have a Blueprint page. The hub shows the **design**, the editor may differ. **Update (2026-12-17, v5.1):** the hub now has 66 UMG pages and 22 Blueprint pages. It also holds the Field Tablet group (Step 10.11) and the edited `W_PlayerRow` (open flag F-1). The counts above are from the older hub.

**Hub design of `W_JoinAndHost` (read 2026-12-16):** `Ov_Root` > `Img_Background`, `SB_Panel` > `VB_Panel` > { `Txt_Title`, `SC_Servers` (CommonHierarchicalScrollBox) > `VB_Servers`, `HB_Invite` > { `Txt_InviteLabel`, `Et_InviteLink` (EditableText), `Btn_JoinLink` }, `HB_Actions` > { `Btn_JoinServer`, `Btn_Back` (WB_BackPrompt) } }, then the password overlay `Ov_Password` > `Img_PasswordDim`, `SB_Password` > `Bdr_Password` > `VB_Password` > { `Txt_PasswordTitle`, `Et_Password`, `HB_PasswordButtons` > { `Btn_PasswordOk`, `Btn_PasswordCancel` } }. **`WB_ServerRow`** is a **CommonButtonBase** (`Selectable` true, `Interactable When Selected` true) with `Txt_HostName`, `Txt_PlayerCount`, `Img_Lock`.

#### 12.2.1 `WB_SlotRow`, AS BUILT (graph-checked 2026-12-13)

Parent: **Common Button Base**. The Designer layout is the hub page `WB_SlotRow` (`Txt_SlotName`, `Txt_LastPlayed`, `Txt_Difficulty`, all Is Variable; no colors, materials or text styles yet).

- **Variable:** `SlotName` (String).
- **Event dispatcher:** `OnSlotPicked(SlotName: String)`. It is **not** called `OnClicked`, because the parent class already has that name.
- **`BP On Clicked` override** (`CommonButtonBase.BP_OnClicked`) calls `OnSlotPicked(SlotName)` with the `SlotName` variable. **Fault found and fixed (2026-12-13):** the first paste fed the pin from `ResolveKey(None)` through `Conv_TextToString`, so the parent would have received the text of a missing key instead of the slot name. The second paste is correct.
- **`ResolveKey(InKey: Name) -> Text`, Pure.** A function is **not inherited**, so `WB_SlotRow` has its **own copy**, pasted from `W_OptionPanel` (Step 13.17): `Get LocalUIManager` (one subsystem node), **Is Valid**; valid: `resolveText(InKey)`; not valid: `Format Text("[{0}]", InKey)`. Made **Pure** (it only reads). Moving it into one shared function library is **not done** (D-124).
- **`Populate(Header: S_SaveSlotHeader)`**, traced node by node: `SlotName` = `Header.slotName`; `Txt_SlotName` = `ToText(SlotName)` (the folder name is the display name); **Branch** on `IsGameplayTagValid(Header.unreadableReason)`. **True:** `Txt_LastPlayed` = `ResolveKey("UI.SlotList.Unreadable")`, `Txt_Difficulty` = empty text. **False:** `Txt_LastPlayed` = `ToText(Header.savedAtUtc)`, `Txt_Difficulty` = `ResolveKey(GetTagName(Header.difficultyTag))`.
- **Not recorded:** compile result, compiler warnings, run-time test. The row cannot be tested alone; it is tested with `W_SlotSelection`.

`W_PlayerRow` and `WB_ServerRow` have **UMG only and no Blueprint** (designer, 2026-12-13). They are built with `W_ServerLobby` and `W_JoinAndHost`.

#### 12.2.2 `W_SlotSelection`, design settled 2026-12-13 (graph partly built, see 12.2.2.1)

**Designer decisions (2026-12-13), now also written into the Step 12.2 bullet above** (D-120, D-121):

1. **No placeholder rows.** The list shows **only slots that exist on disk**. `SaveSubsystem::listSlotHeaders` returns only slot folders that exist, and a slot appears only after the player has created a new game. The "New, not saved" row (`UI.SlotList.NeverSaved`) is **not shown on this screen** (the key stays approved for other uses). The hub page mock-up (a "SLOT 3, New, not saved" row) **does not match** and is not updated yet.
2. **New Game is always enabled** and needs no selected slot. It creates the next free name (`GetNextFreeSlotName`, "Slot 1", "Slot 2", ... GUIDE CHOICE, PROPOSED, D-122), calls `GameFlowSubsystem.selectSaveSlot(name)` and opens `UI.Screen.NewGameSetup`. `startNewGame(getSelectedSlotName, settings)` is called later, from `W_NewGameSetup`. This replaces the old rule "New Game is offered only on an empty slot" (rewritten in the Step 12.2 bullet).
3. **Delete asks a generic question** ("Do you want to delete this slot?") through the existing **`W_Confirm`** (the widget of Step 13.7, `UI.Screen.Confirm`); it does **not** name the slot. No C++ change is needed. The guide's "confirmation that names the slot" is replaced. Message key PROPOSED: `UI.SlotSelection.DeleteConfirm`; the buttons are Yes and No, **No is the safe default**.

**Button rules.** `Btn_NewGame` always enabled. `Btn_Continue` enabled when a slot is selected, `hasFiles` is true and `unreadableReason` is **not** valid. `Btn_DeleteSlot` enabled when a slot is selected and `hasFiles` is true. Continue calls `GameFlowSubsystem.continueGame(slot)`; a failed result goes to `showRefusal(failReasonTag)`. Delete: send `UI.Request.ShowConfirm`, wait for `UI.Confirm.Answered` with the same `requestId`, and on button 0 call `GameFlowSubsystem.deleteSlot(slot)` then `RefreshSlots`. Back closes the screen (`backCloses`).

**Planned graph** (the as-built state of each item is in 12.2.2.1):

| Item | Content |
|---|---|
| Variables | `SelectedIndex` (int, default -1), `Headers` (array of `S_SaveSlotHeader`), **`Row`** (array of `WB_SlotRow`; the built name is `Row`, not `Rows`) |
| `RefreshSlots` | `listSlotHeaders` into `Headers`; clear `VB_Slots` and `Rows`; for each header: create `WB_SlotRow`, `Populate`, bind `OnSlotPicked` to `OnRowPicked`, add child, add to `Rows`; then `SelectedIndex` = -1 and `UpdateButtons` |
| `OnRowPicked(SlotName)` | find the index of the header with that `slotName` (loop with break); `selectSaveSlot(SlotName)`; `SetIsSelected(Index == SelectedIndex)` on every row; `UpdateButtons` |
| `UpdateButtons` | button rules above; **branch on a valid `SelectedIndex` before reading `Headers[SelectedIndex]`** (no out-of-bounds read when nothing is selected) |
| `GetNextFreeSlotName` | loop N from 1, return the first "Slot N" that no header uses |
| Handlers | Continue, New Game, Delete, as above |
| `Construct` | `RefreshSlots` (use the event the other `ScreenBaseWidget` children use) |
| `GetDesiredFocusTarget` | the selected row, else the first row, else `Btn_NewGame` |

#### 12.2.2.1 `W_SlotSelection` graph, AS BUILT so far (pasted and traced 2026-12-13)

Variables built: `Headers`, `Row`, `SelectedIndex` (default -1). The widget is in `Content/UI/MainMenu/`; `WB_SlotRow` is in `Content/UI/00MenuListRows/`. `SaveSubsystem` and `GameFlowSubsystem` are reached with the plain **Get Subsystem** node (no context pin); both resolved, so the earlier guess about the subsystem kind is settled.

- **`RefreshSlots`: correct.** `SaveSubsystem.listSlotHeaders` (pure; output `headers`) into `Headers`; `ClearChildren` on `VB_Slots`; `Array_Clear(Row)`; **For Each** over `Headers`: `Create Widget` (`WB_SlotRow`, owning player = `GetOwningPlayer`), `Populate(Array Element)`, **Bind** `OnSlotPicked` to the function `OnRowPicked` (Create Delegate), `AddChildToVerticalBox(VB_Slots)`, `Array_Add(Row)`. **Completed:** `SelectedIndex` = -1, then `UpdateButtons`. No padding or slot styling is set (styling later).
- **`OnRowPicked(SlotName: String)`: correct (re-pasted 2026-12-13 after one fix).** A function (not a custom event); its signature matches the delegate. **For Each with Break** over `Headers`; `slotName == SlotName` (`EqualEqual_StrStr`); true: `SelectedIndex` = `Array Index`, then Break. **Completed:** `GameFlowSubsystem.selectSaveSlot(SlotName)`, then **For Each** over `Row`: `Set Is Selected(Array Index == SelectedIndex)` on **Array Element**; the loop's **Completed** calls `UpdateButtons`. **Fault found and fixed:** the first paste had a branch in the second loop that called `UpdateButtons` only for the matching row and never set the selected state. The `Set Is Selected` node has **Give Click Feedback** on (the default); untick it if a click sound plays twice (to be checked in the run-time test). If no header matches the name, `SelectedIndex` keeps its old value (cannot happen with rows made from `Headers`).
- **`UpdateButtons`: correct (re-pasted 2026-12-13 after one fix).** Local `Valid` = `SelectedIndex >= 0 AND SelectedIndex < Length(Headers)`; `Btn_NewGame.SetIsEnabled(true)`; **Branch on `Valid`**. True: `Get (a copy)` of `Headers[SelectedIndex]` (pure, so it is only read on this path), `Break S_SaveSlotHeader`; `Btn_Continue` = `hasFiles AND NOT IsGameplayTagValid(unreadableReason)`; `Btn_DeleteSlot` = `hasFiles`. False: Continue and Delete disabled. **Fault found and fixed:** the first full paste had Delete = `hasFiles AND IsGameplayTagValid(unreadableReason)` (no NOT), which enabled Delete only for unreadable slots. The buttons are `WB_PrimaryButton` (`Content/UI/00BUttons/`).
- **Evidence on `Selectable`:** the `Create Widget` node shows `bSelectable` with the default False, which is read from the class, so Selectable on `WB_SlotRow` was probably **off** when the node was made. Check Class Defaults.
- **`GetNextFreeSlotName() -> SlotName: String`: correct (re-pasted 2026-12-13 after one fix).** Locals `Used` (array of String) and `Candidate` (String). **For Each** over `Headers` adds every `slotName` to `Used`; Completed runs **For Loop with Break** from 1 to `Length(Headers) + 1`; body: `Candidate` = `Concat("Slot ", IntToString(Index))`, then **Branch** on `Array_Contains(Used, Candidate)`: true (taken) is unconnected on purpose, so the loop goes on; false returns `Candidate`; the loop's Completed returns `Concat("Slot ", IntToString(Length(Headers) + 1))` (a safety return that cannot be reached, because one of 1 to Length+1 is always free). **Fault found and fixed:** the first paste declared `Slot N` as an **input** parameter, with no output, no Return node and unconnected exits.
- **`Event Construct`: correct (re-pasted 2026-12-15 with the title added).** Chain: `Txt_Title.SetText(LocalUIManager.resolveText("UI.SlotSelection.Title"))` (the designer chose the inline route, no `ResolveKey` on this widget), then `RefreshSlots`, then starts the confirm-answer listener (`Listen for Gameplay Messages`, channel `UI.Confirm.Answered`, ExactMatch). The listener graph was traced again and is unchanged: `requestId == DeleteRequestId AND buttonIndex == 0 AND NOT timedOut` into `deleteSlot(PendingDeleteSlot)`, then `RefreshSlots`, then `PendingDeleteSlot` = empty; the `deleteSlot` result stays unused (deferred). **Noted, not a fault:** the title call has **no Is Valid check** on the `LocalUIManager` (the Back click has one); an invalid manager would log an Accessed None error and leave the title empty. **Not recorded:** compile result, run-time test.
- **`Btn_NewGame` click: correct, refusal not handled yet (pasted 2026-12-13).** The event is the CommonUI button's **`OnButtonBaseClicked`** (`CommonButtonBaseClicked`). Chain: `GetNextFreeSlotName`, `GameFlowSubsystem.selectSaveSlot(SlotName)` (no return pin), `LocalUIManager.openScreen(screenTag = UI.Screen.NewGameSetup, subjectId = empty)`. `openScreen` returns a bool and an out `refusalReason`; **both are unused**, so a refused open gives no feedback. **To add:** Branch on the bool; false: `showRefusal(refusalReason)` if that call is on `LocalUIManager` (not yet seen in a graph). *(2026-12-17: this button is to be REMOVED from the slot screen, D-131 (b); NOT DONE. D-122 `GetNextFreeSlotName` is superseded by the C++ `findFreeSlotName`.)*
- **`Btn_Continue` click: correct; failure handling DEFERRED by the designer (pasted 2026-12-13).** `OnButtonBaseClicked`; `Get (a copy)` of `Headers[SelectedIndex]`, `Break S_SaveSlotHeader`, `GameFlowSubsystem.continueGame(slotName)`. No `Valid` guard, which is acceptable because `UpdateButtons` enables Continue only when `Valid` is true and the slot is readable. The result is broken out with **`Break S_GameFlowResult`** (pins **`success`** bool and **`failReasonTag`** gameplay tag) but both pins are **unconnected**. The designer decided (2026-12-13) to **leave failure handling for later** ("basically a print string"). **When added:** branch on `success`; false: `LocalUIManager.showRefusal(failReasonTag)` (**confirmed to exist** in `LocalUIManager.h`, signature `showRefusal(FGameplayTag reasonTag)`).
- **`Btn_DeleteSlot` click and answer listener: built, typo fixed and re-pasted correct (2026-12-15).** Variables `DeleteRequestId` (int, 0) and `PendingDeleteSlot` (String). **Click** (`OnButtonBaseClicked`): `Headers[SelectedIndex].slotName` into `PendingDeleteSlot`; `DeleteRequestId` = `DeleteRequestId` + 1; **Broadcast Message** (`GameplayMessageSubsystem.K2_BroadcastMessage`, reached with a plain Get Subsystem node) on channel `UI.Request.ShowConfirm` with `Make S_UIShowConfirmMessage`: `requestId` = `DeleteRequestId`, `messageKey` = `UI.SlotSelection.DeleteConfirm`, `buttonKeys` = Make Array [`UI.SlotSelection.DeleteYes`, `UI.SlotSelection.DeleteNo`], `timeoutSeconds` = 0, `defaultButtonIndex` = 1 (No is the safe default). **Fault found and fixed (2026-12-15):** the second button key had no `UI.` prefix; the re-paste shows `UI.SlotSelection.DeleteNo`. Re-paste values: `requestId` = `DeleteRequestId`, `messageKey` = `UI.SlotSelection.DeleteConfirm`, `timeoutSeconds` = 0, `defaultButtonIndex` = 1. **Listener** (event graph, after `RefreshSlots` in `Construct`): `Listen for Gameplay Messages` (`AsyncAction_ListenForGameplayMessage`), channel `UI.Confirm.Answered`, payload `S_UIConfirmAnsweredMessage`, ExactMatch; on message: `Break`; Branch on `requestId == DeleteRequestId AND buttonIndex == 0 AND NOT timedOut`; true: `GameFlowSubsystem.deleteSlot(PendingDeleteSlot)`, then `RefreshSlots`, then `PendingDeleteSlot` = empty. **Verified:** both Blueprint nodes exist in this engine version; the same `GameplayMessageSubsystem` as the C++ router is used (`GetGameInstance()->GetSubsystem`). **Deferred:** `deleteSlot` returns `S_GameFlowResult` (unused, same treatment as Continue). **Not done:** a Cancel of the listener when the widget is destroyed (optional; the delegate dies with the widget).
- **`Btn_Back` click: correct (pasted and traced 2026-12-15).** Event `OnButtonBaseClicked` bound to `Btn_Back` in the Event Graph. Chain: **Is Valid** on the `LocalUIManager` from a plain **Get Subsystem** node (through a reroute); **Is Valid:** `LocalUIManager.closeScreen(screenTag = UI.Screen.SlotSelection)`. **Is Not Valid** is left empty on purpose; `closeScreen`'s `then` is empty. No fault. `closeScreen` is now **seen in a graph** (pin `screenTag`). **Not recorded:** compile result, run-time test (does the button close the screen, and does Escape or B also close it through `backCloses`).
- **`GetDesiredFocusTarget`: correct (pasted and traced 2026-12-15).** Override of `CommonActivatableWidget.BP_GetDesiredFocusTarget` (shown in the editor as Get Desired Focus Target; returns a Widget). Chain: **Branch 1** on `Array_IsValidIndex(Row, SelectedIndex)` (false when `SelectedIndex` is -1). **True:** Return `Row[SelectedIndex]` (**Get (a copy)**). **False:** **Branch 2** on `Array_IsValidIndex(Row, 0)`. **True:** Return `Row[0]`. **False:** Return `Btn_NewGame`. Three Return nodes, no open exec pin, no fault found. The `WB_SlotRow` and `WB_PrimaryButton` outputs plug into the Widget return pin because both are Widgets. **Not recorded:** compile result, and whether focus really lands on the first row when the screen opens (`Row` is filled in `Construct`, before the focus request; check in the gamepad run-time test).

#### 12.2.3 NOT DONE YET for the slot screen (keep this list current)

- [ ] **Text keys are NOT added to `ST_UI`** (designer, 2026-12-13): `UI.SlotList.Unreadable`, `Difficulty.Normal`, `Difficulty.Hard`, `Difficulty.Survival`, `Difficulty.Peaceful`. Until then an unreadable row and every difficulty label show `[key]` (the `ResolveKey` fallback). Also not added: `UI.SlotSelection.Title / Continue / NewGame / DeleteSlot / DeleteConfirm / DeleteYes / DeleteNo` (Appendix C).
- [ ] **Part A shell, partly confirmed (2026-12-15):** the designer sent the hub page `umg/W_SlotSelection.html` (file dated 2026-12-05) as the hierarchy: `Ov_Root` > `Img_Background`, `SB_Panel` (width 560) > `VB_Panel` > `Txt_Title`, `VB_Slots`, `HB_Actions` (`Btn_Continue`, `Btn_NewGame`, `Btn_DeleteSlot`), `Btn_Back`. Every widget name the graphs use (`VB_Slots`, `Btn_Continue`, `Btn_NewGame`, `Btn_DeleteSlot`) is in it. **Confirmed by the designer (2026-12-15):** the live Designer has the same hierarchy, details and properties as the hub page, and `Btn_Back` is a `WB_PrimaryButton` (D-39; the hub text says `WB_BackPrompt`, which is not built). The parent is `ScreenBaseWidget` (designer's word; consistent with the pasted `GetDesiredFocusTarget` override, whose parent is `CommonActivatableWidget`). **`Btn_Back` click handler built and correct** (12.2.2.1). **Still not confirmed:** the Class Defaults values (`screenTag` = `UI.Screen.SlotSelection`, `inputMode` Menu, `backCloses` on, `closeAction` none). **Ask the designer.**
- [ ] The three button `TextKey` values (`Btn_Continue`, `Btn_NewGame`, `Btn_DeleteSlot`) are **not confirmed**.
- [ ] **DEFERRED by the designer (2026-12-15), to be done when all six widgets are built. NOT DONE yet:**
  1. **Class Defaults of `W_SlotSelection`:** `screenTag` = `UI.Screen.SlotSelection`, `inputMode` = Menu, `backCloses` = on, `closeAction` = none. **Values not seen.** Until `screenTag` is set the screen cannot be matched to its registry row.
  2. **Registry row** `UI.Screen.SlotSelection` (layer Menu, widget class `W_SlotSelection`) in `DA_UIScreenRegistry`. Without it `openScreen` logs `not in DA_UIScreenRegistry` and nothing opens (same rule as D-67).
  3. **Text keys in `ST_UI`:** `UI.SlotSelection.Title / Continue / NewGame / DeleteSlot / DeleteConfirm / DeleteYes / DeleteNo`, `UI.SlotList.Unreadable`, `Difficulty.Normal / Hard / Survival / Peaceful` (see the item at the top of this list).
  4. **Button `TextKey` values** (instance variable of `WB_PrimaryButton`, typed in the Designer's Details): `Btn_Continue` = `UI.SlotSelection.Continue`, `Btn_NewGame` = `UI.SlotSelection.NewGame`, `Btn_DeleteSlot` = `UI.SlotSelection.DeleteSlot`, `Btn_Back` = `UI.Settings.Back` or a slot-screen key (**ask, not decided**). **Current values not seen.**
  5. **`Txt_Title` text: graph DONE (2026-12-15), key NOT added.** `Construct` sets it with `resolveText("UI.SlotSelection.Title")` (12.2.2.1). Until `UI.SlotSelection.Title` is in `ST_UI` the title shows whatever `resolveText` returns for a missing key (**behaviour not seen**).
- [ ] `WB_SlotRow` **Selectable** (Class Defaults) is **probably off** (the `Create Widget` pin default is False, 12.2.2.1); `Set Is Selected` does nothing until it is on. **Not confirmed.**
- [x] `OnRowPicked` fault (second loop) **fixed and re-pasted correct** (2026-12-13).
- [x] `UpdateButtons` **fixed and re-pasted correct** (Delete = `hasFiles`), 2026-12-13.
- [x] `GetNextFreeSlotName` **fixed and re-pasted correct** (output `SlotName`, two Return nodes), 2026-12-13.
- [x] **Delete typo fixed** (`UI.SlotSelection.DeleteNo`), re-pasted correct 2026-12-15.
- [x] `GetDesiredFocusTarget` **built and re-pasted correct** (2026-12-15), see 12.2.2.1.
- [ ] **Delete handler is built but untested**; it needs the three text keys (`UI.SlotSelection.DeleteConfirm / DeleteYes / DeleteNo`, **not added**) to show readable text. **DEFERRED (designer):** the failed `continueGame` and `deleteSlot` results (`success` / `failReasonTag`). **Not handled, assumed deferred the same way (ask):** the refused `openScreen` in the New Game click. `UI.Screen.NewGameSetup` has no screen yet.
- [ ] `SaveSubsystem.listSlotHeaders` and `GameFlowSubsystem.selectSaveSlot` are **confirmed** by the pasted graphs. Still **not seen in a graph:** `continueGame`, `deleteSlot`, `showRefusal`.
- [ ] `W_Confirm` is the designer's name for the confirm overlay; **not checked** that it is the `UConfirmOverlayWidget` child of Step 13.7, nor how the answer (`requestId`, button index) is read.
- [ ] A slot that cannot be loaded (**ST-08**: try again, delete, or new game in this slot) is **not built**.
- [ ] Relative time ("12 min ago") is not done; `savedAtUtc` shows in **UTC** (D-125).
- [ ] A header with an empty `difficultyTag` would show `[None]` (only a hand-edited save).
- [ ] `ResolveKey` is copied, not shared (D-124).
- [ ] Registry row `UI.Screen.SlotSelection` (Menu layer) is **not added** (same rule as the Options screen, D-67). Compile result, warnings and run-time test are **not recorded**.
- [ ] The **hub page** `W_SlotSelection` still shows the old rules (a "SLOT 3, New, not saved" placeholder row, New Game only on an empty slot, delete that names the slot). **Not updated.** The Step 12.2 bullet in this guide **is** rewritten (v3.8.1). Doc B06 3.4 and S1-F06 may still need an amendment.

#### 12.2.4 `W_NewGameSetup`, plan and C++ (2026-12-15; the C++ compiles, the Blueprint is not built)

**Designer decisions (2026-12-15), D-126:** (1) the player limit is **fixed at 8** and the player cannot change it: **`Opt_PlayerLimit` is removed** from the screen (the hub page still shows it, **not updated**); (2) **the screen's logic is C++**, the Blueprint only feeds values to one function; (3) the class is a **child of `UScreenBaseWidget`**, not a change to the base class every screen shares.

**Facts verified in `TheAwaken.zip` (2026-12-15):** `FS_NewGameSettings` = `difficulty` (`E_Difficulty`: Normal, Hard, Survival, Peaceful) and `peacefulOptions` (`FS_PeacefulOptions`: `hunger`, `thirst`, `tiredness`, `illness`, all true by default). `GameFlowSubsystem::startNewGame(slotName, settings)` refuses a slot with files (`SlotNotEmpty`). `SessionSubsystem::createServer(requested, passwordText, clearSavedPassword)` returns at once; the room is created later and `onServerCreated` (dynamic multicast, one `FS_SessionResult`) fires. **`createServer` overwrites `maxPlayers` with `UAwakenSessionSettings::maxPlayers`** (default 8, ClampMin 2), so the screen sends none. `startServer(isNewWorld, newGameSettings)` runs from the lobby and needs the choices. **No C++ opens the lobby screen**; `T_UI_Screen_ServerLobby` exists. `FS_SessionSettings.visibility` is `E_SessionVisibility` (Open, Locked, Hidden).

**New C++ (GUIDE CHOICE, PROPOSED; names are mine, not from the project):**
- `UNewGameSetupWidget` (`Public/UIHUDSettingsFramework/NewGameSetupWidget.h`, `Private/.../NewGameSetupWidget.cpp`), `UCLASS(Abstract)`, parent `UScreenBaseWidget`. `BindWidgetOptional` on `VB_Coop`, `VB_Peaceful` (type `UWidget`) and `Et_Password` (`UEditableText`); the Designer names must match and **Is Variable** must be on.
- `applyChoices(modeIndex, difficultyIndex)`: `VB_Coop` visible only for Co-op, `VB_Peaceful` only for Peaceful.
- `startFromSetup(modeIndex, difficultyIndex, visibilityIndex, hunger, thirst, tiredness, illness) -> bool`. Offline (mode index not 1): `startNewGame(getSelectedSlotName(), settings)`. Co-op: `setPendingNewGameSettings`, bind `onServerCreated`, `createServer(requested, password, false)`, clear `Et_Password`; on success open `UI.Screen.ServerLobby`. A refusal goes to `showRefusal` (so the refusal is shown here without any Blueprint wiring, unlike the slot screen, where it is deferred). The meters count only for Peaceful; other difficulties keep the defaults (all on). A second press while a `createServer` runs is ignored.
- `getModeLabels()`, `getDifficultyLabels()`, `getVisibilityLabels()` (pure, `TArray<FText>`, through `resolveText`).
- **Patch to `GameFlowSubsystem.h`** (`GameFlowSubsystem_PendingSettings.patch`): `setPendingNewGameSettings`, `getPendingNewGameSettings` (inline) and the member `pendingNewGameSettings`. No `.cpp` change. **This edits a file verified against Doc B06; the designer approved it by agreeing to hand the choices to the lobby (not recorded as a separate approval).**
- **Lists must keep this order:** Mode: Offline, Co-op. Difficulty: Normal, Hard, Survival, Peaceful. Visibility: Open, Locked, Hidden. The index is the value.
- **New text keys, PROPOSED, NOT ADDED to `ST_UI`:** `UI.NewGame.Mode.Offline`, `UI.NewGame.Mode.Coop`, `UI.NewGame.Visibility.Open / Locked / Hidden`. Difficulty reuses `Difficulty.Normal / Hard / Survival / Peaceful` (also not added).
- **Compile history (2026-12-15):** first build: one error, the `GameFlowSubsystem.h` patch was not yet applied. Second build: a UHT error on the `.generated.h` include order in `NewGameSetupWidget.h` (the file on disk had changed; the delivered file was correct). Third build: **the designer reports it worked** (the log was not sent). **UNVERIFIED:** `clearSavedPassword = false` is a guess for a new world (check Doc B20 Step 8). What a Menu-layer `openScreen` does to the screen below (this one stays open under the lobby) is **not checked**.

**Blueprint wiring left (reparent `W_NewGameSetup` to `UNewGameSetupWidget` first; Class Defaults as for the slot screen):**
1. **Construct:** `applyChoices(Opt_Mode.GetSelectedIndex, Opt_Difficulty.GetSelectedIndex)`.
2. **`Opt_Mode` and `Opt_Difficulty` `OnOptionChanged`** (bound in the Designer): each calls `applyChoices` with both rows' `GetSelectedIndex`.
3. **`Btn_Start` `OnButtonBaseClicked`:** `startFromSetup` with the three `GetSelectedIndex` values and the four meter checkbox states.
4. **`Btn_Back` `OnButtonBaseClicked`:** `requestClose()` (or `closeScreen` as on the slot screen).
5. **`GetDesiredFocusTarget`** (as on the slot screen; target to decide, probably `Opt_Mode`).
6. **Row texts:** `W_OptionCycle` has **no function to set its choices after it is placed** (it fills them in `PreConstruct` from `OptionsArray`). Either type the texts in Details (not localised), or add `SetOptions(Options, DefaultIndex)` to `W_OptionCycle` and call it three times from Construct with the C++ getters. **Not decided.**

**Designer's Designer state (screenshot, 2026-12-15, hierarchy as seen):** `[Overlay]` > `Img_Background`, `SB_Panel` > `VB_Panel` > `Txt_Title`, `SC_Options` > `VB_Options` > { `Opt_Mode`, `Opt_Difficulty`, `VB_Peaceful` (**no children yet**), `VB_Coop` > { `Opt_Visibility`, `SB_PasswordRow` > `HB_Password` > `Txt_PasswordLabel`; `SB_PasswordField` > `Et_Password` } }, then `HB_Actions` > `Btn_Start`, `Btn_Back`. The names are shown in bold (Is Variable on). `Et_Password`'s widget type is **not confirmed** (the icon looks like `EditableText`, the type the C++ binds). `Opt_Mode` shows `Options Array` = 0 elements, `Default Selected Index` = 0, `In Text` empty, `Option Type` = Overall.

**Meters (designer, 2026-12-15):** the four meters are **`W_OptionToggle` rows** (a switch with a checkbox, not `W_OptionCycle`), placed inside `VB_Peaceful`. **GUIDE CHOICE (PROPOSED):** names `Opt_Hunger`, `Opt_Thirst`, `Opt_Tiredness`, `Opt_Illness`. `startFromSetup` keeps its four **bool** parameters; each row's `GetIsChecked` feeds one (no C++ change, no compare nodes). The `W_OptionCycle` meter idea and the int-index change of `startFromSetup` are **withdrawn**.

**`W_OptionToggle` AS BUILT so far (`Content/UI/00OptionROws/W_OptionToggle`; graphs pasted and traced 2026-12-15):** Designer: `Size Box` > `Vertical Box` > `Horizontal Box` > { `TXT_Label`, `TXT_State` (both `CommonTextBlock`), `Chk_Toggle` (UMG `CheckBox`) }, plus an `Image`. Variables, all **Instance Editable** (designer): `In Text`, `OnText`, `OffText`. **`UpdateState(IsOn)`** (function; the saved name has a **trailing space**, `UpdateState `, harmless, left as is): `TXT_State.SetText(Select(IsOn; True = OnText, False = OffText))`; traced correct. **`PreConstruct`:** `TXT_Label.SetText(In Text)`, then `UpdateState(Chk_Toggle.IsChecked)`; traced correct. **`Chk_Toggle.OnCheckStateChanged`:** `UpdateState(bIsChecked)`; traced correct. **`GetIsChecked`** (pasted and traced 2026-12-15): Pure, `Chk_Toggle.IsChecked` returns to the one Boolean output, which is still named **`NewParam`** (default name; works, shows as "New Param" on call nodes; not renamed, per the designer's rule). **Default state (designer, 2026-12-15): the toggles start OFF** (`Chk_Toggle` `Is Checked` left off). In the C++ (`S_DifficultyFramework.h`, Doc B13 3.4) **true means the meter is ACTIVE**, so with all four rows off a new Peaceful game starts with **all four meters switched off** (the struct defaults are all true, but `startFromSetup` always passes the four row values for Peaceful). **NOT DONE:** the **switch look** (the designer wants an ON/OFF slider switch, not a tick box: done later through the checkbox's Style brushes, **after the README rule on colors and materials is lifted**); the texts of `In Text`, `OnText`, `OffText` (String Table entries, option (c), deferred); the four rows placed in `VB_Peaceful`.

**Row texts, DECIDED (designer, 2026-12-15), option (c):** the texts of every `W_OptionCycle` row (`Options Array` and `In Text`) are set **in Details by picking a String Table entry** from `ST_UI`; **no `SetOptions` function**, no Blueprint. This is **deferred until all six widgets are built** (it needs the `ST_UI` keys). The order of each list is then the **designer's responsibility** (it is the value, see the lists above). The C++ getters `getModeLabels`, `getDifficultyLabels`, `getVisibilityLabels` stay in the class **unused** for now.

**`W_NewGameSetup` Blueprint wiring, AS BUILT (pasted and traced 2026-12-16):** `Event Construct` calls `applyChoices(Opt_Mode.GetSelectedIndex, Opt_Difficulty.GetSelectedIndex)`. `Opt_Mode` `OnOptionChanged` calls `applyChoices(NewParam, Opt_Difficulty.GetSelectedIndex)`; `Opt_Difficulty` `OnOptionChanged` calls `applyChoices(Opt_Mode.GetSelectedIndex, NewParam)` (the changed row's own `NewParam` is used, not its `GetSelectedIndex`, GUIDE CHOICE). `Btn_Start` `OnButtonBaseClicked` calls `startFromSetup` with the three `GetSelectedIndex` values (`Opt_Mode`, `Opt_Difficulty`, `Opt_Visibility`) and `GetIsChecked` of `Opt_Hunger`, `Opt_Thirst`, `Opt_Tiredness`, `Opt_Illness` into `hunger`, `thirst`, `tiredness`, `illness`; the return value is not used. `Btn_Back` `OnButtonBaseClicked` calls `requestClose`. `BP_GetDesiredFocusTarget` returns `Opt_Mode` (**unverified at run time**: whether focus on a `W_OptionCycle` reaches its combo box; fallback `Btn_Start`). All calls are pure and every exec chain is connected. Compile result of the Blueprint **not yet seen**.

**`W_OptionCycle.GetSelectedIndex` (designer, 2026-12-16):** found **not Pure** although Step 13.18.2 lists it as pure (that line was read from a screenshot). The designer made it Pure; the **search for other callers** (Find References, exec chains that ran through the call) is **open**. 

#### 12.2.5 NOT DONE YET for the New Game screen

- [x] `Opt_PlayerLimit` removed from the Designer (seen in the hierarchy, 2026-12-15).
- [ ] Update the hub page `W_NewGameSetup` (it still shows the player limit row).
- [x] C++ files and the `GameFlowSubsystem.h` patch added; **compiles** (designer, 2026-12-15).
- [x] `W_NewGameSetup` reparented to `UNewGameSetupWidget` (designer, 2026-12-15).
- [ ] Confirm the Designer names (`VB_Coop`, `VB_Peaceful`, `Et_Password`, `Btn_Start`, `Btn_Back`) and that **Is Variable** is on.
- [x] `GetIsChecked` built and the four `W_OptionToggle` rows placed (`Opt_Hunger`, `Opt_Thirst`, `Opt_Tiredness`, `Opt_Illness` exist and are used by the Start click; traced 2026-12-16).
- [ ] **TO DO LATER (designer):** the switch look of `W_OptionToggle` (ON/OFF slider through the checkbox Style), when styling starts.
- [ ] **TO DO LATER, when all six widgets are built (designer):** fill the `Options Array` and `In Text` of `Opt_Mode`, `Opt_Difficulty`, `Opt_Visibility`, and the `In Text`, `OnText`, `OffText` of the four `W_OptionToggle` rows, with **String Table entries** from `ST_UI` (option (c)); keep each list in the order the C++ expects; add the keys (`UI.NewGame.Mode.*`, `UI.NewGame.Visibility.*`, `Difficulty.*`, On/Off, the row labels).
- [x] The five Blueprint items built and traced correct (2026-12-16; row texts: option (c), deferred).
- [x] `W_NewGameSetup` compiled and saved (designer's editor log, 2026-12-16: several compiles, no Blueprint error or warning logged; the `BindWidgetOptional` names are optional, so a silent non-bind is only excluded by the run-time test).
- [x] Callers of `W_OptionCycle.GetSelectedIndex` (now Pure) searched (designer, 2026-12-16): no other caller found; note added to 13.18.2.
- [ ] Class Defaults, registry row `UI.Screen.NewGameSetup`, `ST_UI` keys, button `TextKey` values: **deferred with the other screens** (designer).
- [ ] Run-time test: offline start, co-op create then lobby open, double press, wrong or missing slot.

#### 12.2.6 `W_JoinAndHost` and `WB_ServerRow`: plan and C++ (2026-12-16, decision D-128)

**Verified in `TheAwaken.zip` and the B16 guide:** `findOpenSessions` takes a C++ callback only; `joinSession(room, password)` and `joinByLink(link)` return `FS_SessionResult` at once and the answer comes later; a refusal raises `Session.PeerJoinRejected` and `LocalUIManager` already opens `UI.Screen.JoinFailed`; the version courtesy check of `joinSession` raises that refusal itself and also returns it, so the screen does not show it twice. When the host allows the guest, `SessionSubsystem::onVerdictReceived` itself calls `showLoading(Loading.Reason.JoinSession)` and `ClientTravel`: **the loading cover (B16) is the world-transition cover and is called by C++, so `W_JoinAndHost` does not use it.** If the host is still in the lobby (`NotAccepting`), the guest **stays in the room and waits** for the start signal (`waitingForStart`); no screen is opened for that yet.

**New C++ (GUIDE CHOICE, PROPOSED; compiles not yet confirmed; **first build 2026-12-16 failed:** `UCommonButtonBase::OnButtonBaseClicked` is **protected** in 5.8, so C++ cannot bind the button clicks; fixed by moving the clicks to Blueprint; `UCommonButtonBase::OnClicked()` is public (native event, `AddUObject`) but is not used):** `UServerRowWidget` (child of `UCommonButtonBase`; `setRoom(room, index)`, delegate `onPicked(rowIndex)`, `notifyPicked()`, and the event **`onRoomSet(hostName, playerCount, hasPassword)`** that the row Blueprint implements; **no `BindWidget`**: the row's three widgets stay ordinary Blueprint variables, designer's choice 2026-12-16) and `UJoinAndHostWidget` (child of `UScreenBaseWidget`; property `rowClass`; `refreshServers()`, `getFirstRow()`; **no `BindWidget`** (designer, 2026-12-16: the Designer widgets must appear as Blueprint variables, which the documentation requires): `Event Construct` calls **`registerWidgets(VB_Servers, Et_InviteLink, Ov_Password, Et_Password, Btn_JoinServer, Btn_JoinLink)`** once, and the C++ keeps the references under other names; the four click functions `joinSelected`, `joinFromLink`, `confirmPassword`, `cancelPassword` are BlueprintCallable and **called from four small Blueprint click events**; `UServerRowWidget` has `notifyPicked()`, called from the row's `BP On Clicked` override). Files: `ServerRowWidget.h/.cpp`, `JoinAndHostWidget.h/.cpp`. Behaviour: the list is read when the screen is activated; a row click selects it; `Btn_JoinServer` joins, or opens `Ov_Password` first when the room has a password; `Btn_JoinLink` joins by the pasted link; while a join runs, the join buttons and the link field are disabled until the screen is activated again. **Designer answers (2026-12-16):** the editor matches the hub design; pick a row, then press Join; the password prompt is the inline overlay; after an accepted join the guest stays on this screen showing the joining state and the guest destination is decided in the `W_ServerLobby` step.

**AS BUILT (pasted and traced 2026-12-16):** `W_JoinAndHost` `Event Construct` calls `registerWidgets` with the six widgets; all six pins connected to the matching variables, types compatible. **`WB_ServerRow` AS BUILT (pasted and traced 2026-12-16):** `BP On Clicked` override calls `notifyPicked`: correct. `On Room Set`: `Txt_HostName.SetText(hostName)` and `Txt_PlayerCount.SetText(playerCount)` correct. **Lock visibility fixed (re-pasted and traced 2026-12-16):** one `Set Visibility` on `Img_Lock`, fed by a `Select` on `hasPassword` (False = Collapsed, True = HitTestInvisible). Earlier fault (Select not connected) is resolved. Class Defaults `Selectable` / `Interactable When Selected` reported done by the designer. **Superseded text of the earlier fault:** the lock visibility. The graph sets `Img_Lock.Visibility` to Collapsed and then to HitTestInvisible in a row, and the two nodes only feed their `Output_Get` pins into a `Select` whose result is **not connected**, so the lock is **always visible**. Fix: one `Set Visibility` on `Img_Lock` fed by the `Select` on `hasPassword` (False = Collapsed, True = HitTestInvisible typed on the Select pins). Class Defaults `Selectable` / `Interactable When Selected` still **not confirmed**. **`W_JoinAndHost` Blueprint AS BUILT (pasted and traced 2026-12-16):** five `OnButtonBaseClicked` component events, each wired to its own function: `Btn_JoinServer` calls `joinSelected`, `Btn_JoinLink` calls `joinFromLink`, `Btn_PasswordOk` calls `confirmPassword`, `Btn_PasswordCancel` calls `cancelPassword`, `Btn_Back` calls `requestClose`. `BP_GetDesiredFocusTarget` override: `IsValid(getFirstRow)`; Is Valid returns `getFirstRow`, Is Not Valid returns `Btn_JoinLink`. All correct. Note: the Designer event is named `On Button Base Clicked` (a component-bound event), not `On Clicked`; the earlier wording in this section is corrected by this note. **Superseded NOT DONE items below that are now done:** reparent, Is Variable, the six events. Still NOT DONE: reparent `W_JoinAndHost` to `UJoinAndHostWidget` and `WB_ServerRow` to `UServerRowWidget`; Is Variable on the bound names; Blueprint: `Btn_JoinServer` click calls `joinSelected`, `Btn_JoinLink` click calls `joinFromLink`, `Btn_PasswordOk` click calls `confirmPassword`, `Btn_PasswordCancel` click calls `cancelPassword`, the `WB_ServerRow` override **`BP On Clicked`** (as in `WB_SlotRow`) calls `notifyPicked`, `Btn_Back` click calls `requestClose`, `GetDesiredFocusTarget` returns `getFirstRow` (else `Btn_JoinLink`); Class Defaults `rowClass` and the other screen defaults (deferred); `ST_UI` keys and `TextKey` values (deferred); the static labels `Txt_Title`, `Txt_InviteLabel`, `Txt_PasswordTitle` (String Table in Details, no `ResolveKey`; **no text key is resolved at run time on this screen**: host name is data, the count is numbers; one method for all static titles to be chosen in the text pass, because `W_SlotSelection` sets its title with `resolveText` in `Construct`); the "joining" text (there is no status text widget in the hub design); a way to leave while waiting for the host's start (`Back` while `isJoining`), to settle in the `W_ServerLobby` step; the wait for the start signal needs a guest screen (same step); run-time test.

#### 12.2.7 `W_JoinFailed`: plan and C++ (2026-12-16, decision D-129)

**Hub page:** `W_JoinFailed` (ScreenBaseWidget, C++ based): `Ov_Root` > `Img_Background`, `SB_Panel` (width 480) > `Bdr_Panel` > `VB_Panel` > { `Txt_Title`, `Txt_Reason`, `Btn_Dismiss` (WB_PrimaryButton) }. No Blueprint page in the hub: no logic written yet.

**Gap found in the C++ (verified in `LocalUIManager.cpp`):** `handlePeerJoinRejected` opens `UI.Screen.JoinFailed` but drops `message.failReasonTag`, so the screen cannot know why the join failed. **GUIDE CHOICE (PROPOSED), D-129:** `ULocalUIManager` keeps the reason (`lastJoinFailReason`, public getter `getLastJoinFailReason()`), and a small `UJoinFailedWidget : UScreenBaseWidget` (no `BindWidget`) reads it in `NativeOnActivated`, turns it into text with `ULocalizationBlueprintLibrary::getLocalizedReason` (`DT_ReasonText`), and raises `BlueprintImplementableEvent onReasonKnown(FText reasonText)`. The Blueprint child sets `Txt_Reason` and wires `Btn_Dismiss` to `requestClose`. Files: `JoinFailed_Cpp.zip` and `JoinFailed_LocalUIManager_Edits.txt` (three small edits to an existing file).

**NOT DONE:** copy the two new files, make the three `LocalUIManager` edits, build; reparent `W_JoinFailed` to `UJoinFailedWidget`; Blueprint: `On Reason Known` sets `Txt_Reason`, `Btn_Dismiss` click calls `requestClose`, `GetDesiredFocusTarget` returns `Btn_Dismiss`; `Txt_Title` text via String Table (deferred); Class Defaults (`screenTag` = `UI.Screen.JoinFailed`) and registry row deferred.

**Build note (2026-12-17):** the designer reports that the C++ compiled and built successfully. This covers `UJoinFailedWidget` with the three `LocalUIManager` edits (12.2.7), and `UPlayerRowWidget`, `UServerLobbyWidget` and the updated `UJoinAndHostWidget` (12.2.8). The "build" items listed as NOT DONE are now done; the Blueprint items are still NOT DONE.

**AS BUILT (2026-12-17, pasted and traced):** `W_JoinFailed` is reparented to `JoinFailedWidget` and the designer did steps 1 to 8, including compile. `Event On Reason Known` calls `SetText` on `Txt_Reason` with `reasonText`; `Btn_Dismiss` `On Button Base Clicked` calls `requestClose`; `BP_GetDesiredFocusTarget` returns `Btn_Dismiss`. All correct. This supersedes the Blueprint items listed as NOT DONE above. **Still NOT DONE:** `Txt_Title` text and the `Btn_Dismiss` `TextKey`, `DT_ReasonText` rows for the join refusal tags, Class Defaults, registry row, run-time test.

**DEFERRED until all widgets are finished (designer, 2026-12-17). `W_JoinFailed` text setup, NOT DONE** (the two `UI.` key names are GUIDE CHOICE, PROPOSED):

1. In `ST_UI`, add `UI.JoinFailed.Title` ("Could not join") and `UI.JoinFailed.Dismiss` ("OK").
2. On `Txt_Title`, open the dropdown beside Text and pick `ST_UI` and the title key.
3. On `Btn_Dismiss`, set `TextKey` to `UI.JoinFailed.Dismiss`.
4. In `DT_ReasonText`, add one row for each `Session.JoinFailReason.*` tag: `OwnershipUnverified`, `VersionMismatch`, `Timeout`, `SessionFull`, `WrongPassword`, `Banned`, `NotFriend`, `NotAccepting`. Give each a key such as `Reason.Session.WrongPassword`, and add that key with its wording to `ST_Reasons`.

#### 12.2.8 `W_ServerLobby` and `W_PlayerRow`: plan and C++ (2026-12-17, decision D-130)

**Hub page:** `W_ServerLobby` (ScreenBaseWidget, C++ based): `Ov_Root` > `Img_Background`, `SB_Panel` > `VB_Panel` > { `Txt_Title`, `SC_Players` (CommonHierarchicalScrollBox) > `VB_Players`, `HB_Invite` > { `Btn_Invite`, `Txt_InviteLink` }, `Txt_SaveNote`, `HB_Actions` > { `Btn_StartServer`, `Btn_Back` (WB_BackPrompt) } }. Row `W_PlayerRow` (Common User Widget; the hub also has a twin `WB_PlayerRow`, a plain User Widget): `SB_Root` > `HB_Row` > { `Txt_PlayerName`, `Btn_Remove`, `Btn_Ban` }. No Blueprint page for either in the hub.

**Facts verified in `TheAwaken.zip` (2026-12-17):** in the Lobby phase the host's player list is the transport room (`getConnectedPlayers` returns `getRoomMembers`); **joins and leaves in the lobby raise no message** (`onRoomMemberJoined` and `onRoomMemberLeft` only call `refreshRoom`; `Session.PlayerJoined` is raised only in the world), so the list must be read again by polling. `removePlayer` and `banPlayer` take an identity id and work in the lobby (`removeInternal` calls `kickFromRoom`). `startServer(isNewWorld, settings)` needs role Host and phase Lobby, sets phase Starting; `onReadyForGameplay` then signals the guests. `leaveSession()` for the host calls `endSession(HostQuit)`; for a guest in the Lobby phase it calls `abandonGuestJoin`. `endSession` refuses while the phase is Starting. `getInviteLink()` returns the link. The only caller of `createServer` in the UI is `W_NewGameSetup`, which opens the lobby, so the lobby today starts a **new world** only (`startServer(true, getPendingNewGameSettings())`). A guest accepted while the host is still in the Lobby phase waits in the room (`isWaitingForStart`); no screen existed for that.

**New C++ (GUIDE CHOICE, PROPOSED, D-130; compile not yet confirmed):** `UPlayerRowWidget : UCommonUserWidget` (`setPlayer`, `BlueprintImplementableEvent onPlayerSet(displayName, canModerate)`, `requestRemove`, `requestBan`, two delegates carrying the identity id); `UServerLobbyWidget : UScreenBaseWidget` (`rowClass`, `registerWidgets(playersList, inviteLinkText, invitePanel, startButton)`, `copyInvite`, `startServer`, `leaveLobby`, `getFirstRow`, `isHostView`; it re-reads the room twice a second with a core ticker and closes itself when the lobby is over; Back is overridden so Back ends the room instead of only hiding the screen; the host's own row has no Remove and no Ban); and a change to `UJoinAndHostWidget` (after an accepted join it watches `isWaitingForStart` and opens `UI.Screen.ServerLobby` for the guest). One screen serves both people: a guest sees no Invite and no Start Server. The widgets are not bound by C++ (the designer needs them visible in the Blueprint). Files: `ServerLobby_Cpp.zip` (replaces `JoinAndHostWidget.h/.cpp`).

**Open (not verified, not invented):** where the "15 minutes" of `UI.Coop.SaveNote` comes from (no C++ data value found), so `Txt_SaveNote` is set in Details for now; whether the Remove and Ban need a confirmation (Ban is permanent: the id goes to the saved ban list); Continue in co-op has no path to the lobby yet (the lobby always starts a new world); the guest list stays empty (a guest has no player list before the world); what the New Game screen under the lobby does when the host presses Back.

**NOT DONE:** copy the five files (replace the two `JoinAndHost` files), build; reparent `W_ServerLobby` to `UServerLobbyWidget` and `W_PlayerRow` (or `WB_PlayerRow`) to `PlayerRowWidget`; Blueprint (see the steps); Class Defaults `rowClass`, `screenTag` = `UI.Screen.ServerLobby` and the registry row (deferred); `Txt_Title`, `Txt_SaveNote` and button texts via String Table (deferred).

**Build note (2026-12-17):** the designer reports that the C++ compiled and built successfully. This covers `UJoinFailedWidget` with the three `LocalUIManager` edits (12.2.7), and `UPlayerRowWidget`, `UServerLobbyWidget` and the updated `UJoinAndHostWidget` (12.2.8). The "build" items listed as NOT DONE are now done; the Blueprint items are still NOT DONE.

**AS BUILT (2026-12-17, pasted and traced): `W_PlayerRow`.** `On Player Set` sets `Txt_PlayerName` to `displayName`, then sets the visibility of `Btn_Remove` and `Btn_Ban` from one `Select` on `canModerate` (False = Collapsed, True = Visible). `Btn_Remove` `On Button Base Clicked` calls `requestRemove`; `Btn_Ban` calls `requestBan`. All correct. **Still NOT DONE:** the `W_ServerLobby` Blueprint, button texts, run-time test.

**AS BUILT (2026-12-17, pasted and traced): `W_ServerLobby` Event Graph.** `Event Construct` calls `registerWidgets` with `VB_Players`, `Txt_InviteLink`, `HB_Invite` and `Btn_StartServer`. `Btn_Invite` calls `copyInvite`, `Btn_StartServer` calls `startServer`, `Btn_Back` calls `leaveLobby` (each on `On Button Base Clicked`). All correct. This supersedes the earlier "`W_ServerLobby` Blueprint" NOT DONE item for the Event Graph only. **Not yet pasted:** `BP_GetDesiredFocusTarget` (**GUIDE CHOICE, PROPOSED:** `Select` on `isHostView`, False = `Btn_Back`, True = `Btn_StartServer`, replacing the earlier first-row plan).

**AS BUILT (2026-12-17, pasted and traced): `W_ServerLobby` `BP_GetDesiredFocusTarget`.** `Select` on `isHostView` (False = `Btn_Back`, True = `Btn_StartServer`) into the Return Value. Correct. Both `W_ServerLobby` graphs are now traced. **Still NOT DONE:** `rowClass` and the other Class Defaults, registry row, texts, run-time test (include: which button has focus on the guest's screen).

**NOT FINISHED (designer, 2026-12-17, open flag F-1): `W_PlayerRow` is built in Player mode only.** It serves the lobby (Remove, Ban). The designer is ready to change it for the tablet. See the F-1 note in Step 10.15. Do not treat the row as done.

**`W_MainMenu`, AS BUILT so far (2026-12-17, pasted and traced; built in earlier work).** `Event Construct` sets `Txt_Title` with `resolveText("UI.MainMenu.Title")`. `Btn_ExitGame` `On Button Base Clicked` calls `Quit Game` (owning player, Quit). `BP_GetDesiredFocusTarget` returns `Btn_Continue` if enabled, else `Btn_NewGame` if enabled, else `Btn_ExitGame`. All correct. **NOT DONE:** click handlers for Continue, New Game (opens `UI.Screen.SlotSelection`), Join/Host (`UI.Screen.JoinAndHost`) and Options (`UI.Screen.Options`); disabling `Btn_Continue` when there is no readable save (nothing does this yet); key `UI.MainMenu.Title` in `ST_UI` not confirmed. **Open (designer):** whether Continue loads the latest save directly (suggested) or opens the slot screen.

**DECISION (designer, 2026-12-17): the main menu's Continue button becomes "Load Game" and opens `UI.Screen.SlotSelection`.** It no longer loads anything directly. This closes the open question above. The widget keeps the name `Btn_Continue`; only its `TextKey` changes, from `UI.MainMenu.Continue` to `UI.MainMenu.LoadGame` (**GUIDE CHOICE, PROPOSED** key name). **DONE (designer, 2026-12-18): the `TextKey` of `Btn_Continue` is set to `UI.MainMenu.LoadGame`.** **NOT DONE:** the click handler, the key in `ST_UI`, and enabling the button only when at least one slot has files (unreadable slots included, so they can still be deleted). **Open:** whether New Game should open `UI.Screen.NewGameSetup` directly, since both buttons would otherwise open the slot screen. *(2026-12-17, decided: New Game opens `UI.Screen.NewGameSetup` directly. See D-131.)*

**`W_MainMenu` handlers and `OpenMenuScreen`, AS BUILT (2026-12-17, pasted and traced).** New function `OpenMenuScreen(ScreenTag)`: `Get LocalUIManager` (`GetSubsystem`) > `openScreen(screenTag = ScreenTag, subjectId = empty)`; **Branch** on the returned bool; true: nothing; false: a second `Get LocalUIManager` > `showRefusal(refusalReason)`. Correct, and it is the refusal branch that `W_SlotSelection` `Btn_NewGame` still lacks (12.2.2.1). Handlers, each on `On Button Base Clicked` calling `OpenMenuScreen`: `Btn_NewGame` with `UI.Screen.SlotSelection`, `Btn_JoinHost` with `UI.Screen.JoinAndHost`, `Btn_Options` with `UI.Screen.Options`. All correct as wired. `Event Construct`, `Btn_ExitGame` and `BP_GetDesiredFocusTarget` are unchanged from the note above and still correct. This supersedes the NOT DONE items for the New Game, Join/Host and Options handlers. **Compile (designer, 2026-12-18): DONE.** `W_MainMenu` compiled successfully. The stored `showRefusal` error ("This blueprint (self) is not a LocalUIManager, therefore 'Target' must have a connection") was stale and is gone. **Expect until the registry rows exist:** `openScreen` returns false with an empty `refusalReason` (screen not in `DA_UIScreenRegistry`, Output Log warning), so the click shows a refusal notice with no reason. **NOT DONE:** the `Btn_Continue` (Load Game) handler, `OpenMenuScreen(UI.Screen.SlotSelection)`; enabling `Btn_Continue`; the `ST_UI` keys; registry rows; run-time test. *(2026-12-18, designer: the compile result is DONE, see above, and `Btn_Continue` `TextKey` = `UI.MainMenu.LoadGame` is DONE.)* **Open (designer), now sharper:** `Btn_NewGame` currently opens the slot screen, the same screen as Load Game. If it is changed to open `UI.Screen.NewGameSetup` directly, its handler must first do what the slot screen's New Game does (`GetNextFreeSlotName`, then `GameFlowSubsystem.selectSaveSlot`). `GetNextFreeSlotName` lives in `W_SlotSelection` and reads its `Headers`, so `W_MainMenu` would need its own copy fed by `SaveSubsystem.listSlotHeaders`, or the function would move to C++. Without it, `startNewGame(getSelectedSlotName(), ...)` has no new slot. *(2026-12-17: the `Btn_NewGame` handler above, tag `UI.Screen.SlotSelection`, is to change to `UI.Screen.NewGameSetup`, and the slot name step has to move; NOT DONE. See D-131.)*

**PLAN (2026-12-17, GUIDE CHOICE, PROPOSED): finish Load Game on `W_MainMenu`; NOT DONE.** The designer's decision above stands: `Btn_Continue` is shown as "Load Game" and opens `UI.Screen.SlotSelection`. Nothing disables the button yet, so it looks usable with no save, and `BP_GetDesiredFocusTarget` (which only tests `GetIsEnabled`) always picks it first. Steps:
1. **Handler:** `Btn_Continue` `On Button Base Clicked` calls `OpenMenuScreen` with `UI.Screen.SlotSelection`.
2. **New function `UpdateLoadButton`:** `Get SaveSubsystem` (plain Get Subsystem node) > `listSlotHeaders` > `Length` > `>` 0 > `Btn_Continue.SetIsEnabled`. `listSlotHeaders` returns only slot folders that exist (D-123), unreadable slots included, so any header means the button is enabled and the player can reach the slot screen to delete a broken slot.
3. **When it runs:** call `UpdateLoadButton` from `Event Construct` (after the `SetText` of `Txt_Title`) **and** from the `On Activated` override. `Construct` runs once, but `W_MainMenu` stays under the slot screen, so after the player creates or deletes a slot and comes back, only `On Activated` sees the change.
4. **Text:** `TextKey` of `Btn_Continue` = `UI.MainMenu.LoadGame` (**DONE**, designer, 2026-12-18); add that key ("Load Game") and confirm `UI.MainMenu.Title` in `ST_UI`. `UI.MainMenu.Continue` is no longer used.
5. **Test (add to the run-time test):** with no save folder, Load Game is greyed out and focus is on New Game; after creating a slot and returning, Load Game is enabled. If focus lands on a greyed Load Game, `BP_GetDesiredFocusTarget` is read before `UpdateLoadButton` has run; move the call earlier.

### Step 12.3 — New game, join and host, join failed, lobby

- **New game setup** (`UI.Screen.NewGameSetup`): New Game, choose the mode (offline or co-op) and the difficulty, then Start Server. Co-op adds visibility (Open, Locked for friends only, Hidden for link only), an optional password and the player limit (8). **Difficulty and the Peaceful options come from Doc B13; the Peaceful options are chosen here, before the server is created.**
- **Join and host** (`UI.Screen.JoinAndHost`): a list of open servers, an invitation link and a password prompt. **No name entry**: the platform name is used (Doc B05).
- **Join failed** (`UI.Screen.JoinFailed`, Menu layer): opens on `Session.PeerJoinRejected` (payload PeerId and FailReasonTag, on the joining machine). It shows the reason through `DT_ReasonText`: ownership unverified, version mismatch (a **different build number or content hash**, mods included), timeout, SessionFull, WrongPassword, Banned, NotFriend. Dismiss closes.
- **Server lobby before start** (`UI.Screen.ServerLobby`, host): Invite (shows the link), the players who joined, Remove and Ban, then Start Server. **(v5)** Its rows are `W_PlayerRow` in Player mode and the Invite content matches `W_ServerFriends` (Step 10.15); **open flag F-1** applies: the row is already built in Player mode only (12.2.8) and is not finished; see the F-1 note in Step 10.15. It shows the co-op line `UI.Coop.SaveNote` (Step 10.1).
- Every text is a key; every button calls Doc B05 or B20.

### Step 12.4 — Hand-over on `GameFlow.ReadyForGameplay`

On `GameFlow.ReadyForGameplay` (B06, local on every machine) **after** the cover is gone (`OnLoadingFinished`):

1. Close every Menu-layer screen and any Options screen opened from the menu (`closeScreen` each tag in the Menu set).
2. Call `showHud()` (Step 7.4), then set the Hide HUD setting and the Peaceful meter-off flags.
3. Apply the input mode (`refreshTop()` does it).
4. Release the **Menu-only art**: reference it only from the Menu layer, so it is released on the transition (Doc B06 3.7, B17 3.14). Use a streamable handle per Menu screen and release it in `closeScreen` for Menu-layer tags.

The HUD lives for the session and goes away on quit to the menu or on reload (B17 3.5). On `GameFlow.LoadStarted` with `isReload` or a quit to the menu, remove the HUD root and clear `hudRoot`.

### Checkpoint 12

- Compile.
- Boot into the Main Menu: the menu shows, the cursor is visible, the input mode is `Menu`.
- Start a new game: the cover shows, the menu closes, the HUD appears after the cover lifts, input returns to `Gameplay`.
- Quit to the menu and start again: the layout re-attaches and the HUD appears again.
- Report with the Output Log.

---

## Phase 13 — The settings (built from the Reference Project, ported to The Awaken)

**Goal:** the Options screen is reached from the Main Menu, and **(v5) the same five panels are hosted inside the tablet's Settings page** (Step 10.14, open flag F-2); every setting (Graphics, Display, Audio, Controls, Language, comfort and gamepad values) works at launch, is **local**, saves to one local file (Controls to the engine's own input-settings file), and tells the other frameworks through `Settings.Changed`.

**What changed in v3.** In v1 and v2 this phase only reached the settings, because B17 3.13 says the Options screen is built outside the framework. The designer supplied the Reference Project's settings (Blueprint dumps of Graphics, Audio and Controls, the settings C++ class, the Graphics Options design notes, the Display Options design notes and the documentation) and decided that **every setting ships at launch**. The settings code therefore lives in The Awaken and this phase builds it. B17 3.13 still holds for everything it fixes (local, never saved with a world or character, never replicated, never changes a gameplay result). The Appendix D rows D-24 to D-36 list what this changes in B17 and in neighbouring documents; they go to the designer as a change report.

**What changed in v3.1 (read this before Steps 13.3 to 13.5).** v3 kept the Reference Project's *ideas* but rewrote its *code and widgets*: a data-driven option table, C++ widget classes for the rows, index-based rows. The designer pointed out that the Reference Project's Blueprints and the settings class (above all the DLSS, Streamline frame generation, NIS and FSR code, which took days of reading NVIDIA's and AMD's documentation to get right) are **proven and must not be re-researched or reinvented**. v3.1 therefore:
- **ports `ProjectGameUserSettings.cpp` line by line** (Steps 13.4 and 13.5; every console variable, mapping table, call order and research comment kept);
- **keeps the Reference Project's Blueprint panels** and writes down their exact wiring, node by node, from the decompiled graphs (Steps 13.15 to 13.21);
- keeps the two data tables the Reference Project already had (`DT_GraphicsOptions`, `DT_GraphicsPresets`) with their real values (Step 13.3);
- removes v3's C++ widget classes, `DT_SettingsOptions`, upscaler data tables and index-based rows (D-34).
Only what the Awaken's rules force is changed, and each change is marked `AWAKEN` or "Awaken change" at the place it happens (text keys instead of enum names, volumes in the settings class, no Account tab, `Settings.Changed`, Keep or Discard, gamepad focus).

> **What the Reference Project really contains (read before porting).** The Graphics settings class, the benchmark and the preset table were built and compiled; the Graphics panel was built and its graphs are in Steps 13.15 and 13.16 (Appendix E.3 lists what was and was not verified). **Display Options (screen mode, resolution, monitor, HDR, brightness, saturation, contrast) and the confirm-or-discard dialog were designed but never built**, and the Monitor Select C++ was never tested. The Controls panel exists as Blueprints only, and the audio volume code and the output-device list callback were not supplied. For those parts this phase is a **new, PROPOSED design that uses the Reference Project's notes**, not a port of working code. Each step says which it is.

> **STOP 13 — ASK THE DESIGNER (Reference Project notice, rule A).** If the agent does not have the Reference Project's settings material and C++ (R1, R2) for this phase, ask for it **now**. Do not design the settings screens from scratch.

### Step 13.1 — What B17 requires of settings (the fixed part)

These come from B17 3.13, 3.4 and the confirmed decisions, and do **not** change with the Reference Project:

- The Options screen is reachable from the **Main Menu**; **v5:** in game the same panels are reached from the **tablet's Settings page** (Step 10.14). **Open flag F-2.**
- Settings are **local to the machine**: never saved with a world or a character, **never replicated**, never sent to the host, and they **never change a gameplay result**.
- They are a **separate local file** that is not a save slot and is not touched by saving, loading or a fresh character. The Controls part is kept by the engine's own input-settings file (Step 13.9), also local and also not a save slot.
- `Settings.Changed` (a local message, no payload, D-3) tells the others to read a new value: **Doc R09** reads the volumes, **Doc R10** the language, **Doc B21** the graphics quality, **Doc B04** the comfort scales and the gamepad look values.
- The lower limit of the **screen effect intensity** setting is a data value **above zero** (`screenEffectIntensityMinimum` in `DA_UIConfig`), because these effects are the only warning for illness, tiredness and low health (designer-confirmed, S7-F27, D12). **Camera shake and head bob scale may be set to zero.**
- **Hold actions** (Save, Sleep, Escape, Harvest) have an accessibility option: press once instead of holding (confirmed). The interaction framework (Doc B18 3.6) must support it; this phase stores the value.
- **Hide HUD** hides the five meter elements and the minimap (Step 7.4).
- **Language** uses `SetCulture` (Doc R10) and takes effect with no restart.
- **Draw distance** is a graphics option and is **visual only**; the streaming and simulation range is **never** a setting (D1).
- All input goes through Enhanced Input (D7), so rebinding is a setting. **A gamepad is supported at launch** (designer's decision for v3; it replaces "no gamepad at launch", see D-24). The controls are explained **in the settings only**: there are no tutorials.

### Step 13.2 — Decisions this phase is built on (designer-confirmed in the review of v2)

| # | Decision | Where it is built |
|---|---|---|
| 1 | Everything the Reference Project had ships at launch: the DLSS, Streamline frame generation and NIS upscalers (and FSR), the benchmark, audio output device selection. There is no "settings update after launch" | 13.4, 13.5, 13.8 |
| 2 | One settings class holds Graphics, Display, audio volumes, comfort and gamepad values in one local file. The audio volumes are **owned by that class; Doc R09 applies them** | 13.4, 13.8 |
| 3 | Rows apply **immediately** (no Apply button). Only **Screen Mode, Resolution, Monitor and HDR** apply and then ask Keep or Discard (a confirm-or-discard overlay with a 10 second default timeout, reverting on Discard or timeout) | 13.6, 13.7, 13.19 |
| 4 | Controls is its own subsystem on **Enhanced Input user settings**; the settings class does not manage key mappings. Controls therefore has a second local file | 13.9, 13.20 |
| 5 | **Pause and UI Back are fixed** (Escape; Start and B or Circle on a gamepad) and never appear in the Controls tab. A key already used by a fixed action cannot be given to another action | 13.9 |
| 6 | **Gamepad is supported at launch** (and is the base for console later). Gamepad-only settings: stick deadzone, look sensitivity, invert Y, vibration | 13.9, 13.10, Step 5.8 |
| 7 | Sliders **apply live** while dragged and **save on release** | 13.18, 13.19 |
| 8 | Every row label and every choice text is a **text key**, never an enum name or a plain text | 13.3, 13.15, 13.16 |
| 9 | The Account tab is **dropped** | 13.17 |
| 10 | Display extras (Brightness, Saturation, Contrast, HDR) are **designed here** (PROPOSED) because the Reference Project never built them | 13.6, 13.19 |
| 11 (v3.1) | The Reference Project's proven code and Blueprints are **kept as built** (ported, not redesigned); only Awaken-forced changes are made and each is marked | 13.3 to 13.5, 13.15 to 13.21 |

### Step 13.3 — Folder, types and data

**GUIDE CHOICE (PROPOSED), D-26:** the settings code is its own framework folder, because B17 3.13 says it is built outside the UI framework, but it is part of this guide and uses the same Doc02 20.3 layout.

> **v3.1 — how this step differs from v3.** v3 turned the Reference Project's hard-coded setters into a data-driven table (`DT_SettingsOptions`, `FS_UpscalerDefinition`, a cvar list per choice). That removed the exact code the designer spent days researching (DLSS, Streamline frame generation, NIS and FSR). **v3.1 reverses it (D-34): the apply code is the Reference Project's own, line by line, in C++** (Step 13.5). Only what the Reference Project already kept in data stays in data: the option list (`DT_GraphicsOptions`) and the preset table (`DT_GraphicsPresets`). Nothing the Reference Project hard-coded in C++ is moved to data, so there is nothing to re-research and nothing to re-test.

```
Source/TheAwaken/Public/SettingsFramework/
    00Enums/E_SettingsFramework.h
    01Structs/S_SettingsFramework.h
    02Tags/T_SettingsFramework.h
    04Delegates/D_SettingsFramework.h
    AwakenGameUserSettings.h
    DA_SettingsConfig.h
    AudioOutputDeviceSubsystem.h
    ControlsSettingsSubsystem.h
    DisplayGradeSubsystem.h
Source/TheAwaken/Private/SettingsFramework/
    02Tags/T_SettingsFramework.cpp
    AwakenGameUserSettings.cpp
    AudioOutputDeviceSubsystem.cpp
    ControlsSettingsSubsystem.cpp
    DisplayGradeSubsystem.cpp
    Tests/SettingsTests.cpp
```

`Public/SettingsFramework/00Enums/E_SettingsFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_SettingsFramework.generated.h"

// The order and the numbers are the fixed option numbers (0 to 20). The Blueprint
// rows pass these values and the preset table is read in this order, so NEVER reorder or insert;
// add new values after FoliageFadeOut and before Count.
// A native enum: C++ and Blueprints use the same type (no uint8).
UENUM(BlueprintType)
enum class E_SettingsOption : uint8{
    Overall                 = 0,
    GlobalIllumination      = 1,
    Shadow                  = 2,
    AntiAliasing            = 3  UMETA(DisplayName = "Anti-Aliasing"),
    ViewDistance            = 4,
    TextureQuality          = 5,
    Effects                 = 6,
    Reflections             = 7,
    PostProcessing          = 8,
    LodBias                 = 9  UMETA(DisplayName = "LOD Bias"),
    AnisotropicFiltering    = 10,
    VolumetricFog           = 11,
    AmbientOcclusion        = 12,
    Bloom                   = 13,
    Upscaling               = 14,
    UpscalingQuality        = 15 UMETA(DisplayName = "Super Resolution"),
    FrameGeneration         = 16,
    Sharpening              = 17,
    RayTracing              = 18,
    MotionBlur              = 19,
    FoliageFadeOut          = 20 UMETA(DisplayName = "Foliage Fade-Out"),
    Count                   UMETA(Hidden)
};

// 0 Off, 1 TSR, 2 FSR, 3 DLSS. These numbers are the "Upscaling" row values and the preset
// table values, so keep the order. The FSR console variables are r.FidelityFX.FSR.*, not .FSR3.*.
UENUM(BlueprintType)
enum class E_UpscalingMethod : uint8{
    None    UMETA(DisplayName = "Off"),
    Tsr     UMETA(DisplayName = "TSR"),
    Fsr     UMETA(DisplayName = "FSR"),
    Dlss    UMETA(DisplayName = "DLSS")
};

// Values stored as one number each (bools are 0 or 1): volumes, grade, comfort, gamepad.
// One array in the settings class and one range table in data. New values go before Count.
UENUM(BlueprintType)
enum class E_SettingsValue : uint8{
    VolumeMaster,
    VolumeMusic,
    VolumeEffects,
    VolumeVoice,
    VolumeAmbient,
    Brightness,
    Saturation,
    Contrast,
    HideHud,
    ScreenEffectIntensity,
    CameraShakeScale,
    HeadBobScale,
    FieldOfView,
    PressOnceInsteadOfHold,
    SubtitlesEnabled,
    StickDeadzone,
    LookSensitivityGamepad,
    InvertLookY,
    VibrationEnabled,
    Count UMETA(Hidden)
};

// The rows whose change can leave the window unreachable (Step 13.6).
UENUM(BlueprintType)
enum class E_RiskyChange : uint8{
    None,
    ScreenMode,
    Resolution,
    Monitor,
    Hdr
};
```

`Public/SettingsFramework/01Structs/S_SettingsFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "SettingsFramework/00Enums/E_SettingsFramework.h"
#include "S_SettingsFramework.generated.h"

// One row of DT_GraphicsOptions. One row per option,
// 21 rows, in the on-screen order. The Blueprint panel reads this table; C++ never does.
USTRUCT(BlueprintType)
struct FS_GraphicsOptionRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsOption optionType = E_SettingsOption::Overall;

    // Text key of the row label (R10). Never an enum name: enum names cannot be translated.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;

    // Option value -> text key of the choice. The keys of this map are 0..N-1 with NO gaps:
    // the value IS the position in the list (Step 13.15). Upscaling: 0 Off, 1 TSR, 2 FSR, 3 DLSS
    // (DLSS must stay last, the panel removes key 3 when DLSS is not supported). The Overall
    // row has 0..3 for Low to Ultra and 4 for Custom.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TMap<int32, FName> option;

    // Used by the panel only when GetOptionsValue returns a value that is not in the map
    // (a fallback only; C++ always returns a value, so it is rarely used).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 defaultValue = 0;
};

// One row of DT_GraphicsPresets. 8 rows: each tier with and without DLSS. Native struct, so ApplyPreset reads
// it directly. One named column per option, so the table reads like a spreadsheet.
USTRUCT(BlueprintType)
struct FS_GraphicsPresetRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 tier = 0;                 // 0 Low .. 3 Ultra

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool dlssVariant = false;       // true: the row used when DLSS is supported

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 globalIllumination = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 shadow = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 antiAliasing = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 viewDistance = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 textureQuality = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 effects = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 reflections = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 postProcessing = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 lodBias = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 anisotropicFiltering = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 volumetricFog = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 ambientOcclusion = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 bloom = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscaling = 0;            // 0 Off, 1 TSR, 2 FSR, 3 DLSS
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscalingQuality = 2;     // 0 Ultra Performance .. 4 Native
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 frameGeneration = 0;      // 0 Off, 1 On
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 sharpening = 0;           // 0 Off .. 3 High
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 rayTracing = 0;           // 0 Off, 1 On
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 motionBlur = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 foliageFadeOut = 0;
};

USTRUCT(BlueprintType)
struct FS_SettingsValueRange{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsValue value = E_SettingsValue::VolumeMaster;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float minimum = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float maximum = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float defaultValue = 1.0f;

    // Text key of the row label (R10).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;
};

// The pending change of a risky row, so Discard can put it back.
USTRUCT()
struct FS_PendingRiskyChange{
    GENERATED_BODY()

    E_RiskyChange kind = E_RiskyChange::None;
    int32 previousMonitorIndex = -1;
    bool previousHdr = false;
};

// Messages of the generic confirm overlay (Step 13.7).
USTRUCT(BlueprintType)
struct FS_UIShowConfirmMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    FName messageKey;

    // One to three button text keys.
    UPROPERTY(BlueprintReadWrite)
    TArray<FName> buttonKeys;

    // 0 means no timeout.
    UPROPERTY(BlueprintReadWrite)
    float timeoutSeconds = 0.0f;

    // Index of the button that "answers" when the timeout runs out.
    UPROPERTY(BlueprintReadWrite)
    int32 defaultButtonIndex = 0;
};

USTRUCT(BlueprintType)
struct FS_UIConfirmAnsweredMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    int32 buttonIndex = 0;

    UPROPERTY(BlueprintReadWrite)
    bool timedOut = false;
};

// One row of the Controls tab (Step 13.9).
USTRUCT(BlueprintType)
struct FS_ControlsRow{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FName mappingName;

    UPROPERTY(BlueprintReadOnly)
    FName category;

    UPROPERTY(BlueprintReadOnly)
    FName labelKey;

    UPROPERTY(BlueprintReadOnly)
    FKey keyboardKey;

    UPROPERTY(BlueprintReadOnly)
    FKey gamepadKey;
};
```

`FS_SettingsChangedMessage` stays in `S_UIFramework.h` (Step 2.2); it is the payload of `Settings.Changed` and is empty (D-3).

`Public/SettingsFramework/DA_SettingsConfig.h`: one Primary Data Asset for what is **not** the Reference Project's hard-coded graphics logic. It is reached from the **Awaken > UI** page (add `TSoftObjectPtr<UDA_SettingsConfig> settingsConfig` to `UAwakenUISettings`, Step 2.6; it is the same page, so there is still one settings page, D-2).

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "DA_SettingsConfig.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SettingsConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // FS_GraphicsPresetRow. A data reference (not a fixed asset path in the C++), so that
    // moving the asset cannot break applyPreset (GUIDE CHOICE).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UDataTable> graphicsPresets;

    // The preset applied when the benchmark failed (Medium = 1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 fallbackTier = 1;

    // The benchmark stops retrying after 2 attempts.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 maximumBenchmarkAttempts = 2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_SettingsValueRange> valueRanges;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 confirmTimeoutSeconds = 10;

    // The post-process material of the display grade (Step 13.6): Brightness, Saturation, Contrast.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UMaterialInterface> displayGradeMaterial;

    // Action name to text key, for the Controls tab labels (Step 13.9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<FName, FName> actionTextKeys;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<float> hdrNitsSteps;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    const FS_SettingsValueRange* findRange(E_SettingsValue value) const;
};
```

Register the type `SettingsConfig` in the Asset Manager (Step 2.7). Create in the editor: `DT_GraphicsOptions` (row struct `FS_GraphicsOptionRow`, **21 rows**), `DT_GraphicsPresets` (row struct `FS_GraphicsPresetRow`, **8 rows**) and `DA_SettingsConfig` (fill `graphicsPresets`, the value ranges, the confirm timeout, the grade material, the action text keys and the HDR nits steps).

#### The option scales (`DT_GraphicsOptions`, from the Reference Project's Part 4)

The value is the position in the list, so each row's keys run 0 to N-1. Choice text keys are listed in Appendix C; the same key can be used in several rows (a text must be unique **inside one row**, Step 13.15).

| # | Option (row) | Choices, value 0, 1, 2 ... |
|---|---|---|
| 0 | Overall | Low, Medium, High, Ultra, **Custom** (4: shown by the panel, never applied) |
| 1 | Global Illumination | Low, Medium, High, Ultra |
| 2 | Shadow | Low, Medium, High, Ultra |
| 3 | Anti-Aliasing | Low, Medium, High, Ultra |
| 4 | View Distance | Low, Medium, High, Ultra |
| 5 | Texture Quality | Low, Medium, High, Ultra |
| 6 | Effects | Low, Medium, High, Ultra |
| 7 | Reflections | Low, Medium, High, Ultra |
| 8 | Post Processing | Low, Medium, High, Ultra |
| 9 | LOD Bias | Low, Medium, High, Ultra |
| 10 | Anisotropic Filtering | **Off**, Low, Medium, High, Ultra |
| 11 | Volumetric Fog | **Off**, Low, Medium, High |
| 12 | Ambient Occlusion | **Off**, Low, Medium, High |
| 13 | Bloom | the Reference Project's list, 0 to 5 (the C++ clamps to 0..5 for `r.BloomQuality`; give each value a key) |
| 14 | Upscaling | Off, TSR, FSR, **DLSS** (last) |
| 15 | Super Resolution (UpscalingQuality) | Ultra Performance, Performance, Balanced, Quality, Native |
| 16 | Frame Generation | Off, On |
| 17 | Sharpening | Off, Low, Medium, High |
| 18 | Ray Tracing | Off, On |
| 19 | Motion Blur | **Off**, Low, Medium, High, Ultra |
| 20 | Foliage Fade-Out | Low, Medium, High, Ultra |

> **v3.6: the two tables now exist (2026-12-11).** `DT_GraphicsOptions` (row struct `S_GraphicsOptionRow`, 21 rows in the order of the table above) and `DT_GraphicsPresets` (row struct `S_GraphicsPresetRow`, 8 rows `Low_NoDLSS` to `Ultra_DLSS`) were written as CSV files and imported into `Content/UI/01Data`. **Import rule that cost one failed try:** the CSV of the options table is imported with `S_GraphicsOptionRow` and the CSV of the presets table with `S_GraphicsPresetRow`; the other pairing gives "Cannot find Property for column 'tier'". The `option` column is a map written as `"((0,""key""),(1,""key""))"` and the `optionType` column takes the internal enum entry name. Bloom has **four** choices (0 to 3, the keys `Level.Low` to `Level.Ultra`), not the six of the list above (D-55).

**Row order and the locked rows.** The panel builds rows in the **row order of this table**; the Reference Project's `InitializeOptions` depends on it: rows 0 to 16 (index 0 to 16, "the first 17") are plain rows, rows 17 to 20 (index 17 to 20) are the Upscaling group, in this order: Upscaling, Super Resolution, Frame Generation, Sharpening, and the table has **the group last, contiguous**. The table row order is therefore: Overall, Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, **Ray Tracing, Motion Blur, Foliage Fade-Out**, then **Upscaling, Super Resolution, Frame Generation, Sharpening**. That is also why the option numbers (the `E_SettingsOption` values, 14 to 17 for the group) and the **table position** (17 to 20) are different things: never compute one from the other. The team rule of the Reference Project stays: **new options are added as a new group below the Upscaling group, behind its own separator, never among the first 17 and never inside the group.** If the table order and the intended order ever differ, add a `sortOrder` column then (the Reference Project's own note).

The Reference Project's `Default` column was filled for all 20 non-Overall rows with the scales above; it is only the panel's fallback (see Step 13.16, `InitializeOptions`). Use the C++ member defaults of Step 13.4 as the values: Low-to-Ultra rows 2 (High), Anisotropic Filtering 2, Bloom 2, Volumetric Fog 2, Ambient Occlusion 2, Motion Blur 2, Foliage 2, LOD Bias 2, Ray Tracing 0, Upscaling 1 (TSR), Super Resolution 2, Frame Generation 0, Sharpening 0. These are **not verified** against the Reference Project's table (its CSV was not supplied); they are only the fallback.

#### The preset table (`DT_GraphicsPresets`, verified row by row in the Reference Project)

Eight rows. **Name the rows exactly** `Low_NoDLSS`, `Medium_NoDLSS`, `High_NoDLSS`, `Ultra_NoDLSS`, `Low_DLSS`, `Medium_DLSS`, `High_DLSS`, `Ultra_DLSS`: the Blueprint `RefreshOverall` (Step 13.16) reads the table **by these names**, while the C++ `applyPreset` finds its row by `tier` and `dlssVariant`. Both must agree.

Every column that follows the tier (Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, Motion Blur, Foliage Fade-Out) holds **the tier number** (0, 1, 2, 3). For the rows with a different scale that means the same number, not the same label: tier Low gives Off and tier Ultra gives High for Anisotropic Filtering, Volumetric Fog, Ambient Occlusion and Motion Blur. The other columns:

| Row name | `tier` | `dlssVariant` | Upscaling | Super Resolution | Frame Gen | Sharpening | Ray Tracing |
|---|---|---|---|---|---|---|---|
| `Low_NoDLSS` | 0 | false | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `Medium_NoDLSS` | 1 | false | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `High_NoDLSS` | 2 | false | 2 FSR | 2 Balanced | 0 | 0 | 1 |
| `Ultra_NoDLSS` | 3 | false | 2 FSR | 3 Quality | 0 | 0 | 1 |
| `Low_DLSS` | 0 | true | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `Medium_DLSS` | 1 | true | 0 Off | 2 Balanced | 0 | 0 | 0 |
| `High_DLSS` | 2 | true | 3 DLSS | 2 Balanced | 0 | 1 Low | 1 |
| `Ultra_DLSS` | 3 | true | 3 DLSS | 3 Quality | 1 | 2 Medium | 1 |

TSR is never chosen by a preset (it stays available by hand). The High and Ultra DLSS and FSR values come from the Reference Project's own logic, which was built on NVIDIA's documentation. **Correction to v3:** v3 called these preset values placeholders. They are not: the Reference Project's Part 4 records them as checked against the live table. What is still marked TODO in the Reference Project's C++ is the **stepped values** of LOD Bias, Anisotropic Filtering and Ambient Occlusion (Step 13.5), which are balance values to tune in the editor.

> **Text keys, not enum names.** The Reference Project built its row labels from enum names and its choices from plain Text, and its own notes say this cannot be translated. Here every `labelKey` and every key in `option` is a key resolved by Doc R10 (rule R10). The keys are listed in Appendix C.

### Step 13.4 — The settings class (`UAwakenGameUserSettings`)

**PORT, line by line, of the Reference Project's game-user-settings class** (it compiled on UE 5.8 and the editor opened with it). Same members, same setters, same order, same research comments. Only these things change: names follow Doc02 20 (camelCase functions, no `b` prefix, `E_` and `FS_` types), the option numbers are a native enum (`E_SettingsOption`), the presets table is reached through `DA_SettingsConfig`, and the Awaken additions are in their own, marked sections (values, risky changes, `Settings.Changed`).

1. **Project Settings > Engine > General Settings > Game User Settings Class** = `AwakenGameUserSettings`.
2. **One local file.** Everything below that is a `UPROPERTY(Config)` is written by the engine to `GameUserSettings.ini` (the local per-machine file). It is not a save slot and the Save framework never touches it (B17 section 7, B17 3.13). This is also where the Reference Project already keeps its graphics, display and language values; **the audio volumes, which it kept in a game-instance SaveGame, move here** (D-27).
3. Do not add a second settings object or a SaveGame for settings.
4. Add the module dependencies of Step 1.2 first (`DLSSBlueprint`, `StreamlineDLSSGBlueprint`, `ApplicationCore`), and enable the plugins (DLSS, Streamline DLSS-G, NIS and the AMD FidelityFX FSR plugin) in the `.uproject` (Step 1.1). Without them this class does not compile or the upscalers do nothing.

`Public/SettingsFramework/AwakenGameUserSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "SettingsFramework/00Enums/E_SettingsFramework.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "AwakenGameUserSettings.generated.h"

class UDA_SettingsConfig;

/**
 * Project-specific settings class. Holds every row that is NOT one of the engine's own
 * bucketed quality settings: each is a thin get/set pair that reads or writes a console
 * variable and persists through UPROPERTY(Config). Plus the Display rows that need C++
 * (Monitor Select), the single-number values (volumes, grade, comfort, gamepad) and the
 * pending-change logic of the risky rows.
 */
UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenGameUserSettings : public UGameUserSettings{
    GENERATED_BODY()

public:
    UAwakenGameUserSettings();

    static UAwakenGameUserSettings* get();

    // ================= Graphics: console-variable rows, presets, benchmark =================

    // The one entry point the options menu uses to read a row by option. Bool and enum rows are
    // folded to int32 so the menu's int-based rows treat every row the same way.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getOptionsValue(E_SettingsOption optionType) const;

    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyOptionValue(E_SettingsOption optionType, int32 value);

    // Re-applies every stored value to its console variable. Call once after settings load
    // (the game instance Init, Step 13.5).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    virtual void applyNonNativeSettings();

    // Applies one full preset: the DT_GraphicsPresets row of this tier and of the current
    // isDlssSupported() result, plus Overall itself. The single source of truth for "make every
    // option match tier N": first launch, the Overall row and Reset all call this and never touch
    // options directly. Saves once at the end.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyPreset(int32 tier);

    // The preset of the benchmark tier, or of the fallback tier (Medium) when no tier is stored.
    // This is the whole of the Graphics panel's Reset button (Step 13.16).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyRecommendedGraphics();

    // True when a fresh benchmark should run: no tier stored yet, and fewer than 2 attempts made.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool shouldRunInitialBenchmark() const;

    // True once a benchmark has produced a usable tier.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool hasRunInitialBenchmark() const{ return benchmarkTier >= 0; }

    // The stored tier, or -1 if none has been recorded yet.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBenchmarkTier() const{ return benchmarkTier; }

    // Dev only (the Awaken.Settings.ResetBenchmark command, Step 14.2): tier back to -1, attempts to 0.
    void resetBenchmarkState();

    // Runs the hardware benchmark once. On a valid CPU and GPU result it derives a tier (0..3),
    // stores it and resets benchmarkAttempts to 0. On an invalid result benchmarkTier is left
    // untouched (-1). It does NOT call ApplyHardwareBenchmarkResults(): applyPreset is the only
    // thing allowed to set option values from a benchmark.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runBenchmark(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // Call once, early (the loading cover, first launch, gated by shouldRunInitialBenchmark()).
    // Increments and saves benchmarkAttempts, runs runBenchmark(), then applyPreset(): Medium (1)
    // if the benchmark failed.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runFirstLaunchSetup(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // ---------------- LOD Bias ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setLodBias(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getLodBias() const{ return lodBias; }

    // ---------------- Anisotropic Filtering ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAnisotropicFiltering(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAnisotropicFiltering() const{ return anisotropicFiltering; }

    // ---------------- Bloom ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setBloomQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBloomQuality() const{ return bloomQuality; }

    // ---------------- Volumetric Fog ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setVolumetricFogQuality(int32 inValue);  // 0 = off, 1+ = quality tier

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getVolumetricFogQuality() const{ return volumetricFogQuality; }

    // ---------------- Ambient Occlusion (Lumen ExtraAO) ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAmbientOcclusion(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAmbientOcclusion() const{ return ambientOcclusion; }

    // ---------------- Motion Blur ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setMotionBlurQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getMotionBlurQuality() const{ return motionBlurQuality; }

    // ---------------- Foliage Fade-Out ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setFoliageFadeOut(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getFoliageFadeOut() const{ return foliageFadeOut; }

    // ---------------- Ray Tracing ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setRayTracingEnabled(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool getRayTracingEnabled() const{ return rayTracingEnabled; }

    // ---------------- Upscaling family ----------------
    // Enables the chosen method's console variables or plugin and explicitly disables the other two.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingMethod(E_UpscalingMethod newMethod);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    E_UpscalingMethod getUpscalingMethod() const{ return upscalingMethod; }

    // Branches on the active method and writes to its quality console variable. newValue is a
    // CANONICAL index, 0..4, meaning 0 Ultra Performance, 1 Performance, 2 Balanced, 3 Quality,
    // 4 Native, whichever backend is active. Each branch remaps it to that backend's own ordering
    // (TSR, FSR and DLSS all order their quality tiers differently).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingQuality(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getUpscalingQuality() const{ return upscalingQuality; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setFrameGeneration(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool getFrameGeneration() const{ return frameGenerationEnabled; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setSharpening(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getSharpening() const{ return sharpeningValue; }

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isDlssSupported() const;

    // DLSS Frame Generation needs an RTX 40 series or newer on top of plain DLSS support
    // (isDlssSupported() alone is also true for RTX 20 and 30 series, where it is NOT available).
    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isFrameGenerationSupported() const;

    // Forwards to UGameUserSettings::IsGlobalIlluminationAllowed (UE 5.8). The real engine
    // signature takes a world context object (confirmed with a compiler error against the 5.8
    // header): pass any object with a world, for example the options widget.
    UFUNCTION(BlueprintPure, Category = "Graphics Options", meta = (WorldContext = "worldContextObject"))
    bool isGIAllowed(UObject* worldContextObject) const;

    // ================= Display: monitor select and the risky rows =================

    // Friendly names of all connected monitors, in FDisplayMetrics order. The index into this
    // array is the index setActiveMonitor expects.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    TArray<FString> getMonitorNames() const;

    // Selects which monitor the window or fullscreen output targets. Re-read the resolution list
    // afterwards (it is per monitor). UNVERIFIED, see the .cpp.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    void setActiveMonitor(int32 monitorIndex);

    // Index of the active monitor (UGameUserSettings::GetDisplayIndex()), -1 if none set yet.
    UFUNCTION(BlueprintPure, Category = "Display Options|Monitor")
    int32 getActiveMonitorIndex() const;

    // The supported resolutions of the active monitor (wraps GetSupportedFullscreenResolutions).
    UFUNCTION(BlueprintPure, Category = "Display Options")
    TArray<FIntPoint> getSupportedResolutionList() const;

    // Risky rows (Step 13.6): store the previous value, apply the new one. The panel then sends
    // the confirm request (Step 13.7) and calls keep or discard from the answer.
    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void beginRiskyChange(E_RiskyChange kind, int32 newValue);

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void keepRiskyChange();

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void discardRiskyChange();

    UFUNCTION(BlueprintPure, Category = "Display Options")
    bool hasPendingRiskyChange() const{ return pendingRisky.kind != E_RiskyChange::None; }

    // ================= Awaken additions: single-number values =================
    // Volumes, display grade, comfort and gamepad values (D-27). The range and the default of
    // each are in DA_SettingsConfig.valueRanges.

    UFUNCTION(BlueprintPure, Category = "Settings")
    float getValue(E_SettingsValue value) const;

    // Stores the value (clamped to the data range). commit == false: raises Settings.Changed
    // only (a slider being dragged). commit == true: also saves, which raises Settings.Changed
    // through SaveSettings (a slider released, a toggle).
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setValue(E_SettingsValue value, float newValue, bool commit);

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void resetValue(E_SettingsValue value);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getOutputDeviceId() const{ return outputDeviceId; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setOutputDeviceId(const FString& deviceId);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getCultureName() const{ return cultureName; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setCultureName(const FString& culture);

    // Every save raises Settings.Changed once (no payload, D-3), so the panels,
    // which already call SaveSettings after each change, need no extra node (D-35).
    virtual void SaveSettings() override;

    const UDA_SettingsConfig* getConfig() const;

    // Raises Settings.Changed on the local game instance.
    void broadcastChanged() const;

protected:
    // ---- Graphics config members ----
    UPROPERTY(Config)
    int32 lodBias = 2;

    UPROPERTY(Config)
    int32 anisotropicFiltering = 2;

    UPROPERTY(Config)
    int32 bloomQuality = 2;

    UPROPERTY(Config)
    int32 volumetricFogQuality = 2;

    UPROPERTY(Config)
    int32 ambientOcclusion = 2;

    UPROPERTY(Config)
    int32 motionBlurQuality = 2;

    UPROPERTY(Config)
    int32 foliageFadeOut = 2;

    UPROPERTY(Config)
    bool rayTracingEnabled = false;

    UPROPERTY(Config)
    E_UpscalingMethod upscalingMethod = E_UpscalingMethod::Tsr;

    // Canonical: 0 Ultra Performance .. 4 Native, 2 Balanced default.
    UPROPERTY(Config)
    int32 upscalingQuality = 2;

    UPROPERTY(Config)
    bool frameGenerationEnabled = false;

    UPROPERTY(Config)
    int32 sharpeningValue = 0;

    // -1 = not yet run.
    UPROPERTY(Config)
    int32 benchmarkTier = -1;

    UPROPERTY(Config)
    int32 benchmarkAttempts = 0;

    // ---- Awaken additions ----
    UPROPERTY(Config)
    TArray<float> numberValues;

    UPROPERTY(Config)
    FString outputDeviceId;

    UPROPERTY(Config)
    FString cultureName;

    UPROPERTY()
    FS_PendingRiskyChange pendingRisky;

private:
    void ensureStorage();
    const FS_GraphicsPresetRow* findPreset(int32 tier, bool dlssVariant) const;
    static void setCvarInt(const TCHAR* cvarName, int32 value);
    static void setCvarFloat(const TCHAR* cvarName, float value);
};
```

Notes:
- **What is not ported.** `ApplyOverallTier` (the Reference Project's own header says it was superseded by `ApplyPreset` and "kept only until every caller moved over"; nothing here calls it) and the Reference Project's `CheckAndRunInitialBenchmark` and `bHasRunInitialBenchmark` (replaced by `runFirstLaunchSetup` and `shouldRunInitialBenchmark`, Part 1). `UProjectGameUserSettings` becomes `UAwakenGameUserSettings`.
- `ensureStorage()` makes `numberValues` hold `E_SettingsValue::Count` entries (filling missing ones with the data defaults), so an old file with fewer entries still loads.
- **Two functions the Reference Project's Blueprints call by node name** are still there under the same meaning: `getOptionsValue` (was `GetOptionsValue`) and `applyOptionValue` (was `ApplyOptionValue`); the `uint8 OptionType` pin became `E_SettingsOption`.

### Step 13.5 — The settings class, the code (`AwakenGameUserSettings.cpp`)

**PORT of the Reference Project's `ProjectGameUserSettings.cpp`, complete.** Every console variable name, every mapping table, every order of calls and every research comment is the Reference Project's. **Do not "improve" the upscaling code**: it is the result of reading NVIDIA's and AMD's documentation, and each odd-looking line (the `r.NIS.Upscaling` write, the VSync write, the quality maps) fixes a real problem that the comments describe. The few lines that are new in The Awaken are marked `// AWAKEN:`; they are listed at the end of the step so they can be reviewed in one place.

```cpp
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/AwakenUILog.h"
#include "HAL/IConsoleManager.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "DLSSLibrary.h"
// NVIDIA's own guide names the class UStreamlineLibraryDLSSG::IsDLSSGSupported(). This header
// name was a guess that compiled, so it is right: keep it.
#include "StreamlineLibraryDLSSG.h"
// Monitor Select. FDisplayMetrics and FMonitorInfo live in the ApplicationCore module
// (Build.cs, Step 1.2).
#include "GenericPlatform/GenericApplication.h"

UAwakenGameUserSettings::UAwakenGameUserSettings(){
}

UAwakenGameUserSettings* UAwakenGameUserSettings::get(){
    return Cast<UAwakenGameUserSettings>(GEngine->GetGameUserSettings());
}

const UDA_SettingsConfig* UAwakenGameUserSettings::getConfig() const{
    return GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
}

// ---------------------------------------------------------------------
// Small helpers: every row below is "map the dropdown index to a value and write it to a
// console variable". These two functions are the only place that touches IConsoleManager.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setCvarInt(const TCHAR* cvarName, int32 value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}

void UAwakenGameUserSettings::setCvarFloat(const TCHAR* cvarName, float value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}
```

`getUIRoleName` is the helper of Step 1.5. With `nullptr` it returns "Offline", which is right at startup before any world exists (settings are local and the log line only names the machine). **A missing console variable only writes a warning**: if FSR does nothing, the first thing to read is the log (see "Console variable names to confirm" below).

```cpp
// ---------------------------------------------------------------------
// LOD Bias: two console variables driven by one dropdown.
// TODO: tune the stepped values below in the editor before shipping.
// They are placeholders, not confirmed numbers.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setLodBias(int32 inValue){
    lodBias = inValue;
    static const float staticMeshScale[] = { 2.0f, 1.5f, 1.0f, 0.5f }; // Low..Ultra, higher = cheaper
    static const int32 skeletalBias[] = { 2, 1, 0, -1 };
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.StaticMeshLODDistanceScale"), staticMeshScale[index]);
    setCvarInt(TEXT("r.SkeletalMeshLODBias"), skeletalBias[index]);
}

// Anisotropic Filtering. TODO: confirm the stepped values.
void UAwakenGameUserSettings::setAnisotropicFiltering(int32 inValue){
    anisotropicFiltering = inValue;
    static const int32 steps[] = { 0, 2, 4, 8, 16 }; // Off/Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 4);
    setCvarInt(TEXT("r.MaxAnisotropy"), steps[index]);
}

// Bloom
void UAwakenGameUserSettings::setBloomQuality(int32 inValue){
    bloomQuality = inValue;
    setCvarInt(TEXT("r.BloomQuality"), FMath::Clamp(inValue, 0, 5));
}

// Volumetric Fog: an on/off variable plus a quality variable.
// The GridSizeZ steps are a starting point; verify cost and quality on the target GPU before locking.
void UAwakenGameUserSettings::setVolumetricFogQuality(int32 inValue){
    volumetricFogQuality = inValue;
    if(inValue <= 0){
        setCvarInt(TEXT("r.VolumetricFog"), 0);
        return;
    }
    setCvarInt(TEXT("r.VolumetricFog"), 1);
    static const int32 gridSizeZSteps[] = { 32, 64, 128 }; // Low/Medium/High, index 1..3
    const int32 index = FMath::Clamp(inValue - 1, 0, 2);
    setCvarInt(TEXT("r.VolumetricFog.GridSizeZ"), gridSizeZSteps[index]);
}

// Ambient Occlusion -> Lumen ExtraAmbientOcclusion.
// TODO: confirm the High-tier top value in the editor. 1.5 was the
// spec's suggestion, not an Epic-documented hard number.
void UAwakenGameUserSettings::setAmbientOcclusion(int32 inValue){
    ambientOcclusion = inValue;
    static const float steps[] = { 0.0f, 0.5f, 1.0f, 1.5f }; // Off/Low/Medium/High
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.Lumen.ScreenProbeGather.ExtraAmbientOcclusion"), steps[index]);
}

// Motion Blur
void UAwakenGameUserSettings::setMotionBlurQuality(int32 inValue){
    motionBlurQuality = inValue; // 0 = off
    setCvarInt(TEXT("r.MotionBlurQuality"), FMath::Clamp(inValue, 0, 4));
}

// Foliage Fade-Out -> foliage.LODDistanceScale.
// This is a MULTIPLIER on each instance's authored fade distance, not an absolute distance.
void UAwakenGameUserSettings::setFoliageFadeOut(int32 inValue){
    foliageFadeOut = inValue;
    static const float steps[] = { 0.5f, 0.75f, 1.0f, 1.5f }; // Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("foliage.LODDistanceScale"), steps[index]);
}

// Ray Tracing: simple on/off. Gating Reflections and Shadow Quality on it is deferred.
void UAwakenGameUserSettings::setRayTracingEnabled(bool enabled){
    rayTracingEnabled = enabled;
    setCvarInt(TEXT("r.RayTracing.Enable"), enabled ? 1 : 0);
}
```

**The upscaling family (the part that took the Reference Project days — copy it exactly).**

```cpp
void UAwakenGameUserSettings::setUpscalingMethod(E_UpscalingMethod newMethod){
    upscalingMethod = newMethod;

    // Start from "everything off", then enable exactly one.
    setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 0);
    setCvarInt(TEXT("r.NGX.DLSS.Enable"), 0);
    // NIS defaults to 1 from plugin load; it must be explicitly disabled as a spatial upscaler.
    // This is separate from r.NIS.Enable (the sharpening pass).
    setCvarInt(TEXT("r.NIS.Upscaling"), 0);

    switch(newMethod){
        case E_UpscalingMethod::Tsr:
            setCvarInt(TEXT("r.AntiAliasingMethod"), 4); // 4 = TSR
            break;

        case E_UpscalingMethod::Fsr:
            setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 1);
            break;

        case E_UpscalingMethod::Dlss:
            setCvarInt(TEXT("r.NGX.DLSS.Enable"), 1);
            break;

        case E_UpscalingMethod::None:
        default:
            // Nothing to enable; leave the AA method at whatever the project default is.
            break;
    }

    // Re-apply the quality for whichever method is now active so the numbers stay in sync
    // with the dropdown.
    setUpscalingQuality(upscalingQuality);

    if(newMethod != E_UpscalingMethod::Dlss){
        // Frame Generation and Sharpening are DLSS children. If we just switched away from
        // DLSS, make sure they are off at the console variable level even though the panel
        // should already be hiding their rows.
        if(frameGenerationEnabled){
            setFrameGeneration(false);
        }
        // NIS must turn off when leaving DLSS, or it keeps sharpening an image (TSR or FSR)
        // that nobody asked it to touch.
        setCvarInt(TEXT("r.NIS.Enable"), 0);
    }else{
        // Coming back to DLSS with a non-zero Sharpening value: turn NIS back on.
        // setSharpening no longer does this unprompted.
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// Upscaling Quality: one generic row shared by TSR, FSR and DLSS.
//
// The three backends order their own quality tiers differently:
//   - TSR only has 3 usable tiers (r.ScreenPercentage: 50 / 67 / 100).
//   - FSR's QualityMode runs BEST first: 0 = Native AA .. 4 = Ultra Performance.
//   - DLSS's Quality enum runs CHEAPEST first: 0 = Performance .. 4 = DLAA.
//
// newValue is therefore a CANONICAL index (0 = Ultra Performance .. 4 = Native), independent of
// the backend, and each branch remaps it into the backend's own ordering. Without the maps, one
// raw index would mean three different things.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setUpscalingQuality(int32 newValue){
    upscalingQuality = newValue;
    const int32 canonical = FMath::Clamp(newValue, 0, 4); // 0 = Ultra Perf .. 4 = Native

    switch(upscalingMethod){
        case E_UpscalingMethod::Tsr:{
            // TSR only exposes 3 real tiers. Fold the 5 canonical steps down:
            // {UltraPerf, Perf} -> 50, {Balanced, Quality} -> 67, Native -> 100.
            static const float screenPct[] = { 50.f, 50.f, 67.f, 67.f, 100.f };
            setCvarFloat(TEXT("r.ScreenPercentage"), screenPct[canonical]);
            break;
        }
        case E_UpscalingMethod::Fsr:{
            // FSR QualityMode: 0 = Native AA, 1 = Quality, 2 = Balanced, 3 = Performance,
            // 4 = Ultra Performance: the reverse of the canonical order.
            static const int32 fsrMap[] = { 4, 3, 2, 1, 0 };
            setCvarInt(TEXT("r.FidelityFX.FSR.QualityMode"), fsrMap[canonical]);
            break;
        }
        case E_UpscalingMethod::Dlss:{
            // DLSS Quality: 0 = Performance, 1 = Balanced, 2 = Quality, 3 = Ultra Performance,
            // 4 = DLAA. Canonical {UltraPerf, Perf, Balanced, Quality, Native} -> DLSS {3,0,1,2,4}.
            static const int32 dlssMap[] = { 3, 0, 1, 2, 4 };
            setCvarInt(TEXT("r.NGX.DLSS.Quality"), dlssMap[canonical]);
            break;
        }
        case E_UpscalingMethod::None:
        default:
            break;
    }
}

// ---------------------------------------------------------------------
// Frame Generation. Guarded on isFrameGenerationSupported() so a caller that skips the row
// visibility check (for example applyPreset applying a preset built for an RTX 40 series PC
// onto an RTX 30 series one) cannot silently turn on something the hardware cannot do.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setFrameGeneration(bool enabled){
    enabled = enabled && isFrameGenerationSupported();
    frameGenerationEnabled = enabled;
    setCvarInt(TEXT("r.Streamline.DLSSG.Enable"), enabled ? 1 : 0);

    if(enabled){
        // REQUIRED: VSync + Frame Generation causes stutter. Both lines are needed: the console
        // variable AND the engine's own setting (a later ApplySettings would turn VSync back on
        // from the engine's stored value otherwise).
        setCvarInt(TEXT("r.VSync"), 0);
        SetVSyncEnabled(false);
    }
}

// ---------------------------------------------------------------------
// Sharpening. NIS is only on when the value is above 0 AND DLSS is the active method;
// setUpscalingMethod handles turning it off or on when the method itself changes.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setSharpening(int32 newValue){
    sharpeningValue = newValue;
    // NVIDIA removed native DLSS sharpening (r.NGX.DLSS.Sharpness / r.NGX.DLSS.PreferNISSharpen,
    // plus the matching Blueprint functions) in DLSS UE plugin 8.3.0. The RTX UI Developer
    // Guidelines now say NIS is the preferred sharpening path for DLSS. This only sets NIS's
    // sharpening pass (r.NIS.Enable), NOT r.NIS.Upscaling: that variable controls NIS as a
    // spatial upscaler and must stay off while DLSS is the active upscaler, or the two plugins
    // fight over FViewFamily::SetPrimarySpatialUpscalerInterface.
    // Requires the NIS plugin to be enabled in the project.
    static const float steps[] = { 0.0f, 0.3f, 0.6f, 1.0f };
    const int32 index = FMath::Clamp(newValue, 0, 3);
    const bool nisOn = (index > 0) && (upscalingMethod == E_UpscalingMethod::Dlss);
    setCvarInt(TEXT("r.NIS.Enable"), nisOn ? 1 : 0);
    setCvarFloat(TEXT("r.NIS.Sharpness"), steps[index]);
}

// ---------------------------------------------------------------------
// Capability checks. These decide whether a row or an option even appears, not whether it is
// greyed out.
// ---------------------------------------------------------------------
bool UAwakenGameUserSettings::isDlssSupported() const{
    // The DLSS/Streamline plugin is enabled: defer to its own hardware and driver check. It
    // returns false on non-RTX hardware or old drivers, which is exactly the "disappear, not grey
    // out" behaviour wanted for the Upscaling row.
    return UDLSSLibrary::IsDLSSSupported();
}

// isDlssSupported() alone is true for RTX 20 and 30 series, which cannot run Frame Generation.
// That needs an RTX 40 series or newer, which is what the Streamline DLSS-G check answers.
bool UAwakenGameUserSettings::isFrameGenerationSupported() const{
    return isDlssSupported() && UStreamlineLibraryDLSSG::IsDLSSGSupported();
}

bool UAwakenGameUserSettings::isGIAllowed(UObject* worldContextObject) const{
    // Confirmed through a compiler error against the real 5.8 engine header:
    // UGameUserSettings::IsGlobalIlluminationAllowed(UObject* WorldContextObject) const.
    // The first assumption of a zero-argument signature was wrong.
    return Super::IsGlobalIlluminationAllowed(worldContextObject);
}
```

**Reading and writing a row by option (the switch the whole panel uses).**

```cpp
int32 UAwakenGameUserSettings::getOptionsValue(E_SettingsOption optionType) const{
    switch(optionType){
        case E_SettingsOption::Overall:              return GetOverallScalabilityLevel();
        case E_SettingsOption::GlobalIllumination:   return GetGlobalIlluminationQuality();
        case E_SettingsOption::Shadow:               return GetShadowQuality();
        case E_SettingsOption::AntiAliasing:         return GetAntiAliasingQuality();
        case E_SettingsOption::ViewDistance:         return GetViewDistanceQuality();
        case E_SettingsOption::TextureQuality:       return GetTextureQuality();
        case E_SettingsOption::Effects:              return GetVisualEffectQuality();
        case E_SettingsOption::Reflections:          return GetReflectionQuality();
        case E_SettingsOption::PostProcessing:       return GetPostProcessingQuality();
        case E_SettingsOption::LodBias:              return getLodBias();
        case E_SettingsOption::AnisotropicFiltering: return getAnisotropicFiltering();
        case E_SettingsOption::VolumetricFog:        return getVolumetricFogQuality();
        case E_SettingsOption::AmbientOcclusion:     return getAmbientOcclusion();
        case E_SettingsOption::Bloom:                return getBloomQuality();
        case E_SettingsOption::Upscaling:            return static_cast<int32>(getUpscalingMethod());
        case E_SettingsOption::UpscalingQuality:     return getUpscalingQuality();
        case E_SettingsOption::FrameGeneration:      return getFrameGeneration() ? 1 : 0;
        case E_SettingsOption::Sharpening:           return getSharpening();
        case E_SettingsOption::RayTracing:           return getRayTracingEnabled() ? 1 : 0;
        case E_SettingsOption::MotionBlur:           return getMotionBlurQuality();
        case E_SettingsOption::FoliageFadeOut:       return getFoliageFadeOut();
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: getOptionsValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            return 0;
    }
}

void UAwakenGameUserSettings::applyOptionValue(E_SettingsOption optionType, int32 value){
    switch(optionType){
        case E_SettingsOption::Overall:              SetOverallScalabilityLevel(value); break;
        case E_SettingsOption::GlobalIllumination:   SetGlobalIlluminationQuality(value); break;
        case E_SettingsOption::Shadow:               SetShadowQuality(value); break;
        case E_SettingsOption::AntiAliasing:         SetAntiAliasingQuality(value); break;
        case E_SettingsOption::ViewDistance:         SetViewDistanceQuality(value); break;
        case E_SettingsOption::TextureQuality:       SetTextureQuality(value); break;
        case E_SettingsOption::Effects:              SetVisualEffectQuality(value); break;
        case E_SettingsOption::Reflections:          SetReflectionQuality(value); break;
        case E_SettingsOption::PostProcessing:       SetPostProcessingQuality(value); break;
        case E_SettingsOption::LodBias:              setLodBias(value); break;
        case E_SettingsOption::AnisotropicFiltering: setAnisotropicFiltering(value); break;
        case E_SettingsOption::VolumetricFog:        setVolumetricFogQuality(value); break;
        case E_SettingsOption::AmbientOcclusion:     setAmbientOcclusion(value); break;
        case E_SettingsOption::Bloom:                setBloomQuality(value); break;
        case E_SettingsOption::Upscaling:            setUpscalingMethod(static_cast<E_UpscalingMethod>(value)); break;
        case E_SettingsOption::UpscalingQuality:     setUpscalingQuality(value); break;
        case E_SettingsOption::FrameGeneration:      setFrameGeneration(value > 0); break;
        case E_SettingsOption::Sharpening:           setSharpening(value); break;
        case E_SettingsOption::RayTracing:           setRayTracingEnabled(value > 0); break;
        case E_SettingsOption::MotionBlur:           setMotionBlurQuality(value); break;
        case E_SettingsOption::FoliageFadeOut:       setFoliageFadeOut(value); break;
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyOptionValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            break;
    }
}
```

**Startup, presets and the benchmark.**

```cpp
// Call once after the settings are loaded (the game instance Init, below) so every console
// variable matches the saved config values, not just the engine defaults.
void UAwakenGameUserSettings::applyNonNativeSettings(){
    ensureStorage();
    // AWAKEN: a config copied from a PC with DLSS must not enable DLSS on a PC without it.
    if(upscalingMethod == E_UpscalingMethod::Dlss && !isDlssSupported()){
        upscalingMethod = E_UpscalingMethod::Fsr;
    }
    setLodBias(lodBias);
    setAnisotropicFiltering(anisotropicFiltering);
    setBloomQuality(bloomQuality);
    setVolumetricFogQuality(volumetricFogQuality);
    setAmbientOcclusion(ambientOcclusion);
    setMotionBlurQuality(motionBlurQuality);
    setFoliageFadeOut(foliageFadeOut);
    setRayTracingEnabled(rayTracingEnabled);
    setUpscalingMethod(upscalingMethod); // also re-applies upscalingQuality
    if(upscalingMethod == E_UpscalingMethod::Dlss){
        setFrameGeneration(frameGenerationEnabled);
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// ApplyPreset. Finds the DT_GraphicsPresets row for this tier and the current isDlssSupported()
// result, then applies every column. Upscaling is applied before its three dependents (Super
// Resolution, Frame Generation, Sharpening) because they read upscalingMethod internally.
// Frame Generation is additionally clamped to what the PC can do: a High or Ultra DLSS preset
// authored for an RTX 40 series PC must not turn Frame Generation on for an RTX 20 or 30 series.
// ---------------------------------------------------------------------
const FS_GraphicsPresetRow* UAwakenGameUserSettings::findPreset(int32 tier, bool dlssVariant) const{
    const UDA_SettingsConfig* config = getConfig();
    UDataTable* presetsTable = (config != nullptr) ? config->graphicsPresets.LoadSynchronous() : nullptr;
    if(presetsTable == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: DT_GraphicsPresets is not set in DA_SettingsConfig"), *getUIRoleName(nullptr));
        return nullptr;
    }
    const FS_GraphicsPresetRow* foundRow = nullptr;
    presetsTable->ForeachRow<FS_GraphicsPresetRow>(TEXT("findPreset"),
        [&foundRow, tier, dlssVariant](const FName& /*key*/, const FS_GraphicsPresetRow& row){
            if(foundRow == nullptr && row.tier == tier && row.dlssVariant == dlssVariant){
                foundRow = &row;
            }
        });
    return foundRow;
}

void UAwakenGameUserSettings::applyPreset(int32 tier){
    tier = FMath::Clamp(tier, 0, 3);
    const bool dlss = isDlssSupported();
    const FS_GraphicsPresetRow* foundRow = findPreset(tier, dlss);
    if(foundRow == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyPreset: no DT_GraphicsPresets row for tier %d, DLSS %d"), *getUIRoleName(nullptr), tier, dlss ? 1 : 0);
        return;
    }

    // Overall first, as the old logic did.
    applyOptionValue(E_SettingsOption::Overall, tier);

    // Global Illumination is applied like every other option even though its row may be hidden
    // in the panel. Hardware that does not allow GI is assumed to ignore the value harmlessly
    // (unverified; see Appendix F.1).
    applyOptionValue(E_SettingsOption::GlobalIllumination, foundRow->globalIllumination);
    applyOptionValue(E_SettingsOption::Shadow, foundRow->shadow);
    applyOptionValue(E_SettingsOption::AntiAliasing, foundRow->antiAliasing);
    applyOptionValue(E_SettingsOption::ViewDistance, foundRow->viewDistance);
    applyOptionValue(E_SettingsOption::TextureQuality, foundRow->textureQuality);
    applyOptionValue(E_SettingsOption::Effects, foundRow->effects);
    applyOptionValue(E_SettingsOption::Reflections, foundRow->reflections);
    applyOptionValue(E_SettingsOption::PostProcessing, foundRow->postProcessing);
    applyOptionValue(E_SettingsOption::LodBias, foundRow->lodBias);
    applyOptionValue(E_SettingsOption::AnisotropicFiltering, foundRow->anisotropicFiltering);
    applyOptionValue(E_SettingsOption::VolumetricFog, foundRow->volumetricFog);
    applyOptionValue(E_SettingsOption::AmbientOcclusion, foundRow->ambientOcclusion);
    applyOptionValue(E_SettingsOption::Bloom, foundRow->bloom);

    // Upscaling before its dependents (Super Resolution, Frame Generation, Sharpening).
    applyOptionValue(E_SettingsOption::Upscaling, foundRow->upscaling);
    applyOptionValue(E_SettingsOption::UpscalingQuality, foundRow->upscalingQuality);

    // Never let a preset turn Frame Generation on for a PC that cannot do it.
    const int32 frameGenValue = isFrameGenerationSupported() ? foundRow->frameGeneration : 0;
    applyOptionValue(E_SettingsOption::FrameGeneration, frameGenValue);
    applyOptionValue(E_SettingsOption::Sharpening, foundRow->sharpening);

    applyOptionValue(E_SettingsOption::RayTracing, foundRow->rayTracing);
    applyOptionValue(E_SettingsOption::MotionBlur, foundRow->motionBlur);
    applyOptionValue(E_SettingsOption::FoliageFadeOut, foundRow->foliageFadeOut);

    // AWAKEN (see "Which call makes a quality level take effect" below): nothing else applies
    // the engine quality levels set above. This call is harmless if the engine already did.
    ApplyNonResolutionSettings();

    SaveSettings();
}

void UAwakenGameUserSettings::applyRecommendedGraphics(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

bool UAwakenGameUserSettings::shouldRunInitialBenchmark() const{
    const UDA_SettingsConfig* config = getConfig();
    const int32 maximum = (config != nullptr) ? config->maximumBenchmarkAttempts : 2;
    return benchmarkTier < 0 && benchmarkAttempts < maximum;
}

// ---------------------------------------------------------------------
// Measures the PC once. Stores a tier on a valid result; leaves benchmarkTier at -1 on an
// invalid one so the caller (runFirstLaunchSetup) decides the fallback. Does not call
// ApplyHardwareBenchmarkResults(): applyPreset is the only thing allowed to set option values
// from a benchmark result.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runBenchmark(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    RunHardwareBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    const bool benchmarkValid = (GetLastCPUBenchmarkResult() > 0.f) && (GetLastGPUBenchmarkResult() > 0.f);
    if(!benchmarkValid){
        return; // benchmarkTier stays -1; the caller decides the fallback.
    }

    int32 tier = GetOverallScalabilityLevel(); // -1 if the categories disagree, else 0..4

    if(tier < 0){
        // Mixed result: fall back to the WORST category present rather than averaging, so the
        // game never promises more performance than the PC has.
        tier = FMath::Min(GetViewDistanceQuality(),
            FMath::Min(GetAntiAliasingQuality(),
            FMath::Min(GetShadowQuality(),
            FMath::Min(GetGlobalIlluminationQuality(),
            FMath::Min(GetReflectionQuality(),
            FMath::Min(GetPostProcessingQuality(),
            FMath::Min(GetTextureQuality(), GetVisualEffectQuality())))))));
    }

    benchmarkTier = FMath::Clamp(tier, 0, 3); // fold the engine's Cinematic (4) into our Ultra (3)
    benchmarkAttempts = 0;
    SaveSettings();
}

// ---------------------------------------------------------------------
// First-launch entry point, called from the loading cover only when shouldRunInitialBenchmark()
// is true. The attempt count is saved BEFORE the run so a crash or hang during the benchmark
// still counts as an attempt.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runFirstLaunchSetup(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    benchmarkAttempts++;
    SaveSettings();

    runBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    // Medium (1) is the failure fallback.
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

// AWAKEN: dev command support only.
void UAwakenGameUserSettings::resetBenchmarkState(){
    benchmarkTier = -1;
    benchmarkAttempts = 0;
    SaveSettings();
}
```

**Monitor Select and the risky rows (display).**

```cpp
// ---------------------------------------------------------------------
// Monitor Select.
//
// getMonitorNames(): documented 5.8 API (FDisplayMetrics::RebuildDisplayMetrics and
// FMonitorInfo::FriendlyName). The old name FDisplayMetrics::GetDisplayMetrics was REMOVED in
// 5.8 and fails to compile; RebuildDisplayMetrics is its documented
// replacement with the same signature. FriendlyName was added in 5.8 because ::Name is not
// presentable.
//
// setActiveMonitor(): UNVERIFIED, never compiled or run on two
// monitors. UGameUserSettings has no public SetDisplayIndex or SetDisplayID setter, only getters.
// The 5.8 multi-monitor change added the r.SetRes.MonitorIndex console variable as the
// counterpart of r.SetRes for choosing a monitor, and the engine writes DisplayIndex and
// DisplayID into the user settings once the window has actually moved (after a drag or an
// Alt+Enter), not necessarily the moment the variable is set. Before treating Monitor Select as
// done: compile, run with two or more monitors, confirm the window moves, and confirm
// GetDisplayIndex() reflects it. If it does not move: SWindow::MoveWindowTo() through
// GEngine->GameViewport->GetWindow() (Slate and ApplicationCore).
// ---------------------------------------------------------------------
TArray<FString> UAwakenGameUserSettings::getMonitorNames() const{
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    TArray<FString> names;
    names.Reserve(metrics.MonitorInfo.Num());
    for(const FMonitorInfo& monitor : metrics.MonitorInfo){
        names.Add(monitor.FriendlyName.IsEmpty() ? monitor.Name : monitor.FriendlyName);
    }
    return names;
}

void UAwakenGameUserSettings::setActiveMonitor(int32 monitorIndex){
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    if(!metrics.MonitorInfo.IsValidIndex(monitorIndex)){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: setActiveMonitor: index %d out of range (%d monitors found)"), *getUIRoleName(nullptr), monitorIndex, metrics.MonitorInfo.Num());
        return;
    }
    setCvarInt(TEXT("r.SetRes.MonitorIndex"), monitorIndex);
    ApplyResolutionSettings(false);
}

int32 UAwakenGameUserSettings::getActiveMonitorIndex() const{
    return GetDisplayIndex();
}

TArray<FIntPoint> UAwakenGameUserSettings::getSupportedResolutionList() const{
    TArray<FIntPoint> list;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(list);
    return list;
}

// AWAKEN: the risky rows (Step 13.6).
void UAwakenGameUserSettings::beginRiskyChange(E_RiskyChange kind, int32 newValue){
    if(pendingRisky.kind != E_RiskyChange::None){
        discardRiskyChange();   // two pending changes never exist at once
    }
    pendingRisky.kind = kind;
    pendingRisky.previousMonitorIndex = GetDisplayIndex();
    pendingRisky.previousHdr = IsHDREnabled();
    switch(kind){
        case E_RiskyChange::ScreenMode:
            SetFullscreenMode(static_cast<EWindowMode::Type>(newValue));
            ApplyResolutionSettings(false);
            break;
        case E_RiskyChange::Resolution:{
            const TArray<FIntPoint> list = getSupportedResolutionList();
            if(list.IsValidIndex(newValue)){
                SetScreenResolution(list[newValue]);
                ApplyResolutionSettings(false);
            }
            break;
        }
        case E_RiskyChange::Monitor:
            setActiveMonitor(newValue);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(newValue > 0, GetHDRDisplayOutputNits()); // confirm the nits getter name (F.1)
            break;
        default:
            break;
    }
}

void UAwakenGameUserSettings::keepRiskyChange(){
    if(pendingRisky.kind == E_RiskyChange::ScreenMode || pendingRisky.kind == E_RiskyChange::Resolution){
        ConfirmVideoMode();
    }
    pendingRisky = FS_PendingRiskyChange();
    SaveSettings();     // raises Settings.Changed
}

void UAwakenGameUserSettings::discardRiskyChange(){
    switch(pendingRisky.kind){
        case E_RiskyChange::ScreenMode:
        case E_RiskyChange::Resolution:
            RevertVideoMode();
            break;
        case E_RiskyChange::Monitor:
            setActiveMonitor(pendingRisky.previousMonitorIndex);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(pendingRisky.previousHdr, GetHDRDisplayOutputNits());
            break;
        default:
            break;
    }
    pendingRisky = FS_PendingRiskyChange();
}
```

**The Awaken additions: single-number values, `Settings.Changed`, the saved language and device.**

```cpp
void UAwakenGameUserSettings::ensureStorage(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 count = static_cast<int32>(E_SettingsValue::Count);
    while(numberValues.Num() < count){
        const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(static_cast<E_SettingsValue>(numberValues.Num())) : nullptr;
        numberValues.Add(range != nullptr ? range->defaultValue : 0.0f);
    }
}

float UAwakenGameUserSettings::getValue(E_SettingsValue value) const{
    const int32 index = static_cast<int32>(value);
    if(numberValues.IsValidIndex(index)){
        return numberValues[index];
    }
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    return range != nullptr ? range->defaultValue : 0.0f;
}

void UAwakenGameUserSettings::setValue(E_SettingsValue value, float newValue, bool commit){
    ensureStorage();
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    if(range != nullptr){
        // The lower limit of the screen effect intensity is above zero here (B17 3.13).
        newValue = FMath::Clamp(newValue, range->minimum, range->maximum);
    }
    numberValues[static_cast<int32>(value)] = newValue;
    if(commit){
        SaveSettings();     // raises Settings.Changed
    }else{
        broadcastChanged(); // a slider being dragged: tell the others, do not write the disk
    }
}

void UAwakenGameUserSettings::resetValue(E_SettingsValue value){
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    setValue(value, range != nullptr ? range->defaultValue : 0.0f, true);
}

void UAwakenGameUserSettings::setOutputDeviceId(const FString& deviceId){
    outputDeviceId = deviceId;
    SaveSettings();
}

void UAwakenGameUserSettings::setCultureName(const FString& culture){
    cultureName = culture;
    SaveSettings();
}

// Every save raises Settings.Changed once. The panels call SaveSettings after
// each change, so Graphics needs no new node. The engine's own ApplySettings also saves, so a
// Settings.Changed may arrive without a player change: every reader only re-reads its values
// (no payload, D-3), so an extra message is harmless.
void UAwakenGameUserSettings::SaveSettings(){
    Super::SaveSettings();
    broadcastChanged();
}

void UAwakenGameUserSettings::broadcastChanged() const{
    UGameInstance* gameInstance = GEngine->GetWorldContexts().Num() > 0 ? GEngine->GetWorldContexts()[0].OwningGameInstance : nullptr;
    if(gameInstance == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        return;
    }
    FS_SettingsChangedMessage message;
    router->BroadcastMessage(T_Settings_Changed, message);
}
```

`UDA_SettingsConfig::GetPrimaryAssetId` and `findRange` are the usual two lines (a `FPrimaryAssetId("SettingsConfig", GetFName())` and a loop over `valueRanges`).

**Startup (the Reference Project's Fix 1).** The Reference Project re-applied the saved values once from its game instance's `Init`; the engine does not restore these variables by itself. Do the same in C++ in the project's game instance, after `Super::Init()` (Doc B19 class table):

```cpp
void UAwakenGameInstance::Init(){
    Super::Init();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->applyNonNativeSettings();
    }else{
        // The project's Game User Settings Class is not UAwakenGameUserSettings (Step 13.4).
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Settings: the Game User Settings Class is not AwakenGameUserSettings"), *getUIRoleName(nullptr));
    }
}
```

The Reference Project's own cast had an unwired `CastFailed` pin (a silent no-op); the log line above is the fix its notes asked for. This runs before any widget exists, so every console variable is right before the Main Menu draws. R09 and R10 read their own values at boot (R09 3.12, R10 3.5).

**Console variable names to confirm (at the first run, Checkpoint 13).** FSR: type `r.FidelityFX.FSR.Enabled` in the console. The Reference Project started from the FSR 3.1.4 plugin's `r.FidelityFX.FSR3.*` names and settled on `r.FidelityFX.FSR.*` for the UE 5.8 plugin; if the variable is missing in your plugin version, try the other spelling and change `setUpscalingMethod` and `setUpscalingQuality` (**and the FSR quality-mode values**, which the plugin guide lists). A wrong name does nothing silently except one log line.

**Which call makes a quality level take effect (open in the Reference Project).** `SetShadowQuality` and its seven siblings and `SetOverallScalabilityLevel` store a level; the engine applies the stored levels in `ApplyNonResolutionSettings()` (and in `ApplySettings`). The Reference Project's panel graphs call `ApplyOptionValue` and then `SaveSettings()` and **never** an apply call, and its notes record no test that the picture changes. `applyPreset` here ends with `ApplyNonResolutionSettings()` (AWAKEN). **Test:** change Shadow in the panel with the Output Log open and check `sg.ShadowQuality`; if it did not change, add the engine node `Apply Non Resolution Settings` after `applyOptionValue` in `OnOptionChanged` (Step 13.16). Record the result in Appendix F.1.

> **Plugins.** `DLSSBlueprint` and `StreamlineDLSSGBlueprint` (Step 1.2) are the **NVIDIA** modules; FSR is the AMD FidelityFX plugin; sharpening needs the **NIS** plugin. All must be enabled in the `.uproject` (Step 1.1). On a PC without an RTX card the DLSS entry is removed from the Upscaling list (Step 13.16) and the presets use the `dlssVariant == false` rows.

> **Measure the benchmark.** `RunHardwareBenchmark` is synchronous (it blocks until done) and the Reference Project never measured how long it takes; its notes say Windows may mark the window "not responding" if it is long. Log the time before and after on a low-end and a high-end PC (a measured task, Step 14.4). The Reference Project's loading bar already runs it **after** the fill animation has finished, with the bar full and the text on screen (Step 13.13).

**The lines that are new in The Awaken (review them here).**

| Where | What | Why |
|---|---|---|
| `getConfig`, `findPreset` | Presets table reached through `DA_SettingsConfig`, not a fixed path | A moved asset cannot break `applyPreset` |
| `applyNonNativeSettings` | DLSS saved but not supported falls back to FSR | A copied config must not turn DLSS on without a card; also closes the Reference Project's "edge case" where the Upscaling row would show a stale entry |
| `applyPreset` | `ApplyNonResolutionSettings()` before saving | The Reference Project showed no call that applies quality levels (test above) |
| `beginRiskyChange`, `keepRiskyChange`, `discardRiskyChange`, `getSupportedResolutionList` | Keep or Discard for Screen Mode, Resolution, Monitor, HDR | Designed in the Reference Project, never built (Step 13.6) |
| `ensureStorage`, `getValue`, `setValue`, `resetValue` | Volumes, grade, comfort, gamepad values in the same local file | D-27 |
| `SaveSettings` override, `broadcastChanged` | `Settings.Changed` after every save | The other frameworks listen to it (D-35) |
| `UAwakenGameInstance::Init` | Log line on a cast failure | The Reference Project's unwired `CastFailed` |
| `resetBenchmarkState` | Benchmark tier -1, attempts 0, saved | The dev command `Awaken.Settings.ResetBenchmark` (Step 14.2) needs it; the members are protected |

Everything else is the Reference Project's.

### Step 13.6 — Display options and the Keep or Discard rule (PROPOSED design)

**The Reference Project designed this and never built it.** Its Display notes decided: no Apply button; every row applies at once; Screen Mode, Resolution and Monitor ask Keep or Discard because a bad choice can leave the game unreachable (wrong monitor, an unsupported resolution). This step adopts that, **adds HDR** to the risky rows (designer decision for v3), and wraps the engine calls. The code is in Step 13.5 (`beginRiskyChange`, `keepRiskyChange`, `discardRiskyChange`, `getMonitorNames`, `setActiveMonitor`, `getSupportedResolutionList`); the panel is Step 13.19.

| Row | Engine call | Keep or Discard? |
|---|---|---|
| Screen Mode (Fullscreen, Windowed Fullscreen, Windowed) | `SetFullscreenMode` then `ApplyResolutionSettings(false)` | Yes |
| Resolution | list from `GetSupportedFullscreenResolutions` (re-read after a Monitor change); `SetScreenResolution` then `ApplyResolutionSettings(false)` | Yes |
| Monitor | `getMonitorNames()` then `setActiveMonitor` | Yes |
| HDR on or off | `SupportsHDRDisplayOutput` gates the entry; `EnableHDRDisplayOutput(enabled, nits)` | Yes |
| Frame Rate limit | `SetFrameRateLimit` then `ApplySettings(false)` (30, 60, 90, 120, 144, Unlimited; the list is data) | No |
| VSync | `SetVSyncEnabled` then `ApplySettings(false)` (frame generation turns it off, Step 13.5) | No |
| Brightness, Saturation, Contrast | `setValue(...)` and the display grade below | No (live) |
| HDR calibration (paper white nits) | `hdrNitsSteps` data; engine HDR nits | No (live) |

**Which revert call per row (the Reference Project's Section 5).** Screen Mode and Resolution use the engine's own pair: **Keep calls `ConfirmVideoMode()`, Discard or timeout calls `RevertVideoMode()`** (the engine also has `GetLastConfirmedScreenResolution()` and `GetLastConfirmedFullscreenMode()`). Monitor keeps the previous index itself (`pendingRisky.previousMonitorIndex`) and calls `setActiveMonitor(previous)`. The Reference Project noted that `GetLastConfirmedDisplayIndex()` and `GetLastConfirmedDisplayID()` suggest the engine may have a native confirm and revert path for the monitor too, **and did not check it**: check it before relying on the manual version (Appendix F.1).

> **UNVERIFIED (carried over).** The Reference Project's Monitor Select used the 5.8 variable `r.SetRes.MonitorIndex` and was **never compiled or run on two monitors**. `ConfirmVideoMode`, `RevertVideoMode` and the "last confirmed" getters are documented engine calls that its notes also did not test. Build Monitor and HDR **last**, test them on a two-monitor PC, and if the window does not move use `SWindow::MoveWindowTo` through `GEngine->GameViewport->GetWindow()`. Record the result in Appendix F.1. A failed engine call here is a reason to change the call, not the Keep or Discard design.

**Reset while a change is pending** (from the Reference Project's Display notes): the panel first runs **Discard** for the pending row (and closes the overlay), then runs its normal Reset. Reset always wins (Step 13.19).

**The display grade (Brightness, Saturation, Contrast) — PROPOSED, never built in the Reference Project.** `UDisplayGradeSubsystem` is a `UWorldSubsystem`, created only where there is a local player (never on a dedicated server). It spawns one **unbound** `APostProcessVolume` with a high priority holding a dynamic material instance of `DA_SettingsConfig.displayGradeMaterial`, and sets the three scalar parameters from `getValue(Brightness/Saturation/Contrast)` when the world starts and on `Settings.Changed`. Rules:
- The material blends **after the tonemapper** (blendable location "After Tonemapping"), so it grades the final image and never weakens the screen effects that warn of illness, tiredness and low health (B17 3.13, screen effect intensity floor).
- It applies only in SDR. When HDR is on, the three sliders are hidden and the HDR nits row is shown instead.
- It does not poll: it updates the material from the message only.

Create the material (three scalar parameters named `Brightness`, `Saturation`, `Contrast`) as an art task.

`Public/SettingsFramework/DisplayGradeSubsystem.h` and `Private/SettingsFramework/DisplayGradeSubsystem.cpp`:

```cpp
// .h
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "DisplayGradeSubsystem.generated.h"

class APostProcessVolume;
class UMaterialInstanceDynamic;

UCLASS()
class THEAWAKEN_API UDisplayGradeSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& world) override;
    virtual void Deinitialize() override;

    // Reads the three values and the HDR state and writes the material. Called on start and on Settings.Changed.
    void refresh();

private:
    void onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message);

    UPROPERTY()
    TObjectPtr<APostProcessVolume> volume;

    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> material;

    FGameplayMessageListenerHandle listenerHandle;
};

// .cpp
#include "SettingsFramework/DisplayGradeSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "UIFramework/AwakenUISettings.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/GameInstance.h"

bool UDisplayGradeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    // No grade on a dedicated server (no screen) or in an editor preview world.
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UDisplayGradeSubsystem::OnWorldBeginPlay(UWorld& world){
    Super::OnWorldBeginPlay(world);
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    UMaterialInterface* base = (config != nullptr) ? config->displayGradeMaterial.LoadSynchronous() : nullptr;
    if(base == nullptr){
        return; // the grade material is an art task; until it exists there is no grade
    }
    FActorSpawnParameters parameters;
    volume = world.SpawnActor<APostProcessVolume>(parameters);
    volume->bUnbound = true;
    volume->Priority = 1000.0f;
    material = UMaterialInstanceDynamic::Create(base, this);
    volume->Settings.AddBlendable(material, 1.0f);
    if(UGameInstance* gameInstance = world.GetGameInstance()){
        if(UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>()){
            listenerHandle = router->RegisterListener(T_Settings_Changed, this, &UDisplayGradeSubsystem::onSettingsChanged);
        }
    }
    refresh();
}

void UDisplayGradeSubsystem::Deinitialize(){
    listenerHandle.Unregister();
    Super::Deinitialize();
}

void UDisplayGradeSubsystem::onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message){
    refresh();
}

void UDisplayGradeSubsystem::refresh(){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr || material == nullptr){
        return;
    }
    // SDR only: with HDR on the three values must not grade the image.
    const bool grade = !settings->IsHDREnabled();
    material->SetScalarParameterValue(TEXT("Brightness"), grade ? settings->getValue(E_SettingsValue::Brightness) : 1.0f);
    material->SetScalarParameterValue(TEXT("Saturation"), grade ? settings->getValue(E_SettingsValue::Saturation) : 1.0f);
    material->SetScalarParameterValue(TEXT("Contrast"), grade ? settings->getValue(E_SettingsValue::Contrast) : 1.0f);
}
```

The neutral values (1.0 each) and the ranges of the three values are PROPOSED (set them in `valueRanges`; Brightness 0.5 to 1.5, Saturation 0 to 2, Contrast 0.5 to 1.5, default 1). `IsHDREnabled` is an engine getter to confirm (Appendix F.1).

**HDR calibration** is the one number row under HDR (paper white nits), a first step; a full image-based calibration screen is future scope, as in the Reference Project's notes.

### Step 13.7 — The generic confirm overlay (the Keep or Discard dialog)

**The Reference Project designed a generic dialog** (one text, up to three buttons, a timeout owned by the dialog, a default button that "answers" when the time runs out) and **never built it**. B16 and Step 9.7 already ask for one confirmation widget; build it **once** here and use it for Keep or Discard, the Exit Server and Exit Game confirmations (v5; Start Again is removed), the handover confirmation, the saves-pending prompt and the key-conflict question (Step 13.9).

- It is `UI.Screen.Confirm` on the **Overlay** layer, **takes input** (cursor shown, look off, B17 3.2). Register it in `DA_UIScreenRegistry`; its class is `UConfirmOverlayWidget : UScreenBaseWidget`, with a Blueprint child that has three buttons, a message text and a countdown text.
- A caller never holds the widget. It raises the message **`UI.Request.ShowConfirm`** (`FS_UIShowConfirmMessage`, Step 13.3) with a `requestId`, a message key, one to three button keys, an optional `timeoutSeconds` and a `defaultButtonIndex`.
- The widget knows nothing about what a button means. When a button is pressed, or the timer reaches 0 (which behaves as the `defaultButtonIndex` button, with `timedOut = true`), it raises **`UI.Confirm.Answered`** (`FS_UIConfirmAnsweredMessage`) and closes.
- The caller listens for `UI.Confirm.Answered`, compares `requestId`, and acts. Keep or Discard: button 0 is Keep and button 1 is Discard, `defaultButtonIndex` = 1, `timeoutSeconds` = `DA_SettingsConfig.confirmTimeoutSeconds` (10).
- Only one confirm overlay is shown at a time; a second request while one is open is queued behind it. A scene start or a loading cover closes it as an unanswered request, and the **caller treats a close with no answer as Discard**.
- Gamepad: the focus starts on the **safe** button, the one the timeout would press (`defaultButtonIndex`). For Keep or Discard that is **Discard**, so a stray press can never lock in a change the player has not seen working.

**How the manager hands over the message.** Add to `ULocalUIManager`: a listener for `UI.Request.ShowConfirm` (in `registerMessageListeners()`), a queue `TArray<FS_UIShowConfirmMessage> pendingConfirms`, and `bool takeNextConfirm(FS_UIShowConfirmMessage& out)`. The handler pushes the message and, if `UI.Screen.Confirm` is not open, calls `openScreen(T_UI_Screen_Confirm, FGuid(), refusal)`. The widget takes its message when it is activated, and when it closes the manager opens the screen again if the queue is not empty.

`Public/UIFramework/ConfirmOverlayWidget.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UIFramework/ScreenBaseWidget.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "ConfirmOverlayWidget.generated.h"

UCLASS(Abstract)
class THEAWAKEN_API UConfirmOverlayWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The Blueprint child shows the text, builds one button per entry and focuses the safe button.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onConfigured(const FText& message, const TArray<FText>& buttonTexts, int32 safeButtonIndex);

    // Called each second while a timeout runs; secondsLeft counts down to 0.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onCountdown(int32 secondsLeft);

    // The Blueprint button calls this with its index.
    UFUNCTION(BlueprintCallable, Category="Confirm")
    void pressButton(int32 buttonIndex);

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    void tickSecond();
    void answer(int32 buttonIndex, bool timedOut);

    FS_UIShowConfirmMessage current;
    int32 secondsLeft = 0;
    bool answered = false;
    FTimerHandle countdownHandle;
};
```

`Private/UIFramework/ConfirmOverlayWidget.cpp`

```cpp
#include "UIFramework/ConfirmOverlayWidget.h"
#include "UIFramework/LocalUIManager.h"
#include "SettingsFramework/02Tags/T_SettingsFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"

void UConfirmOverlayWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    ULocalUIManager* manager = GetOwningLocalPlayer()->GetSubsystem<ULocalUIManager>();
    if(manager == nullptr || !manager->takeNextConfirm(current)){
        requestClose();
        return;
    }
    answered = false;
    TArray<FText> texts;
    for(int32 index = 0; index < current.buttonKeys.Num(); index++){
        texts.Add(manager->resolveText(current.buttonKeys[index]));
    }
    onConfigured(manager->resolveText(current.messageKey), texts, current.defaultButtonIndex);
    if(current.timeoutSeconds > 0.0f){
        secondsLeft = FMath::CeilToInt(current.timeoutSeconds);
        onCountdown(secondsLeft);
        // One-second timer of the game instance's timer manager: no Tick, no polling.
        GetGameInstance()->GetTimerManager().SetTimer(countdownHandle, this, &UConfirmOverlayWidget::tickSecond, 1.0f, true);
    }
}

void UConfirmOverlayWidget::NativeOnDeactivated(){
    GetGameInstance()->GetTimerManager().ClearTimer(countdownHandle);
    Super::NativeOnDeactivated();
}

void UConfirmOverlayWidget::tickSecond(){
    secondsLeft--;
    onCountdown(FMath::Max(secondsLeft, 0));
    if(secondsLeft <= 0){
        answer(current.defaultButtonIndex, true);   // behaves as the default button
    }
}

void UConfirmOverlayWidget::pressButton(int32 buttonIndex){
    answer(buttonIndex, false);
}

void UConfirmOverlayWidget::answer(int32 buttonIndex, bool timedOut){
    if(answered){
        return;
    }
    answered = true;
    GetGameInstance()->GetTimerManager().ClearTimer(countdownHandle);
    if(UGameplayMessageSubsystem* router = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>()){
        FS_UIConfirmAnsweredMessage message;
        message.requestId = current.requestId;
        message.buttonIndex = buttonIndex;
        message.timedOut = timedOut;
        router->BroadcastMessage(T_UI_Confirm_Answered, message);
    }
    requestClose();
}
```

Add the two tags `UI.Request.ShowConfirm` and `UI.Confirm.Answered` and the screen tag `UI.Screen.Confirm` (Appendix C); `T_UI_Confirm_Answered` is declared in `T_UIFramework.h`. This extends the request path of Step 4.2 by one request; nothing else in Step 4 changes.

### Step 13.8 — Audio: volumes and output device

**Volumes — one owner, one applier.** The settings class **owns** the five slider values (`E_SettingsValue::VolumeMaster` to `VolumeAmbient`, 0 to 1, defaults from the data ranges). **Doc R09 applies them**: on `Settings.Changed` it re-reads the five numbers (`getValue`) and sets its bus levels, and it applies them once at boot before the Main Menu draws (R09 3.12). The UI never touches a bus. The UI bus follows the Effects slider (R09, PROPOSED). The Reference Project applied the sound mix from inside its widgets (the code was not supplied) and saved the volumes in a game-instance SaveGame; **neither is ported** (D-27, D-28). The panel is Step 13.18.

**Dragging a slider** calls `setValue(volume, v, false)` on each change (stores the value, raises `Settings.Changed`, no disk write) and `setValue(volume, v, true)` once when the slider is **released** (D-29). R09's re-read is five reads, cheap enough for every drag step.

**Output device — the Reference Project's built logic, ported (D-36).** The Reference Project listed output devices and swapped them in its game-instance Blueprint with four events, and **that logic works**, so it is ported as it is, into one game-instance subsystem. R09 3.12 lists five sliders only, so this is a **request to the Doc R09 owner** (a change report to R09): R09 may take the subsystem over unchanged, or it stays in the settings framework until R09 does. What the four Blueprint events did:

| Reference event | What it did | Here |
|---|---|---|
| `AutoSwapOutputDevice` | Binds `DefaultRenderDeviceChanged` of the audio device notification subsystem, then calls `GetAvailableAudioOutputDevices` with `OnGotStartupOutputDevices` | `start()` |
| `OnGotStartupOutputDevices(devices)` | Loops (with break) over the devices; at the first with `bIsSystemDefault` calls `SwapAudioOutputDevice(its DeviceId, OnCompleteDeviceSwap)` | `onGotDevices` |
| `OnAudioDefaultDeviceChanged(role, deviceId)` | The system default changed: `SwapAudioOutputDevice(deviceId, OnCompleteDeviceSwap)` | `onDefaultDeviceChanged` |
| `OnCompleteDeviceSwap(result)` | Switch on the result state: Failure prints a problem line; Success calls the dispatcher `OnOutputDeviceSwapped` | `onSwapCompleted` |

`Public/SettingsFramework/AudioOutputDeviceSubsystem.h` and `Private/SettingsFramework/AudioOutputDeviceSubsystem.cpp` (**the delegate types and names are the audio mixer module's; confirm them against the 5.8 headers, Appendix F.1**; the Blueprint nodes are `UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices`, `SwapAudioOutputDevice` and `UAudioDeviceNotificationSubsystem::DefaultRenderDeviceChanged`):

```cpp
// .h
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioMixerBlueprintLibrary.h"
#include "AudioOutputDeviceSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_OutputDeviceSwapped);

UCLASS()
class THEAWAKEN_API UAudioOutputDeviceSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Asynchronous. The panel binds a callback to the result (the device list).
    void requestOutputDevices(const FOnAudioOutputDevicesObtained& callback);

    // Swaps to a device, or to the system default when the id is empty or not found.
    UFUNCTION(BlueprintCallable, Category="Audio")
    void swapOutputDevice(const FString& deviceId);

    // Raised when a swap succeeded (the panel refreshes its list and the current device).
    UPROPERTY(BlueprintAssignable)
    FD_OutputDeviceSwapped onOutputDeviceSwapped;

private:
    UFUNCTION()
    void onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices);

    UFUNCTION()
    void onDefaultDeviceChanged(EAudioDeviceChangedRole role, const FString& deviceId);

    UFUNCTION()
    void onSwapCompleted(const FSwapAudioOutputResult& result);
};

// .cpp
#include "SettingsFramework/AudioOutputDeviceSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "UIFramework/AwakenUILog.h"
#include "AudioDeviceNotificationSubsystem.h"

void UAudioOutputDeviceSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // Follow the system default from the start.
    if(UAudioDeviceNotificationSubsystem* notifications = UAudioDeviceNotificationSubsystem::Get()){
        notifications->DefaultRenderDeviceChanged.AddDynamic(this, &UAudioOutputDeviceSubsystem::onDefaultDeviceChanged);
    }
    FOnAudioOutputDevicesObtained callback;
    callback.BindDynamic(this, &UAudioOutputDeviceSubsystem::onGotDevices);
    requestOutputDevices(callback);
}

void UAudioOutputDeviceSubsystem::requestOutputDevices(const FOnAudioOutputDevicesObtained& callback){
    UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(GetGameInstance(), callback);
}

void UAudioOutputDeviceSubsystem::swapOutputDevice(const FString& deviceId){
    FOnCompletedDeviceSwap done;
    done.BindDynamic(this, &UAudioOutputDeviceSubsystem::onSwapCompleted);
    UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(GetGameInstance(), deviceId, done);
}

// Startup device list: the stored device when it is present,
// else the system default (the first device with the system-default flag).
void UAudioOutputDeviceSubsystem::onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    const FString stored = (settings != nullptr) ? settings->getOutputDeviceId() : FString();
    for(int32 index = 0; index < devices.Num() && !stored.IsEmpty(); index++){
        if(devices[index].DeviceId == stored){
            swapOutputDevice(stored);   // AWAKEN: the player's own choice wins
            return;
        }
    }
    for(int32 index = 0; index < devices.Num(); index++){
        if(devices[index].bIsSystemDefault){
            swapOutputDevice(devices[index].DeviceId);
            return;                      // the loop breaks at the first system default
        }
    }
}

// The system default changed. AWAKEN: a player who chose a device
// keeps it; only a player on "System default" (empty id) follows the system.
void UAudioOutputDeviceSubsystem::onDefaultDeviceChanged(EAudioDeviceChangedRole role, const FString& deviceId){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings != nullptr && !settings->getOutputDeviceId().IsEmpty()){
        return;
    }
    swapOutputDevice(deviceId);
}

void UAudioOutputDeviceSubsystem::onSwapCompleted(const FSwapAudioOutputResult& result){
    if(result.Result == ESwapAudioOutputDeviceResultState::Failure){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Audio: the output device swap failed"), *getUIRoleName(nullptr));
        return;
    }
    onOutputDeviceSwapped.Broadcast();
}
```

- The settings class stores the chosen id (`outputDeviceId`; empty means "System default"); the Options panel calls `setOutputDeviceId` and `swapOutputDevice`. On a stored id that is no longer present the device list (Step 13.18) shows "System default" and `onGotDevices` falls back to the system default.
- `Audio.OutputDeviceChanged` (Appendix B) is the local message R09 or this subsystem raises from `onOutputDeviceSwapped`; the panel may bind the dispatcher directly instead until R09 takes it over.
- A device name shown to the player is the platform's own string (like a platform name, B17 rule 7), not a text key; the row label "Output device" is a key.

### Step 13.9 — Controls (its own subsystem) and gamepad

**The Controls panel is Blueprint-only in the Reference Project** (Step 13.20 lists exactly what its graph does). Here the enumeration and the rebinding become `UControlsSettingsSubsystem`, a `ULocalPlayerSubsystem` (Enhanced Input user settings belong to each local player), **separate from the settings class** (designer-confirmed).

**Set up.**
1. **Project Settings > Engine > Enhanced Input > Enable User Settings** on. Without it there is no user-settings object.
2. In every `IMC_*` (Step 5.2) mark which actions the player may rebind. In Enhanced Input an action is player-mappable when its **Input Action** has player-mappable key settings (a mapping name and a category), or when the individual mapping in the IMC overrides that. **Leave `IA_Pause` and the UI Back/navigation actions without it**: they are then never listed. Confirm the exact property names in 5.8 (F.1).
3. Keyboard and mouse **and** gamepad keys are mappings of the **same** Input Actions in the same IMCs (no extra contexts). Each rebindable action row shows one keyboard/mouse key and one gamepad key, told apart by `FKey::IsGamepadKey()`; confirm how the 5.8 slots are assigned (F.1).
4. Register every rebindable IMC with the user settings so that it lists **inactive** contexts too (Build, Dialogue and the rest are not active while the player is in Gameplay): `RegisterInputMappingContext` for each IMC of `contextsByMode` at the player's first setup. The Reference Project's panel waited for its character to say "the context is registered" (`OnIMCRegistered`); the subsystem registers them itself.

**The fixed actions.** `IA_Pause`: Escape, and Start on a gamepad. UI Back: Escape, and B or Circle on a gamepad. UI navigation: arrows/D-pad and the confirm key. They sit in `IMC_UIGlobal` as **non-mappable** mappings. The Controls tab never shows them. (B17 3.3 says everything except interaction is a rebindable data mapping; Pause and Back become two named exceptions, D-25.)

**The reserved-key rule.** Hiding the action does not stop a player giving Escape to another action. Before `MapPlayerKey`, the subsystem builds the set of keys used by **non-mappable mappings in contexts that are active together** (everything in `IMC_UIGlobal`) and refuses a new key that is in it, with the reason tag `Reason.Settings.KeyReserved` (shown as a line, R10). The same check covers gamepad keys (Start, B or Circle, the D-pad).

**Conflicts.** A key already used by another action **in a context set that is active together** (the sets of Step 5.1: Gameplay, Build, Screen, Dialogue, Menu) asks "Swap or cancel?" through the generic confirm overlay (Step 13.7: two buttons, no timeout) with the request message key `UI.Settings.Controls.Conflict`; Swap exchanges the two keys, Cancel changes nothing. The same key in two contexts that are never active together is allowed.

Declare the reason tag in `Public/SettingsFramework/02Tags/T_SettingsFramework.h` (and define it in the `.cpp`, as in Step 2.3):

```cpp
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Reason_Settings_KeyReserved);
// .cpp
UE_DEFINE_GAMEPLAY_TAG(T_Reason_Settings_KeyReserved, "Reason.Settings.KeyReserved");
```

It needs a row in `DT_ReasonText` (Doc R10) and the key `UI.Settings.Controls.KeyReserved`; a reason is a data row, never new code.

`Public/SettingsFramework/ControlsSettingsSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "SettingsFramework/01Structs/S_SettingsFramework.h"
#include "ControlsSettingsSubsystem.generated.h"

class UEnhancedInputUserSettings;
class UInputMappingContext;

UCLASS()
class THEAWAKEN_API UControlsSettingsSubsystem : public ULocalPlayerSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;

    // Rows for the Controls tab, already filtered to rebindable actions (the fixed ones are never in it).
    UFUNCTION(BlueprintCallable, Category="Controls")
    TArray<FS_ControlsRow> getRows() const;

    // Returns an empty tag when the key was mapped; else the refusal reason.
    UFUNCTION(BlueprintCallable, Category="Controls")
    FGameplayTag tryRebind(FName mappingName, bool gamepad, FKey newKey);

    UFUNCTION(BlueprintCallable, Category="Controls")
    void resetAll();          // profile back to default; the engine's own file is rewritten

    bool isKeyReserved(const FKey& key) const;
    FName findConflict(FName mappingName, const FKey& newKey) const;

private:
    UEnhancedInputUserSettings* getUserSettings() const;

    // The contexts of the fixed actions (IMC_UIGlobal) and the rebindable ones, from DA_UIConfig.
    TArray<const UInputMappingContext*> collectContexts(bool fixedOnly) const;
};
```

`Private/SettingsFramework/ControlsSettingsSubsystem.cpp` (**every Enhanced Input user-settings call below is from memory of the 5.x API and appears in Appendix F.1; the Reference Project's Blueprint used `GetUserSettings`, `FindMappingsInRow`, `IsActionKeyMappingPlayerMappable` and `ResetKeyProfileToDefault` with the profile tag `InputUserSettings.Profiles.Default`, which confirms those exist**):

```cpp
#include "SettingsFramework/ControlsSettingsSubsystem.h"
#include "SettingsFramework/AwakenGameUserSettings.h"
#include "SettingsFramework/DA_SettingsConfig.h"
#include "SettingsFramework/02Tags/T_SettingsFramework.h"
#include "UIFramework/AwakenUISettings.h"
#include "UIFramework/AwakenUILog.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputLibrary.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "InputMappingContext.h"

UEnhancedInputUserSettings* UControlsSettingsSubsystem::getUserSettings() const{
    const ULocalPlayer* localPlayer = GetLocalPlayer();
    const UEnhancedInputLocalPlayerSubsystem* input = (localPlayer != nullptr) ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    return (input != nullptr) ? input->GetUserSettings() : nullptr;
}

TArray<const UInputMappingContext*> UControlsSettingsSubsystem::collectContexts(bool fixedOnly) const{
    TArray<const UInputMappingContext*> result;
    const UDA_UIConfig* config = GetDefault<UAwakenUISettings>()->uiConfig.LoadSynchronous();
    if(config == nullptr){
        return result;
    }
    // The contexts of every input mode (DA_UIConfig, Step 5.1). IMC_UIGlobal holds the fixed actions.
    for(const FS_UIModeContexts& modeContexts : config->contextsByMode){
        for(const TSoftObjectPtr<UInputMappingContext>& soft : modeContexts.contexts){
            const UInputMappingContext* context = soft.LoadSynchronous();
            if(context != nullptr && (context == config->globalContext.LoadSynchronous()) == fixedOnly){
                result.AddUnique(context);
            }
        }
    }
    return result;
}

void UControlsSettingsSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Controls: no Enhanced Input user settings (is 'Enable User Settings' on?)"), *getUIRoleName(nullptr));
        return;
    }
    // Register every rebindable context so that inactive ones are listed too.
    for(const UInputMappingContext* context : collectContexts(false)){
        userSettings->RegisterInputMappingContext(context);
    }
}

TArray<FS_ControlsRow> UControlsSettingsSubsystem::getRows() const{
    TArray<FS_ControlsRow> rows;
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    if(userSettings == nullptr || userSettings->GetCurrentKeyProfile() == nullptr){
        return rows;
    }
    // One row per mapping name; the first key that is not a gamepad key is the keyboard key,
    // the first gamepad key is the gamepad key.
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetCurrentKeyProfile()->GetPlayerMappingRows()){
        FS_ControlsRow row;
        row.mappingName = pair.Key;
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            row.category = FName(*mapping.GetDisplayCategory().ToString());
            const FKey key = mapping.GetCurrentKey();
            if(key.IsGamepadKey()){
                if(!row.gamepadKey.IsValid()){ row.gamepadKey = key; }
            }else{
                if(!row.keyboardKey.IsValid()){ row.keyboardKey = key; }
            }
        }
        const FName* labelKey = (config != nullptr) ? config->actionTextKeys.Find(pair.Key) : nullptr;
        row.labelKey = (labelKey != nullptr) ? *labelKey : pair.Key;   // no entry: the panel shows [name] (R10)
        rows.Add(row);
    }
    return rows;
}

bool UControlsSettingsSubsystem::isKeyReserved(const FKey& key) const{
    for(const UInputMappingContext* context : collectContexts(true)){
        for(const FEnhancedActionKeyMapping& mapping : context->GetMappings()){
            if(mapping.Key == key){
                return true;
            }
        }
    }
    return false;
}

FName UControlsSettingsSubsystem::findConflict(FName mappingName, const FKey& newKey) const{
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr || userSettings->GetCurrentKeyProfile() == nullptr){
        return NAME_None;
    }
    // Same key, another mapping name. Contexts that are never active together may share a key:
    // keep that rule in one place by comparing only inside the same active set (Step 5.1).
    // First version: any other mapping with this key is a conflict.
    for(const TPair<FName, FKeyMappingRow>& pair : userSettings->GetCurrentKeyProfile()->GetPlayerMappingRows()){
        if(pair.Key == mappingName){
            continue;
        }
        for(const FPlayerKeyMapping& mapping : pair.Value.Mappings){
            if(mapping.GetCurrentKey() == newKey){
                return pair.Key;
            }
        }
    }
    return NAME_None;
}

FGameplayTag UControlsSettingsSubsystem::tryRebind(FName mappingName, bool gamepad, FKey newKey){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return FGameplayTag();
    }
    if(isKeyReserved(newKey)){
        return T_Reason_Settings_KeyReserved;
    }
    FMapPlayerKeyArgs args;
    args.MappingName = mappingName;
    args.NewKey = newKey;
    // Slot: the keyboard key is the first slot and the gamepad key is the second (confirm, F.1).
    args.Slot = gamepad ? EPlayerMappableKeySlot::Second : EPlayerMappableKeySlot::First;
    FGameplayTagContainer failure;
    userSettings->MapPlayerKey(args, failure);
    if(!failure.IsEmpty()){
        return failure.First();
    }
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
    return FGameplayTag();
}

void UControlsSettingsSubsystem::resetAll(){
    UEnhancedInputUserSettings* userSettings = getUserSettings();
    if(userSettings == nullptr){
        return;
    }
    // The engine object owns its file, so only the reset and the save are needed.
    userSettings->ResetKeyProfileToDefault(FGameplayTag::RequestGameplayTag(TEXT("InputUserSettings.Profiles.Default")));
    userSettings->ApplySettings();
    userSettings->SaveSettings();
    if(UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get()){
        settings->broadcastChanged();
    }
}
```

> **Two things this code leaves to the build.** (1) `findConflict` is the simple version (any other mapping with the same key). The "active together" rule of the Conflicts paragraph needs the context sets of Step 5.1; refine it when the sets exist, because the same key in two contexts that are never active together is allowed. (2) `collectContexts` reads `contextsByMode` and `globalContext` from `DA_UIConfig`; use the real member names of Step 2.5.

> **As built (the C++ module, checked 2026-12-10).** The file in the project differs from the listing above in four ways that the Controls Blueprints depend on. (1) `UControlsSettingsSubsystem` has `UPROPERTY(BlueprintAssignable) FD_ControlsRowsChanged onRowsChanged`, raised by `tryRebind` **and** by `resetAll` (the delegate type is in `S_UIHUDSettingsFramework.h`). (2) `resetAll` calls `ResetKeyProfileIdToDefault(GetActiveKeyProfileId(), failureReason)`; the `FGameplayTag` overload used by the listing above is deprecated in 5.8. (3) `isKeyReserved` and `findConflict` are plain C++ functions: **they are not `UFUNCTION`s, so Blueprint cannot call them**. (4) `tryRebind` returns only `Reason.Settings.KeyReserved` or an engine failure tag; it has **no conflict result and there is no `swapKeys`**, so the "Swap or cancel" question of this step cannot be asked from Blueprint yet (open point D-46). In Blueprint the types appear without their C++ prefix: the struct as `S Controls Row` (`FS_ControlsRow`), and the subsystem through the node **Get ControlsSettingsSubsystem** (a Local Player Subsystem getter with no input pin); it is not offered as a variable type, so no variable is created for it.

The label key of a row comes from `DA_SettingsConfig.actionTextKeys` (action mapping name to text key); an action with no entry shows its name in square brackets as R10 does for a missing key. Engine calls to confirm (F.1): `UEnhancedInputLocalPlayerSubsystem::GetUserSettings`, `UEnhancedInputUserSettings::GetCurrentKeyProfile`, `MapPlayerKey` and its `FMapPlayerKeyArgs`, `GetPlayerMappingRows`, `ResetKeyProfileToDefault`, `RegisterInputMappingContext`.

**The second local file.** The engine keeps these mappings in its own input-settings save (named by the Enhanced Input user-settings class, the file the Reference Project's Reset deletes when it resets the profile). It is local, per machine, never replicated and never a Save-framework slot, so B17 3.13 still holds; it is simply a **second** file next to `GameUserSettings.ini` (D-30). Do not copy it into the settings class.

**Press once instead of hold** (`PressOnceInsteadOfHold`, Step 13.10) is stored with the other values; Doc B18 3.6 reads it for both devices.

### Step 13.10 — Comfort, language and gamepad values

All in `numberValues` of the settings class, by `E_SettingsValue`, with their range and default in `DA_SettingsConfig.valueRanges` (read with `getValue`, written with `setValue`, Step 13.5):

| Value | Range (PROPOSED) | Read by |
|---|---|---|
| `HideHud` (0 or 1) | 0 to 1 | the UI (Step 7.4, `readHideHudSetting`) |
| `ScreenEffectIntensity` | minimum = `DA_UIConfig.screenEffectIntensityMinimum` (above 0), maximum 1 | Doc B04 |
| `CameraShakeScale`, `HeadBobScale` | 0 to 1 (zero is allowed) | Doc B04 |
| `FieldOfView` | the range Doc B04 gives | Doc B04 |
| `PressOnceInsteadOfHold` (0 or 1) | 0 to 1 | Doc B18 3.6 |
| `SubtitlesEnabled` | 0 to 1 | Doc R09 (the subtitle setting) |
| `StickDeadzone` | 0.05 to 0.5, default 0.2 (PROPOSED) | the input setup (Step 5.8) |
| `LookSensitivityGamepad` | 0.25 to 3, default 1 (PROPOSED) | Doc B04 |
| `InvertLookY` (0 or 1) | 0 to 1 | Doc B04 |
| `VibrationEnabled` (0 or 1) | 0 to 1 | whoever plays force feedback (Doc B21) |

`setValue` clamps to the range, so the screen effect intensity can never reach zero. **Language** is `cultureName`: the Language row calls `ULocalizationService::SetCulture` (Doc R10) and `setCultureName`; R10 reads it at boot (the Blueprint wiring of the Language row is Step 13.22). The gamepad values and the comfort values are **consumed by the owning framework** on `Settings.Changed`; this phase only stores them. The deadzone is applied by the input setup (the stick axis settings of the engine's input settings, confirm in F.1); that is a **GUIDE CHOICE**.

### Step 13.11 — The Options screen (panels, rows, Reset, saving)

**PORT of the Reference Project's built shape** (not a rewrite): one Options screen (`UI.Screen.Options`, Blueprint `W_Settings`) with a tab list and an animated switcher; the panels share one base class (`W_OptionPanel`) with a scrolling row list and the **Reset** and **Back** buttons. **There is no description or preview column** (D-37). Panels: **Graphics, Display, Audio, Controls, Language**. The Account tab of the Reference Project is **not** built.

The widgets are the Reference Project's **Blueprints**; their exact wiring is in Steps 13.15 to 13.21:

| Widget | Step |
|---|---|
| `W_OptionCycle` (the row) | 13.15 |
| `W_GraphicsOptions` (built and checked in the Reference Project) | 13.16 |
| `W_Settings` (the shell), `W_OptionPanel` (the base) | 13.17 |
| `W_TabList` and `WB_TabButton` (the tab row of the shell, built) | 13.17.1 |
| `W_Settings`, as built | 13.17.2 |
| `W_Slider`, `W_AudioOptions` | 13.18 |
| `W_DisplayOptions` (designed, never built) | 13.19 |
| `W_ControlOptions`, `W_ControlCategory`, `W_KeyBinding` | 13.20 |
| The first-launch benchmark in the loading cover | 13.21 |
| `W_LanguageOptions` (the Language panel, built) | 13.22 |

**Rules that hold for every panel (the Reference Project's, kept):**
1. A row is `W_OptionCycle` (a choice) or `W_Slider` (a number). A programmatic refresh (`UpdateSelection`) **never raises the change event**, so refreshing cannot loop or save twice (Step 13.15 rule 1). The Reference Project matched rows **by display text**; that stays (Step 13.15 rule 2: the texts of one row must be unique) because it is built and works. v3's "index-based rows" are **withdrawn**.
2. A row change applies at once and saves **once** (`SaveSettings()` after each change; `applyPreset` saves itself). **Sliders** apply live while dragged and save on release (`setValue(..., false)` then `setValue(..., true)`, Step 13.18).
3. **Reset per panel** (the Reference Project's three meanings, kept):
   - **Graphics:** `applyRecommendedGraphics()` (the benchmark tier's preset, the fallback tier if none), with no confirmation. It does not run the benchmark again and there is no benchmark button.
   - **Display:** discard any pending risky change first, then every Display row back to its default. Resetting Screen Mode, Resolution or Monitor goes through Keep or Discard again.
   - **Audio:** the five volumes to their data defaults and the output device to "System default".
   - **Controls:** `resetAll()` of the Controls subsystem; this does not touch Graphics or Audio.
   - **Language:** no Reset button (the language is not "reset").
4. **Gamepad:** every panel is navigable by focus, `W_Settings` hands focus to the active panel's first row (`GetFirstRow`, Step 13.17), and Back is the fixed Back action (Step 5.8).
5. **`UI.Screen.Options`** in `DA_UIScreenRegistry` is `W_Settings`, **re-parented onto `UScreenBaseWidget`** so Back and the close action work like every other screen. Keep its input mode `Menu`. **(v5) Only the Main Menu opens it with** `openScreen(T_UI_Screen_Options, ...)`. Only the outermost Options widget becomes a `UScreenBaseWidget`; **do not rewrite the working panels** (v3's C++ `UOptionPanelBase` is withdrawn).

### Step 13.12 — `Settings.Changed`

The settings class broadcasts **from one place**, `broadcastChanged()` (Step 13.5), never from widgets. It runs from the `SaveSettings` override (so every save raises it once, which covers every Graphics and Display change because the panels already call `SaveSettings`, D-35), from `setValue(..., false)` (a slider being dragged), and from a successful Controls rebind or reset. It is local only; no payload (D-3). The UI listens to `Settings.Changed` for exactly two things: re-read the **Hide HUD** setting (`hudRoot->setHiddenBySetting(readHideHudSetting())`) and rebuild any screen that cached a setting. Add that listener to `registerMessageListeners()`. Doc R09, R10, B21, B04 and B18 and `UDisplayGradeSubsystem` (Step 13.6) listen to the same message in their own code.

Replace the stub `readHideHudSetting()` with `UAwakenGameUserSettings::get()->getValue(E_SettingsValue::HideHud) > 0.5f`. The value lives in the **local file**, not in any save.

### Step 13.13 — First launch and startup order

1. **Startup (every launch):** the game instance's `Init` calls `applyNonNativeSettings()` (Step 13.5). R09 and R10 apply their values at boot, and `UAudioOutputDeviceSubsystem` (Step 13.8) follows.
2. **First launch only:** when `shouldRunInitialBenchmark()` is true, the **Loading cover** (Doc B16, GUIDE CHOICE D-31) runs the Reference Project's flow (Step 13.21): it shows the key `UI.Settings.Benchmark.Running` ("Initializing game settings...") with the bar filled, plays the fill animation, and **when the animation has finished** calls `runFirstLaunchSetup(10, 1.0, 1.0)` and continues. The call blocks the game thread, which is why the text is drawn first. After a success the tier is stored and later launches skip it. After two failures it stops and the fallback preset (Medium) stays.
3. A settings object that is missing (no `UAwakenGameUserSettings`, because the project class is not set) must **not** hang the cover: log an error and continue (the Reference Project's `CastFailed` pin was left unwired; Step 13.21).

### Step 13.14 — Check the rules; later additions

- Settings never replicate, never go to the host, never enter a save slot (open a save file and confirm no setting is in it).
- Changing a setting changes no gameplay result (try each Graphics, Audio and Display row in a listen-server test; the other player sees no change in the world).
- The screen effect intensity slider cannot go to zero; camera shake and head bob can.
- Language changes with no restart and screens rebuild their text (Step 6.1). **v3.7:** nothing in the UI C++ listens to `Localization.CultureChanged`, so the Options screen is closed and reopened by the Language panel (Step 13.22, D-59); other open screens are not rebuilt by it.
- Press once instead of hold is read by Doc B18 (an Interaction check, not a UI one).
- A Keep or Discard change that is not answered reverts (timeout, scene start, closing the Options screen). Pause and Back never appear in the Controls tab, and no other action can be given Escape or Start.
- **The upscaling code is the Reference Project's.** Test it on the hardware matrix of Step 13.16; if something fails, compare with the Reference Project's `ProjectGameUserSettings.cpp` before changing it (Step 13.5 lists the only new lines).
- If the designer adds more settings later, **ask for the updated Reference Project settings and C++ again** (notice, rule F), repeat the review (Appendix E), add the option as a new row **below the Upscaling group** of `DT_GraphicsOptions` (Step 13.3) or the value to `E_SettingsValue`, and add it to the Settings table of Appendix B. Adding a setting never changes a framework: it is data and a `Settings.Changed` reader (Doc02 19.8, Extension rule).

### Step 13.15 — Blueprint wiring: the option row `W_OptionCycle`

**KEEP the Reference Project's Blueprint panels; do not rebuild them in C++ (D-34).** v3 replaced them with C++ widget classes of its own. They were built, compiled and checked in the editor by the designer; Steps 13.15 to 13.21 write down **their exact wiring** (taken from the decompiled graphs and the design notes) so an agent can rebuild them node for node in The Awaken, with only the changes listed in the "Awaken changes" tables. Blueprint asset names are the Reference Project's (`W_*`); rename them to the project's own widget prefix if it has one (the C++ side of this guide never refers to them). Variables and functions inside these Blueprints keep the PascalCase of the Blueprint editor; Doc02 20 governs C++ only.

`W_OptionCycle` is one row: a label and a `ComboBoxString`. It is the base of every discrete choice (Graphics, Display, Audio device, Language).

**Variables** (all Instance Editable; the first four also *Expose on Spawn*):

| Variable | Type | Purpose |
|---|---|---|
| `OptionsArray` | Array of Text | The choices, in order. Position in the array = option value |
| `DefaultSelectedIndex` | int | The position shown when the row is created |
| `InText` | Text | The row label |
| `optionType` | `E_SettingsOption` (the native enum, Step 13.3) | Which option this row is. **Lower-case `o`** exactly as in the Reference Project |
| `SelectedIndex` | int | Updated on every selection change |

**Event dispatchers:** `OnOptionChanged(SelectedOption: int)` and `OnOptionChangedWithType(OptionType: E_SettingsOption, SelectedIndex: int)`.

**Functions:**
- `GetSelectedIndex()` returns `SelectedIndex`.
- `UpdateSelection(InValue: int)`: **only** `SetSelectedIndex(InValue)` on the combo box. Nothing else. (The Reference Project removed the old `markedAsCustom` line; `MarkAsCustom` and `markedAsCustom` are **not built** in The Awaken, because there is no older panel that calls them. Custom is shown by `UpdateSelection(4)` on the Overall row.)
- `PreConstruct`: loop over `OptionsArray` calling `AddOption(text)` on the combo box, then `SetSelectedIndex(DefaultSelectedIndex)`, then set the label text to `InText`. `InitializeOptions` always passes a valid index, so there is no branch.
- Two hover events (`OnMouseEnter`, `OnMouseLeave`) change the row style (the designer's own look; not needed for function).

**The selection-changed event** (a designer-bound event of the combo box, bound once; do **not** add a second binding in C++), in this exact order:
1. `ForEachLoopWithBreak` over `OptionsArray`. For each entry compare the entry (as a string) with the combo box's selected option.
2. On the first match set `SelectedIndex` to the loop index and break.
3. On `Completed`: branch on **`SelectionType != Direct`**.
4. If true: call `OnOptionChanged(SelectedIndex)`, then, chained after it, `OnOptionChangedWithType(optionType, SelectedIndex)`.

**The three rules this depends on (do not break them):**

1. **A programmatic change never raises the events.** `SetSelectedIndex` from code is reported as `Direct`, so the branch in step 3 is false. This is why `UpdateSelection` can refresh every row without the handlers running again (no loops, no double saves). Never remove that branch.
2. **Matching is by display text.** Every entry of one row's `OptionsArray` must have a **different text**. An entry whose text is not in the array is not tracked (`SelectedIndex` keeps its old value). That is why **Custom is a real entry** of the Overall row. With text keys (below) the rule applies to the **resolved** texts: two keys of one row must not resolve to the same text in any language.
3. **The value is the position.** The option number and the list position are the same thing: the keys of a row's `option` map run 0..N-1 with no gaps. DLSS works as "remove key 3" only because it is the **last** entry of Upscaling.

> **Awaken change (D-29).** The Reference Project's rows received plain Text and the label came from the enum entry name (cannot be translated). In The Awaken `W_GraphicsOptions` resolves every key of the data row with `ULocalUIManager::resolveText` (Step 6.1) **before** it creates the row, so `OptionsArray` and `InText` are already localized Text and this widget does not change. After a language change the Options screen is rebuilt (Step 6.1), which rebuilds every row.

### Step 13.16 — Blueprint wiring: `W_GraphicsOptions`

`W_GraphicsOptions` is a child of `W_OptionPanel` (Step 13.17). **Variables:**

| Variable | Type | Purpose |
|---|---|---|
| `AsAwakenGameUserSettings` | `UAwakenGameUserSettings` reference | Set in `PreConstruct` from the cast below |
| `AllOptions` | Map: `E_SettingsOption` to `W_OptionCycle` | Every **non-Overall** row, filed by option |
| `OverallOptions` | `W_OptionCycle` | The Overall row (one row, so a variable) |
| `DT_GraphicsOptions`, `DT_GraphicsPresets` | Data table references | The two tables of Step 13.3. Presets are read **by row name** in `RefreshOverall` |
| `FilteredOptionMap`, `GraphicsOptionType`, `LocalLoopIndex` | local to the functions | |

**`PreConstruct`:** call the parent `PreConstruct`; `GetGameUserSettings` → cast to `AwakenGameUserSettings` → set `AsAwakenGameUserSettings` → `InitializeOptions()`. The cast's `CastFailed` pin is **not left empty**: print and log "Graphics panel: wrong Game User Settings Class" (Step 13.4) (the Reference Project left it unwired).

**`InitializeOptions`** — the list is built **once**, when the panel opens, in **two loops**. Do not merge them (the Reference Project's notes: the two-loop form is a deliberate readability trade-off that depends on the locked-rows rule of Step 13.3).

Setup:
1. Call the parent `InitializeOptions`.
2. `Map_Clear(AllOptions)`; set `OverallOptions` to empty; `SC_Scroll.ClearChildren()` (this also removes old separators on a rebuild).
3. If `DT_GraphicsOptions` is not set, stop (print and log).
4. `GetDataTableRowNames(DT_GraphicsOptions)`.

**Loop A, rows with array index 0 to 16** (`ForEachLoopWithBreak` over the row names, first node a **Branch: `Array Index < 17`**; the false branch does nothing, so the last four iterations are skipped):
1. `GetDataTableRow` (on `RowNotFound`: print "InitializeOptions first loop failed"). Set `GraphicsOptionType` = the row's `optionType`; set `FilteredOptionMap` = the row's `option` (the **copy** of the map; never edit the table's own).
2. Build the two arrays: the **keys** and the **texts** (the values resolved from text keys, see below). The Reference Project used `Map_Keys` and `Map_Values`.
3. **Starting index** = `Select` on `(Array_Find(keys, GetOptionsValue(GraphicsOptionType)) < 0)`: if the saved value is found in the keys, its position; otherwise the position of the row's `defaultValue` in the keys. For the **Overall** row this value is not meaningful (Overall is set by `RefreshOverall` at the end).
4. `CreateWidget(W_OptionCycle)` with the exposed pins: `OptionsArray` = the texts, `DefaultSelectedIndex` = the starting index, `InText` = the resolved label, `optionType` = `GraphicsOptionType`.
5. `SC_Scroll.AddChild(widget)`, then cast the returned slot to `ScrollBoxSlot` and `SetPadding(Margin(0, 4, 0, 4))`. (Fallback if the padding variable misbehaves: a `Make Margin` node plugged straight in.)
6. **File and bind, by option:**
   - If `GraphicsOptionType == Overall`: set `OverallOptions` = the widget and bind its **`OnOptionChanged`** (the index-only dispatcher) to `ChangeOverallValues(SelectedIndex)`.
   - Else: `Map_Add(AllOptions, GraphicsOptionType, widget)` and bind its **`OnOptionChangedWithType`** to the panel's `OnOptionChanged(OptionType, SelectedIndex)`.

After Loop A: add the **first separator**: `Construct Object from Class (Image)` with `Outer = self`, `SetBrush` (the panel's separator brush; a thin `Image`, because an empty border has no height), size 2 px high, `SC_Scroll.AddChild`, padding about 12 above and below (design values, set by eye).

**Loop B, rows with array index 17 to 20** (the Upscaling group: Upscaling, Super Resolution, Frame Generation, Sharpening, in this order). Iterate the same row names; the first Branch is `Array Index < 17` → do nothing; a second Branch `Array Index > 20` → break. Per row, the same body as Loop A (steps 1 to 6) with one addition:
- **Hardware filter (the Upscaling row only):** if `GraphicsOptionType == Upscaling` **and not** `isDlssSupported()`, `Map_Remove(FilteredOptionMap, 3)` **before** the keys and texts are built. Without DLSS the list is Off, TSR, FSR. (Keys 0..2 stay gap-free because DLSS is last.)
- All four rows take the "Else" side of step 6 (none is Overall): `Map_Add` and the `OnOptionChangedWithType` binding.

After Loop B: add the **second separator** (same construction). Then call **`UpdateRowVisibility()`** and then **`RefreshOverall()`**, in this order (the comparison in `RefreshOverall` skips collapsed rows, so the visibility must be right first).

Every row exists after `InitializeOptions`; rows that should not show are **Collapsed** (not Hidden), never removed. So `AllOptions` always holds every non-Overall option, and later code never checks whether a row exists.

> **Awaken change: text keys.** Where the Reference Project wrote `Conv_StringToText(GetEnumeratorNameAsString(type))` for the label, use `resolveText(labelKey)` of the row; where it used `Map_Values` use `resolveText` on each value. Optional hardening (GUIDE CHOICE): instead of `Map_Keys` / `Map_Values` (which rely on the map keeping insertion order), build both arrays by looping `index = 0 .. Length-1` and `Map_Find(index)`; the keys are 0..N-1 by rule, so this gives the same result without depending on map order.

**`UpdateRowVisibility()`** — show or collapse rows that depend on the current state; never create or destroy rows; a collapsed row keeps its stored value. Port as is:

1. Branch on `isGIAllowed(self)` (the world context is the widget).
   - True: `Map_Find(AllOptions, GlobalIllumination).SetVisibility(Visible)`, then the Switch below.
   - False: `SetVisibility(Collapsed)` on the Global Illumination row, then the same Switch (the false pin goes to the Switch's input).
2. `SwitchInteger` on `GetOptionsValue(Upscaling)`. Rows: Super Resolution = option 15, Frame Generation = 16, Sharpening = 17.

| Upscaling value | Super Resolution | Frame Generation | Sharpening |
|---|---|---|---|
| 0 Off | Collapsed | Collapsed | Collapsed |
| 1 TSR | Visible | Collapsed | Collapsed |
| 2 FSR | Visible | Collapsed | Collapsed |
| 3 DLSS, `isFrameGenerationSupported()` true | Visible | Visible | Visible |
| 3 DLSS, `isFrameGenerationSupported()` false | Visible | **Collapsed** | Visible |

Frame Generation and Sharpening stay **DLSS-only** (the Reference Project's decision: FSR does offer its own sharpening and frame generation, but the code only wires them for DLSS; adding them needs new code in `setFrameGeneration` and `setSharpening` plus tests). Use named values for the Upscaling numbers in the Switch (0 Off, 1 TSR, 2 FSR, 3 DLSS) with the comment from the Reference Project's graph: "Upscaling: 0 = Off, 1 = TSR, 2 = FSR, 3 = DLSS".

**`RowMatchTierValue(OptionType, PresetValue) -> bool`** — branch on `Map_Find(AllOptions, OptionType).Value.GetVisibility() == Visible`: true: return `GetOptionsValue(OptionType) == PresetValue`; false: **return true** (a hidden row never blocks a match).

**`RefreshOverall()`** — decide whether Overall shows a tier or Custom. Display only: it never writes a setting.
1. `ForLoopWithBreak` from 0 to 3 (the tier). Set `LocalLoopIndex`.
2. `GetDataTableRow(DT_GraphicsPresets, RowName = Select(isDlssSupported ? [Low_DLSS, Medium_DLSS, High_DLSS, Ultra_DLSS] : [Low_NoDLSS, Medium_NoDLSS, High_NoDLSS, Ultra_NoDLSS], by LocalLoopIndex))`. On `RowNotFound` print "RefreshOverall".
3. Call `RowMatchTierValue(option, row column)` for **each of the 20 options** (Global Illumination, Shadow, Anti-Aliasing, View Distance, Texture Quality, Effects, Reflections, Post Processing, LOD Bias, Anisotropic Filtering, Volumetric Fog, Ambient Occlusion, Bloom, Upscaling, Super Resolution, Frame Generation, Sharpening, Ray Tracing, Motion Blur, Foliage Fade-Out) with the matching column of the preset row.
4. `AND` all twenty results (a tree of `BooleanAND` nodes). If true: `OverallOptions.UpdateSelection(LocalLoopIndex)` and break the loop.
5. `Completed` (no tier matched): `OverallOptions.UpdateSelection(4)` (Custom).

If two tiers ever match, the lowest wins (the loop breaks on the first). The Reference Project's graph keeps its nodes in a hand-built AND tree; a `ForEach` over a small array of (option, column) pairs is an acceptable simplification, but keep the visible-row rule.

**`OnOptionChanged(OptionType, SelectedIndex)`** (every row except Overall):
1. `AsAwakenGameUserSettings.applyOptionValue(OptionType, SelectedIndex)`. **If Step 13.5's test shows the quality level did not take effect, call `Apply Non Resolution Settings` right after this node.**
2. Branch: `OptionType == Upscaling`?
   - **Yes**, and `SelectedIndex != 3` (not DLSS): `applyOptionValue(FrameGeneration, 0)`; `applyOptionValue(Sharpening, 0)`; `Map_Find(AllOptions, FrameGeneration).Value.UpdateSelection(0)`; the same for Sharpening; then `UpdateRowVisibility()`, `RefreshOverall()`, `SaveSettings()`.
   - **Yes**, and `SelectedIndex == 3` (DLSS): `UpdateRowVisibility()`, `RefreshOverall()`, `SaveSettings()`.
   - **No:** `RefreshOverall()`, `SaveSettings()`.

The forced Off values close the item left open in the Reference Project's Part 3: a hidden Frame Generation or Sharpening must not stay on (the C++ also turns them off at the variable level, Step 13.5). `SaveSettings()` raises `Settings.Changed` (Step 13.5, D-35).

**`ChangeOverallValues(SelectedIndex)`** (the Overall row): Branch `SelectedIndex == 4` (Custom): true: **do nothing** (Custom means "whatever is set now"). False: `applyPreset(SelectedIndex)` (it saves), `RefreshAllRows()`, `UpdateRowVisibility()`. `RefreshOverall` is **not** called (Overall already shows the tier). **Do not use `ApplyOverallTier`** (not ported).

**`RefreshAllRows()`**: `MapForEach(AllOptions)`: `Value.UpdateSelection(GetOptionsValue(Key))`. It does not touch the Overall row and does not change visibility; the caller does both as needed. **Decision to take (the Reference Project left it open):** if a saved value is not in a row's list (for example DLSS on a PC without it), `UpdateSelection` with an out-of-range index does nothing and the row keeps its old display. Step 13.5 already turns a saved DLSS into FSR at startup (AWAKEN), which removes the main case; for the rest, clamp: `UpdateSelection(Min(value, Length of OptionsArray - 1))`.

**`Reset` (override of the parent):** call the parent `Reset`; `AsAwakenGameUserSettings.applyRecommendedGraphics()` (this is the Reference Project's Branch on `GetBenchmarkTier() == -1` → `ApplyPreset(1)` else `ApplyPreset(tier)`, now one C++ call); `RefreshAllRows()`; `UpdateRowVisibility()`; `RefreshOverall()`. No confirmation. It does not run the benchmark again and there is no benchmark button; the first-launch run retries by itself after a failure (Step 13.13).

**Save rule.** Settings are saved to disk after **every** player change, not when the panel closes: the panels sit in a switcher with no single "leave" moment, and a crash would lose unsaved changes. `applyOptionValue` only applies; each handler ends with one `SaveSettings()`; `applyPreset` saves by itself.

**Test list (the Reference Project's Part 8, kept; tick each in the editor):**
- [ ] All rows appear in table order; each shows the saved value (not the data default); Overall shows the tier or Custom; Global Illumination is hidden when not allowed; DLSS is missing from the Upscaling list when not supported.
- [ ] Change a normal row: Overall becomes Custom. Change Overall to each tier: every row updates and the Upscaling group appears or disappears correctly. Pick Custom by hand: nothing changes.
- [ ] Upscaling Off: the three rows are hidden. TSR or FSR: only Super Resolution. DLSS: all three (Frame Generation only if supported).
- [ ] Upscaling from DLSS to TSR and back: Frame Generation and Sharpening are Off and `r.NIS.Enable` is 0.
- [ ] Reset: everything returns to the benchmark tier's preset and Overall shows it; with tier -1 it gives Medium.
- [ ] Refreshing rows from code fires no handler (no double saves, no loops).
- [ ] Force-close right after a change and relaunch: the change is still there.
- [ ] Hardware matrix: RTX 40+ (DLSS and frame generation), RTX 20 or 30 (DLSS, no frame generation), AMD or non-RTX (no DLSS, presets use FSR), and a PC where the benchmark fails (retry path).

#### 13.16.1 `W_GraphicsOptions`: AS BUILT (2026-12-12; child of `W_OptionPanel`; the Designer is not used for rows)

> **v3.6.** The text above is the plan and stays the reference. These are the **differences and details found in the built graphs** (every function was pasted as Blueprint text and traced). Where this list and the text above disagree, this list is what the project contains.

**Variables.** `AsAwakenGameUserSettings`, `AllOptions` (Map: `E_SettingsOption` to `W_OptionCycle`), `OverallOptions`, `DT_GraphicsOptions`, `DT_GraphicsPresets`. The type picker of the Map lists only widgets that are **loaded**: open `W_OptionCycle` once (compile and save it) and search `Option Cycle` with a space, otherwise the value type is not offered (found on 2026-12-11).

**`PreConstruct`:** as planned, with `CastFailed` going to a Print String.

**`InitializeOptions`** (locals `GraphicsOptionType`, `FilteredOptionMap`, `RowKeys`, `RowTexts`, `StartIndex`, `NewRow`):
1. Setup as planned: parent call, `Map_Clear(AllOptions)`, `OverallOptions` empty, `SC_Scroll.ClearChildren`, then an **Is Valid** on `DT_GraphicsOptions` (Not Valid: Print String and stop), then `GetDataTableRowNames`.
2. **Loop A** is a `ForEachLoopWithBreak`; the first node is the Branch `Array Index < 17`, **True does nothing** (the loop skips rows 17 to 20). Body: `GetDataTableRow` (Break `S_GraphicsOptionRow`), `Set GraphicsOptionType`, `Set FilteredOptionMap`, `Clear RowKeys`, `Clear RowTexts`.
3. **Keys and texts use the hardening of the Awaken-change note** (no `Map_Keys` / `Map_Values`): a `ForLoop` from 0 to `Length(FilteredOptionMap) - 1`; per index `Map_Find(FilteredOptionMap, Index)`, `ResolveKey` on the found key, add the text to `RowTexts` and the index to `RowKeys`.
4. **`StartIndex`** is set on the loop's **Completed** pin: `Select` on `Array_Find(RowKeys, getOptionsValue(GraphicsOptionType)) < 0`; the false side is the saved value (it is also its position, because the keys run 0..N-1), the true side is the row's `defaultValue`. Check that `Array_Find`'s **Item To Find** pin is wired (it was left open once).
5. `ResolveKey(labelKey)` for the label, `Create Widget (W_OptionCycle)` with the four exposed pins and **Owning Player**, `Set NewRow`, `SC_Scroll.AddChild(NewRow)`, cast the slot to `ScrollBoxSlot`, `SetPadding` (0, 4, 0, 4).
6. Branch `GraphicsOptionType == Overall`. **True:** `Set OverallOptions` (value **from** `NewRow`), then bind `NewRow.OnOptionChanged` to `ChangeOverallValues`. **False:** `Map_Add(AllOptions, GraphicsOptionType, NewRow)`, then bind `NewRow.OnOptionChangedWithType` to `OnOptionChanged`. **Both binds are `Bind Event` nodes with a `Create Event` (Create Delegate) pointing at a FUNCTION, and the bind's Target pin must be wired to `NewRow`** (the Target was left open once, so the bind went nowhere).
7. **First separator** after Loop A: `Construct Object from Class (Image)` with **Outer wired to a "Get a reference to self" node** (an unwired Outer gives a warning), `SetDesiredSizeOverride (1, 2)`, `SetColorAndOpacity (1, 1, 1, 0.25)`, `SC_Scroll.AddChild`, cast the slot, padding about 12 above and below.
8. **Loop B** is a **plain `ForEachLoop`** over its own `GetDataTableRowNames`, with two gate Branches in front of the body: `Array Index < 17` (True: skip) and then `Array Index > 20` (True: skip; False: the body). The body is the body of Loop A plus the hardware filter: Branch `GraphicsOptionType == Upscaling AND NOT isDlssSupported`: **True:** `Map_Remove(FilteredOptionMap, 3)`, then `Clear RowKeys`; **False:** `Clear RowKeys` (the Map_Remove must come before the keys are built). All four rows take the `Map_Add` and `OnOptionChangedWithType` side.
9. After Loop B: the **second separator** (same nodes), then `UpdateRowVisibility`, then `RefreshOverall`.

**Handlers are functions, not custom events (D-56).** `ChangeOverallValues(SelectedIndex: int)` and `OnOptionChanged(OptionType: E_SettingsOption, SelectedIndex: int)` are **functions**: a custom event cannot be created inside a function graph, and a Create Event node can point at a function.

**`SetRowVisible(OptionType, Show: bool)`** (new helper, not in the plan above): `Map_Find(AllOptions, OptionType)`, and if found `SetVisibility` with a `Select` (false = Collapsed, true = Visible).

**`UpdateRowVisibility`** is **four `SetRowVisible` calls**, not a Switch; the table of the plan above still holds: Global Illumination shows when `isGIAllowed(self)`; Super Resolution when `getOptionsValue(Upscaling) > 0`; Frame Generation when `getOptionsValue(Upscaling) == 3 AND isFrameGenerationSupported`; Sharpening when `getOptionsValue(Upscaling) == 3`.

**`RowMatchTierValue(OptionType, PresetValue) -> bool` is a PURE function (D-57)** with no local variable and no Set node (a Pure function cannot contain Set nodes): `ReturnValue = NOT(Map_Find(AllOptions, OptionType).Value.GetVisibility() == Visible) OR (getOptionsValue(OptionType) == PresetValue)`. The `OptionType` input goes to **both** the Map Find key **and** the `optionType` pin of `getOptionsValue` (the second wire was missing once, which compares everything against Overall). Same result as the branch of the plan.

**`RefreshOverall`:** a `ForLoopWithBreak` 0 to 3; `Set LoopIndex` (local); two `Make Array` of **Name** (typed by wiring a `Make Literal Name` into `[0]`; an untyped Make Array keeps wildcard pins and stores no text) holding `Low_NoDLSS` to `Ultra_NoDLSS` and `Low_DLSS` to `Ultra_DLSS`; two `Get (a copy)` on `LoopIndex`; one `Select` (Name) with **Option 0 = NoDLSS, Option 1 = DLSS, Index = `isDlssSupported`**; `GetDataTableRow(DT_GraphicsPresets)` (`RowNotFound` to a Print String) and `Break S_GraphicsPresetRow`; **20 pure `RowMatchTierValue` calls**, each Option Type paired with its own column (global illumination to foliage fade-out, the column names are the field names of the struct), into **one `BooleanAND` with 20 inputs**; the **Row Found** pin (`then`) goes to a Branch on the AND; **True:** `Is Valid(OverallOptions)`, `UpdateSelection(LoopIndex)`, then the loop's **Break pin** (without this wire the loop runs on and **Completed always sets Custom**); **Completed:** `Is Valid(OverallOptions)`, `UpdateSelection(4)`.

**`RefreshAllRows`:** `Map ForEach(AllOptions)`; per entry `UpdateSelection(Min(getOptionsValue(Key), Length(Value.OptionsArray) - 1))` on the Map Value. **The open decision of the plan ("clamp") is decided and built.** The Overall row is not in the map and is not touched.

**`ChangeOverallValues`:** Branch `SelectedIndex == 4`: True nothing; False `applyPreset(SelectedIndex)` (it saves by itself, checked in the C++), `RefreshAllRows`, `UpdateRowVisibility`.

**`OnOptionChanged`:** `applyOptionValue(OptionType, SelectedIndex)`, then a Branch `OptionType == Upscaling`. **False (any other row):** `UpdateRowVisibility`, `RefreshOverall`, `SaveSettings` (the visibility call is one more than the plan; it is cheap and keeps Global Illumination right). **True:** Branch `SelectedIndex != 3`: **True (not DLSS):** `applyOptionValue(FrameGeneration, 0)`, `Map_Find(AllOptions, FrameGeneration)` and, if found (the **Found** bool is the Branch), `UpdateSelection(0)`; the same for Sharpening; then `UpdateRowVisibility`, `RefreshOverall`, `SaveSettings`. **False (DLSS):** `UpdateRowVisibility`, `RefreshOverall`, `SaveSettings`. The built graph has three copies of the tail (`UpdateRowVisibility`, `RefreshOverall`, `SaveSettings`, each `SaveSettings` with its Target wired to `AsAwakenGameUserSettings`); one shared tail would do the same.

**`Reset` (override):** parent call, `applyRecommendedGraphics`, `RefreshAllRows`, `UpdateRowVisibility`, `RefreshOverall`, in this order (`RefreshOverall` skips collapsed rows, so it comes last). A `RefreshOverall` in place of `RefreshAllRows` was found once: the settings reset, the rows stayed.

#### 13.16.2 NOT DONE YET for the graphics panel (keep this list current)

When the designer asks "what is not done yet" for `W_GraphicsOptions`, answer from this list.

**Built and graph-checked from pasted Blueprint text (2026-12-11 and 2026-12-12):** `PreConstruct`, `InitializeOptions` (both loops, both separators, the two binds), `SetRowVisible`, `UpdateRowVisibility`, `RowMatchTierValue`, `RefreshOverall`, `RefreshAllRows`, `ChangeOverallValues`, `OnOptionChanged`, `Reset`. `DT_GraphicsOptions` and `DT_GraphicsPresets` imported.

- [ ] **ONLY THE TESTS ARE OPEN. DECISION (2026-12-12): the run-time tests are done at the END, together with the other panels** (D-58, same pattern as D-40, D-47 and the audio panel). Do not block other work on them. They are the **test list of Step 13.16** above (eight items), run in this order: rows and saved values; Overall and Custom; the Upscaling group; DLSS to TSR and back; Reset; no handler on a programmatic refresh; force-close and relaunch; the hardware matrix.
- [ ] **There is no screen to test it in yet** (`W_Settings` does not exist). A temporary test widget with `W_GraphicsOptions` on a Canvas Panel, a button that calls `Reset`, and the widget added to the viewport is enough. The first test is: 21 rows, two separators, each row on its saved value.
- [ ] **Compile warnings are not recorded.** Open the Compiler Results of each function once; the warning to look for is the Outer pin of the two separators.
- [ ] **Check that `DT_GraphicsOptions` and `DT_GraphicsPresets` are assigned** in the Class Defaults of `W_GraphicsOptions` (an empty `DT_GraphicsOptions` prints the "not set" line and builds no row; an empty `DT_GraphicsPresets` prints "Preset row missing" and Overall stays on Custom).
- [ ] **Text keys:** until the string tables exist every label and choice shows as `[key]` (D-29). The Overall row's five texts must be different in every language (Step 13.15, rule 2).
- [ ] **Quality level takes effect?** Change Shadow with the Output Log open and read `sg.ShadowQuality`; if it did not change, add `Apply Non Resolution Settings` right after `applyOptionValue` in `OnOptionChanged` (Step 13.5). Record the result in Appendix F.1.
- [ ] **A programmatic change must not raise the handlers** (rule 1 of Step 13.15); this is a test item, not a code item.
- [ ] **Hardware matrix** (RTX 40+, RTX 20 or 30, non-RTX, failed benchmark) needs real machines.
- [ ] **Gamepad focus** into the first row (`GetFirstRow`, Step 13.17, F.1) is untested for this panel.
- [ ] **Styling** (hover style of the rows, separator colour and height) is by eye and not final.

### Step 13.17 — Blueprint wiring: the Options shell `W_Settings` and the panel base `W_OptionPanel`

**`W_OptionPanel`** (the base of every panel; the Reference Project's class, kept, and built **exactly like the hub's Section 3 page** `W_OptionPanel`). It is a **Common User Widget** (Rule 49), **not** a `UScreenBaseWidget`: only `W_Settings` is the screen. The five panels are children of it.

**Create it.** Content Browser, folder `Content/Settings/` (F.2) → right-click → User Interface → Widget Blueprint → open **All Classes**, search `CommonUserWidget`, select it → name `W_OptionPanel`.

**Prerequisite P1 (button labels: `TextKey`, already built).** `WB_PrimaryButton` already carries the variable **`TextKey`** (Name, Instance Editable, Expose on Spawn) and sets its `TXT_Label` from it. `W_OptionPanel` adds nothing to the button: select each button instance in the panel's Designer and type the key in its Details (`Btn_reset`: `UI.Settings.Reset`; `Btn_Back`: `UI.Settings.Back`).

**Both footer buttons are `WB_PrimaryButton` (designer, 2026-12-08).** The hub's `WB_BackPrompt` (key glyph plus word) is **not built** and is not needed: the word "Back" is enough. `Btn_Back` is therefore a `WB_PrimaryButton`, with no Triggering Input Action and no glyph. Escape and B still close the screen, because `W_Settings` (a `UScreenBaseWidget`) handles the Common UI Back action itself. If `WB_BackPrompt` is ever built, swap it in with Replace With and keep the name `Btn_Back`.

**Designer hierarchy** (names, Is Variable, Size and Alignment exactly as the hub page; the only extra values are the two `TextKey` entries named in P1):

| Widget | Type | Is Variable | Slot |
|---|---|---|---|
| `VB_Root` | Vertical Box | no | Fill / Fill |
| `SC_Scroll` | **Common Hierarchical Scroll Box** (Rule 54) | **yes** | Size Fill, Fill / Fill |
| `HB_Footer` | Horizontal Box | no | Size Auto, Padding (0, 16, 0, 0), Fill / Fill |
| `Btn_reset` | `WB_PrimaryButton` | **yes** | Size Auto, Left / Center |
| `Sp_Footer` | Spacer | no | Size Fill, Fill / Fill |
| `Btn_Back` | `WB_PrimaryButton` | **yes** | Size Auto, Right / Center |

Hierarchy order: `VB_Root` → `SC_Scroll`, `HB_Footer`; `HB_Footer` → `Btn_reset`, `Sp_Footer`, `Btn_Back`. The spacer is what keeps Back on the right while Reset sits on the left. Children of this class inherit this tree and reach `SC_Scroll`, `Btn_reset` and `Btn_Back` as variables; a child cannot add or remove widgets in it.

**Variables** (both Instance Editable, so a child sets them in its Class Defaults):

| Variable | Type | Default | Purpose |
|---|---|---|---|
| `ShowReset` | bool | true | The Language panel sets it to false (no Reset there, Step 13.11 rule 3) |
| `CloseScreenTag` | Gameplay Tag | `UI.Screen.Options` | The screen the Back button closes |

**Functions:**

1. `ResolveKey(InKey: Name) -> Text` (used by the child panels for row labels; the footer buttons do not need it). `Get Owning Local Player` → `Get Local Player Subsystem` (class `LocalUIManager`) → **IsValid**. Valid: return `resolveText(InKey)` (Step 6.1). Not valid: return `Format Text("[{0}]", Conv_NameToString(InKey))`, the same visible marker the manager uses. Every child panel and row builder uses this, so no text literal ever appears in a Blueprint.
2. `InitializeOptions()`: **empty** in the base. Children override it (Graphics, Audio).
3. `Reset()`: **empty** in the base. Children override it. Each override starts with **Add call to parent function**.
4. `GetFirstRow() -> Widget`: `SC_Scroll.GetAllChildren` → `ForEachLoopWithBreak`; for each child, skip it if its Visibility is not **Visible** (collapsed rows must not take focus) or if `Cast To Image` succeeds (a separator); the first child that passes is the return value (break). If the loop completes, return `Btn_Back`. No child of any panel is added from here; the function only reads.

**Events** (bind them in the Designer, not in a graph, so a child never binds twice: select `Btn_reset` → Details → Events → **On Clicked** +, then the same on `Btn_Back`):

- `Btn_reset` **On Clicked** → `Reset()`.
- `Btn_Back` **On Clicked** → `Get Owning Local Player` → `Get Local Player Subsystem (LocalUIManager)` → IsValid → `closeScreen(CloseScreenTag)`.

**`Construct`** (the only graph; every child that overrides it calls the parent first): `Btn_reset.SetVisibility(Select(ShowReset, Visible, Collapsed))`. Nothing else: the labels come from `TextKey` (P1).

There is no `PreConstruct` in the base. A panel's own `PreConstruct` may call `InitializeOptions()` (Graphics, Audio); `Construct` runs after it and only touches the footer, so the two never meet. Nothing in the base creates rows. There is **no Apply button** (rows apply at once, Step 13.2 decision 3), **no description column and no `PreviewVisibility`** (D-37).

**How Escape and B close the screen.** They reach the Options screen as the Common UI Back action (`UScreenBaseWidget::NativeOnHandleBackAction` → `requestClose` → `closeScreen`). The Back button does not listen to any action; it only handles a click, and the click ends in the same `closeScreen(UI.Screen.Options)`. `closeScreen` returns at once when the screen is no longer in `openWidgets` (Step 3.7), so nothing can close twice. Do **not** use `closeTopScreen` in the panel: with the confirm overlay open it would close the overlay first and then the Options screen.

**Focus (gamepad).** A Common User Widget has no `GetDesiredFocusTarget` (that function belongs to `UCommonActivatableWidget`). The panel therefore only **answers** `GetFirstRow`; `W_Settings` asks for it (next paragraph). Reset and Back are reached by moving down from the last row.

> **Engine API to confirm in 5.8 (F.1):** (a) `CommonHierarchicalScrollBox` derives from `ScrollBox`, so `AddChild`, `ClearChildren` and the cast of its slot to `ScrollBoxSlot` (Step 13.16) work on it; (b) a `Set Focus` on a row that is itself not focusable (a `W_OptionCycle` is a Common User Widget) reaches its first focusable child, the combo box. If (b) fails, make `GetFirstRow` return the row's inner combo box through a `GetFocusTarget` function on `W_OptionCycle` and `W_Slider`.

**Status (2026-12-08).** Built in the editor and **graph-checked** (every function and event graph was reviewed from a paste: `ResolveKey`, `GetFirstRow`, the Back and Reset clicks, `Construct`). The variables in the project are named **`ShowReset`** and **`Btn_reset`** (this guide uses those names; the hub page says `Btn_Reset`, which is the same widget).

**Runtime test: deferred (designer, D-40).** The panel is a base class with no rows, so it is tested **together with the finished Options screen**, after the Main Menu and Settings are built (Checkpoint 13). Run these then: (1) the footer shows Reset left and Back right with the texts of `UI.Settings.Reset` and `UI.Settings.Back` (the marker form `[key]` until R10 has them); (2) a panel with `ShowReset` off (Language) hides Reset and Back stays right; (3) clicking Back closes the Options screen; (4) Escape closes it **once** (Output Log: one `Screen closed: UI.Screen.Options` line); (5) with a gamepad, Back is reachable by moving down from the last row and B closes the screen; (6) `GetFirstRow` on an empty list returns `Btn_Back`. Until then nothing else depends on this test, because no child panel calls `GetFirstRow` before `W_Settings` exists.

**`W_Settings`** (the Options screen, `UI.Screen.Options`): a tab row (`Tab_Settings`, a `W_TabList`, which is a Common Tab List Widget Base) and a `CommonAnimatedSwitcher` (`Sw_Panels`) whose children are the panels, **in this order: Graphics, Display, Audio, Controls, Language** (`Pnl_Graphics`, `Pnl_Display`, `Pnl_Audio`, `Pnl_Controls`, `Pnl_Language`). The Reference Project had a sixth child, **Account, which The Awaken does not build** (Step 13.2 decision 9): do not add it, and the tab list has five entries.

> **v3.8.** The plan text that stood here (a `W_TabListWidgetBase` with `W_StyledButton` buttons, `SetActiveTab` on the selected button, the nodes inside the loop body) is **replaced by what is built**: Step 13.17.1 (`W_TabList`, `WB_TabButton`) and Step 13.17.2 (`W_Settings`). Where the plan and those two steps disagree, they are what the project contains.

#### 13.17.1 `W_TabList` and `WB_TabButton`: AS BUILT (2026-12-12)

**`WB_TabButton`** (the tab button; a Common Button Base, style `BTNS_Tab`, built before this step). Its Event Graph:
- `PreConstruct`: `Txt_Label.SetText(To Text(TextKey))`. This shows the raw key in the Designer.
- `Construct`: Branch on `TextKey != ""`; True: `Txt_Label.SetText(LocalUIManager.ResolveText(TextKey))`. **The button resolves its own text.** The `LocalUIManager` node is not behind an Is Valid (an "Accessed None" line appears if the manager is missing, for example in a bare test widget; harmless).
- `On Selected` plays `Anim_Show` forward; `On Deselected` plays it in reverse. **The button animates itself**, so nothing has to call `SetActiveTab` (D-66).
- Variables: `Anim_Show`, `Txt_Label`, `Img_Underline`, `TextKey` (Name, Instance Editable, Expose on Spawn). There is a single `Txt_Label` variable (the two spellings seen in the graph are the editor's display of one name).

**`W_TabList`** (a Common Tab List Widget Base; Designer: `HB_Tabs`, a Horizontal Box, Is Variable). It had **no logic**, and without it `RegisterTab` creates the buttons but nothing puts them on screen: `RegisterTab` does not place a button in the layout, the Blueprint does (D-65). Two overrides in the Event Graph:

1. **`HandleTabCreation(TabNameID, TabButton)`:** `Cast To WB_TabButton` on `TabButton`; on success `Set TextKey` = `TabNameID` on the cast result; **then** `HB_Tabs.AddChild(TabButton)`; cast the returned slot to `HorizontalBoxSlot` and `SetPadding(0, 0, 24, 0)` (by eye; the cast's failure pin is open on purpose, only the padding would be lost). **The order matters:** `TextKey` must be set before `AddChild`, because the button's `Construct` runs when it enters the layout and reads `TextKey` then. The tab id **is** the text key (D-64), so no second mapping and no text node exist in the tab list.
2. **`HandleTabRemoval(TabNameID, TabButton)`:** `HB_Tabs.RemoveChild(TabButton)` (the return value is not used).

Nothing else is in `W_TabList`: no `Construct`, no `OnTabSelected` delegate, no loop that calls `SetActiveTab` (the Reference Project's version needed that loop because its button class had its own `SetActiveTab`; `WB_TabButton` does not).

#### 13.17.2 `W_Settings`: AS BUILT (2026-12-12)

**Create / parent.** `W_Settings` is re-parented onto **`UScreenBaseWidget`** (File, Reparent Blueprint). **Class Defaults, confirmed:** `screenTag` = `UI.Screen.Options`, `inputMode` = **Menu**, `backCloses` = on, `closeAction` = none. Back and Escape therefore reach `NativeOnHandleBackAction` and close the screen through `closeScreen(UI.Screen.Options)` (Step 13.17, "How Escape and B close the screen").

**Designer** (UMG page `W_Settings`): `Ov_Root` (Overlay) holding `Img_Background` and `VB_Root` (padding 64, 48, 64, 48); `VB_Root` holds `Tab_Settings` (`W_TabList`, Is Variable, padding 0, 0, 0, 16, size Auto) and `Sw_Panels` (Common Animated Switcher, Is Variable, size Fill); the five panels are the children of `Sw_Panels` in the order above (order confirmed in the editor).

**`PreConstruct`** (Event Graph, graph-checked from the pasted text):
1. `Tab_Settings.SetLinkedSwitcher(Sw_Panels)`. (The Reference Project's call `InitialOverallIndex()` is **not** built; it has no role here.)
2. `ForLoop` from 0 to `Sw_Panels.GetChildrenCount - 1`. Body: `Set TabListIndex` (member variable, int) from the loop index, then `Tab_Settings.RegisterTab(TabNameID = Select(TabListIndex), ButtonWidgetType = WB_TabButton, ContentWidget = Sw_Panels.GetChildAt(TabListIndex), TabIndex = TabListIndex)`. The `Select` holds **five Names, which are the text keys:** `UI.Settings.Tab.Graphics`, `UI.Settings.Tab.Display`, `UI.Settings.Tab.Audio`, `UI.Settings.Tab.Controls`, `UI.Settings.Tab.Language` (D-64). `RegisterTab`'s `then` pin is empty.
3. **Loop Completed** (once, after the loop; D-66): `Tab_Settings.SelectTabByID(UI.Settings.Tab.Graphics)`, then `Sw_Panels.SetActiveWidgetIndex(0)`. No cast to the button, no `SetActiveTab`: the selected `WB_TabButton` plays its own underline animation.

Faults found and fixed in the pasted graph before the final paste (kept here so they are not made again): the Select held `UI.Settings.Tab.Sound` and `UI.Settings.Tab.language` instead of `.Audio` and `.Language` (a wrong key shows `[key]` and does not match the `ST_UI` entry); `SelectTabByID` still had the literal `Graphics` (no tab has that id once the ids are the keys, so nothing is selected); `SelectTabByID` was on `RegisterTab`'s `then` pin, so it ran five times, before the other tabs existed.

**`GetDesiredFocusTarget` (override of `BP_GetDesiredFocusTarget`, graph-checked):** `Sw_Panels.GetActiveWidget` into `Cast To W_OptionPanel`. **Success:** return `GetFirstRow` of the cast (the first visible, non-separator row of the active panel, or `Btn_Back`, Step 13.17). **CastFailed:** return `Tab_Settings`. Both paths end in a function result; no pin is left open.

**The registry row.** `UI.Screen.Options` in `DA_UIScreenRegistry` must hold `W_Settings` as its widget class and **Menu** as its layer (Step 13.11 rule 5). **It is not added yet** (D-67); without it `openScreen` logs `not in DA_UIScreenRegistry` and nothing opens.

#### 13.17.3 Run-time test list for the Options screen shell (done at the end, D-67)

- [ ] The screen opens from the Main Menu (`openScreen(UI.Screen.Options)`; **v5:** the tablet does not open this screen, it hosts the panels, F-2); five tabs, Graphics underlined and its panel shown.
- [ ] Clicking each tab shows its panel (Display, Audio, Controls, Language), the underline follows, and the previous tab's underline fades.
- [ ] Escape and the Back button each close the screen **once** (Output Log: one `Screen closed: UI.Screen.Options` line).
- [ ] Gamepad: opening the screen focuses the first row of the Graphics panel (`GetDesiredFocusTarget`); Back is reachable by moving down from the last row; B closes the screen.
- [ ] Tab labels and the footer buttons show the keys' text once `ST_UI` has them (until then `[UI.Settings.Tab.Graphics]` and so on).
- [ ] If the selected tab shows no underline: tick **Selectable** on `WB_TabButton` (the tab list selects through the Common UI button group).
- [ ] The tab row shows the buttons side by side with the padding of `HandleTabCreation` (by eye).

#### 13.17.4 NOT DONE YET for the Options screen shell (keep this list current)

**Built and graph-checked from pasted Blueprint text (2026-12-12):** `WB_TabButton` (its Event Graph), `W_TabList` (`HandleTabCreation`, `HandleTabRemoval`), `W_Settings` (`PreConstruct`, `GetDesiredFocusTarget`, Class Defaults).

- [ ] **ONLY THE TESTS ARE OPEN, PLUS THE ITEMS BELOW. DECISION (2026-12-12): the designer builds every widget first and tests the Options screen at the END, together with the panels** (D-67, same pattern as D-40, D-47, D-58 and D-63). Do not block other work on it.
- [ ] **Registry row** `UI.Screen.Options` (widget class `W_Settings`, layer Menu) is **not added**.
- [ ] **Something must open the screen:** a Main Menu `Btn_Options` click calling `openScreen(UI.Screen.Options)` (v5: the tablet's Options entry shows the hosted panels instead), or a temporary dev command.
- [ ] **Text keys** `UI.Settings.Tab.*`, `UI.Settings.Reset`, `UI.Settings.Back` are not in `ST_UI` yet (Appendix C).
- [ ] **`SetFocus` on tab change** (Step 13.17, "Focus") is **not built**: only the override of `GetDesiredFocusTarget` exists. Add a handler on `Tab_Settings`' tab-selected event that sets focus on the new panel's first row if the gamepad test (13.17.3) shows the D-pad staying on the tab row.
- [ ] **Gamepad tab switching** (the Next and Previous tab input actions in the Class Defaults of `W_TabList`) is not set.
- [ ] **`WB_TabButton`:** `Construct` has no Is Valid on `LocalUIManager` (optional hardening: fall back to `To Text(TextKey)`).
- [ ] **`Selectable` on `WB_TabButton`** is unverified (13.17.3).
- [ ] **Compile warnings are not recorded.** Open the Compiler Results of `W_TabList` and `W_Settings` once.
- [ ] **Styling** (tab padding 24, underline, background image) is by eye and not final.

The tab ids are the text keys (D-64, v3.8); the button resolves its own text from its `TextKey` (Step 13.17.1). The Reference Project called a function `InitialOverallIndex()` first; its content was not supplied and it is **not built** in The Awaken. `W_Settings` is re-parented onto `UScreenBaseWidget` (Step 13.11), so Back and the close action work like every other screen.

### Step 13.18 — Blueprint wiring: `W_Slider` and `W_AudioOptions`

**`W_Slider`** (the Reference Project's slider, reused unchanged for volumes, Brightness, Saturation, Contrast and comfort values): an `AnalogSlider`, a fill material parameter `Percent` on a dynamic material `DM_SliderFill`, and a value text `TXT_CurrentValue`. Functions: `GetValue()` returns `Slider.Value`; `UpdateSlider(Value)` sets the material `Percent`, the text and the displayed value. Dispatcher `OnValueChanged`: on drag, call `UpdateSlider` and broadcast.

> **Awaken change (one dispatcher).** Add `OnValueCommitted(Value)`, raised from the slider's **`OnMouseCaptureEnd`** (mouse release) **and** `OnControllerCaptureEnd` (gamepad release). A panel calls `setValue(..., false)` from `OnValueChanged` and `setValue(..., true)` from `OnValueCommitted` (apply live, save on release; Step 13.2 decision 7). The Reference Project's slider had only `OnValueChanged` and the audio code saved elsewhere.

> **v3.4 note.** In the project the slider is called **`W_OptionSlider`** (not `W_Slider`) and it **already has both dispatchers**, so the "Awaken change" above is done. Its facts are in 13.18.1. The text below is the plan for the audio panel.

#### 13.18.1 `W_OptionSlider` as built (read from the editor, 2026-12-10; do not change it for audio)

- **Variables.** Instance Editable and Expose on Spawn: `DefaultValue` (Float), `TextOptionName` (Text), `MinValue`, `MaxValue` (Float). Not exposed: `TXT_Label`, `Sld_Value` (Common Analog Slider), `CommonBorder_0`.
- **`PreConstruct`:** `TXT_Label.SetText(TextOptionName)`, then `Sld_Value.SetMinValue(MinValue)`, then `SetMaxValue(MaxValue)`, then `UpdateSlider(DefaultValue)`. So **`DefaultValue` is the value the slider shows when it is created**, and Min/Max are set before the value.
- **`UpdateSlider(Value: Float)`:** `Sld_Value.SetValue(Value)`.
- **`GetValue()` (pure):** returns `Sld_Value.GetValue`.
- **Dispatchers:** `OnValueChanged(Value)` is called from the slider's `On Value Changed`. `OnValueCommitted(Value)` is called from `On Mouse Capture End` **and** `On Controller Capture End`, with `GetValue` as the value.
- The slider **does not know which setting it belongs to**, and it must not be given that knowledge (D-48). The two `Set Style` nodes on mouse enter and leave have an empty `In Style` class (styling pass, not a blocker).

#### 13.18.2 `W_OptionCycle` as built (needed for the output-device row)

- **Variables.** Instance Editable and Expose on Spawn: `OptionsArray` (**array of Text**), `DefaultSelectedIndex` (Integer), `In Text` (Text, the label), `OptionType` (`E Settings Option`). Not exposed: `TXT_Label`, `Cmb_Options` (Combo Box String), `CommonBorder_0`, `SelectedIndex` (Integer).
- **`PreConstruct`:** `Cmb_Options.ClearOptions`, then for each entry of `OptionsArray` `AddOption`, then `SetSelectedIndex(DefaultSelectedIndex)`, then `TXT_Label.SetText(In Text)`. **The list is filled once, at creation. There is no function to add options later**, so the row must be created after the list is known.
- **`UpdateSelection(InValue: Integer)`:** `Cmb_Options.SetSelectedIndex(InValue)`. It is silent: the `On Selection Changed` handler checks the selection type `Direct` before it calls the dispatchers (read from the screenshot, not run).
- **`GetSelectedIndex()` (pure):** returns `SelectedIndex`. *(v3.8.1 note, carried into v5.1, designer 2026-12-16: in the editor the function was found **not Pure**; it was made Pure. Find References then showed **no other caller** that depended on the old exec pins, so nothing else needed repair. The original line above is unchanged.)*
- **Dispatchers:** `OnOptionChanged(NewParam: Integer)` and `OnOptionChangedWithType(NewParam: E Settings Option, NewParam1: Integer)`. The audio row binds only `OnOptionChanged`; `OptionType` stays at its default. (`E Settings Option` holds the graphics preset numbers 0 to 20.)

#### 13.18.3 `W_AudioOptions`: AS BUILT (2026-12-11; child of `W_OptionPanel`; the Designer stays empty)

> **v3.5.** The list below was the plan; the differences found in the built graphs are: (a) `VolumeChanged` and `VolumeCommitted` are **functions** with an unused `Value` input, not custom events (D-53); (b) the five rows are made by a new function **`CreateVolumeRows`**, called from `OnDevicesObtained`, so the device row is on top (D-52); (c) function 8 uses the engine node **`Swap Audio Output Device`** with a Create Delegate on the empty function **`SwapDevice(SwapResult: Swap Audio Output Result, by reference)`**, not the subsystem node; (d) `OnDevicesObtained` has the locals `Options` (Text array) and `SelectedIndex`; (e) `Reset` calls `ChangeOutputAudioDevice(0)` for the device part.

**Inherited, nothing to create:** `SC_Scroll`, `Btn_reset`, `Btn_Back`, `ShowReset`, `CloseScreenTag`, `ResolveKey`, `InitializeOptions` (override), `Reset` (override), `GetFirstRow`.

**Variables to create** (not Instance Editable, not Expose on Spawn):

| Variable | Type | Use |
|---|---|---|
| `Settings` | `Awaken Game User Settings` (object ref) | `getValue`, `setValue`, `resetValue`, `setOutputDeviceId`. Set in `InitializeOptions` from `Get Game User Settings` plus a cast |
| `VolumeSliders` | Map: `E Settings Value` → `W Option Slider` | **The old project's map pattern.** The enum key replaces the old DataTable row name |
| `AudioDevicesOptions` | `W Option Cycle` (object ref) | The output-device row, kept so `Reset` can call `UpdateSelection` |
| `AvailableDevices` | Array of `Audio Output Device Info` | The engine's device list, to map the selected index to a device id |

**Functions and events:**

1. **`CreateVolumeRow(LabelKey: Name, Volume: E Settings Value)`:** Create Widget `W_OptionSlider` (Owning Player = `Get Owning Player`) with `TextOptionName = ResolveKey(LabelKey)`, `MinValue = 0`, `MaxValue = 1`, `DefaultValue = Settings.getValue(Volume)`; `VolumeSliders.Add(Volume, widget)`; `SC_Scroll.AddChild(widget)`; bind the widget's `OnValueChanged` to event 3 and `OnValueCommitted` to event 4. (0 to 1 are the C++ defaults; `setValue` clamps to `DA_SettingsConfig.valueRanges` anyway.)
2. **`InitializeOptions` (override):** parent call; `SC_Scroll.ClearChildren`; `VolumeSliders.Clear`; set `Settings`; five calls of `CreateVolumeRow` with the keys `UI.Settings.Audio.Master`, `.Music`, `.Effects`, `.Voice`, `.Ambient` and the enum values `VolumeMaster`, `VolumeMusic`, `VolumeEffects`, `VolumeVoice`, `VolumeAmbient`; then `InitializeOutputDevices` **(the rows are NOT made here any more, see `CreateVolumeRows`)**.
3. **Function `VolumeChanged(Value: Float)`:** for each (Key, Slider) of `VolumeSliders`: `Settings.setValue(Key, Slider.GetValue, false)`. **The `Value` input is ignored**, exactly like the old project's `VolumeSliderValueChanged`.
4. **Function `VolumeCommitted(Value: Float)`:** the same loop with `commit = true`.
5. **`Reset` (override):** parent call; for each Key of `VolumeSliders`: `Settings.resetValue(Key)`, then `Slider.UpdateSlider(Settings.getValue(Key))`; `Settings.setOutputDeviceId("")`, the swap to the system default (function 8), and `AudioDevicesOptions.UpdateSelection(0)`.
6. **`InitializeOutputDevices`:** call the engine node **`Get Available Audio Output Devices`** with a delegate (`Create Event`) pointing at function 7.
7. **`OnDevicesObtained(AvailableDevices)`:** store the array in `AvailableDevices`; build a Text array: entry 0 = `ResolveKey("UI.Settings.Audio.SystemDefault")`, then one entry per device (`Conv_StringToText` of `Name`); find the index of the device whose `DeviceId` equals `Settings.getOutputDeviceId` (0 if empty or not found); Create Widget `W_OptionCycle` with `OptionsArray`, `DefaultSelectedIndex`, `In Text = ResolveKey("UI.Settings.Audio.OutputDevice")`; store it in `AudioDevicesOptions`; bind its `OnOptionChanged` to function 8; `SC_Scroll.AddChild`, **then `CreateVolumeRows`** (device row first, sliders after it).
8. **`ChangeOutputAudioDevice(Index: Integer)`:** index 0 → `Settings.setOutputDeviceId("")` and swap to the id of the device flagged `Is System Default`; any other index → the id of `AvailableDevices[Index - 1]`, then `Settings.setOutputDeviceId(id)` **and** `swapOutputDevice(id)` on the Audio Output Device subsystem (D-49).
9. **`PreConstruct`:** parent call, then `InitializeOptions`.
10. **`CreateVolumeRows`:** five calls of `CreateVolumeRow` (Master, Music, Effects, Voice, Ambient).
11. **`SwapDevice(SwapResult)`:** empty; it is only the completion delegate of `Swap Audio Output Device`.

**Build order (one step at a time, graph-check after each):** (1) variables and `CreateVolumeRow`; (2) `VolumeChanged`, `VolumeCommitted` and `InitializeOptions` with the five rows (testable without the device row); (3) `Reset` for the volumes; (4) the device row (functions 6, 7, 8) and the device part of `Reset`; (5) a `Destruct` only if a delegate is bound to the subsystem (not planned).

**Text keys:** already in Appendix C (`UI.Settings.Audio.Master / Music / Effects / Voice / Ambient`, `.OutputDevice`, `.SystemDefault`). Device names are platform strings, not keys.

**Why the panel never touches sound classes or mixes:** Doc R09 3.12 says the five sliders set the bus levels, that Audio reads them on `Settings.Changed`, and that they are applied at boot before the Main Menu. Doc B17 (3.13) keeps only the `Settings.Changed` message. `setValue(…, false)` raises `Settings.Changed` without saving; `setValue(…, true)` also saves.

#### 13.18.4 What the old project had and what is NOT ported

The old `W_AudioOptions` graphs were pasted by the designer for reference (2026-12-10):

| Old | New |
|---|---|
| `VolumeSliders` Map (Name → `W_Slider`), filled from the rows of `DT_SoundConfig` in `InitializeVolumeSliders` | `VolumeSliders` Map (`E Settings Value` → `W Option Slider`); no DataTable |
| One handler `VolumeSliderValueChanged`: loops over the map, reads every slider with `GetValue`, `SetSoundMixClassOverride` + `PushSoundMixModifier`, then `Apply` | `VolumeChanged` / `VolumeCommitted`: same loop, but `setValue` instead of the sound-mix nodes |
| `Apply`: collects the values into `S_AudioSettings.VolumeData` and calls `GI_ARAMA.SaveAudioSettings` | **Not ported.** `setValue(…, true)` saves |
| `Reset`: loops over the `DT_SoundConfig` row names, takes `DefaultVolume`, `UpdateSlider` | Loop over the map: `resetValue`, then `UpdateSlider(getValue)` |
| `InitializeVolumeSliders` also calls `LoadSettings` from the game instance | **Not ported** |
| `InitializeOutputDevicesOptions`: `Available Output Devices`, `Array Add Unique`, `Conv_StringToText`, a `W_OptionCycle`, binds `OnOptionChanged` and the game instance's `OnOutputDeviceSwapped` | Functions 6 to 8; the subsystem's `onOutputDeviceSwapped` is **not** bound at first (13.18.5) |
| `ChangeOutputAudioDevice(SelectedOption)`: the device id from the array, `SwapAudioOutputDevice` | Function 8, which also stores the id with `setOutputDeviceId` |
| `RefreshOutputDeviceSelection` and `outputSwapped`: after a swap, find the device with `Is Current Device` and `UpdateSelection(index)` | Optional, see 13.18.5 |
| `Destruct`: unbinds `OnOutputDeviceSwapped` | Only if the new panel binds the subsystem delegate |

Not ported: `DT_SoundConfig`, `S_SoundConfig`, `S_AudioSettings`, `GI_ARAMA`, `SaveAudioSettings`, `LoadSettings`, `W_Slider`, the `SetPadding` calls (styling).

#### 13.18.5 NOT DONE YET for the audio panel (keep this list current)

**Built and graph-checked from pasted Blueprint text (2026-12-11):** `CreateVolumeRow`, `CreateVolumeRows`, `VolumeChanged`, `VolumeCommitted` (`commit = true`), `InitializeOptions`, `PreConstruct`, `Reset` (volumes and device), `InitializeOutputDevices`, `OnDevicesObtained` (with the `OnOptionChanged` bind), `ChangeOutputAudioDevice`, `SwapDevice` (empty).

- [ ] **No compile result and no run-time test of any of it. DECISION (2026-12-11): the test is done LATER**, not now; the designer moves on to the other panels first (same as the Controls chain, D-47). Do not block other work on it. When it is done, the first test is: open the panel; the device row is on top and the five sliders follow; dragging a slider raises `Settings.Changed`; releasing it saves; Reset puts every slider and the device back.
- [ ] **If the device query never answers, no slider appears** (the rows are made in the callback, D-52). Check this with a real run; the fallback is a fixed container for the device row in the Designer.
- [ ] **`Reset` swaps the device even when it is already the system default** (harmless, not tested).
- [ ] **Enum names in Blueprint** (`VolumeMaster` and so on) are shown correctly in the built graphs; the values are right.
- [ ] **Does `Settings.Changed` reach Audio (Doc R09) and change the bus levels?** That belongs to the audio framework; this panel only calls `setValue`.
- [ ] **Output device refresh** after a swap or after the system default changes: whether to bind the subsystem's `onOutputDeviceSwapped` (needs a `Destruct` unbind). `SwapDevice` is empty on purpose.
- [ ] **Devices that appear or disappear while the panel is open:** the list is read once in `InitializeOptions`.
- [ ] **`GetFirstRow`** of the parent for a panel whose children are added with `AddChild` (gamepad focus); untested.
- [ ] **Hover style** of the slider and the cycle (empty `In Style` class) and the other styling.
- [ ] **A real test with a second output device** (swap and Reset).

### Step 13.19 — Blueprint wiring: `W_DisplayOptions` (PROPOSED, never built in the Reference Project)

Build this panel **after** the Graphics panel works. It reuses `W_OptionCycle` and `W_Slider` and the C++ of Step 13.5; its rules are the Reference Project's Display notes (Steps 13.6 and 13.7 here). Every row is a `W_OptionCycle` unless marked.

| Row | Choices | On change |
|---|---|---|
| Screen Mode | Fullscreen, Windowed Fullscreen, Windowed (value = `EWindowMode`) | `beginRiskyChange(ScreenMode, value)` then the confirm request |
| Resolution | `getSupportedResolutionList()` formatted "W x H" | `beginRiskyChange(Resolution, index)` then the confirm request; **rebuild this list after a Monitor change** (it is per monitor) |
| Monitor | `getMonitorNames()` | store nothing yourself: `beginRiskyChange(Monitor, index)` stores the previous index; then rebuild Resolution; then the confirm request |
| Display Mode | `["HDR", "Standard"]`, index 0 HDR, 1 Standard, **default 1**; HDR only offered when `SupportsHDRDisplayOutput()` | HDR: `beginRiskyChange(Hdr, 1)` + confirm; hide the Standard preset row and Saturation, Contrast; show the HDR nits row. Standard: `beginRiskyChange(Hdr, 0)` + confirm; show them again |
| Frame Rate Limit | 30, 60, 90, 120, 144, Unlimited | `SetFrameRateLimit(value)` then `ApplySettings(false)`; `SaveSettings()` |
| VSync | Off, On | `SetVSyncEnabled(value)` then `ApplySettings(false)`; `SaveSettings()`. **Refresh this row after frame generation turns on** (the C++ turns VSync off) |
| Standard preset | "Standard" plus 1 or 2 more (for example "Cinematic"; names are the designer's) | **Never** flips to Custom; stays selected and editable. **Do not port the Graphics Custom behaviour here** (the Reference Project ruled it out) |
| Brightness, Saturation, Contrast | `W_Slider` | `setValue(…, false)` while dragging, `setValue(…, true)` on release; the display grade (Step 13.6) updates live |
| HDR nits | `W_Slider` over `hdrNitsSteps` | live |
| Hide HUD (**v3.12, PROPOSED, D-91**) | Off, On (default Off); text key `UI.Settings.Comfort.HideHud` | `setValue(HideHud, 0 or 1, true)` then `SaveSettings()`; the HUD hides or shows on `Settings.Changed` (Step 7.4, `readHideHudSetting`). **Needs no confirm overlay.** Put it as the **last row** of the Display panel, or in a Comfort group the designer prefers |

**Confirm flow.** After `beginRiskyChange`, send `UI.Request.ShowConfirm` (Step 13.7) with a fresh `requestId` and remember it in the panel. In the handler of `UI.Confirm.Answered` compare the id: button 0 → `keepRiskyChange()`; button 1 or a timeout or no answer → `discardRiskyChange()` and **refresh the three rows from the engine** (`GetFullscreenMode`, the current resolution index, `getActiveMonitorIndex()`) so the displayed value matches what was reverted. **Reset while a change is pending:** first run the Discard handler for the pending row and close the overlay, then the normal Reset (Reset always wins). This is the Reference Project's decision (its Section 7).

**Reset (Display):** discard any pending change first; then every Display row back to its default (the engine's defaults for mode and resolution, the data ranges for the sliders); the three risky rows go through Keep or Discard again. The window-behaviour **Project Settings** of the Reference Project's Display notes also apply: `bAllowWindowResize` **off** (the only way to change the size is the Resolution row), and decide `bAllowMaximize`, `bAllowMinimize`, `bAllowClose`, `bUseBorderlessWindow` and `bShouldWindowPreserveAspectRatio` (the last matters only if resize is ever turned on).

**No preview column** (D-37): the Display panel shows only its rows; the Standard preset row changes the look and nothing is drawn beside it. **Aspect ratio test:** anchor to corners and edges, test an ultrawide and a 4:3 size with `r.setres WIDTHxHEIGHTw`, and wrap full-screen widgets in a Scale Box where a safe area is needed. **No debounce is needed**: the discrete rows make one engine call per choice and the sliders only drive material parameters; if a future slider ever needs a heavy apply call (`ApplyResolutionSettings`, `ApplySettings`), debounce it on the slider's release instead.

### Step 13.20 — Blueprint wiring: `W_KeyBinding`, `W_ControlCategory` and `W_ControlOptions`

The Reference Project's Controls panel is Blueprint-only and enumerates the mapping contexts itself. **Its flow, as built (for the record):**
1. `W_ControlOptions.Construct`: call the parent; cast the player character and bind its `OnIMCRegistered` dispatcher to the custom event `Refresh all`.
2. `Refresh all`: if the user-settings object is valid, `SC_Scroll.ClearChildren()`, then in two steps: **collect the categories** (for every mapping context, every mapping in `DefaultKeyMappings`, if player-mappable, `FindMappingsInRow`, then `Array_AddUnique` of each `DisplayCategory` converted text to string to **Name** into `AllCategories`) and **build the category widgets** (for every category, `CreateWidget(W_Category, category as Text, ControlOptions = self)`, `SC_Scroll.AddChild`).
3. `Destruct`: unbind `OnIMCRegistered`.
4. `Reset` (override): call the parent; if the save slot `EnhancedInputUserSettings` exists, delete it; `ResetKeyProfileToDefault(InputUserSettings.Profiles.Default)` (a deprecated overload in 5.8, flagged as an error node); then `Refresh all`.
5. The category widget (`W_Category`) walked every context **again** on its own `Construct`, filtered by its category text and created one row widget (`W_OptionKey`) per mapping into `VerticalBox_Keys`. The row widget used `SelectInptFromSlot`, `UpdateMapping` and `IsNewKeyValid`, which read and wrote the engine's user settings through a Blueprint library, held a raw `PlayerKeyMapping`, and rebuilt the whole panel (`Refresh all`) after every change.

**In The Awaken (as built in the editor, 2026-12-10)** all of that enumeration and every engine call lives in `UControlsSettingsSubsystem` (Step 13.9). The three widgets only draw what they are handed and send one request:

```
W_ControlOptions   (child of W_OptionPanel; the Controls tab)
   RefreshAll creates one W_ControlCategory per category
      W_ControlCategory   (Common User Widget)
         Populate creates one W_KeyBinding per action, into VB_Keys
            W_KeyBinding   (Common User Widget; label + one Input Key Selector)
               OnKeySelected calls tryRebind
```

None of the old functions are ported. `SelectInptFromSlot`, `UpdateMapping`, `IsNewKeyValid`, `OnIMCRegistered`, `MappableKeys`, `AllCategories` (as a variable) and the `ControlOptions` owner reference are **not built**. No widget in the chain holds a reference to the panel above it.

**Where the assets are in the project:** `W_KeyBinding` and `W_ControlCategory` in `Content/UI/00OptionROws/`, `W_ControlOptions` in `Content/UI/Settings/` (the folders the project already uses). `WB_ControlCategory` (two cells per action) is a stale hub page and is not built; `W_ControlRow` was removed on 2026-12-01.

#### 13.20.1 `W_KeyBinding` (the row)

**Parent class:** Common User Widget (Rule 49; not a button, so the `W_` prefix of Rule 50 holds).

**Designer** (names and values from the hub page, Section 3):

| Widget | Type | Is Variable | Details |
|---|---|---|---|
| `SB_Root` | Size Box | no | Height Override 52 |
| `VB_Row` | Vertical Box | no | Fill / Fill |
| `HB_Row` | Horizontal Box | no | slot Padding (16, 0, 16, 0), Size Fill, Fill / Center |
| `Txt_Label` | **Common Text Block** | yes | Size Fill, Left / Center |
| `SB_Key` | Size Box | no | Width Override 140, Height Override 36, Size Auto, Right / Center |
| `Iks_Key` | Input Key Selector | yes | Fill / Center. Its button and text style wait for the styling pass |
| `Img_Divider` | Image | no | Image Size (1, 1), Size Auto, Fill / Fill |

Hierarchy: `SB_Root` > `VB_Row` > (`HB_Row` > (`Txt_Label`, `SB_Key` > `Iks_Key`), `Img_Divider`). Rename the editor's default names ("Size Box", "Vertical Box", "Horizontal Box", "Input Key Selector", "Image") to these.

**Variables:**

| Variable | Type | Instance Editable | Expose on Spawn | Purpose |
|---|---|---|---|---|
| `RowData` | `S Controls Row` (`FS_ControlsRow`) | yes | yes | The row: `mappingName`, `category`, `labelKey`, `keyboardKey`, `gamepadKey` |
| `IsGamePad` | Boolean, default false | yes | yes | Which key the row shows and rebinds (D-41) |

There is **no variable for the subsystem and none for the panel.** Wherever the subsystem is needed, place the node **Get ControlsSettingsSubsystem** (it has no input pin; a widget with an owning player finds the local player itself). The text manager is the node **Get LocalUIManager**.

**Function `GetDisplayedKey` (pure, output `Key`):** `RowData` > Break `S Controls Row`; **Select** with Index = `IsGamePad` (False = `keyboardKey`, True = `gamepadKey`); the result goes to the return node.

**Function `SetRow` (input `InRow: S Controls Row`):** the only place the row draws itself.
1. Set `RowData` = `InRow`.
2. **Get LocalUIManager** > **Is Valid**. Valid: `resolveText(InRow.labelKey)` > `Txt_Label.SetText`. Not valid: `To Text (Name)` of `labelKey` > `Txt_Label.SetText` (a visible fallback, also what the Designer preview shows).
3. After either branch: `Make InputChord` (Key = `GetDisplayedKey`; Shift, Ctrl, Alt and Cmd false) > set **`Iks_Key` Selected Key**.

**Events:**
- **`PreConstruct`:** `Iks_Key` > **Set Allow Gamepad Keys** = `IsGamePad`; then `SetRow(RowData)`. (The node exists in the 5.8 editor, confirmed.) Escape stays in the selector's **Escape Keys**, so Escape cancels a capture and is never bound.
- **`Construct`:** call the parent; **Get ControlsSettingsSubsystem** > **Is Valid** > **Bind Event to On Rows Changed** with the custom event `HandleRowsChanged`.
- **`Destruct`:** call the parent; the same getter > **Is Valid** > **Unbind Event from On Rows Changed** (same event).
- **`HandleRowsChanged`:** **Get ControlsSettingsSubsystem** > `getRows()` > **ForEachLoopWithBreak**; **Branch** on `Element.mappingName == RowData.mappingName`; True: `SetRow(Element)` then Break. So each row redraws **itself**, in place; the panel is not rebuilt after a rebind or a Reset.
- **`Iks_Key` > On Key Selected (`SelectedKey`):**
  1. Break the chord, take `Key`. **Branch** on `Key == GetDisplayedKey`; equal: stop.
  2. **Get ControlsSettingsSubsystem** > `tryRebind(mappingName = RowData.mappingName, gamepad = IsGamePad, newKey = Key)` > `Result` (a Gameplay Tag).
  3. **Is Gameplay Tag Valid** (`Result`) > **Branch**. **True (refused):** `SetRow(RowData)` puts the old key back, then **Get LocalUIManager** > `showRefusal(Result)` shows the reason line (R10). **False (mapped):** nothing; `onRowsChanged` redraws the row through `HandleRowsChanged`.

**Rules this row keeps:**
1. A **programmatic** change of the selector must never reach `tryRebind`. The graph relies on `Set Selected Key` from code **not** raising `OnKeySelected` (the same rule as `W_OptionCycle` rule 1). **Not yet confirmed in the editor:** test with a Print String at the start of `OnKeySelected` and a Reset (D-46).
2. The row never edits the engine's settings itself; every key change goes through `tryRebind`.
3. The label is a key resolved by `resolveText`; no text literal in the Blueprint.

#### 13.20.2 `W_ControlCategory` (one category)

**Parent class:** Common User Widget. It is **not** a child of `W_OptionPanel`.

**Designer** (hub page, Section 3): `VB_Root` (Vertical Box) > `Bdr_Title` (Common Border; Brush Color `#17191C` is a placeholder; Content Padding (16, 4, 16, 4); slot Padding (0, 0, 0, 8); Size Auto; Fill / Fill) > `Txt_Title` (Common Text Block, **Is Variable**, Left / Center); `Img_TitleLine` (Image, Image Size (1, 1), Size Auto, Fill / Fill); `VB_Keys` (Vertical Box, **Is Variable**, Size Auto, Fill / Fill). `VB_Keys` is empty in the editor.

**No variables.** The widget is filled by a function, so nothing depends on the order of construction.

**Function `Populate` (inputs `CategoryName: Name`, `Rows: array of S Controls Row`, `IsGamepadRows: Boolean`):**
1. `Txt_Title.SetText(To Text (Name)(CategoryName))`.
2. `VB_Keys.ClearChildren` (so `Populate` can be called again).
3. **ForEachLoop** over `Rows`: **Create Widget** (class `W_KeyBinding`; Owning Player = **Get Owning Player**; `RowData` = the element; `IsGamePad` = `IsGamepadRows`) then `VB_Keys.AddChild` with the new widget as `Content`.

The two exposed pins of `W_KeyBinding` appear on **Create Widget** only because `RowData` and `IsGamePad` are Instance Editable **and** Expose on Spawn.

**Function `GetFirstRow` (output `ReturnValue: Widget`):** `VB_Keys.GetChildrenCount > 0`: True returns `VB_Keys.GetChildAt(0)` (the first row; **not** `VB_Keys` itself, which cannot take focus); False returns `self`. `W_OptionPanel.GetFirstRow` (Step 13.17) returns the first visible child of `SC_Scroll`, which is now a category; `W_ControlOptions` may call this to reach the first row (gamepad focus, **untested**).

The title is the raw category name for now. To localize it, name the categories as text keys (proposed: `UI.Settings.Controls.Category.Movement` and so on, Appendix C) and replace `To Text (Name)` with `resolveText` and the same Is Valid fallback as `SetRow` (D-45).

#### 13.20.3 `W_ControlOptions` (the Controls tab)

**Parent class:** `W_OptionPanel` (Step 13.17). Its Designer tree is inherited and has no widgets of its own: the content is built at run time into the inherited `SC_Scroll`; `Btn_reset` and `Btn_Back` are the inherited footer. `ShowReset` stays true.

**Variable:** `ShowGamepad` (Boolean, default false; **not** Instance Editable and **not** Expose on Spawn, because the Settings screen holds the panel as a tab and nothing passes it in, unlike `RowData` and `IsGamePad` on `W_KeyBinding`, which `W_ControlCategory` sets through Create Widget): which device the rows are for. **Part B (not built yet, D-43):** a row of the panel, a `W_OptionCycle` with the two texts `UI.Settings.Controls.Keyboard` and `UI.Settings.Controls.Gamepad` added to `SC_Scroll` first (a child cannot add widgets in the Designer), sets `ShowGamepad` and calls `RefreshAll`.

**Function `RefreshAll`** (local variables: `Rows`, `CategoryRows`: arrays of `S Controls Row`; `Categories`: array of Name):
1. `SC_Scroll.ClearChildren`.
2. **Get ControlsSettingsSubsystem** > **Is Valid**: `Rows` = `getRows()`. (Not valid: do nothing.)
3. `Categories` > **Clear**.
4. **Loop 1**, over `Rows`: `Array_AddUnique(Categories, element.category)`.
5. On Loop 1 **Completed**, **Loop 2**, over `Categories` (element = `Cat`). Each pass:
   1. `CategoryRows` > **Clear**.
   2. **Loop 3**, over `Rows`: **Branch** on `element.category == Cat` (Equal Name); True: `Array_Add(CategoryRows, element)` (the whole row).
   3. On Loop 3 **Completed**: **Create Widget** (class `W_ControlCategory`; Owning Player = **Get Owning Player**) > `Populate(CategoryName = Cat, Rows = CategoryRows, IsGamepadRows = ShowGamepad)` > `SC_Scroll.AddChild` with the new widget.

**Event `Construct`:** call the parent (the base shows or hides Reset), then `RefreshAll`. (No `OnIMCRegistered`, no cast, no `Destruct`: the subsystem registered the contexts at the player's first setup, and each row listens to `onRowsChanged` itself.)

**Override `Reset`:** call the parent; **Get ControlsSettingsSubsystem** > **Is Valid** > `resetAll()`; then `RefreshAll`. The Blueprint does **not** check for or delete the `EnhancedInputUserSettings` slot (the subsystem owns the file); the rows have already redrawn themselves through `onRowsChanged`, and the rebuild is the guide's own choice.

**Status (2026-12-10).** Built in the editor; the graphs of `GetDisplayedKey`, `SetRow`, `PreConstruct`, `Construct`/`Destruct`/`HandleRowsChanged`, `OnKeySelected`, `Populate`, `GetFirstRow`, `RefreshAll`, `Construct` and `Reset` were checked from pastes and screenshots. **A compile and a run-time test are not recorded yet.**

**Test (run when the Options screen is open):**
1. Options > Controls shows one heading per category and one row per action with its label and key. An empty list means: **Enable User Settings** is off, no Input Action has a mapping name and a category, or the contexts are not in `DA_UIConfig.contextsByMode` (the subsystem logs a warning).
2. Rebind a key: the row shows it and it survives a restart.
3. Escape during a capture changes nothing. A reserved key (Pause, Back, navigation) reverts the row and shows the `KeyReserved` reason line.
4. Reset restores every default and the rows redraw.
5. **Print String** at the start of `OnKeySelected` does **not** print during a Reset (rule 1 above).

**Still open (all in D-46):** the conflict question (needs `findConflict` as `UFUNCTION`, a `swapKeys` function and a `KeyConflict` reason, Step 13.9 note); Part B; localized category titles; gamepad focus into the first row; the order of rows (`getRows()` is built from a map, so the order is not guaranteed; a sort by mapping name is a small C++ change if the list shuffles); and the assumption in rule 1.

#### 13.20.4 NOT DONE YET for the Controls rows (keep this list current)

When the designer asks "what is not done yet" for `W_KeyBinding`, `W_ControlCategory` or `W_ControlOptions`, answer from this list.

- [ ] **Run-time tests of the whole chain are deferred** (designer, 2026-12-10, D-47). They wait until the Input Mapping Contexts hold actions. **At 2026-12-10 no IMC has any action with a key**, so `getRows()` returns nothing and the Controls tab is empty; that is the data, not a widget fault. The tests are the five in this step's Test list.
- [ ] **Assets to fill before the test:** Enable User Settings is on; each rebindable Input Action has a unique mapping name and a category (by purpose, not by IMC name); the fixed actions (`IA_Pause`, Back, navigation) have **no** mappable setting; the contexts are in `DA_UIConfig.contextsByMode`; the label text keys and `DT_ReasonText` rows exist.
- [ ] **Compile of the three widgets** is not recorded.
- [ ] **Part B** of `W_ControlOptions` (the Keyboard/Gamepad row that sets `ShowGamepad`), D-43.
- [ ] **Key conflicts:** `findConflict` as a `UFUNCTION`, `swapKeys`, a `KeyConflict` reason from `tryRebind`, and the "Swap or cancel" branch in `OnKeySelected` (D-46).
- [ ] **Localized category titles** (D-45).
- [ ] **Gamepad focus** into the first row (`GetFirstRow`); untested.
- [ ] **Row order** (`getRows()` comes from a map); a sort in C++ only if the list shuffles.
- [ ] **Rule 1 check:** `Set Selected Key` from code does not raise `On Key Selected` (Print String test).
- [ ] **Styling pass** (the key selector's button and text style, the category title colour, the divider colour); placeholders only.

### Step 13.21 — Blueprint wiring: the first-launch benchmark in the loading cover

The Reference Project ran the benchmark from `W_LoadingBar` (`BeginLoading`, `HandleBenchmarkAnimationFinished`). The Awaken's loading cover is the Loading layer of Phase 12 (Doc B16, D-31). **Keep the same flow and the same three fixes**, wherever the cover's own widget code is:

1. At the start of loading, get the settings and check `shouldRunInitialBenchmark()` (the Reference Project's first fix: it must be **`shouldRunInitialBenchmark`**, not `hasRunInitialBenchmark`, otherwise a PC that failed twice would see the benchmark screen on every launch, or a failure would never be retried).
2. **True:** set the loading text to the key `UI.Settings.Benchmark.Running` ("Initializing game settings..."), play the fill animation (`Anim_BenchmarkFill`), and bind **"animation finished"** to `HandleBenchmarkAnimationFinished`. **False** (already has a tier, or has failed twice): set the bar to 25 percent and start the preload.
3. `HandleBenchmarkAnimationFinished`: `runFirstLaunchSetup(10, 1.0, 1.0)` (the Reference Project's second fix: it replaced `CheckAndRunInitialBenchmark`), then start the preload.
4. **The cast or the settings object is missing** (the Reference Project's third fix, not applied there): the failed branch must **log and continue to the preload**, never stop. With no `UAwakenGameUserSettings` the cover must still finish.
5. The benchmark call blocks the game thread; because it runs **after the fill animation has ended**, the bar is full and the text is on screen while it runs. Check that the fill animation ends at 25 percent so the bar does not jump when the preload sets 25 percent.

Test (the Reference Project's list): delete the saved settings file and start (text, animation, benchmark, preload, finish); start again (straight to the preload); force a failed benchmark twice (Medium applied, tier -1, attempts 1 then 2, the third launch skips the screen); a successful retry stores the tier and resets the attempts; clear the Game User Settings Class and confirm the cover still finishes with a log line.

### Step 13.22 — Blueprint wiring: `W_LanguageOptions` (the Language panel)

> **v3.7.** The guide had no wiring step for this panel. This step is written from the **built graphs** (both functions pasted as Blueprint text and traced on 2026-12-12). The panel has **one row and two functions**; everything else comes from `W_OptionPanel` (Step 13.17). **No compile result and no run-time test yet; the designer tests it at the end, together with the other panels** (D-63).

**What the panel does.** It builds one `W_OptionCycle` row that lists the supported languages by their own names. When the player picks one it calls `ULocalizationService::setCulture` (Doc R10) and, if that succeeded, `UAwakenGameUserSettings::setCultureName` (which saves the file and raises `Settings.Changed`, Step 13.5), then closes and reopens the Options screen so every text is read again in the new language. The panel never holds text of its own and never reads a language from a save slot.

**Create it.** Content Browser, folder of the other panels (the project keeps them in `Content/UI/Settings/`; the row `W_OptionCycle` is in `Content/UI/00OptionROws/`) → Widget Blueprint → Pick Parent Class **`W_OptionPanel`** (not `CommonUserWidget`) → name **`W_LanguageOptions`** (check the spelling in the Content Browser: it was first created as `W_LanguagOptions` and renamed). **The Designer stays empty**: it inherits `VB_Root`, `SC_Scroll` and the footer. **Class Defaults: `ShowReset` = off** (Step 13.11 rule 3: no Reset on Language; the base `Construct` then collapses `Btn_reset` and Back stays on the right). In `W_Settings` the fifth child of `Sw_Panels` (`Pnl_Language`) must be a `W_LanguageOptions`.

**Variables.**

| Variable | Type | Where | Purpose |
|---|---|---|---|
| `CultureCodes` | Array of Name | member | Parallel to the row's `OptionsArray`: index N is the culture of entry N |
| `LanguageRow` | `W_OptionCycle` reference | member | The one row; used to put the display back when `setCulture` refuses |
| `Names` | Array of Text | **local** of `InitializeOptions` | The native names, handed to the row as `OptionsArray` |

> **The row `Set` and the row's binding must use the member `LanguageRow`.** A variable promoted inside a function graph is a **local** variable and `OnLanguageChanged` cannot see it.

**`PreConstruct`** (Event Graph): call the parent `PreConstruct`, then `InitializeOptions()` (the same shape as `W_AudioOptions`). **Not seen in the pasted graphs; check that it exists** (13.22.2). Without it the panel stays empty.

**`InitializeOptions` (override), as built:**
1. Call the parent `InitializeOptions`; `SC_Scroll.ClearChildren`; `Clear` on `CultureCodes`; `Clear` on `Names`.
2. `Get Game Instance Subsystem` (class `LocalizationService`) into **Is Valid**. **Not Valid:** a Print String `Language panel: no LocalizationService` (Development Only) and stop; the panel stays empty and never hangs.
3. **Valid:** `ForEachLoop` over `getAvailableCultures`. Body: `Break S_SupportedCultureEntry`; add `Conv_StringToText(nativeName)` to `Names`; add `cultureName` to `CultureCodes`. Both arrays are filled in the same pass, so their indexes always match.
4. **Completed:** `ResolveKey("UI.Settings.Language.Label")` (the panel's own function, Step 13.17) for the label; `Create Widget (W_OptionCycle)` with **Owning Player = `GetOwningPlayer`**, `OptionsArray = Names`, `DefaultSelectedIndex = Max(Array_Find(CultureCodes, getActiveCulture), 0)`, `InText` = the label, `OptionType` left on its default (it is not used, see below).
5. `Set LanguageRow` (the member) from the new widget; `SC_Scroll.AddChild`; cast the returned slot to `ScrollBoxSlot` and `SetPadding` (0, 4, 0, 4) (the cast's `CastFailed` is left open on purpose: only the padding would be lost).
6. `Bind Event to OnOptionChanged` on `LanguageRow` (the **Target pin wired to `LanguageRow`**, see D-56) with a **`Create Event` pointing at the function `OnLanguageChanged`**.

**`OnLanguageChanged(SelectedIndex: int)`, as built (a FUNCTION, D-61):**
1. `Array_IsValidIndex(CultureCodes, SelectedIndex)` into a Branch; False does nothing.
2. `getAvailableCultures` is not called again: take `CultureCodes[SelectedIndex]` with **Get (a copy)** and call `LocalizationService.setCulture(cultureName)`. `Break S_LocalizationResult` and Branch on `success`.
3. **True (saved and applied):** `GetGameUserSettings` → **Cast To AwakenGameUserSettings** (`CastFailed`: Print String `Language panel: wrong Game User Settings Class`, Development Only) → `setCultureName(Conv_NameToString(CultureCodes[SelectedIndex]))`. Then `Get Local Player Subsystem`-style access to `LocalUIManager` (a `GetSubsystem` node of class `LocalUIManager`), **Is Valid**, `closeScreen(UI.Screen.Options)` and then `openScreen(UI.Screen.Options, subjectId = empty Guid)`. The return value and `refusalReason` of `openScreen` are not used (see 13.22.2).
4. **False (`setCulture` refused):** `LanguageRow.UpdateSelection(Max(Array_Find(CultureCodes, resolveEffectiveCulture(getActiveCulture)), 0))`. `UpdateSelection` is a `Direct` change, so it cannot raise `OnLanguageChanged` again (Step 13.15, rule 1).

**The four decisions in these graphs.**
- **The names are plain strings, never text keys** (D-60). `nativeName` in `DA_LocalizationSettings` is typed by the designer in the language's own script and is never translated; only the row **label** goes through `ResolveKey`. Because rows are matched by display text (Step 13.15, rule 2), every `nativeName` must be filled in and **different**.
- **The row binds `OnOptionChanged` (the index only), not `OnOptionChangedWithType`** (D-61). `E_SettingsOption` has no Language entry; the row's `optionType` stays on its default and is never read. This is the binding the Overall row of the Graphics panel uses.
- **The starting index and the revert use the service, not the saved string** (D-62). `getActiveCulture` (and `resolveEffectiveCulture` on the revert path) always names a culture that is in the list, because the service applies the fallback chain: the culture itself, its regional parent, then the default. The saved `cultureName` is only what R10 reads at boot.
- **Close and reopen** (D-59). Step 6.1 says screens rebuild their text on `Localization.CultureChanged`, but the C++ of the UI module has **no listener** for it (searched 2026-12-12). The tab buttons, the footer buttons (`TextKey`) and the other panels' labels are built once, so without a rebuild they stay in the old language. Reopening `UI.Screen.Options` rebuilds all of them. The cost is that the player lands on the first tab again.

#### 13.22.1 Run-time test list for the Language panel (done at the end, D-63)

- [ ] The row lists every supported language by its own name and the current language is preselected (also when the engine culture is a regional one such as `tr-TR`).
- [ ] Choosing another language changes the text once: **one** `Language changed from 'x' to 'y'` line in the Output Log, and the Options screen reopens with every tab, label and button in the new language.
- [ ] Reset is hidden and Back stays on the right; Back and Escape close the screen once.
- [ ] A refused culture puts the row back and raises no second change (no loop).
- [ ] **Standalone build, not PIE:** relaunch and the language is kept (in the editor the service does not persist the culture, `GIsEditor`).
- [ ] The development-only pseudo-localization entry is listed in the editor and **absent in a shipping build**.
- [ ] Gamepad: `GetFirstRow` lands on the row (Step 13.17, F.1 item b).

#### 13.22.2 NOT DONE YET for the Language panel (keep this list current)

**Built and graph-checked from pasted Blueprint text (2026-12-12):** `InitializeOptions`, `OnLanguageChanged`.

- [ ] **ONLY THE TESTS ARE OPEN, PLUS THE CHECKS BELOW. DECISION (2026-12-12): the run-time test is done at the END, together with the other panels** (D-63, same pattern as D-40, D-47 and D-58). Do not block other work on it.
- [ ] **`PreConstruct` was not in the pasted graphs.** Check the Event Graph for `PreConstruct` → parent → `InitializeOptions`.
- [ ] **Text key:** add `UI.Settings.Language.Label` to `ST_UI` and to the batch for Doc R10 (Appendix C). Until then the row label shows `[UI.Settings.Language.Label]`.
- [ ] **Data:** every `nativeName` in `DA_LocalizationSettings` is filled in and unique.
- [ ] **Class Defaults:** `ShowReset` is off; `Pnl_Language` in `W_Settings` is a `W_LanguageOptions`.
- [ ] **Starting index.** The built `InitializeOptions` uses `Array_Find(CultureCodes, getActiveCulture)`; put **`resolveEffectiveCulture`** between `getActiveCulture` and the `Array_Find` (as `OnLanguageChanged` already does) so a regional engine culture still selects its row.
- [ ] **Print String texts.** The `W_LanguageOptions "..."` text of the no-service print has stray quote marks in the pin value, and the cast-failed print has the quote marks inside the string. Remove them.
- [ ] **Does `closeScreen` followed by `openScreen` in the same frame reopen the screen?** Untested. Add a Branch on the `openScreen` return value and print `refusalReason` when it is false. **If it does not reopen** (the close is deferred and the open is refused as a duplicate), the fallback is for `W_Settings` to listen to `Localization.CultureChanged` and rebuild itself in place (it can also keep the Language tab selected). A `Delay` inside this widget is not reliable, because the widget has just been removed. **v3.8 finding (read from `LocalUIManager.cpp`):** `closeScreen` removes the tag from `openWidgets` **at once** (before the stack removes the widget), so the following `openScreen` is **not** refused as `already open`; a new `W_Settings` is pushed. What stays untested is the stack's own removal and push (a transition animation of the Common Activatable Widget Stack). Still test it at the end.
- [ ] **The failure branch is silent.** Add a Print String of the `failReason` tag (`Break S_LocalizationResult`) so a refused culture is visible.
- [ ] **Other open screens** are not rebuilt by this panel (only the Options screen is). At the moment the Options screen is the only screen open while the language is chosen; a language change from another place would need the `W_Settings`-style listener.
- [ ] **Compile warnings are not recorded.** Open the Compiler Results of both functions once.
- [ ] **Styling** (the row hover style, padding) is by eye and not final.

### Checkpoint 13

- Compile. The Options screen opens from the Main Menu and Back closes it. **v5:** the five panels also show inside the tablet's Settings page (theme Tablet) and Back there returns to the entries; **name open flag F-2** in the report.
- Options screen shell (**built; the run-time test is deferred to the end, D-67; the open list is Step 13.17.4**): **the test list of Step 13.17.3 passes** (five tabs, panel switching, Back and Escape close once, gamepad focus on the first row).
- `W_OptionPanel` runtime test (Step 13.17, deferred by D-40): footer layout, Reset hidden on Language, Back closes once, gamepad focus.
- Graphics (**built; the run-time test is deferred to the end, D-58; the open list is Step 13.16.2**): **the test list of Step 13.16 passes** (each preset tier applies; Overall shows the tier when the rows match and Custom when not; DLSS and Frame Generation rows appear and disappear correctly; on a PC without DLSS the DLSS entry is missing and High and Ultra use FSR). `r.NIS.Enable`, `r.NIS.Upscaling`, `r.Streamline.DLSSG.Enable`, `r.VSync` and the FSR variables read the values Step 13.5 sets for each method.
- First launch: the benchmark runs once behind the cover; the second launch skips it; a failed benchmark retries and stops after two (Step 13.21).
- Display: Screen Mode, Resolution, Monitor and HDR show Keep or Discard; Discard and the timeout both revert; Reset while the overlay is open discards first.
- Audio: a volume slider changes the level live and is saved on release; restart and the level is the same before the Main Menu draws. The output device list shows the devices and a swap works.
- Language (**built; the run-time test is deferred to the end, D-63; the open list is Step 13.22.2**): **the test list of Step 13.22.1 passes** (the language changes with no restart and the Options screen shows every text in the new language; no Reset button; the choice is kept after a relaunch of a standalone build).
- Slot selection (**`WB_SlotRow` built; `W_SlotSelection`: `RefreshSlots`, `OnRowPicked`, `UpdateButtons` partly built (12.2.2.1); no test yet; the open list is Step 12.2.3**): the list shows only existing slots, each with name, date and difficulty; picking a row selects it; Continue works only on a readable slot with files; New Game always works and opens New Game Setup with a fresh "Slot N" selected; Delete asks once through `W_Confirm`, No keeps the slot, Yes deletes it and the list refreshes; Back closes the screen.
- Controls: a rebind works for keyboard and for gamepad; Escape cannot be given to another action; the same key in two contexts that are active together asks to swap; Reset restores the defaults.
- A setting changed raises `Settings.Changed` (Output Log line from `Awaken.UI.Settings`, Step 14.2) and the Hide HUD value hides the five meter elements and the minimap.
- The Reference Review (Appendix E) is filled, and the change report for the framework and document changes of Appendix D (D-24 to D-36) awaits the designer.

---
## Phase 14 — Dev Tools and Testing (closing phase, Doc B22 3.10)

Everything here exists **only in non-shipping builds** (Doc B22 3.1: the shipping build holds no cheat code at all; wrap with `#if !UE_BUILD_SHIPPING`).

### Step 14.1 — Rules the commands follow (Doc B22 3.2)

Names are `Awaken.<Domain>.<Verb>`. Every command here is **Local** (it reads or draws, or changes only this machine's presentation), so it needs no host permission. Each writes one line to `LogAwakenUI` with its result. A command never writes a save. A command calls the manager's public functions, the same ones play uses; it never edits another framework's data.

### Step 14.2 — Commands

| Command | Runs | What it does |
|---|---|---|
| `Awaken.UI.OpenScreen <tag>` | Local | `openScreen` by tag; prints a refusal reason if refused |
| `Awaken.UI.CloseScreen <tag>` | Local | `closeScreen` |
| `Awaken.UI.CloseAll` | Local | Closes every Screen and Menu entry |
| `Awaken.UI.Mode <Gameplay\|Build\|Dialogue\|Scene\|Loading>` | Local | Sets the matching owner-state flag (and clears the others) so each owner-set input mode can be tested before its owner exists. The Screen and Menu modes come from an open screen: use `Awaken.UI.OpenScreen` |
| `Awaken.UI.Life <Healthy\|Downed\|Restrained\|Arriving\|Dead>` | Local | Calls `setIncapacitated` and opens or closes the matching overlay |
| `Awaken.UI.Feed <element> <a> <b>` | Local | Feeds a HUD element: `health 70 100`, `stamina 20 100`, `hunger 38 2` and `thirst 62` (the value 0 to 100, then the tier index 0 to 3, which is 0 when left out), `armor 1 0.5` (equipped, condition left). The warning state follows from the values (Step 7.11) |
| `Awaken.UI.Notice <Kind> [count]` | Local | Queues a notice of that kind |
| `Awaken.UI.Refusal <reasonTag>` | Local | Shows a refusal line |
| `Awaken.UI.Prompt <on\|off>` | Local | Shows a test prompt (verb, object, key, hold) or clears it |
| `Awaken.UI.Settings` | Local | Broadcasts `Settings.Changed` |
| `Awaken.Settings.Dump` | Local | Prints every option value, number value, the benchmark tier and attempts, and the pending risky change, one line each |
| `Awaken.Settings.Preset <0-3>` | Local | `applyPreset` for a tier (Low, Medium, High, Ultra) |
| `Awaken.Settings.Risky <ScreenMode\|Resolution\|Monitor\|Hdr> <value>` | Local | `beginRiskyChange` and raises the confirm request, to test Keep, Discard and the timeout without the panel |
| `Awaken.Settings.Confirm <timeoutSeconds>` | Local | Raises `UI.Request.ShowConfirm` with two test buttons, prints the answer when `UI.Confirm.Answered` arrives |
| `Awaken.Settings.ResetBenchmark` | Local | Calls `resetBenchmarkState()` (Step 13.5): benchmark tier back to -1, attempts to 0, saved, so the first-launch run can be repeated |
| `Awaken.UI.Break` | Local | **The situation most likely to break** (see below) |

**`Awaken.UI.Break`** opens the tablet (Settings page), the bag and the chat entry, then sets Downed, then fires nine different notices at once, then starts a scene, then ends it, then reloads the layout. It must finish with: no screens open, the HUD hidden during the scene and back after it, nothing left in `appliedContexts` that does not belong to the current mode, and no crash. It targets the places where this framework is most fragile: the stack bookkeeping, the incapacitation close rule, the notice queue limit, and a layout that is destroyed and re-created.

### Step 14.2a — Code (`Private/UIFramework/UIDebugCommands.cpp`)

```cpp
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "UIFramework/AwakenUILog.h"
#include "UIFramework/LocalUIManager.h"

static ULocalUIManager* getLocalManager(UWorld* world){
    if(world == nullptr){
        return nullptr;
    }
    ULocalPlayer* localPlayer = world->GetFirstLocalPlayerFromController();
    if(localPlayer == nullptr){
        return nullptr;
    }
    return localPlayer->GetSubsystem<ULocalUIManager>();
}

static void runOpenScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.UI.OpenScreen <tag>: no manager or no tag"), *getUIRoleName(world));
        return;
    }
    FGameplayTag tag = FGameplayTag::RequestGameplayTag(FName(*args[0]), false);
    FGameplayTag refusal;
    const bool opened = manager->openScreen(tag, FGuid(), refusal);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.OpenScreen %s -> %d, refusal %s"), *getUIRoleName(world), *args[0], opened ? 1 : 0, *refusal.ToString());
}

static void runCloseScreen(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        return;
    }
    manager->closeScreen(FGameplayTag::RequestGameplayTag(FName(*args[0]), false));
}

static void runMode(const TArray<FString>& args, UWorld* world){
    ULocalUIManager* manager = getLocalManager(world);
    if(manager == nullptr || args.Num() < 1){
        return;
    }
    manager->setSceneActive(args[0] == TEXT("Scene"));
    manager->setLoadingActive(args[0] == TEXT("Loading"));
    manager->setDialogueActive(args[0] == TEXT("Dialogue"));
    manager->setBuildToolActive(args[0] == TEXT("Build"));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.UI.Mode %s -> mode %d"), *getUIRoleName(world), *args[0], static_cast<int32>(manager->getInputMode()));
}

static FAutoConsoleCommandWithWorldAndArgs openScreenCommand(
    TEXT("Awaken.UI.OpenScreen"),
    TEXT("Opens a screen by tag. Example: Awaken.UI.OpenScreen UI.Screen.Tablet"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runOpenScreen));

static FAutoConsoleCommandWithWorldAndArgs closeScreenCommand(
    TEXT("Awaken.UI.CloseScreen"),
    TEXT("Closes a screen by tag."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runCloseScreen));

static FAutoConsoleCommandWithWorldAndArgs modeCommand(
    TEXT("Awaken.UI.Mode"),
    TEXT("Sets a test input mode: Gameplay, Build, Dialogue, Scene, Loading."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runMode));

#endif
```

Write the remaining commands (`CloseAll`, `Life`, `Feed`, `Notice`, `Refusal`, `Prompt`, `Settings`, `Break`, and the `Awaken.Settings.*` commands of the table) in the same pattern: one `static void run...(const TArray<FString>&, UWorld*)`, one `FAutoConsoleCommandWithWorldAndArgs`, one result line. `Feed` calls the HUD root's public feed functions (`manager->getHudRoot()`; add a small getter). The parsing of the Kind and the life state is a plain string comparison, as in `runMode`.

When Doc B22's cheat manager and extensions exist, move these into a **UI extension** of that cheat manager (Doc B22 4). Until then the console commands are acceptable and keep the same names.

### Step 14.3 — Debug view and log

**Debug view.** `Awaken.Debug.UI 0|1` (a console variable, local, never replicated, zero cost when 0). It prints on screen: the current input mode, the top screen, `screenOrder`, the input overlays, the pause state, the incapacitated flag, the notice queue length, and the HUD elements with their visibility. **No tick:** redraw only when the manager changes state (call the draw from `refreshTop()` and from the notice show and clear). It is a **new row** for Doc B22's debug-view table (owner B17); list it in the change report.

```cpp
static TAutoConsoleVariable<int32> debugUiVariable(
    TEXT("Awaken.Debug.UI"),
    0,
    TEXT("Draws the UI manager state on screen (non-shipping)."));
```

Draw with the engine's on-screen debug message call keyed by a fixed key, so each redraw replaces the last one.

**Log category:** `LogAwakenUI` (Doc B22 3.6). One `Log` line per state change, already written in the code above: layout attached; screen opened; screen closed; input mode changed; world paused or resumed; incapacitated changed; HUD built with N elements; HUD shown; `Awaken.UI.*` command results. Every line starts with the machine role in brackets (`getUIRoleName`, Doc B22 3.6) and every refusal line prints its reason tag. The two Phase 6 lines, **notice shown** (kind, key, reason tag) and **notice dropped** (kind and why), are already in the code of Step 6.3. Warnings: a screen with no widget class, a HUD element with no class, a `canOpenBag` owner query still stubbed. A reason tag or key with no text row is logged by Doc R10's lookup (it shows the key in square brackets, R10 3.1), not by this framework.

### Step 14.4 — Automated tests (Doc B22 3.7)

Tests live next to the code (`Private/UIFramework/Tests/UITests.cpp`) and use the engine's automation framework. The set below has **tier 1, tier 2 and tier 3** tests (tests 10 to 15 are the settings and gamepad tests added in v3) (the rule: at least three, not all of one kind; at least one that is not tier 1).

To make tier 1 possible, extract two small **pure** functions from the manager (no widgets, no world): the mode priority rule of Step 5.4 as `static E_UIInputMode pickInputMode(bool loading, bool scene, bool chatOpen, bool dialogue, bool inputOverlay, bool hasTop, E_UIInputMode topMode, bool build)` (`computeMode` calls it), and the notice drop choice of Step 6.3 as `static int32 pickNoticeToDrop(const TArray<E_UINoticeKind>& waiting, const TMap<E_UINoticeKind, int32>& orderByKind)`.

| # | Test | Tier | Sets up | Checks |
|---|---|---|---|---|
| 1 | `Awaken.UI.InputModePriority` | 1 | Calls `pickInputMode` with every combination of the flags | Loading beats Scene beats Chat beats Dialogue beats an input overlay beats the top screen beats Build beats Gameplay; chat inside a dialogue gives Menu |
| 2 | `Awaken.UI.NoticeQueue` | 1 | Fills a queue past `noticeQueueLength` with mixed kinds | Order is failures first; equal kind and key merge into one line with a count; `pickNoticeToDrop` never picks a failed save; a full queue of failed saves keeps all of them |
| 3 | `Awaken.UI.StackRules` | 2 | A test map with a layout; opens Bag then the tablet; sends the bag key; sends Back | The open key of a screen **not on top** does nothing; Back pops **only the top**; a second open of the same tag is refused |
| 4 | `Awaken.UI.IncapacitationClose` | 2 | Opens Bag; the tablet on Settings (Options pane open); ChatEntry; sets Downed; then repeats with the tablet on Blueprints | The bag closes; the tablet stays on Settings with its panes; **a tablet on Blueprints or Map closes**; the chat entry stays; setting a scene then closes **all** of them and none reopens |
| 5 | `Awaken.UI.BagInputMode` (Doc B22 starter test) | 2 | Opens the bag with an enemy nearby | No movement, look, hotbar, attack or interact reach the world; the cursor is visible; the world keeps running and the enemy can still hit the player |
| 6 | `Awaken.UI.BagOpenPlaces` (Doc B22 starter test) | 2 | A map with water, a ledge, a block box, an allow box overlapping a block, and a station | Refused with no animation and the message in each blocked state; allowed in the allow box; a station skips only the place checks and still refuses Bagless or heavy |
| 7 | `Awaken.UI.HudVisibility` | 2 | Feeds the five elements; opens the tablet; plays a scene; turns Hide HUD on | The HUD hides while the tablet is up (any page) and in a scene; Hide HUD hides only the five meter elements and the minimap; the prompt hides while a Screen entry is open |
| 8 | `Awaken.UI.NoReplication` (B22 starter "Bag is local only") | 3 | Listen server plus one client; the host opens and closes the bag and changes a setting | **No replicated state and no network message** from either; the client sees no change in the host's character; each machine's HUD shows only its own health |
| 9 | `Awaken.UI.TabletPages` (v5, replaces StartAgainWhileDowned) | 2 | Test map; sends B, M and Esc in single player and in a listen server; sets Downed | The right page opens; the same key lowers it; another key switches the page; the world is paused **only** on Settings in single player and **never** in co-op; Downed allows only Settings and refuses the others with `Reason.UI.TabletPageBlocked` |
| 9b | `Awaken.UI.TabletVariants` (v5) | 2 | A test family with tiers I, II and III, only I and III unlocked | The Variants row shows two tiles labelled I and III; with only one tier unlocked the whole row is hidden; a locked tier is never created; Build selects the shown tier |
| 10 | `Awaken.Settings.PresetTable` | 2 | `DT_GraphicsPresets` loaded from `DA_SettingsConfig` | All 8 rows exist (tier 0 to 3, with and without DLSS), each found by `findPreset`; every column equals the table of Step 13.3; the row names are the eight names `RefreshOverall` reads |
| 11 | `Awaken.Settings.RangeClamp` | 1 | `setValue` with values below, inside and above each range | Every value is clamped; `ScreenEffectIntensity` can never reach 0; camera shake and head bob can |
| 12 | `Awaken.Settings.UpscalerRules` | 2 | `setUpscalingMethod` and `setUpscalingQuality` on a test settings object, then read the console variables back through the console manager | The five canonical indices give TSR 50, 50, 67, 67, 100; FSR 4, 3, 2, 1, 0; DLSS 3, 0, 1, 2, 4; switching method turns the other two off and writes `r.NIS.Upscaling` 0; `setFrameGeneration(true)` is refused when unsupported and, when applied, writes `r.VSync` 0; `setSharpening` above 0 turns `r.NIS.Enable` on only under DLSS; leaving DLSS turns frame generation and NIS off |
| 13 | `Awaken.Settings.ConfirmFlow` | 2 | Test map; `Awaken.Settings.Risky Resolution`; then Keep, Discard and no answer | Keep stores the value and saves; Discard and the timeout revert; a close with no answer (scene start, closing Options) reverts; two pending changes never exist at once |
| 14 | `Awaken.Settings.ReservedKey` | 2 | The Controls subsystem with a test local player | Escape, Start and B cannot be given to another action (`Reason.Settings.KeyReserved`); a key shared by two contexts that are never active together is allowed; a conflict inside an active set asks Swap or Cancel |
| 15 | `Awaken.Settings.GamepadStaging` | 2 | Bag test map, gamepad input only | Focus plus X stages one unit; modifier plus X stages the stack; X on a staged item returns one; the host's answer is the same as for the mouse |

The **bag page 3D cost** is a **measured task**, not a test with a pass mark (Doc B22 3.7): record the open time of a full page on the test machine and write it in the report.

Test 3 to 7 need the layout attached on a test map: create `Tests/Maps/UI_TestMap` with the Game Mode and PlayerController of the project and the `DA_UIConfig` set.

### Step 14.5 — Two-player check (one listen server plus one client)

1. Start a listen server and join one client (two editor windows, or two builds).
2. **Pause:** the host opens the tablet on Settings: the host's world does **not** pause (co-op) and the client's HUD is unchanged. The HUD hides only on the host's screen.
3. **Bag:** the client opens and closes the bag. The host sees the client's character **unchanged** (no animation, no state). The client's HUD health is the client's, not the host's.
4. **Names:** each player sees the other's platform name within 50 m and not beyond. No name entry anywhere.
5. **Chat:** the client types a message; both players see it in the chat box; it fades; offline play shows no chat.
6. **Downed:** the host forces the client Downed: the client sees the countdown overlay and can open **only** the tablet's Settings page and chat; the host sees the marker and countdown.
7. **Sleep counter:** both players choose to sleep: both see the same **n of N** counter; the fade starts on both only when the skip runs.
8. **Reconnect:** drop the client's connection: the client shows the reconnecting overlay; after the data's number of tries it shows Leave Server, which returns to the Main Menu.
9. **Server Friends (v5, replaces Difficulty):** only the host sees the entry. The host kicks the client (back to the Main Menu), bans a player (the player cannot rejoin with the link), unbans him (he can), copies the link, resets it (the old link is refused, a player already inside stays). Difficulty cannot be changed in game.
10. **Settings:** change a setting on the client: nothing changes for the host, and no setting is in any save file.
11. **Settings and gamepad:** on the client, change a graphics row, a volume, a keybinding and a gamepad value; run Keep and Discard on a resolution change. Nothing changes for the host, `Settings.Changed` is raised only on the client, and the client can play the bag and the tablet with a gamepad alone (once the gamepad bindings exist).

What the **client must see**: its own HUD, its own prompt, the other player's name and chat, the shared sleep counter, and **nothing from the host's screens** (no bag, no tablet, no Server Friends, no notices that belong to the host).

### Step 14.6 — Done when

- [ ] Every phase's Checkpoint passed and was reported to the designer.
- [ ] The commands of 14.2 run, and `Awaken.UI.Break` finishes clean.
- [ ] The tests of 14.4 pass (the measured bag task and the benchmark duration of Step 13.5 are recorded).
- [ ] The two-player check of 14.5 has been done on a listen server plus one client.
- [ ] The five `ownerIs...` stubs of Step 11.2 are replaced, or each remaining stub is listed with the reason.
- [ ] The Reference Review (Appendix E) is filled, any change it proposes is in a **separate change report**, and the designer has answered the open points of Appendix D (or recorded each as still open).
- [ ] The Doc02 20.7 checklist (F.3) is ticked and **no Awaken file mentions the Reference Project**.

---

# REFERENCE TABLES (used by the phases above)

Phase 14 (Dev Tools and Testing) closes the build phases above; these appendices are for reference.

---

## Appendix A — Designer-confirmed decisions this guide must not change

Source: Doc B17 and its amendments. A change to any of these needs the designer's word (Doc00 2.8, 7.1).

1. UI is built with **Common UI**; every action goes through **Enhanced Input**. **A gamepad is supported at launch** (designer's word, 2026-11-07; this replaces "no gamepad at launch", D7 and B17 3.3, D-24).
2. The always-there HUD shows **only health, stamina, hunger, thirst and external armor**, always visible, **bottom right**, hideable in the game settings (a local setting). The **hotbar is never drawn**. No damage numbers, hit markers, boss bar, clock or minimap. Illness, tiredness, enemy blood and low health reach the player **only through screen effects** (Doc B04), no icons.
3. Notices: a **single short line** near the prompt, only for save succeeded or failed, an item did not fit and was dropped, something unlocked, and the world is older than the character. Refusal reasons use the same single line. Everything else stays hidden.
4. The interaction prompt appears **only when the player can interact**; a refused object shows no prompt; pressing the key anyway shows a short reason line.
5. Names show above **other players within 50 m**; there is a text chat but **no teammate list, no pings, no voice chat**; no name-entry widget.
6. **(v5, changed by the designer)** The pause menu is the **Settings page of the field tablet**: **Continue, Options, Server Friends (host only), Exit Server (co-op), Exit Game**; no Start Again, no Difficulty, no save button; **only single player pauses the world, and only while the Settings page is shown**. A Downed or Restrained player can open **only the Settings page**, plus **chat**.
7. **Nothing pauses** otherwise: opening the bag or a dialogue never stops the world, hunger or time.
8. **The bag**: one screen, five pages, no All page, fixed slots, 3D piles, UI-only input, local-only presentation, no dragging to reposition (dragging only into crafting), craft buttons, a separate staged widget. Clothes are visible on the Others page and worn from a hover button; the HUD shows none.
9. **(v5, changed by the designer)** The Map is a page of the field tablet. It shows the ground type around, the player as an arrow, a north marker, a scale bar and, in co-op, the other players as rings with a Nearby list; **no zoom and no pins**. Whether the Map still needs the item in the bag is open (D-107).
10. **Settings** are local, never saved with a world or character, never replicated, never change a gameplay result. (v3.1: the settings code is the Reference Project's proven code and Blueprints ported to the Awaken conventions, in its own framework folder, D-26 and D-34; B17 3.13 still holds for everything it fixes.)
11. **(v5, removed by the designer)** Start Again does not exist. A Restart Checkpoint was proposed and dropped.
12. **(v5, changed by the designer)** Difficulty is chosen **only when the server is created** (Main Menu, New Game Setup); it cannot be changed in game and nothing in game shows it. Peaceful and its options are chosen before the server is created.
13. Every string is a **text key**; the only exceptions are chat text and the platform name.
14. A message sent on the host is **never received on a client**: screens read state or messages raised locally from replicated state.
15. Code style: **Doc02 section 20** (camelCase, no `b` prefix, `E_`, `FS_`, `FD_`, `T_`, brace layout, `00Enums` to `04Delegates`).
16. **The Awaken's project files never name the Reference Project** or its document numbers.
17. *(designer's word, 2026-11-07)* **All settings ship at launch**: DLSS, Streamline frame generation, NIS and FSR upscalers, the benchmark, audio output device selection. No later settings update. The **Account tab is dropped**.
18. *(designer's word, 2026-11-07)* **Pause and UI Back are fixed** (Escape; Start; B or Circle), are never shown in the Controls tab, and a key used by a fixed action cannot be given to another action.
19. *(designer's word, 2026-11-07)* **Settings apply immediately, with no Apply button.** Only Screen Mode, Resolution, Monitor and HDR ask Keep or Discard (10 second default, reverts on Discard or timeout).
20. *(designer's word, 2026-11-07)* **One local settings class** holds Graphics, Display, audio volumes, comfort and gamepad values; **Controls is its own subsystem** on Enhanced Input user settings (a second local file accepted). Audio volumes are owned by the settings class and applied by Doc R09.
21. *(designer's word, 2026-11-07)* **Gamepad crafting** uses focus, not a virtual cursor: a focused item plus a button stages, the same requests as the mouse (Step 11.8; the button choices are PROPOSED).

---

## Appendix B — What the UI listens to (from B17 section 5)

"Local owner" means the owning player's machine only. Read the owner's real struct in the source; the fields below are the specification's, not a guarantee of the code. Two names are written in full as the Tag Registry has them (`Building.Blueprint.StepAdvanced`, `Building.Piece.DurabilityChanged`); B17 section 5 drops the `Building.` root.

| Message | Owner | Delivery stated by the owner | Fields (spec) | What the UI does |
|---|---|---|---|---|
| `Interaction.FocusChanged` | B18 | Local to the owning player | prompt (`S_InteractionPrompt`) | Show or clear the prompt |
| `Interaction.HoldStarted`, `HoldCancelled` | B18 | Server, then local to the owner | duration, cancel reason | Hold ring; cancel reason |
| `Hotbar.Changed` | R01 | Local on every machine | | Refresh the hotbar **inside the bag only** (no hotbar on the HUD) |
| `Inventory.GrantDropped` | R01 | Server only, then local to the owner | Player, ItemID, Quantity | Notice: item did not fit |
| `Crafting.SessionOpened`, `SessionClosed` | R02 | Local to the crafting player | | Staged piles; returned items |
| `Crafting.ItemCrafted` | R02 | Server, then local to the crafter | | Result appears in its slot |
| `Stats.HPChanged`, `StaminaChanged` | R08 | Server, then local to the owner (owner's machine only) | NewValue, MaxValue, SourceTag, PlayerId | Health and stamina |
| `Survival.Meter.TierChanged` | B03 | Server, then local to the owner | MeterType, OldTier, NewTier | **v3.10: the HUD does not listen to it.** It reads the hunger and thirst value and tier on a timer (Step 7.11, D-81), because the dots follow the value |
| `Survival.Meter.CriticalThresholdReached` | B03 | same | | **Nothing** (no icon or warning on the HUD) |
| `Combat.WeaponBroke` | R03 | Server, then local to the owner | | **Nothing** by default |
| `Combat.BloodSplashed` | R03 | Server only | | Not listened to |
| `Checkpoint.PlayerDowned`, `PlayerRevived` | B02 | Local on every machine (from replicated state) | DownedCharacter | Downed overlay; **compare with the local pawn** |
| `Checkpoint.PlayerRestrained`, `EscapeCompleted` | B02 | Local on every machine | | Restrained prompt |
| `Checkpoint.RespawnResolved` | B02 | Server, then local to the owner | DeadCharacter, `S_DeathResolutionResult` | Death screen |
| `Checkpoint.DeathBagSpawned` | B02 | Server, then local to the owner | | The faint in-world marker for the owner only (not a HUD element) |
| `Time.SleepWaitingForGroup` | R12 | Local on every machine | WaitingCount, RequiredCount | Counter n of N |
| `Time.SkipStarted`, `SkipEnded` | R12 | Local on every machine | FadeOutSeconds | Fade out; fade in; pause key off |
| `Progression.UnlockGranted` | R06 | Local on every machine | unlock tag | Notice: unlocked (ignore story and discovery tags) |
| `Harvest.Completed` | B08 | Server, then local to the owner | | **Nothing** (no popup) |
| `Save.Started`, `Completed`, `Failed` | R13 | Server, then local to the owner | Scope, Player | Completed and Failed: notice. Started: nothing |
| `Save.WorldOlderThanCharacter` (PROPOSED) | R13 | Server, then local to the owner, once at join | | Notice |
| `Processing.JobReady`, `JobInterrupted` | B10 | Local on every machine | | **Nothing** by default |
| `Building.Placement.Rejected`, `Building.Blueprint.StepAdvanced`, `Building.Piece.DurabilityChanged` | B01 | Server then local (rejection, next step); local from state (piece) | | Preview reason; next requirement; piece health (Build mode only) |
| `Carry.Began`, `Carry.Ended` | B07 | Local on every machine | | **No carry icon** (the HUD shows none) |
| `Equipment.ArmorEquipped`, `ArmorUnequipped` | R05 | Local on every machine | StackIndex, ItemInstanceID | External armor |
| `Dialogue.NodeReached`, `Completed` | R11 | Server, then local to the talking player | | Dialogue line; close the screen |
| `Cinematic.SceneStarted`, `SceneEnded` | R17 | Server, then local to the owner (PROPOSED) | | Hide and restore the HUD; Scene mode; close screens |
| `Session.PeerJoinRejected` | B05 | Server, then local on the joining machine | PeerId, FailReasonTag | Join failed |
| `Session.Reconnecting`, `ReconnectFailed` | B20 | Local on the guest | Attempt number | Reconnecting overlay |
| `Session.HandoverRequested` | B20 | to the chosen player | | Handover confirmation |
| `Session.PlayerJoined`, `PlayerLeft` | B20 | Local on every machine | PlayerIdentity, display name | Name tags |
| `Session.Chat.Message` | B20 | Server, then local on every machine | Sender, text | Chat box |
| `Difficulty.Changed` | B13 | Local on every machine (from the replicated carrier) | OldDifficulty, NewDifficulty | Difficulty label |
| `GameFlow.LoadStarted`, `LoadCompleted`, `ReadyForGameplay` | B06 | Local | SlotName, isReload | Loading widget; push the HUD |
| `OnLoadingFinished` | B16 | Local event | | HUD may start its first update |
| `Audio.Voice.Started`, `Ended` | R09 | Local on each machine | | Subtitles: **on hold, not wired** |
| `Audio.OutputDeviceChanged` (PROPOSED, v3, Step 13.8) | R09 | Local | | The Audio panel refreshes its device list |
| `Settings.Changed` | The settings framework (Phase 13) | Local, no payload (D-3) | | Re-read Hide HUD; rebuild screens that cached a setting. R09, R10, B04, B18, B21 listen to the same message |
| `UI.Confirm.Answered` (v3, Step 13.7) | This framework | Local | requestId, buttonIndex, timedOut | The caller that raised `UI.Request.ShowConfirm` acts on the answer |
| `Localization.CultureChanged` | R10 | Local | Culture | Rebuild cached text |
| `AI.Phase.Changed`, `Wounded`, `Duty.Changed`, `Zone.Cleared` | B12 | Server only | | None |

Messages this framework **sends or owns**: `UI.Request.OpenScreen`, `UI.Request.CloseScreen`, `UI.Request.ShowRefusal` (PROPOSED), `UI.Request.ShowConfirm` and `UI.Confirm.Answered` (PROPOSED, v3), `Settings.Changed`.

---

## Appendix C — Tags and text keys

**Tags** (all declared in `T_UIFramework.h`; leaf names marked PROPOSED are GUIDE CHOICE until the designer accepts them; add to the Tag Registry through the change report):

| Tag | Status |
|---|---|
| `UI.Request.OpenScreen`, `UI.Request.CloseScreen` | In the Tag Registry (B17) |
| `UI.Request.ShowRefusal` | **PROPOSED, new** (gap in the spec, D-5) |
| `UI.Request.ShowConfirm`, `UI.Confirm.Answered`, `UI.Screen.Confirm` | **PROPOSED, new in v3** (generic confirm overlay, D-32); add through the change report |
| `Reason.Settings.KeyReserved` | **PROPOSED, new in v3** (D-25); needs a `DT_ReasonText` row |
| `Settings.Changed` | In the spec (B17 4, R09, R10); **not yet in the Tag Registry**: add it through the change report |
| `UI.Screen.*` (the 27 screen tags of Step 2.3) | Root in the registry; leaves PROPOSED |
| `UI.HUD.*` (Health, Stamina, Hunger, Thirst, ExternalArmor, InteractionPrompt, PlayerName, ChatBox, BuildFeedback, NoticeLine, Subtitles) | Root in the registry; leaves PROPOSED |
| `Inventory.FailReason.CannotOpenHere` | PROPOSED name (B17 3.6) |
| `Interaction.FailReason.HandsFull`, `NotAllowedInState`, `BagFull`, `HostOnly`, `Busy`, `EnemyAware`, `Cooldown` | Owned by Doc B18; the UI only maps them to text |
| `Interaction.FailReason.Bagless` | In the Tag Registry (owner R13, PROPOSED); used for a Bagless refusal (D-9); needs an R10 row and key |
| `Player.State.Incapacitated` | In the Tag Registry (owner B02, R04); a possible state read for the incapacitated flag (D-10) |

**Text keys** (strings live in Doc R10's String Tables; never in code):

| Key | Table | Status |
|---|---|---|
| `UI.SlotList.NeverSaved`, `UI.Coop.SaveNote`, `Reason.Interaction.BagFull` | ST_UI / ST_Reasons | Approved (Index A100) |
| `UI.Crafting.DropHere`, `UI.Crafting.NeedsStation` | ST_UI / ST_Reasons | PROPOSED (Index A115). `Reason.Crafting.ExtraIngredients` is removed (D-98) |
| `UI.Inventory.Page.Weapons / Tools / Consumables / Materials / Others`, `UI.Inventory.Hover.Specs`, `UI.Inventory.Hover.Durability`, `Reason.Inventory.CannotOpenHere` | ST_UI / ST_Reasons | PROPOSED (Index A115); the refusal wording is the designer's |
| `Reason.Time.WindowClosed / NotCounted / InScene / SkipRunning` | ST_Reasons | PROPOSED (R12-IG6) |
| `UI.Notice.SaveSucceeded / SaveFailed / ItemDidNotFit / ItemsDidNotFit / Unlocked / UnlockedMany / WorldOlderThanCharacter` | ST_UI | **GUIDE CHOICE (PROPOSED)** names; wording is the designer's |
| `UI.HUD.NumbersFormat` (`{Current} / {Maximum}`, shown in the HUD ring for health and stamina) | ST_UI | **RETIRED in v3.12** (D-86): the HUD has no numbers any more; do not create this key (D-77 superseded) |
| Tablet entries and pages (v5), saves-pending prompt, death screen, lobby, downed and restrained texts | ST_UI | To be collected while building Phases 9 to 12 and sent to Doc R10 as one batch |
| `UI.Settings.Tab.Graphics / Display / Audio / Controls / Language`, `UI.Settings.Reset`, `UI.Settings.Back` | ST_UI | **PROPOSED, new in v3**; wording is the designer's. **v3.8:** these five keys are also the **tab ids** of `W_Settings` (D-64); the spelling must match exactly (`.Audio`, `.Language`) |
| `UI.Settings.Language.Label` (the label of the one row of the Language panel) | ST_UI | **PROPOSED, new in v3.7**; wording is the designer's. The language **names** are not keys (D-60) |
| One label key per graphics row (`labelKey` of `DT_GraphicsOptions`) and one key per choice (the values of its `option` map), for example `UI.Settings.Graphics.Shadow.Label`, `UI.Settings.Graphics.Level.Low / Medium / High / Ultra / Custom`, `UI.Settings.Graphics.Off / On`, `UI.Settings.Graphics.Upscaling.Off / Tsr / Fsr / Dlss`, `UI.Settings.Graphics.Quality.UltraPerformance / Performance / Balanced / Quality / Native`, `UI.Settings.Graphics.Sharpening.Low / Medium / High`, and one key per Bloom value | ST_UI | **PROPOSED, new in v3** (D-29); the data names them, the strings are the designer's. The texts of one row must differ (Step 13.15) |
| `UI.Settings.Display.ScreenMode / Resolution / Monitor / Hdr / FrameRate / Vsync / Brightness / Saturation / Contrast / HdrNits` and their choice keys | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Audio.Master / Music / Effects / Voice / Ambient`, `UI.Settings.Audio.OutputDevice`, `UI.Settings.Audio.SystemDefault` | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Comfort.*` (hide HUD, screen effect intensity, camera shake, head bob, field of view, press once, subtitles) and `UI.Settings.Gamepad.*` (stick deadzone, look sensitivity, invert Y, vibration) | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Controls.Conflict`, `UI.Settings.Controls.Swap`, `UI.Settings.Controls.Cancel`, `UI.Settings.Controls.KeyReserved`, `UI.Settings.Controls.Keyboard`, `UI.Settings.Controls.Gamepad` | ST_UI / ST_Reasons | **PROPOSED, new in v3** |
| `UI.Settings.Controls.Category.*` (one per category, for example `Movement`, `Combat`, `Interaction`, `Build`), and one text key per rebindable action in `DA_SettingsConfig.actionTextKeys` | ST_UI | **PROPOSED, new in v3.3** (the category titles are the raw category name until this is done, D-45) |
| `UI.Settings.Risky.Question`, `UI.Settings.Risky.Keep`, `UI.Settings.Risky.Discard`, `UI.Settings.Risky.Countdown` (argument: Seconds) | ST_UI | **PROPOSED, new in v3** |
| `UI.Settings.Benchmark.Running` | ST_UI | **PROPOSED, new in v3** |
| `UI.SlotSelection.Title / Continue / NewGame / DeleteSlot / DeleteConfirm / DeleteYes / DeleteNo` | ST_UI | **PROPOSED, new in v3.8.1, carried into v5.1**; wording is the designer's. **NOT ADDED to `ST_UI` yet** |
| `UI.SlotList.Unreadable` (a slot that has files but cannot be read) | ST_UI | **PROPOSED, new in v3.8.1, carried into v5.1**. **NOT ADDED to `ST_UI` yet** (designer, 2026-12-13) |
| `Difficulty.Normal / Hard / Survival / Peaceful` (the **tag name is the key**, D-125) | ST_UI | **PROPOSED, new in v3.8.1, carried into v5.1**. **NOT ADDED to `ST_UI` yet**; check the real difficulty tags against Doc B13 first |
| `UI.MainMenu.LoadGame` ("Load Game") | ST_UI | **PROPOSED, new in v5.1** (designer's decision of 2026-12-17: Continue becomes Load Game). Replaces `UI.MainMenu.Continue` on `Btn_Continue`. **NOT ADDED to `ST_UI` yet**; confirm `UI.MainMenu.Title` there too |
| `UI.JoinFailed.Title` ("Could not join"), `UI.JoinFailed.Dismiss` ("OK") | ST_UI | **PROPOSED, new in v5.1** (Step 12.2.7). **NOT ADDED to `ST_UI` yet**; the designer deferred the text setup until all widgets are finished |
| `Reason.Session.OwnershipUnverified`, `.VersionMismatch`, `.Timeout`, `.SessionFull`, `.WrongPassword`, `.Banned`, `.NotFriend`, `.NotAccepting` | ST_Reasons, one row each in `DT_ReasonText` for the tags `Session.JoinFailReason.*` | **PROPOSED, new in v5.1** (Step 12.2.7). **NOT ADDED yet**; the wording is the designer's |
| Refusal reasons of every framework | `DT_ReasonText` (reason tag to key) | A new reason is a new row, never new code |

---

## Appendix D — Decisions and open points for the designer

Everything the guide could not take from the spec. **Recommended** is the default the guide used; none is final until the designer says so (Doc00 2.6). Items marked **SPEC GAP** are places where Doc B17 or a neighbouring document is silent or inconsistent.

| # | Point | Recommended / used in the guide |
|---|---|---|
| D-1 | New small closed enums `E_UILayer`, `E_HUDVisibilityRule`, `E_UINoticeKind` | Accept |
| D-2 | `DA_UIConfig` holds every UI number; reached from **Project Settings > Awaken > UI** | Accept |
| D-3 | `Settings.Changed` has **no payload** (R10); consumers re-read | Accept; add one field later if wanted |
| D-4 | HUD and Overlay are **free layers** (several widgets at once); Loading, Menu, Screen are Common UI stacks (a stack shows only its top) | Accept |
| D-5 | **SPEC GAP.** No message carries a refusal reason to the UI. New `UI.Request.ShowRefusal` | Accept, or name another path |
| D-6 | **SUPERSEDED in v5.** The in-game server widget is now a pane inside the tablet (Menu mode) | Closed |
| D-7 | HUD visibility rule `WhenChanged` is not implemented (all five use Always); `WhileActive` and `WhenBelowFull` are | Accept |
| D-8 | **SUPERSEDED in v5.** Difficulty and Known blueprints are removed; Server Friends is an entry of the tablet's Settings page (Step 10.14) | Closed by the designer's v5 decisions |
| D-9 | Bagless refusal tag. B17 says "a short reason, not a silent nothing" without a tag. The Tag Registry already has `Interaction.FailReason.Bagless` (owner R13, PROPOSED; no R10 key yet) | Used `Interaction.FailReason.Bagless` for Bagless and `Inventory.FailReason.CannotOpenHere` for a blocked place; the designer may merge them |
| D-10 | **SPEC GAP.** No message for the **Arriving** state in B17's list | Read `E_PlayerLifeState` or the loose tag `Player.State.Incapacitated` (B02, R04); ask the Doc B02 owner for a local message |
| D-11 | **SPEC GAP.** No message tells the UI that a container or station lock was released (too far, destroyed, unloaded) | Ask the Doc B18 owner for a local message; no polling |
| D-12 | "Single player" = `NM_Standalone` for the pause (and "Offline" in log lines). Doc B20 has no offline query: offline means no session object | Accept; ask the B20 owner for an offline query if offline ever runs as a listen server |
| D-13 | `UI.Screen.Options` sits on the **Screen** layer; **v5:** only the Main Menu opens it, the tablet hosts the panels | Accept |
| D-14 | Names above players: a low-rate timer that exists only while other players exist | Accept, or a widget component |
| D-15 | Notice line keys; the world-older notice order (second in the queue) | Accept; wording is the designer's |
| D-16 | `UI.Screen.*` and `UI.HUD.*` leaf names | Accept or rename in one place |
| D-17 | Back and the open key close through Common UI (`bIsBackHandler`, a bound Enhanced Input action) | Accept; the Reference Project's working approach wins |
| D-18 | `Content/UI/...` folder layout | Keep the designer's own layout if it exists |
| D-19 | Common UI input mode per screen mode (Menu and Dialogue = Menu, Screen = All, others fall back to Game) | Confirm in the editor |
| D-20 | The HUD root is created by the manager from `DA_UIConfig.hudRootClass`, not from the screen registry | Accept |
| D-21 | **Spec convention clash.** B17 section 10 says tags go in `DefaultGameplayTags.ini`; Doc02 20.2 declares native tags in C++ | Used native tags (one source per tag) |
| D-22 | Doc B17 3.2 repeats the phrase "designer-approved, Index A112, written in Index A109, S7-F04" several times in one paragraph | Editorial only; clean up in the next doc pass |
| D-23 | **GUIDE CHOICE.** Doc B16 does not say how its cover widget reaches the Loading layer. This guide proposes `ULocalUIManager::pushToLayer(E_UILayer::Loading, ...)` | Accept; the B16 owner adopts it or names another path |
| D-24 | **Gamepad at launch** (designer's word, v3). Reverses "no gamepad at launch" (B17 3.3, D7). Gamepad keys live in the same mapping contexts; gamepad-only settings are stick deadzone, look sensitivity, invert Y and vibration; chat entry stays keyboard-only on PC | Used. Needs the B17 3.3 sentence changed (change report) |
| D-25 | **Pause and UI Back are fixed** (Escape; Start; B or Circle) and never appear in the Controls tab; a key used by a fixed action cannot be given to another action (`Reason.Settings.KeyReserved`). B17 3.3 says everything except interaction is a rebindable data mapping | Used (designer's word). B17 3.3 gets one exception sentence |
| D-26 | **GUIDE CHOICE.** The settings code is its own framework folder `SettingsFramework`, reached from **Awaken > UI** (`settingsConfig`), not part of `UIFramework`. B17 3.13 said settings are built outside the UI framework | Accept, or name another folder |
| D-27 | One local settings class holds Graphics, Display, audio volumes, comfort and gamepad values in `GameUserSettings.ini`. The audio volumes **move** there (the Reference Project kept them in a game-instance SaveGame) | Used (designer's word) |
| D-28 | Doc R09 **applies** the five volumes (on `Settings.Changed` and at boot); the UI never touches an audio bus. **Audio output device selection** is a request to the Doc R09 owner (list, swap, `Audio.OutputDeviceChanged`) because R09 3.12 lists five sliders only | Used; the R09 change report is needed |
| D-29 | Sliders **apply live and save on release**; every row label and choice is a **text key** (the `labelKey` and the `option` map of `DT_GraphicsOptions`, replacing the enum-name labels and plain-Text choices of the Reference Project). *(v3 also said rows come from data with `sortOrder`, `groupId` and `condition`; v3.1 withdraws that, see D-34.)* | Used (designer's word) |
| D-30 | Controls is its own `ULocalPlayerSubsystem` on Enhanced Input user settings; the engine keeps the mappings in a **second local file** | Used (designer's word) |
| D-31 | **GUIDE CHOICE.** The first-launch benchmark runs behind the Loading cover (text `UI.Settings.Benchmark.Running`, one frame drawn first), triggered from the Loading layer; the settings class does the work | Accept; the B16 owner adopts it |
| D-32 | **Auto-apply with no Apply button; only Screen Mode, Resolution, Monitor and HDR ask Keep or Discard** (10 s default, reverts on Discard or timeout). HDR as a risky row departs from the Reference Project's notes. One **generic confirm overlay** serves Keep or Discard, saves pending, handover and key conflicts. Brightness, Saturation, Contrast and HDR nits are **designed here** (PROPOSED) because the Reference Project never built them | Used; Display and the confirm overlay are new, not ports |
| D-33 | **Gamepad crafting** is focus-based, no virtual cursor: a focused item plus X stages one unit, modifier plus X stages the stack, X on a staged item returns it; LB and RB switch pages; the modifier is the left trigger (PROPOSED buttons). Needs one sentence in B17 3.3 and one in Doc R02 3.3 | Used; the R02 owner approves |
| D-34 | **v3.1 correction.** The Reference Project's settings code and Blueprints are **kept as built**: `UAwakenGameUserSettings` is a line-by-line port of `ProjectGameUserSettings.cpp` (hard-coded setters, switch 0 to 20, DLSS, FSR, NIS and frame generation code and comments intact); the Graphics, Audio and Controls panels are the Reference Project's Blueprints wired as they were (Steps 13.15 to 13.21). Withdrawn from v3: `DT_SettingsOptions`, the data-driven upscaler and cvar tables, `FS_SettingsOptionRow` and its relatives, the C++ widget classes (`UOptionPanelBase`, `UOptionCycleRow`, `UOptionSliderRow`), index-based rows, `applyAllSettings`. Only Awaken-forced changes remain and are marked `AWAKEN` or "Awaken change" | Used (designer's word, 2026-11-07: "i dont want to reinvent the wheel") |
| D-35 | **GUIDE CHOICE.** `UAwakenGameUserSettings::SaveSettings` is overridden to raise `Settings.Changed` after every save, so the Reference Project's panels (which already call `SaveSettings` after each change) need no extra node; a slider being dragged raises it through `setValue(..., false)` | Accept, or name another path |
| D-36 | **GUIDE CHOICE.** The audio output device logic (four events of the Reference Project's game instance Blueprint) is ported to a game instance subsystem `UAudioOutputDeviceSubsystem` in the settings framework, with two additions: the player's stored device wins over "follow the system default", and `Settings.Changed` carries the choice. R09 3.12 lists five sliders only, so R09's owner may adopt the subsystem unchanged | Used; the R09 change report is needed |
| D-37 | **No description or preview column in any Options panel** (designer, 2026-12-08). The documentation hub's Section 3 (`W_OptionPanel`: scroll list, Reset, Back) is correct and wins over the Reference Project's description column. Removed: the column, its three widgets, `PreviewVisibility` and the Display "deferred preview" item | Decided |
| D-38 | **GUIDE CHOICE.** `W_OptionPanel` is a Common User Widget (Rule 49). Added to it: `ShowReset`, `CloseScreenTag`, `ResolveKey`, `GetFirstRow`; the Back button closes by tag, never by `closeTopScreen`; focus is answered by `W_Settings`, because only a `UCommonActivatableWidget` has `GetDesiredFocusTarget` | Accept |
| D-39 | **`Btn_Back` is a `WB_PrimaryButton`** (designer, 2026-12-08). `WB_BackPrompt` of the hub is not built; the word "Back" is enough. Escape and B work through the screen's Back handler | Decided |
| D-40 | **`W_OptionPanel` runtime test is deferred** until the Main Menu and the Settings screen are built (designer, 2026-12-08); the graphs were checked by review. The project's variable names are `ShowReset` and `Btn_reset` | Decided |
| D-41 | **`W_KeyBinding` has one Input Key Selector and a Boolean `IsGamePad`** (designer, 2026-12-10; the owner's one-selector decision of 2026-12-01 stays). The boolean (Instance Editable, Expose on Spawn, default false) picks the key the row shows (`gamepadKey` or `keyboardKey`), turns **Allow Gamepad Keys** on the selector on or off, and is passed to `tryRebind` as its `gamepad` argument. This settles the open mismatch with Step 13.9 (two keys per action): one row per action **per device**, not two cells in one row | Decided |
| D-42 | **GUIDE CHOICE.** `W_ControlCategory` is a plain Common User Widget filled by a function `Populate(CategoryName, Rows, IsGamepadRows)` that the panel calls after `Create Widget`; it has no exposed variables and **no owner reference** to the panel (the Reference Project's `Control Options` pin is dropped). A row reaches the subsystem and the text manager through their own getter nodes and redraws itself on `onRowsChanged`, so no event dispatcher on the row is needed, and a refusal goes to `LocalUIManager.showRefusal` | Accept |
| D-43 | **GUIDE CHOICE (PROPOSED).** `W_ControlOptions` shows **one device at a time**, chosen by `ShowGamepad`, through a `W_OptionCycle` row added to `SC_Scroll` at run time (a child panel cannot add widgets in the Designer). The alternative, building both sets of categories in one list, only changes the loop in `RefreshAll` (it runs twice) | Accept or change |
| D-44 | **The Reference Project's Controls Blueprint functions are not ported:** `SelectInptFromSlot`, `UpdateMapping`, `IsNewKeyValid`, `OnIMCRegistered` and the save-slot delete in `Reset`. The subsystem replaces them (Step 13.9); `ResetKeyProfileToDefault` with a tag is deprecated in 5.8 | Decided |
| D-45 | **GUIDE CHOICE (PROPOSED).** Category titles should be text keys (`UI.Settings.Controls.Category.*`, Appendix C) resolved by `resolveText` in `Populate`, not the raw `DisplayCategory`. Until then the title is the category name | Accept |
| D-46 | **OPEN POINTS of the Controls rows (2026-12-10).** (1) `findConflict` is not a `UFUNCTION` and there is no `swapKeys` or `KeyConflict` reason, so "Swap or cancel" (Step 13.9) is not buildable in Blueprint; the proposed C++ change is small. The simple `findConflict` also gives false conflicts for a key shared by two contexts that are never active together (Step 5.1 sets). (2) Part B of `W_ControlOptions` (D-43). (3) The assumption that `Set Selected Key` from code does not raise `OnKeySelected`. (4) Gamepad focus into the first row (`GetFirstRow`). (5) The order of rows from `getRows()` (a map). (6) Compile and run-time test | Open |
| D-47 | **The run-time test of `W_KeyBinding`, `W_ControlCategory` and `W_ControlOptions` is deferred** (designer, 2026-12-10) until the Input Mapping Contexts hold actions with keys (none do yet), so the Controls tab has nothing to list. The graphs were checked from pastes and screenshots. `ShowGamepad` is a plain Boolean of the panel (not Instance Editable, not Expose on Spawn). The list of what is not done is Step 13.20.4 | Decided |
| D-48 | **GUIDE CHOICE (PROPOSED).** The volume sliders are bound by a **map and two shared events**, as the old project did, not by one event per volume and not by extra dispatchers on `W_OptionSlider`. `W_OptionSlider` stays unchanged (the slider does not know which setting it serves). Price: one drag tick calls `setValue` for all five volumes and a commit saves five times; the values are unchanged, so it costs almost nothing. Fallback: ten small events. |
| D-49 | **FACT (read from the C++).** `UAwakenGameUserSettings::setOutputDeviceId` only stores the id and saves. It does **not** switch the device. The switch is `UAudioOutputDeviceSubsystem::swapOutputDevice(id)`. So the device handler calls both. At startup the subsystem restores the stored device, and for the stored id `""` it follows the system default (also when the system default changes later). |
| D-50 | **FACT.** `requestOutputDevices` is not a `UFUNCTION`, so the panel uses the engine node `Get Available Audio Output Devices` (as the old project did). `W_OptionCycle` takes its entries at creation only (13.18.2), so the row is created after the list arrives. |
| D-51 | **FACT.** No framework document dictates how a slider is tied to a volume: Doc R09 3.12 and Doc B17 3.13 only fix the five sliders, `Settings.Changed` and the boot-time application (Framework_v14, checked 2026-12-10). |
| D-52 | **DECISION.** The device list arrives through an asynchronous engine callback. To put the device row **above** the sliders, `OnDevicesObtained` adds the device row first and then calls `CreateVolumeRows`. Calling the five rows after `InitializeOutputDevices` in `InitializeOptions` would put them first, because the callback comes later. |
| D-53 | **DECISION.** `VolumeChanged` and `VolumeCommitted` are functions (a function can be the target of a Create Event delegate); the `Value` input is ignored and both read every slider through the map. `VolumeCommitted` must have `commit = true` on `setValue` (found unticked once, fixed). |
| D-54 | **FACT.** `Swap Audio Output Device` (engine) needs a completion delegate; the empty function `SwapDevice(SwapResult)` satisfies it. `setOutputDeviceId` only stores the id (D-49), so `ChangeOutputAudioDevice` calls both. |
| D-55 | **DESIGNER-CONFIRMED (2026-12-12: "what we have is enough for bloom").** The imported `DT_GraphicsOptions` gives **Bloom four choices** (0 to 3, `Level.Low` to `Level.Ultra`) instead of the 0 to 5 of Step 13.3. The presets store the tier number (0 to 3) in the Bloom column, so the Overall comparison works either way. The C++ clamps 0..5, so adding the keys 4 and 5 later needs no code. | Closed: four choices stay |
| D-56 | **FACT.** `ChangeOverallValues` and `OnOptionChanged` of `W_GraphicsOptions` are **functions**, bound with `Bind Event` + `Create Event`; a custom event cannot be created inside a function graph. The bind's Target must be the row (`NewRow`). | Information |
| D-57 | **DECISION.** `RowMatchTierValue` is a **Pure** function with no local variable and no Set node: `NOT(visible) OR (value == preset)`. `RefreshOverall` calls it 20 times into one AND, which needs a Pure function. Same result as the Branch of the plan. | Accept |
| D-58 | **The run-time test of `W_GraphicsOptions` is deferred to the end** (designer, 2026-12-12), together with the Options screen and the other panels. Nothing else of the graphics panel is open; the list is Step 13.16.2. | Information |
| D-59 | **FACT + GUIDE CHOICE (PROPOSED).** No C++ in the UI module listens to `Localization.CultureChanged` (searched in `TheAwaken.zip`, 2026-12-12), so the rebuild of screens that Step 6.1 and Step 13.15 promise does not exist. `W_LanguageOptions` therefore calls `closeScreen(UI.Screen.Options)` and then `openScreen(UI.Screen.Options)` after a successful `setCulture`. The same-frame reopen is untested (Step 13.22.2). Fallback: `W_Settings` listens to the message and rebuilds in place. | Accept, or ask for the in-place rebuild |
| D-60 | **DECISION.** The language names in the row are the plain `nativeName` strings of `DA_LocalizationSettings` (each language written in its own script, never translated). Only the row label is a key (`UI.Settings.Language.Label`). Every `nativeName` must be filled in and unique, because rows match by display text (Step 13.15 rule 2). | Accept |
| D-61 | **DECISION.** The Language row binds `OnOptionChanged` (index only); `OnOptionChangedWithType` is not used because `E_SettingsOption` has no Language entry. `OnLanguageChanged` is a **function** (same reason as D-56). | Accept |
| D-62 | **DECISION.** The starting index and the revert read the culture from the service (`getActiveCulture`, with `resolveEffectiveCulture` on the revert path), not from the saved `cultureName`, so a regional engine culture still selects a row of the list. | Accept |
| D-63 | **The run-time test of `W_LanguageOptions` is deferred to the end** (designer, 2026-12-12), together with the Options screen and the other panels. The list is Step 13.22.2. | Information |
| D-64 | **GUIDE CHOICE (PROPOSED), built.** The tab ids of `W_Settings` are the text keys themselves (`UI.Settings.Tab.Graphics` and so on), so `HandleTabCreation` sets `TextKey` from the id and the button resolves its own text; no mapping from id to key exists. Cost: the ids are long, and `SelectTabByID` takes the full key. | Accept |
| D-65 | **FACT + GUIDE CHOICE (PROPOSED), built.** `RegisterTab` of the Common Tab List does not put the button on screen; `W_TabList` overrides `HandleTabCreation` (`AddChild` into `HB_Tabs`, padding) and `HandleTabRemoval` (`RemoveChild`). `TextKey` is set **before** `AddChild`. | Accept |
| D-66 | **GUIDE CHOICE (PROPOSED), built.** `WB_TabButton` animates itself on Selected and Deselected, so `W_Settings` has no `SetActiveTab` loop and no cast to the button; `SelectTabByID` and `SetActiveWidgetIndex(0)` run once on the loop's Completed pin. The Reference Project's `W_StyledButton` and its `OnTabSelected` loop are not ported. | Accept |
| D-67 | **The run-time test of the Options screen shell is deferred to the end** (designer, 2026-12-12): the designer builds every widget first; the registry row, the open calls (Main Menu; v5: the tablet hosts the panels instead of a pause-menu call) and the text keys are added when testing starts. The list is Step 13.17.3, the open items are Step 13.17.4. | Information |
| D-68 | **DESIGNER-CONFIRMED (2026-12-12).** The look of the always-there HUD is the **V10 ring** (health and stamina in one ring, three rows for hunger, thirst and armor) in the **stealth style**: the S1 layout with the S5 colors. The concept images are art reference only (Step 7.7). | Closed |
| D-69 | **DESIGNER-CONFIRMED (2026-12-12).** The hunger, thirst and armor **icons are kept** (small, low contrast) so the player knows what each stat is. The icon-less dots version is not used. | Closed |
| D-70 | **DESIGNER-CONFIRMED (2026-12-12).** Purpose: immersion. At normal values the HUD is faint (about 50 percent), thin, desaturated and without glow, so it is not noticed unless the player looks at the bottom right corner. | Closed |
| D-71 | **GUIDE CHOICE (PROPOSED).** `elementPanel` is an **Overlay** of a fixed size and all element widgets use the same coordinate system (240 x 200 since v3.12; it was 340 x 200), because V10 draws health and stamina as one ring. Alternative: one widget draws the whole ring and the C++ keeps five data assets for the other parts. | Accept, or choose the alternative |
| D-72 | **GUIDE CHOICE (PROPOSED).** The two ring arcs are drawn by **one small material** (`M_UI_RadialArc`) and two instances, because UMG has no radial progress bar and the designer's rule allows a material when a UI effect cannot be done with textures. Fallback: segment images (Step 7.9). | Accept, or choose the fallback |
| D-73 | **SUPERSEDED by D-79 (v3.10).** v3.9 had hunger and thirst as 4 whole pips, `4 - tier` filled, no half pip. The designer wants the dots to follow the value one point at a time. | Closed |
| D-74 | **DESIGNER-DECIDED (2026-12-13).** Low health reaches the player through the **health arc color and the screen effects (Doc B04) together**. The warning state changes only the color and the opacity of the element (no icon, no flashing, no pulse). **Doc B17 3.4 ("only through screen effects") is to be changed to match.** The thresholds are data on `DA_HUDElement` (`warningFraction` 0.25 health, 0.20 stamina, 0.20 armor; `warningTier` 2 hunger and thirst). One small C++ change (Step 7.11). | Closed (the spec text follows) |
| D-75 | **FACT (checked in `TheAwaken.zip`, 2026-12-12).** The project's `refreshArmor` sends the armor `wearFraction` as the remaining durability of the whole stack over its maximum (1 = new; 1.0 when nothing breakable is worn). The warning rule and the armor bar use it as it is. | Information |
| D-76 | **GUIDE CHOICE (PROPOSED).** The opacity (0.50 normal, 0.65 warning) is set on **each element widget**, not on `elementPanel`, because a child cannot be more opaque than its parent. The numbers are starting values, tuned on a dark and on a bright scene (Checkpoint 7). A Settings slider for the HUD opacity is **not** part of B17 3.13 and is not added; it is a possible later change for the designer. | Accept |
| D-77 | **SUPERSEDED by D-86 (v3.12).** The ring numbers and the key `UI.HUD.NumbersFormat` are gone. | Closed |
| D-78 | **GUIDE CHOICE (PROPOSED).** The five element widgets, and the minimap (v3.13, designer 2026-12-14), share one Blueprint parent, `WBP_HUD_ElementBase`, which holds the opacity rule. | Accept |
| D-79 | **DESIGNER-CONFIRMED (2026-12-12): hunger and thirst follow the value one point at a time, not in steps of whole tiers (replaces D-73).** **v3.12:** the picture is a **small ring** (D-85), not four dots; the rule "one point at a time" stays. The dot material `M_UI_HUD_Dot` is no longer needed. **Doc B17 3.4 says "by tier" and is to be changed to match.** | Closed (the picture changed in D-85) |
| D-80 | **DESIGNER-CONFIRMED (2026-12-12, from the picture): the three icons sit on an arc around the right side of the ring, not in a straight column.** **GUIDE CHOICE (PROPOSED), the numbers:** the arc has radius 136 around the ring center, the icons are at -30, 0 and +30 degrees, the icons are 48 x 48 (v3.9: 44), and the dots and the armor bar start 14 after the icon's right edge (Step 7.7). **v3.12: the numbers changed with D-85** (the small rings sit on a circle of radius 118 at -32, 0 and +32 degrees); the idea of an arc stays. | Closed (see D-85) |
| D-81 | **DESIGNER-CONFIRMED (2026-12-12).** The HUD **reads the hunger and thirst meters on a timer** (`pollSurvival`, `survivalPollSeconds` = 0.5 in `DA_UIConfig`) and feeds only on a change, because the survival code announces only tier changes. Alternative: Doc B03 sends a message on every value change. | Closed (the timer). The designer may later ask Doc B03 for a message on every value change |
| D-82 | **SUPERSEDED by D-86 and D-87 (v3.12).** There is no health number; the health arc color follows the curve of D-87. | Closed |
| D-83 | **DESIGNER-CONFIRMED (2026-12-12).** The ring track, ticks and divider are white at **20 percent** instead of 8 percent, because at the element opacity of 50 percent the 8 percent would end at 4 percent and may vanish on a busy scene. The 20 percent is a starting value: tune it on a dark and on a bright scene (Checkpoint 7). | Closed |
| D-84 | **DESIGNER-CONFIRMED (2026-12-12).** In the warning state the hunger and thirst **rings (v3.12; dots before) keep their tier colors** (tier 0 `HUD_PipNormal`, tiers 1 and 2 `HUD_PipAmber`, tier 3 `HUD_PipRed`); they do **not** all turn red. The warning state changes only the opacity of the element (D-74) and the colors that the elements of Step 7.7 list for it. At tier 3 the ring is red, as in the S5 picture; the amber at tier 2 gives the player a second level of urgency before that. | Closed |
| D-85 | **DESIGNER-CONFIRMED (2026-12-13).** Hunger, thirst and external armor are **small full 360 degree rings** with the icon in the middle (replaces the dots and the armor bar). **GUIDE CHOICE (PROPOSED), the numbers:** a ring about 52 across (60 x 60 image, radius 26, line 3.5), centers on a circle of radius 118 around the big ring center at -32, 0 and +32 degrees; the arc starts at 12 o'clock and runs clockwise and shrinks from its end; one material instance `MI_UI_HUD_MeterRing` draws both the arc and the track. | Closed (numbers tuned in the editor) |
| D-86 | **DESIGNER-CONFIRMED (2026-12-13).** **No numbers on the HUD.** The health and stamina numbers and the divider are removed; every value is read from an arc. This retires D-77 (the key `UI.HUD.NumbersFormat`) and D-82. | Closed |
| D-87 | **DESIGNER-CONFIRMED (2026-12-13), the concept.** The health arc stays red and changes **gradually**: a light red at full health, the normal red by 40 percent and a brighter vivid red by 25 percent. **GUIDE CHOICE (PROPOSED), the numbers:** `HUD_HealthFull` `#B8706A`, `HUD_Health` `#9E4A45`, `HUD_HealthWarning` `#E2584C` (was `#C2574F`); blend starts at 75, fully red at 40, vivid at 25; the rule is the data asset `CC_HUD_HealthColor`. The colors are in the preview page; tune them in the editor. | Closed (values tuned in the editor) |
| D-88 | **DESIGNER-CONFIRMED (2026-12-13).** A **minimap** fills the inside of the big ring: always shown, **north fixed**, no zoom, no controls; it shows the ground around the player, the player and his friends; a friend out of range is pinned to the rim; it hides with the HUD. **This reverses "no minimap" in Doc B17 3.4 and 3.12 and in Appendix A items 2 and 9; the spec is to be changed.** **GUIDE CHOICE (PROPOSED), the details:** the arrow turns with the player's view, friends are hollow rings without names, teammates in co-op only, range 150 m (data). **v3.13: the data source is decided (D-92 to D-94).** | Closed |
| D-89 | **DESIGNER-CONFIRMED (2026-12-13).** The four ticks of the big ring sit at the **limits of the two arcs** (turns 0.625, 0.96, 0.08, 0.58), not at 12, 3, 6 and 9. | Closed |
| D-90 | **DESIGNER DECISION (2026-12-13), not designed here.** The map the player opens from the bag becomes the **full map**: pins, zoom in and out, and moving around. This supersedes "a very simple local map, no markers, no routes" of Doc B17 3.12 and Step 10.5. What a pin is, where it is saved and who sees it are **not decided**; this is a separate job. | Open (separate design) |
| D-91 | **GUIDE CHOICE (PROPOSED), found in v3.12.** The **Hide HUD** value exists in the settings class (`E_SettingsValue::HideHud`, Step 13.10) but **no Options panel had a row for it** (nor for the other comfort values: screen effect intensity, camera shake, head bob, field of view, press once, subtitles). A Hide HUD row is added to the **Display** panel (Step 13.19). **Open:** where the other comfort rows go (a Comfort group in Display, or another tab). | Approve the row; decide the others |
| D-92 | **DESIGNER-APPROVED (2026-12-14, "go with the recommendations").** The minimap **ground** comes from B21: `UDA_GroundTypeMap` and the water registry (`getGroundTypeAt`), with the new bulk call `sampleGroundTypes`. The default grid is **5 m cells, 800 x 800** (was 100 m, 40 x 40) and the map must be **baked again** (`Awaken.Ground.Bake`). The ground colors are stand-ins, data (`minimapGroundColors`). | Closed; the bake and the landscape physical materials are the designer's |
| D-93 | **DESIGNER-APPROVED (2026-12-14).** A friend who is far away has no pawn on a client, and a PlayerState has no position, so a new **`UPlayerMapPositionComponent`** on the PlayerState replicates one quantized vector per player (the host writes it at most twice a second, and only when the pawn moved 1 m). Map hint only: not saved, not read by gameplay. **Touches `AwakenPlayerState` (B19 class table): the class table document needs one line.** | Closed |
| D-94 | **GUIDE CHOICE (PROPOSED), v3.13.** The picture is a **64 x 64 runtime texture** with transparent corners, redrawn after 4 m of walking; the arrow and the friend rings update on a 0.1 s timer; the minimap logic is a helper object (`UHUDMinimapController`) started by `WBP_HUD_Minimap`, which stays a child of `WBP_HUD_ElementBase` (designer, 2026-12-14). All numbers are data. | Open for the designer to approve (the parent question is closed) |
| D-95 | **DECISION (designer, 2026-12-14).** The bag is a **3D backpack** that opens with a local animation when the inventory key is pressed: inventory on the left page, crafting on the right page, page tabs as a vertical column on the left. Replaces the flat bag frame of Steps 11.1 and 11.5. |
| D-96 | **DECISION (designer, 2026-12-14).** **No grid.** A slot is only a position and a size placed by hand on the page layout (`FS_InventorySlotDef`); slots can be far apart or very close. **An empty slot draws nothing** (the bag's own texture shows). Replaces "a slot is always drawn, also when empty, with no silhouette" (Doc R01 3.1a, Step 11.1). |
| D-97 | **DECISION (designer, 2026-12-14).** No number on or beside a pile and no flat picture of an item in a slot: **only 3D piles**, and the exact count shows on hover. Confirms Doc R01 3.1a; the AI concept image with corner numbers and flat icons is **not** the design. |
| D-98 | **DECISION (designer, 2026-12-14).** A staged item type the recipe does not use **no longer blocks a craft**; it is ignored, stays staged and is not consumed. The craft buttons have **two states, green and red**. The white state, `E_RecipeListState::ExtraItems`, `extraItems` and `Crafting.FailReason.ExtraIngredients` are removed (Doc R02 3.4, 3.7; Doc B22 test "Extra item refusal" becomes "Extra items do not block"). |
| D-99 | **DECISION (designer, 2026-12-14).** **No crafting animation for now** (too costly for two developers). Crafting is instant (`craftSeconds` 0, no `animationTag`), and the crafted item appears **at once**, as a new unit of its 3D pile, in its own slot in the bag. The crafting area never shows the result. The timer path stays in the code, unused. |
| D-100 | **DECISION (designer, 2026-12-14).** Because slots are free positions, the gamepad focus goes to the **nearest slot in the pressed direction**; the page layout may name a neighbour for a slot where that is wrong. |
| D-101 | **DECISION (designer, 2026-12-16).** **Tiers are separate definitions grouped by a family.** Each tier is its own definition with its own unlock tag; Doc B01 gets `familyId` and `tierNumber` on both definitions and a catalog function that lists a family. The UI word stays **Variants**. A higher tier is a fresh build. **Locked tiers are never shown**; the Variants row is hidden when one tier is unlocked | Used (Step 10.12) |
| D-102 | **PROPOSED (v5).** New `thumbnail` and `drawing` texture fields on both definitions (neither exists today; the in-game preview uses the blueprint's `previewMesh`) | Designer approves the field names |
| D-103 | **DECISION (designer, 2026-12-16).** The host can **reset the invite link** (new secret, old link stops, players inside stay). New function in Doc B20 | Used (Step 10.15); B20 owner adds `resetInviteLink()` |
| D-104 | **DECISION (designer, 2026-12-16).** The Invite tab keeps **both** the link and the **friends list with Invite buttons** (Steam and Epic). The friend list and the wrappers are new work in B20 (the transport's `sendInvite` already exists); the guide used friends only for Locked servers. Written in the amended B20, Step 20b | Used; B20 owner adds the invite calls |
| D-105 | **DECISION (designer, 2026-12-16).** **Server Friends** is one host-only widget (Players with Kick and Ban, Invite, Banned with Unban); it replaces `W_ServerInGame`. The Banned tab was added by the assistant so a ban is not a trap; Change Host is not in it | Used; see D-116 |
| D-106 | **OPEN.** Build button: the preview greys it out until every material is held (the assistant's guess). A blueprint site is filled after it is placed (`serverDepositToBlueprint`) | Build the button **enabled**; ask the designer |
| D-107 | **OPEN.** Does the tablet need an item or the bag? The old map needed the Map item (A98), the old build menu refused a Bagless player | Build with no check behind `canOpenTabletPage`; ask |
| D-108 | **DECISION (designer, v5, via the approved preview).** The Map page shows a north marker, the other players as rings and a Nearby list, and the player name card (for example Awaken 17) with `Location x, y`. Replaces the "no other players, no compass" wording of B17 3.12 | Used (Step 10.13); update the spec |
| D-109 | **GUIDE CHOICE (PROPOSED).** The tablet hosts its own confirm and saves-pending instances; a request for those overlays is routed to them while the tablet is open | Designer approves; check Step 13.7 |
| D-110 | **GUIDE CHOICE (PROPOSED).** The HUD hides while the tablet is up on any page (the old rule hid it in the pause menu only) | Designer approves |
| D-111 | **OPEN.** One `W_MapView` shared with the HUD minimap, or two widgets with one sampling function | Default: two widgets, one sampling function |
| D-112 | **OPEN.** B20 3.12: in single player the Exit Server entry returns to the Main Menu with a data label. The tablet preview shows Exit Server in co-op only, which leaves no way back to the Main Menu in single player | Ask; recommended: show it in single player as "Exit to Main Menu" |
| D-113 | **DECISION (designer, 2026-12-16).** Start Again is **removed**. A **Restart Checkpoint** was designed (keep the bag, lose the items gained since the last save, one-minute countdown, cancelled if downed or killed) and then **dropped** as too heavy | Not built |
| D-114 | **DECISION (designer, 2026-12-16).** Difficulty is chosen only when the server is created and is **not shown or changeable in game** | Used (Step 10.3) |
| D-115 | **OPEN.** `Btn_Back` of `W_OptionPanel` is `WB_BackPrompt` on the hub page but a `WB_PrimaryButton` in Step 13.17 | Ask which is in the editor |
| D-116 | **OPEN.** Change Host (`requestHostHandover`) is not in `W_ServerFriends` (the designer did not ask for it); the old server widget had it | Ask if it should return as a button |
| D-117 | **DECISION (designer, 2026-12-16).** **One `WB_IconButton`** with Style Tab, Action and Row replaces `WB_TabButtonVertical` and serves the three icon-button places. `WB_PrimaryButton` stays | Used (Step 10.16) |
| D-118 | **DECISION (designer, 2026-12-16).** The Settings pages have **two looks**: the tablet look inside the tablet, the menu look in the Main Menu, through a theme asset (`DA_UITheme`, Menu and Tablet) applied to shared widgets. **Open flags F-1 and F-2** stay open until the designer closes them in the block at the top | Used (Step 10.16); F-2 |
| D-119 | **(was D-68 in v3.8.1)** **DECISION (designer, 2026-12-13).** The six Main Menu widgets are built in this order: `W_SlotSelection`, `W_NewGameSetup`, `W_JoinAndHost`, `W_JoinFailed`, `W_ServerLobby`, and **`W_MainMenu` last**. |
| D-120 | **(was D-69 in v3.8.1)** **DECISION (designer, 2026-12-13).** The slot list shows **only slots that exist** (no "New, not saved" placeholder row) and **New Game is always enabled**: it creates a new slot. **Replaced** two rules in Step 12.2 ("New Game only on an empty slot", the `UI.SlotList.NeverSaved` row); the Step 12.2 bullet is rewritten in v3.8.1. Reason: `listSlotHeaders` returns only slot folders that exist on disk. The hub page is **not changed yet**; Doc B06 3.4 and S1-F06 may need an amendment. |
| D-121 | **(was D-70 in v3.8.1)** **DECISION (designer, 2026-12-13).** The delete question is **generic** ("Do you want to delete this slot?") through the existing `W_Confirm`, **without the slot name**. **Replaced** "a confirmation that names the slot" (Step 12.2 rewritten). No C++ change (`FS_UIShowConfirmMessage` has no argument field). |
| D-122 | **(was D-71 in v3.8.1)** **GUIDE CHOICE (PROPOSED).** The name of a new slot is the first free "Slot N" (`GetNextFreeSlotName`), also its folder name. Needs the designer's word (slot names, a limit on the number of slots). |
| D-123 | **(was D-72 in v3.8.1)** **FACT (read from the C++, 2026-12-13).** `SaveSubsystem::listSlotHeaders` lists only existing slot folders; `S_SaveSlotHeader` has `slotName`, `hasFiles`, `unreadableReason`, `savedAtUtc`, `schemaVersion`, `dayCount`, `seasonTag`, `difficultyTag`. `GameFlowSubsystem` has `selectSaveSlot`, `continueGame`, `startNewGame`, `deleteSlot`; it has **no** call that lists slots. |
| D-124 | **(was D-73 in v3.8.1)** **GUIDE CHOICE (PROPOSED), built.** `ResolveKey` is copied into `WB_SlotRow` (a function is not inherited) and made **Pure**. When the lobby and join rows need it too, move it into one shared function library and delete the copies. **Not done.** |
| D-125 | **(was D-74 in v3.8.1)** **GUIDE CHOICE (PROPOSED), partly built.** The difficulty label key is the **tag name** (`Difficulty.Normal`...), resolved by `ResolveKey`. The last-played text is the date from `ToText(savedAtUtc)` in **UTC**; local time and "12 min ago" need a small C++ helper. **The text keys are NOT added to `ST_UI` yet.** |
| D-126 | **(was D-75 in v3.8.1)** **Designer decision (2026-12-15).** The player limit is fixed at 8 and is not chosen on the New Game screen (`Opt_PlayerLimit` removed). The New Game screen's logic is C++ in `UNewGameSetupWidget` (child of `UScreenBaseWidget`); the Blueprint only feeds values. Co-op choices travel to the lobby through a pending-settings field on `GameFlowSubsystem` (GUIDE CHOICE) | Accept |
| D-127 | **(was D-76 in v3.8.1)** **Designer decision (2026-12-15).** The row texts of `W_NewGameSetup` are set in Details with String Table entries (option (c)), not by a `SetOptions` function; **deferred until all six widgets are built**. The four Peaceful meters are **`W_OptionToggle` rows** (checkbox switch; `GetIsChecked` gives the bool), not `W_OptionCycle` rows; `startFromSetup` keeps its bool parameters. **GUIDE CHOICE (PROPOSED):** names `Opt_Hunger / Opt_Thirst / Opt_Tiredness / Opt_Illness` | Accept or change |
| D-128 | **(was D-77 in v3.8.1)** **Designer decision (2026-12-16).** `W_JoinAndHost` logic is C++ (`UJoinAndHostWidget`, `UServerRowWidget`); the button clicks are small Blueprint events that call it (designer: small Blueprint is fine, C++ only where it pays off); password prompt is the inline overlay; row click selects, Join button joins; the guest stays on the screen while joining, its destination is decided in the `W_ServerLobby` step. The loading cover is not used here (called by `SessionSubsystem`) | Accept or change |
| D-129 | **(was D-78 in v3.8.1)** **GUIDE CHOICE (PROPOSED, 2026-12-16).** The join-failed reason is kept by `ULocalUIManager` (`lastJoinFailReason`) and read by `UJoinFailedWidget`, which shows it through `DT_ReasonText`. No widget binding; Blueprint sets `Txt_Reason` | Accept or change |
| D-130 | **(was D-79 in v3.8.1)** **GUIDE CHOICE (PROPOSED, 2026-12-17).** `W_ServerLobby` is one screen for host and guest; its logic is C++ (`UServerLobbyWidget`, `UPlayerRowWidget`); the player list is read by polling twice a second because the lobby raises no join or leave message; Back ends the room; `UJoinAndHostWidget` opens the lobby for a waiting guest | Accept or change |
| D-131 | **DECISION (designer, 2026-12-17).** The main menu's `Btn_NewGame` opens `UI.Screen.NewGameSetup` **directly**, not the slot screen. Load Game (`Btn_Continue`) still opens `UI.Screen.SlotSelection`. This closes the open question in the `W_MainMenu` notes (Step 12.2). Source: the designer's reply to the Main Menu agent. **NOT DECIDED yet (the designer must say):** (a) where the new slot name is chosen now. The slot screen's New Game does `GetNextFreeSlotName`, then `GameFlowSubsystem.selectSaveSlot(SlotName)`, then `openScreen(UI.Screen.NewGameSetup)` (Step 12.2.2.1, D-122); without the slot screen those two calls must run somewhere before `NewGameSetup` opens (in the `W_MainMenu` handler, or inside `NewGameSetup`). (b) whether `W_SlotSelection` keeps its own `Btn_NewGame`. **Not changed:** the AS BUILT `Btn_NewGame` handler of `W_MainMenu` (tag `UI.Screen.SlotSelection`) is still as built and is to change. **Correction 2026-12-17 (agent):** an earlier version of this row said no C++ is affected. That was too strong. Verified in the source: `UNewGameSetupWidget::startFromSetup` calls `startNewGame(getSelectedSlotName(), settings)` for an offline game, and `USessionSubsystem::startServer` reads `getSelectedSlotName()` in the lobby for co-op, so a slot must be selected before the Start button of `NewGameSetup`. `startNewGame` refuses a slot that already has files (`SlotNotEmpty`), so a stale or empty selected name makes the start fail; it does not overwrite. There is no C++ next-free-slot helper (`GetNextFreeSlotName` is Blueprint-only). **Options for (a):** (1) copy `GetNextFreeSlotName` and `selectSaveSlot` into the `W_MainMenu` `Btn_NewGame` handler (Blueprint only, no C++); (2) choose the name in C++ at the start of `startFromSetup`, which edits `NewGameSetupWidget`, adds a small C++ helper and works whichever screen opened `NewGameSetup`; (3) move `GetNextFreeSlotName` into C++ and call it from Blueprint (the Step 12.2 note offers this). Designer's leaning so far: in the C++, "in the code" (option 2 or 3); **not final**. **DECIDED 2026-12-17 (designer): (a) = option 2.** The slot name is chosen in C++ at the start of `UNewGameSetupWidget::startFromSetup` (the first free "Slot N" from `FSaveSlotStore::listSlotNames`, then `selectSaveSlot`), whichever screen opened `NewGameSetup`; no Blueprint change on `W_NewGameSetup`. Code written 2026-12-17: `NewGameSetupWidget.h/.cpp` (new static `findFreeSlotName`) and test `Awaken.UI.NewGameSlotName`; **not compiled** by the agent. **(b) DECIDED 2026-12-17 (designer): remove the New Game button from `W_SlotSelection`**; the slot screen only loads. Its Blueprint `GetNextFreeSlotName` is then no longer used (the C++ `findFreeSlotName` replaces it). **`W_MainMenu`'s `Btn_NewGame` handler must change from `UI.Screen.SlotSelection` to `UI.Screen.NewGameSetup`. Both Blueprint changes are NOT DONE.** Watch: with no slot on disk the load screen shows an empty list (Load Game is only enabled when a slot exists). | Accept or change |

---

## Appendix E — Reference Project review

**E.1 Supply status** (the agent fills this in at Step 0.1 and again at Step 13)

| Item | Asked on | Supplied? | Notes |
|---|---|---|---|
| R1 Settings assets (Graphics, Audio, Display, Controls) | 2026-11-07 | **Mostly.** Blueprint dumps of Graphics (all functions), Audio (event graph, `InitializeOptions`), Controls (event graph, Reset), the Options shell and the game instance's save and audio-device graphs; Graphics Options design notes Parts 1 to 8, the code fixes, the loading bar fixes and the Display Options notes | Not supplied: `DT_GraphicsOptions` rows as CSV (defaults unverified), `DT_SoundConfig`, `W_OptionPanel`, `W_Slider`, `W_Category`, `W_OptionCycle` as a dump (its design notes, Part 7, were used), the volume slider functions and the output-device list callback of `W_AudioOptions`, `BPFL_InputLibrary`, the `W_LoadingBar` graphs (the fix notes were used) |
| R2 C++ source (settings class, UI helpers, `Build.cs`, `.uproject`) | 2026-11-07 | **Mostly.** The complete `ProjectGameUserSettings.h/.cpp` (ported in Steps 13.4 and 13.5), `Build.cs`, the audio, localization, UI manager and loading preloader sources, and the documentation | Not supplied: the `.uproject`, `DefaultEngine.ini`, any confirm dialog class (none exists) |
| R3 Engine version, plugin list, build notes | 2026-11-07 | **Partly.** The code fixes and the build notes in the documentation | Plugin list not supplied (Step 1.1 asks for it) |

**E.2 Reference points in this guide** (read the Reference Project here first)

| Step | What to look for |
|---|---|
| 1.1, 1.2 | Plugin and module names; `Build.cs` dependencies |
| 1.3 | Common Input Settings, Back and Click actions |
| 3.1, 3.2 | A layered layout and push functions |
| 3.3, 5.5 | Activatable base with Back and an input config |
| 5.2 | Adding and removing mapping contexts; Common UI input mode |
| 9.7, 13.7 | A generic confirm/discard dialog (**designed there, never built**; nothing to port) |
| 11.6 | 3D previews in widgets |
| 13.3 to 13.5, 13.15 to 13.18, 13.21 | Built and compiled there: option panels, rows, data tables, the settings class, presets, upscalers, benchmark, the loading cover flow |
| 13.6, 13.7 | Display options and the confirm-or-discard flow (designed there, **never built**; the monitor select code was never tested) |
| 13.8, 13.9 | Audio panel, output device swap, and the Controls panel (Blueprints only) |

**E.3 Review table** (one row per finding)

| # | Area | Reference Project has | This guide / B17 has | Better? | Conflict with B17? | Recommendation |
|---|---|---|---|---|---|---|
| 1 | Graphics settings class: CVar setters, canonical 0 to 4 upscaling quality remapped per upscaler | Built and compiled | Nothing (B17 3.13 builds it outside) | Reference | No | **Ported line by line** (13.4, 13.5), nothing moved to data (D-34) |
| 2 | Upscalers: TSR, FSR, DLSS, frame generation, NIS sharpening | Built | Nothing | Reference | No | Ported, all at launch (D-24 list, Appendix A 17) |
| 3 | Preset table (tier by DLSS variant, 8 rows, values checked row by row) and first-launch benchmark with retry and fallback | Built | Nothing | Reference | No | Ported (13.3, 13.5, 13.21); benchmark duration never measured, so it is a measured task (Step 14.4). **Correction:** v3 called the preset values placeholders; they are the checked values |
| 4 | Overall row detection (compare rows to the preset, Custom = index 4) | Built, works | Nothing | Reference | No | Ported; hidden rows skipped |
| 5 | Row selection matched by display text | Built, works | v3 proposed index-based rows | Reference (built, checked) | No | **Kept** (13.15; the texts of one row must be unique). v3's index-based rows are withdrawn |
| 6 | Row counts and cvar values hard-coded, "first 17 rows are fixed" | Built | v3 proposed data columns | Reference (built, checked) | No | **Kept** (13.3, 13.16); new options go below the Upscaling group. v3's data columns are withdrawn |
| 7 | Display Options (mode, resolution, monitor, HDR, grade) | **Designed, never built** | Nothing | n/a | No | New PROPOSED design (13.6) |
| 8 | Confirm-or-discard dialog | **Designed, never built** | B16 "existing Common UI confirmation widget" | n/a | No | Built once (13.7) |
| 9 | Monitor select via `r.SetRes.MonitorIndex` | Code written, **never tested** | Nothing | n/a | No | UNVERIFIED; test on two monitors (13.6) |
| 10 | Audio volumes in a game-instance SaveGame | Built | R09: volumes in the local settings file | This guide | **Yes** (a save file) | Moved into the settings class (D-27) |
| 11 | Sound mix applied from the widgets | Built | R09 applies volumes | This guide | **Yes** (presentation must listen) | R09 applies on `Settings.Changed` (D-28) |
| 12 | Audio output device list and swap (four game-instance events) | Built (Blueprints) | R09 3.12: five sliders only | Reference | SPEC GAP | Ported to `UAudioOutputDeviceSubsystem` (13.8, D-36); request to the R09 owner |
| 13 | Controls panel on Enhanced Input user settings | Blueprints only | B17 3.3 "all rebindable" | Reference (the approach) | **Yes** (Pause becomes fixed) | Flow written down (13.20); enumeration and rebind in a subsystem (13.9, D-25, D-30) |
| 14 | First-launch benchmark started from the loading bar widget | Built | B16 cover | Reference | No | Triggered from the Loading layer (13.13, D-31) |
| 15 | Account tab | Built | Not in B17 | n/a | No | Dropped (designer) |
| 16 | Test list (Part 8) mostly unticked | Partly done | B22 tests | n/a | No | Tests 10 to 15 and the measured benchmark task (Step 14.4) |

**E.4 Change reports.** Every proposed change to this guide or to Doc B17 is a separate `.md` change report with the old and the new text, marked PROPOSED, approved by the designer **before** anything is edited. Written so far: (1) `UI_HUD_Settings_Guide_v1_to_v2_ChangeReport.md` (the reviewer's 18 changes, all accepted); (2) `UI_HUD_Settings_Guide_v2_to_v3_ChangeReport.md` (with a section listing the changes other documents' owners must approve: B17 3.3 and 3.13, R02 3.3, R09 3.12, B04, R10, B16, B21 and the Tag Registry); (3) `UI_HUD_Settings_Guide_v3_to_v3.1_ChangeReport.md` (this version: the Reference Project's code and Blueprints kept, old and new text of every change).

**E.5 Port checklist** for anything taken from the Reference Project: Doc02 section 20 names; no `b` prefixes; messages through the Gameplay Message Subsystem; text as keys; tuning in data; **no mention of the Reference Project in any file, comment, tag, asset or log line**.

---

---

## Appendix F — Engine API to confirm, files and checklist

### F.1 Verified Engine API (fill during the build)

Each line is something this guide wrote from memory of Unreal 5.x. **Confirm against the 5.8 headers (or the Reference Project's working code) at the step shown; record the result.**

| Step | Call or name | Confirmed? | Real name or note |
|---|---|---|---|
| 1.2 | Module `GameplayMessageRuntime`; header `GameFramework/GameplayMessageSubsystem.h`; `RegisterListener(Channel, this, &Member)`; `FGameplayMessageListenerHandle::Unregister` | | |
| 1.3 | Common Input Settings: Input Data, Enhanced Input support | | |
| 3.2 | `UCommonActivatableWidgetStack::AddWidget`, `RemoveWidget`, `GetActiveWidget`; `ActivateWidget` / `DeactivateWidget` on a widget outside a stack | | |
| 3.3 | `GetDesiredInputConfig`, `FUIInputConfig` constructor, `ECommonInputMode`, `EMouseCaptureMode` | | |
| 3.5 | `UUserWidget::AddToPlayerScreen`; `ULocalPlayer::GetSubsystem`; `UGameInstance::GetSubsystem` | | |
| 5.4 | `UEnhancedInputLocalPlayerSubsystem::AddMappingContext` / `RemoveMappingContext` | | |
| 5.5 | `bIsBackHandler`; `NativeOnHandleBackAction`; `FBindUIActionArgs` with an Enhanced Input action; `RegisterUIActionBinding`; `FUIActionBindingHandle::Unregister`; headers `Input/UIActionBindingHandle.h` and `Input/CommonUIInputTypes.h` | | |
| 5.6 | `UGameplayStatics::SetGamePaused`; `NM_Standalone` | | |
| 6.3 | `UGameInstance::GetTimerManager`; `FPlatformTime::Seconds` | | |
| 7.2 | `UAssetManager::GetPrimaryAssetIdList`, `GetPrimaryAssetPath`; `FSoftObjectPath::TryLoad` | | |
| 8.1 | `FKey::GetDisplayName`; `UGameplayStatics::ProjectWorldToScreen` | | |
| 11.2 | `AVolume::EncompassesPoint`; `UGameplayStatics::GetAllActorsOfClass` | | |
| 2.3 | `UE_DECLARE_GAMEPLAY_TAG_EXTERN` / `UE_DEFINE_GAMEPLAY_TAG`; a native tag used where an `FGameplayTag` is expected | | |
| 7.14 | `UTexture2D::CreateTransient(w, h, PF_B8G8R8A8)`; `GetPlatformData()->Mips[0].BulkData.Lock / Unlock`; `UpdateResource`; `UImage::SetBrushResourceObject`, `SetBrushFromSoftTexture`, `SetRenderTransformAngle`; `UCanvasPanelSlot::SetAlignment`, `SetPosition`, `SetSize`, `SetAutoSize`; `FGeometry::GetLocalSize` (returns a float vector in 5.x, the code reads `.X`) | | |
| 7.14 | `FVector_NetQuantize10` as a replicated component property; `DOREPLIFETIME`; `UActorComponent::SetIsReplicatedByDefault`; `FVector::DistSquared2D`; `FVector::RotateAngleAxis` | | |
| 2.6 | `UDeveloperSettings::GetCategoryName` | | |
| 14.2 | `FAutoConsoleCommandWithWorldAndArgs`, `FConsoleCommandWithWorldAndArgsDelegate` | | |
| 5.8 | `UCommonInputSubsystem::GetCurrentInputType` and its input-method-changed delegate; `UCommonActivatableWidget::GetDesiredFocusTarget`; the Common UI action widget and controller data | | |
| 13.5 | **Which call makes a changed quality level take effect** (`ApplyNonResolutionSettings()` or `ApplySettings(false)`); the Reference Project's graphs call neither (test in Step 13.5; the C++ `applyPreset` calls the first) | | |
| 13.5 | `UDLSSLibrary::IsDLSSSupported`; `UStreamlineLibraryDLSSG::IsDLSSGSupported`; headers `DLSSLibrary.h`, `StreamlineLibraryDLSSG.h`; console variables `r.NGX.DLSS.Quality`, `r.Streamline.DLSSG.Enable`, `r.NIS.Enable`, `r.NIS.Sharpness`, `r.NIS.Upscaling`, `r.FidelityFX.FSR.QualityMode`, `r.ScreenPercentage` | | |
| 13.5 | `UGameUserSettings` setters used (`SetShadowQuality` and the other seven, `SetOverallScalabilityLevel`, `GetOverallScalabilityLevel`, `RunHardwareBenchmark`, `GetLastCPUBenchmarkResult`, `GetLastGPUBenchmarkResult`); `IsGlobalIlluminationAllowed` and its world argument | | |
| 13.6 | `ConfirmVideoMode`, `RevertVideoMode`, `SetFullscreenMode`, `SetScreenResolution`, `ApplyResolutionSettings`, `GetSupportedFullscreenResolutions`, `FDisplayMetrics::RebuildDisplayMetrics` | | |
| 13.6 | **Monitor select:** `r.SetRes.MonitorIndex` (untested; fallback `SWindow::MoveWindowTo`) and the last-confirmed monitor getters | | |
| 13.6 | HDR: `SupportsHDRDisplayOutput`, `EnableHDRDisplayOutput`, `IsHDREnabled`, the nits getter | | |
| 13.9 | Enhanced Input user settings: "Enable User Settings", `UEnhancedInputLocalPlayerSubsystem::GetUserSettings`, `RegisterInputMappingContext`, `MapPlayerKey` and `FMapPlayerKeyArgs`, `GetCurrentKeyProfile`, `GetPlayerMappingRows`, `ResetKeyProfileToDefault`, the player-mappable key settings on an action and on a mapping, how key slots are assigned, `FKey::IsGamepadKey` | | |
| 13.5 | `UGameUserSettings::IsHDREnabled` and the HDR nits getter name; `UKismetSystemLibrary::GetSupportedFullscreenResolutions`; `GetDisplayIndex`; the "last confirmed" display getters | | |
| 13.8 | Audio mixer: `UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices`, `SwapAudioOutputDevice`; delegate and struct names (`FOnAudioOutputDevicesObtained`, `FAudioOutputDeviceInfo`, `FOnCompletedDeviceSwap`, `FSwapAudioOutputResult`, `ESwapAudioOutputDeviceResultState`); `UAudioDeviceNotificationSubsystem::DefaultRenderDeviceChanged` and its delegate signature | | |
| 13.6 | `APostProcessVolume` blendables (`AddBlendable`), "After Tonemapping" blendable location | | |
| 13.15 | Common UI `CommonTabListWidgetBase` and `CommonAnimatedSwitcher` (the Reference Project's shell); `ComboBoxString` `SetSelectedIndex` reports `Direct` (the rule behind `UpdateSelection`) | | |
| 13.20 | `UInputKeySelector`: the **Set Allow Gamepad Keys** node, the **Selected Key** setter (`Set Selected Key`), the event **On Key Selected (SelectedKey: InputChord)**, the **Escape Keys** list | **Partly:** `Set Allow Gamepad Keys` is confirmed in the 5.8 editor (2026-12-10) | **Not confirmed:** that `Set Selected Key` from a graph does **not** raise `On Key Selected` (W_KeyBinding rule 1, D-46) |
| 13.20 | Blueprint nodes **Get ControlsSettingsSubsystem** and **Get LocalUIManager** (Local Player Subsystem getters with no input pin); the struct shown as `S Controls Row` | **Confirmed** in the 5.8 editor (2026-12-10) | A subsystem is not offered as a variable type; use the getter node |
| 13.20 | `Create Widget` on `W_KeyBinding` shows the pins `Row Data` and `Is Game Pad` | **Confirmed** from the `Populate` graph (2026-12-10) | Needs Instance Editable **and** Expose on Spawn |
| 13.20 | `UControlsSettingsSubsystem::onRowsChanged` bind and unbind from a widget; `getRows`, `tryRebind`, `resetAll` as Blueprint calls | **Confirmed** as nodes in the editor (2026-12-10); not run | |

### F.2 Files To Create (Doc02 20.3 layout, full paths)

```
Source/TheAwaken/Public/UIFramework/
    00Enums/E_UIFramework.h              E_UILayer, E_UIInputMode, E_HUDVisibilityRule, E_UINoticeKind
    01Structs/S_UIFramework.h            FS_UIScreenEntry, FS_UIOpenScreenMessage, FS_UICloseScreenMessage,
                                         FS_UIShowRefusalMessage, FS_SettingsChangedMessage, FS_UINoticeRequest,
                                         FS_UIModeContexts
    02Tags/T_UIFramework.h
    03Interfaces/                        (none, reserved)
    04Delegates/D_UIFramework.h          FD_UITopScreenChanged, FD_UIInputModeChanged, FD_UINoticeShown, FD_UINoticeCleared
    AwakenUILog.h
    LocalUIManager.h
    GameLayoutWidget.h
    ScreenBaseWidget.h
    HUDRootWidget.h
    HUDElementWidget.h
    DA_UIScreenRegistry.h
    DA_HUDElement.h
    DA_UIConfig.h
    AwakenUISettings.h
    BagOpenCheck.h
    BagBlockVolume.h
    BagAllowVolume.h
    ConfirmOverlayWidget.h               (v3, Step 13.7)
Source/TheAwaken/Private/UIFramework/
    02Tags/T_UIFramework.cpp
    AwakenUILog.cpp
    LocalUIManager.cpp
    GameLayoutWidget.cpp
    ScreenBaseWidget.cpp
    HUDRootWidget.cpp
    HUDElementWidget.cpp
    AwakenUISettings.cpp
    BagOpenCheck.cpp
    BagBlockVolume.cpp
    BagAllowVolume.cpp
    UIDebugCommands.cpp                  (non-shipping only)
    Tests/UITests.cpp                    (Automation specs, Step 14.4)
    ConfirmOverlayWidget.cpp             (v3, Step 13.7)
Source/TheAwaken/Public/SettingsFramework/     (Step 13.3; v3, new framework folder, D-26)
    00Enums/E_SettingsFramework.h
    01Structs/S_SettingsFramework.h      FS_GraphicsOptionRow, FS_GraphicsPresetRow,
                                         FS_SettingsValueRange, FS_PendingRiskyChange,
                                         FS_UIShowConfirmMessage, FS_UIConfirmAnsweredMessage, FS_ControlsRow
    02Tags/T_SettingsFramework.h         T_Reason_Settings_KeyReserved
    04Delegates/D_SettingsFramework.h
    AwakenGameUserSettings.h
    DA_SettingsConfig.h
    AudioOutputDeviceSubsystem.h
    ControlsSettingsSubsystem.h
    DisplayGradeSubsystem.h
Source/TheAwaken/Private/SettingsFramework/
    02Tags/T_SettingsFramework.cpp
    AwakenGameUserSettings.cpp
    AudioOutputDeviceSubsystem.cpp
    ControlsSettingsSubsystem.cpp
    DisplayGradeSubsystem.cpp
    Tests/SettingsTests.cpp
Content/UI/...                           (Step 1.4)
Content/UI/HUD/Textures/                 T_UI_HUD_RingTrack, T_UI_HUD_IconHunger, T_UI_HUD_IconThirst, T_UI_HUD_IconArmor, T_UI_HUD_PlayerArrow, T_UI_HUD_FriendRing (Step 7.8; v3.12: the divider and the armor bar images are no longer used)
Content/UI/HUD/Materials/                M_UI_RadialArc, MI_UI_HUD_ArcHealth, MI_UI_HUD_ArcStamina, MI_UI_HUD_MeterRing, MI_UI_HUD_MapBorder (Step 7.9; v3.12: M_UI_HUD_Dot and MI_UI_HUD_Dot are no longer used)
Content/UI/HUD/Data/                     CC_HUD_HealthColor (Curve Linear Color, Step 7.7, D-87)
                                         DA_HUDElement_Minimap (Step 7.14)
Content/UI/HUD/                          WBP_HUDRoot, WBP_HUD_ElementBase, WBP_HUD_Health, WBP_HUD_Stamina, WBP_HUD_Hunger, WBP_HUD_Thirst, WBP_HUD_ExternalArmor (Steps 7.10 and 7.12)
Content/Settings/...                     DT_GraphicsOptions, DT_GraphicsPresets, DA_SettingsConfig, the display grade material; the Blueprint panels W_Settings, W_OptionPanel, W_OptionCycle, W_Slider, W_GraphicsOptions, W_DisplayOptions, W_AudioOptions, W_LanguageOptions, W_ControlOptions (Steps 13.15 to 13.22); `Content/UI/00OptionROws/`: W_KeyBinding, W_ControlCategory (Step 13.20); `Content/UI/00BUttons/`: WB_TabButton, W_TabList (Step 13.17.1)
```

Plus: the game instance `Init` change (Step 13.5), the Game User Settings Class setting (Step 13.4), the Player Controller changes (Steps 3.6 and 5.5), the `Build.cs` change (Step 1.2), the Asset Manager scan entries (Step 2.7), `DA_UIConfig`, `DA_UIScreenRegistry`, five `DA_HUDElement_*` assets and the Blueprint widgets of Phases 7 to 12.

### F.3 Doc02 20.7 checklist (run before handing the guide's code back)

- [ ] No PascalCase variable or function declared by the project; no `b` prefix on any boolean (`isReady`-style names only).
- [ ] Every enum is `E_`, struct `FS_`, delegate `FD_`, tag variable `T_`; enum values PascalCase; tag strings unchanged.
- [ ] `Files To Create` shows the `00Enums` to `04Delegates` layout, one file per category.
- [ ] Every block follows 20.4: `){` on the same line, `}` alone on its line, `}else{` joined, braces always present, 4-space indent. Turn format-on-save off (20.6).
- [ ] Names Unreal forces are listed as exceptions (20.5): `Initialize`, `Deinitialize`, `BeginPlay`, `SetupInputComponent`, `NativeOnActivated`, `NativeOnDeactivated`, `NativeOnHandleBackAction`, `GetDesiredInputConfig`, `GetPrimaryAssetId`, `GetCategoryName`, `bIsBackHandler`, and every engine call and macro used above.
- [ ] No file, comment, tag, asset, log line or change report mentions the Reference Project by name.
- [ ] The settings framework follows the same layout and names (`SettingsFramework`, Step 13.3); engine settings names used there (`SetShadowQuality`, `ApplyResolutionSettings`, `ConfirmVideoMode` and the rest) are listed as exceptions (20.5).
- [ ] No parameter or variable carries an `in` or `out` prefix (20.1), and no struct, enum or delegate is declared outside its category file (20.3).
- [ ] Every `UE_LOG` line names the machine role (`[Host]`, `[Client]`, `[Offline]`) and every refusal line prints its reason tag (Doc B22 3.6).

---

## Appendix G — v5 cross-document changes and the hub pack (new)

**Spec and guides that must change because of the field tablet** (an agent must not edit another document's text; list these for the owners):

| Document | Change |
|---|---|
| B17 spec 3.5 | Pause entries: Continue, Options, Server Friends, Exit Server, Exit Game; the pause menu is the Settings page of the tablet |
| B17 spec 3.12 | The map is a tablet page; north marker, other players as rings, Nearby list (D-108) |
| B17 spec 3.15 and Index A110 | Start Again removed |
| B17 spec 3.10 | The build menu is the Blueprints page; Variants row of unlocked tiers |
| B01 | `familyId`, `tierNumber`, `thumbnail`, `drawing`, family listing function (D-101, D-102) |
| B13 | The in-game `RequestChangeDifficulty` is no longer used by the UI |
| B20 | `resetInviteLink()`, friend invites (Steam and Epic), the single-player exit entry (D-103, D-104, D-112) |
| B06 | The planned Start Again path is dropped |
| R10 | New text keys and the reason `Reason.UI.TabletPageBlocked` |
| B22 | Test 9 replaced (TabletPages, TabletVariants) |

**The hub pack for this version is `empty_project_LEAN_Field.zip`.** Added: group **Field Tablet** (`W_Tablet`, `W_TabletBlueprints`, `W_TabletMap`, `W_TabletSettings`, `W_BlueprintDetail`, `W_BlueprintMaterials`, `WB_MaterialRow`, `WB_BlueprintEntry`, `WB_VariantButton`, `W_TabListVertical`, `W_MapView`, `WB_InfoRow`, `WB_TabletStatus`, `BP_TabletRig`), `WB_IconButton` (Core Components) and `W_ServerFriends` (In-Game Screens). Edited: `W_PlayerRow` (**F-1**). Deleted: `W_Pause`, `W_Map`, `W_BuildMenu`, `W_KnownBlueprints`, `W_Difficulty`, `W_ServerInGame`, `WB_BlueprintRow`, `WB_BuildPiece`. Not changed: every built widget (**F-2** is about the theme change planned for them).
