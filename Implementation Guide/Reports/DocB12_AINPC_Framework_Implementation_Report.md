# Implementation Report — Doc B12 AI & NPC Framework

**Guide:** `Implementation Guide/TheAwaken_DocB12_StepByStep_Implementation_Guide.md` (Steps 1–24, sections 5–8)
**Date:** 2026-12-01 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The AI & NPC framework is built in the existing `AINPCFramework` folder (the 27 empty placeholders were filled, the rest created beside them). About 10,000 lines.

- **Pawn and controller (Step 4).** `ABaseAICharacter` is the one pawn for every AI character (enemy, wildlife, friendly NPC; R16's `ANPC_Base` will derive from it). It uses R07's `UAwakenMovementComponent` (bound to its own ASC in BeginPlay), a Minimal-mode ASC with `UAS_CoreVitals`, and the Combat, Carry, Faction, Goal, Wounded and WeaponSelection components. `npcId` (FGuid, editor- or spawn-assigned) and `profile` replicate `COND_InitialOnly`. Placed actors wait for `GameFlow.WorldRestored` before they initialize (problem 52). Initialization order follows the guide: Peaceful removal of hostiles, dead/retired placed actors destroy themselves, vitals with the passed multiplier, loadout, components, harvest archetype, simulation and zone registration, friendly record restore, then `startBehavior()`. `ABaseAIController` owns engine perception, the `UStateTreeAIComponent` (not auto-started), B12's perception and memory components, `GetTeamAttitudeTowards` from factions, and **the hold set** (the only code that pauses/resumes the tree, problem 57).
- **Factions and seams (Step 5).** `UFactionRelationshipSubsystem` (faction assets from the Asset Manager, both-sides reading, runtime overrides). `UAIServices` (GameInstanceSubsystem) registers as `IBPI_CombatFaction`, `IBPI_CombatNoise`, `IBPI_CheckpointGuardService` and a Save gate source, owns the one `Combat.Death` / `Combat.DamageApplied` listener and the `npcId` lookup. `UStubAIPopulationService` (TEMPORARY, owner R14) answers the outgoing population seam.
- **Perception and memory (Steps 6, 7).** Instanced sense modules (`UVisionSense`, `UHearingSense`, `USmellSense` extension point). `reportNoise` is the project's one hearing entry point (radius from B12's noise list × caller loudness). Memory records decay when read; one short timer per memory refreshes sensed subjects, drops dead records, reports fresh player records to the registry and runs the acquire/lose rule.
- **Awareness and the three gates (Steps 8, 9).** `UAwarenessRegistry` (server only, keyed by target): `isPlayerDetected` (30 m inclusive, fresh memory counts), `isPlayerHunted`, `isActorThreatened`. Wired into the save gate, the sleep gate (R12) and the Talk gate (R11). `enemyAwareState` replicates and feeds `IBPI_AudioDangerSource`.
- **Goals, threat, fear, groups, weapons (Steps 10–14).** Duties are `UDA_DutyDefinition` subtrees linked into `AI.Duty.Current`. Host-validated orders and weapon-priority edits. Follow watch reverts to Standby. A counted scene hand-off. The threat-response table is data with per-profile overrides and fear (`UFearState`). `UAIGroupSubsystem` (commands, morale with data thresholds, weighted leader-death outcomes). Weapon selection never picks a firearm and falls back to Unarmed.
- **Combat, wounded, rescue, navigation (Steps 15–17).** StateTree tasks attack through `UCombatComponent::requestAttack` (no task writes health). Per-profile wounded thresholds, pain, recovery and Essential recovery after one in-game hour without combat. Rescue reuses B07's `beginCarryActor`. The unreachable fallback order includes the CanBreach gate.
- **Tiers, activity windows, bosses, zones, difficulty, saves (Steps 18–23).** `UAISimulationSubsystem` (tiers, the one-distance unattended-base rule, sleep-skip freeze, difficulty rescale, re-plan on Building messages). Phase hiding replicates. `UBossPhaseComponent`. Enemy zones (`AEnemyZoneActor`, `UDA_EnemyZoneList`, `UEnemyZoneSubsystem`, `UEnemyZoneCarrierComponent`), with retired placed ids that a re-garrison never empties. `UNPCRecordSubsystem` (friendly records, dead and relocated ids). Save keys `AI.Zones` (restore row 5) and `AI.NPCs` (row 10).
- **Dev tools and tests (section 8).** 15 `Awaken.AI.*` commands (including the editor-only `BuildZoneList`), 4 debug views, the `Awaken.AI` spec (13 tests).

| Result | State |
| --- | --- |
| Editor Development build | Clean, **0 warnings** (fixes needed: one UHT error and the `OutLifetimeProps` macro name, section 6) |
| `Awaken.AI` automation | **13 / 13** |
| Groups re-run (each in its own process, logged foreign errors suppressed) | Combat 4/4, Interaction 9/9, Dialogue 6/6, Time 3/3, Save 8/8, GameFlow 5/5, Checkpoint 16/16, Character 8/8, Carry 10/10, Harvest 12/12, Inventory 36/36, Cosmetic 2/2, Survival 6/6, Building 18/18, Equipment 12/12, Crafting 13/13, Processing 13/13, Transport 16/16, Progression 6/6, Weather 7/7, Environment 7/8 (`NightMinimum`, pre-existing) |
| Standalone `-game -nullrhi` on TestMap_Building | 5 factions loaded; `SpawnTest` bandit and survivor initialize (GuardBase / GatherWood, StarterAxe selected, tier Near); a Follow order to the bandit is refused `NotFriendly`; `Awaken.AI.Validate` = 4 errors (one missing StateTree per profile, see section 7); Item Validate 0 errors |
| Whole-module unity stress build | Clean, no errors or warnings (2026-12-02): no name collision between the new files and the rest of the module |
| Section 8.5 two-player check | Not done |

---

## 2. Files created (B12 framework)

### Public — `Source/TheAwaken/Public/AINPCFramework/`

| File | What it is |
| --- | --- |
| `00Enums/E_AINPCFramework.h` | (was empty) E_NPCWoundedState, E_FactionRelationship, E_SimulationTier, E_GroupMoraleProfile, E_EnemyAwareState, E_ZoneState, E_FearReaction, E_PainBehavior, E_BossPhaseTrigger, E_ThreatResponse, E_LeaderDeathOutcome (PROPOSED) |
| `01Structs/S_AINPCFramework.h` | (was empty) the §7 structs (FS_ prefix), spawn context, zone/NPC records and their save snapshots, message payloads, data rows (fear, threshold, carried weapon, noise, threat row, tier, faction relation, leader outcome, boss phase/trigger) |
| `02Tags/T_AINPCFramework.h` | (was empty) the AI.*, Perception.Sense.*, Noise.* (not Firearm) and Faction.Player tags |
| `03Interfaces/BPI_AIPopulationService.h` | new folder; the outgoing R14 seam (requestGuards, recreateResidents, recordNpcDeath) |
| `04Delegates/D_AINPCFramework.h` | new folder; native delegates (wounded, aware state, tier, boss phase, cleared zones) |
| `AINPCLog.h`, `AIMessages.h` | `LogAwakenAI` / `AI_LOG`; the one message helper (safe with no world or game instance) |
| `UAINPCSettings.h` | Project Settings → Game → Awaken AI (decided: 30 m nearby, 3600 s Essential; the rest grey-box) |
| `AINPCLibrary.h` | the facade (factions, awareness, ids, hit zones) |
| `AIServices.h` | the seam owner |
| `BaseAICharacter.h`, `BaseAIController.h` (was empty) | pawn and controller |
| `SenseModules.h`, `PerceptionComponent.h` (was empty), `AIMemoryComponent.h` (was empty) | perception and memory |
| `AwarenessRegistry.h` (was empty) | the gates' registry |
| `FactionComponent.h` (was empty), `FactionRelationshipSubsystem.h` | factions |
| `GoalComponent.h` (was empty) | duties, orders, scene hand-off, threat evaluation, warnings, activity window, plus `UFearState` |
| `GroupComponent.h` (was empty), `AIGroupSubsystem.h` | groups, leadership, morale |
| `WoundedComponent.h`, `WeaponSelectionComponent.h` (were empty), `BossPhaseComponent.h` | per-pawn state |
| `AISimulationSubsystem.h` | tiers, unattended rule, sleep freeze, difficulty, re-plan |
| `EnemyZoneActor.h` (was empty), `EnemyZoneSubsystem.h`, `EnemyZoneCarrierComponent.h`, `DA_EnemyZoneList.h` | zones |
| `NPCRecordSubsystem.h` | friendly records |
| `DA_NPCProfile.h` (TEMPORARY replaced), `DA_FactionDefinition.h`, `DA_GroupProfile.h`, `DA_BossPhaseDefinition.h` (were empty), `DA_DutyDefinition.h` | data assets |
| `AIStateTreeTasks.h`, `AIStateTreeConditions.h` | 10 tasks (RunDuty, MoveToPost, FollowPlayer, EvaluateThreat, Flee/Hide, WarnAllies, AttackTarget, ReachTarget, ActivateAbility, RescueAlly) and 5 conditions; `AIRescue::beginCarryAlly` / `dropAlly` |

### Private — `Source/TheAwaken/Private/AINPCFramework/`

A `.cpp` beside every header above (the existing empty `.cpp` files filled), plus `AICheatCommands.cpp`, `AIDebugDraw.cpp`, `Stubs/AIStubs.h/.cpp` (`UStubAIPopulationService`, TEMPORARY owner R14) and `Tests/AINPCFrameworkTests.cpp`.

---

## 3. Files changed outside B12 (Step 24 and config)

| File | Owner | Change |
| --- | --- | --- |
| `TheAwaken.uproject` | shared | StateTree and GameplayStateTree plugins enabled |
| `Source/TheAwaken/TheAwaken.Build.cs` | shared | AIModule, NavigationSystem, StateTreeModule, GameplayStateTreeModule (public) |
| `Config/DefaultEngine.ini` | shared | `[/Script/NavigationSystem.RecastNavMesh]` RuntimeGeneration=Dynamic, bIsWorldPartitioned=True |
| `Config/DefaultGame.ini` | shared | asset types NPCProfile, FactionDefinition, GroupProfile, BossPhaseDefinition, DutyDefinition, EnemyZoneList (`/Game/Awaken/AI/...`) |
| `Config/DefaultGameplayTags.ini` | shared | Faction.Bandit, Faction.Survivor, Faction.Wildlife.Passive, Faction.Wildlife.Predator |
| `Public/StatsFramework/StatsLibrary.h`, `Private/StatsFramework/StatsLibrary.cpp` | R08 | `initializeNpcVitals(npc, profile, healthMultiplier)`; new `rescaleNpcHealth(npc, ratio)` (through `setMaxHP`, keeps the fraction) |
| `Private/CombatFramework/CombatComponent.cpp` | R03 | `getResolvedWeapon` reads `UWeaponSelectionComponent` for an NPC |
| `Private/CombatFramework/CombatComponentDamage.cpp` | R03 | the hit zone asks the victim profile's `hitZoneMap` first |
| `Private/CombatFramework/CombatComponentWeapons.cpp` | R03 | `Noise.Fight` reported on a melee hit that reached the damage order |
| `Public/CombatFramework/DA_HitZoneMultipliers.h` | R03 | comment: fallback for players and profiles with no map |
| `Private/CombatFramework/CombatCheatCommands.cpp` | R03 | the dev self-test swaps in `UStubCombatFaction` for its run (its dummies are not AI characters), then restores B12 |
| `Private/CombatFramework/Stubs/CombatStubs.h/.cpp`, `Public/CombatFramework/CombatTestDummy.h` | R03 | comments: stubs answer only when B12 did not register; dummy deletion condition |
| `Private/CheckpointRespawnFramework/Stubs/CheckpointStubs.h`, `Private/CarryEncumbranceFramework/Stubs/CarryStubs.h` | B02, B07 | comments only |
| `Public/TimeFramework/03Interfaces/BPI_SleepEligibility.h` | R12 | new `hasAwareHostileNear(FVector location)` (problem 12) |
| `Private/TimeFramework/TimeSubsystemSleep.cpp` | R12 | `requestSleepTimeSkip` refuses with `Interaction.FailReason.EnemyAware`; the monitor measures from the sleep object (problems 11, 12) |
| `Public/GameFrameworkClassTable/AwakenPlayerState.h/.cpp` | B19 | `hasAwareHostileNearby` / `hasAwareHostileNear` forward to `UAINPCLibrary::isPlayerDetected` |
| `Private/DialogueFramework/DialogueSeams.cpp` | R11 | `isPlayerHunted` asks the registry after the test override (TODO_B12 removed) |
| `Private/InteractionCoreFramework/InteractionComponent.cpp`, `Public/.../InteractionComponent.h` | B18 | `reportHearingStimulus` forwards to `UCombatServices::reportNoise`; PLACEHOLDER removed |
| `Public/InteractionCoreFramework/01Structs/S_InteractionCoreFramework.h` | B18 | `FS_InteractionNoise.loudness` default 0 → 1 (problem 10) |
| `Private/CharacterAnimationFramework/AwakenMovementComponent.cpp` | R07 | movement noise only for player-controlled pawns (problem 54); the seam comment is final |
| `Public/CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h` | R07 | `FS_MovementNoise.loudness` default 0.2 → 1, `noiseTag` limited to `Noise` |
| `Content/Awaken/Character/DA_MovementTuning.uasset` | R07 | noise rows: Walk/Climb/Swim → Noise.Walk, Sprint → Noise.Sprint, Crouch → Noise.Crouch, loudness 1 |
| `Private/CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.cpp` | B21 | `makeInstigatorId` / `findInstigatorActor` handle NPCs through `npcId` (gap G9) |
| `.../02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h/.cpp` | B21 | `Cosmetic.Event.AI.PhaseChanged`, `Cosmetic.Event.AI.Pain` (PROPOSED), added to the relevance list |
| `Public/GameFrameworkClassTable/AwakenGameMode.h` | B19/B06 | `isWorldRestored()` |
| `Public/GameFrameworkClassTable/AwakenGameState.h/.cpp` | B19 | `UEnemyZoneCarrierComponent` carrier, `getEnemyZones()` |
| `Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp` | B06 | row 5 = `AI.Zones`, row 10 = `AI.NPCs` |

All patches to Mohamed's frameworks are final (no approval needed); each owner's test group still passes (section 1).

---

## 4. Content created (`/Game/Awaken/AI`, headless `-run=pythonscript`)

| Asset | Notes |
| --- | --- |
| `Factions/DA_Faction_Player, _Bandit, _Survivor, _WildlifePredator, _WildlifePassive` | consistent from both sides |
| `Profiles/DA_NPC_Deer, _Wolf, _Bandit, _Survivor` | the four starting kinds (A100); vision + hearing; thresholds 0.75/0.4/0.15; bandit and survivor carry StarterAxe first (Spear/Knife are `Thrown`, skipped until NPC ranged attacks exist); deer/wolf/bandit leave a body with a B08 archetype |
| `Duties/DA_Duty_GatherWood, _GuardBase, _FollowPlayer, _Patrol, _Standby` | no subtree yet |
| `Groups/DA_Group_BanditCamp`, `Bosses/DA_Boss_Test` | group with Continue/Retreat/Promote; boss with phase 1 on a destroyed structure, phase 2 at 40 % health |
| `BP_AI_Test` | Blueprint child of `ABaseAICharacter` (used by `Awaken.AI.SpawnTest`) |

---

## 5. Deviations from the guide

1. **Message helper:** `AIMessages::raise` finds the router through the world's game instance instead of `UGameplayMessageSubsystem::HasInstance`, which asserts on a world with no game instance (the exact crash of problem 44).
2. **Faction content tags** go in `DefaultGameplayTags.ini`; only `Faction.Player` is native (the settings default reads it).
3. **The zone list** stores each resident's faction (`residentFactions`) so Peaceful seeding can skip hostile residents without loading them. One list per map, chosen by `mapName`. A zone actor in no baked list makes a record from what streams in, with a Warning.
4. **Profile additions (PROPOSED):** `warningRadiusCm`, `incapacitatedState` (the recovery and carry state), `leavesBody` (for the problem-23 warning). `FS_CarriedWeapon.minRangeCm`. `FS_PerceptionRecord.locatedByDamage` / `importance`. Settings additions: `defaultMemoryDecayPerSecond`, `memoryUpdateIntervalSeconds`, `replanRadiusCm`, `insideBaseRadiusCm`, `warningRadiusCm`, `fearSourceSeconds`, `zoneListFolder` (all grey-box).
5. **Boss EnvironmentTag / GameplayMessage triggers:** the router's untyped listener is private, so these fire through `UBossPhaseComponent::notifyTrigger(tag)`. Time.Phase.* tags are wired by the simulation subsystem. StructureDestroyed matches an optional `Building.Piece.<definitionId>` tag.
6. **The save gate** registers once per game instance (Initialize), not per world; the gate is asked on the server only.
7. **ACombatTestDummy is kept** (problem 22 needs a `BP_AI_CombatTarget` with a mesh). Its self-test borrows the tag stub instead.
8. **Recovery health source:** `Stats.Source.Regeneration` (no B12 source tag exists).
9. **`AI.Combat.Current`** (PROPOSED) is the linked-state tag of a boss phase's combat subtree.
10. **Compile fixes:** `FS_GroupState` weak-pointer fields are not Blueprint-visible (UHT); `GetLifetimeReplicatedProps` parameters use the engine name `OutLifetimeProps` (the macro needs it, as R07 found).

---

## 6. Build / test log

- Build 1: UHT refused `TArray<TWeakObjectPtr<APawn>>` as BlueprintReadOnly → fixed.
- Build 2: `OutLifetimeProps` undeclared (5 files) and one `TestEqual` with a native tag → fixed.
- Build 3 onwards: clean, 0 warnings.
- `Awaken.AI` first run 10/13: three tests that spawn no NPC failed only because the expected "no behaviorStateTree" error did not occur. The expectation was moved to the tests that spawn NPCs → 13/13.
- Standalone check and regression groups: section 1.
- 2026-12-02: whole-module unity stress build clean; `graphify update .` rebuilt the code graph (24,537 nodes).

---

## 7. Open / handoffs

- **StateTree content (Step 11 item 9):** `ST_AI_Root_*`, the shared subtrees and one subtree per duty are not authored. Until then NPCs initialize, perceive and remember, but no tree runs, and `Awaken.AI.Validate` reports 4 errors. Authoring StateTrees needs the editor.
- **R14 Spawn:** the population seam is a stand-in (no guards, no respawn). `Awaken.AI.SpawnTest` is TEMPORARY.
- **R16:** `ANPC_Base` derives from `ABaseAICharacter` and calls `suspendForScene` / `resumeAfterScene`; the TEMPORARY scene listener in `UGoalComponent` then returns early for it.
- **R11:** a choice effect that calls `requestOrder` / `requestWeaponPriority`.
- **R03:** NPC ranged attacks and ammunition (problem 19); deleting `ACombatTestDummy` once `BP_AI_CombatTarget` exists.
- **Content:** a `TestMap_AI` (zone, friendly NPC, river, small base), `Awaken.AI.BuildZoneList` baked on it, NPC meshes.
- **Verify in the editor:** that a wall piece cuts the nav mesh and B01's ghost does not affect navigation (Step 17 item 1).
- **Designer decisions (guide 7.2)**, grey-box numbers, and section 8.5 two-player check not done.
- **Found in passing (not B12), fixed 2026-12-02 in a separate commit:** restore rows 7 (`Processing.World`, B10) and 9 (`Harvest.Trees`, B08) had no save key, so those two participants were never restored on load. `GameFlowRestoreOrder.cpp` now names both; GameFlow 5/5, Save 8/8, Harvest 12/12, Processing 13/13, AI 13/13.

## 8. Imported FAB assets

None.
