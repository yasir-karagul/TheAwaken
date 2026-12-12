# FIX-10: one relevance owner (D6) — report

Date: 2026-12-12. Branch `claude/fix10-relevance-d4a8df` (from `yasir` 6d79008). Not pushed, not merged.
Sources: `DECISIONS.md` D6, `OptReports/FIX_PLAN.md` "FIX-10: One relevance value per actor".

## Before

- The AI already had tiers (FIX-3, D6): `UAISimulationSubsystem::updateTiers` measured each AI's distance to the players every second and applied a row of `UAINPCSettings` (perception, think rate, movement, net rate, pose, footsteps). Host only.
- Players and corpses had no tier: every remote player's pose and every corpse's ragdoll bones updated every frame on every machine, near or far.
- The footstep gate knew only AI (`ABaseAICharacter::areFootstepsAllowed`).
- FIX-11 (animation C++ base), which D6 puts first, was already done (R07 fix-pass row). Nothing in FIX-10 waited on it.

## What was built

| Part | Where | What it does |
|---|---|---|
| `URelevanceSubsystem` (new) | `GameFrameworkClassTable/RelevanceSubsystem.h/.cpp` | World subsystem in every game world (host, clients, standalone). Actors register with a kind (`E_RelevanceKind` Player, AI, Corpse). One timer (`updateIntervalSeconds`) gives each a tier (`E_SimulationTier`) from the nearest player and raises `onTierChanged(actor, previous, tier)`. Readers: `getTier`, `getTierSettings`, `areFootstepsAllowed`. |
| Which players count | same | Host: every player's pawn (the AI's gameplay rows must keep an AI near any guest at full cost). Client: only its own players, so presentation follows its own view. A player is never measured against itself. |
| `URelevanceSettings` (new) | `GameFrameworkClassTable/RelevanceSettings.h/.cpp` | Project Settings → Game → Awaken Relevance: update rate (0.25 s), `playerTierSettings`, `corpseTierSettings`. The AI rows stay in `UAINPCSettings` and are read through the same subsystem. The rows reuse `FS_TierSettings`. |
| AI | `AISimulationSubsystem`, `BaseAICharacter` | `registerAI` registers the AI with the relevance owner, which picks the tier; the AI subsystem applies the whole AI row at registration and on every `onTierChanged`. `updateTiers` = one relevance pass + `updateUnattendedRules`; the AI's own timer now runs only the unattended-base rule. `unregisterAI` (death, stream-out) leaves the relevance table, so no tier can wake a dead AI (SIM-AI-003). A client registers each AI in `BeginPlay` and applies the pose columns from its own view (D6 "every machine"). |
| Players | `AwakenCharacter` | Registers in `BeginPlay` on every machine, leaves in `EndPlay`. `NotifyControllerChanged` calls `reapply`: the local body runs at full rate (`AlwaysTickPose`, every frame); another player's pose follows its row. The player rows never stop the pose (Dormant = 4 Hz). Movement and actor ticks of players are not touched: a remote player's movement is driven by its own machine. |
| Corpses | `HarvestableCorpseActor` | Registers in `BeginPlay` on every machine, leaves in `EndPlay`. The ragdoll body's tick interval follows the corpse rows (every frame near, 0.25 s Dormant) and skips the bones when not drawn. It is never turned off, because the host replicates the body's place from it. |
| Footsteps (R09) | `AudioSubsystemFootsteps.cpp` | The tier gate is `URelevanceSubsystem::areFootstepsAllowed(walker)` for any registered character. The local player's own steps always pass. `ABaseAICharacter::setFootstepsAllowed` and `areFootstepsAllowed` are removed (one source). |

Default rows (starting values, D6 example table):

| Tier | Player up to | Player pose | Corpse up to | Corpse bones |
|---|---|---|---|---|
| Near | 40 m | every frame, footsteps on | 50 m | every frame |
| Medium | 100 m | 0.033 s, footsteps on | 120 m | 0.033 s |
| Far | 200 m | 0.1 s, footsteps off | 250 m | 0.1 s |
| Dormant | beyond | 0.25 s, footsteps off | beyond | 0.25 s |

All rows skip the pose when the body is not drawn. The AI rows are unchanged.

## Not changed, and why

- **Name tags (B17)** keep their own camera distance check (`UHUDRootWidget::trackNames`). A name tag depends on this viewer's camera, but on the host a tier comes from the nearest of all players. Replacing one with the other would show the tag of a player far from you but near a teammate. The timer exists only while other players exist, and it is cheap.
- **Audio danger sampling** (`UAudioListenerComponent::sampleDanger`) is a sphere overlap around the local pawn that scores nearby danger sources. It asks a different question (how dangerous is it around me), not how relevant a character is.
- **The Significance Manager plugin** was not used: one timer over a small registry (about 40 characters) needs no plugin, and the subsystem works the same on a listen host and on clients.
- **Mesh defaults in the constructors** (card item 3) were already done (OPT-ANI-001). The tier now sets them at runtime too, so a Blueprint override no longer matters for tick option and interval.

## Tests

New:
- `Awaken.Relevance` (5): row boundaries (inclusive, Dormant beyond Far); player and corpse rows never stop the pose; a player's pose slows with distance, one change event per tier, footstep gate; a destroyed actor is dropped on the next pass; a corpse registers itself on BeginPlay, slows its bones far away and leaves on EndPlay.
- `Awaken.AI` "Relevance tiers (FIX-10, D6)": an AI is registered with the relevance owner, Dormant stops movement and pose ticks and footsteps, the Dormant-to-Near wake turns them back on with the Near net rate, one change event, and a dead AI leaves the table.
- `Awaken.Coop.Relevance.Players` (PIE host + 2 guests): every machine registers every player body; the local body is Near at full rate; a guest measures the host's body from its own view only (Medium after the host moves 80 m); the host measures a guest from the nearest other player.

Results (one editor process per area; editor build passes, 0 warnings):

| Area | Result |
|---|---|
| Coop | 10/10 pass, including the new test |
| Relevance | 0/5 marked passed; **no failed check**. Every test fails only on the logged content errors of the fixture world (no difficulty profiles: ensure in `DifficultySubsystem.cpp:111`; no survival tuning asset). |
| AI | 0/14 marked passed, no failed check; same content errors as above (the fix pass's 13/13 ran with foreign log errors suppressed). |
| Harvest | 4/11 (the math tests pass); the world tests fail on the same content errors only, no failed check. |
| Audio | 7/11; Adapters, Mix.Engine, Settings.Volumes and World.Release fail on logged content errors only (no failed check). |

The content errors go away once the editor steps of `FIXPASS_EDITOR_CHANGES.md` sections 2 and 3 are done.

## Risks and checks

- A far character on the host has a stale pose when not drawn. Host gameplay reads no bones (Appendix C 14), and combat hits come from capsules and sweeps.
- A remote player at Medium or Far looks choppier. Tune `playerTierSettings` after a real-mesh test (editor note section 14).
- The Dormant to Near wake of an AI is tested (movement and pose resume).

## Not measured

The P3 scene (200 far enemies) and scenes A to D need the editor (`FIXPASS_EDITOR_CHANGES.md` section 14). The AI's cost per tier is unchanged from FIX-3. The new saving is in player and corpse poses on every machine and in a client's far AI poses.
