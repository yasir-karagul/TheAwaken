# The Awaken — Implementation Guide: AI & NPC Framework (Doc B12)

Step-by-step build guide · Unreal Engine 5.8 · Written from Doc B12 (with every amendment up to R04-R08-IG31) and the documents it touches · Code follows Doc02 §20 · Version 2: checked against the TheAwaken project source (branch yasir, after Doc R07) and the UE 5.8 engine headers, then corrected after an independent review (init order against the World restore, killed placed actors staying dead, the one hold set, compile fixes in the StateTree and registry code)

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UAISimulationSubsystem` (.h/.cpp) | Message listeners capture a weak `this`; unregistering goes through a cached router (`listenerRouter`). A listener can no longer run on a destroyed subsystem. | SIM-AI-001 |
| `UAIMemoryComponent::shutDownForDeath`, `BaseAICharacter::handleDeath` | A dead AI turns off perception and its memory timers; `ensureTimer` and `evaluateTarget` return early when the owner is dead. | SIM-AI-003 |
| `BaseAICharacter::BeginPlay` | On authority, an AI that is not waiting for the spawner and has no valid `npcId` gets a new one, with a Warning. | SIM-AI-002 |
| `FS_TierSettings`, `UAINPCSettings` | New tier columns: `actorTickInterval`, `movementTickEnabled`, `movementTickInterval`, `poseTickEnabled`, `poseTickInterval`, `skipPoseWhenNotRendered`, `footstepsEnabled`. Starting values per tier are set in the settings constructor. | D6, FIX-3, FIX-10 |
| `UAISimulationSubsystem::registerAI`, `applyTier` | The tier is picked and applied at registration. `applyTier` sets the net rate, actor and controller tick intervals, movement tick, mesh tick option and footsteps (`BaseAICharacter::setFootstepsAllowed`). | D6 |
| `BaseAICharacter` constructor | Body mesh `OnlyTickMontagesWhenNotRendered` and update rate optimisations. | OPT-ANI-001 |
| `AIStateTreeTasks` ReachTarget | The path query runs at most every `pathRequeryIntervalSeconds` (0.5 s) or when the target moved more than `pathRequeryDistanceCm` (200). The last result is kept; the breach trace runs only on query ticks. | FIX-8 |
| `isBaseTarget`, `baseTargetCacheSeconds` | Uses `UBuildingSubsystem::hasPlayerBasePieceWithin` and a per-post cache (1 s). | FIX-8 |
| Piece messages (`queuePieceChange`, `flushPieceChanges`) | Building piece messages are queued and handled next tick: one replan per AI per frame and one boss `onStructureRemoved` per frame, instead of one per piece. | FIX-8 |
| `UAISimulationSubsystem` (tiers), `BaseAICharacter` | FIX-10: the tier comes from `URelevanceSubsystem` (B19), the one relevance owner. `registerAI` registers the AI there (kind `AI`, same `UAINPCSettings` rows) and applies the AI row; `onRelevanceTierChanged` applies a change. `updateTiers` runs one relevance pass plus `updateUnattendedRules`; the AI timer (`tierUpdateIntervalSeconds`) now runs only the unattended-base rule. `unregisterAI` (death, stream-out) also leaves the relevance table. `setFootstepsAllowed` / `areFootstepsAllowed` removed: the footstep gate reads the row through `URelevanceSubsystem::areFootstepsAllowed`. A client registers each AI in `BeginPlay` and applies the pose columns from its own view. Test: `Awaken.AI` "Relevance tiers (FIX-10, D6)". | FIX-10, D6 |

---

## 1. How to use this guide

This guide turns Doc B12 into an ordered build. It changes no design decision. Where the documents are silent, contradict each other or carry stale text, section 2 says so. Anything the guide has to invent is marked **PROPOSED (guide)** so it can be logged in the Index (Doc00 7.3). The guide was checked against the project source: where the project already holds a class, a folder, a property, a seam or a tag, the guide uses it and says so. Section 2.1 lists what exists and what does not.

Every step has four parts: **Goal**, **Build**, **Code** (only where the spec leaves room for mistakes) and **Done when**. Steps run in dependency order, so each one can be compiled and tested before the next begins. Spec sections are cited as (3.5) for Doc B12 and (Doc R03 3.7) for other documents.

**Conventions used in every code block**

- Doc02 §20: camelCase for every variable, parameter and function; no b prefix on booleans; enum values in PascalCase; the prefixes E\_, FS\_, UBPI\_/IBPI\_, FD\_, T\_ and UDA\_; braces as in 20.4 (`){` on one line, `}` alone on its line, `}else{` joined, braces always).
- The spec writes names in PascalCase (IsPlayerDetected, EvaluateThreatResponse, HitZoneMap, BehaviorStateTree, bIsPlayerAssigned). In code they are camelCase without the b prefix (isPlayerDetected, evaluateThreatResponse, hitZoneMap, behaviorStateTree, isPlayerAssigned). Spec structs S\_X become FS\_X (Doc02 20.2).
- Names that Unreal defines keep their exact spelling (Doc02 20.5): BeginPlay, OnPossess, GetLifetimeReplicatedProps, StartLogic, PauseLogic, ResumeLogic, SendStateTreeEvent, EnterState, Tick, ExitState, TestCondition, OnTargetPerceptionUpdated, ReportNoiseEvent, GetTeamAttitudeTowards and the like. They are marked *engine name* where they first appear.
- There is no new module. All code goes in the existing module TheAwaken, in the folder AINPCFramework (under Public/ and Private/), with the export macro THEAWAKEN\_API. Do not add a Build.cs or a second module.
- Awaken.Net.Emulate (Doc B20) is not built yet. Wherever this guide says "a bad network", use the engine's own commands on the client: Net PktLag=100 and Net PktLoss=5.
- Engine calls marked **verify** were checked against the UE 5.8 headers installed on this machine (C:\Program Files\Epic Games\UE\_5.8). Check the exact signature again if the engine is updated.

## 2. Read this first: problems found in the documents

I read B12 together with Doc00, Doc02, the Tag Registry and the documents it touches (B01, B02, B03, B07, B08, B11, B13, B14, B18, B21, B22, R01, R03, R04, R05, R07, R08, R09, R11, R12, R13, R14, R16, R17). These are the points where building from B12 alone would go wrong. **Stale** and **Naming** rows are small text fixes. **Gap** rows are filled by a proposal in this guide. **Open** rows need a decision from the designer or another framework owner. **Project** rows come from the check against the project source: the code already holds something that the spec would have created again, or differs from what the spec assumes. **Conflict** rows are two documents that disagree. **Risk** rows are network, timing or engine risks, each handled in the step named.

| # | Type | What the documents say | What this guide does |
| --- | --- | --- | --- |
| 1 | Project | B12 §17 lists the files to create. The project already has the folder AINPCFramework with 27 empty placeholder files (16 headers, 11 sources) and one TEMPORARY header, DA\_NPCProfile.h, whose fields Stats and Ability & Action already read: maxHP, armor, usesStamina, essential, canDodge, canBlock, abilityLoadout, vitalsDefinition | Fill the empty files and create the rest beside them (Step 1). The real UDA\_NPCProfile keeps those eight field names exactly, so UStatsLibrary::initializeNpcVitals and UAbilityLibrary::grantNpcLoadout compile unchanged (Step 3) |
| 2 | Gap | §4 names no pawn class. §2 says the per-NPC systems are "Character/AIController-owned components". Doc R16 owns the friendly NPC base actor ANPC\_Base, and R16 says hostile creatures and wildlife are B12's. The NPCFramework and SpawnFramework folders hold only empty placeholders | PROPOSED (guide): ABaseAICharacter, the pawn every AI-driven character uses (enemy, wildlife, friendly NPC). R16's ANPC\_Base derives from it and adds the Talk hand-off and the barks. Until R16 is built, friendly NPCs are Blueprint children of ABaseAICharacter (Step 4) |
| 3 | Gap | §2 does not say which component lives on the pawn and which on the controller | PROPOSED (guide): the server-only decision state (engine perception, StateTree, UPerceptionComponent, UAIMemoryComponent) lives on ABaseAIController. Everything another framework must find from the actor, and everything that is saved or replicated (faction, goal, group, wounded state, weapon selection, boss phase), lives on the pawn (section 3.1) |
| 4 | Gap | 3.23 stores zone residents as ids (Doc02 19.3), and R16 3.3 gives friendly NPCs an NPCId (GUID). Enemies have no id field anywhere, and FS\_HitReport says "an NPC has no stable id accessor until Doc R16 names one". UCosmeticEventSubsystem::makeInstigatorId returns an empty GUID for NPCs for the same reason | PROPOSED (guide): one field, npcId (FGuid), on ABaseAICharacter, for every AI character. Kind 1 (editor-assigned) for placed actors, kind 2 (assigned at creation) for spawned ones. R16's NPCId is this field. An editor check fails on an empty or duplicate id (Step 4). B21's makeInstigatorId reads it (edit, section 7.1) |
| 5 | Naming | The spec uses S\_ for structs, b prefixes (bIsPlayerAssigned) and PascalCase field names (HitZoneMap, BehaviorStateTree) | FS\_ structs, isPlayerAssigned, hitZoneMap, behaviorStateTree (Doc02 20.1, 20.2) |
| 6 | Project | The faction seam already exists: IBPI\_CombatFaction (isFriendlyNpc, isEnemy), registered in R01's seam registry. UStubCombatFaction answers from an Actor Tag "Awaken.FriendlyNpc". Combat calls it at step 1 (players cannot damage a friendly NPC) and step 5 (enemy damage multiplier) | B12 implements IBPI\_CombatFaction in UAIServices and registers it (Step 5). The stub stays in Combat for builds where B12 is not initialized |
| 7 | Gap | Combat's isEnemy has no definition in B12. B02 3.2 counts hostile wildlife predators as enemies, and 3.22 counts only factions that are Hostile or AtWar toward the Player faction | isEnemy(actor) is true when the actor's faction relation toward the Player faction is Hostile or AtWar. isFriendlyNpc(actor) is true when it is Friendly or Allied and the actor is an AI character (Step 5) |
| 8 | Project | The noise seam already exists: IBPI\_CombatNoise::reportNoise(location, loudness, noiseTag, instigator) behind UCombatServices::reportNoise, with UStubCombatNoise logging PLACEHOLDER. Combat (firearm shot) and R07 (movement noise, reportMovementNoise) call it. UInteractionComponent::reportHearingStimulus (B18 3.9) logs its own PLACEHOLDER line and calls nothing | B12 implements IBPI\_CombatNoise and registers it: that is the one hearing entry point of the project (Step 6). B18's static placeholder forwards to UCombatServices::reportNoise (one-line edit, Step 6). R07's open item "which noise seam B12 uses" is answered: the existing one |
| 9 | Gap | A87 item 82 lists the loud and quiet player actions and says the radii are data, owned by B12. Only one tag exists, Noise.Firearm (declared by R03, PROPOSED). R07's movement noise rows have an empty noiseTag "until B12 names them" | PROPOSED (guide) names: Noise.Walk, Noise.Crouch, Noise.Sprint, Noise.Fight, Noise.Build, Noise.Break, Noise.ItemDropped. Climbing uses Noise.Walk (A117). Noise.Firearm stays declared by R03. The radius of each tag is one row of B12's noise list (Step 6) |
| 10 | Conflict | B12 A87 says the radii are B12's data. The callers already pass a loudness from their own data (FS\_InteractionNoise.loudness, R07's DA\_MovementTuning, R03's firearmNoiseLoudness). The project defaults are not 1: R07's rows default to 0.2 and FS\_InteractionNoise.loudness to 0, so an interaction noise would never be heard | The heard range is radius(tag) × loudness. B12's list holds the radius; the caller's loudness is a multiplier. Set the existing rows' loudness to 1.0, and the data check fails on a row that has a noiseTag and a loudness of 0 or less. A tag missing from the list is logged once and not heard (Steps 3, 6) |
| 11 | Project | The aware-hostile gates already have three call sites: the sleep gate (UTimeSubsystem::onSleepMonitor → IBPI\_SleepEligibility::hasAwareHostileNearby on AAwakenPlayerState, which returns false), the save gate (IBPI\_SaveGateSource, whose comment reads "B12: isPlayerDetected → EnemyAware") and the Talk gate (FDialogueSeams::isPlayerHunted, which returns false). The sleep gate is only half there: UTimeSubsystem::requestSleepTimeSkip never asks hasAwareHostileNearby, so a hunted player can register and is only cancelled later by the monitor | B12 fills all three (Step 8): AAwakenPlayerState::hasAwareHostileNearby forwards to isPlayerDetected, UAIServices registers as a save gate source, and FDialogueSeams::isPlayerHunted asks the registry. No caller invents its own rule. PROPOSED edit to R12: requestSleepTimeSkip refuses with Interaction.FailReason.EnemyAware when hasAwareHostileNearby(player) is true (Step 24, 7.1) |
| 12 | Gap | 3.22: the sleep gate is measured from the sleep object (A106, XQ-S3-14). IBPI\_SleepEligibility::hasAwareHostileNearby takes no location, and Time calls it on the PlayerState although it already holds sleepObjectLocation | isPlayerDetected takes an optional reference location. PROPOSED edit to R12: pass the sleep object's location (a new interface function hasAwareHostileNear(location), section 7.1). Until R12 changes, the PlayerState answers from the pawn, which is within the sleep register radius anyway |
| 13 | Gap | 3.22's registry is "per player". 3.21 says an Essential NPC recovers only with "no aware hostile within the nearby distance". Enemies also target friendly NPCs. A per-player registry cannot answer either | PROPOSED (guide): UAwarenessRegistry is keyed by target actor, players and NPCs alike. isPlayerDetected and isPlayerHunted read the player's entry; the Essential rule reads the NPC's own entry (Step 8) |
| 14 | Project | The music already reads enemies through IBPI\_AudioDangerSource (getDangerLevel returns E\_AudioDangerLevel Idle, Aware or Fighting; getDangerWeight). Its comment says "Doc B12 3.11a replicates the two values" | ABaseAICharacter implements IBPI\_AudioDangerSource from the replicated enemyAwareState (Step 9). B12 owns its own enum E\_EnemyAwareState (the same three values) and maps it, so Audio's enum is not reused as AI state |
| 15 | Project | UStatsLibrary::initializeNpcVitals multiplies maxHP by UDifficultySubsystem::getEnemyHealthMultiplier for every NPC, friendly ones too, and nothing rescales health when the difficulty changes. R14 3.7 says Spawn passes the multiplier in the spawn context and B12 applies it at spawn and on a change, keeping the health percentage | PROPOSED edit to R08: initializeNpcVitals takes the multiplier as a parameter. B12 passes the context value (or the Difficulty value when there is no context) for enemies and 1 for everyone else, and rescales living enemies on Difficulty.Changed (Step 22) |
| 16 | Project | UAbilityLibrary::grantNpcLoadout already grants the profile's abilityLoadout, denies Action.Dodge and Action.Block when canDodge or canBlock is false, and binds the carry cancel (R04-R08-IG31: a carrying NPC cannot dodge or block) | Call it from Step 4. Nothing new in B12 |
| 17 | Project | Hit zones: UDA\_HitZoneMultipliers::fallbackBoneZones is used for every target "until Doc B12 adds HitZoneMap to DA\_NPCProfile". The zone is looked up in CombatComponentDamage.cpp | hitZoneMap on the profile (Step 3). PROPOSED edit to R03: the damage order asks the victim's profile first and falls back to the shared table (Step 15) |
| 18 | Project | UCombatComponent::getResolvedWeapon returns the Unarmed entry for every NPC: "Doc B12 will pick an NPC's weapon through its own component later" | PROPOSED edit to R03: an NPC's weapon is UWeaponSelectionComponent::getSelectedDefinition(), which itself falls back to Unarmed (Step 14) |
| 19 | Open | 3.12 checks "required ammunition" and durability, but R01 has no NPC inventory, and Combat's ranged path reads ammunition from the player's personal inventory (getAmmoCount through UPlayerInventoryComponent) | Version 1: an NPC's available weapons and their ammunition are data on the profile (carriedWeapons), with no durability. Ranged NPC attacks need an R03 edit for NPC ammunition. Until it is decided, enemies fight with melee and Unarmed only, and the selection skips a ranged entry with no ammunition (Step 14). Designer and R03 decide (7.2) |
| 20 | Open | Orders and weapon-priority edits come "through the Talk dialogue as host-validated requests" (3.5, R16 3.4, Doc02 19.6). Doc R11 has no node effect that sends one, and the project's Dialogue framework has none | B12 owns the host-validated request functions on the NPC: requestOrder and requestWeaponPriority (Step 10 and 14). R11 calls them from a choice effect, which is R11's to add (7.1). Until then the dev commands are the only caller |
| 21 | Open | A116: whether a friendly NPC may be given a firearm is not decided. PROPOSED: not in version one | FS\_WeaponPriorityList refuses every Firearm entry for every NPC, and the profile data check fails on one (Steps 3 and 14) |
| 22 | Project | ACombatTestDummy and Awaken.Combat.SpawnDummy are TEMPORARY: "Delete this class and the SpawnDummy command when the real NPC exists" | After Step 24, switch the Combat tests to a BP child of ABaseAICharacter, then delete the dummy (Step 24) |
| 23 | Project | UHarvestSourceComponent (B08) says "Doc B12 / R16 fill these values from their NPC profile". carriedWeaponItemId "B12/R16 set it when they arm the NPC". B08 destroys the victim only when it spawns a corpse: with no UHarvestSourceComponent or no harvest profile it logs "no corpse" and leaves the body (HarvestSubsystem.cpp) | The profile holds harvestArchetypeTag. ABaseAICharacter writes archetypeTag at spawn and carriedWeaponItemId whenever the selection changes (Steps 4 and 14). B12 does not destroy a body that B08 turns into a corpse (removeVictimOnCorpse). PROPOSED (guide): a dead AI character with no UHarvestSourceComponent is removed by B12 after the profile's bodyRemovalDelaySeconds (Step 4 item 9) |
| 24 | Project | Carry already supports actors: UCarryComponent::beginCarryActor(actor), with the actor implementing IBPI\_CarryableActor (getCarrySlotCost, getCarryLabel, onCarryBegan, onCarryEnded). The carry gate works on an NPC carrier (the Ability System Component on the pawn, no PlayerState needed). CarryStubs.h carries a stub carryable dummy for B07's own tests, owned by B08 and B12 | The wounded NPC implements IBPI\_CarryableActor. BeginCarryAlly calls beginCarryActor on the rescuer's own UCarryComponent (Step 16). The B07 stub stays for B07's tests |
| 25 | Stale | §10 lists Doc B07 as a listener of AI.Wounded "(carry eligibility)". B07 never listens to it: it asks getCarrySlotCost at the moment of the carry | The wounded NPC answers getCarrySlotCost (0 when it may not be carried). Fix B12 §10 |
| 26 | Gap | 3.9 calls the wounded ally "a Heavy carry-item". The project's carry has slot costs, not a Heavy class | PROPOSED (guide): woundedCarrySlotCost on the profile (default: every carry slot, UCarrySettings::carrySlotCount) (Step 16) |
| 27 | Conflict | R14 §6 says "Combat.Death — Spawn listens — removes zone residents". B12 3.19 and 3.23 say the zone record is B12's and B12 removes a resident when it dies | B12 removes the resident. R14 listens to AI.Zone.Cleared only, as R14 3.11 already says. Fix R14 §6 |
| 28 | Project | B02 already asks through IBPI\_CheckpointGuardService (isZoneClear(zoneId), requestGuards(...)), one interface for two owners (B12 zone records, R14 guards), with UStubCheckpointGuardService answering "every zone is clear, no guard spawns". zoneId is an FName in the checkpoint record | UAIServices implements the interface: isZoneClear from B12's zone record, requestGuards forwarded to R14 through B12's outgoing population seam (a stand-in that spawns nothing until R14 exists). zoneId stays an FName, unique per world, checked by the editor (Steps 5 and 21) |
| 29 | Gap | 3.19: "Enemies placed in the zone register as residents at BeginPlay." With World Partition (Doc02 D1, 18.1) the residents and the zone stream in separately, so a zone whose first two residents loaded and died would count as cleared, and B02 asks about zones that are not loaded at all (3.23) | PROPOSED (guide): the editor bakes each zone's placed resident ids into UDA\_EnemyZoneList (Awaken.AI.BuildZoneList). Unlike B02's Awaken.Checkpoint.BuildList, which iterates only loaded actors, it must see every placed actor, so it loads all actors first or refuses while cells are unloaded. The zone record is seeded from that list at world start, so it never depends on what is loaded. BeginPlay registration only links the loaded actor to the record (Step 21) |
| 30 | Gap | Nothing says what keeps a killed placed enemy dead. A placed actor comes back every time its cell streams in, and after every load | A killed placed resident's id is kept in a retired set that a re-garrison never empties (problem 56). The actor checks it when it initializes on the server and destroys itself. After a load, the zone restore also reconciles the actors already loaded (problem 52, Steps 4 and 21) |
| 31 | Gap | §11: base-cleared feedback "needs a replicated carrier for the cleared state". No carrier is named | PROPOSED (guide): UEnemyZoneCarrierComponent on AAwakenGameState, a replicated array of cleared zone ids, beside the Time, Weather and Difficulty carriers (Step 21) |
| 32 | Gap | §10: AI.Phase.Changed "needs the cosmetic channel for the VFX and Audio". No Cosmetic.Event.AI.\* leaf exists for it (only ThreatWarned and ZoneCleared, both declared by B21) | PROPOSED (guide): Cosmetic.Event.AI.PhaseChanged, declared by B21 (owner of the root), plus a replicated phase byte on the boss for the health bar markers (Step 20) |
| 33 | Gap | §8.2 has DA\_BossPhaseDefinition but no class runs it. §3.6 groups share state (S\_GroupState) but no object holds it. §3.13's tiers have no owner class | PROPOSED (guide): UBossPhaseComponent (pawn), UAIGroupSubsystem (world, server) and UAISimulationSubsystem (world, server) (Steps 13, 18 and 20) |
| 34 | Gap | 3.10: duties are "data-driven definitions, not one hardcoded AI class per duty". Nothing says how a duty reaches the StateTree | PROPOSED (guide): UDA\_DutyDefinition (a duty tag and the StateTree subtree that runs it). The NPC's root tree has one linked-asset state tagged AI.Duty.Current, and UGoalComponent swaps the subtree with AddLinkedStateTreeOverrides(stateTag, FStateTreeReference) (*engine name*, StateTreeComponent.h line 101 in 5.8), then leaves and re-enters the Duty state through a transition on AI.Event.OrderChanged, because the header promises no swap while the linked state is active (Steps 10 and 11) |
| 35 | Gap | Round 4: "An NPC inside a scene gives up control on Cinematic.SceneStarted and gets its stored duty back on Cinematic.SceneEnded", and the requests are counted (R16 3.2, R17 3.4). R16 owns the hand-off and is not built | UGoalComponent offers suspendForScene() and resumeAfterScene() with a count. ANPC\_Base (R16) will call them. Until then UGoalComponent listens to the two Cinematic messages itself (TEMPORARY, owner R16, Step 10) |
| 36 | Gap | Round 4 adds "ambient bark settings (voice tag, cooldown range, radius)" to the NPC profile. R16 4 names them AmbientVoiceTag, CooldownMin, CooldownMax, EligibilityRadius | Fields ambientVoiceTag, barkCooldownMin, barkCooldownMax, barkEligibilityRadius on UDA\_NPCProfile. Data only: R16 reads them (Step 3) |
| 37 | Gap | 3.13: engaged attackers "freeze in place (no movement, no damage)" when the last nearby player leaves, and enemies do not move during a sleep skip (A87 item 26). No mechanism is named | One freeze function on ABaseAIController: PauseLogic (*engine name*) on the StateTree, StopMovement, cancel running abilities, and the movement component stops ticking. ResumeLogic undoes it. The simulation subsystem calls it for the unattended rule and on Time.SkipStarted / Time.SkipEnded (Step 18) |
| 38 | Gap | 3.17: "Nav-mesh rebuild triggers on Building.Piece.Placed/Collapsed". With runtime nav generation set to Dynamic, the engine already rebuilds the tiles around any component that affects navigation when it is added, moved or removed. B01's demolition broadcast already exists: Building.Piece.Destroyed | The nav mesh rebuild is the engine's (Step 1 config, Step 17). B12 listens to Building.Piece.Placed, Building.Piece.Collapsed and Building.Piece.Destroyed only to make AI whose path crosses the piece plan again. The request to B01 to "name its demolition broadcast" is answered by the project |
| 39 | Project | The water registry already has getFlowAt (UWaterRegistrySubsystem::get(world)->getFlowAt(location)), and R07's UAwakenMovementComponent already pushes a swimming character with it (CalcVelocity returns early outside MOVE\_Swimming; getIsStrugglingInCurrent above the strong-current threshold). The component finds no Ability System Component itself: it is bound with bindAbilitySystem, and its header says "or from BeginPlay (an NPC with its own component)". Without that call an NPC ignores Carry.State.Active and every speed tag | ABaseAICharacter uses UAwakenMovementComponent and calls bindAbilitySystem(abilitySystem) in BeginPlay, so NPCs are pushed exactly like players while swimming (A97) and a rescuer gets the carry slowdown (3.9). B12 adds only the re-plan and the "not stuck while pushed" rule (Steps 4, 17) |
| 40 | Project | Neither the StateTree nor the GameplayStateTree plugin is enabled in TheAwaken.uproject. TheAwaken.Build.cs has no AIModule, NavigationSystem, StateTreeModule or GameplayStateTreeModule. DefaultEngine.ini has no navigation settings | Step 1 enables the plugins, adds the modules and sets runtime nav generation |
| 41 | Project | The restore order of B06 already has rows for B12 with no participant key: row 5 "Spawn records and enemy zones (R14, B12)" and row 10 "NPC records by NPCId (R16, B12, R14)" (GameFlowRestoreOrder.cpp) | The two B12 save participants use the keys AI.Zones and AI.NPCs, written into rows 5 and 10 (Step 23) |
| 42 | Open | §3.23 OPEN: "What is saved about enemies, and what a half-cleared base looks like after a reload (Doc R13 Section 7)" | Closed by the project's own decisions: enemies are re-created from the resident list at their posts at full health (A87 item 27, S5-F18), and dead residents stay dead. A half-cleared base reloads with its living residents at their posts. Remove the OPEN marker (7.1) |
| 43 | Gap | §11 and 19.1 need every framework to name its carrier. B12's replicated state is spread over pawns | Section 5 lists it: enemyAwareState, woundedState, selectedWeaponItemId, bossPhase and the AI.State.\* mirror tags are on the pawn; the cleared zones are on the GameState carrier. Perception, memory, goals, groups, factions and the awareness registry are server only, clients do not need them |
| 44 | Risk | The project crashed once on a message raised from EndPlay of a spec world with no world (B07 note in IMPLEMENTATION\_STATUS: UGameplayMessageSubsystem::HasInstance asserts) | Every B12 message goes through one helper that returns when GetWorld() is null or the world is tearing down (Step 2) |
| 45 | Stale | Doc B22 3.6 log category table holds a stray row "B12 \| Gunshot noise \| 1", which belongs to the 3.7 test table | Log category LogAwakenAI. The Gunshot noise test is test 3 of section 8.4. Fix B22 3.6 |
| 46 | Gap | 3.20: no enemies on Peaceful. Spawn refuses enemy classes there (R14 3.7), but enemies placed in the level exist regardless | PROPOSED (guide): on Peaceful a placed AI character whose faction is hostile to the Player faction destroys itself when it initializes on the server, and zone seeding skips such residents, so its zone stays Unoccupied. Peaceful is locked in both directions (B13), so no rescaling case exists (Steps 4, 21, 22) |
| 47 | Gap | §14.1: "Budgets ... have no numbers yet" and A100 says no numbers go into the documents before the grey-box test. The code still needs values | Every distance, interval and threshold is a field of UAINPCSettings or the profile, with a placeholder default marked "grey-box" in the code. Only the decided values are real: the nearby distance 30 m (A95) and the Essential recovery of one in-game hour (A100) |
| 48 | Gap | 3.22 S5-F24: a remembered record counts as detected while it is "fresher than a data age". No value | rememberedDetectionAgeSeconds in UAINPCSettings, placeholder 10 s, grey-box (Step 7) |
| 49 | Open | 3.16 hallucination, fake sound, intimidation and shape change are decided by AI and performed by R04, R03 and presentation. None of those abilities exist in the project | Step 15 builds the decision only: a StateTree task that activates an ability by tag through GAS. The abilities themselves are R04 content |
| 50 | Gap | 3.12 and R16 3.4: "Follow Player binds to the ordering player; if that player is Downed, dead or has left, the NPC reverts to Standby at its base". Nothing says how B12 learns it | UGoalComponent asks UInventoryServices::isIncapacitated(player) (the project facade over B02) on a short server timer while a Follow order is active, and listens to the PlayerState leaving (Step 10) |
| 51 | Risk | A wounded NPC being carried is a whole Character attached to another one. Its capsule, movement and StateTree would fight the attachment | onCarryBegan (IBPI\_CarryableActor) pauses the StateTree through the controller's one hold set (problem 57), sets the movement mode to None and turns the capsule's collision off. onCarryEnded restores them and places the NPC on the ground (Step 16) |
| 52 | Risk | AAwakenGameMode::StartPlay runs Super::StartPlay first, so every actor already in the level has begun play before UGameFlowSubsystem runs the World restore. On a loaded game the difficulty is also applied only at restore row 2. A placed AI that initialized at BeginPlay would check Peaceful, the dead set, the health multiplier and its NPC record against data that is not restored yet | PROPOSED (guide): an AI character that begins play before the world restore has finished waits for GameFlow.WorldRestored (raised on the host after the restore or the new-world setup) and only then initializes. It asks AAwakenGameMode::isWorldRestored() (a one-line accessor for the existing worldRestored field, PROPOSED edit to B19/B06). The zone and NPC restores also reconcile actors that are already loaded (Steps 4, 21, 23) |
| 53 | Gap | §1 and §15 make R05 (NPC armor and weapon equip state) a Hard dependency. R05's components sit on the PlayerState and serve players only | Version 1: an NPC's armor is the profile's armor value (already applied by Stats), its weapon is UWeaponSelectionComponent's choice. R05 equipment for NPCs is deferred (7.2) |
| 54 | Gap | R07's reportMovementNoise runs for every authority owner of UAwakenMovementComponent, so every walking AI would report movement noise. A87 speaks only of the noise a player makes | PROPOSED edit to R07: report movement noise only when the pawn IsPlayerControlled. AI movement makes no hearing stimulus in version one (Step 6) |
| 55 | Gap | A placed friendly NPC is a level actor. After it dies it reappears alive at its placed spot on every stream-in and load, which breaks "Survival: never respawn" (3.21, R14 3.6) and doubles R14's respawned NPC on Normal and Hard. On Peaceful R14 places every NPC at the start, so the placed copies must not appear either | UNPCRecordSubsystem keeps deadFriendlyIds (saved). A placed friendly NPC whose id is in it destroys itself when it initializes. R14 clears the id when it respawns that NPC (initializeFromSpawn with a FriendlyNPC source) (Steps 4, 23) |
| 56 | Gap | S5-F09 empties the dead set at a re-garrison. The dead set is also what keeps a killed placed resident dead (problem 30), so a re-garrison would bring every killed placed actor back on top of R14's new garrison | FS\_ZoneRecord gets retiredPlacedIds: a killed placed resident goes into it as well as the dead set. beginRegarrison empties only deadIds and lostIds; isDeadResident checks both (Step 21) |
| 57 | Risk | A scene (Step 10), a carry (Step 16), the freeze (Step 18) and the phase hiding (Step 19) each pause the StateTree. With separate owners, one resume would restart an NPC that another still holds | One hold set on ABaseAIController with reason tags (AI.State.Frozen.Scene, Carried, Phase, Unattended, SleepSkip, Dev). The first reason pauses, the last one resumes. Movement and collision handling stay with each reason's owner (Step 18) |

### 2.1 What the project already holds

Checked against the project source on branch yasir. "Exists" means the file is in the source and has content.

| Piece | In the project | What this guide does |
| --- | --- | --- |
| Folder AINPCFramework | 27 empty files: 00Enums/E\_AINPCFramework.h, 01Structs/S\_AINPCFramework.h, 02Tags/T\_AINPCFramework.h (+ .cpp), AIMemoryComponent, AwarenessRegistry, BaseAIController, DA\_BossPhaseDefinition, DA\_FactionDefinition, DA\_GroupProfile, EnemyZoneActor, FactionComponent, GoalComponent, GroupComponent, PerceptionComponent, WeaponSelectionComponent, WoundedComponent (each .h, most with a .cpp). No 03Interfaces or 04Delegates folder | Fill them and create the rest (Step 1) |
| DA\_NPCProfile.h | TEMPORARY, 8 fields read by Stats and Ability | Replaced by the real class with the same 8 field names (Step 3) |
| NPCFramework (R16), SpawnFramework (R14) | Empty placeholders only | Not built here. B12 defines what they call and stands in where it must (Steps 4, 10, 21) |
| UInventoryServices seam registry | registerSeam(interfaceClass, object), getSeam(interfaceClass). Owners register real services; Combat and Checkpoint register their stubs only when nothing is registered yet | UAIServices registers B12's implementations (Step 5) |
| IBPI\_CombatFaction, IBPI\_CombatNoise, UCombatServices | Combat's two outgoing seams and their facade (isFriendlyNpc, isEnemy, reportNoise) | Implemented by UAIServices (Steps 5, 6) |
| IBPI\_CheckpointGuardService | isZoneClear(FName zoneId), requestGuards(...) | Implemented by UAIServices (Step 21) |
| IBPI\_SaveGateSource, USaveSubsystem::registerGateSource | Server-side refusal reasons for a save | UAIServices registers as a gate source (Step 8) |
| IBPI\_SleepEligibility on AAwakenPlayerState | hasAwareHostileNearby() returns false | Forwards to isPlayerDetected (Step 8) |
| FDialogueSeams::isPlayerHunted | Returns false (plus a test override, testForceHunted) | Asks the awareness registry; the test override stays (Step 8) |
| IBPI\_AudioDangerSource, E\_AudioDangerLevel | Read by UAudioListenerComponent | Implemented by ABaseAICharacter (Step 9) |
| UStatsLibrary::initializeNpcVitals, UAS\_CoreVitals::initializeNpc | Health, armor, stamina and the Essential floor (health stops at the floor) | Called at spawn; the multiplier becomes a parameter (Steps 4, 22) |
| UAbilityLibrary::grantNpcLoadout | Grants the loadout, denies Dodge and Block by profile, binds the carry cancel | Called at spawn (Step 4) |
| UCombatComponent | requestAttack(FS\_HitReport) on the server, applyDamage, confirmDeath; Combat.Death (FS\_DeathMessage), Combat.DamageApplied (FS\_DamageEvent), Combat.HPDepleted | The NPC attacks through requestAttack; B12 listens to the messages (Steps 15, 16, 21) |
| UDA\_HitZoneMultipliers | Zone multipliers and fallbackBoneZones | hitZoneMap on the profile, read first (Step 15) |
| UCarryComponent, IBPI\_CarryableActor | beginCarryActor works for any carrier with the component | Rescue and carry of a wounded ally (Step 16) |
| UHarvestSourceComponent | archetypeTag, carriedWeaponItemId, removeVictimOnCorpse | Filled from the profile and the selection (Steps 4, 14) |
| UAwakenMovementComponent (R07) | Speed rules (after bindAbilitySystem), the river push through getFlowAt while swimming, the movement noise | The AI character's movement component, bound in BeginPlay (Steps 4, 17) |
| AAwakenGameMode, UGameFlowSubsystem | StartPlay runs the World restore after every level actor has begun play; GameFlow.WorldRestored is raised on the host when the restore or new-world setup finishes; the private field worldRestored | AI initialization waits for it (problem 52, Step 4) |
| UTimeSubsystem | getGameTime() (int64), getCurrentPhase(); messages Time.PhaseChanged (FS\_TimePhaseChangedMessage), Time.HourChanged, Time.SkipStarted, Time.SkipEnded, Time.DayPassed | Activity windows, Essential recovery, sleep freeze (Steps 16, 18, 19) |
| UDifficultySubsystem | getDifficulty(), getEnemyHealthMultiplier, Difficulty.Changed (FS\_DifficultyChanged) | Health rescale, Peaceful rule (Step 22) |
| Cinematic | Cinematic.SceneStarted / SceneEnded with FS\_CinematicSceneMessage (sceneTag, player, actors) | Scene hand-off (Step 10) |
| Building | Building.Piece.Placed, Collapsed, Destroyed; Building.Flag.PlayerBase on every player-built piece | Re-plan and structure targeting (Steps 15, 17, 18) |
| B21 cosmetic channel | UCosmeticEventSubsystem::raiseCosmeticEvent(FS\_CosmeticEvent{eventTag, location, instigator, magnitude}); tags Cosmetic.Event.AI.ThreatWarned and ZoneCleared exist | Raised by B12 (Steps 12, 21) |
| Tags | Interaction.FailReason.EnemyAware exists (B18). Noise.Firearm exists (R03). No AI.\* tag is declared | Step 2 declares the AI.\*, Perception.Sense.\* and Noise.\* tags B12 owns |
| GameFlowRestoreOrder | Rows 5 and 10 name B12 with no key | Step 23 |
| XLog.h pattern | CarryLog.h: a category and a macro that names Host, Client or Offline through InventoryLog::roleName | AINPCLog.h with AI\_LOG (Step 1) |
| Dev commands | FAutoConsoleCommandWithWorldAndArgs, one CheatCommands file per framework, player=\<index> | AICheatCommands.cpp (section 8) |
| Not built | R14 Spawn, R16 NPC, R13's dungeon streaming, the StateTree assets, any NPC art | See problems 2, 19, 20 and Step 11 |

## 3. Architecture at a glance

### 3.1 What lives where

Names marked \* are PROPOSED (guide). Placement follows §2, Doc B19 and the ownership test of Doc00 §3.

| Piece | Class | Lives on | State and replication | Spec |
| --- | --- | --- | --- | --- |
| The AI pawn\* | ABaseAICharacter | World (placed or spawned) | Replicates through the normal character path. npcId and profile replicate COND\_InitialOnly, because a spawned actor gets them at runtime and clients need them (B21's instigator lookup, the danger weight, the hiding OnRep). ASC Minimal (Doc02 D5) | §2, §4 |
| Decision owner | ABaseAIController | Server only | Owns UAIPerceptionComponent (engine), UStateTreeAIComponent (engine), UPerceptionComponent, UAIMemoryComponent. Not replicated | 3.11, §14 |
| Perception | UPerceptionComponent + sense modules UVisionSense, UHearingSense, USmellSense\* | Controller | Server only | 3.2 |
| Memory | UAIMemoryComponent | Controller | Server only | 3.3 |
| Goals and duties | UGoalComponent | Pawn | Server; dutyTag mirrored as AI.State.\*/AI.Duty.\* replicated tag; saved for friendly NPCs | 3.10 |
| Faction | UFactionComponent + UFactionRelationshipSubsystem | Pawn / world | Server only | 3.5 |
| Group | UGroupComponent (optional) + UAIGroupSubsystem\* | Pawn / world | Server only | 3.6 to 3.8 |
| Wounded | UWoundedComponent | Pawn | woundedState replicated (COND\_None) | 3.9 |
| Weapon choice | UWeaponSelectionComponent | Pawn | selectedWeaponItemId replicated (COND\_None) for animation; priority list saved for friendly NPCs | 3.12 |
| Boss phases | UBossPhaseComponent\* | Pawn (bosses) | currentPhase replicated (COND\_None) | 3.15 |
| Aware state | ABaseAICharacter::enemyAwareState | Pawn | E\_EnemyAwareState, COND\_None, not saved | 3.11a |
| Awareness | UAwarenessRegistry | World, server only | Not replicated | 3.22 |
| Tiers and freeze | UAISimulationSubsystem\* | World, server only | Not replicated | 3.13 |
| Zones | AEnemyZoneActor, UEnemyZoneSubsystem\*, UDA\_EnemyZoneList\*, UEnemyZoneCarrierComponent\* | World / GameState | Records server only and saved; cleared ids replicated on the GameState carrier | 3.19, 3.23 |
| Friendly NPC records | UNPCRecordSubsystem\* | World, server only | Saved, keyed by npcId | §12, R16 3.8 |
| Seams | UAIServices\* (GameInstanceSubsystem) | Every machine; answers on the server | Implements IBPI\_CombatFaction, IBPI\_CombatNoise, IBPI\_CheckpointGuardService, IBPI\_SaveGateSource | 3.18, 3.19, 3.22 |
| Tuning | UAINPCSettings\* (UDeveloperSettings) | Config | Project Settings → Game → Awaken AI | §16 |
| Content | UDA\_NPCProfile, UDA\_FactionDefinition, UDA\_GroupProfile, UDA\_BossPhaseDefinition, UDA\_DutyDefinition\*, StateTree assets | Content | Primary Data Assets with soft references (Doc02 19.8) | §8, §14 |

### 3.2 Four rules to keep in mind for every step

- **The framework decides, other frameworks act.** AI never changes health, inventory or structure health itself. It requests an attack from Combat, an ability from GAS, a carry from B07 and a spawn from R14 (§0.2, 3.16, 3.18).
- **No universal rule.** Every threshold, reaction and response is a field of the NPC's own data. If a step needs "all enemies do X", it is wrong (§0.1). The four defaults of 3.11 are a data table, not code.
- **Everything AI decides runs on the server.** Clients receive results through replicated state, and one-off feedback through the cosmetic channel. A Gameplay Message never crosses the network (Doc02 19.2). The listen-server host never receives an OnRep, so the host raises local presentation directly on the authority path.
- **Event driven, never per frame.** Perception events, messages and short server timers drive everything. No B12 class ticks every frame (Doc02 §5). The StateTree is the only thing that ticks, and its rate is set by the simulation tier.

### 3.3 What B12 reads and sends

| B12 reads | How it arrives | What B12 does with it |
| --- | --- | --- |
| Sight and hearing stimuli | Engine AI Perception on the controller; noise reports through IBPI\_CombatNoise | Perception records, memory, target acquired and lost |
| Combat.DamageApplied, Combat.HPDepleted, Combat.Death (Doc R03) | Server messages | Wounded state, fear, morale, combat memory, zone residents, awareness cleanup |
| Time.PhaseChanged, Time.SkipStarted, Time.SkipEnded, Time.HourChanged (Doc R12) | Server messages | Activity windows, sleep freeze, Essential recovery |
| Difficulty.Changed (Doc B13) | Message on every machine | Rescale enemy health |
| Cinematic.SceneStarted, Cinematic.SceneEnded (Doc R17) | Messages | Scene hand-off (TEMPORARY listener until R16) |
| Building.Piece.Placed, Collapsed, Destroyed (Doc B01) | Server messages | Re-plan paths, drop a structure target that is gone |
| Building.Flag.PlayerBase (Doc B01) | Tag on every player-built piece | Structure targeting, the unattended-base rule |
| Water flow (Doc B21 getFlowAt) | Through R07's movement component | River push; the stuck rule |
| The player's state (Doc B02 through UInventoryServices::isIncapacitated) | Query | Follow order revert |

**B12 sends:** the AI.\* messages of §10 (all server only); Cosmetic.Event.AI.ThreatWarned, ZoneCleared and PhaseChanged (PROPOSED) through B21's channel; attack requests to Combat; ability activations to GAS; carry requests to B07; spawn and NPC-death requests to R14 through its population seam; the answers to the four seams of section 3.1.

## 4. The build

### Step 1 — Plugins, modules, navigation config, folders and the log category

**Goal.** The engine AI pieces compile and load, the nav mesh rebuilds at runtime, and everything the later steps include exists in the layout of Doc02 20.3.

**Build.**

1. Enable the engine plugins **StateTree** and **GameplayStateTree** in TheAwaken.uproject (Edit → Plugins, or add the two entries to the Plugins array). GameplayStateTree holds UStateTreeAIComponent and UStateTreeAIComponentSchema (*engine names*, **verify**: Plugins/Runtime/GameplayStateTree/Source/GameplayStateTreeModule/Public/Components).
2. Add four modules to PublicDependencyModuleNames in TheAwaken.Build.cs, with a comment, the way the file already annotates each module. They are public because B12's public headers derive from AAIController and name StateTree types.

```csharp
"AIModule", "NavigationSystem",                 // Doc B12: AAIController, AI Perception, path following, the nav mesh
"StateTreeModule", "GameplayStateTreeModule"    // Doc B12 §14: StateTree tasks, conditions and UStateTreeAIComponent
```

3. Navigation config in DefaultEngine.ini. Player-built pieces must change the nav mesh at runtime (3.17), so generation is Dynamic. The world is World Partition (Doc02 D1), so the nav mesh is the partitioned one. Both keys are config properties in 5.8 (RuntimeGeneration: NavigationData.h; bIsWorldPartitioned: RecastNavMesh.h). The world-partitioned dynamic mode of the dirty-area controller is internal and has no config key: do not add one. Check both values in Project Settings → Navigation Mesh after the first build, and keep whatever the editor writes.

```ini
[/Script/NavigationSystem.RecastNavMesh]
RuntimeGeneration=Dynamic
bIsWorldPartitioned=True
```

4. Leave the engine's sight sense default bAutoRegisterAllPawnsAsSources=True ([/Script/AIModule.AISense\_Sight], a per-sense config in AISense.h): player pawns are then sight sources with no extra component. AI characters are registered too, which lets enemies see friendly NPCs and each other (3.5: factions fight each other).
5. Use the existing folder AINPCFramework (problem 1). Fill the empty files and create the rest of this tree beside them, including 03Interfaces and 04Delegates, which do not exist yet. The same tree exists under Public/ and Private/. One file per category holds every type of that category (20.3).

```
Public/AINPCFramework/
    00Enums/E_AINPCFramework.h          (exists, empty)
    01Structs/S_AINPCFramework.h        (exists, empty)
    02Tags/T_AINPCFramework.h           (exists, empty; the .cpp is under Private/AINPCFramework/02Tags, exists, empty)
    03Interfaces/BPI_AIPopulationService.h      (new folder)
    04Delegates/D_AINPCFramework.h      (new folder)
    AINPCLog.h  AIMessages.h  UAINPCSettings.h  AINPCLibrary.h
    BaseAICharacter.h  BaseAIController.h (exists, empty)
    PerceptionComponent.h (exists, empty)  SenseModules.h
    AIMemoryComponent.h  GoalComponent.h  FactionComponent.h  GroupComponent.h            (exist, empty)
    WoundedComponent.h  WeaponSelectionComponent.h  EnemyZoneActor.h  AwarenessRegistry.h (exist, empty)
    BossPhaseComponent.h
    FactionRelationshipSubsystem.h  AIGroupSubsystem.h  AISimulationSubsystem.h
    EnemyZoneSubsystem.h  EnemyZoneCarrierComponent.h  NPCRecordSubsystem.h  AIServices.h
    DA_NPCProfile.h (exists, TEMPORARY)  DA_FactionDefinition.h  DA_GroupProfile.h  DA_BossPhaseDefinition.h (exist, empty)
    DA_DutyDefinition.h  DA_EnemyZoneList.h
    AIStateTreeTasks.h  AIStateTreeConditions.h
Private/AINPCFramework/
    (a .cpp beside every header above, most exist and are empty)
    AICheatCommands.cpp  AIDebugDraw.cpp
    Stubs/AIStubs.h  Stubs/AIStubs.cpp
    Tests/AINPCFrameworkTests.cpp
```

6. Declare the log category LogAwakenAI (Doc B22 3.6) in AINPCLog.h the way CarryLog.h does it, and define it in AINPCLog.cpp.

**Code.**

```cpp
// Public/AINPCFramework/AINPCLog.h
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenAI, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: AI_LOG(Log, this, "text %d", value);
#define AI_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenAI, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

**Done when.** The editor opens with the two plugins enabled, the module builds with the four new dependencies, Project Settings → Navigation Mesh shows Runtime Generation = Dynamic, and placing and removing a cube that affects navigation in PIE updates the green nav view (show Navigation, or the P key in the editor viewport).

### Step 2 — Enums, structs, tags, delegates and the message helper

**Goal.** Every type the later steps use exists in the four category files.

**Build.**

1. Add the enums below. The four of §5 are kept as written. E\_EnemyAwareState (3.11a, problem 14), E\_ZoneState (3.19), E\_FearReaction (3.4), E\_PainBehavior (3.9), E\_BossPhaseTrigger (3.15) and E\_ThreatResponse (3.11) are PROPOSED (guide): fixed, small lists that drive branching (Doc02 §3).
2. Add the structs below. The four of §7 keep the spec's fields (renamed per problem 5). Fields the spec does not list are marked PROPOSED (guide).
3. Register the tags in the table. B12 owns AI.\*, Perception.Sense.\* and the Noise.\* leaves except Noise.Firearm (R03 already declares it: include T\_CombatFramework.h, never declare it again, Doc00 2.2). Cosmetic.Event.AI.\* belongs to B21: include its header. Interaction.FailReason.EnemyAware belongs to B18.
4. Add the message helper. It is the only place that broadcasts a B12 message, so the world check of problem 44 lives in one place.

**Code.**

```cpp
// 00Enums/E_AINPCFramework.h
UENUM(BlueprintType)
enum class E_NPCWoundedState : uint8{
    Healthy,
    Injured,
    Wounded,
    Critical,
    Downed,
    Dead
};

UENUM(BlueprintType)
enum class E_FactionRelationship : uint8{
    Friendly,
    Allied,
    Neutral,
    Suspicious,
    Hostile,
    AtWar
};

UENUM(BlueprintType)
enum class E_SimulationTier : uint8{
    Near,
    Medium,
    Far,
    Dormant
};

UENUM(BlueprintType)
enum class E_GroupMoraleProfile : uint8{
    Cowardly,
    Normal,
    Brave,
    Fanatical,
    LeaderDependent
};

// 3.11a (name approved for the field: enemyAwareState). Cosmetic, not saved.
UENUM(BlueprintType)
enum class E_EnemyAwareState : uint8{
    Idle,
    Aware,
    Fighting
};

// PROPOSED (guide): 3.19 "starts Unoccupied and becomes Cleared only after it has had residents and all of them have died".
UENUM(BlueprintType)
enum class E_ZoneState : uint8{
    Unoccupied,
    Occupied,
    Cleared
};

// PROPOSED (guide): the reactions of 3.4.
UENUM(BlueprintType)
enum class E_FearReaction : uint8{
    Ignore,
    BecomeCautious,
    Avoid,
    RefuseToEngage,
    Hide,
    Flee,
    WarnAllies,
    Freeze
};

// PROPOSED (guide): the pain behaviors of 3.9, a separate axis from the wounded state.
UENUM(BlueprintType)
enum class E_PainBehavior : uint8{
    StaySilent,
    Scream,
    Crawl,
    CallForHelp,
    FightThroughIt,
    Flee
};

// PROPOSED (guide): the trigger kinds of 3.15. "Never a fixed health percentage by default."
UENUM(BlueprintType)
enum class E_BossPhaseTrigger : uint8{
    HealthBelowFraction,
    SecondsInPhase,
    EnvironmentTag,
    StructureDestroyed,
    AlliesLost,
    GameplayMessage
};

// PROPOSED (guide): the outcome of the threat evaluation of 3.11 (Step 12). The defaults are a data table, never code.
UENUM(BlueprintType)
enum class E_ThreatResponse : uint8{
    Ignore,
    Warn,
    Flee,
    Hide,
    Defend,
    Attack,
    Freeze
};
```

```cpp
// 01Structs/S_AINPCFramework.h (selected; every field that a designer sets is EditAnywhere in the real file)
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_PerceptionRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag senseTag;          // Perception.Sense.*
    UPROPERTY(BlueprintReadOnly) float confidence = 0.0f;        // 0 to 1
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float decayRate = 0.0f;         // confidence lost per second, from the record type's data
    UPROPERTY(BlueprintReadOnly) double timestamp = 0.0;         // world seconds of the last refresh (a short timer, Doc02 19.4)
    // PROPOSED (guide): what the record is about, and its kind (an AI.Memory.* tag: Enemy, Noise, Body, WoundedAlly, Structure, Resource)
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<AActor> subject;
    UPROPERTY(BlueprintReadOnly) FGameplayTag recordTypeTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ThreatWarning{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FGameplayTag knownFactionTag;   // optional: empty when the sender did not see who it was
    UPROPERTY(BlueprintReadOnly) int32 approximateSize = 0;      // 0 = unknown
    UPROPERTY(BlueprintReadOnly) float confidence = 0.0f;
    UPROPERTY(BlueprintReadOnly) FVector direction = FVector::ZeroVector;   // from the sender toward the threat
    UPROPERTY(BlueprintReadOnly) FGameplayTag detectionType;     // Perception.Sense.*
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<AActor> sender;  // PROPOSED (guide)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WeaponPriorityList{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> orderedItemIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool isPlayerAssigned = false;
};

// §7. Runtime only: refs, never saved (Doc02 19.8). groupId is PROPOSED (guide).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GroupState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName groupId;
    UPROPERTY(BlueprintReadOnly) float moraleValue = 1.0f;
    UPROPERTY(BlueprintReadOnly) TWeakObjectPtr<APawn> leaderRef;
    UPROPERTY(BlueprintReadOnly) TArray<TWeakObjectPtr<APawn>> memberRefs;
};

// PROPOSED (guide): what R14 hands over at spawn (R14 3.7, 3.12). Read by ABaseAICharacter::initializeFromSpawn.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCSpawnContext{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite) FGameplayTag sourceTag;         // Spawn.Source.* (R14 3.2)
    UPROPERTY(BlueprintReadWrite) FName zoneId;                   // None = no zone
    UPROPERTY(BlueprintReadWrite) FGameplayTag dutyTag;           // empty = the profile's default duty
    UPROPERTY(BlueprintReadWrite) float healthMultiplier = 1.0f;  // R14 3.7: passed in, applied here
    UPROPERTY(BlueprintReadWrite) FGuid npcId;                    // kind 2, assigned by R14 at acceptance (3.23)
    UPROPERTY(BlueprintReadWrite) int32 guardPointIndex = INDEX_NONE;
};

// 3.23 + S5-F07: the zone record B12 owns and saves. PROPOSED (guide) field names.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ZoneRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) TSet<FGuid> residentIds;
    UPROPERTY(SaveGame) TMap<FGuid, int32> pendingResidents;   // id -> guard point index (INDEX_NONE for a garrison entry)
    UPROPERTY(SaveGame) TMap<FGuid, int32> residentGuardPoints; // the guard point of a created guard, for the reload (S5-F06)
    UPROPERTY(SaveGame) TSet<FGuid> deadIds;                   // emptied by a re-garrison (S5-F09)
    UPROPERTY(SaveGame) TSet<FGuid> retiredPlacedIds;          // killed placed residents: never emptied, keeps the level actor dead (problem 56)
    UPROPERTY(SaveGame) TSet<FGuid> lostIds;                   // unreachable too long (S5-F20): still residents, not counted for clearing
    UPROPERTY(SaveGame) E_ZoneState state = E_ZoneState::Unoccupied;
};

// §12, S5-F18: what a friendly NPC saves. PROPOSED (guide) field names.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FTransform transform;
    UPROPERTY(SaveGame) FGameplayTag dutyTag;
    UPROPERTY(SaveGame) FGameplayTag orderTag;            // the last order (AI.Duty.*), empty = none
    UPROPERTY(SaveGame) FString orderingPlayerIdentity;   // Follow Player binds to this player (PlayerIdentity, Doc B19)
    UPROPERTY(SaveGame) FVector basePost = FVector::ZeroVector;   // where Standby returns
    UPROPERTY(SaveGame) FS_WeaponPriorityList weaponPriority;
    UPROPERTY(SaveGame) float currentHP = -1.0f;          // -1 = full
    UPROPERTY(SaveGame) int64 essentialFloorSinceGameTime = -1;   // 3.21, S5-F27: the hour counts across unloaded areas and saves
};

// Message payloads (§10). One struct per payload shape. zoneId replaces "ZoneRef" (ids, Doc02 19.3).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIPerceptionMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> target = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag senseTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIWoundedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) E_NPCWoundedState newState = E_NPCWoundedState::Healthy;
};

// AI.Ally.Wounded, AI.Ally.Died, AI.Leader.Died
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AINpcMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FName groupId;   // PROPOSED (guide): which group must react
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIMoraleMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName groupId;
    UPROPERTY(BlueprintReadOnly) float newMoraleValue = 1.0f;
};

// AI.Retreat, AI.Command.Received
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AICommandMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag commandTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIPhaseMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> boss = nullptr;
    UPROPERTY(BlueprintReadOnly) int32 newPhase = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIDutyMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> npc = nullptr;
    UPROPERTY(BlueprintReadOnly) FGameplayTag newDutyTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_AIZoneMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName zoneId;
};
```

The data rows (FS\_FearEntry, FS\_WoundedThreshold, FS\_ThreatResponseRow, FS\_TierSettings, FS\_NoiseRow, FS\_CarriedWeapon, FS\_BossPhase, FS\_BossPhaseTriggerRow) are written in Step 3 beside the assets that hold them, in the same file.

**Tags.** Declare in T\_AINPCFramework.h with UE\_DECLARE\_GAMEPLAY\_TAG\_EXTERN and define in the .cpp with UE\_DEFINE\_GAMEPLAY\_TAG\_COMMENT, the pattern of T\_InteractionCoreFramework. Leaves marked P are PROPOSED (guide).

| Root | Leaves | Purpose |
| --- | --- | --- |
| AI.Capability.\* | CanSee, CanHear, CanSmell, CanUseWeapons, CanDodge, CanBlock, CanRetreat, CanCarryWounded, CanLead, CanIssueCommands, CanUseCover, CanRecover (P), CanBreach (P) | 3.1 flags, held as a tag container on the profile |
| AI.Duty.\* | GatherWood, GuardBase, FollowPlayer, Patrol, Standby, Current (P: the linked-asset state tag of problem 34) | 3.10 |
| AI.Command.\* | Attack, Defend, Retreat, Follow, ProtectLeader, ProtectLocation, Regroup | 3.6, 3.15 |
| AI.Command.Received | message | §10 |
| AI.State.\* | Fleeing, Warning, Defending, Wounded, Retreating, Hiding (P), Frozen (P), Suspended (P: in a scene) | §6. Mirrored on the pawn's ASC as a replicated loose tag (TagOnly) for animation and UI |
| AI.State.Frozen.\* (P) | Scene, Carried, Phase, Unattended, SleepSkip, Dev | The hold reasons of problem 57 (Step 18) |
| AI.Memory.\* (P) | Enemy, Noise, Body, WoundedAlly, Structure, Resource | 3.3 record types |
| AI.Situation.\* (P) | AwayOnDuty, FollowingPlayer, OnStandby, InsideBase | The rows of the 3.11 table (Step 12) |
| AI.Role.\* (P) | Leader, Commander, Combat, Support, Scout, Worker | 3.6 group roles (Step 13) |
| AI.Fear.\* (P) | Outnumbered, Wounded, Water, Weapon (with one leaf per weapon type: Weapon.Melee, Weapon.Bow, Weapon.Crossbow, Weapon.Firearm, Weapon.Thrown) | 3.4 fear sources that have no other tag (Step 13) |
| AI.Event.\* (P) | ThreatWarning, OrderChanged, Damaged, WoundedChanged, TimePhase, GroupCommand, Unfreeze | StateTree events with no message of their own (Step 11) |
| AI.FailReason.\* (P) | NotServer, UnknownDuty, NotFriendly, FirearmNotAllowed, NotCarried, PlayerGone | Refusals of B12's requests (Doc02 §6) |
| Messages | AI.Perception.Detected, AI.Target.Acquired, AI.Target.Lost, AI.Wounded, AI.Recovered, AI.Ally.Wounded, AI.Ally.Died, AI.Leader.Died, AI.Group.MoraleChanged, AI.Retreat, AI.Phase.Changed, AI.Duty.Changed, AI.Zone.Cleared | §10, all server only |
| Perception.Sense.\* | Vision, Hearing, Smell | §6 |
| Noise.\* (P, problem 9) | Walk, Crouch, Sprint, Fight, Build, Break, ItemDropped | A87 item 82. Noise.Firearm: R03 |
| Faction.\* (P) | Player, plus one leaf per faction asset (Wildlife.Passive, Wildlife.Predator, Bandit, Survivor as the three starting profiles of A100) | The id of a faction; the content leaves go in DefaultGameplayTags.ini, not in code |

```cpp
// Public/AINPCFramework/AIMessages.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"

namespace AIMessages{

    // The one way B12 raises a message. Safe during EndPlay and in spec worlds with no game (problem 44).
    template<typename PayloadType>
    void raise(const UObject* worldContext, const FGameplayTag& channel, const PayloadType& payload){
        const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
        if(world == nullptr || world->bIsTearingDown || !UGameplayMessageSubsystem::HasInstance(world)){
            return;
        }
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, payload);
    }
}
```

**Delegates.** D\_AINPCFramework.h holds native multicast delegates (AddUObject), so they do not need a UCLASS in the same header: FD\_WoundedStateChanged(E\_NPCWoundedState, E\_NPCWoundedState), FD\_EnemyAwareStateChanged(E\_EnemyAwareState), FD\_SimulationTierChanged(E\_SimulationTier).

B21 owns the Cosmetic.Event.AI root, so the two new leaves of this guide, Cosmetic.Event.AI.PhaseChanged and Cosmetic.Event.AI.Pain (PROPOSED), are declared in B21's T\_CosmeticEventsEnvironmentPresentationFramework.h and .cpp beside ThreatWarned and ZoneCleared, and added to its relevance list there (Step 24). Do this in this step: Steps 16 and 20 include them.

**Done when.** The module compiles, the tags appear in the Gameplay Tag editor, and grep finds no second declaration of Noise.Firearm, Cosmetic.Event.AI.\* or Interaction.FailReason.EnemyAware.

### Step 3 — Settings, data assets and the data check

**Goal.** Every tuning value and every per-creature choice is data. Adding a creature is authoring a UDA\_NPCProfile, never writing C++ (8.1, §13).

**Build.**

1. **UAINPCSettings** (UDeveloperSettings, Config = Game, DefaultConfig, a static get(), the pattern of UCarrySettings and UCombatSettings). Fields, with the decided values and grey-box placeholders (problem 47):

| Field | Default | Source |
| --- | --- | --- |
| nearbyDistanceCm | 3000 | 3.22, A95 (30 m). Inclusive: exactly 30 m counts (S5-F36) |
| rememberedDetectionAgeSeconds | 10 (grey-box) | S5-F24 |
| essentialRecoveryGameSeconds | 3600 | 3.21, A100 (one in-game hour) |
| unreachableGiveUpSeconds | 20 (grey-box) | 3.17 step 4 (S5-F20) |
| unreachableResidentLostSeconds | 120 (grey-box) | 3.19 (S5-F20) |
| baseAttendedDistanceCm | 5000 (grey-box) | 3.13: "no player currently nearby" |
| tierUpdateIntervalSeconds | 1.0 (grey-box) | 3.13 |
| hostileTierSettings, friendlyTierSettings | two TMap\<E\_SimulationTier, FS\_TierSettings> (grey-box values) | 3.13: per tier, separately for hostile and friendly AI: maxDistanceCm, perceptionEnabled, stateTreeTickInterval, movementAllowed, netUpdateFrequency |
| noiseList | TArray\<FS\_NoiseRow> (noiseTag, radiusCm) | A87 item 82; one row per Noise.\* tag including Noise.Firearm |
| threatResponseDefaults | TArray\<FS\_ThreatResponseRow> | the four rows of 3.11 as data (Step 12) |
| playerFactionTag | Faction.Player | 3.5: one Player faction |
| defaultFactionRelations | soft reference to the relation table asset | 3.5 |
| followCheckIntervalSeconds | 1.0 (grey-box) | problem 50 |
| bodyRemovalDelaySeconds | 30 (grey-box) | problem 23: a dead AI with no harvest source |
| maxPerceptionUpdatesPerSecond | 0 = unlimited (grey-box) | §14.1 budgets |

2. **UDA\_NPCProfile** replaces the TEMPORARY class (problem 1). It is a UPrimaryDataAsset with the asset type NPCProfile, registered in the Asset Manager (Doc02 19.8). Keep the eight existing fields with their exact names and add the rest. Heavy assets are soft references. Declare the abstract base USenseModule in this step (in SenseModules.h, with only its two virtual functions) so the profile compiles; its three subclasses are written in Step 6. FS\_ThreatResponseRow needs E\_ThreatResponse, which Step 2 already declares.

```cpp
// Public/AINPCFramework/DA_NPCProfile.h (selected)
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_NPCProfile : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;   // engine name: type NPCProfile
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif

    // ---- kept from the TEMPORARY header: Stats (R08) and Ability (R04) read these names ----
    UPROPERTY(EditDefaultsOnly, Category = "Vitals") float maxHP = 100.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Vitals") float armor = 0.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Vitals") bool usesStamina = false;
    UPROPERTY(EditDefaultsOnly, Category = "Vitals") bool essential = false;      // 3.21, A95: health stops at the floor, it recovers
    UPROPERTY(EditDefaultsOnly, Category = "Abilities") bool canDodge = false;
    UPROPERTY(EditDefaultsOnly, Category = "Abilities") bool canBlock = false;    // name PROPOSED (R04-R08-IG31)
    UPROPERTY(EditDefaultsOnly, Category = "Abilities") TObjectPtr<UDA_AbilityLoadout> abilityLoadout;
    UPROPERTY(EditDefaultsOnly, Category = "Vitals") TObjectPtr<UDA_CoreVitalsDefinition> vitalsDefinition;

    // ---- identity and behavior ----
    UPROPERTY(EditDefaultsOnly, Category = "Identity", meta = (Categories = "Faction")) FGameplayTag factionTag;
    UPROPERTY(EditDefaultsOnly, Category = "Behavior") TSoftObjectPtr<UStateTree> behaviorStateTree;   // §14.1 (PROPOSED name)
    UPROPERTY(EditDefaultsOnly, Category = "Behavior", meta = (Categories = "AI.Capability")) FGameplayTagContainer capabilities;   // 3.1
    UPROPERTY(EditDefaultsOnly, Category = "Behavior", meta = (Categories = "AI.Duty")) FGameplayTag defaultDuty;
    UPROPERTY(EditDefaultsOnly, Category = "Behavior") TArray<TSoftObjectPtr<UDA_DutyDefinition>> duties;   // the duties it can do
    UPROPERTY(EditDefaultsOnly, Category = "Behavior") TArray<FS_ThreatResponseRow> threatResponseOverrides;   // replaces rows of the defaults

    // ---- senses (3.2): instanced modules, so see-but-not-hear is just a missing entry ----
    UPROPERTY(EditDefaultsOnly, Instanced, Category = "Perception") TArray<TObjectPtr<USenseModule>> senses;
    UPROPERTY(EditDefaultsOnly, Category = "Perception") TMap<FGameplayTag, float> memoryDecayPerSecond;   // AI.Memory.* -> decay
    UPROPERTY(EditDefaultsOnly, Category = "Perception") TMap<FGameplayTag, float> memoryImportance;

    // ---- fear (3.4), wounded and pain (3.9) ----
    UPROPERTY(EditDefaultsOnly, Category = "Fear") TArray<FS_FearEntry> fearSources;
    UPROPERTY(EditDefaultsOnly, Category = "Fear") bool fearless = false;                 // brave or fanatical: every fear source ignored
    UPROPERTY(EditDefaultsOnly, Category = "Wounded") TArray<FS_WoundedThreshold> woundedThresholds;   // health fraction -> state, per profile
    UPROPERTY(EditDefaultsOnly, Category = "Wounded") E_PainBehavior painBehavior = E_PainBehavior::StaySilent;
    UPROPERTY(EditDefaultsOnly, Category = "Wounded") float recoveryDelaySeconds = 0.0f;  // 0 = no recovery
    UPROPERTY(EditDefaultsOnly, Category = "Wounded") float recoveryHealthFraction = 0.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Wounded") int32 woundedCarrySlotCost = 0;     // problem 26: 0 = all carry slots

    // ---- weapons (3.12) ----
    UPROPERTY(EditDefaultsOnly, Category = "Weapons") FS_WeaponPriorityList defaultWeaponPriority;
    UPROPERTY(EditDefaultsOnly, Category = "Weapons") TArray<FS_CarriedWeapon> carriedWeapons;   // problem 19: item id + ammo count

    // ---- day and night (3.14) ----
    UPROPERTY(EditDefaultsOnly, Category = "Activity") bool activeAtDay = true;
    UPROPERTY(EditDefaultsOnly, Category = "Activity") bool activeAtNight = true;
    UPROPERTY(EditDefaultsOnly, Category = "Activity") bool invisibleAtDay = false;
    UPROPERTY(EditDefaultsOnly, Category = "Activity") bool invisibleAtNight = false;

    // ---- hit zones (8.1, A112) ----
    // 8.1: a bone with no entry counts as Torso. Combat applies R03's existing rule first: an unlisted bone takes the zone of its nearest
    // listed ancestor (a finger counts as its arm), and only a bone with no listed ancestor is Torso (DA_HitZoneMultipliers::getZoneForBone).
    UPROPERTY(EditDefaultsOnly, Category = "Combat") TMap<FName, E_HitZone> hitZoneMap;

    // ---- groups and bosses ----
    UPROPERTY(EditDefaultsOnly, Category = "Group") TSoftObjectPtr<UDA_GroupProfile> groupProfile;        // optional
    UPROPERTY(EditDefaultsOnly, Category = "Boss") TSoftObjectPtr<UDA_BossPhaseDefinition> bossPhases;    // optional
    UPROPERTY(EditDefaultsOnly, Category = "Audio") float dangerWeight = 1.0f;                           // R09 3.8

    // ---- other frameworks' data kept on the one profile ----
    UPROPERTY(EditDefaultsOnly, Category = "Harvest", meta = (Categories = "Harvest.Archetype")) FGameplayTag harvestArchetypeTag;   // B08
    // R16 3.5 and 4 (problem 36). PROPOSED (guide) rename: R16's CooldownMin, CooldownMax, EligibilityRadius get the bark prefix so they
    // read clearly on the shared profile. Defaults are R16's example (20 s +/- 4); the radius is a grey-box value.
    UPROPERTY(EditDefaultsOnly, Category = "Barks") FGameplayTag ambientVoiceTag;
    UPROPERTY(EditDefaultsOnly, Category = "Barks") float barkCooldownMin = 16.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Barks") float barkCooldownMax = 24.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Barks") float barkEligibilityRadius = 1500.0f;

    bool hasCapability(const FGameplayTag& capability) const{
        return capabilities.HasTagExact(capability);
    }
};
```

3. **UDA\_FactionDefinition** (8.2): factionTag and a list of FS\_FactionRelation (otherFactionTag, relation). A pair that is missing reads Neutral. Exactly one asset has factionTag Faction.Player (3.5). The relation between two factions is read from both sides, and the data check fails when the two sides disagree.
4. **UDA\_GroupProfile** (8.2): moraleProfile (E\_GroupMoraleProfile), the morale deltas per event (casualty, wounded member, leader death, outnumbered, won, lost), the leader death outcomes as a weighted list (continue, retreat, panic, promote, split, go independent), and the commands the leader may issue (an AI.Command.\* container).
5. **UDA\_BossPhaseDefinition** (8.2): an ordered list of FS\_BossPhase. Each phase holds its triggers (FS\_BossPhaseTriggerRow: kind, value, tag), the AI.Capability.\* tags it adds, the extra commands it allows, and an optional StateTree subtree that replaces the combat subtree in that phase.
6. **UDA\_DutyDefinition** (PROPOSED, problem 34): dutyTag, the StateTree subtree that runs the duty (an FStateTreeReference, the type AddLinkedStateTreeOverrides takes; the boss phase's subtree in item 5 is an FStateTreeReference too), and the duty's parameters (work spot query, patrol route tag, gather resource tag). Asset type DutyDefinition.
7. **The data check.** IsDataValid on each asset, plus Awaken.AI.Validate (section 8) that runs every check over the Asset Manager list, as Awaken.Character.Validate does. It fails on:
   - a profile with no factionTag, no behaviorStateTree, or a defaultDuty that none of its duties provides;
   - a Firearm in defaultWeaponPriority or carriedWeapons (3.12, A116, problem 21) — the weapon type is read from the item definition through UItemCatalogSubsystem;
   - an item id in either list that the catalog does not know;
   - woundedThresholds out of order or outside 0 to 1;
   - essential set on a profile whose faction is hostile to the Player faction (3.21: only friendly story NPCs);
   - canDodge or canBlock true with no matching ability in abilityLoadout;
   - two faction assets with the same tag, no Faction.Player asset, or a relation that the two sides disagree on;
   - a noise tag used by Interaction, R07 or R03 data with no row in noiseList, or such a data row with a loudness of 0 or less (problem 10);
   - a profile of a creature that is meant to leave a body with no harvestArchetypeTag is only a Warning: the body is removed after bodyRemovalDelaySeconds (problem 23).

**Code.**

```cpp
// 01Structs/S_AINPCFramework.h (the data rows)
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_FearEntry{
    GENERATED_BODY()

    // A tag for the source: Faction.* (a creature), a damage type (DamageType.Burning = fire), AI.Event.* (leader death),
    // or one of the PROPOSED (guide) situation tags AI.Fear.Outnumbered, AI.Fear.Wounded, AI.Fear.Water, AI.Fear.Weapon.<type>.
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FGameplayTag sourceTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_FearReaction reaction = E_FearReaction::Ignore;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float weight = 1.0f;   // how much this source adds to the fear value
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WoundedThreshold{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) E_NPCWoundedState state = E_NPCWoundedState::Injured;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float atOrBelowHealthFraction = 1.0f;   // inclusive (Doc02 19.9)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_CarriedWeapon{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName itemId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 ammoCount = 0;   // ignored for melee; -1 = unlimited (grey-box only)
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NoiseRow{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Noise")) FGameplayTag noiseTag;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float radiusCm = 0.0f;
};
```

**Done when.** The project settings page shows every field. One profile per starting kind exists (passive wildlife, hostile predator, hostile human, a friendly survivor: A100), Awaken.AI.Validate passes on them, and each defect of item 7 makes it fail with one line naming the asset and the field. Stats and Ability compile against the new profile unchanged.

### Step 4 — The AI character and its controller

**Goal.** One pawn class and one controller class carry every AI character. A placed or spawned character initializes from its profile on the server and starts its StateTree.

**Build.**

1. **ABaseAICharacter** (ACharacter, IAbilitySystemInterface, IBPI\_AudioDangerSource, IBPI\_CarryableActor). The constructor:
   - installs UAwakenMovementComponent as the movement component (the R07 class, ObjectInitializer.SetDefaultSubobjectClass, as AAwakenCharacter does);
   - creates the Ability System Component on the pawn, replicated, mode Minimal (Doc02 D5), and UAS\_CoreVitals as a default subobject (the ACombatTestDummy pattern);
   - creates UCombatComponent, UFactionComponent, UGoalComponent, UWoundedComponent, UWeaponSelectionComponent and UCarryComponent. UGroupComponent and UBossPhaseComponent are added only where needed (in the Blueprint child, or at init when the profile names a group or boss phases). UHarvestSourceComponent is added in the Blueprint of a creature that leaves a corpse;
   - sets AIControllerClass to ABaseAIController and AutoPossessAI to PlacedInWorldOrSpawned (*engine names*);
   - sets bUseControllerRotationYaw false and the movement component's bOrientRotationToMovement true, so the character turns with its path.
2. Properties: npcId (FGuid, EditInstanceOnly, Replicated COND\_InitialOnly, problem 4), profile (TObjectPtr\<UDA\_NPCProfile>, EditAnywhere, Replicated COND\_InitialOnly: placed actors set it in the level; spawned ones get it from R14 before FinishSpawning), zoneId (FName, EditInstanceOnly: the zone a placed resident belongs to, read by the zone bake of Step 21), enemyAwareState (E\_EnemyAwareState, ReplicatedUsing OnRep\_enemyAwareState, COND\_None), appliedHealthMultiplier (float, server only, Step 22) and isSpawnPending (bool, server only).
3. **Ids.** In the editor, PostEditImport and PostDuplicate(duplicateForPIE) give a copy a new npcId only when duplicateForPIE is false (a PIE copy keeps the level's ids, so the baked zone list still matches), and OnConstruction gives an empty one a new GUID only in an editor world (WITH\_EDITOR and !GetWorld()->IsGameWorld()). The data check (Awaken.AI.Validate with a map open, and a map check) fails on a duplicate. A spawned character gets its id from FS\_NPCSpawnContext::npcId before it begins play. UAINPCLibrary::findByNpcId(world, id) answers the loaded actor on any machine (a small map kept by UAIServices from BeginPlay and EndPlay), for B21's instigator lookup. registerLoadedAI never overwrites an entry that points at a spawned copy (isSpawnPending), and unregister removes an entry only when it points at that actor, so a placed copy that destroys itself cannot hide R14's spawned NPC with the same id.
4. **When initialization runs** (problem 52). AutoPossessAI possesses the pawn in PostInitializeComponents, before BeginPlay, for placed and spawned pawns alike, and the World restore runs only after every level actor has begun play. So:
   - **A placed actor**: BeginPlay binds the movement component to the pawn's Ability System Component (problem 39). On the server, if AAwakenGameMode::isWorldRestored() is false, it waits for GameFlow.WorldRestored and initializes then; otherwise (a cell streamed in later) it initializes at once.
   - **A spawned actor**: R14's pre-spawn call, and Awaken.AI.SpawnTest until then, spawn it with SpawnActorDeferred, set profile and isSpawnPending = true, call FinishSpawning, then initializeFromSpawn(context), which forwards to initializeFromProfile. When R14 is built, ABaseAICharacter implements its IBPI\_SpawnLifecycle: onPreSpawn sets profile, npcId, zoneId and guardPointIndex from the context and sets isSpawnPending; onPostSpawn forwards to initializeFromSpawn; onPreDespawn with the reason Streamed is not a death (the R14 guide, Steps 2 and 18). Awaken.AI.SpawnTest is then replaced by R14's Awaken.AI.Spawn.
5. **initializeFromProfile(context)** runs once on the server. In order:
   0. shouldExistInWorld() (virtual, true here; R16's ANPC\_Base answers false for a story-only NPC when quests are off): false → destroy and stop.
   1. Peaceful: if the profile's faction is hostile to the Player faction and the difficulty is Peaceful, destroy and stop (problem 46).
   2. Dead placed actor: a resident id in UEnemyZoneSubsystem::isDeadResident (problems 30, 56), or a friendly id in UNPCRecordSubsystem::isDeadFriendly (problem 55): destroy and stop. A spawned actor (isSpawnPending) skips this check.
   3. UStatsLibrary::initializeNpcVitals(this, profile, healthMultiplier) — the multiplier is the context value for an enemy and 1 for everyone else; store it as appliedHealthMultiplier (problem 15, Step 22).
   4. UAbilityLibrary::grantNpcLoadout(this, profile) (problem 16).
   5. The components read their part of the profile: faction, duty (context dutyTag or the profile's defaultDuty), wounded thresholds, weapon priority and carried weapons, group and boss phases.
   6. UHarvestSourceComponent, if present: archetypeTag from harvestArchetypeTag when the designer left it empty (problem 23).
   7. Register with UAISimulationSubsystem and, when zoneId is set, with UEnemyZoneSubsystem as the loaded view of that resident.
   8. A friendly NPC asks UNPCRecordSubsystem for its record and restores it (Step 23).
   9. Last: the controller's startBehavior() configures the senses, sets the StateTree and starts it, guarded by a behaviorStarted flag so it runs exactly once (item 7).
6. **ABaseAIController** (AAIController). The constructor creates UAIPerceptionComponent (sets it with SetPerceptionComponent, *engine name*), UStateTreeAIComponent with SetStartLogicAutomatically(false) (*engine name*, StateTreeComponent.h line 113 in 5.8), UPerceptionComponent and UAIMemoryComponent. bWantsPlayerState stays false: NPCs have no PlayerState, which is what Combat and Carry already assume for an NPC.
7. **OnPossess** (*engine name*, server) only caches the pawn; it starts nothing, because it runs before the profile is read. **startBehavior()** (called by item 5.9): configure the senses (Step 6), load behaviorStateTree (normally already loaded with the profile's bundle), SetStateTree, StartLogic. **OnUnPossess** and the pawn's death: StopLogic("Dead"), and remove the pawn from the awareness registry and the simulation subsystem.
8. Override GetTeamAttitudeTowards (*engine name*, from IGenericTeamAgentInterface, AIModule GenericTeamAgentInterface.h line 92 in 5.8) to answer from the faction system: Friendly or Allied → Friendly, Hostile or AtWar → Hostile, everything else → Neutral. EQS and any engine query that filters by attitude then agrees with B12.
9. **Death.** UAIServices listens to Combat.Death on the server (one listener for all AI, Step 5) and, for an AI victim, first calls the victim's virtual onDeathConfirmed() (empty here; R16's ANPC\_Base ends its conversation with NPCDied there), then: for an AI victim: the controller stops the tree, the awareness registry drops it, the group is told (AI.Ally.Died or AI.Leader.Died, Step 13), the zone records the death (Step 21), a friendly NPC reports to R14 (Step 23). B12 does not destroy a body that B08 turns into a corpse. A victim with no UHarvestSourceComponent is destroyed by B12 after bodyRemovalDelaySeconds (problem 23). The enemy ragdoll is B08's (R07 status: "B08 owns the enemy corpse"), so B12 plays none.

**Code.**

```cpp
// Private/AINPCFramework/BaseAICharacter.cpp (selected)
ABaseAICharacter::ABaseAICharacter(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer.SetDefaultSubobjectClass<UAwakenMovementComponent>(ACharacter::CharacterMovementComponentName)){
    abilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    abilitySystem->SetIsReplicated(true);
    abilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
    coreVitals = CreateDefaultSubobject<UAS_CoreVitals>(TEXT("CoreVitals"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
    faction = CreateDefaultSubobject<UFactionComponent>(TEXT("Faction"));
    goal = CreateDefaultSubobject<UGoalComponent>(TEXT("Goal"));
    wounded = CreateDefaultSubobject<UWoundedComponent>(TEXT("Wounded"));
    weaponSelection = CreateDefaultSubobject<UWeaponSelectionComponent>(TEXT("WeaponSelection"));
    carry = CreateDefaultSubobject<UCarryComponent>(TEXT("Carry"));
    AIControllerClass = ABaseAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
}

void ABaseAICharacter::BeginPlay(){
    Super::BeginPlay();
    abilitySystem->InitAbilityActorInfo(this, this);   // every machine: the ASC needs its actor info for tags and cues
    if(UAwakenMovementComponent* movement = Cast<UAwakenMovementComponent>(GetCharacterMovement())){
        movement->bindAbilitySystem(abilitySystem);   // R07: an NPC binds its own component here (problem 39)
    }
    UAIServices::registerLoadedAI(this);              // the npcId lookup, every machine
    if(!HasAuthority() || isSpawnPending){
        return;   // a spawned actor is initialized by initializeFromSpawn
    }
    const AAwakenGameMode* gameMode = GetWorld()->GetAuthGameMode<AAwakenGameMode>();
    if(gameMode != nullptr && !gameMode->isWorldRestored()){
        waitForWorldRestored();   // problem 52: listens once to GameFlow.WorldRestored, then initializeFromProfile
        return;
    }
    initializeFromProfile(FS_NPCSpawnContext());
}

void ABaseAICharacter::initializeFromProfile(const FS_NPCSpawnContext& context){
    if(!HasAuthority() || isInitialized){
        return;
    }
    if(profile == nullptr){
        AI_LOG(Error, this, "%s has no NPC profile: not initialized", *GetName());
        return;
    }
    const bool isEnemy = UAINPCLibrary::isFactionHostileToPlayers(this, profile->factionTag);
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(isEnemy && difficulty != nullptr && difficulty->getDifficulty() == E_Difficulty::Peaceful){
        AI_LOG(Log, this, "%s removed: hostile on Peaceful (3.20)", *npcId.ToString());
        Destroy();
        return;
    }
    if(!isSpawnPending){
        const UEnemyZoneSubsystem* zones = UEnemyZoneSubsystem::get(this);
        const UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
        if((zones != nullptr && zones->isDeadResident(npcId)) || (records != nullptr && records->isDeadFriendly(npcId))){
            Destroy();   // a killed placed actor never comes back (problems 30, 55, 56)
            return;
        }
    }
    isInitialized = true;
    appliedHealthMultiplier = isEnemy ? (context.sourceTag.IsValid() ? context.healthMultiplier : UDifficultySubsystem::getEnemyHealthMultiplier(this)) : 1.0f;
    UStatsLibrary::initializeNpcVitals(this, profile, appliedHealthMultiplier);   // R08 edit: the multiplier is a parameter (problem 15)
    UAbilityLibrary::grantNpcLoadout(this, profile);
    faction->initialize(profile->factionTag);
    goal->initialize(*profile, context.dutyTag);
    wounded->initialize(*profile);
    weaponSelection->initialize(*profile);
    if(UHarvestSourceComponent* harvest = UHarvestSourceComponent::findOn(this)){
        if(!harvest->archetypeTag.IsValid()){
            harvest->archetypeTag = profile->harvestArchetypeTag;
        }
    }
    UAISimulationSubsystem::get(this)->registerAI(this);
    if(!zoneId.IsNone() || !context.zoneId.IsNone()){
        UEnemyZoneSubsystem::get(this)->linkLoadedResident(context.zoneId.IsNone() ? zoneId : context.zoneId, npcId, this, context.guardPointIndex);
    }
    if(profile->factionTag.IsValid() && UAINPCLibrary::isFriendlyFaction(this, profile->factionTag)){
        UNPCRecordSubsystem::get(this)->restoreInto(*this);   // Step 23
    }
    AI_LOG(Log, this, "AI %s initialized: profile %s, faction %s, duty %s", *npcId.ToString(), *profile->GetName(), *profile->factionTag.ToString(), *goal->getCurrentDuty().ToString());
    if(ABaseAIController* controller = Cast<ABaseAIController>(GetController())){
        controller->startBehavior();   // last: the tree never starts before the profile is applied
    }
}
```

```cpp
// Private/AINPCFramework/BaseAIController.cpp (selected)
ABaseAIController::ABaseAIController(){
    enginePerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("EnginePerception"));
    SetPerceptionComponent(*enginePerception);
    stateTree = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
    stateTree->SetStartLogicAutomatically(false);   // started in OnPossess, after the profile is read
    perception = CreateDefaultSubobject<UPerceptionComponent>(TEXT("Perception"));
    memory = CreateDefaultSubobject<UAIMemoryComponent>(TEXT("Memory"));
    bWantsPlayerState = false;
}

void ABaseAIController::OnPossess(APawn* inPawn){
    Super::OnPossess(inPawn);
    aiCharacter = Cast<ABaseAICharacter>(inPawn);   // runs before the pawn's BeginPlay: nothing is started here
}

void ABaseAIController::startBehavior(){
    const UDA_NPCProfile* profile = aiCharacter != nullptr ? aiCharacter->getProfile() : nullptr;
    if(behaviorStarted || profile == nullptr){
        return;
    }
    perception->configureFromProfile(*profile, *enginePerception);   // Step 6
    UStateTree* tree = profile->behaviorStateTree.LoadSynchronous();
    if(tree == nullptr){
        AI_LOG(Error, this, "%s: profile %s has no behaviorStateTree", *GetNameSafe(aiCharacter), *profile->GetName());
        return;
    }
    behaviorStarted = true;
    stateTree->SetStateTree(tree);
    stateTree->StartLogic();
}

ETeamAttitude::Type ABaseAIController::GetTeamAttitudeTowards(const AActor& other) const{
    const E_FactionRelationship relation = UAINPCLibrary::getRelation(GetPawn(), &other);
    if(relation == E_FactionRelationship::Hostile || relation == E_FactionRelationship::AtWar){
        return ETeamAttitude::Hostile;
    }
    if(relation == E_FactionRelationship::Friendly || relation == E_FactionRelationship::Allied){
        return ETeamAttitude::Friendly;
    }
    return ETeamAttitude::Neutral;
}
```

UAINPCLibrary has two hostility helpers: isFactionHostileToPlayers(worldContext, factionTag), used before the faction component is initialized, and isHostileToPlayers(actor), used everywhere else.

**Done when.** A Blueprint child BP\_AI\_Test with a profile, placed in TestMap, initializes on the host with one Log line after GameFlow.WorldRestored, has its health from the profile, runs its StateTree exactly once (visible in the StateTree debugger), and does not exist on Peaceful when its faction is hostile. One spawned through Awaken.AI.SpawnTest also starts its tree exactly once. Two copies placed by Alt-drag get different npcIds, PIE keeps the level's ids, and Awaken.AI.Validate fails on a forced duplicate.

### Step 5 — Factions, relationships and the seam owner

**Goal.** Every "is this hostile to that" question in the project has one answer, and Combat's faction seam reads it.

**Build.**

1. **UFactionRelationshipSubsystem** (UWorldSubsystem). At world start it loads every UDA\_FactionDefinition from the Asset Manager into a map (factionTag → relations). getRelation(factionA, factionB) answers from the map; a missing pair is Neutral; the same faction is Friendly. setRuntimeRelation(factionA, factionB, relation) exists for a later design need (§2: "this capability exists but nothing in the current design requires it on day one"); it is server only, logs, and is not saved in version one (PROPOSED).
2. **UFactionComponent** (pawn). Holds factionTag. getRelationTo(actor) reads the other actor's faction: an AI character's own component, or Faction.Player for any pawn controlled by a player and for any actor that carries Building.Flag.PlayerBase (3.5: one Player faction for players and everything they built, never per player). Any other actor is Neutral.
3. **Damage between players** (A26–A45 amendment) never changes a relation and creates no hostility. No B12 code listens to player-versus-player damage.
4. **UAINPCLibrary** (UBlueprintFunctionLibrary), the facade other frameworks call: getFactionOf(actor), getRelation(a, b), getRelationToPlayers(actor), isHostileToPlayers(actor), isFactionHostileToPlayers(worldContext, factionTag), isFriendlyFaction(worldContext, factionTag), isFriendlyNpc(actor), isPlayerDetected(player, referenceLocation), isPlayerHunted(player), findByNpcId(worldContext, id), findHitZoneFor(victim, bone, mesh), getPlayerIdentity(player).
5. **UAIServices** (UGameInstanceSubsystem, PROPOSED, problem 6). Initialize calls Collection.InitializeDependency for UInventoryServices, then registers itself in the seam registry for IBPI\_CombatFaction, IBPI\_CombatNoise and IBPI\_CheckpointGuardService. registerSeam replaces whatever is there, and Combat and Checkpoint register their stubs only when nothing is registered, so the order in which the subsystems start does not matter. It registers itself with USaveSubsystem as a gate source when a world begins (Step 8). Deinitialize undoes all of it.
6. **The Combat answers.** isFriendlyNpc\_Implementation(actor): the actor is an ABaseAICharacter and its relation toward Faction.Player is Friendly or Allied. isEnemy\_Implementation(actor): the relation toward Faction.Player is Hostile or AtWar (problem 7). Neither looks at an Actor Tag. After this step, a pawn tagged Awaken.FriendlyNpc with no B12 faction is an ordinary Neutral actor: update any test that relied on the tag.
7. **The death listener.** UAIServices also owns the one server listener for Combat.Death and Combat.DamageApplied for every AI character (cheaper than one listener per pawn). It forwards to the victim's components and the instigator's memory, and to the zone and awareness bookkeeping.

**Code.**

```cpp
// Private/AINPCFramework/AIServices.cpp (selected)
void UAIServices::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UInventoryServices>();
    UInventoryServices* registry = GetGameInstance()->GetSubsystem<UInventoryServices>();   // as UCombatServices::getRegistry does
    if(registry == nullptr){
        AI_LOG(Error, this, "UInventoryServices is missing: B12 seams not registered");
        return;
    }
    registry->registerSeam(UBPI_CombatFaction::StaticClass(), this);            // replaces UStubCombatFaction
    registry->registerSeam(UBPI_CombatNoise::StaticClass(), this);              // replaces UStubCombatNoise
    registry->registerSeam(UBPI_CheckpointGuardService::StaticClass(), this);   // replaces UStubCheckpointGuardService
    if(registry->getSeam(UBPI_AIPopulationService::StaticClass()) == nullptr){
        registry->registerSeam(UBPI_AIPopulationService::StaticClass(), NewObject<UStubAIPopulationService>(this));   // TEMPORARY, owner R14
    }
}

bool UAIServices::isFriendlyNpc_Implementation(AActor* actor){
    const ABaseAICharacter* character = Cast<ABaseAICharacter>(actor);
    if(character == nullptr){
        return false;
    }
    const E_FactionRelationship relation = UAINPCLibrary::getRelationToPlayers(character);
    return relation == E_FactionRelationship::Friendly || relation == E_FactionRelationship::Allied;
}

bool UAIServices::isEnemy_Implementation(AActor* actor){
    const E_FactionRelationship relation = UAINPCLibrary::getRelationToPlayers(actor);
    return relation == E_FactionRelationship::Hostile || relation == E_FactionRelationship::AtWar;
}
```

**Done when.** A player's hit on a friendly test NPC is refused at step 1 (TargetProtected, reason FriendlyNpc) and a hostile NPC's hit on a player is scaled at step 5, both through the real faction system with no Actor Tag. A Neutral wildlife profile is neither. Awaken.AI.Faction a b (section 8) prints the relation from both sides.

### Step 6 — Perception: vision, hearing, smell and the one hearing entry point

**Goal.** Each sense is an independent, data-configured module (3.2). Hearing comes from generated noise events, never from omniscient awareness. Every noise in the project reaches AI through one seam.

**Build.**

1. **Sense modules** (SenseModules.h). USenseModule is an abstract, EditInlineNew, DefaultToInstanced UObject with two virtual functions: configure(UAIPerceptionComponent&) and toRecord(const FAIStimulus&, AActor* source) → FS\_PerceptionRecord. A profile lists the modules it has (Step 3), so an NPC that cannot hear simply has no UHearingSense. A new sense is a new subclass and touches nothing else.
   - **UVisionSense**: sightRadiusCm, loseSightRadiusCm, peripheralVisionHalfAngleDegrees, maxAgeSeconds, and lightingFactor (PROPOSED: a multiplier applied at night through the Time phase, since "lighting" in 3.2 has no other source). configure builds a UAISenseConfig\_Sight (*engine name*) with SightRadius, LoseSightRadius, PeripheralVisionAngleDegrees and DetectionByAffiliation set to detect enemies, neutrals and friendlies (**verify**: AISenseConfig\_Sight.h lines 28 to 41). B12 filters by faction itself (item 3), so the engine's affiliation filter lets everything through.
   - **UHearingSense**: hearingRangeCm, maxAgeSeconds. configure builds a UAISenseConfig\_Hearing (HearingRange, DetectionByAffiliation as above).
   - **USmellSense**: smellRadiusCm. In version one it configures nothing and never produces a record: smell is an extension point only (§16: "smell system specifics" are unresolved). Its existence proves the plug-in path.
2. **UPerceptionComponent** (controller). configureFromProfile runs each module's configure, then RequestStimuliListenerUpdate (*engine name*). It binds OnTargetPerceptionUpdated (*engine name*, **verify**: AIPerceptionComponent.h line 423) and turns each stimulus into a record through the module that matches the stimulus's sense class.
3. **The pipeline's first two stages** (3.11: Perception → Threat Detection). For each record: drop it when the subject is the NPC itself or an actor of the same group; ask the faction relation; write the record to memory (Step 7). A sensed actor whose relation is Hostile or AtWar is a threat candidate and goes to target acquisition (Step 7). Everything else, Suspicious included, stays a memory record only (a Suspicious faction is watched, not attacked, until a designer rule says otherwise). Raise AI.Perception.Detected (FS\_AIPerceptionMessage) on the first record of a subject.
4. **The hearing entry point** (problem 8). UAIServices::reportNoise\_Implementation(location, loudness, noiseTag, instigator) is IBPI\_CombatNoise. On the server only, it looks up radiusCm for noiseTag in UAINPCSettings::noiseList (a missing tag logs one Warning per tag and is dropped, problem 10), multiplies by loudness, and calls UAISense\_Hearing::ReportNoiseEvent(world, location, 1.0f, instigator, radiusCm × loudness, noiseTag.GetTagName()) (*engine name*, **verify**: AISense\_Hearing.h line 106). The listener's hearingRangeCm limits how far that NPC can hear at all.
5. **The callers.** Combat (the firearm shot) and R07 (reportMovementNoise) already call UCombatServices::reportNoise, which now reaches B12. Replace the body of UInteractionComponent::reportHearingStimulus (B18, InteractionComponent.cpp) with a call to UCombatServices::get(instigator)->reportNoise (the function is static and has no world of its own, so the instigator is the context), and remove its PLACEHOLDER comment, so B18 3.9 noises reach the same seam (PROPOSED edit to B18, section 7.1). Fill the noiseTag of R07's movement noise rows (Walk, Crouch, Sprint; climbing uses Walk, A117) and of the interaction noise data (Build, Break, ItemDropped), and set their loudness to 1.0 (problem 10: the project defaults are 0.2 and 0). The owner of each other loud action raises its own (A87): Combat raises Noise.Fight when a melee swing hits (PROPOSED edit to R03, one call beside the existing firearm one).
5a. **AI movement makes no noise** (problem 54). R07's reportMovementNoise runs for every authority owner of UAwakenMovementComponent, AI characters included. PROPOSED edit to R07: it returns unless CharacterOwner->IsPlayerControlled(). A87 lists only the noise a player makes.
6. **Whose noise counts.** A heard noise from an actor whose relation to the listener is Friendly or Allied is a memory record of low importance and never a threat (an NPC does not flee from its own camp's axe). The noise record says "unknown noise, direction, confidence" (3.3): confidence falls with distance over the heard range, and the record has no subject when the listener cannot see the instigator (the engine stimulus still carries the instigator; B12 hides it from the decision until another sense confirms it).
7. **River current** (A97): the push is R07's. Perception is not affected.

**Code.**

```cpp
// Private/AINPCFramework/AIServices.cpp — the one hearing entry point of the project
void UAIServices::reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator){
    UWorld* world = instigator != nullptr ? instigator->GetWorld() : nullptr;
    if(world == nullptr || world->GetNetMode() == NM_Client){
        return;   // server only (B18 3.9, R03 3.4a)
    }
    const float radiusCm = UAINPCSettings::get()->findNoiseRadius(noiseTag);
    if(radiusCm <= 0.0f){
        if(!warnedNoiseTags.Contains(noiseTag)){
            warnedNoiseTags.Add(noiseTag);
            AI_LOG(Warning, world, "noise %s has no row in the noise list: not heard", *noiseTag.ToString());
        }
        return;
    }
    const float heardRangeCm = radiusCm * FMath::Max(0.0f, loudness);
    UAISense_Hearing::ReportNoiseEvent(world, location, 1.0f, instigator, heardRangeCm, noiseTag.GetTagName());
    AI_LOG(Verbose, world, "noise %s by %s at %s, range %.0f", *noiseTag.ToString(), *GetNameSafe(instigator), *location.ToCompactString(), heardRangeCm);
}
```

```cpp
// Private/AINPCFramework/PerceptionComponent.cpp (selected)
void UPerceptionComponent::onTargetPerceptionUpdated(AActor* source, FAIStimulus stimulus){
    const APawn* self = getControlledPawn();
    if(source == nullptr || self == nullptr || source == self){
        return;
    }
    const USenseModule* module = findModuleFor(stimulus.Type);   // the module whose engine sense produced it
    if(module == nullptr){
        return;
    }
    FS_PerceptionRecord record = module->toRecord(stimulus, source);
    const E_FactionRelationship relation = UAINPCLibrary::getRelation(self, source);
    UAIMemoryComponent* memory = getMemory();
    const bool isFirstRecord = !memory->hasRecordOf(source);
    memory->writeRecord(record, relation);   // Step 7 decides target acquired / lost from here
    if(isFirstRecord){
        FS_AIPerceptionMessage message;
        message.npc = const_cast<APawn*>(self);
        message.target = source;
        message.senseTag = record.senseTag;
        AIMessages::raise(this, T_AI_Perception_Detected, message);
    }
}
```

**Done when.** A profile with vision only never reacts to a sound behind it; a profile with hearing only reacts to a sprint but not to a crouch at the same distance; a firearm shot is heard farther than a sprint (test 3 of section 8.4). The interaction placeholder line is gone from the log and a build action is heard. A noise tag with no row logs one Warning and nothing else.

### Step 7 — Memory, imperfect knowledge and target acquisition

**Goal.** An NPC knows only what it perceived, with a confidence that decays (3.3). Acquiring and losing a target is one rule in one place, because the awareness registry, the music and the StateTree all depend on it.

**Build.**

1. **UAIMemoryComponent** (controller) keeps one FS\_PerceptionRecord per subject and record type, plus subjectless noise records. writeRecord refreshes an existing record (location, confidence, timestamp) instead of adding a second one. The decay rate and importance of a record come from the profile by recordTypeTag (memoryDecayPerSecond, memoryImportance).
2. **Decay without ticking** (Doc02 §5). A record's current confidence is computed when read: confidence − decayRate × (now − timestamp), floored at 0. One short repeating server timer per memory component (interval from the tier, Step 18) removes records whose confidence is 0 and checks the target rules below. A component with no records clears its timer.
3. **Target acquired.** A subject becomes the NPC's acquired target when both hold: its relation is Hostile or AtWar (problem 7); and it was located by a sense the profile has (vision; or hearing for a profile without vision, 3.2: a hear-but-not-see creature must be able to fight), or it damaged the NPC (an unseen attacker, Step 15 item 7). For a profile with vision, a subjectless noise never acquires: it is investigated, not attacked. Fear never blocks acquisition: the fear reaction Ignore means "ignore this fear source" (3.4), and what the NPC does about a target it fears is the threat evaluation of Step 12. Raise AI.Target.Acquired (FS\_AIPerceptionMessage) once, tell the awareness registry (Step 8), set enemyAwareState to Aware (Step 9), and send the StateTree event AI.Target.Acquired with the target in the payload (Step 11).
4. **Target lost.** The acquired target is lost when its record's confidence reaches 0, when it dies (Combat.Death), when it is destroyed or streamed out, or when the unreachable rule gives up on it (Step 17 step 4). Raise AI.Target.Lost once and undo item 3.
5. **Remembered is not aware** (S5-F24). A record that is no longer refreshed by a sense counts as "detected" for 3.22 only while now − timestamp is at most rememberedDetectionAgeSeconds and the NPC is within the nearby distance. Step 8 asks memory for exactly that through isFreshEnough(record).
6. **Known bodies, wounded allies, structures and resources** (3.3) are records with subjects and the AI.Memory.Body, WoundedAlly, Structure and Resource types, written by the StateTree tasks that see them and read by rescue (Step 16) and breach (Step 17).
7. **Sharing.** A warning carries only what the sender's memory holds (Step 12). Nothing copies one NPC's memory into another.

**Code.**

```cpp
// Private/AINPCFramework/AIMemoryComponent.cpp (selected)
float UAIMemoryComponent::getCurrentConfidence(const FS_PerceptionRecord& record) const{
    const double now = GetWorld()->GetTimeSeconds();
    return FMath::Max(0.0f, record.confidence - record.decayRate * static_cast<float>(now - record.timestamp));
}

bool UAIMemoryComponent::isFreshEnough(const FS_PerceptionRecord& record) const{
    const double age = GetWorld()->GetTimeSeconds() - record.timestamp;
    return age <= UAINPCSettings::get()->rememberedDetectionAgeSeconds;   // inclusive (Doc02 19.9)
}

void UAIMemoryComponent::evaluateTarget(){
    AActor* current = acquiredTarget.Get();
    if(current != nullptr){
        const FS_PerceptionRecord* record = findRecord(current, T_AI_Memory_Enemy);
        if(record == nullptr || getCurrentConfidence(*record) <= 0.0f || isTargetGivenUp){
            loseTarget(current);
        }
        return;
    }
    AActor* best = pickBestThreat();   // highest importance x confidence among Hostile/AtWar subjects located by a sense
    if(best != nullptr){
        acquireTarget(best);
    }
}
```

**Done when.** An enemy that sees a player acquires it once (one AI.Target.Acquired line); when the player hides behind a wall the confidence falls and AI.Target.Lost follows after the data time; a sound behind a wall writes a subjectless noise record and acquires nothing. Awaken.AI.Memory (section 8) prints every record with its current confidence.

### Step 8 — The awareness registry and the save, sleep and Talk gates

**Goal.** One server-side answer to "is any hostile aware of this player?" that never scans NPCs, used by all three gates (3.22).

**Build.**

1. **UAwarenessRegistry** (UWorldSubsystem). ShouldCreateSubsystem returns false on a client (NM\_Client), so clients have no registry and cannot answer: the gates are server checks (3.22). Data: TMap\<TWeakObjectPtr\<AActor>, TSet\<TWeakObjectPtr\<ABaseAICharacter>>> from target to the NPCs that have it acquired (problem 13). A second small map remembers, per NPC, its current target, so removal is O(1).
2. **Updates come only from Step 7**: addAwareness(npc, target) on AI.Target.Acquired, removeAwareness(npc) on AI.Target.Lost, on death, on destruction and streaming out (EndPlay with RemovedFromWorld or Destroyed), and when the NPC moves to a tier that does not perceive (Step 18). Streaming out is not a death (3.22): nothing else happens.
3. **The queries.** Both run on the server only and say nothing about which NPC is aware.
   - **isPlayerDetected(player, referenceLocation = invalid).** The reference point is referenceLocation when given, else the player's pawn location. True when an NPC in the player's set is within nearbyDistanceCm of the reference point (inclusive, S5-F36) and its relation to the Player faction is Hostile or AtWar. Also true when an NPC with a fresh memory record of the player (Step 7 item 5) is within the nearby distance (S5-F24): the memory component reports such NPCs to the registry with addRemembered and removeRemembered as records age, so the query still never scans.
   - **isPlayerHunted(player).** True when the player's set holds any Hostile or AtWar NPC, at any distance (S5-F02).
   - **isActorThreatened(actor)** (PROPOSED, guide, problem 13). The Essential rule (Step 16), read as 3.21 says, "no aware hostile within the nearby distance": true when a hostile NPC that has this actor as its acquired target is within nearbyDistanceCm of it. It reads the actor's own entry, so it never scans. Because the hour must be free of combat throughout, the registry does not wait to be asked: addAwareness calls UWoundedComponent::noteCombat on an Essential NPC that becomes a target, and each memory refresh of such a hostile within the nearby distance calls it again (Step 16 item 5).
   - On Peaceful there are no hostile NPCs, so every answer is no without a special case.
4. **The save gate.** UAIServices implements IBPI\_SaveGateSource: getSaveRefusalReason\_Implementation(requester) returns Interaction.FailReason.EnemyAware when isPlayerDetected(requester) (measured from the player who asks, 3.22), else an empty tag. shouldKeepPreviousCharacterFile\_Implementation returns false (B12 has no opinion). UAIServices registers with USaveSubsystem::registerGateSource when a world begins and unregisters when it ends.
5. **The sleep gate.** AAwakenPlayerState::hasAwareHostileNearby\_Implementation forwards to UAINPCLibrary::isPlayerDetected(this). The registration cancel of UTimeSubsystem::onSleepMonitor uses the same call. The registration itself does not ask yet (problem 11): PROPOSED edit to R12, UTimeSubsystem::requestSleepTimeSkip refuses with Interaction.FailReason.EnemyAware when hasAwareHostileNearby(player) is true, so a hunted player cannot register at all (3.22: "refused while an enemy nearby is aware"). PROPOSED edit to R12 (problem 12): pass registrations[index].sleepObjectLocation through a new interface function hasAwareHostileNear(FVector location), so the distance is measured from the sleep object as 3.22 says.
6. **The Talk gate.** FDialogueSeams::isPlayerHunted keeps its test override and then returns UAINPCLibrary::isPlayerHunted(player). Remove the TODO\_B12 comment. A dialogue started by a trigger volume uses the same check (S5-F02), which is R11's code path already.
7. **The three gates read one value.** nearbyDistanceCm is read only by the registry. The Talk check uses no distance.

**Code.**

```cpp
// Private/AINPCFramework/AwarenessRegistry.cpp (selected)
bool UAwarenessRegistry::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(outer);
}

bool UAwarenessRegistry::isPlayerDetected(const APlayerState* player, const FVector& referenceLocation, bool hasReference) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;   // non-const: the map key is TWeakObjectPtr<AActor>
    if(pawn == nullptr){
        return false;
    }
    const FVector reference = hasReference ? referenceLocation : pawn->GetActorLocation();
    const float nearbySquared = FMath::Square(UAINPCSettings::get()->nearbyDistanceCm);
    auto isNearHostile = [&](const TWeakObjectPtr<ABaseAICharacter>& weakNpc){
        const ABaseAICharacter* npc = weakNpc.Get();
        return npc != nullptr && UAINPCLibrary::isHostileToPlayers(npc)
            && FVector::DistSquared(npc->GetActorLocation(), reference) <= nearbySquared;   // exactly 30 m counts (S5-F36)
    };
    if(const TSet<TWeakObjectPtr<ABaseAICharacter>>* aware = awareByTarget.Find(pawn)){
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *aware){
            if(isNearHostile(npc)){
                return true;
            }
        }
    }
    if(const TSet<TWeakObjectPtr<ABaseAICharacter>>* remembered = rememberedByTarget.Find(pawn)){
        for(const TWeakObjectPtr<ABaseAICharacter>& npc : *remembered){
            if(isNearHostile(npc)){
                return true;   // a fresh memory record counts (S5-F24)
            }
        }
    }
    return false;
}

bool UAwarenessRegistry::isPlayerHunted(const APlayerState* player) const{
    APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    const TSet<TWeakObjectPtr<ABaseAICharacter>>* aware = pawn != nullptr ? awareByTarget.Find(pawn) : nullptr;
    if(aware == nullptr){
        return false;
    }
    for(const TWeakObjectPtr<ABaseAICharacter>& npc : *aware){
        if(npc.IsValid() && UAINPCLibrary::isHostileToPlayers(npc.Get())){
            return true;   // any distance (S5-F02)
        }
    }
    return false;
}
```

The sets are keyed by the player's pawn, because the pawn is what perception senses. A respawned player has a new pawn and therefore starts with no awareness, which is correct: the old pawn's entries are removed by the target-lost rule when it is destroyed.

**Done when.** With a hostile NPC that sees the player at 29.9 m and at exactly 30 m, the save is refused with EnemyAware, and at 30.1 m it is allowed. A distant archer that sees the player blocks Talk but not the save. A sleep registration is cancelled when an enemy acquires the player. A client's hold-to-save is refused by the host and the client cannot skip the check. Test 4 of section 8.4.

### Step 9 — The replicated aware state and the music

**Goal.** Clients see whether each enemy is Idle, Aware or Fighting through one small replicated field, and nothing else of the AI's knowledge (3.11a).

**Build.**

1. enemyAwareState on ABaseAICharacter: E\_EnemyAwareState, ReplicatedUsing OnRep\_enemyAwareState, COND\_None, not saved. Only the server writes it, through setEnemyAwareState, and only when the value changes.
2. The rule: Fighting while the NPC is in a combat state of its tree (the StateTree combat subtree enters and exits it through a task, Step 11); Aware while it has an acquired target and is not fighting; Idle otherwise.
3. The host raises the local delegate onEnemyAwareStateChanged in setEnemyAwareState (a listen server gets no OnRep). Clients raise it in OnRep\_enemyAwareState. Animation reads the same field.
4. IBPI\_AudioDangerSource on ABaseAICharacter: getDangerLevel\_Implementation maps E\_EnemyAwareState to E\_AudioDangerLevel one to one. getDangerWeight\_Implementation returns the profile's dangerWeight. A friendly NPC answers Idle always: the music's danger estimate is about enemies (R09 3.8).
5. Nothing else about perception, memory or targets replicates (§11).

**Done when.** On a listen server with one client, both machines' music rises when an enemy sees either player and falls when it loses them. Awaken.AI.State run on the client (it reads only what that machine has) shows the enemy's aware state and the other replicated fields, and nothing from perception or memory.

### Step 10 — Goals, duties, orders and the scene hand-off

**Goal.** Every NPC has a primary duty and an interruption stack (3.10). Players' orders are host-validated requests (3.5, Doc02 19.6). A scene borrows the NPC and gives its duty back.

**Build.**

1. **UGoalComponent** (pawn, server logic). State: currentDuty (AI.Duty.\* tag), the duty's parameters (from UDA\_DutyDefinition), orderTag and orderingPlayer (weak PlayerState plus its PlayerIdentity string for the save), basePost (the location Standby returns to: the placed location, or the found place for friendly NPCs), and the interruption stack (the tags of the interruptions in progress, AI.State.\*).
2. **Duties drive the tree through one linked-asset state.** The NPC's root StateTree has a state tagged AI.Duty.Current of type Linked Asset (problem 34). setDuty(dutyTag) finds the UDA\_DutyDefinition for the tag in the profile's duties, calls AddLinkedStateTreeOverrides(T\_AI\_Duty\_Current, its FStateTreeReference) on the controller's StateTree component (*engine name*, StateTreeComponent.h line 101 in 5.8; **verify** that an override is accepted with UStateTreeAIComponentSchema: the 5.8 comment says overrides must use the StateTreeComponentSchema schema, which the AI schema derives from), sends AI.Event.OrderChanged (the root tree has a transition on that event that leaves and re-enters the Duty state, so the new subtree is linked even when the Duty state was active), raises AI.Duty.Changed (FS\_AIDutyMessage) and mirrors the duty as a replicated loose tag on the ASC (SetLooseGameplayTagCount with TagOnly, the Carry pattern) for animation and UI. A duty tag that the profile does not provide is refused with AI.FailReason.UnknownDuty.
3. **Interruptions** (3.10). An interruption (a threat response, a rescue, a group command) is pushed on the stack and handled by the tree's interrupt states (Step 11). When it ends it is popped, and the tree falls back to the AI.Duty.Current state, which resumes the duty "where appropriate": a duty subtree reads the duty's saved progress (the gather spot, the patrol index) from UGoalComponent rather than restarting.
4. **Orders** (problem 20). requestOrder(APlayerState\* orderingPlayer, FGameplayTag dutyTag) and requestOrderFromClient (a Server RPC on the player's controller-side interaction path that ends in the same function, PROPOSED: R11's choice effect calls it on the host) run the host checks of Doc02 19.6 in order: authority; the NPC is friendly (AI.FailReason.NotFriendly otherwise); the NPC is not held by a scene (sceneControlCount > 0 refuses with Interaction.FailReason.Busy: one owner at a time, R16 3.4, so a scene's hand-back never overwrites an accepted order); the ordering player is not incapacitated; the duty is one of the NPC's duties. Any player may order any NPC; the last order wins (3.5). The function returns the refusal tag or an empty tag. An accepted order calls setDuty and records orderTag and orderingPlayer.
5. **Follow Player** (3.5, S5-F17, problem 50). While orderTag is AI.Duty.FollowPlayer, one server timer (followCheckIntervalSeconds) checks UInventoryServices::isIncapacitated(orderingPlayer) and whether the player's PlayerState still exists. If the player is Downed, dead or has left, the NPC reverts to AI.Duty.Standby at basePost and the order is cleared. A Follow NPC defends the player and stays with it (3.11 row 2): that is the follow subtree's interrupt rule, Step 12.
6. **The scene hand-off** (problem 35). suspendForScene() increments sceneControlCount; the first call stores currentDuty, adds the hold reason AI.State.Frozen.Scene on the controller (problem 57: the hold set pauses the tree and stops movement, Step 18) and adds AI.State.Suspended. resumeAfterScene() decrements it; when it reaches 0 it removes the tag and the hold reason, and restores the stored duty (not a default, R16 3.6). For AI characters that are not an R16 ANPC\_Base (enemies can be scene-tagged at an enemy base, R17 3.3), and until R16 is built for friendly NPCs too: UGoalComponent registers, on the server only (clients also raise a local SceneStarted), a listener for Cinematic.SceneStarted and Cinematic.SceneEnded. On SceneStarted, when its pawn is in FS\_CinematicSceneMessage::actors, it calls suspendForScene and records the message's sceneTag and player. On SceneEnded it resumes by matching that recorded sceneTag and player, never by the actors list, which may be empty on SceneEnded (S\_CinematicFramework.h). When R16 lands, ANPC\_Base calls the two functions for friendly NPCs and this listener returns early for an ANPC\_Base; it stays for every other AI character (the R16 guide, problem 30).
7. **Saving the goal** of a friendly NPC: duty, order, ordering player identity and basePost go into FS\_NPCRecord (Step 23). An enemy's goal is never saved: enemies are re-created at their posts (§12).

**Code.**

```cpp
// Private/AINPCFramework/GoalComponent.cpp (selected)
FGameplayTag UGoalComponent::requestOrder(APlayerState* orderingPlayer, FGameplayTag dutyTag){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_AI_FailReason_NotServer.GetTag();
    }
    UAIServices* services = UAIServices::get(this);
    if(services == nullptr || !IBPI_CombatFaction::Execute_isFriendlyNpc(services, const_cast<AActor*>(owner))){
        return T_AI_FailReason_NotFriendly.GetTag();
    }
    if(sceneControlCount > 0){
        return T_Interaction_FailReason_Busy.GetTag();   // held by a scene (R16 3.4)
    }
    const UInventoryServices* inventoryServices = UInventoryServices::get(this);
    if(orderingPlayer == nullptr || (inventoryServices != nullptr && inventoryServices->isIncapacitated(orderingPlayer))){
        return T_Interaction_FailReason_NotAllowedInState.GetTag();
    }
    if(findDutyDefinition(dutyTag) == nullptr){
        return T_AI_FailReason_UnknownDuty.GetTag();
    }
    orderTag = dutyTag;
    orderingPlayerRef = orderingPlayer;
    orderingPlayerIdentity = UAINPCLibrary::getPlayerIdentity(orderingPlayer);   // B19 PlayerIdentity, the saved form
    setDuty(dutyTag);
    if(dutyTag == T_AI_Duty_FollowPlayer){
        startFollowWatch();
    }
    AI_LOG(Log, this, "order %s accepted for %s from %s", *dutyTag.ToString(), *GetNameSafe(owner), *orderingPlayerIdentity);
    return FGameplayTag();
}

void UGoalComponent::suspendForScene(){
    sceneControlCount++;
    if(sceneControlCount > 1){
        return;   // counted requests: only the first one stores the duty (R16 3.2, R17 3.4)
    }
    dutyBeforeScene = currentDuty;
    if(ABaseAIController* controller = getAIController()){
        controller->addHold(T_AI_State_Frozen_Scene);   // the one hold set: pauses the tree and stops movement (Step 18)
    }
    setStateTag(T_AI_State_Suspended, true);
}
```

**Done when.** A friendly NPC gathers by default; the dev command Awaken.AI.Order Follow makes it follow the commanding player; when that player is Downed it goes back to Standby at its base within one check interval; two players ordering one after the other leaves the last order in force. A scene that lists the NPC pauses it and gives the same duty back; two overlapping scenes give it back only after the second ends.

### Step 11 — The StateTree: schema, inputs, outputs and composition

**Goal.** StateTree is the decision technology (§14, D3). It runs on the server only, receives everything as events or context, acts only through GAS and movement, and is composed of separate assets, never one monolithic tree.

**Build.**

1. **Schema.** Every B12 tree uses UStateTreeAIComponentSchema (*engine name*) with AIControllerClass = ABaseAIController and the context actor class ABaseAICharacter, so tasks bind to the pawn's components directly. **verify** the field names in StateTreeAIComponentSchema.h (AIControllerClass is at line 37 in 5.8).
2. **Where it runs** (§14.1): the StateTree component lives on the controller, which exists only on the server. Clients never run AI.
3. **What goes in** (§14.1): the tree does not poll other frameworks. Each input arrives one way:

| Input | Arrives as | Sent by |
| --- | --- | --- |
| Target acquired or lost | StateTree events AI.Target.Acquired, AI.Target.Lost (payload FS\_AIPerceptionMessage) | Step 7 |
| A threat warning | Event AI.Event.ThreatWarning (payload FS\_ThreatWarning) | Step 12 |
| A player order or a duty change | Event AI.Event.OrderChanged | Step 10 |
| A group command | Event AI.Event.GroupCommand (payload FS\_AICommandMessage) | Step 13 |
| Damage, the wounded state | Events AI.Event.Damaged and AI.Event.WoundedChanged | Steps 15, 16 |
| The Time phase | Event AI.Event.TimePhase, and the context value UGoalComponent::isInActivityWindow | Step 19 |
| A boss phase | Event AI.Phase.Changed | Step 20 |
| Capabilities, fear, wounded state, tier | Context values read by B12's conditions | Steps 3, 13, 16, 18 |

4. **What comes out** (§14.1): abilities through GAS (UAbilitySystemComponent::TryActivateAbilitiesByTag, *engine name*), movement through the controller (MoveToActor, MoveToLocation, *engine names*) and the engine's StateTree MoveTo task, attacks through UCombatComponent::requestAttack (Step 15), carry through UCarryComponent (Step 16). No task writes health or inventory.
5. **C++ tasks and conditions** (AIStateTreeTasks.h, AIStateTreeConditions.h). The per-tick cost and the rules that must not be re-authored per creature are C++ (§13); the tuning is data. Each task is a USTRUCT deriving from FStateTreeTaskCommonBase (*engine name*) with its own instance data struct, implementing EnterState, Tick and ExitState (*engine names*, **verify** the 5.8 signatures in StateTreeTaskBase.h). Names follow Doc02 20.2 (FS\_ prefix):

| Task / condition | Does | Step |
| --- | --- | --- |
| FS\_AITaskRunDuty | Nothing itself: marks the linked-asset state as the duty, so the duty subtree runs | 10 |
| FS\_AITaskMoveToPost | Walks to basePost or the zone post, then succeeds | 10, 17 |
| FS\_AITaskFollowPlayer | Keeps within a follow distance of the ordering player | 10 |
| FS\_AITaskEvaluateThreat | Runs evaluateThreatResponse and writes the chosen response to instance data | 12 |
| FS\_AITaskFlee, FS\_AITaskHide | Moves away from the threat to safety (EQS query in data), or to cover | 12, 13 |
| FS\_AITaskWarnAllies | Calls broadcastThreatWarning | 12 |
| FS\_AITaskAttackTarget | Selects the weapon, closes in, requests attacks; sets Fighting while active | 15 |
| FS\_AITaskReachTarget | The unreachable fallback order of 3.17 | 17 |
| FS\_AITaskActivateAbility | Activates an ability by tag (a dodge, a block, a special ability, 3.16) | 15 |
| FS\_AITaskRescueAlly | BeginRescue, then BeginCarryAlly to safety | 16 |
| FS\_AIConditionHasCapability | The profile has an AI.Capability.\* tag | 3 |
| FS\_AIConditionWoundedAtLeast | woundedState is at least a value | 16 |
| FS\_AIConditionResponseIs | The evaluated threat response equals a value | 12 |
| FS\_AIConditionHasOrder | The current order or duty matches a tag | 10 |
| FS\_AIConditionInActivityWindow | The Time phase allows the NPC to be active | 19 |

6. **Composition** (§14, §14.1). The root tree of a profile has these top-level states, in priority order, each a linked subtree asset: Wounded (WoundedAtLeast the profile's incapacitating state), Interrupt (threat response and combat, entered by the threat events), GroupCommand (entered by AI.Event.GroupCommand, for group members), Duty (the AI.Duty.Current linked asset, the fallback). Combat, Wounded and Rescue, and Group Commands are their own assets, shared between profiles. A new creature combines existing assets; a new behavior is a new subtree asset.
7. **Ticking.** The StateTree component's tick interval is set by the simulation tier (Step 18). Every pause goes through the controller's hold set, which alone calls PauseLogic and ResumeLogic (problem 57, Step 18).
8. **Spawning** (§14.1, R14 3.12). Behavior starts when the controller starts the tree on the server, after initializeFromProfile (Step 4).
9. **Content to author** (not code): ST\_AI\_Root\_Wildlife, ST\_AI\_Root\_Predator, ST\_AI\_Root\_Human, ST\_AI\_Root\_Survivor (the four starting kinds, A100), the shared subtrees ST\_AI\_Combat, ST\_AI\_Wounded, ST\_AI\_GroupCommand, and one subtree per duty (ST\_Duty\_GatherWood, ST\_Duty\_GuardBase, ST\_Duty\_FollowPlayer, ST\_Duty\_Patrol, ST\_Duty\_Standby).

**Code.**

```cpp
// Public/AINPCFramework/AIStateTreeTasks.h (one task in full; the others follow the same shape)
USTRUCT()
struct THEAWAKEN_API FS_AITaskEvaluateThreatInstanceData{
    GENERATED_BODY()

    // Category "Context": bound to the AI schema's Actor context, which is the controlled pawn (an ABaseAICharacter).
    UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ABaseAICharacter> character = nullptr;
    UPROPERTY(EditAnywhere, Category = "Input") FS_ThreatWarning warning;   // bound to the event payload
    UPROPERTY(EditAnywhere, Category = "Output") E_ThreatResponse response = E_ThreatResponse::Ignore;
};

USTRUCT(meta = (DisplayName = "Awaken: Evaluate Threat", Category = "Awaken|AI"))
struct THEAWAKEN_API FS_AITaskEvaluateThreat : public FStateTreeTaskCommonBase{
    GENERATED_BODY()

    using FInstanceDataType = FS_AITaskEvaluateThreatInstanceData;

    virtual const UStruct* GetInstanceDataType() const override{
        return FInstanceDataType::StaticStruct();
    }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& context, const FStateTreeTransitionResult& transition) const override;
};
```

The pawn reaches the task through its instance data, bound to the schema's context in the editor. An external data handle (TStateTreeExternalDataHandle) would also work, but it is a plain member, not a UPROPERTY, and needs a Link(FStateTreeLinker&) override that calls LinkExternalData; the instance-data binding is simpler. The engine's virtual names (GetInstanceDataType, EnterState) keep their spelling; the parameters are the project's camelCase. **verify** the EnterState signature in the 5.8 StateTreeTaskBase.h.

**Done when.** The four root trees run in PIE on the host only (the client's StateTree debugger shows nothing). A duty change links the new subtree and re-enters the Duty state (the rest of the tree keeps running). No task writes health: grep finds no modifyHP, SetNumericAttributeBase or inventory call in AIStateTreeTasks.cpp.

### Step 12 — The threat response pipeline and warnings

**Goal.** The pipeline is strictly staged, Perception → Threat Detection → Threat Evaluation → Warning/Information Sharing → Individual Decision (3.11). There is no "enemy detected → attack" rule anywhere. The same warning produces different outcomes in different NPCs.

**Build.**

1. **Threat evaluation** (evaluateThreatResponse(warning, context), §9). Inputs, all from the NPC itself: its current order and duty (UGoalComponent), whether it is inside its base or defended site (the distance from basePost or the zone volume, data), its fear value and fear reactions (Step 13), its wounded state, its capabilities, and its faction relation to the threat. Output: one E\_ThreatResponse.
2. **The default table is data** (3.11), threatResponseDefaults in UAINPCSettings, overridable row by row on the profile (threatResponseOverrides). FS\_ThreatResponseRow: situationTag (PROPOSED: AI.Situation.AwayOnDuty, FollowingPlayer, OnStandby, InsideBase) → response. The four rows:

| Situation | Default response |
| --- | --- |
| AI.Situation.AwayOnDuty (gathering, exploring away from base) | Flee toward safety, then Warn. The discoverer is not automatically the one who fights |
| AI.Situation.FollowingPlayer | Defend, staying with the player |
| AI.Situation.OnStandby | Defend the assigned area |
| AI.Situation.InsideBase | Defend directly: never "flee toward base" when already there |

3. **Fear overrides the table** for that NPC: a fear reaction stronger than the response wins (Flee, Hide, Freeze, Avoid, RefuseToEngage), and a fearless profile ignores fear. An enemy's root tree uses its own rows (a predator's AwayOnDuty row may be Attack: this is data, not a universal rule).
4. **Warnings** (broadcastThreatWarning(warning), §9). The sender builds FS\_ThreatWarning from its own memory only (3.3): the location and direction of the record, its confidence, the sense that produced it, the faction tag only if it saw the threat, and the approximate size only if it saw more than one. Receivers are the NPCs of the same group, plus friendly NPCs within a warning radius (data on the profile) whose relation to the sender is Friendly or Allied. Each receiver gets the StateTree event AI.Event.ThreatWarning with the payload and runs its own evaluation. A warning is information, not a command (3.11).
5. **Warning the player** (3.11 row 1) happens through presentation: the sender raises Cosmetic.Event.AI.ThreatWarned through B21's channel at its location (A89). Audio and VFX play the shout on every machine. The warning itself never reaches a client (§11).
6. AI.State.Warning is set on the sender while the warn task runs, for animation.

**Code.**

```cpp
// Private/AINPCFramework/GoalComponent.cpp — the evaluation (selected)
E_ThreatResponse UGoalComponent::evaluateThreatResponse(const FS_ThreatWarning& warning) const{
    const ABaseAICharacter* self = getCharacter();
    const UDA_NPCProfile* profile = self != nullptr ? self->getProfile() : nullptr;
    if(profile == nullptr){
        return E_ThreatResponse::Ignore;
    }
    const FGameplayTag situation = getSituationTag();                  // AwayOnDuty, FollowingPlayer, OnStandby or InsideBase
    E_ThreatResponse response = UAINPCSettings::get()->findDefaultResponse(situation);
    if(const FS_ThreatResponseRow* row = profile->findResponseOverride(situation)){
        response = row->response;                                      // the creature's own data
    }
    const UFearState* fear = getFearState();                           // owned by this component (Step 13)
    if(!profile->fearless && fear != nullptr){
        response = fear->applyReaction(response, warning);             // a strong enough fear reaction wins
    }
    return response;
}
```

**Done when.** One warning reaching three friendly NPCs gives three outcomes: the one gathering away flees, the one following a player moves to defend it, the cowardly one hides. An NPC inside its base never runs "toward base". The shout plays on both machines of a listen server, and the client receives no AI message.

### Step 13 — Fear, groups, leadership, commands and morale

**Goal.** Fear is a separate axis from health, aggression and morale (3.4). Groups are optional, have intent-level leaders (3.6), react to leader death by data (3.7), and have morale that is not a universal rule (3.8).

**Build.**

1. **Fear** (a small UObject UFearState owned by the pawn's UGoalComponent, PROPOSED). It holds a fear value and the currently active sources. The profile's fearSources map each source tag to a reaction and a weight. Sources come from: perceived actors (Faction.\* of the subject, or AI.Fear.Weapon.\<type> from the subject's selected weapon), damage taken (the damage type, so DamageType.Burning stands for fire), ally or leader death (from the group messages), being outnumbered (more Hostile subjects in memory than allies in the group, PROPOSED), being wounded (Step 16), and water (AI.Fear.Water while the NPC is in water). A fearless profile ignores every source. The fear value decays on the memory timer.
2. **UAIGroupSubsystem** (UWorldSubsystem, server, PROPOSED, problem 33) holds FS\_GroupState per groupId and the UDA\_GroupProfile. Group membership is optional: UGroupComponent (pawn) joins a group by id at init (a placed NPC sets groupId in the level; R14 passes it for a garrison, PROPOSED) and leaves it on death or EndPlay.
3. **Roles and leadership** (3.6). UGroupComponent holds a role tag (PROPOSED: AI.Role.Leader, Commander, Combat, Support, Scout, Worker). A leader (capability AI.Capability.CanIssueCommands) issues intent-level commands: issueCommand(commandTag, targetOrLocation) sends AI.Event.GroupCommand to each member and raises AI.Command.Received per member. Each member decides how to execute in its GroupCommand subtree, from its own capabilities, position, equipment, fear and injury. The leader never sets members' movement.
4. **Leader death** (3.7). On Combat.Death of a leader, UAIGroupSubsystem raises AI.Leader.Died (FS\_AINpcMessage) and runs reevaluateOnLeaderDeath(groupId) (§9): it picks one outcome from the group profile's weighted list, weighted by the current morale and the remaining members. Outcomes: Continue (nothing), Retreat (command Retreat), Panic (each member's fear rises by the profile value), Promote (the member with CanLead and the highest health becomes leader), Split (members go to two new group ids by position), Independent (the group is dissolved).
5. **Morale** (3.8), separate from individual fear. moraleValue in FS\_GroupState, 0 to 1. The group profile's deltas apply on casualties (AI.Ally.Died), wounded members (AI.Ally.Wounded), leader death, perceived enemy strength (the number of distinct Hostile subjects in the members' memories), and outcomes (a target killed, a retreat). Every change raises AI.Group.MoraleChanged (FS\_AIMoraleMessage) and sends the members the StateTree event AI.Group.MoraleChanged. What a morale value does is data in the group profile per E\_GroupMoraleProfile: thresholds that turn into a Retreat command or panic, and a LeaderDependent profile that only changes when the leader is dead. There is no "50 percent casualties triggers flee" anywhere in code.
6. **Messages**: AI.Ally.Wounded (Step 16), AI.Ally.Died and AI.Leader.Died carry the groupId, so only that group's members react.

**Done when.** Two groups with the same casualties behave differently because their profiles differ (a Cowardly group retreats, a Fanatical one fights on). Killing a leader with Promote in its profile gives a new leader; with Independent the members act alone. A leader's Attack command makes a wounded member stay back and a healthy one attack.

### Step 14 — Weapon selection

**Goal.** Choosing a weapon is a decision with a fixed order (3.12) that always ends in a usable weapon, because it falls back to R01's Unarmed entry exactly as the player does.

**Build.**

1. **UWeaponSelectionComponent** (pawn). State: the profile's default list, an optional player-assigned list (FS\_WeaponPriorityList with isPlayerAssigned true), the carried weapons with their ammunition (problem 19), and selectedWeaponItemId (FName, Replicated, COND\_None, so animation on every machine shows the right weapon set).
2. **selectWeapon()** (§9), server only. Order (3.12): the player-assigned list if one exists, otherwise the default list. For each candidate in order, the first that passes all checks wins:
   1. availability: the item id is in carriedWeapons;
   2. not a Firearm (A116, problem 21): an NPC never selects one, even if data slipped through;
   3. required ammunition: a ranged weapon needs ammoCount > 0 (−1 means unlimited, grey-box only);
   4. usability in the current role: a ranged weapon is skipped while the NPC is closer to its target than the weapon's minimum range (data on the profile, PROPOSED), and every ranged weapon is skipped until the R03 edit for NPC ranged attacks exists (problem 19);
   5. durability: none in version one (problem 19).
   Nothing usable: the Unarmed entry, UItemCatalogSubsystem::getUnarmedDefinition() (*project name*). Never null.
3. **When it runs**: at init, when the target changes, when ammunition runs out, and when a list changes. A change that gives a different item writes selectedWeaponItemId, the HarvestSource's carriedWeaponItemId (problem 23; Unarmed writes None) and logs one line.
4. **requestWeaponPriority(orderingPlayer, list)**, host-validated like requestOrder (Step 10): authority, a friendly NPC, the player not incapacitated, and every id known to the catalog and not a Firearm (AI.FailReason.FirearmNotAllowed). It stores the list with isPlayerAssigned true and runs selectWeapon. clearPlayerPriority() returns to the default.
5. **PROPOSED edit to R03** (problem 18): in UCombatComponent::getResolvedWeapon, before the Unarmed fallback for an NPC, return UWeaponSelectionComponent::getSelectedDefinition() when the owner has the component.
6. **Ammunition**: when Combat confirms a shot for an NPC (the R03 edit for ranged NPCs), the component decrements ammoCount. Until that edit exists nothing decrements it.

**Code.**

```cpp
// Private/AINPCFramework/WeaponSelectionComponent.cpp (selected)
const UDA_ItemDefinition* UWeaponSelectionComponent::selectWeapon(){
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    if(catalog == nullptr || !GetOwner()->HasAuthority()){
        return nullptr;
    }
    const FS_WeaponPriorityList& list = playerPriority.isPlayerAssigned ? playerPriority : defaultPriority;
    const UDA_ItemDefinition* chosen = nullptr;
    for(const FName& itemId : list.orderedItemIds){
        const FS_CarriedWeapon* carried = findCarried(itemId);
        const UDA_ItemDefinition* definition = carried != nullptr ? catalog->getDefinition(itemId) : nullptr;
        if(definition == nullptr || definition->weaponType == E_WeaponType::Firearm){
            continue;   // not carried, unknown, or a firearm (A116)
        }
        if(isRanged(*definition) && (!allowsRangedNpcAttacks() || (carried->ammoCount == 0) || isTooCloseForRanged(*definition))){
            continue;
        }
        chosen = definition;
        break;
    }
    if(chosen == nullptr){
        chosen = catalog->getUnarmedDefinition();   // R01 3.8 / R03 3.1: the same guaranteed fallback as the player
    }
    applySelection(chosen);
    return chosen;
}
```

**Done when.** An NPC whose first choice is not carried takes the second; an empty list gives Unarmed; a Firearm in a profile fails the data check and is skipped at runtime; a player's priority edit through Awaken.AI.SetWeaponPriority changes the choice and a Firearm in it is refused. The other machine's animation shows the selected weapon set.

### Step 15 — Combat behavior: targets, attacks, structures, dodge, block and special abilities

**Goal.** AI selects targets and requests attacks; Combat resolves them (3.18, §15). AI decides when to use an ability; GAS performs it (3.16).

**Build.**

1. **Target selection.** The acquired target of Step 7 is the default. The combat subtree may switch to: an NPC (enemies fight each other when their factions are Hostile, 3.5), a defensive structure, or a building piece in the way (the breach of Step 17). A building piece is a target only if it carries Building.Flag.PlayerBase and at least one player is within baseAttendedDistanceCm of it (the unattended-base rule, Step 18). AI never distinguishes which player built a piece (3.5).
2. **Attack requests.** FS\_AITaskAttackTarget, on the server, closes to the selected weapon's range and calls UCombatComponent::requestAttack(report) with a report built from the NPC's own eye: aimOrigin = the pawn's eye viewpoint (GetActorEyesViewPoint, *engine name*), aimDirection = toward the target's centre (or toward the piece's hit point for a structure), clientTime = the server time. Combat's validateAim returns at once for an NPC (CombatComponent.cpp: "An NPC, or the player who hosts the game"), because the report is built on the trusted server; Combat then sweeps and applies damage. A structure hit goes through Combat's own routeHitToObject: B01 alone owns the piece's health (3.18).
3. **The firearm rule**: enemies never fire (3.12), so no task calls requestFireShot.
4. **Dodge and Block** (3.1, 3.16, R04-R08-IG31). They are enemy abilities in version one, granted by grantNpcLoadout only when canDodge or canBlock allows (Step 4). The combat subtree triggers them by tag through FS\_AITaskActivateAbility with Action.Dodge or Action.Block; the trigger conditions are data authored in the profile's tree. They reuse the player's GameplayAbility classes (3.16) with the enemy's own definition assets (no stamina cost, a cooldown only, unless the profile uses stamina, R04-R08-IG31). A carrying NPC cannot start either, and one running ends: grantNpcLoadout already binds the carry cancel. No tag stops a wounded NPC from dodging (R04-R08-IG8).
5. **Special abilities** (3.16, problem 49). The decision is a StateTree state with FS\_AITaskActivateAbility and the ability's tag (for example a PROPOSED Ability.Special.Intimidate). The effect is R04, R03 or presentation content. AI owns only the trigger.
6. **Hit zones** (8.1, A112, problem 17). PROPOSED edit to R03 in CombatComponentDamage.cpp: before the shared lookup, read the victim's profile hitZoneMap through UAINPCLibrary::findHitZoneFor(victim, bone, mesh); a bone with no entry walks up to its nearest listed ancestor exactly as getZoneForBone does, and no entry anywhere is Torso. The multipliers stay in R03's shared asset. Players keep the shared table until their mesh gets its own (A112).
7. **Damage taken** feeds memory (an instigator the NPC did not see becomes a located record of type AI.Memory.Enemy with low confidence), fear (the damage type), and the event AI.Event.Damaged. DamageApplied is a server message (R03 7); UAIServices forwards it (Step 5 item 7).
8. **Combat.Death of the NPC's target** clears the target (Step 7) and raises nothing else here. Combat.Death of the NPC itself is Step 4 item 9. B08 makes the corpse; AI has no death logic of its own (§15).

**Done when.** A hostile NPC with an axe in carriedWeapons walks to a player and hits them through Combat (damage, durability rules and death all Combat's). A hit on a structure reduces its health through B01 only. An NPC with canDodge dodges by its tree's condition, and does not while it carries a wounded ally. A head hit on an NPC whose profile maps "head" to Head deals the Head multiplier.

### Step 16 — Wounded, pain, recovery, rescue and carry

**Goal.** NPC Wounded is its own state model, separate from the player's Downed (3.9, confirmed). Rescue reuses B07's carry component directly.

**Build.**

1. **UWoundedComponent** (pawn). woundedState: E\_NPCWoundedState, ReplicatedUsing OnRep\_woundedState, COND\_None, for animation and friendly UI. The transitions are the profile's data (woundedThresholds by health fraction, inclusive), evaluated on the server on every Combat.DamageApplied of the owner and on every heal. Dead is set on Combat.Death only. The states and their thresholds are per profile, never universal.
2. **enterWoundedState(newState)** (§9) sets the state, mirrors it as AI.State.Wounded on the ASC (TagOnly), raises AI.Wounded (FS\_AIWoundedMessage) and, for a group member, AI.Ally.Wounded with the groupId. It sends AI.Event.WoundedChanged to the tree. The local delegate onWoundedStateChanged fires on the host directly and on clients from the OnRep.
3. **Pain** (3.9) is a separate axis: painBehavior on the profile selects what the Wounded subtree does (scream, stay silent, crawl, call for help, fight through it, flee). Scream and call for help raise presentation through the cosmetic channel (PROPOSED: Cosmetic.Event.AI.Pain, B21 to declare, 7.1) and Call For Help also sends a warning (Step 12) to the group.
4. **Recovery** (3.9). attemptRecovery() (§9): when the profile has recoveryDelaySeconds > 0 and AI.Capability.CanRecover, a server timer of that length starts when the NPC reaches its recovery state; when it ends and the NPC has not taken damage meanwhile, health is restored to recoveryHealthFraction of max through UStatsLibrary (the Stats framework writes health, not B12), the state is re-evaluated and AI.Recovered is raised. A short real-time timer is right here (Doc02 19.4: short gameplay timers use real time).
5. **Essential** (3.21, A95, A100, S5-F27). Stats already stops an Essential NPC's health at the floor (UAS\_CoreVitals::isFloorProtected). B12 adds the recovery: when an Essential NPC's health is at the floor, record essentialFloorSinceGameTime = UTimeSubsystem::getGameTime() and arm the check. "Out of combat" means: no damage dealt or taken (damage over time counts) and no aware hostile within the nearby distance (isActorThreatened, PROPOSED reading, Step 8) for the whole hour. Combat is pushed, not sampled: noteCombat() resets the start time to now and is called on every Combat.DamageApplied where the NPC is victim or instigator, and by the awareness registry whenever a hostile acquires the NPC or refreshes it within the nearby distance (Step 8 item 3). The check runs on Time.HourChanged, Time.SkipEnded and when the NPC streams in, and compares game times (int64, Doc02 19.4). essentialFloorSinceGameTime is part of FS\_NPCRecord, written at EndPlay and at save and restored before the stream-in check, so the hour counts across sleep skips, unloaded areas and reloads. When now − start ≥ essentialRecoveryGameSeconds, health is restored to full through Stats. An Essential NPC never dies, so the respawn rules never apply to it.
6. **Carry eligibility.** ABaseAICharacter implements IBPI\_CarryableActor (problem 24). getCarrySlotCost returns the profile's woundedCarrySlotCost (0 means every slot: UCarrySettings::carrySlotCount) while woundedState is at least the profile's carry state (default Downed), and 0 otherwise (not carryable now). getCarryLabel returns WoundedAlly.
7. **onCarryBegan / onCarryEnded** (problem 51). Began: add the hold reason AI.State.Frozen.Carried on the controller (the hold set pauses the tree and stops movement, problem 57), set the movement mode to None, turn the capsule's collision off. Ended: place the NPC on the ground at the carrier's feet (a down trace), restore collision and walking, remove the hold reason. Both on the server; the attachment replicates through the actor.
8. **BeginRescue(woundedAlly) / BeginCarryAlly(woundedAlly)** (§9). Only for a profile with AI.Capability.CanCarryWounded. BeginRescue moves to the ally (FS\_AITaskRescueAlly); on arrival BeginCarryAlly calls UCarryComponent::beginCarryActor(woundedAlly) on the rescuer's own carry component and moves to safety (the base post or the group's retreat point). The rescuer inherits the player's carry consequences exactly (3.9): the carry's speed multiplier through R07's speed stack, no combat while carrying (Combat's canAttack already refuses with CarryActive), and it must drop to fight or flee: the tree calls UBFL\_Carry::interruptCarry when it has to fight.
9. **Rescue triggers**: AI.Ally.Wounded for a group member, or a memory record of type AI.Memory.WoundedAlly. Which NPCs rescue is data (§16).
10. **Never shared with Downed.** No B12 code includes the Checkpoint framework's UPlayerLifeComponent or reads E\_PlayerLifeState for NPCs, and B02's code never reads E\_NPCWoundedState.

**Code.**

```cpp
// Private/AINPCFramework/WoundedComponent.cpp (selected)
void UWoundedComponent::evaluateFromHealth(){
    const ABaseAICharacter* owner = Cast<ABaseAICharacter>(GetOwner());
    const UAS_CoreVitals* vitals = owner != nullptr ? owner->getCoreVitals() : nullptr;
    if(vitals == nullptr || !owner->HasAuthority() || woundedState == E_NPCWoundedState::Dead || vitals->getMaxHP() <= 0.0f){
        return;
    }
    const float fraction = vitals->getCurrentHP() / vitals->getMaxHP();
    E_NPCWoundedState next = E_NPCWoundedState::Healthy;
    for(const FS_WoundedThreshold& threshold : thresholds){   // sorted from the least to the most severe (data check, Step 3)
        if(fraction <= threshold.atOrBelowHealthFraction){
            next = threshold.state;
        }
    }
    if(next != woundedState){
        enterWoundedState(next);
    }
}

bool UWoundedComponent::isEssentialRecoveryDue(int64 nowGameTime) const{
    return essentialFloorSinceGameTime >= 0
        && nowGameTime - essentialFloorSinceGameTime >= static_cast<int64>(UAINPCSettings::get()->essentialRecoveryGameSeconds);
}
```

**Done when.** A profile with thresholds 0.75 Injured, 0.4 Wounded, 0.15 Downed moves through them as it is hit, and a second profile with other thresholds moves differently. A rescuer carries a Downed ally to its base, cannot attack while carrying, and drops the ally to fight. An Essential NPC hit to the floor recovers to full after one in-game hour without combat, including across a sleep skip, and does not recover while an enemy is aware of it.

### Step 17 — Navigation in a player-built world

**Goal.** Paths follow the world the players built and tore down (3.17). When no path exists, an enemy follows the approved fallback order.

**Build.**

1. **The nav mesh rebuild is the engine's** (problem 38). Runtime generation is Dynamic (Step 1). Building pieces' collision affects navigation (the engine default for a static mesh with collision); **verify** on a wall piece that placing it cuts the nav mesh and that collapsing or demolishing it restores the mesh. A ghost (preview) piece must not affect navigation: **verify** that B01's ghost turns CanEverAffectNavigation off; if not, that is a one-line B01 edit.
2. **Re-plan** (3.17). UAIServices listens to Building.Piece.Placed, Building.Piece.Collapsed and Building.Piece.Destroyed (the demolition broadcast, problem 38) on the server and tells the AI whose current path passes within a data radius of the piece to request a new path. A target that was the piece itself is dropped.
3. **Only while loaded** (A104, Doc02 18.1): nav changes and base attacks happen only in loaded areas. Nothing is queued for unloaded areas.
4. **The unreachable fallback order** (3.17, S5-F20), FS\_AITaskReachTarget, server:
   1. Ask the nav system for a path to the target. If it is complete, move.
   2. If it is partial (or none), walk to the closest reachable point (the end of the partial path, or a projection of the target onto the nav mesh) (*engine names*: FindPathToLocationSynchronously, IsPartial, ProjectPointToNavigation, **verify** in NavigationSystem.h).
   3. At that point: if the selected weapon is ranged and the target is in sight, attack from there (this waits for ranged NPC attacks, problem 19).
   4. Otherwise attack the nearest building piece between the NPC and the target (a line trace for an actor with Building.Flag.PlayerBase), as a structure target (Step 15). PROPOSED (guide): a creature that cannot break things (a deer) lacks AI.Capability.CanBreach and skips this step; every profile that can fight has it by default, so the approved order of 3.17 holds for them.
   5. If none of that works for unreachableGiveUpSeconds, drop the target (Step 7 item 4) and return to the post (FS\_AITaskMoveToPost).
   6. A zone resident that has been unreachable for unreachableResidentLostSeconds is reported to its zone as lost (Step 21).
5. **No climbing** (3.17, A117). Enemies and NPCs never climb ladders or ropes, and those pieces do not change the nav mesh. The climb noise is the walking noise (Step 6).
6. **River current** (A97, problem 39). The push is R07's UAwakenMovementComponent. B12 adds: when the NPC is pushed off its path by more than a data distance, the path following plans again; an NPC that the current is pushing (the movement component's getIsStrugglingInCurrent(), or getLastFlow() longer than zero) is never counted as stuck by the stuck timer. The push applies while swimming (problem 39).
7. **Stuck rule**: the path following's own blocked detection, plus a server timer that marks "no progress" after a data time while not pushed by a current. A stuck NPC re-plans once, then runs the fallback order of item 4.

**Done when.** A wall placed across an enemy's path makes it walk around; a sealed base makes an enemy hit the nearest wall while a player is near; a profile without CanBreach gives up after the data time and walks back to its post. An NPC swimming across a strong river is slowed and keeps going without being flagged stuck.

### Step 18 — Simulation tiers, the unattended-base rule and the sleep freeze

**Goal.** Cost scales with relevance (3.13). Nothing can attack a player base while no player is near it, and enemies do not move during a sleep skip (A87 item 26, S5-F19).

**Build.**

1. **UAISimulationSubsystem** (UWorldSubsystem, server only like the registry). It keeps the registered AI pawns and one repeating timer (tierUpdateIntervalSeconds). Each run computes, for each AI, the distance to the nearest player pawn and picks the tier from tierSettings (hostile and friendly rows differ). A change applies the tier's settings: perception on or off (SetSenseEnabled per sense, *engine name*), the StateTree tick interval, whether movement is allowed, and the pawn's net update frequency. It raises the native delegate onSimulationTierChanged. A tier that does not perceive removes the NPC from the awareness registry (3.22).
2. **The unattended-base rule** (3.13, firm design decision, AI owns it). One state rule with one distance, baseAttendedDistanceCm, so targeting and freezing can never disagree. A player base is unattended when no player pawn is within baseAttendedDistanceCm of it. A "base target" is a PlayerBase piece, or a friendly NPC whose basePost lies within baseAttendedDistanceCm of a PlayerBase piece.
   1. A hostile NPC may not acquire a base target of an unattended base (Step 7 item 3 and Step 15 item 1 ask UAISimulationSubsystem::isBaseAttendedAt(location)).
   2. On every tier update, a hostile whose current target is a base target of an unattended base is held with reason AI.State.Frozen.Unattended: no movement, no damage. The same check releases it when a player comes within baseAttendedDistanceCm. Because it is a state checked each update, not an event, a hostile that wanders into an empty base is caught too.
   3. Friendly NPCs assigned to that base keep their peaceful duties at the cheaper friendly tier. They are never in danger there because of 1 and 2.
3. **The hold set** (problems 37, 57), on ABaseAIController: addHold(reasonTag) adds the reason to a set and, for the first reason, calls the StateTree's PauseLogic, StopMovement and adds AI.State.Frozen (TagOnly). removeHold(reasonTag) removes the reason and, when the set is empty, calls ResumeLogic, removes the tag and sends AI.Event.Unfreeze. It is the only code that pauses or resumes the tree. Reasons (AI.State.Frozen.\*): Scene (Step 10), Carried (Step 16), Phase (Step 19), Unattended, SleepSkip and Dev (Awaken.AI.Freeze). Each reason's owner handles its own extra work: Unattended, SleepSkip and Dev also cancel the pawn's active abilities (UAbilitySystemComponent::CancelAllAbilities, *engine name*) and stop the movement component ticking; Carried sets the movement mode to None; Phase hides the actor.
4. **The sleep skip** (A87 item 26, D10). UAISimulationSubsystem listens to Time.SkipStarted and holds every hostile AI with the SleepSkip reason; Time.SkipEnded removes it. Friendly NPCs are not frozen. Timers of B12 that count game time (Essential recovery) read the clock after the skip, so they need nothing.
5. **Streaming out** (3.23): a placed pawn's EndPlay (RemovedFromWorld) removes it from the subsystem and the registry. It stays a zone resident. An actor that R14 spawned at runtime is not a World Partition cell actor and never streams by itself: R14 despawns and re-creates its own residents when their area streams out and in (R14 3.11), through its own spawn points (the R14 guide, Step 10); recreateResidents is only B12's post-restore hint (Step 21). B12 treats R14's despawn as "not a death": no onResidentDied.
6. **Numbers.** No tier distance is decided (§14.1, A100). The defaults in UAINPCSettings are placeholders, marked grey-box, and the measurement belongs to the grey-box performance test of D1.

**Code.**

```cpp
// Private/AINPCFramework/BaseAIController.cpp — the hold set (selected)
void ABaseAIController::addHold(const FGameplayTag& reasonTag){
    const bool wasHeld = holdReasons.Num() > 0;
    holdReasons.Add(reasonTag);
    if(!wasHeld){
        stateTree->PauseLogic(TEXT("Hold"));   // engine name (UBrainComponent); the only pause in B12
        StopMovement();
        if(aiCharacter != nullptr){
            aiCharacter->setStateTag(T_AI_State_Frozen, true);
        }
    }
    if(reasonTag == T_AI_State_Frozen_Unattended || reasonTag == T_AI_State_Frozen_SleepSkip || reasonTag == T_AI_State_Frozen_Dev){
        if(aiCharacter != nullptr){
            aiCharacter->GetAbilitySystemComponent()->CancelAllAbilities();   // no damage while frozen
            aiCharacter->GetCharacterMovement()->SetComponentTickEnabled(false);
        }
    }
    AI_LOG(Log, this, "%s held (%s)", *GetNameSafe(aiCharacter), *reasonTag.ToString());
}

void ABaseAIController::removeHold(const FGameplayTag& reasonTag){
    if(holdReasons.Remove(reasonTag) == 0){
        return;
    }
    const bool stillFrozen = holdReasons.Contains(T_AI_State_Frozen_Unattended) || holdReasons.Contains(T_AI_State_Frozen_SleepSkip)
        || holdReasons.Contains(T_AI_State_Frozen_Dev);
    if(!stillFrozen && aiCharacter != nullptr){
        aiCharacter->GetCharacterMovement()->SetComponentTickEnabled(true);
    }
    if(holdReasons.Num() == 0){
        stateTree->ResumeLogic(TEXT("Hold"));
        if(aiCharacter != nullptr){
            aiCharacter->setStateTag(T_AI_State_Frozen, false);
        }
        stateTree->SendStateTreeEvent(T_AI_Event_Unfreeze);
    }
    AI_LOG(Log, this, "%s released (%s)", *GetNameSafe(aiCharacter), *reasonTag.ToString());
}
```

**Done when.** Walking away from a base that an enemy is attacking freezes the enemy (it does not move, the wall takes no damage), and walking back resumes it. A base with no player near is never attacked by a hostile that wanders by, and its friendly NPCs are not attacked either. A scene that ends while the NPC is still carried does not restart its tree. During a sleep skip no enemy moves. Awaken.AI.Tiers (section 8) prints the tier of every AI.

### Step 19 — Day and night activity windows

**Goal.** Some creatures appear only at night or only by day (3.14), read against R12's phase.

**Build.**

1. UGoalComponent listens to Time.PhaseChanged (FS\_TimePhaseChangedMessage::newPhase) on the server, and reads UTimeSubsystem::getCurrentPhase() at init. Dawn and Day count as day; Dusk and Night as night (PROPOSED: the project's phases are Dawn, Day, Dusk, Night; a different split is one function).
2. Outside its window (activeAtDay, activeAtNight false for the current half) the NPC does not run its duty: the tree's root condition FS\_AIConditionInActivityWindow sends it to a rest state (data, in its tree).
3. Hiding (R14 3.8 PROPOSED, R14 §11 RESOLVED: phase-inactive creatures are hidden by B12): with invisibleAtDay or invisibleAtNight, the server sets a replicated isPhaseHidden flag on the pawn (COND\_None); every machine's OnRep (and the host directly in the setter, since a listen server gets no OnRep) calls SetActorHiddenInGame and turns collision off, and the server holds it with reason AI.State.Frozen.Phase (PROPOSED). The flag is removed when the phase changes back.
4. R14 gates new ambient spawns by the same flags (R14 3.8); B12 does nothing for spawning.

**Done when.** A night-only creature is hidden by day on both machines and appears at dusk without being respawned. Awaken.Time.SetPhase (R12's command, if present) or the dev clock switches it at once.

### Step 20 — Boss phases and boss commands

**Goal.** A boss changes phase on configurable triggers, never a fixed health percentage by default (3.15). Its commands reuse the group architecture.

**Build.**

1. **UBossPhaseComponent** (pawn, PROPOSED, problem 33), added at init when the profile names bossPhases. currentPhase (int32, ReplicatedUsing OnRep\_currentPhase, COND\_None) for the boss health bar's phase markers. setPhase raises the local delegate onPhaseChanged directly on the server (the listen-server host gets no OnRep); clients raise it from the OnRep.
2. **Triggers** (FS\_BossPhaseTriggerRow, E\_BossPhaseTrigger), all event driven: HealthBelowFraction (on the owner's Combat.DamageApplied), SecondsInPhase (a timer started on entering a phase), EnvironmentTag (a Gameplay Message with that tag, for example a weather or time message), StructureDestroyed (Building.Piece.Destroyed or Collapsed of a piece with a given tag), AlliesLost (AI.Ally.Died count in its group), GameplayMessage (any channel the designer names). A phase's triggers are OR-ed by default; an "all of" flag on the phase is PROPOSED.
3. **Entering a phase**: add the phase's capability tags, allow its extra commands in the boss's group (Step 13), swap the combat subtree when the phase names one (AddLinkedStateTreeOverrides with the phase's FStateTreeReference on the combat state's tag, then re-enter that state on AI.Phase.Changed, as for duties), raise AI.Phase.Changed (FS\_AIPhaseMessage, server), send it as a StateTree event, and raise Cosmetic.Event.AI.PhaseChanged through B21's channel (problem 32) so VFX and Audio play on every machine.
4. **Commands**: the boss is its group's leader with a richer command vocabulary (3.15). Members execute them through their own GroupCommand subtree.

**Done when.** A test boss with phase 2 on "a tagged pillar destroyed" and phase 3 on "40 percent health" changes phase on those events only; both machines play the phase effect and the client's health bar shows the marker.

### Step 21 — Enemy zones, residents and base-clear detection

**Goal.** B02 can ask "is this base clear?" at any time, loaded or not, and the answer survives streaming and save/reload (3.19, 3.23). Everything is event driven, with no per-frame check.

**Build.**

1. **AEnemyZoneActor** (designer-placed). A box component for the area, zoneId (FName, EditInstanceOnly, unique per world: the checkpoint record's zoneId names it, problem 28), and a flag isDungeonZone (read only for logs; the dungeon respawn flag belongs to B02's DT\_DungeonDefinition row respawnsEnemies, which R14 reads). The actor is only the loaded view (3.23): every rule below lives in the subsystem.
2. **UDA\_EnemyZoneList** (PROPOSED, problem 29). One row per zone: zoneId, the box, and placedResidentIds (the npcIds of the AI characters that belong to it). Built in the editor by Awaken.AI.BuildZoneList: a placed ABaseAICharacter belongs to the zone named in its zoneId property, or, when that is empty, to the zone whose box contains it; an AI character inside two boxes with no zoneId is an error. With World Partition the command must see unloaded actors too. B02's Awaken.Checkpoint.BuildList cannot be copied: it iterates only loaded actors (TActorIterator in CheckpointDevCommands.cpp). BuildZoneList loads every actor first with the World Partition editor helpers (load all cells, or iterate the actor descriptors and load each AI character and zone; **verify** the 5.8 helper, for example FWorldPartitionHelpers::ForEachActorWithLoading), or refuses with an error while any cell is unloaded. The list is referenced from UAINPCSettings (soft) and checked by Awaken.AI.Validate: duplicate zone ids, an empty zone, a resident id in two zones, and a checkpoint zoneId with no zone all fail.
3. **UEnemyZoneSubsystem** (UWorldSubsystem, server only, IBPI\_SaveParticipant, PROPOSED). Records: TMap\<FName, FS\_ZoneRecord>, plus an index npcId → zoneId.
   - **Seeding**: always in OnWorldBeginPlay (the World restore runs later, problem 52). Each list row becomes a record with residentIds = placedResidentIds and state Occupied (Unoccupied when the zone has no placed residents: its first residents come from R14, possibly gated by MinDaysPassed, S5-F30). On Peaceful, seeding skips placed residents whose faction is hostile to the Player faction (problem 46), so such a zone stays Unoccupied.
   - **Restore** (restoreFromSnapshot, AI.Zones, restore row 5): replace the records with the saved ones, then reconcile every resident actor that is already loaded: one whose id is dead or retired destroys itself; the rest are relinked to their records.
   - **linkLoadedResident(zoneId, id, actor, guardPointIndex)** from Step 4: links the loaded view, moves a pending id to the resident set (confirmResident) and stores the guard point (S5-F06).
   - **addPendingResidents(FName zoneId, const TMap\<FGuid, int32>& residents)** — R14 calls it when it accepts Guard, EnemyZone or Dungeon residents, with the ids it assigned and each one's guard point index (INDEX\_NONE for a garrison resident) (S5-F05; signature fixed by the R14 guide). The state becomes Occupied; a zone that was Cleared is no longer cleared (raise nothing; update the carrier).
   - **getZoneState(zoneId)** → E\_ZoneState — R14 asks it to find Unoccupied zones for their first garrison (the R14 guide, problem 17).
   - **onResidentDied(id)** — on Combat.Death of a resident (through UAIServices). Move the id from the resident set (or the pending set) to the dead set, and remove it from lostIds. A placed resident (an id in the baked list) is also added to retiredPlacedIds (problem 56). Only a kill adds to the dead set; streaming out and R14's despawn never do (3.23, review B12-08).
   - **markResidentLost(id)** — from Step 17 (S5-F20): the id is added to lostIds and stays in residentIds, so a later kill still finds it; a lost id does not count for clearing.
   - **The clear rule**: after a death or a loss, if the state is Occupied and residentIds minus lostIds is empty and pendingResidents is empty, the state becomes Cleared. Then raise AI.Zone.Cleared (FS\_AIZoneMessage, server) once, add the id to the carrier, and raise Cosmetic.Event.AI.ZoneCleared at the zone's centre (A89). R14 starts its re-garrison timer from the message and keeps no copy of the flag (S5-F07).
   - **isZoneClear(zoneId)** — state is Cleared. Read from the record, never from a loaded actor (3.23).
   - **beginRegarrison(zoneId)** → TArray\<FGuid> — R14 calls it once its re-garrison has been validated, just before it adds the new pending ids: deadIds and lostIds are emptied (S5-F09), and the lost ids are also removed from residentIds and returned, so R14 can despawn the ones it created (a living lost resident must not count beside the new garrison); retiredPlacedIds is kept, so the killed level actors stay dead under the new garrison (problem 56). The state becomes Occupied when the new pending ids arrive.
   - **isDeadResident(id)** — the id is in the dead set or the retired set of its zone. Used by Step 4 to keep killed placed residents dead (problem 30).
4. **UEnemyZoneCarrierComponent** (PROPOSED, problem 31) on AAwakenGameState, created in its constructor beside the other carriers: clearedZoneIds (TArray\<FName>, Replicated, COND\_None). The server writes it through setCleared, which raises the local native delegate for the HUD directly on the server (the listen-server host gets no OnRep); clients raise it from the OnRep and read isZoneClearedLocal(zoneId) for UI. It is not the saved state: the zone records are.
5. **The seam.** UAIServices::isZoneClear\_Implementation forwards to the subsystem. requestGuards\_Implementation forwards to the population seam IBPI\_AIPopulationService::requestGuards (R14), and returns 0 when no seam is registered; the stand-in spawns nothing and returns 0, which B02 already handles (S2-F25). The seam's three signatures are fixed in the R14 guide, Step 5. B02 itself skips underwater checkpoints and dungeons before it asks (CheckpointSubsystemDeath.cpp), so B12 repeats neither rule.
6. **Guards count from acceptance** (S5-F05): R14 adds the pending ids before any actor exists, so a second player respawning in the same frames sees the zone as not clear and gets no second set.
7. **Reload** (A87 item 27, S5-F18). Living residents are re-created at their posts at full health, never mid-action. A placed resident is the level's own actor, which reloads at its placed location with full health; one that is dead or retired destroys itself (the restore's reconcile above, or Step 4 for a cell that streams in later). A resident or pending id that R14 created is re-created by R14 from its own manifest at GameFlow.WorldRestored (S5-F05, S5-F06); B12 still calls IBPI\_AIPopulationService::recreateResidents(zoneId, ids with guard points) at the end of its restore as a hint, which R14 ignores until the world is restored; the stand-in logs it and creates nothing. On stream-in R14 re-creates its residents through its spawn points (Step 18 item 5).

**Code.**

```cpp
// Private/AINPCFramework/EnemyZoneSubsystem.cpp (selected)
void UEnemyZoneSubsystem::onResidentDied(const FGuid& npcId){
    const FName* zoneId = zoneByResident.Find(npcId);
    FS_ZoneRecord* record = zoneId != nullptr ? records.Find(*zoneId) : nullptr;
    if(record == nullptr){
        return;   // not a resident: wildlife, a friendly NPC
    }
    const bool wasResident = record->residentIds.Remove(npcId) > 0 || record->pendingResidents.Remove(npcId) > 0;
    if(!wasResident){
        return;
    }
    record->deadIds.Add(npcId);
    record->lostIds.Remove(npcId);
    record->residentGuardPoints.Remove(npcId);
    if(isPlacedResident(*zoneId, npcId)){
        record->retiredPlacedIds.Add(npcId);   // a re-garrison never brings the level actor back (problem 56)
    }
    AI_LOG(Log, this, "zone %s: resident %s died (%d left, %d pending)", *zoneId->ToString(), *npcId.ToString(), record->residentIds.Num(), record->pendingResidents.Num());
    evaluateCleared(*record);
}

void UEnemyZoneSubsystem::evaluateCleared(FS_ZoneRecord& record){
    if(record.state != E_ZoneState::Occupied || record.pendingResidents.Num() > 0){
        return;
    }
    for(const FGuid& id : record.residentIds){
        if(!record.lostIds.Contains(id)){
            return;   // a living resident that still counts
        }
    }
    record.state = E_ZoneState::Cleared;
    FS_AIZoneMessage message;
    message.zoneId = record.zoneId;
    AIMessages::raise(this, T_AI_Zone_Cleared, message);   // once: the state check above stops a repeat
    if(UEnemyZoneCarrierComponent* carrier = UEnemyZoneCarrierComponent::find(this)){
        carrier->setCleared(record.zoneId, true);
    }
    raiseZoneClearedCosmetic(record.zoneId);
    AI_LOG(Log, this, "zone %s cleared", *record.zoneId.ToString());
}
```

**Done when.** Killing the last resident of a zone raises AI.Zone.Cleared once and B02's respawn sees the zone as clear; killing one of two and streaming the area out and in leaves it occupied and the dead one stays dead, also after beginRegarrison; guards added as pending keep it not clear before any guard actor exists; a save and reload keeps a cleared zone cleared and a half-cleared one half-cleared. Test 5 of section 8.4.

### Step 22 — Difficulty effects on enemies

**Goal.** Hard and Survival enemies have more health (3.20); the damage multiplier stays with Combat; Peaceful has no enemies.

**Build.**

1. **Peaceful**: Step 4 item 5.1 removes placed hostiles; R14 refuses to spawn them (R14 3.7); the awareness answers are then always no. Wildlife that is not hostile stays (3.20 assumption: only non-hostile wildlife).
2. **Health at spawn** (round 4, R14 3.7): PROPOSED edit to R08 (problem 15): UStatsLibrary::initializeNpcVitals(npc, profile, healthMultiplier) uses the parameter instead of reading the difficulty itself. ABaseAICharacter passes the spawn context's multiplier for an enemy (the Difficulty value when there is no context, for placed enemies) and 1.0 for every other NPC, and remembers it as appliedHealthMultiplier.
3. **Health on a change** (round 4): on Difficulty.Changed (FS\_DifficultyChanged), the server rescales every living enemy by ratio = new multiplier / appliedHealthMultiplier, applied to maximum and current health together so the health percentage is kept. PROPOSED edit to R08: UStatsLibrary::rescaleNpcHealth(npc, ratio), so only Stats writes health. Peaceful is locked in both directions (B13), so the change is only among Normal, Hard and Survival.
4. **Damage**: not applied here. Combat applies the multiplier once at step 5 of R03 3.7, reading the current difficulty (S5-F10).
5. **Respawn amounts and late-game enemies** by difficulty belong to R14 (Q1–Q21 amendment). Guard counts (2, 3, 4) belong to R14 through B13 (3.19).

**Done when.** An enemy placed on Hard has its health scaled once; switching Normal → Hard at half health leaves it at half health with the new maximum; a friendly NPC's health never changes with difficulty.

### Step 23 — Friendly NPC death, respawn hand-off and save integration

**Goal.** Friendly NPCs keep position, duty, orders, weapon list and health across saves and streaming (§12, S5-F18). Enemies are rebuilt from the zone records. B12 owns behavior state, not persistence mechanics (§0.2).

**Build.**

1. **Death of a friendly NPC** (3.21). Players cannot damage it (Step 5). When an enemy or the environment kills one, B12 reports it to R14 through IBPI\_AIPopulationService::recordNpcDeath(npcId) (R14 registers the found place at discovery, R14 3.6, so B12 passes only the id), removes its B12 record and adds the id to deadFriendlyIds (problem 55). R14 owns the respawn schedule (Normal after a sleep, Hard after 3 sleeps, Survival never, Peaceful all at start) and the found place. The stand-in logs the call. When R14 respawns the NPC (initializeFromSpawn with a Spawn.Source.FriendlyNPC context) the id leaves deadFriendlyIds and the NPC starts from its profile defaults. Before every friendly spawn (a respawn, and the Peaceful start population at the start location) R14 calls retirePlacedCopy(npcId): the id joins relocatedPlacedIds, a second saved set that is never emptied, and a loaded placed copy with that id (one without isSpawnPending) is destroyed at once, so the level copy never appears beside R14's spawned one (the R14 guide, problems 18 and 49).
2. **UNPCRecordSubsystem** (UWorldSubsystem, server only, IBPI\_SaveParticipant, PROPOSED). Records: TMap\<FGuid, FS\_NPCRecord> (the npcId is the key, R16 3.7), plus deadFriendlyIds and relocatedPlacedIds (TSet\<FGuid> each, saved), retirePlacedCopy(npcId) and findRecord(npcId) (R14 reads a saved transform before it re-creates an NPC it spawned). A record is written from the loaded actor at EndPlay (RemovedFromWorld, streaming out, Doc02 18.1) and at save time, and read back by the actor at init (Step 4 item 5.8): transform, duty, order, ordering player identity, base post, weapon priority (the player-assigned one only), current health and essentialFloorSinceGameTime. An ordering player that is not connected after a load is treated as "has left": the NPC reverts to Standby (S5-F17). isDeadFriendly(id) answers Step 4's check: true when the id is in either set.
3. **Save participants.** UEnemyZoneSubsystem: key AI.Zones, World scope, version 1, snapshot FS\_ZoneSaveRecord (the array of FS\_ZoneRecord). UNPCRecordSubsystem: key AI.NPCs, World scope, version 1, snapshot FS\_NPCSaveRecord (the array of FS\_NPCRecord, deadFriendlyIds and relocatedPlacedIds, loaded NPCs refreshed first). Both implement all eight functions of IBPI\_SaveParticipant as UHarvestSubsystem does: getSaveKey, getSaveScope (World), getSnapshotVersion, getSaveOwner (null for World scope), getSnapshotForSave, restoreFromSnapshot, migrateSnapshotStep (false until a version 2 exists) and contributeToSlotHeader (returns false: B12 adds nothing to the slot list). They register with USaveSubsystem::registerParticipant at world begin play.
4. **Restore order** (problems 41, 52). In GameFlowRestoreOrder.cpp, row 5 takes the key AI.Zones and row 10 takes AI.NPCs. A row has one save key, so R14's Spawn record gets its own row 5b when R14 is built. Both restores run after every actor already in the level has begun play (AAwakenGameMode::StartPlay), so each reconciles the loaded actors: the zone restore as in Step 21, and the NPC restore pushes each record into the loaded friendly NPC with that id and destroys a loaded placed NPC for which isDeadFriendly is true. AI characters that were waiting for GameFlow.WorldRestored (Step 4) then initialize against the restored data.
5. **What is not saved**: perception, memory, targets, the awareness registry, groups and morale, fear, tiers, enemyAwareState (3.11a), boss phases, wounded states of enemies. Temporary wildlife saves nothing (§12).
6. **An NPC with an open conversation** stays loaded (A87 item 110, R11 3.6): that is R11 and R16's rule over streaming; B12 adds nothing.

**Done when.** A friendly NPC ordered to follow, given a priority list and hurt to half health is, after save and reload, at the same place, following the same player (if connected), with the same list and half health. Streaming it out and in keeps the same values. A placed friendly NPC killed on Survival never reappears, after a stream-in or a load. Test 9 of section 8.4.

### Step 24 — Replace the stand-ins and finish the edits to existing code

**Goal.** Every TEMPORARY piece that waited for B12 now uses B12, and nothing answers twice.

**Build.** One item per file. Each is a small edit; the owner is named for the hand-off record (7.1). The project's standing rule allows patching Mohamed's frameworks directly when the change is logical; record each edit in the B12 implementation report.

| File | Edit |
| --- | --- |
| Public/AINPCFramework/DA\_NPCProfile.h | The TEMPORARY header is replaced (Step 3). Remove the TEMPORARY comment |
| Private/GameFrameworkClassTable/AwakenPlayerState.cpp | hasAwareHostileNearby\_Implementation returns UAINPCLibrary::isPlayerDetected(this) (Step 8) |
| Private/DialogueFramework/DialogueSeams.cpp | isPlayerHunted returns UAINPCLibrary::isPlayerHunted(player) after the test override (Step 8) |
| Private/InteractionCoreFramework/InteractionComponent.cpp, Public/InteractionCoreFramework/InteractionComponent.h | reportHearingStimulus calls UCombatServices::get(instigator)->reportNoise; remove the PLACEHOLDER comments (Step 6). Set the loudness of the interaction noise data to 1.0 (problem 10) |
| Private/CombatFramework/CombatComponent.cpp | getResolvedWeapon asks UWeaponSelectionComponent for an NPC (Step 14) |
| Private/CombatFramework/CombatComponentDamage.cpp | The hit zone lookup asks the victim's hitZoneMap first (Step 15) |
| Private/CombatFramework/CombatComponentWeapons.cpp | Raise Noise.Fight on a melee hit through the same seam (Step 6) |
| Public/CombatFramework/DA\_HitZoneMultipliers.h | Update the fallbackBoneZones comment: now the fallback for players and for profiles with no map |
| Private/StatsFramework/StatsLibrary.cpp, Public/StatsFramework/StatsLibrary.h | initializeNpcVitals takes healthMultiplier; add rescaleNpcHealth (Step 22) |
| Private/CharacterAnimationFramework/AwakenMovementComponent.cpp | reportMovementNoise returns unless the pawn IsPlayerControlled (problem 54). Remove "(PROPOSED: Doc B12 replaces it with a shared seam later)": the seam is final. Fill the noise tags and set loudness 1.0 in DA\_MovementTuning (Step 6) |
| Private/TimeFramework/TimeSubsystemSleep.cpp | requestSleepTimeSkip refuses with Interaction.FailReason.EnemyAware when hasAwareHostileNearby(player) (problem 11) |
| Private/TimeFramework/TimeSubsystemSleep.cpp, Public/TimeFramework/03Interfaces/BPI\_SleepEligibility.h | PROPOSED: hasAwareHostileNear(location) with the sleep object's location (problem 12). Optional in this pass; agree with the R12 owner |
| Private/CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.cpp | makeInstigatorId returns UCosmeticEnvironmentMathLibrary::makeNpcInstigatorId(npcId) for an ABaseAICharacter (the gap G9 comment there), and findInstigatorActor finds NPCs through UAINPCLibrary::findByNpcId (problem 4) |
| Public/CosmeticEventsEnvironmentPresentationFramework/02Tags/T\_CosmeticEventsEnvironmentPresentationFramework.h and Private/.../02Tags/T\_CosmeticEventsEnvironmentPresentationFramework.cpp | Declare Cosmetic.Event.AI.PhaseChanged and Cosmetic.Event.AI.Pain and add them to the list beside ThreatWarned and ZoneCleared (Step 2; needed before Steps 16 and 20 compile) |
| Public/GameFrameworkClassTable/AwakenGameMode.h | bool isWorldRestored() const returns the existing worldRestored field (problem 52) |
| Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp | Rows 5 and 10 take AI.Zones and AI.NPCs (Step 23) |
| Private/GameFrameworkClassTable/AwakenGameState.cpp, Public/GameFrameworkClassTable/AwakenGameState.h | Create UEnemyZoneCarrierComponent (Step 21) |
| Public/CombatFramework/CombatTestDummy.h, Private/CombatFramework/CombatTestDummy.cpp, the Awaken.Combat.SpawnDummy command | After the Combat tests pass with a BP child of ABaseAICharacter (BP\_AI\_CombatTarget), delete them (problem 22) |
| Private/CombatFramework/Stubs/CombatStubs.\*, Private/CheckpointRespawnFramework/Stubs/CheckpointStubs.h | Keep: they answer only when B12 did not register. Update their comments: "replaced by UAIServices when Doc B12 is initialized" |
| Private/CarryEncumbranceFramework/Stubs/CarryStubs.h | Keep for B07's own tests (owner B08 for the corpse). Remove "Doc B12 (the wounded ally)" from its owner line |

**Done when.** grep for TODO\_B12, "PLACEHOLDER for Doc B12" and "TEMPORARY until Doc B12" finds nothing in Source/. The Combat, Checkpoint, Save, Dialogue, Time, Interaction and Character test groups still pass.

## 5. Networking and saving, in one place

**Authority.** All decisions run on the server: the host in co-op, the local machine offline (§11). Every mutating B12 function checks HasAuthority first and refuses with AI.FailReason.NotServer. The controller, perception, memory, StateTree, registry, simulation, group, zone and record subsystems exist or act only on the server.

**Carrier and replicated state (Doc02 19.1).**

| State | Where | Condition | Notes |
| --- | --- | --- | --- |
| npcId, profile | ABaseAICharacter | COND\_InitialOnly | Clients need them: B21's instigator lookup, the danger weight, the hiding OnRep |
| enemyAwareState | ABaseAICharacter | COND\_None | 3.11a; not saved |
| woundedState | UWoundedComponent | COND\_None | Animation, friendly UI |
| selectedWeaponItemId | UWeaponSelectionComponent | COND\_None | Animation weapon set |
| currentPhase | UBossPhaseComponent | COND\_None | Boss bar markers |
| isPhaseHidden | ABaseAICharacter | COND\_None | 3.14 hiding |
| AI.State.\*, AI.Duty.\* mirror tags | The pawn's ASC (Minimal) | TagOnly loose tags | Animation and UI; set with SetLooseGameplayTagCount |
| clearedZoneIds | UEnemyZoneCarrierComponent on AAwakenGameState | COND\_None | The cleared state's carrier (§11) |
| Everything else | Server | not replicated | "Server only, clients do not need it" |

**Messages (Doc02 19.2).** Every AI.\* message is server only. Clients get results through the state above. One-off feedback uses the cosmetic channel: Cosmetic.Event.AI.ThreatWarned, ZoneCleared, PhaseChanged (PROPOSED) and Pain (PROPOSED). No warning ever reaches a client by itself (§11).

**Client requests (Doc02 19.6).** Orders and weapon-priority edits arrive as host-validated requests (Steps 10, 14). The checks: authority, the NPC is friendly, the requesting player is not incapacitated, the data is known and allowed (no Firearm). Range and line of sight are the Talk interaction's checks, done before the dialogue opens (B18, R11). A refusal returns its reason and changes nothing (Doc02 §6). Save, sleep and Talk gates are host checks that a client cannot skip (Step 8).

**Save.** World scope only: AI.Zones (zone records) and AI.NPCs (friendly NPC records and dead friendly ids), both version 1, restored at B06 rows 5 and 10. Both restores run after the level's actors have begun play, so each reconciles the loaded actors, and AI characters initialize only after GameFlow.WorldRestored (problem 52). Ids, never pointers (Doc02 19.3, 19.8).

**Streaming (Doc02 18.1).** (1) Records: the zone record and the friendly NPC record. (2) Kept by UEnemyZoneSubsystem and UNPCRecordSubsystem on the server while the area is unloaded. (3) Streaming out a placed actor writes the friendly record and removes the actor from the registry and the simulation; it is never a death. Streaming in restores the record, and a dead or retired actor destroys itself. Actors that R14 spawned are despawned and re-created by R14 with the area (Step 18 item 5).

## 6. Files to create

Under Source/TheAwaken/, in the layout of Doc02 20.3. "(exists)" means an empty placeholder to fill.

```
Public/AINPCFramework/
    00Enums/E_AINPCFramework.h                     (exists)
    01Structs/S_AINPCFramework.h                   (exists)
    02Tags/T_AINPCFramework.h                      (exists)
    03Interfaces/BPI_AIPopulationService.h
    04Delegates/D_AINPCFramework.h
    AINPCLog.h  AIMessages.h  UAINPCSettings.h  AINPCLibrary.h  AIServices.h
    BaseAICharacter.h  BaseAIController.h (exists)
    PerceptionComponent.h (exists)  SenseModules.h  AIMemoryComponent.h (exists)
    GoalComponent.h (exists)  FactionComponent.h (exists)  GroupComponent.h (exists)
    WoundedComponent.h (exists)  WeaponSelectionComponent.h (exists)  BossPhaseComponent.h
    AwarenessRegistry.h (exists)  FactionRelationshipSubsystem.h  AIGroupSubsystem.h  AISimulationSubsystem.h
    EnemyZoneActor.h (exists)  EnemyZoneSubsystem.h  EnemyZoneCarrierComponent.h  NPCRecordSubsystem.h
    DA_NPCProfile.h (exists, replaced)  DA_FactionDefinition.h (exists)  DA_GroupProfile.h (exists)
    DA_BossPhaseDefinition.h (exists)  DA_DutyDefinition.h  DA_EnemyZoneList.h
    AIStateTreeTasks.h  AIStateTreeConditions.h
Private/AINPCFramework/
    02Tags/T_AINPCFramework.cpp                    (exists)
    AINPCLog.cpp  UAINPCSettings.cpp  AINPCLibrary.cpp  AIServices.cpp
    BaseAICharacter.cpp  BaseAIController.cpp (exists)
    PerceptionComponent.cpp (exists)  SenseModules.cpp  AIMemoryComponent.cpp (exists)
    GoalComponent.cpp (exists)  FactionComponent.cpp (exists)  GroupComponent.cpp (exists)
    WoundedComponent.cpp (exists)  WeaponSelectionComponent.cpp (exists)  BossPhaseComponent.cpp
    AwarenessRegistry.cpp (exists)  FactionRelationshipSubsystem.cpp  AIGroupSubsystem.cpp  AISimulationSubsystem.cpp
    EnemyZoneActor.cpp (exists)  EnemyZoneSubsystem.cpp  EnemyZoneCarrierComponent.cpp  NPCRecordSubsystem.cpp
    DA_NPCProfile.cpp  DA_FactionDefinition.cpp  DA_GroupProfile.cpp  DA_BossPhaseDefinition.cpp  DA_DutyDefinition.cpp  DA_EnemyZoneList.cpp
    AIStateTreeTasks.cpp  AIStateTreeConditions.cpp
    AICheatCommands.cpp  AIDebugDraw.cpp
    Stubs/AIStubs.h  Stubs/AIStubs.cpp             (UStubAIPopulationService, TEMPORARY, owner R14)
    Tests/AINPCFrameworkTests.cpp
```

Shared files changed: TheAwaken.uproject (two plugins), TheAwaken.Build.cs (four modules), Config/DefaultEngine.ini (navigation), Config/DefaultGame.ini (UAINPCSettings, Asset Manager types NPCProfile, FactionDefinition, GroupProfile, BossPhaseDefinition, DutyDefinition), Config/DefaultGameplayTags.ini (the Faction.\* content leaves), and the files of Step 24.

Content (not code): one UDA\_NPCProfile per starting kind (passive wildlife, hostile predator, hostile human, friendly survivor, A100), the faction assets, one group profile, one boss phase definition for the test boss, one UDA\_DutyDefinition per duty, the StateTree assets of Step 11, BP\_AI\_Test and BP\_AI\_CombatTarget, the zone list, and a test map TestMap\_AI with one enemy zone, a friendly NPC, a river and a small player base.

## 7. Hand-off: edits to other documents and decisions

### 7.1 Edits other documents need

Each one is a ripple edit under Doc00 7.1, asserted in the owning document.

| Document | Edit |
| --- | --- |
| B12 | §4: add ABaseAICharacter, UBossPhaseComponent, UAIGroupSubsystem, UAISimulationSubsystem, UEnemyZoneSubsystem, UEnemyZoneCarrierComponent, UNPCRecordSubsystem, UAIServices. §7: the FS\_ names and the new structs. §8: UDA\_DutyDefinition, UDA\_EnemyZoneList, the new profile fields. §10: remove B07 from AI.Wounded's listeners (problem 25). 3.23: close the OPEN item (problem 42). 3.22: the registry is keyed by target (problem 13). §17: the full file list of section 6 |
| R16 | ANPC\_Base derives from ABaseAICharacter; NPCId is its npcId field; ANPC\_Base calls UGoalComponent::suspendForScene and resumeAfterScene, and the TEMPORARY listener in UGoalComponent is deleted |
| R14 | §6: Combat.Death no longer removes zone residents (problem 27). Name the calls into B12: addPendingResidents, getZoneState, beginRegarrison, retirePlacedCopy, findRecord, initializeFromSpawn (through IBPI\_SpawnLifecycle; spawn with SpawnActorDeferred and set profile, npcId, zoneId and guardPointIndex before FinishSpawning), and the population seam B12 calls: requestGuards, recreateResidents (a post-restore hint only), recordNpcDeath(npcId). Pass FS\_NPCSpawnContext. Despawning a resident with its area is not a death. The Spawn record takes its own restore row 5b. All of this is written out in the R14 guide (TheAwaken\_DocR14\_StepByStep\_Implementation\_Guide.md) |
| R11 | A choice effect that calls requestOrder and requestWeaponPriority on the host (problem 20) |
| R03 | getResolvedWeapon reads the NPC's selection; the hit zone lookup reads the profile's hitZoneMap; Noise.Fight on a melee hit; the NPC ranged attack and ammunition path (problem 19) |
| R08 | initializeNpcVitals takes the health multiplier; rescaleNpcHealth (problem 15) |
| R12 | requestSleepTimeSkip refuses with EnemyAware (problem 11); hasAwareHostileNear(location) with the sleep object's location (problem 12) |
| B18 | reportHearingStimulus forwards to UCombatServices::reportNoise (problem 8). Name the Noise.\* tags of its interaction noise data and set their loudness to 1.0 |
| R07 | The movement noise seam is final; the noise tags are Noise.Walk, Crouch and Sprint with loudness 1.0; only player-controlled pawns report movement noise (problems 9, 10, 54) |
| B19, B06 | AAwakenGameMode::isWorldRestored() (problem 52) |
| B21 | Declare Cosmetic.Event.AI.PhaseChanged and Cosmetic.Event.AI.Pain (PROPOSED). makeInstigatorId reads npcId |
| B01 | None required: Building.Piece.Destroyed answers the demolition request. Confirm the ghost piece does not affect navigation (Step 17) |
| B02 | None: the guard service seam is answered as written. Confirm that the guard filters (underwater, dungeon) stay on the B02 side |
| B22 | 3.6: remove the stray "Gunshot noise" row (problem 45). 3.4 and 3.5: the commands and views of section 8 |
| Tag Registry | The AI.\*, Perception.Sense.\*, Noise.\*, Faction.\*, AI.Memory.\*, AI.Event.\*, AI.Situation.\*, AI.Role.\*, AI.Fear.\*, AI.FailReason.\* and AI.State.Frozen.\* leaves of Step 2 and Steps 12, 13, 18 |
| B06 | Restore rows 5 and 10 name AI.Zones and AI.NPCs |

### 7.2 Decisions still open

| Decision | Whose | Guide's default until decided |
| --- | --- | --- |
| How NPCs hold ranged ammunition and how Combat fires for them (problem 19) | Designer, R03, R01 | Enemies melee and Unarmed only; ranged entries skipped |
| How a dialogue choice sends an order or a priority edit (problem 20) | R11, R16 | Dev commands only |
| Firearms for friendly NPCs (A116) | Designer | Refused for every NPC |
| Tier distances, perception ranges, every grey-box number (§14.1, A100) | Designer after the grey-box test | Placeholders in UAINPCSettings and the profiles |
| The pawn class for every AI (problem 2) | Designer, R16 | ABaseAICharacter, R16 derives from it |
| The baked zone list (problem 29) | Designer, B02 | UDA\_EnemyZoneList with Awaken.AI.BuildZoneList |
| Sleep gate reference point in code (problem 12) | R12 | The pawn's location until R12 passes the sleep object's |
| Day and night halves of the four phases (Step 19) | Designer | Dawn and Day are day; Dusk and Night are night |
| Smell (3.2, §16) | Designer | Extension point only, no records |
| R05 equipment for NPCs (problem 53) | Designer, R05 | Armor from the profile, weapon from UWeaponSelectionComponent |
| Whether AI movement makes noise (problem 54) | Designer, R07 | No: only players' movement is heard |
| Which creatures lack CanBreach (Step 17) | Designer | Every profile that can fight has it |
| A per-area bark limit (R16 S5-F37) | R09, R16 | Not B12 |

### 7.3 Entries for the Index

Every PROPOSED (guide) item must be logged (Doc00 7.3): ABaseAICharacter and the pawn/controller split; npcId on every AI character; UAIServices as the owner of the four seams; isEnemy and isFriendlyNpc definitions; the Noise.\* names and the radius × loudness rule; the target-keyed awareness registry and isActorThreatened; E\_EnemyAwareState mapped to the audio enum; the profile fields (factionTag, capabilities, defaultDuty, duties, senses, memory maps, fear, wounded, carried weapons, activity flags, hitZoneMap, groupProfile, bossPhases, dangerWeight, harvestArchetypeTag, bark fields, woundedCarrySlotCost); UAINPCSettings and its fields; the sense modules; UDA\_DutyDefinition and the AI.Duty.Current linked-asset state; the threat situation tags and the response table; UFearState and the AI.Fear.\* tags; UAIGroupSubsystem and roles; UBossPhaseComponent, E\_BossPhaseTrigger and Cosmetic.Event.AI.PhaseChanged; the freeze mechanism and its reasons; UAISimulationSubsystem; UEnemyZoneSubsystem, FS\_ZoneRecord, E\_ZoneState, UDA\_EnemyZoneList, Awaken.AI.BuildZoneList and UEnemyZoneCarrierComponent; UNPCRecordSubsystem and FS\_NPCRecord; the save keys AI.Zones and AI.NPCs; IBPI\_AIPopulationService and FS\_NPCSpawnContext; the hiding flag; Cosmetic.Event.AI.Pain; initialization after GameFlow.WorldRestored and AAwakenGameMode::isWorldRestored; SpawnActorDeferred for spawned AI; retiredPlacedIds; deadFriendlyIds; the hold set and its AI.State.Frozen.\* reasons; the one-distance unattended-base rule; acquisition by hearing for profiles without vision and by damage; isActorThreatened as "a hostile targeting it within the nearby distance" with combat pushed by noteCombat; the CanBreach gate; bodyRemovalDelaySeconds; the bark field rename; AI movement makes no noise; the R03, R07, R08, R12, B18, B19 and B21 edits of 7.1.

## 8. Dev Tools and Testing

This closing section is required by Doc B22 3.10. The commands, the debug views and the tests are PROPOSED additions to Doc B22 3.4, 3.5 and 3.7 unless B22 already lists them.

### 8.1 Commands

Named by Doc B22 3.2: Awaken, the domain, the verb. Each runs through the owner's public functions, writes one line to LogAwakenAI with the result or the refusal reason tag, never saves, and takes an optional player=\<index> where a player is involved. They live in Private/AINPCFramework/AICheatCommands.cpp, non-shipping, as FAutoConsoleCommandWithWorldAndArgs, in a file-named namespace (the unity-build rule of the Mohamed integration). An NPC argument is the npcId, or "nearest" for the AI character nearest the player.

| Command | What it does | Runs |
| --- | --- | --- |
| Awaken.AI.KillZone zoneId | Listed by B22. Kills every loaded resident through Combat (confirmDeath with a dev damage type, so the real death path runs) and marks unloaded residents dead in the record. Raises the same cleared message as a real clear | Host |
| Awaken.AI.Freeze | Listed by B22. Toggles the hold reason AI.State.Frozen.Dev on every AI (Step 18) | Host |
| Awaken.AI.SpawnTest profile [count] | TEMPORARY until R14 builds Awaken.AI.Spawn: spawns BP\_AI\_Test with SpawnActorDeferred, sets the named profile, finishes the spawn at the cursor and calls initializeFromSpawn with a test context | Host |
| Awaken.AI.State npc | Prints what this machine has. On the host: faction, duty, order, tier, aware state, wounded state, selected weapon, target, hold reasons, StateTree active states. On a client: only the replicated fields (npcId, profile, aware state, wounded state, selected weapon, boss phase, hidden) | Local, read |
| Awaken.AI.Memory npc | Prints every memory record with its current confidence and age | Host |
| Awaken.AI.Detected player=\<i> | Prints isPlayerDetected, isPlayerHunted and the distance of the nearest aware hostile, so the 30 m edge can be checked | Host |
| Awaken.AI.Noise tag [loudness] player=\<i> | Reports a noise at the player through the real seam | Host |
| Awaken.AI.Order npc dutyTag player=\<i> | Runs requestOrder and prints the refusal reason or OK | Host |
| Awaken.AI.SetWeaponPriority npc itemId,itemId,... | Runs requestWeaponPriority | Host |
| Awaken.AI.Wound npc state | Sets health to the profile's threshold for that state through Stats, so the wounded path runs | Host |
| Awaken.AI.Faction factionA factionB | Prints the relation from both sides | Host |
| Awaken.AI.Tiers | Prints the tier of every registered AI and the distance to the nearest player | Host |
| Awaken.AI.Zone zoneId | Prints the zone record: state, residents, pending, dead, lost | Host |
| Awaken.AI.BuildZoneList | Editor only. Bakes UDA\_EnemyZoneList (Step 21) | Editor |
| Awaken.AI.Validate | Runs the data check of Step 3 and the zone list check of Step 21 | Any |

The situations most likely to break the framework are a cleared base with pending guards (KillZone, then a respawn at the checkpoint), an aware enemy at exactly the nearby distance (Detected), and a base that its players leave while it is attacked (Freeze and Tiers). These commands reach each in seconds.

### 8.2 Debug views

All TAutoConsoleVariable\<int32>, local only, never replicated, non-shipping, drawn in AIDebugDraw.cpp on the host (where the data is). B22 3.5 lists four views that involve B12:

| View | Draws |
| --- | --- |
| Awaken.Debug.Perception | Each AI's sight cone and hearing range, the noise events it received in the last seconds (tag, range), its target line and aware state |
| Awaken.Debug.Navigation | The path each AI follows, partial paths in a second colour, the closest reachable point and the breach target (with R16 for friendly NPCs) |
| Awaken.Debug.Zones | Each zone box with its id, state, resident and pending counts; a line from the box to each loaded resident (with R14 for the re-garrison timer) |
| Awaken.Debug.Streaming | The tier of each AI as a colour above its head (with Doc02 18.1, B15 and R16 for the rest of the view) |

### 8.3 Log category and Log-level lines

The category is LogAwakenAI (Doc B22 3.6), written with AI\_LOG, so every line names Host, Client or Offline, and the npcId or zoneId where it applies. Log level: AI initialized; target acquired and lost; duty changed and order accepted or refused (with the reason); wounded state changed; recovered; Essential recovery; weapon selected (when it changes); threat response chosen; warning sent; group leader died and the outcome; morale crossed a profile threshold; boss phase changed; tier changed to or from Dormant; frozen and unfrozen with the reason; zone resident died, lost, pending added; zone cleared; friendly NPC death reported; every refusal with its reason tag. Warning: a noise tag with no row (once per tag), a profile with no tree, a missing zone. Verbose: every noise report, every tier change, every memory record write.

### 8.4 Automated tests

Tiers are those of Doc B22 3.7. Tier 1 runs with no world or with a bare world; tier 2 in a test map; tier 3 with a listen server and a client.

| # | Tier | Test | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | 1 | Weapon selection | A profile with an uncarried first choice, a melee second, a Firearm, an empty list | Second choice wins; Firearm skipped; empty list gives Unarmed; the player list beats the default; never null |
| 2 | 1 | Threat response is not universal | One warning and three contexts (away, following, inside base), a cowardly fear entry, a fearless profile | Flee, Defend, Defend directly; the cowardly one hides; the fearless one ignores fear |
| 3 | 1 | Gunshot noise (the B22 row "B12 Gunshot noise") | The noise list with Noise.Firearm and Noise.Sprint | reportNoise computes the range from the row times loudness; the firearm range is larger; a tag with no row is not heard and logs once |
| 4 | 2 | Aware-hostile gates | A hostile NPC with the player acquired at 29.9, 30.0 and 30.1 m; a remembered record older and younger than the age; a Peaceful run | Save refused at 29.9 and 30.0, allowed at 30.1; Talk refused at any distance; sleep registration cancelled; remembered counts only while fresh and near; Peaceful always allowed |
| 5 | 2 | Cleared zone (the B22 row) | A zone with two placed residents | Killing one leaves it occupied; killing the second raises AI.Zone.Cleared once; pending guards make it not clear before any actor exists; a dead resident that streams in again destroys itself; beginRegarrison empties the dead set but the killed placed actors still do not come back; a lost resident that is killed later still enters the dead set. The re-garrison timer half of the B22 row is R14's |
| 6 | 2 | Wounded and Essential | Two profiles with different thresholds; an Essential friendly NPC | Different transitions from the same damage; recovery restores the data fraction; the Essential NPC stops at the floor and recovers after one in-game hour, also across a skip, and not while threatened |
| 7 | 2 | Rescue reuses Carry | A rescuer with CanCarryWounded and a Downed ally | The ally is carried through UCarryComponent; the rescuer cannot attack; it drops the ally to fight; the ally's StateTree and collision come back on drop |
| 8 | 2 | Unattended base and sleep freeze | A small player base, an enemy attacking it, the player walking away; a sleep skip | The enemy freezes and the base takes no damage; it resumes when the player returns; no enemy moves during the skip |
| 9 | 2 | Save round trip | A friendly NPC with an order, a priority list and half health; a half-cleared zone; a killed placed friendly NPC | After save and load all four values match, applied to the NPC that was already loaded before the restore; the zone keeps its dead and living residents; the killed placed NPC does not reappear. No AI initializes before GameFlow.WorldRestored |
| 10 | 2 | Data check | One asset per defect of Step 3 item 7 | Each defect fails Awaken.AI.Validate with a line naming the asset |
| 11 | 3 | Replication | A listen server and one client | The client sees enemyAwareState, woundedState, the selected weapon, the boss phase and the phase hiding; the client has no controller, no registry and no StateTree for any AI; a client order request is validated on the host |

### 8.5 Two-player check

On a listen server with one client. The client must see every item below on its own screen.

1. Both players walk near a hostile NPC. It acquires the nearer player. Both machines' music rises (aware state). The client sees the enemy turn and approach.
2. The client sprints behind a wall near a second enemy: it reacts (hearing). The client crouches past it at the same distance: it does not.
3. The client tries to save at a Save Point with an aware enemy within 30 m: refused with the EnemyAware reason line. The host, far away, saves.
4. The host orders a friendly NPC to follow the client (Awaken.AI.Order ... player=1). It follows the client. The client is Downed: the NPC goes back to Standby at its base.
5. An enemy attacks the players' base while the client is there. The client walks far away: the enemy stops moving and the wall takes no damage. The client returns: it resumes.
6. The players kill every resident of an enemy zone. The client sees the base-cleared feedback (cosmetic event) and the cleared state (carrier). The client dies and respawns Restrained at that zone's checkpoint with guards once R14 exists (none with the stand-in).
7. A friendly NPC is Downed by an enemy and another NPC carries it to the base. The client sees the carry and the wounded pose.
8. Both players sleep. During the skip no enemy moves on either machine.

### 8.6 Done when

The commands run, the eleven tests pass, the two-player check has been done on a listen server plus one client, and Awaken.AI.Validate passes on the content of section 6.
