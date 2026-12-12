# Fix pass: frameworks changed by code

Date: 2026-12-11. Branch `yasir`, **not committed**. Editor work is listed separately in `FIXPASS_EDITOR_CHANGES.md`.

Source of the fixes: `DECISIONS.md` (D1 to D12), and where it gives no fix, `PROBLEMS_AND_ACTIONS.md` and `Findings_and_Fixes.md` (SIM-* findings) and `OptReports/FIX_PLAN.md` (FIX-* cards).

Each row says only that a framework changed and why. File-level details are in each framework's guide, under its new "Fix pass 2026-12" section, and in `FIXPASS_IMPLEMENTATION_GUIDE_UPDATES.md`.

## Project-wide (config and build)

| What | Change | From |
|---|---|---|
| `Config/DefaultEngine.ini` | Removed DX11 shader format; `GameDefaultMap` = MainMenu; Common UI viewport client; `AwakenGameUserSettings` class | D1, D12, SIM-FLOW-002, Common UI setup (SIM-UI-003) |
| `Config/DefaultGame.ini` | Map scan folders `/Game/04Maps`, `/Game/Awaken/Tests`; asset scan for GameFeatureData and DifficultyProfile; `MapsToCook`; Game Flow map settings | SIM-FLOW-002, SIM-DIFF-001, FIX-1 (OPT-ENG-002, OPT-ENG-003) |
| `Config/DefaultGameplayTags.ini` | `FastReplication=True` | FIX-17 |
| `TheAwaken.Target.cs`, `TheAwakenEditor.Target.cs` | `IncludeOrderVersion = Unreal5_8` | D12 |
| `TheAwaken.Build.cs` | Added `RHI`, `RenderCore` (shader precache counters) | FIX-6 |

## Frameworks

| Framework | Doc | Changed because |
|---|---|---|
| AI NPC | B12 | Listener lifetime made safe (SIM-AI-001); dead AI stop memory and perception timers (SIM-AI-003); AI without an id get one (SIM-AI-002); relevance tiers now set tick intervals, movement, pose and footsteps (D6, FIX-3, FIX-10); path queries throttled, base-target cache, piece messages batched one replan per frame (FIX-8); the tier now comes from the project-wide `URelevanceSubsystem`, the AI timer runs only the unattended-base rule, a client applies the pose part from its own view (FIX-10) |
| Audio | R09 | Footsteps skipped past `footstepMaxDistanceCm` and for AI tiers with footsteps off; floor reused; refusal log at Verbose (FIX-20, FIX-21); the footstep tier gate reads `URelevanceSubsystem` for every character (FIX-10) |
| Building | B01 | Collapse taken down 16 pieces per frame, local debris, collapse recovery, build refused during collapse (D7, FIX-12); integrity score host-only, preview asks the host (D8, FIX-13); demolish copies only the connected part of the graph (OPT-BLD-002); move rebuilds the view, so it reaches every machine (OPT-BLD-005, SIM-BUILD-001); net wake and sleep (FIX-5); piece cull distance (D3); light shadows and nav effect per definition (FIX-23) |
| Carry and Encumbrance | B07 | Safe router lookup (SIM-CARRY-001); thrown items at 10 to 20 Hz (D9, FIX-18) |
| Character Animation and Movement | R07 | Animation lookups cached (FIX-11); mesh tick defaults (OPT-ANI-001); fall damage deferred a frame, ragdoll sleeps after 5 s (FIX-15); climb actors sleep (FIX-5); body mesh tick set by the relevance tier, local body full rate (FIX-10) |
| Checkpoint and Respawn | B02 | Death bag sleeps at rest and wakes when moved (D2, FIX-4); test expects the dungeon friendly error (SIM-CHK-001) |
| Combat | R03 | Damage-type row cache and loud missing-row handling (SIM-COMBAT-001, OPT-CMB-003); table test fails without the table (SIM-COMBAT-002); arrows are launch data with local copies, no range limit, 10 % break chance, broken arrow shown 10 s (D9, FIX-18); new `UCombatVisualSubsystem`; per-hit logs at Verbose (FIX-20) |
| Cosmetic Events and Environment | B21 | Event struct gained `detailId`, `detailVector`, `detailYaw` (D7, D9); new tags `Combat.ArrowLaunched`, `Combat.ArrowBroken`; quality preset log at Verbose (OPT-UI-003) |
| Crafting | R02 | Safe router lookup (K30); station lock wakes and sleeps (FIX-5) |
| Game Flow and Save Slot | B06 | New character resets inventory, equipment, checkpoint (K5); main menu refusal when no level (SIM-FLOW-001); loading cover wired to the flow, retry and return-to-menu work (SIM-LOAD-001/002); restore order rows for vitals, dialogue, cinematic (SIM-SAVE-004); CheckParticipants compares real registered keys |
| Game Framework Class Table | B19 | Net wake helper `AwakenNetWake.h` (FIX-5); `UAwakenNetRestComponent` (D2, FIX-4); `UAwakenNetSettings`, PlayerState 30 Hz (D5, FIX-16); player cull distance setting (D3); cut trees as a fast array (FIX-17); dev handshake off by default, stable dev id (SIM-HAND-001); debug respawn removed (SIM-GFC-001); `AwakenServerProbeSubsystem` deleted (K69); character mesh defaults (OPT-ANI-001); vitals save participant on the PlayerState (K9); new `URelevanceSubsystem` and `URelevanceSettings`, the one relevance owner for players, AI and corpses (FIX-10, D6) |
| Harvest and Corpse | B08 | Corpse sleeps at rest, wakes on harvest and carry (D2, FIX-4); cull distance (D3); corpse body tick follows its relevance tier (FIX-10) |
| Interaction Core | B18 | Interaction lock wakes and sleeps (FIX-5) |
| Item Inventory | R01 | Loose items sleep at rest, no lifetime by default, cull distance (D2, D3, FIX-4); same-frame spawns spread out (OPT-INV-002) |
| Item Transport | B09 | Transit state wakes; fallback mesh found at construction, not in Tick (FIX-5, FIX-7) |
| Loading Screen | B16 | `ShadersReady` soft gate with time limit (D10, FIX-6); `UAwakenPreloadSubsystem` (FIX-7); layer host cached (OPT-LDS-002) |
| NPC | R16 | Busy refusal log at Verbose (OPT-NPC-001) |
| Processing | B10 | Job view wakes before write (FIX-5) |
| Save | R13 | Recovery after a failed write (SIM-SAVE-003); slot name check shared (SIM-SAVE-002); smoke test command non-shipping only (SIM-SAVE-001); save serialization off the capture frame: `SaveGameToMemory`, bytes, CRC and manifest on the worker, files with object references spread over frames on the game thread (FIX-14); Save Point sleeps (FIX-5) |
| Session Lobby | B20 | Abandoned join fails the loading cover (SIM-LOAD-002) |
| Spawn | R14 | Listener lifetime made safe (SIM-SPAWN-001) |
| Stats | R08 | HP and stamina owner-only (D4); low-health tag set before the HP message (SIM-CAM-001); regen and survival components cached (FIX-19); new `VitalsSaveParticipant` saves HP, stamina and timed effects (K9) |
| Time | R12 | Registered as the one game clock seam (SIM-INV-001) |
| UI, HUD and Settings | B17 | Test local player built correctly (SIM-UI-002) |

## Frameworks not changed

Ability and Action (R04), Area Trigger (B15), Camera (B04), Cinematic (R17), DevTools (B22), Dialogue (R11), Difficulty (B13, content only), Equipment (R05, one call from Game Flow), Interaction Extension (B11), Localization (R10), Progression (R06), Session Handshake (B05, the handshake code lives in the class table's GameMode), Survival Tick (B03), VFX (R15), Weather (B14).

## Not done in this pass

| Item | Why |
|---|---|
| FIX-14: reading the game state over several frames | Not done, your decision (2026-12-12): the reads stay in one frame (Doc R13 3.11). They cost about 0.23 ms of the old 29.8 ms save frame, and spreading them could save an item twice. Only the serialization is spread. |
| FIX-22, K11, K7, K34, SIM-TEST-002, FIX-10, FIX-14, B20 Step 22 | Done in separate sessions and merged into `yasir`; see the tables below. |

## Build and test results (2026-12-11)

- Editor target `TheAwakenEditor Win64 Development`: **builds** (two variable-shadowing errors fixed on the way).
- Automation, one area per process, compared with the S0 baseline (`SimTestReports/runs/S0/run2`):
  - **Fixed:** `Awaken.UI.NoticeQueue` (SIM-UI-002).
  - **Fails now, on purpose:** `Awaken.Combat.DamageTypeTable`. It fails until `DT_DamageTypes` exists (SIM-COMBAT-002).
  - **Not a code failure:** `Awaken.Save.CommitFaults` failed only because an editor MCP plugin logged `LogModelContextProtocol: Call to unknown method` during the run.
  - `Awaken.Loading.Rules` failed after the sixth gate (`ShadersReady`) was added; the tests were updated and it passes again.
  - Every other result is the same as the baseline. Most of the failing world tests fail on missing content (difficulty profiles, survival tuning asset, environment settings), not on code. They should pass once the editor steps in `FIXPASS_EDITOR_CHANGES.md` sections 2 and 3 are done.
  - Still failing, as in the baseline: `Awaken.Environment.NightMinimum` (SIM-ENV-001). The function looks right; the suspect is `UCurveLinearColor::GetLinearColorValue` adjusting the test's flat colour curve. Needs a debugger look.
- `graphify update .` run.

## Added by the separate sessions (merged into `yasir`, 2026-12-11)

| Framework | Doc | Changed because | Merge |
|---|---|---|---|
| Session Handshake | B05 | K11: real player authentication. Guests are verified with an EOS Connect ID token, plus a Steam ticket and licence check on a Steam host. The verified EOS Product User Id is the PlayerIdentity. New `PlatformAuthRules`, `EosConnectAuth`; `USteamAuthProvider` now derives from `UEosAuthProvider`; new settings `allowedGuestStores`, `allowedEosClientIds`, `eosDeploymentId`, `requireSteamTicketOnSteamHost`, `steamTicketWaitSeconds`. | `5d5d573` |
| Project (build) | — | K11: `TheAwaken.uproject` enables `EOSShared` and `SteamShared`; `TheAwaken.Build.cs` links EOS and Steamworks only when those plugins are on (`AWAKEN_WITH_EOS`, `AWAKEN_WITH_STEAMWORKS`). | `5d5d573` |
| Save | R13 | K7: handover copy (`writeHandoverExport`, `installHandoverSet`, `makeUniqueSlotName`, `FSaveFileIO::restampFile`, `captureSet` gained `stampWorldId`). At the merge, `writeHandoverExport` was made to finalize the job first (FIX-14). | `ed79001` |
| Session Lobby | B20 | K7: `exportHandoverCopy` and `importHandoverCopy` built. K34: new `USessionHeldLifeBook` (keeps an away player's life state for the hold, and is Checkpoint's away-death resolver); `runLeave` captures it; `applyHeldLifeState` after the player restore. | `ed79001`, `4b99dcf` |
| Game Framework Class Table | B19 | K34: `AAwakenGameMode::beginPlayerRestore` calls `applyHeldLifeState`. | `4b99dcf` |
| Checkpoint and Respawn | B02 | K34: tests only (`Awaken.Checkpoint.Away (K34)`); B02 code unchanged. | `4b99dcf` |
| Co-op tests (new folder `Private/CoopTests`) | — | SIM-TEST-002/003: a PIE host plus 2 guests harness and 8 tests (`Awaken.Coop.*`) for net wake, owner-only vitals, cut trees, integrity score, arrows and debris. FIX-22 added `Awaken.Coop.Measure.PieceStorage`. | `b8d061a`, `dbc87f4` |
| Building (measurement only) | B01 | FIX-22 / D11 measured: 2,000 pieces give a 234–238 KB join burst and about 1 ms host time for far pieces. Outcome (c): pieces stay one actor each. Report: `OptReports/FIX22_PIECE_STORAGE_MEASURE.md`. No Building code changed. | `dbc87f4` |

## Follow-ups done on 2026-12-11 (after the merges)

| Framework | Doc | What changed | From |
|---|---|---|---|
| Building | B01 | New `UBuildingSettings::pieceNetUpdateFrequency` (1 Hz). Placed pieces use it on the host; `wakeForChange` calls `ForceNetUpdate`, so a change is still sent at once. | FIX-22 follow-up |
| Combat | R03 | The damage-order self-test now also runs as the automation test `Awaken.Combat.SelfTest.DamageOrder` (new `CombatSelfTest.h`, `Tests/CombatSelfTestSpec.cpp`; `runSelfTest` returns its results). | SIM-COMBAT-002 |
| Cosmetic Events and Environment | B21 | Test only: `Awaken.Environment.NightMinimum` cleared the default keys of a new `UCurveLinearColor` before adding its own. The game code was right. | SIM-ENV-001 |
| Session Lobby | B20 | K34 gap closed your way ("keep the death pending"): `USessionHeldLifeBook::endHold` keeps a bled-out death when the hold ends with no return; it is saved in `FS_SessionSaveRecord::pendingDeaths` and resolved on the next return (the bag drops at the death spot, once). `onHoldExpired` and removing an Away player call `endHold`; Start Again clears the pending deaths. | K34 gap |
| Checkpoint and Respawn | B02 | Tests only: two new `Away (K34)` tests (pending through a save and the return; revive and Start Again leave none). | K34 gap |

Results: the build passes. Environment 8/8 (NightMinimum passes now). Coop 9/9 (pieces report 1 Hz). Combat: the 24 damage-order checks all pass (D1 skipped, no player pawn in the fixture); the test is still marked failed only by the missing difficulty profiles' error logs, like every world test, and `DamageTypeTable` fails until `DT_DamageTypes` exists. Building 7/11, as before.

**K34 gap:** a real `detachHeldBag` was not built: once the hold runs out the player returns from their previous Character file, which still has the bag, so a bag made at the bleed-out would exist twice. Instead the death stays pending (your decision) and resolves on the next return. Tests: Checkpoint 4/19 with 0 failed checks (every failure is the missing-content logs, the 2 new tests included); Session Lobby 3/3, Save 12/12, Coop 9/9, Session Handshake 6/2 as before.

Test results after all merges: the build passes. `Awaken.Coop.*` 9/9, `Awaken.Save.*` 12/12, Session Lobby and Handshake pass with their new tests. No test that passed before fails now. K34's 5 new Checkpoint tests fail only on the missing-content error logs (difficulty profiles, survival tuning asset), with no failed check, like every Checkpoint world test.

## B20 Step 22: EOS session transport (2026-12-12, branch `claude/b20-eos-transport-e0ad24`)

| Framework | Doc | What changed | From |
|---|---|---|---|
| Session Lobby | B20 | Step 22 built: `UEosSessionTransport` (EOS lobby per server, B20's own P2P socket for claim, verdict, start and room-ended reason, Epic and Steam friend set for Locked servers), new pure `FSessionWire` (packets, room attributes, visibility, transport choice). `USessionSubsystem` chooses the transport at run time (EOS when its platform runs and a player is signed in, otherwise Null with a warning), chooses again while Idle, and joins an accepted EOS invitation by room id (`joinByPlatformInvite`). New settings `eosBucketId`, `friendListRefreshSeconds`. 5 new tests `Awaken.SessionLobby.Wire.*`. Live two-PC check open. | Step 22 |
| Session Handshake | B05 | `AwakenEosAuth::getPlatformHandle` / `getLocalUserHandle` (K11's platform and signed-in player, shared with the transport). No behaviour change. | Step 22 |

`TheAwaken.Build.cs` unchanged (K11 already links `EOSSDK` and `EOSShared`). Editor and portal setup: `FIXPASS_EDITOR_CHANGES.md` section 15. Report: `Implementation Guide/Reports/DocB20_Step22_EosTransport_Implementation_Report.md`.

## Merged on 2026-12-12

| Branch | Framework | What | Merge |
|---|---|---|---|
| `claude/fix10-relevance-d4a8df` (`ac63cf9`) | New relevance subsystem; AI NPC (B12), Game Framework Class Table (B19), Harvest and Corpse (B08), Audio (R09), Character Animation (R07) | FIX-10: one `URelevanceSubsystem` gives players, AI and corpses a tier; AI, player pose, corpse ragdoll and footsteps read it. Report `Implementation Guide/Reports/FIX10_Relevance_Report.md`. Editor note section 14. | `2a932e6` |
| `claude/fix14-save-frames-e2be5d` (`693759b`, plus a line-ending fix) | Save (R13) | FIX-14: `SaveGameToMemory`, CRC and bytes on the worker; files with object references serialized over frames (`serializeBudgetMsPerFrame`). Test data: capture frame 29.8 ms to 0.23 ms. Report `Implementation Guide/Reports/FIX14_SaveSerializationOffCaptureFrame_Report.md`. | `8b06cf5` |
| `claude/b20-eos-transport-e0ad24` (`2659ebc`) | Session Lobby (B20), Session Handshake (B05, EOS Connect helper) | B20 Step 22: `UEosSessionTransport` (EOS lobbies plus B20's own P2P channel), `FSessionWire`, transport choice with Null fallback. Editor and portal setup in editor note section 15 (renumbered at the merge). Report `Implementation Guide/Reports/DocB20_Step22_EosTransport_Implementation_Report.md` with the two-PC checklist. | `efe12b8` |

## Done on 2026-12-12 (FIX-9, D9 pooling, D3)

| Framework | Doc | What changed | From |
|---|---|---|---|
| Game Framework Class Table | B19 | New `UMessageFanOutSubsystem`: one router listener per channel, entries keyed by actor or id. `AAwakenCharacter` damage and death go through it. Player cull distance default 300 m. Test `Awaken.Framework.FanOut.VictimOnly`. | FIX-9, D3 |
| Character Animation and Movement | R07 | Movement (damage, HP depleted, and the climbed piece's collapse by piece id), anim instance (cosmetic, hold) and visuals (armor, clothes) use the fan-out router. | FIX-9 |
| Interaction Core | B18 | Scene start and end through the fan-out router. | FIX-9 |
| Cosmetic Events and Environment | B21 | `findInstigatorActor` caches id to actor. | FIX-9, OPT-CEV-001 |
| Combat | R03 | New `UProjectilePoolSubsystem`; projectiles are pooled per class on every machine (`projectilePoolSize` 32). `launch()` and `finish()` replace BeginPlay and Destroy; the kill height returns an arrow to the pool. The co-op arrow test checks the reuse. | D9 rule 1 |
| Item Inventory | R01 | `looseItemMinCullDistanceCm` (50 m): an item override below it is a data error (no clamp). | D3 rule 2 |
| Checkpoint and Respawn | B02 | Death bag cull distance default 80 m. | D3 |

Results: the build passes. Coop 10/10 (arrow pooling checked). Combat, Character, Interaction, Cosmetic, Equipment, Inventory, Checkpoint and Audio give the same pass and fail counts as before, with no failed check (every failure is the missing-content logs; `Awaken.Framework.FanOut.VictimOnly` too).

Decided: FIX-14 reads stay in one frame (your decision, 2026-12-12). Still open: FIX-9 card item 4 (the engine plugin copies its listener array per broadcast: the card marks it DEFERRED); D3 numbers to confirm by playing (players with 8 players, pieces on a weak PC), the host-side distance scale (not decided).

## Done on 2026-12-12: the rest of `PROBLEMS_AND_ACTIONS.md` and `Findings_and_Fixes.md`

| Framework | Doc | What changed | From |
|---|---|---|---|
| Time | R12 | Calendar has its own first-sync flag: a day-0 late joiner gets `Time.DayPassed`. | OPT-TIM-003 |
| Stats | R08 | New `UStatsArmorSink`: the worn armor total reaches `AggregatedArmor`. First tests. | K16, SIM-TEST-003 |
| Equipment | R05 | Registers the real armor sink instead of the stub. | K16 |
| Carry and Encumbrance | B07 | New `UCarrySaveParticipant` (key `Carry`): carried items are saved and come back as loose items at the carrier's place. | K23 (option B) |
| Game Flow and Save Slot | B06 | Restore step 11b for `Carry`. | K23 |
| Game Framework Class Table | B19 | `AAwakenGameState` holds the Carry participant; `AAwakenPlayerController::serverRunDevCommand`. | K23, K62 |
| Combat | R03 | `UCombatServices` is the real `IBPI_ThrowImpactSink`: thrown items hurt what they hit; a thrown weapon loses a use and breaks. | K18 |
| Crafting | R02 | Station lock under the user's lock watch; out of range closes the session (`OutOfRange`). | K25, K49 |
| Interaction Core | B18 | `trackLock`, `untrackLock`, `findOn`; lock component's `onLostOutOfRange`. | K25, K49 |
| Dev Tools and Testing | B22 | Command core (scopes, client-to-host forwarding with the sender check), `Awaken.Net.Emulate`, `Awaken.Dev.Ping`, `UAwakenDevSubsystem`, `UAwakenDevSettings`, `Dev.FailReason.*` tags. | K62 |
| Difficulty, Camera, Dev Tools | B13, B04, B22 | First automated tests. | SIM-TEST-003 |
| Item Inventory (tests) | R01 | The test fixture puts back the armor-sink and throw-impact stubs. | K16, K18 |
| Session Lobby | B20 | EOS transport helpers renamed (unity-build clash with `EosConnectAuth.cpp`). | build fix |

Results: the build passes. Dev 2/2, Difficulty 2/2, Camera 1/1, Time 3/3, Interaction 7/7, Save 14/14, Session Lobby 8/8, Coop 10/10. Stats 1/2, Combat 3/6, Carry 0/11, Crafting 0/14, Equipment 1/12, GameFlow 3/5: every failure is the missing-content logs, no failed check anywhere (the new world tests for the armor sink, the throw impact, the carry save and the station range included).

Still without tests: Ability Action, Area Trigger Volume and VFX (SIM-TEST-003; they need actors or effect content).
