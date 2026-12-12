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

- Measure the collapse stutter again before doing FIX-9 (deferred by you).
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
