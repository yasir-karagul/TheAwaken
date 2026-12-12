# Fix pass: changes to make in the editor

Date: 2026-12-11. Branch `yasir`, not committed.

This file lists only the work done **in the Unreal Editor** (assets, maps, data tables, Blueprints, collision profiles, project settings that need an asset). Code and config text changes are in `FIXPASS_FRAMEWORKS_CHANGED.md`.

The code is written so that a missing asset does not crash anything: it logs and uses a default. The game will still not look or play right until these steps are done.

Each item gives the decision or finding it comes from (D = `DECISIONS.md`, K/SIM/OPT = `PROBLEMS_AND_ACTIONS.md`, `Findings_and_Fixes.md`, `OptReports/FIX_PLAN.md`).

---

## 1. Maps (SIM-FLOW-002, OPT-ENG-003)

The config already points at these maps, but the maps do not exist yet.

| Do | Where |
|---|---|
| Create the level `MainMenu` | `/Game/04Maps/MainMenu` |
| Create the level `GameLevel` | `/Game/04Maps/GameLevel` |

Already set in config (no editor work):
- `GameDefaultMap` = MainMenu (`DefaultEngine.ini`).
- `mainMenuLevel` and `gameLevel` in `[/Script/TheAwaken.AwakenGameFlowSettings]` (`DefaultGame.ini`).
- Both maps are in `MapsToCook`.

Check: open **Project Settings → Awaken Game Flow** and see that both fields show the maps once they exist.

## 2. Difficulty profiles (SIM-DIFF-001)

Create four `DifficultyProfile` data assets in `/Game/Awaken/Difficulty`. The asset manager now scans that folder (`DefaultGame.ini`).

- Use the starting values from Doc B13 3.6: enemy health, damage and count multipliers, and guard counts 2, 3 and 4.
- Set `LateGameSpawnDayShift` = 0 on every profile. This is a placeholder, tuned in playtest.

## 3. Damage type table (SIM-COMBAT-001)

Create `DT_DamageTypes` with the 10 rows of Doc R03 3.9 and set it in **Project Settings → Awaken Combat**.

The code now refuses quietly to guess: a missing row for Melee, Projectile or Explosion is treated as an attack and logs an **Error** (and an ensure in non-shipping builds). The test `Awaken.Combat` table test now **fails** when the table is missing.

## 4. Cosmetic event rows (D7, D9)

Add rows to `DT_CosmeticEvents` for the new and changed events:

| Row (tag) | Settings |
|---|---|
| `Cosmetic.Event.Combat.ArrowLaunched` (new) | **Large `relevanceRadius`** (D9 rule 2: every connected player, because a long flight can end near a player who was far from the shooter; for example 100000 cm). `maxPerSecondPerArea` high enough for a volley. |
| `Cosmetic.Event.Combat.ArrowBroken` (new) | Normal radius (where the arrow landed). |
| `Cosmetic.Event.Building.PieceCollapsed` | Radius at least `UBuildingSettings::debrisMaxDistanceCm` (10000 cm), so every machine that should draw debris gets the event. |

Without a row the event is dropped on the host (`No rule for ...`) and nobody sees the arrow or the debris.

## 5. Building

| Do | Why |
|---|---|
| Create a collision profile **`BuildingDebris`**: blocks WorldStatic and WorldDynamic, **ignores Pawn and other debris**. Set it in **Project Settings → Awaken Building → `collapseCollisionProfile`**. | D7 rule 4. Debris never shoves a player. |
| On each piece definition, set `collapseOutcome` (`Break` or `Recover`) and `collapseRecoverPercent`. | D7 collapse recovery. The default is `Break` (as before). |
| On each piece definition, set `affectsNavigation` (new, default true). True for walls, floors, stairs. False for decor, lights and small props. | FIX-23 (OPT-BLD-008). Deferred decision: chosen per piece type when the editor work starts. |
| On each light piece definition, set `lightCastsShadows` (new, default **false**). Turn it on only for the few big lights. | FIX-23 (OPT-BLD-007). Deferred decision. |
| Decide whether nav `RuntimeGeneration` can be "Dynamic Modifiers Only" instead of Dynamic. | FIX-23, `OptReports/EDITOR_CHECKS_FOR_USER.md` section 9. |
| Every piece mesh: simple collision, LODs or Nanite. | FIX-23. |
| Check that no Blueprint reads `ABuildingDebrisActor` as a replicated actor, or reads `currentIntegrityScore` on a client. | D7 check 3, D8 check 3. The score is no longer replicated. |

## 6. Items, corpses, bags (D2, D3)

| Do | Why |
|---|---|
| Every item definition: `looseLifetimeSeconds` = 0. | D2 lifetime. The class default is already 0 in code. |
| Physics on loose items and corpses: linear and angular damping and sleep thresholds, so bodies come to rest and sleep. | FIX-4. The net sleep waits for the physics body to sleep. |
| Check the cull distance starting values: loose items and corpses 6500 cm, death bags 0 (engine default), pieces 20000 cm. Change them in Project Settings or on `DA_CheckpointRules` after testing. | D3 starting values. |
| Set `looseCullDistanceCm` on an item definition only for an exception (0 = class default). | D3 rules for overrides. |
| Choose the loose-item cull distance minimum again. | Deferred decision: D9 removed the arrow range, so "above the longest bow shot" no longer works. |

## 7. Characters and animation (D6, FIX-10, FIX-11)

| Do | Why |
|---|---|
| Character Blueprints (player, AI, NPC): do not override the C++ mesh settings (`VisibilityBasedAnimTickOption`, URO). | D6. A Blueprint can override the C++ defaults. |
| Animation Blueprints: use the thread-safe update. | FIX-11. |
| Footstep sound definitions: attenuation radius matching `DA_AudioTuning::footstepMaxDistanceCm` (3000 cm). | FIX-21. The code skips footsteps past that distance. |
| Check the AI tier numbers in **Project Settings → Awaken AI NPC** (`hostileTierSettings`, `friendlyTierSettings`): pose, movement and actor tick intervals, footsteps on or off. | D6. Starting values only. |

## 8. Stats (D4)

HP and stamina now go to their owner only (`COND_OwnerOnly`). This includes NPCs: clients no longer receive NPC HP.

- Check that no widget or Blueprint reads another player's (or an NPC's) HP or stamina: name plate, health bar over a head, spectator view, downed-player prompt, enemy health bar.
- Anything on a guest that reacts to another character being hit must use an event, not the HP value.

## 9. Loading cover and shaders (D10, FIX-6, FIX-7)

| Do | Why |
|---|---|
| Check `shadersReadyTimeoutSeconds` (10 s) in **Project Settings → Awaken Loading Screen** after a cold run. | D10 rule 3. |
| Later: record a PSO cache and enable the D3D12 PSO disk cache. Only after the 5.8.4 update and a re-cook. | D10 rule 5. |
| Set `coverWidgetClass` (if not done). | B16. Without it the gates run but nothing is drawn. |

## 10. Engine (D12, FIX-2)

The config part is done in code (DX11 line removed, `IncludeOrderVersion = Unreal5_8`). You still need to:
1. Install UE 5.8.4 or later.
2. Switch `EngineAssociation` in `TheAwaken.uproject` (right-click → Switch Unreal Engine version).
3. Re-cook once.
4. Re-run every `Awaken.*` test.

## 11. Content from `PROBLEMS_AND_ACTIONS.md` (rows 8 to 11, row 37)

Presentation, UI and loading content (K56, K64, K1): sounds, VFX, widgets, the cosmetic event table rows and the screens. Until they exist these systems log and refuse.

- Check that every Common UI screen is set in its settings. The viewport now uses `CommonGameViewportClient` (`DefaultEngine.ini`), as Common UI needs.

## 12. Not editor work, listed so it is not missed

- ~~Measure the collapse stutter again before doing FIX-9~~: FIX-9 was built on 2026-12-12 at your request (one shared message router).
- ~~Measure 2,000 placed pieces (D11, FIX-22)~~: done, outcome (c), pieces stay one actor each (`OptReports/FIX22_PIECE_STORAGE_MEASURE.md`).

## 13. Platform setup for Steam and Epic (K11)

The code verifies players (K11), but it needs your store portal ids, which are not in the repo. Per store build:

| Do | Where |
|---|---|
| Enable `OnlineSubsystemEOS` and `SocketSubsystemEOS`; for the Steam build also `OnlineSubsystemSteam`. | Plugins |
| Set `DefaultPlatformService=EOS`; the Steam build adds `NativePlatformService=Steam`. | `DefaultEngine.ini` (per build) |
| Fill the EOS artifact settings: product, sandbox, deployment, client id and secret. Steam login goes through EOS Connect; the Epic build uses Epic Account Services. | Project Settings → Epic Online Services |
| Set **Provider Class** to `SteamAuthProvider` or `EosAuthProvider`, and fill `allowedEosClientIds` (and `eosDeploymentId`). | Project Settings → Awaken → Session Handshake |

Until this is done, every real join check fails closed; the dev door (`Awaken.Handshake.DevAdmitAll`, Null provider) still works for testing.

## 14. Relevance tiers (FIX-10, D6)

The code is done: `URelevanceSubsystem` gives every player, AI and corpse a tier on every machine. What is left is in the editor.

| Do | Why |
|---|---|
| Open **Project Settings → Game → Awaken Relevance** and check `updateIntervalSeconds` (0.25 s), `playerTierSettings` (Near 40 m, Medium 100 m, Far 200 m) and `corpseTierSettings` (50, 120, 250 m). The AI rows stay in **Awaken AI**. | D6: every number is a starting value. |
| Measure the P3 scene with 200 far enemies (`pkg_o4_p3b_200far`) and with 20 near: `CharacterMovement`, `Ticks/Total`, game thread. Then tune the rows. | FIX-10 Verify. Expected: far AI ticks largely gone; 20 near unchanged. |
| Once there are real meshes and an animation Blueprint, watch a remote player at 50 to 150 m: is the Medium and Far pose rate acceptable? | D6: far characters can look choppy. |
| Check that no character Blueprint relies on its mesh `VisibilityBasedAnimTickOption` or tick interval: the tier now overwrites both at runtime. | FIX-10 item 3, FIX-23. |

## 15. EOS session transport (B20 Step 22)

The code of the EOS transport is done (`UEosSessionTransport`, Step 22). It runs on the EOS platform and the EOS Connect player that section 13 sets up: there is no second login. Until the steps below are done the game logs `Session transport: Null, because ...` and co-op works only inside one process (PIE). Do section 13 first; this section adds what the lobbies, the P2P channel and the game connection need.

**A. Epic Developer Portal** (dev.epicgames.com/portal, your organization, the product of the game)

1. **Product Settings → SDK Download & Credentials.** Write down the **Product ID**, the **Sandbox ID** (use the Dev sandbox while testing) and the **Deployment ID** of that sandbox. Both store builds (Steam and Epic) must use the **same deployment**, or they cannot see each other's lobbies.
2. **Product Settings → Clients → Add new client.** Client policy: create a custom policy (for example `AwakenGameClient`) and allow at least **Lobbies** (create, join, find, update, kick, invite, leave), **P2P** (connect), **Connect** (login, query external account mappings) and, for the Epic build, **Friends**. Write down the **Client ID** and **Client Secret**. Put the Client ID into `allowedEosClientIds` (section 13).
3. **Product Settings → Identity Providers.** Add **Steam** (your Steam App ID and a Steam Web API publisher key) so Steam players can sign in to EOS Connect. The Epic build signs in with **Epic Games** (Epic Account Services).
4. **Epic Account Services → your application.** Link the client from step 2 and turn on the permissions **Basic Profile**, **Online Presence** and **Friends**. Without Friends, Locked servers see no Epic friends (they fail closed: only Steam friends count).

**B. Plugins** (Edit → Plugins), then restart the editor

5. Turn on **Online Subsystem EOS** and **Socket Subsystem EOS** (section 13 lists them too). The Steam build also needs **Online Subsystem Steam**. Leave **EOS Shared** and **Steam Shared** on (they already are).

**C. Project Settings → Plugins → Epic Online Services**

6. Add one **Artifact** with the ids from steps 1 and 2: Artifact Name, Client Id, Client Secret, Product Id, Sandbox Id, Deployment Id. Generate an **Encryption Key** (64 hex characters) if the field is empty. Set **Default Artifact Name** to it.
7. Turn **Use EOS Connect** on. Epic build: **Use EAS** on. Steam build: **Use EAS** off (Steam signs in through EOS Connect).

**D. `Config/DefaultEngine.ini`** (text you add; per store build where it says so)

8. The game connection must go over EOS P2P, not IP. Add, or replace the existing `NetDriverDefinitions` with:

```ini
[/Script/Engine.GameEngine]
!NetDriverDefinitions=ClearArray
+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SocketSubsystemEOS.NetDriverEOS",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")
+NetDriverDefinitions=(DefName="DemoNetDriver",DriverClassName="/Script/Engine.DemoNetDriver",DriverClassNameFallback="/Script/Engine.DemoNetDriver")
```

   After this change run `Awaken.Coop.*` once in the editor: PIE connects to an IP address, which `NetDriverEOS` passes through to the IP driver. If the Coop tests stop connecting, put these lines only in the store builds' config instead of `DefaultEngine.ini`.
9. How fast a guest notices a host that is gone (laptop lid closed) is the net driver's timeout. Set it next to B20's reconnect values (`reconnectTries` 3 × `reconnectWaitSeconds` 4 s):

```ini
[/Script/SocketSubsystemEOS.NetDriverEOS]
ConnectionTimeout=15.0
InitialConnectTimeout=30.0
```

10. Steam build only: in `[OnlineSubsystemSteam]` set `bEnabled=true`, `SteamDevAppId=<your App ID>` and `bUseSteamNetworking=false` (EOS carries the game connection, not Steam sockets).

**E. Project Settings → Awaken → Session** (Awaken Session and Lobby)

11. **Transport Class:** leave it empty (or pick `EosSessionTransport`). The game uses EOS when its platform runs and falls back to the Null transport with a warning when it does not. Any other class is used as it is.
12. **Eos Bucket Id:** only lobbies with the same bucket are listed. Use a different value for test builds (for example `TheAwaken-Dev`) and release builds (`TheAwaken`), so testers never see real players' rooms.
13. **Friend List Refresh Seconds:** 60 is fine. It is how old the host's friend set may be when a Locked server checks a guest.

**F. The invitation link** (`awaken://join/ROOMID/SECRET`, B20 3.3)

14. Windows needs a protocol handler so a click on the link starts the game. The installer (or, for a test PC, a `.reg` file) writes, under `HKEY_CURRENT_USER\Software\Classes\awaken`: the default value `URL:Awaken Protocol`, an empty string value `URL Protocol`, and under `shell\open\command` the default value `"C:\path\to\TheAwaken.exe" "%1"`. The game reads the link from its command line and joins as soon as the main menu is up.
15. Steam and the Epic launcher start the game through their own launcher: add `%command% "%1"`-style launch arguments in each store's launch options so the link reaches the game (check the exact syntax in each store's dashboard).

**G. Check it worked** (one PC is enough for this part)

16. Start the game (Standalone, not PIE) signed in to Steam or Epic, open the Output Log and filter for `Session transport`. You should see `Session transport: EosSessionTransport (EOS is compiled in, its platform is running and a player is signed in)`. The choice is made again each time you host, search or join from the menu, so signing in after the game starts is fine. Host a server: the log category `LogAwakenEosTransport` prints `Room <id> created`. If it says `Null, because ...`, the reason names the missing step.

The full two-PC check is the numbered checklist in `Implementation Guide/Reports/DocB20_Step22_EosTransport_Implementation_Report.md`.

## 16. Missing setup and content still open (`PROBLEMS_AND_ACTIONS.md` rows 10, 32, 36 to 39; `Findings_and_Fixes.md` items with no card)

Most remaining test failures come from this list (SIM-TEST-001: 165 of 281 tests failed only on missing setup). After it is done, run every `Awaken.` area again and compare.

**A. Setup assets (SIM-TEST-001, K1, K4)**

| Do | Why |
|---|---|
| Create the survival tuning asset and assign it in Project Settings (Survival). | `SurvivalServices.cpp` logs an error at every start; Survival, Checkpoint and many world tests fail on it. |
| Create `DA_EnvironmentSettings_Default` and assign it (Environment settings). | `CosmeticEventSubsystem` and the B21 subsystems log an error at every game-instance start. |
| Create `DA_SettingsConfig` with `DT_GraphicsPresets`, and `DA_UIConfig`; assign them in their settings pages. | `SettingsStartupSubsystem` and the UI log errors; the settings and HUD tests fail on them. |
| Check `GameUserSettingsClassName` is `/Script/TheAwaken.AwakenGameUserSettings` in Project Settings (it is set in `DefaultEngine.ini`). | The settings save class. |

The difficulty profiles (section 2) and `DT_DamageTypes` (section 3) belong to this list too.

**B. Gameplay content (K41, K45, K51)**

- Author the AI StateTrees (one per AI kind) and the duty definitions. Without them AI initialize but never act.
- Build `TestMap_AI`: a small map with a few AI, a player start and a base, to test AI and dialogue at runtime.
- Build the dialogue screen (B17 screen for R11). Without it no conversation can be held.

**C. Text (K63)**

- Add the missing string-table keys: `UI.Notice.SaveFailed`, `Interaction.FailReason.Busy`, `UI.Loading.GameName`, and the other reason rows the log reports as missing. Search the Output Log for `missing text key` while playing.
- Add a pseudo culture for localization tests: Project Settings, Localization Dashboard, add the culture and compile.

**D. Input (K21)**

- Map a drop key and a throw key in the player's Input Mapping Context to the carry actions (`serverDropCarried`, `serverThrowCarried` through the carry input actions). Today thrown weapons and bombs have no input path.

**E. Checks once content exists (Findings items with no card)**

| Do | Item |
|---|---|
| With the real character, run `r.PSOPrecache.Validation 2` and check that the carry meshes are precached. | OPT-CAR-001 |
| When the post-process material exists, set its blend weight to 0 (or remove the blendable) while its values are neutral or HDR is on. | OPT-UI-004 |
| In every widget, set text once on the event, not through a property binding that runs every frame. | OPT-LOC-001 |
| Once effects exist and a fight shows component churn in `stat Niagara`, spawn effects with `AutoRelease` pooling. | OPT-VFX-002 |
| Left as the findings advise, revisit only if measured: guest join restore hitch, sleep skip in one frame, scheduler re-sort. | OPT-GFL-001, OPT-TIM-001, OPT-TIM-002 |

## 17. Dev tools (K62, Doc B22)

| Do | Why |
|---|---|
| Create `DT_DevNetProfiles` (row struct `S_DevNetProfile`) in non-shipping content, with rows `Good`, `Typical`, `Bad` (lag ms, variance ms, loss %, order %, dup %). Assign it in Project Settings -> Game -> Awaken Dev Tools. | `Awaken.Net.Emulate Bad` reads the row. Without the table it takes numbers only (`lag=150 loss=5`). |
| In the editor's Play settings, run the client in its own process when you test `Awaken.Net.Emulate`. | Console variables and commands are shared by all windows of one editor process (B22 7.1). |
| Check once: type `Awaken.Dev.Ping` on the host (a line `pong on the host`) and on a client (the host logs `Dev.FailReason.NotAuthority`). | The B22 3.8 smoke test of the command router. |
