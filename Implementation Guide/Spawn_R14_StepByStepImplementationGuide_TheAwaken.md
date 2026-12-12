# The Awaken — Implementation Guide: Spawn Framework (Doc R14)

Step-by-step build guide · Unreal Engine 5.8 · Written from Doc R14 (with every amendment up to Index A110) and the documents it touches · Code follows Doc02 §20 · Version 2: checked against the TheAwaken project source (branch yasir, after Doc R07) and against the Doc B12 implementation guide in this folder, then corrected after an independent review (nothing acts before GameFlow.WorldRestored, seam and save unregistration, friendly placement and streaming, guard rings, the fill result, spawn point reuse)

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `USpawnSubsystem` (.h/.cpp) | Listeners capture a weak `this`; unregistering goes through a cached router. | SIM-SPAWN-001 |

---

## 1. How to use this guide

This guide turns Doc R14 into an ordered build. It changes no design decision. Where the documents are silent, contradict each other or carry stale text, section 2 says so. Anything the guide has to invent is marked **PROPOSED (guide)** so it can be logged in the Index (Doc00 7.3). Where the project already holds a class, a field, a seam or a tag, the guide uses it and says so (section 2.1).

Every step has four parts: **Goal**, **Build**, **Code** (only where the spec leaves room for mistakes) and **Done when**. Steps run in dependency order, so each one can be compiled and tested before the next begins. Spec sections are cited as (3.5) for Doc R14 and (Doc B12 3.19) for other documents. "The B12 guide" means TheAwaken\_DocB12\_StepByStep\_Implementation\_Guide.md in this folder.

**Build order.** R14 has a Hard dependency on Doc B12 (§1): the zone record, the NPC profile, the AI pawn and the population seam all live there. Build B12 first, from its guide. R14 then fills the seam B12 left for it. Step 1 lists what must exist before R14 starts.

**Conventions used in every code block**

- Doc02 §20: camelCase for every variable, parameter and function; no b prefix on booleans; enum values in PascalCase; the prefixes E\_, FS\_, UBPI\_/IBPI\_, FD\_, T\_ and UDA\_; braces as in 20.4 (`){` on one line, `}` alone on its line, `}else{` joined, braces always).
- The spec writes names in PascalCase (RequestSpawn, CanSpawnAt, RegarrisonDays, bCanRegarrison, bEnemiesExist). In code they are camelCase without the b prefix (requestSpawn, canSpawnAt, regarrisonDays, canRegarrison, enemiesExist). Spec structs S\_X become FS\_X (Doc02 20.2).
- Names that Unreal defines keep their exact spelling (Doc02 20.5): Initialize, OnWorldBeginPlay, BeginPlay, EndPlay, SpawnActorDeferred, FinishSpawning, IsDataValid and the like. They are marked *engine name* where they first appear.
- There is no new module. All code goes in the existing module TheAwaken, in the folder SpawnFramework (under Public/ and Private/), with the export macro THEAWAKEN\_API.
- Engine calls marked **verify** must be checked against the UE 5.8 headers (C:\Program Files\Epic Games\UE\_5.8).

## 2. Read this first: problems found in the documents

I read R14 together with Doc00, Doc02, the Tag Registry, the B12 guide and the documents R14 touches (B01, B02, B06, B12, B13, B15, B21, B22, R06, R12, R13, R16). **Stale** and **Naming** rows are small text fixes. **Gap** rows are filled by a proposal in this guide. **Open** rows need a decision from the designer or another framework owner. **Project** rows come from the check against the project source. **Conflict** rows are two documents that disagree. **Risk** rows are timing or engine risks, each handled in the step named.

| # | Type | What the documents say | What this guide does |
| --- | --- | --- | --- |
| 1 | Project | §12 lists one file per enum and per struct. The project already has the folder SpawnFramework with 13 empty placeholder files: 00Enums/E\_SpawnFramework.h, 01Structs/S\_SpawnFramework.h, 02Tags/T\_SpawnFramework.h (+ .cpp), 03Interfaces/BPI\_SpawnLifecycle.h, DA\_SpawnWaveDefinition, DA\_ZoneGarrison, SpawnPoint, SpawnSubsystem (each .h + .cpp) | Fill them, one file per category as Doc02 20.3 requires, and create the rest beside them (Step 1) |
| 2 | Project | R14 §1 makes B12 a Hard dependency. B12 is not built yet: AINPCFramework holds empty placeholders. R14 cannot spawn an AI character, read a profile or register zone residents without it | Build B12 first. Step 1 lists the B12 pieces R14 calls. Nothing in this guide stands in for B12 |
| 3 | Gap | The B12 guide declares IBPI\_AIPopulationService (requestGuards, recreateResidents, recordNpcDeath) in its own 03Interfaces folder, registers a stand-in UStubAIPopulationService, and gives no signatures | This guide fixes the signatures (PROPOSED, Step 5). USpawnSubsystem implements the interface and registers itself in R01's seam registry, which replaces B12's stand-in. B12's header must match: edit 7.1. The registry lives on the game instance, refuses a null implementation and has no unregister, so a world subsystem left in it would keep its world alive: PROPOSED edit to R01, UInventoryServices::unregisterSeam(interfaceClass, implementation), which removes the entry only when it is that object (Step 5). B12's UAIServices then returns 0 guards when the seam is missing |
| 4 | Gap | B12 3.23 and the B12 guide: R14 fills the zone's pending-resident set at acceptance (S5-F05). The B12 guide calls UEnemyZoneSubsystem::addPendingResidents(zoneId, entries) without a type for entries; B12's record holds pendingResidents as TMap\<FGuid, int32> (id → guard point index) | addPendingResidents(FName zoneId, const TMap\<FGuid, int32>& residents), the record's own shape (PROPOSED, Step 10). recreateResidents takes the same map |
| 5 | Conflict | R14 §6: "Combat.Death — Spawn listens — Removes zone residents; starts NPC respawn records". B12 3.19, 3.23 and the B12 guide: B12 removes a resident when it dies and calls recordNpcDeath for a friendly NPC | B12 owns both. R14 listens to Combat.Death only for its own bookkeeping: it prunes its resident manifest and frees the dead actor's spawn point (Steps 5, 10). Fix R14 §6 |
| 6 | Project | §4 names RequestGuards(Checkpoint, Player). The project's call is already fixed: B02 reads guardCount from the active UDifficultyProfile and calls IBPI\_CheckpointGuardService::requestGuards(checkpointId, zoneId, player, count, aroundLocation) only for a main-world Enemy checkpoint that is not underwater and whose zone is clear; 0 guards is valid (CheckpointSubsystemDeath.cpp). B12's UAIServices forwards it to the population seam | R14's requestGuards keeps that signature. It repeats none of B02's filters and does not read guardCount itself (Step 12) |
| 7 | Gap | §1 and §6 name "OnSuccessfulSleep (group skip)". No such message exists. UTimeSubsystem raises, for a group sleep, Time.SkipStarted (fade out), then Time.SkipAnnounced while isGroupSleepSkipRunning() is true, then the 05:00 rollover's Time.DayPassed, then Time.PhaseChanged, then Time.SkipEnded (TimeSubsystemSleep.cpp, executeSkip) | One sleep is counted on Time.SkipAnnounced when isGroupSleepSkipRunning() is true. Records whose sleeps are used up respawn on the Time.DayPassed that follows inside the same skip (XQ-S3-11: "Respawn timers fire at the 05:00 rollover") (Step 14) |
| 8 | Risk | Time.DayPassed is raised on every machine (clients raise it from the replicated calendar). Time also raises DayPassed and PhaseChanged inside its own restore (row 3, firstWatch forced) and in initializeNewWorld, both before R14's restore and before GameFlow.WorldRestored. Acting on them would fill zones and spawn wildlife against records that rows 5 and 5b then overwrite | Every R14 listener runs on the server only. Until GameFlow.WorldRestored has been handled (worldReady, not saved), every Time handler, spawn point creation and recreateResidents only log and return. At WorldRestored R14 sets lastHandledDay = UTimeSubsystem::getDaysPassed(), then worldReady = true; after that the day handler acts only when newDayCount > lastHandledDay (Steps 5, 17) |
| 9 | Gap | 3.7: "Each spawnable character definition carries a hostile flag that Spawn reads (flag name PROPOSED)" | No new flag. The unit's B12 profile names its faction; hostile means UAINPCLibrary::isFactionHostileToPlayers(world, profile->factionTag) (Doc B12 guide, Step 5). One rule for B12 and R14 |
| 10 | Project | §1 and 3.7 name GuardCount, EnemyCountMultiplier, FriendlyNPCRespawnRule and bEnemiesExist. UDifficultyProfile already holds guardCount, enemyCountMultiplier, friendlyNPCRespawnRule (E\_NPCRespawnRule: AfterNSleeps, Never, AllAtStart), sleepCount, enemiesExist and lateGameSpawnDayShift (PLACEHOLDER 0) | R14 reads those fields through UDifficultySubsystem::get(world)->getProfile() (Steps 7, 11, 14). Nothing is copied |
| 11 | Gap | Garrisons and waves list "types" and an "ActorClass". A spawned AI character also needs its B12 profile (R14 3.12: "Spawn creates the actor, assigns its DA\_NPCProfile") | PROPOSED (guide): FS\_SpawnUnit = a soft actor class (an ABaseAICharacter child) plus a soft UDA\_NPCProfile. Every garrison and wave entry names a unit (Step 2) |
| 12 | Gap | 3.4 says garrison entries "may carry a minimum DaysPassed" and, at the same time, "for days beyond the last row of the garrison table, the last row keeps applying" (A93). The two only agree if the table is a series of rows by day | PROPOSED (guide): UDA\_ZoneGarrison holds stages (FS\_GarrisonStage: minDaysPassed and the entries of that stage). The active stage is the last one whose minDaysPassed − lateGameSpawnDayShift is at or below DaysPassed; beyond the last stage the last one keeps applying (Step 3) |
| 13 | Gap | 3.3: guards are "the same types that live in that area", picked from the garrison table "with a data flag that excludes bosses"; the day rules "do not apply to guards" (S2-F29) | PROPOSED (guide): the guard pool is the entries of the active stage whose excludeFromGuards is false, weighted by count; if that leaves nothing, the first stage's entries. EnemyCountMultiplier and the player curve never touch the count (Step 12) |
| 14 | Gap | B12's zone record keeps only ids, a pending set and guard point indices. To re-create a resident R14 made ("re-created at their posts", S5-F06, A87 item 27) the unit and the post must be known | PROPOSED (guide): R14 keeps a resident manifest: npcId → zoneId, unit, spawn point id or a free transform, guard point index. It is saved in R14's snapshot and pruned when a resident dies (Step 10) |
| 15 | Gap | 3.11: actors "are created when the area streams in and removed when it streams out". Nothing says how Spawn learns that an area streamed, and an unloaded zone still needs posts for its residents | The zone's spawn points are the signal: ASpawnPoint registers in BeginPlay and unregisters in EndPlay (§2). When a point with a zoneId registers, R14 creates the living manifest residents tied to it; when it unregisters with the reason RemovedFromWorld, R14 despawns them (not a death). Posts of unloaded zones come from UDA\_SpawnPointIndex, baked in the editor (Step 3). Every zone that has garrison data needs at least one Resident point: the data check fails otherwise (Steps 3, 4, 10) |
| 16 | Risk | Under World Partition an actor spawned at runtime is not a cell actor and never streams out by itself; but the ground under it does, and a character with no floor falls. At GameFlow.WorldRestored no player pawn exists yet (players are held until after it), so most friendly places are unloaded then | PROPOSED (guide): a friendly manifest (npcId → unit and target transform) for every friendly NPC R14 spawns. Creation happens only when the target's area is loaded (retried by the low-rate timer). The distance timer writes the B12 record of an R14 friendly NPC whose spot is no longer loaded, despawns it with reason Streamed and re-creates it when the area loads (Steps 14, 15, 17) |
| 17 | Gap | B12 3.19 (S5-F30): "A zone whose entries are all gated by MinDaysPassed stays Unoccupied until its first resident exists." Nobody fills such a zone the first time | PROPOSED (guide): R14 fills an Unoccupied zone with garrison data when its active stage has entries, at GameFlow.WorldRestored and on each Time.DayPassed. It asks UEnemyZoneSubsystem::getZoneState(zoneId), a query the B12 guide must add (7.1) (Step 10) |
| 18 | Conflict | The B12 guide (problem 55, Step 23): a respawned friendly NPC (initializeFromSpawn with a Spawn.Source.FriendlyNPC context) leaves deadFriendlyIds, and on Peaceful "R14 ... marks the placed copies with the same set". Removing the id would let the placed level copy come back when its cell streams in, beside R14's spawned copy | PROPOSED (guide): B12's UNPCRecordSubsystem gets a second saved set, relocatedPlacedIds, filled by retirePlacedCopy(npcId) and never emptied; isDeadFriendly checks both sets. R14 calls retirePlacedCopy before every friendly spawn (respawn and Peaceful start). Edit to the B12 guide, 7.1 (Step 14) |
| 19 | Gap | 3.6 (S5-F22): "If the NPC died before it was discovered, the found place defaults to its designer-placed starting location." On Peaceful every NPC is placed at the start. Both need every friendly NPC of the world, loaded or not | PROPOSED (guide): UDA\_FriendlyNPCRoster, baked in the editor by Awaken.Spawn.BuildNPCRoster: npcId, unit, placed transform and the discovery tag. The same command bakes UDA\_SpawnPointIndex (problem 15). Like B12's zone list, the bake must see unloaded actors (Step 3) |
| 20 | Gap | 3.6 and §11 (A87): the found place is recorded "when it is discovered (Doc B15 volume or Doc R06 unlock)"; "the NPC registers its found transform with Spawn". The project's discoveries are R06 unlock tags Progression.Discovery.NPC.\*, announced by Progression.UnlockGranted (FS\_ProgressionUnlockMessage) | R14 listens to Progression.UnlockGranted on the server. A tag that matches a roster row's discoveryTag records the found place: the NPC actor's location when it is loaded, else the roster's placed transform (Step 14). The NPC itself registers nothing |
| 21 | Open | 3.6's table: Peaceful "All present at the start location from the beginning (nothing to respawn)". A friendly NPC can still die there to the environment (drowning, a fall), and E\_NPCRespawnRule::AllAtStart says nothing about it | Default until decided: a Peaceful death respawns after one sleep, at its found place (its Peaceful start slot). Designer decides (7.2) |
| 22 | Project | 3.13: the friendly fallback is "the rule of Doc R13 3.11". The project has it: FGameFlowSafeSpot (GameFlowSafeSpot.h): isUsable(world, location, grounded) (ground and no solid overlap, so a building piece makes it unusable), findUsableAround(world, centre, found) and resolve(world, hasWanted, wanted, gameStart), the whole ladder (wanted place → nearest Save Point, read from the building records so unloaded Save Points count → game start). It does not test water, and the project has no lava | R14 uses isUsable and adds the water test (UWaterRegistrySubsystem::isLocationInWater); lava is one function that answers false until a lava source exists. R14 does not call resolve: resolve re-tests the wanted spot without the water test (a river spot would come back usable), returns a spot beside the Save Point instead of the Save Point itself, and falls silently to the game start when areas are unloaded. PROPOSED edit to B06: FGameFlowSafeSpot::findNearestSavePoint(world, from, savePointLocation) built from its private collectSavePoints and pickNearest; and an isUsable overload that takes a capsule size, because isUsable uses UAwakenGameFlowSettings' fixed player capsule (Step 6) |
| 23 | Gap | S5-F22: "Several NPCs that share one fallback place are spread over slots around the Save Point (the spacing is data), and each slot passes CanSpawnAt." findUsableAround returns one spot | R14 builds a ring of slots around the Save Point's own location (npcSlotSpacingCm, data) and takes the first slot that is usable, passes CanSpawnAt and is not already taken this rollover (Step 6 item 3) |
| 24 | Project | 3.3: "Players cannot build on spawn-point footprints or inside a keep-out radius around enemy checkpoints and guard points (request to Doc B01)". B01 already has IBPI\_BuildKeepOut (isBoxKeptOut) and UBuildingSubsystem::registerKeepOut / unregisterKeepOut, and names R14 as an owner | ASpawnPoint implements IBPI\_BuildKeepOut and registers in BeginPlay (Step 4). The B01 request is answered by the project |
| 25 | Gap | 3.13: CanSpawnAt "needs the area to be loaded". No test is named, and "no ground" cannot be told apart from "not loaded" | A spot is loaded when UWorldPartitionSubsystem::IsStreamingCompleted(EWorldPartitionRuntimeCellState::Activated, a query source at the spot with a small radius, false) is true (*engine name*, WorldPartitionSubsystem.h line 92; **verify** the FWorldPartitionStreamingQuerySource fields). Otherwise CanSpawnAt refuses with Spawn.FailReason.AreaNotLoaded (PROPOSED), and callers wait instead of failing (Step 6) |
| 26 | Gap | 3.11: "Spawn never creates an actor in an unloaded area. It changes the record." 3.5 (S5-F03): a re-garrison or guard request that fails CanSpawnAt keeps the zone cleared and retries | PROPOSED (guide): when the zone is loaded at expiry (a spawn point of it is registered), CanSpawnAt runs on the chosen points first and a failure keeps the zone cleared and retries. When it is not loaded, the residents enter the manifest and B12's pending set at once, and the actors are created at stream-in on the points that pass CanSpawnAt (Steps 10, 11) |
| 27 | Gap | 3.5 (S5-F03, A87): a re-garrison waits until no player is near, and a failed one retries "at each Time.DayPassed and when the last nearby player leaves". Nothing detects the leaving | A low-rate server timer runs only while at least one re-garrison waits, and tests the players' distance to the zone (regarrisonClearDistanceCm, data) (Step 11) |
| 28 | Gap | 3.14: "When it is reached, ambient wildlife is trimmed first. Zone residents, guards and friendly NPCs are not counted against the cap." Only ambient actors count, so nothing else ever needs room | The cap check refuses an ambient request with Spawn.FailReason.GlobalCapReached. Trimming happens when the scaled cap shrinks (a player leaves): the ambient actors farthest from every player are despawned down to the cap (Step 8) |
| 29 | Gap | 3.8: a budget per PopulationGroupTag, scaled Fixed or PerPlayerCount through a data table. No asset is named for either | maxAlive and scalingMode on UDA\_SpawnWaveDefinition (one asset per group, PROPOSED); the curve is DT\_PlayerCountScaling, a DataTable of FS\_PlayerCountScalingRow (playerCount, multiplier) with the eight values of 3.8 (Step 3) |
| 30 | Gap | 3.8 does not say when ambient population is topped up | Event driven: when a spawn point of the group becomes Idle, when an ambient actor leaves, when the phase changes (also the one PhaseChanged after a skip, 3.15) and at GameFlow.WorldRestored (Step 9) |
| 31 | Gap | 3.8: "Only ambient wildlife may be despawned and respawned by distance, at a data-defined radius." No mechanism | One low-rate server timer (ambientDistanceCheckSeconds) despawns ambient actors farther than ambientDespawnRadiusCm from every player. Residents, guards and friendly NPCs are never touched (Step 9) |
| 32 | Gap | §4: BPI\_SpawnLifecycle has "pre-spawn, post-spawn and pre-despawn calls, with difficulty ContextData". The B12 guide already defines the context, FS\_NPCSpawnContext (sourceTag, zoneId, dutyTag, healthMultiplier, npcId, guardPointIndex), and requires SpawnActorDeferred with profile and isSpawnPending set before FinishSpawning | BPI\_SpawnLifecycle carries B12's FS\_NPCSpawnContext; no second context struct. onPreSpawn runs between SpawnActorDeferred and FinishSpawning, onPostSpawn after (ABaseAICharacter forwards it to initializeFromSpawn), onPreDespawn before R14 destroys the actor (Steps 2, 7) |
| 33 | Gap | 3.5 (S5-F09) and Doc02 19.3: Spawn assigns the id of every enemy it creates, at creation | R14 assigns a new GUID (kind 2) at acceptance, before the actor exists, because B12 needs the id in its pending set (S5-F05). A respawned friendly NPC keeps its own npcId (R16 3.3: the id is who the NPC is) (Steps 7, 14) |
| 34 | Gap | 3.5: a dungeon's re-garrison flag is DT\_DungeonDefinition's respawnsEnemies (B02 4.2). Nothing links a zone to a dungeon row | dungeonId on UDA\_ZoneGarrison (None = main world). A main-world zone uses canRegarrison; a dungeon zone uses the row's respawnsEnemies (Step 13) |
| 35 | Naming | §5 uses S\_ structs and b prefixes (bCanRegarrison) | FS\_ structs; canRegarrison (Doc02 20.1, 20.2) |
| 36 | Project | The restore order of B06 has row 5 "Spawn records and enemy zones (R14, B12)" with one save-key slot, which the B12 guide gives to AI.Zones | R14's key Spawn takes a new row 5b, as the B12 guide already says. R14 creates actors only at GameFlow.WorldRestored (after every restore), so the order of rows 5 and 5b does not matter (Step 17) |
| 37 | Gap | §5 names Spawn.Rule.\* "diagnostic rule identifiers" and Spawn.PointState.\* "mirror of E\_SpawnPointState" with no use | Spawn.Rule.\* names which rule decided a refusal or a trim in the log and the debug view (leaves in Step 2). Spawn.PointState.\* is used only by the debug view and the log. Neither is gameplay state |
| 38 | Project | BPI\_DialogueNpc (R11): "While locked the NPC must not despawn or stream out ... R16 and R14 read the lock for that" | DespawnActor and DespawnAllForSource refuse an actor whose talk lock is held (getTalkingPlayer not null) and log it (Step 16) |
| 39 | Gap | B22 3.4: Awaken.AI.Spawn typeId count. "typeId" is not defined | typeId is the name of a UDA\_NPCProfile asset; the unit's class comes from the profile's spawnClass (PROPOSED field on the B12 profile, 7.1) or, when empty, the default AI class in USpawnSettings (section 8) |
| 40 | Gap | The B12 guide's Awaken.AI.SpawnTest is TEMPORARY "until R14 builds Awaken.AI.Spawn" | Awaken.AI.Spawn replaces it: delete Awaken.AI.SpawnTest (Step 18) |
| 41 | Risk | The project crashed once on a message raised from EndPlay of a spec world with no world (B07 note in IMPLEMENTATION\_STATUS) | Every R14 message goes through one helper that returns when the world is null or tearing down (Step 2) |
| 42 | Gap | 3.7: Spawn passes the health multiplier in ContextData; guards are enemies, so it applies to them (S2-F29) | healthMultiplier = the profile's enemyHealthMultiplier for a hostile unit (guards included), 1.0 for any other (Step 7). Damage is never passed (S5-F10) |
| 43 | Gap | §6 lists OnActorSpawned, OnActorDespawned and OnPopulationBudgetExhausted as broadcasts but no payload | Gameplay Messages Spawn.ActorSpawned, Spawn.ActorDespawned and Spawn.BudgetExhausted (PROPOSED leaves), server only, with FS\_SpawnActorMessage / FS\_SpawnBudgetMessage (Step 2) |
| 44 | Open | R14 3.5 PROPOSED, A87 RESOLVED: the re-garrison waits for no player near. Guards are the opposite: they spawn a few metres from the restrained player | The wait applies to EnemyZone and Dungeon garrisons only, never to guards (Steps 11, 12) |
| 45 | Conflict | 3.5 (S5-F03, A107): "a re-garrison or a guard request that fails CanSpawnAt ... is retried at each Time.DayPassed". 3.3 (S2-F25, A110, later): with no valid position there are no guards and the player respawns without them. 3.3 also says RequestGuards "returns NoEligibleSpawnPoint", but B02's interface returns a count | The guide follows A110: a guard request is never retried. requestGuards returns the accepted count and logs NoEligibleSpawnPoint when it is 0. Fix the 3.5 sentence (7.1) (Step 12) |
| 46 | Gap | 3.1 lists only EnemyZone, Guard and FriendlyNPC as skipping the budget and the cap. Dungeon residents are not named | PROPOSED (guide): Dungeon skips both too, because a dungeon is an enemy zone (3.9). 7.1 (Step 7) |
| 47 | Gap | The B12 guide's beginRegarrison empties lostIds but leaves those ids in residentIds, so a living lost resident would count beside the full new garrison | PROPOSED (guide): beginRegarrison returns the lost ids it removes from residentIds; R14 despawns the ones it created (reason SourceCleared) and drops them from its manifest. Edit to the B12 guide (7.1, Step 10) |
| 48 | Gap | Phase-hidden creatures stay alive (B12 hides them), so they would fill a group's budget and day creatures could never spawn. 3.15: wildlife "is rebuilt from the budgets for the phase after the jump" | Only phase-active ambient actors count against a group's budget. PROPOSED (guide) (Step 9) |
| 49 | Risk | On a new Peaceful world, placed friendly NPCs in loaded cells wait for GameFlow.WorldRestored to initialize (B12 guide), and the order of listeners is undefined: a placed copy may initialize before R14's retirePlacedCopy. B12's npcId lookup is filled in BeginPlay, before the dead check, so a placed copy that later destroys itself could overwrite and then remove the spawned copy's entry | PROPOSED edits to the B12 guide: retirePlacedCopy(npcId) also destroys a loaded placed actor with that id (one without isSpawnPending); registerLoadedAI does not overwrite an entry that points at a spawned copy, and unregister removes an entry only when it points at that actor (7.1, Steps 14, 15) |
| 50 | Gap | A guard placed on the fallback ring has no spawn point, so it would never stream out and never be re-created after a load, and its id would keep the zone from ever clearing (S5-F06, A87 item 27) | A ring guard is tied to the zone's Guard point nearest to it (spawnPointId = that point; freeTransform keeps its exact place), so it streams and reloads with that point (Step 12) |
| 51 | Gap | Rule 1 of 3.2 ("one door") does not fit residents and guards: they need posts, pending ids before actors and no second count scaling | fillZone and requestGuards are internal accept paths. They run the unit and difficulty checks of requestSpawn's items 1.1 to 1.3, scale counts once (in planResidents), and feed the same creation queue. Resident posts do not use the point state machine: only the first resident of a post ties to it (Steps 7, 10, 12) |
| 52 | Stale | §9: the resident set of each zone is "Not saved by Spawn" | Still true for B12's set. R14 saves its own resident manifest (problem 14): add one sentence to §9 (7.1) |
| 53 | Risk | AActor::OnEndPlay also fires for LevelTransition, EndPlayInEditor and Quit | onTrackedActorEndPlay ignores those reasons: no point cooldown, no message, no manifest change (Step 5) |
| 54 | Project | Session.PlayerJoined and Session.PlayerLeft are raised on the host (SessionSubsystem) | R14 recomputes the player multiplier and trims the cap on those two messages; no polling (Step 8) |
| 55 | Risk | With AdjustIfPossibleButDontSpawnIfColliding a deferred actor can be destroyed inside FinishSpawning, and B12's initializeFromProfile may destroy it (Peaceful, a dead copy); SpawnActorDeferred does not return null for that | The creation queue checks IsValid(actor) after FinishSpawning and after onPostSpawn; a destroyed actor is a failed creation (Step 7) |
| 56 | Risk | A body can outlive its Combat.Death (B08's corpse swap, B12's removal delay). If the point's cooldown ends and a new actor ties to it first, the old body's EndPlay would reset the new tie and start a cooldown under a living actor; the body would also keep counting against the ambient budget | On Combat.Death of a tracked actor R14 removes it from every set and frees its point at once; ASpawnPoint::onTiedActorGone(actor) ignores an actor that is not its current tie (Steps 4, 5) |
| 57 | Project | B01's keep-out must be registered on every machine, so the client's placement preview is red there too (BuildingPieceActor.cpp) | ASpawnPoint registers its keep-out on every machine and registers with the subsystem on the server only (Step 4) |

### 2.1 What the project already holds

Checked against the project source on branch yasir. "Exists" means the file is in the source and has content.

| Piece | In the project | What this guide does |
| --- | --- | --- |
| Folder SpawnFramework | 13 empty files (problem 1). No 04Delegates folder | Fill and extend (Step 1) |
| UDifficultyProfile, UDifficultySubsystem | enemyHealthMultiplier, enemyCountMultiplier, guardCount, friendlyNPCRespawnRule, sleepCount, enemiesExist, lateGameSpawnDayShift; getProfile(), getDifficulty(), getFriendlyNPCRespawnRule(); Difficulty.Changed (FS\_DifficultyChanged) | Read only (Steps 7, 11, 14, 15) |
| UTimeSubsystem | getDaysPassed(), getCurrentPhase(), isGroupSleepSkipRunning(); messages Time.DayPassed (FS\_TimeDayPassedMessage::newDayCount), Time.PhaseChanged, Time.SkipAnnounced, Time.SkipStarted, Time.SkipEnded | Day timers, sleep counting, phase gating (Steps 9, 11, 14) |
| B02 guard request | IBPI\_CheckpointGuardService through R01's seam registry; B02 filters and counts; DT\_DungeonDefinition with respawnsEnemies; FS\_CheckpointRecord::zoneId (FName) | Answered through B12 and the population seam (Steps 12, 13) |
| UCheckpointSubsystem | getGameStartTransform(controller), findGameStartCheckpoint() | The last rung of the safe ladder (Step 14) |
| FGameFlowSafeSpot | The R13 3.11 ladder (problem 22): isUsable (fixed player capsule), findUsableAround, resolve; collectSavePoints is private | isUsable plus two PROPOSED B06 additions (Step 6) |
| UWaterRegistrySubsystem | isLocationInWater(location) | Found-place water test (Step 6) |
| IBPI\_BuildKeepOut, UBuildingSubsystem::registerKeepOut | Keep-out sources asked by every placement | Spawn points (Step 4) |
| UProgressionComponent | Progression.UnlockGranted (FS\_ProgressionUnlockMessage::unlockedTag); discovery tags Progression.Discovery.NPC.\* | Found places (Step 14) |
| IBPI\_DialogueNpc | getTalkingPlayer() — the host-only talk lock | Despawn refusal (Step 16) |
| UInventoryServices seam registry | registerSeam / getSeam on the game instance; registerSeam refuses null; no unregister | The population seam; unregisterSeam is a PROPOSED R01 edit (Step 5) |
| UAwakenServerWorldSubsystem | The project's base world subsystem that is not created on clients | USpawnSubsystem derives from it (Step 5) |
| Session.PlayerJoined, Session.PlayerLeft | Host messages of the session framework | Player multiplier and cap trim (Step 8) |
| UWorldPartitionSubsystem | IsStreamingCompleted(state, query sources, exact) | The loaded-area test (Step 6) |
| IBPI\_SaveParticipant, USaveSubsystem | The eight-function contract; registerParticipant | R14's snapshot (Step 17) |
| GameFlowRestoreOrder, GameFlow.WorldRestored, AAwakenGameMode | Row 5; the message raised on the host after the World restore or the new-world setup | Row 5b; R14 creates actors at WorldRestored (Step 17) |
| From the B12 guide (must be built first) | ABaseAICharacter (npcId, profile, isSpawnPending, initializeFromSpawn), FS\_NPCSpawnContext, UDA\_NPCProfile (factionTag, activity flags), UAINPCLibrary, UEnemyZoneSubsystem (addPendingResidents, beginRegarrison, isZoneClear, isDeadResident), UDA\_EnemyZoneList, AI.Zone.Cleared (FS\_AIZoneMessage), UNPCRecordSubsystem (deadFriendlyIds), IBPI\_AIPopulationService, AIMessages-style message helper | Called by R14. The few additions R14 needs are B12 edits (7.1) |
| Not built | Doc R16 (ANPC\_Base), the B15 found-place hook (answered by R06's message, problem 20) | — |

## 3. Architecture at a glance

### 3.1 What lives where

Names marked \* are PROPOSED (guide).

| Piece | Class | Lives on | State and replication | Spec |
| --- | --- | --- | --- | --- |
| The one entry point | USpawnSubsystem | UWorldSubsystem, created on the server only | Not replicated: clients never need it (Doc02 19.1). Implements IBPI\_AIPopulationService and IBPI\_SaveParticipant | §2, 3.1 |
| Spawn markers | ASpawnPoint | Level-placed actors | Not replicated (§4). spawnPointId (kind 1 GUID), state machine of §7 | 3.1, §7 |
| Tuning | USpawnSettings\* (UDeveloperSettings) | Config | Project Settings → Game → Awaken Spawn | 3.13, 3.14 |
| Ambient groups | UDA\_SpawnWaveDefinition | Content | One per PopulationGroupTag: entries, budget, scaling | 3.8 |
| Garrisons | UDA\_ZoneGarrison | Content | One per zone: stages, regarrisonDays, canRegarrison, dungeonId | 3.4, 3.5 |
| Player curve | DT\_PlayerCountScaling\* | Content (DataTable) | Eight rows | 3.8 |
| Friendly NPCs | UDA\_FriendlyNPCRoster\* | Content, baked in the editor | One row per placed friendly NPC | 3.6 |
| Saved records | inside USpawnSubsystem | Server | Re-garrison timers, resident manifest, friendly respawn records, found places, spawned-friendly list, the Peaceful start flag. Saved under the key Spawn | §9, 3.11 |
| Lifecycle | IBPI\_SpawnLifecycle | Implemented by ABaseAICharacter (B12) | Pre-spawn, post-spawn, pre-despawn | §4 |

### 3.2 Five rules to keep in mind for every step

- **One door.** Every actor R14 creates goes through its creation queue, after the validation of requestSpawn (or the same checks inside the internal accept paths fillZone and requestGuards, problem 51); every actor it removes goes through despawnActor. Nothing else in the project creates world population (3.1).
- **Nothing before the world is restored.** No R14 handler creates or schedules anything until GameFlow.WorldRestored (problem 8).
- **Validate first, then change.** A request is checked completely before anything is reserved, recorded or created. A refusal returns a Spawn.FailReason tag and changes nothing (3.1, Doc02 §6).
- **No per-frame work.** Each schedule is one timer or one event; long schedules are absolute game days (Doc02 19.4). The creation queue and the two low-rate checks run only while they have work.
- **Records, not actors.** Zone, garrison and respawn state is data keyed by id; an actor is only the loaded view of it (Doc02 18.1, 3.11). Streaming never kills anything.

### 3.3 What R14 reads and sends

| R14 reads | How it arrives | What R14 does with it |
| --- | --- | --- |
| AI.Zone.Cleared (B12) | Server message, FS\_AIZoneMessage | Start the re-garrison timer (Step 11) |
| Combat.Death (R03) | Server message | Prune the manifest, free the spawn point (Steps 5, 10) |
| Time.DayPassed, Time.SkipAnnounced, Time.PhaseChanged (R12) | Messages, acted on only on the server | Timers, sleep counting, respawns, ambient phase (Steps 9, 11, 14) |
| Difficulty.Changed (B13) | Message | Later spawns use the new values; reset stuck spawn points (Step 15) |
| Progression.UnlockGranted (R06) | Message, acted on only on the server | Record a friendly NPC's found place (Step 14) |
| GameFlow.WorldRestored (B06) | Host message | Create the actors the restored records describe; Peaceful start; first garrisons (Step 17) |
| B02's guard request | IBPI\_AIPopulationService::requestGuards, through B12 | Guards (Step 12) |
| B12's friendly death report | IBPI\_AIPopulationService::recordNpcDeath | A respawn record (Step 14) |
| B12's reload request | IBPI\_AIPopulationService::recreateResidents | Reconcile a zone (Step 10) |

**R14 sends:** actors created through SpawnActorDeferred with B12's context; addPendingResidents and beginRegarrison to B12's zone subsystem; retirePlacedCopy to B12's NPC records; the server messages Spawn.ActorSpawned, Spawn.ActorDespawned and Spawn.BudgetExhausted; the IBPI\_AIPopulationService answers; its World snapshot.

## 4. The build

### Step 1 — Prerequisites, folders and the log category

**Goal.** Everything R14 calls exists, and the files R14 owns are laid out as Doc02 20.3 requires.

**Build.**

1. **Check the prerequisites** (problem 2). These must exist and compile, from the B12 guide: ABaseAICharacter with npcId, profile, isSpawnPending and initializeFromSpawn(FS\_NPCSpawnContext); UDA\_NPCProfile with factionTag and the activity flags; UAINPCLibrary::isFactionHostileToPlayers; UEnemyZoneSubsystem with addPendingResidents, beginRegarrison, isZoneClear; the message AI.Zone.Cleared; UNPCRecordSubsystem; IBPI\_AIPopulationService; UDA\_EnemyZoneList. B12's Step 1 has already added AIModule and NavigationSystem to TheAwaken.Build.cs: R14 adds no module.
2. **Additions R14 needs in other frameworks' files** (7.1), made before R14's Step 10 (Step 18 lists them file by file): in B12, UEnemyZoneSubsystem::getZoneState(zoneId) (problem 17), addPendingResidents with the map type for EnemyZone, Dungeon and Guard sources (problem 4), beginRegarrison returning the lost ids (problem 47); UNPCRecordSubsystem::retirePlacedCopy(npcId) (which also destroys a loaded placed copy), relocatedPlacedIds and findRecord(npcId) (problems 18, 49); the npcId lookup rule of problem 49; the signatures of IBPI\_AIPopulationService as Step 5 writes them, and UAIServices returning 0 guards with no seam (problem 3); ABaseAICharacter implementing IBPI\_SpawnLifecycle (Step 2); the optional spawnClass field on UDA\_NPCProfile (problem 39). In R01, UInventoryServices::unregisterSeam (problem 3). In B06, FGameFlowSafeSpot::findNearestSavePoint and the capsule overload of isUsable (problem 22).
3. **Folders.** Use the existing folder SpawnFramework (problem 1). Fill the empty files and create the rest beside them, including 04Delegates, which does not exist yet:

```
Public/SpawnFramework/
    00Enums/E_SpawnFramework.h             (exists, empty)
    01Structs/S_SpawnFramework.h           (exists, empty)
    02Tags/T_SpawnFramework.h              (exists, empty; .cpp under Private/SpawnFramework/02Tags, exists, empty)
    03Interfaces/BPI_SpawnLifecycle.h      (exists, empty)
    04Delegates/D_SpawnFramework.h         (new folder)
    SpawnLog.h  SpawnMessages.h  USpawnSettings.h
    SpawnSubsystem.h (exists)  SpawnPoint.h (exists)
    DA_SpawnWaveDefinition.h (exists)  DA_ZoneGarrison.h (exists)  DA_FriendlyNPCRoster.h  DA_SpawnPointIndex.h
Private/SpawnFramework/
    (a .cpp beside every header; SpawnSubsystem.cpp, SpawnPoint.cpp and the two DA_ files exist, empty)
    SpawnSubsystemZones.cpp  SpawnSubsystemFriendly.cpp  SpawnSubsystemAmbient.cpp  SpawnSubsystemSave.cpp
    SpawnCheatCommands.cpp  SpawnDebugDraw.cpp
    Tests/SpawnFrameworkTests.cpp
```

   USpawnSubsystem is split over several .cpp files by topic, the way UTimeSubsystem (TimeSubsystem.cpp, TimeSubsystemSleep.cpp) and UHarvestSubsystem already are.
4. **Log category** LogAwakenSpawn (Doc B22 3.6) in SpawnLog.h, defined in SpawnLog.cpp, with a SPAWN\_LOG macro that names Host, Client or Offline through InventoryLog::roleName, exactly like CarryLog.h.

**Code.**

```cpp
// Public/SpawnFramework/SpawnLog.h
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSpawn, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: SPAWN_LOG(Log, this, "text %d", value);
#define SPAWN_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenSpawn, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

**Done when.** The module compiles with the empty R14 files filled with headers only; the B12 additions of item 2 exist; grep finds no second module or Build.cs change for R14.

### Step 2 — Enums, structs, tags, the lifecycle interface and the message helper

**Goal.** Every type the later steps use exists in the category files.

**Build.**

1. Enums: the three of §5, with E\_SpawnPointKind extended by Resident (PROPOSED: Ambient, Guard, Resident; a Resident point is a garrison post with a zoneId and EnemyZone or Dungeon in its allowed sources); plus E\_SpawnDespawnReason (PROPOSED: Requested, SourceCleared, Streamed, DistanceTrim, CapTrim, Dev), E\_FillResult (PROPOSED: Filled, NothingYet, Refused; Step 10) and E\_SpawnRequestStage (internal, for the log: Validated, Queued, Created, Failed).
2. Structs: FS\_SpawnUnit (problem 11), FS\_SpawnWaveEntry, FS\_GarrisonEntry and FS\_GarrisonStage (problem 12), FS\_SpawnRequest, FS\_SpawnResult, FS\_PendingCreation (one queued actor: unit, transform, context, group, spawnPointId, notBeforeTime, isDev), FS\_GuardPlace (a guard position: transform, spawnPointId, guardPointIndex), FS\_RegarrisonTimer, FS\_NPCRespawnRecord, FS\_SpawnedResident (problem 14), FS\_SpawnedFriendly (problem 16: npcId, unit, targetTransform, actor), FS\_FriendlyNPCRosterRow (problem 19), FS\_SpawnPointIndexRow (problem 15: spawnPointId, zoneId, kind, allowedSourceTags, transform, guardPointIndex), FS\_PlayerCountScalingRow (problem 29), FS\_SpawnSaveRecord, and the message payloads FS\_SpawnActorMessage and FS\_SpawnBudgetMessage (problem 43).
3. Tags (UE\_DECLARE\_GAMEPLAY\_TAG\_EXTERN in T\_SpawnFramework.h, UE\_DEFINE\_GAMEPLAY\_TAG\_COMMENT in the .cpp). §5 says the tags are registered in DefaultGameplayTags.ini; the project declares its native tags in code (every other framework does), so they are declared here and nothing goes in the ini.

| Root | Leaves | Purpose |
| --- | --- | --- |
| Spawn.Source.\* | World, EnemyZone, Dungeon, Guard, FriendlyNPC | 3.2 |
| Spawn.FailReason.\* | LocationBlocked, NavMeshInvalid, PopulationBudgetExceeded, SpawnPointOnCooldown, NoEligibleSpawnPoint, InvalidActorClass, NotServerAuthoritative, NotAllowedOnDifficulty, GlobalCapReached (PROPOSED in §5), TalkLocked (P), AreaNotLoaded (P) | Doc02 §6 refusals |
| Spawn.PointState.\* | Idle, Reserved, Occupied, OnCooldown, Disabled | Mirror of E\_SpawnPointState, debug and log only (problem 37) |
| Spawn.Rule.\* (P leaves) | Authority, Difficulty, Budget, GlobalCap, SpawnPoint, CanSpawnAt, RegarrisonWait, CapTrim, DistanceTrim | Which rule decided (problem 37) |
| Messages (P) | Spawn.ActorSpawned, Spawn.ActorDespawned, Spawn.BudgetExhausted | §6 broadcasts, server only |
| Spawn.Group.\* (P root) | Only the root in code; one content leaf per ambient group (Wildlife.Deer, Wildlife.Wolf, ...) in DefaultGameplayTags.ini | 3.8 PopulationGroupTag |

4. **IBPI\_SpawnLifecycle** (problem 32). The context is B12's FS\_NPCSpawnContext.

```cpp
// 03Interfaces/BPI_SpawnLifecycle.h
UINTERFACE(BlueprintType)
class UBPI_SpawnLifecycle : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SpawnLifecycle{
    GENERATED_BODY()

public:
    // Server. Between SpawnActorDeferred and FinishSpawning: set profile, npcId, zoneId and guardPointIndex from the context
    // and set isSpawnPending (B12 Step 4: the id must be there before BeginPlay registers it).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPreSpawn(const FS_NPCSpawnContext& context, UDA_NPCProfile* profile);

    // Server. After FinishSpawning. ABaseAICharacter forwards it to initializeFromSpawn(context).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPostSpawn(const FS_NPCSpawnContext& context);

    // Server. Just before R14 destroys the actor. Streamed is not a death: the actor must not raise anything that says it died.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Spawn")
    void onPreDespawn(E_SpawnDespawnReason reason);
};
```

5. **The message helper** SpawnMessages.h: one template raise(worldContext, channel, payload) that returns when the world is null, tearing down or has no message subsystem (problem 41), identical to B12's AIMessages::raise.
6. **Delegates** (D\_SpawnFramework.h, native multicast): FD\_SpawnPointStateChanged(ASpawnPoint\*, E\_SpawnPointState).

**Code.**

```cpp
// 01Structs/S_SpawnFramework.h (selected)
// PROPOSED (guide, problem 11): what one spawned "type" is.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnUnit{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftClassPtr<ABaseAICharacter> actorClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UDA_NPCProfile> profile;

    bool isValid() const{
        return !actorClass.IsNull() && !profile.IsNull();
    }
};

// §5. sourceTagOverride and minDaysPassed as written; unit replaces ActorClass (problem 11).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnWaveEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FS_SpawnUnit unit;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 count = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float delaySeconds = 0.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Spawn.Source")) FGameplayTag sourceTagOverride;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 minDaysPassed = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GarrisonEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) FS_SpawnUnit unit;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 count = 1;            // at full strength, before EnemyCountMultiplier
    UPROPERTY(EditAnywhere, BlueprintReadOnly) bool excludeFromGuards = false;   // bosses (S2-F18)
};

// PROPOSED (guide, problem 12): a garrison composition from a day onward.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GarrisonStage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 minDaysPassed = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FS_GarrisonEntry> entries;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnRequest{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, meta = (Categories = "Spawn.Source")) FGameplayTag sourceTag;
    UPROPERTY(BlueprintReadWrite) TObjectPtr<const UDA_SpawnWaveDefinition> wave = nullptr;   // either a wave ...
    UPROPERTY(BlueprintReadWrite) FS_SpawnUnit unit;                                         // ... or one explicit unit
    UPROPERTY(BlueprintReadWrite) int32 count = 1;
    UPROPERTY(BlueprintReadWrite, meta = (Categories = "Spawn.Group")) FGameplayTag populationGroupTag;
    UPROPERTY(BlueprintReadWrite) bool hasTransform = false;
    UPROPERTY(BlueprintReadWrite) FTransform transform;          // optional: a fixed place (guards, friendly NPCs, dev)
    UPROPERTY(BlueprintReadWrite) FS_NPCSpawnContext contextData; // §5 ContextData: B12's context (problem 32)
    // PROPOSED (guide): dev commands only. Skips count scaling, budget and cap, and is never trimmed by distance or cap.
    // The difficulty check and canSpawnAt still run.
    UPROPERTY(BlueprintReadWrite) bool isDevRequest = false;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;        // empty = accepted
    UPROPERTY(BlueprintReadOnly) FGameplayTag ruleTag;           // Spawn.Rule.* that decided (problem 37)
    UPROPERTY(BlueprintReadOnly) int32 acceptedCount = 0;        // creation is spread over frames (3.14)
    UPROPERTY(BlueprintReadOnly) TArray<FGuid> assignedIds;      // the ids given at acceptance (problem 33)

    bool succeeded() const{
        return !failReason.IsValid();
    }
};

// §5 S_RegarrisonTimer. dayCleared and regarrisonDay are absolute day counts (Doc02 19.4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_RegarrisonTimer{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) int64 dayCleared = 0;
    UPROPERTY(SaveGame) int64 regarrisonDay = 0;
    UPROPERTY(SaveGame) bool waitingForPlayers = false;   // due, but a player is near: the wait timer retries
    UPROPERTY(SaveGame) bool failedPlacement = false;     // CanSpawnAt failed or nothing may garrison yet: retried on DayPassed (S5-F03)
};

// §5 S_NPCRespawnRecord. sleepsRemaining is a counter, never a timer (Doc R12 3.6).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_NPCRespawnRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FTransform foundTransform;
    UPROPERTY(SaveGame) int32 sleepsRemaining = 0;
    UPROPERTY(SaveGame) bool never = false;       // Survival (3.6)
};

// PROPOSED (guide, problem 14): one resident R14 created, enough to re-create it at its post.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SpawnedResident{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FGuid npcId;
    UPROPERTY(SaveGame) FName zoneId;
    UPROPERTY(SaveGame) FGameplayTag sourceTag;   // EnemyZone, Dungeon or Guard
    UPROPERTY(SaveGame) FS_SpawnUnit unit;
    UPROPERTY(SaveGame) FGuid spawnPointId;       // its post; for a ring guard the zone's nearest Guard point (problem 50)
    UPROPERTY(SaveGame) FTransform freeTransform; // the exact place of a ring guard or of a second resident on one post
    UPROPERTY(SaveGame) int32 guardPointIndex = INDEX_NONE;
    TWeakObjectPtr<ABaseAICharacter> actor;       // the loaded view; never saved
};
```

**Done when.** The module compiles; the Spawn.\* tags appear in the tag editor; no Spawn tag is declared twice.

### Step 3 — Settings, data assets, the roster and the data check

**Goal.** Every count, distance and day is data (§11). Garrisons, waves, the player curve and the friendly roster exist as assets.

**Build.**

1. **USpawnSettings** (UDeveloperSettings, Config = Game, DefaultConfig, static get(), the pattern of UCarrySettings). None of the numbers is chosen by the documents (3.14, §11): every default is a placeholder marked grey-box except where noted.

| Field | Default | Source |
| --- | --- | --- |
| maxCreationsPerFrame | 2 (grey-box) | 3.14 rate limit |
| globalCap | 40 (grey-box) | 3.14 |
| playerCountScaling | soft ref to DT\_PlayerCountScaling | 3.8 |
| minPlayerDistanceCm | 3000 (grey-box) | 3.13 "far enough from players" (ambient, garrison) |
| guardMinDistanceCm, guardMaxDistanceCm | 300, 1000 (grey-box) | 3.3 "a few metres ... not on top of them" |
| guardRingRadiusCm, guardRelaxedRadiusCm | 1000, 3000 (grey-box) | 3.3 fallback ring and relaxed ring (S5-F03) |
| regarrisonClearDistanceCm | 8000 (grey-box) | 3.5, A87: no player near |
| regarrisonWaitCheckSeconds | 10 (grey-box) | problem 27 |
| ambientDespawnRadiusCm | 15000 (grey-box) | 3.8 |
| ambientDistanceCheckSeconds | 10 (grey-box) | problem 31 |
| npcSlotSpacingCm | 150 (grey-box) | 3.13, S5-F22 |
| defaultAIClass | soft class (an ABaseAICharacter child) | problem 39 |
| waveDefinitions, zoneGarrisons | soft lists, or Asset Manager types SpawnWaveDefinition and ZoneGarrison | 3.8, 3.4 |
| friendlyRoster, spawnPointIndex | soft refs to UDA\_FriendlyNPCRoster and UDA\_SpawnPointIndex | problems 19, 15 |
| pendingCheckSeconds | 5 (grey-box) | the low-rate timer for due friendly NPCs and players near a waiting re-garrison (problems 16, 27) |
| residentRingRadiusCm | 150 (grey-box) | a second resident on one post (Step 10) |

2. **UDA\_SpawnWaveDefinition** (UPrimaryDataAsset, type SpawnWaveDefinition): populationGroupTag (PROPOSED root Spawn.Group.\*, content leaves in DefaultGameplayTags.ini), entries (FS\_SpawnWaveEntry), scalingMode (E\_PopulationScalingMode), maxAlive (the group budget, problem 29).
3. **UDA\_ZoneGarrison** (UPrimaryDataAsset, type ZoneGarrison): zoneId (FName, the B12 zone it fills), stages (FS\_GarrisonStage, ordered by minDaysPassed), regarrisonDays (int32, default 10: 3.5, "about 10 in-game days, tunable, per zone"), canRegarrison (main world, default true), dungeonId (FName, None = main world, problem 34). activeStage(daysPassed, dayShift) returns the last stage whose minDaysPassed − dayShift is at or below daysPassed, or the last stage when every stage qualifies (A93); nullptr when none qualifies yet (S5-F30).
4. **DT\_PlayerCountScaling**: rows of FS\_PlayerCountScalingRow (playerCount, multiplier): 1 → 1.0, 2 → 1.43, 3 → 1.86, 4 → 2.29, 5 → 2.71, 6 → 3.14, 7 → 3.57, 8 → 4.0 (3.8: anchors 1 = ×1 and 8 = ×4, straight line between; the values are data so the designer can replace them by hand). getPlayerCountMultiplier(players) reads the row; a count outside 1 to 8 clamps.
5. **UDA\_FriendlyNPCRoster** (problem 19): rows of FS\_FriendlyNPCRosterRow: npcId, unit, placedTransform, discoveryTag (Progression.Discovery.NPC.\*). **Awaken.Spawn.BuildNPCRoster** (editor only) fills npcId, unit (the placed actor's own class, a per-NPC BP\_NPC\_\<Name> child of R16's ANPC\_Base whose class defaults hold its dialogue tree and name, plus its profile) and placedTransform from every placed ABaseAICharacter whose profile's faction is friendly to the Player faction, and keeps the discoveryTag a designer already set for an npcId it finds again. Like B12's zone bake it must see unloaded actors: load every actor first with the World Partition editor helpers (**verify** the 5.8 helper, for example FWorldPartitionHelpers::ForEachActorWithLoading), or refuse while any cell is unloaded.
6. **The data check** (Doc02 19.8, §12), as IsDataValid on each asset plus Awaken.Spawn.Validate. It fails on:
   - a unit with no class or no profile, or a class that is not an ABaseAICharacter;
   - a garrison zoneId that is not in B12's UDA\_EnemyZoneList, or two garrisons for one zone;
   - a garrison whose stages are not ordered by minDaysPassed, or a stage with no entry;
   - a zone with a garrison but no Resident point whose zoneId names it (problem 15; checked against UDA\_SpawnPointIndex, item 7), or a zone with an Enemy checkpoint and no Guard point;
   - a dungeonId with no row in B02's DT\_DungeonDefinition;
   - a wave with maxAlive below 1, or two waves for one group;
   - DT\_PlayerCountScaling with a missing row between 1 and 8, or a multiplier below 1;
   - a roster npcId that is empty or duplicated, a row whose profile is hostile, or a discoveryTag used twice;
   - a hostile unit in a wave whose sourceTagOverride is FriendlyNPC.
7. **UDA\_SpawnPointIndex** (problem 15, PROPOSED): rows of FS\_SpawnPointIndexRow for every ASpawnPoint of the world (spawnPointId, zoneId, kind, allowedSourceTags, transform, guardPointIndex). Awaken.Spawn.BuildNPCRoster bakes it in the same pass as the roster and assigns each zone's guardPointIndex values in spawnPointId order. The data check reads it, and at runtime planResidents (Step 10) takes the posts of an unloaded zone from it.

**Code.**

```cpp
// Private/SpawnFramework/DA_ZoneGarrison.cpp
const FS_GarrisonStage* UDA_ZoneGarrison::activeStage(int64 daysPassed, int32 dayShift) const{
    const FS_GarrisonStage* active = nullptr;
    for(const FS_GarrisonStage& stage : stages){   // ordered by minDaysPassed (data check)
        const int64 firstDay = FMath::Max<int64>(0, static_cast<int64>(stage.minDaysPassed) - dayShift);
        if(firstDay <= daysPassed){
            active = &stage;   // the last qualifying stage wins; beyond the last stage it keeps applying (A93)
        }
    }
    return active;   // null: nothing may garrison yet (S5-F30)
}
```

**Done when.** The settings page shows every field; one garrison for the test zone, one wave for a wildlife group, the player table and a baked roster exist; Awaken.Spawn.Validate passes on them and fails with one line per defect of item 6.

### Step 4 — ASpawnPoint

**Goal.** Designers mark where population may appear. A point registers with the subsystem when its area streams in and unregisters when it streams out, and it has the state machine of §7 with no Tick.

**Build.**

1. **Fields** (all EditInstanceOnly unless noted): spawnPointId (FGuid, kind 1, editor-assigned: PostDuplicate gives a copy a new id unless it is duplicated for PIE, OnConstruction fills an empty one in an editor world only, the B12 guide's rule), populationGroupTag, allowedSourceTags (FGameplayTagContainer), cooldownSeconds, kind (E\_SpawnPointKind: Ambient, Guard or Resident), zoneId (FName, PROPOSED: the zone whose residents or guards it serves, None for ambient), guardPointIndex (int32, PROPOSED: its index among the zone's Guard points, written by the bake so it is stable), keepOutRadiusCm (default 200 for Ambient and Resident, 400 for Guard, grey-box). A billboard and an arrow component for the editor; no collision.
2. **State** (§7): state (E\_SpawnPointState), tiedActor (weak), cooldownTimer. Transitions, all through one function setState so the log and the debug mirror tag stay right: Idle → Reserved (a request picks it) → Occupied (the actor exists) → OnCooldown when the tied actor dies or is despawned, or Idle when cooldownSeconds is 0 → Idle when the cooldown timer elapses. Disabled through disable() (the dev command) and back through resetSpawner (Step 15). A Reserved point whose creation failed returns to Idle. Resident posts use the state machine only for their first resident (problem 51).
3. **Registration** (§2, problem 57). BeginPlay on every machine: UBuildingSubsystem::registerKeepOut(this), so a client's placement preview sees it too; on the server only, also USpawnSubsystem::get(this)->registerSpawnPoint(this). EndPlay mirrors both: unregisterKeepOut(this) everywhere, unregisterSpawnPoint(this, reason) on the server. The reason matters: RemovedFromWorld means the area streamed out (Step 10).
4. **Keep-out** (problem 24): IBPI\_BuildKeepOut::isBoxKeptOut\_Implementation returns true when the box touches a vertical cylinder of keepOutRadiusCm around the point.
5. **Spawn points do not replicate** (§8): bReplicates false (*engine name*). On a client they exist as level actors with no logic except the keep-out query.

**Code.**

```cpp
// Private/SpawnFramework/SpawnPoint.cpp (selected)
void ASpawnPoint::setState(E_SpawnPointState newState){
    if(state == newState){
        return;
    }
    const E_SpawnPointState previous = state;
    state = newState;
    if(newState == E_SpawnPointState::OnCooldown){
        GetWorldTimerManager().SetTimer(cooldownTimer, this, &ASpawnPoint::onCooldownElapsed, FMath::Max(0.01f, cooldownSeconds), false);
    }
    onStateChanged.Broadcast(this, newState);   // the subsystem tops up ambient groups when a point becomes Idle (Step 9)
    SPAWN_LOG(Log, this, "spawn point %s: %d -> %d", *spawnPointId.ToString(), static_cast<int32>(previous), static_cast<int32>(newState));
}

void ASpawnPoint::onTiedActorGone(AActor* actor){
    if(tiedActor.Get() != actor){
        return;   // a late EndPlay of an old body must not touch a point that a new actor already holds (problem 56)
    }
    tiedActor.Reset();
    setState(cooldownSeconds > 0.0f ? E_SpawnPointState::OnCooldown : E_SpawnPointState::Idle);
}
```

**Done when.** Placing a point in TestMap logs its registration on the host; a building ghost on its footprint is red on the client's preview and refused by the host; reserving it, creating an actor, killing the actor and waiting the cooldown walks it through Reserved, Occupied, OnCooldown and Idle with one line each; clients run none of it.

### Step 5 — USpawnSubsystem: the registry, the bookkeeping and the population seam

**Goal.** One server-only subsystem owns every spawned actor, knows which source asked for it, and answers B12's population seam.

**Build.**

1. **Creation.** USpawnSubsystem derives from the project's UAwakenServerWorldSubsystem (GameFrameworkClassTable), whose ShouldCreateSubsystem (*engine name*) already returns false on a client, so clients have none (§2, §8). Every public mutating function still checks authority and returns Spawn.FailReason.NotServerAuthoritative when called where it should not be.
2. **Registry.** registeredPoints (TMap\<FGuid, TWeakObjectPtr\<ASpawnPoint>>), activeBySource (TMap\<FGameplayTag, TSet\<TWeakObjectPtr\<AActor>>>), activeByGroup (group → set, for budgets), sourceOfActor and pointOfActor (actor → source tag, actor → spawn point id). Each created actor binds OnEndPlay (*engine name*: AActor::OnEndPlay, a sparse dynamic delegate (AActor\*, EEndPlayReason::Type); the handler is a UFUNCTION) so every way it leaves (B08's corpse swap, despawn, streaming) updates the books in one place. The handler ignores EEndPlayReason::LevelTransition, EndPlayInEditor and Quit (problem 53).
3. **Server listeners** in OnWorldBeginPlay (*engine name*): AI.Zone.Cleared, Combat.Death, Time.DayPassed, Time.SkipAnnounced, Time.PhaseChanged, Difficulty.Changed, Progression.UnlockGranted, Session.PlayerJoined, Session.PlayerLeft, GameFlow.WorldRestored. **The world-ready gate** (problem 8): until GameFlow.WorldRestored has been handled (worldReady, not saved), every Time handler, registerSpawnPoint's creation and recreateResidents only log at Verbose and return. At WorldRestored, lastHandledDay = UTimeSubsystem::getDaysPassed(), then worldReady = true, then Step 17's creations run. After that the day handler acts only when newDayCount > lastHandledDay.
4. **Combat.Death** (problems 5, 56): if the victim is in the books, it is removed from activeBySource, activeByGroup and pointOfActor at once, its point gets onTiedActorGone(victim) (OnCooldown), and if it is a manifest resident, the manifest entry is removed. A body that lives on until B08's corpse swap no longer counts anywhere. R14 never touches B12's zone record here and never writes a respawn record here (B12 calls recordNpcDeath).
5. **The population seam** (problem 3). USpawnSubsystem implements IBPI\_AIPopulationService and registers itself in R01's seam registry in OnWorldBeginPlay, which replaces B12's UStubAIPopulationService. The registry lives on the game instance and would keep a torn-down world alive, so Deinitialize calls the new UInventoryServices::unregisterSeam(interfaceClass, this) (PROPOSED R01 edit: removes the entry only when it is this object). With no seam, B12's UAIServices answers 0 guards. The signatures, which the B12 header must match (7.1):

```cpp
// Doc B12's 03Interfaces/BPI_AIPopulationService.h — the signatures this guide fixes (PROPOSED)
class THEAWAKEN_API IBPI_AIPopulationService{
    GENERATED_BODY()

public:
    // B02 -> B12 UAIServices -> here. Returns how many guards were accepted (0 is valid, S2-F25). Step 12.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    int32 requestGuards(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation);

    // B12 after its AI.Zones restore: make the loaded view of these residents (id -> guard point index). Step 10.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void recreateResidents(FName zoneId, const TMap<FGuid, int32>& residents);

    // B12 when a friendly NPC dies to an enemy or the environment. Step 14.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void recordNpcDeath(FGuid npcId);
};
```

6. **Messages** (problem 43), server only, through the helper: Spawn.ActorSpawned and Spawn.ActorDespawned with FS\_SpawnActorMessage (actor, sourceTag, populationGroupTag, npcId, reason), Spawn.BudgetExhausted with FS\_SpawnBudgetMessage (populationGroupTag, alive, budget).
7. **Queries**: getActivePopulationCount(group) (§4), countForSource(source), findSpawnPoint(id), the loaded state of a zone (isZoneLoaded(zoneId): at least one registered point names it).

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystem.cpp (selected)
// USpawnSubsystem : public UAwakenServerWorldSubsystem — the base already refuses clients (ShouldCreateSubsystem).
void USpawnSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    if(UInventoryServices* registry = UInventoryServices::get(&inWorld)){
        registry->registerSeam(UBPI_AIPopulationService::StaticClass(), this);   // replaces B12's TEMPORARY stand-in
    }
    bindServerListeners();
    if(UGameInstance* gameInstance = inWorld.GetGameInstance()){
        if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
            save->registerParticipant(this);   // Step 17, the UHarvestSubsystem pattern
        }
    }
}

void USpawnSubsystem::Deinitialize(){
    unbindServerListeners();
    if(UWorld* world = GetWorld()){
        if(UInventoryServices* registry = UInventoryServices::get(world)){
            registry->unregisterSeam(UBPI_AIPopulationService::StaticClass(), this);   // R01 edit: never leave the world in the registry
        }
        if(UGameInstance* gameInstance = world->GetGameInstance()){
            if(USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>()){
                save->unregisterParticipant(this);
            }
        }
    }
    Super::Deinitialize();
}

void USpawnSubsystem::trackActor(AActor* actor, const FGameplayTag& sourceTag, const FGameplayTag& groupTag, ASpawnPoint* point){
    activeBySource.FindOrAdd(sourceTag).Add(actor);
    if(groupTag.IsValid()){
        activeByGroup.FindOrAdd(groupTag).Add(actor);
    }
    sourceOfActor.Add(actor, sourceTag);
    if(point != nullptr){
        pointOfActor.Add(actor, point->spawnPointId);
        point->tieActor(actor);   // Reserved -> Occupied
    }
    actor->OnEndPlay.AddDynamic(this, &USpawnSubsystem::onTrackedActorEndPlay);   // every way out lands here
}

// UFUNCTION() in the header: the OnEndPlay signature (AActor*, EEndPlayReason::Type).
void USpawnSubsystem::onTrackedActorEndPlay(AActor* actor, EEndPlayReason::Type reason){
    if(reason == EEndPlayReason::LevelTransition || reason == EEndPlayReason::EndPlayInEditor || reason == EEndPlayReason::Quit){
        return;   // teardown: no cooldown, no message, no manifest change (problem 53)
    }
    untrackActor(actor);   // removes it from every set; its point gets onTiedActorGone(actor)
}
```

**Done when.** On a listen server the host has the subsystem and the client does not; B12's population stand-in no longer logs, because R14 answers; a tracked actor that is destroyed by any path leaves every set exactly once.

### Step 6 — CanSpawnAt and safe places

**Goal.** One check every spawn passes before an actor is created (3.13), and the safe-place ladder for friendly NPCs, reused from the project.

**Build.**

1. **isAreaLoaded(location)** (problem 25): UWorldPartitionSubsystem::IsStreamingCompleted(EWorldPartitionRuntimeCellState::Activated, {one FWorldPartitionStreamingQuerySource at the location with a small radius}, false) (*engine name*, **verify** the query source fields in 5.8). A world without World Partition (a test map) counts as loaded.
2. **canSpawnAt(location, capsuleHalfHeight, capsuleRadius, minPlayerDistanceCm, failReason)**, a server query (§4). In order, the first failure wins (Doc02 §6):
   1. Loaded: isAreaLoaded → otherwise Spawn.FailReason.AreaNotLoaded (PROPOSED). Callers treat this as "wait", never as a placement failure.
   2. Grounded and clear: FGameFlowSafeSpot::isUsable with the AI capsule (the capsule overload of problem 22; the existing function uses the player's fixed capsule from UAwakenGameFlowSettings) → no ground gives NavMeshInvalid, an overlap (building pieces included) gives LocationBlocked.
   3. Navigation: UNavigationSystemV1::ProjectPointToNavigation (*engine name*, **verify** in NavigationSystem.h) within a small extent finds the nav mesh → otherwise NavMeshInvalid.
   4. Distance from players: every player pawn is at least minPlayerDistanceCm away (inclusive, Doc02 19.9) → otherwise LocationBlocked. Guards pass their own minimum (Step 12); friendly NPCs pass 0.
3. **isFoundPlaceUsable(location)** (3.13, A97): isUsable (capsule overload), not in water (UWaterRegistrySubsystem::isLocationInWater), not over lava (isOverLava: false until the project has a lava source, problem 22).
4. **resolveFriendlyPlace(foundTransform, slotIndex, outTransform, failReason)** (3.13, S5-F22). R14 does not call FGameFlowSafeSpot::resolve (problem 22):
   1. If the found place's area is not loaded, fail with AreaNotLoaded: the caller keeps its record due.
   2. If isFoundPlaceUsable(found) and canSpawnAt pass, use it.
   3. Otherwise the anchor is FGameFlowSafeSpot::findNearestSavePoint(world, found, anchor) (PROPOSED B06 addition, which reads every Save Point from the building records, loaded or not), or UCheckpointSubsystem::getGameStartTransform() when the world has no Save Point (R13 3.11). If the anchor's area is not loaded, fail with AreaNotLoaded.
   4. Walk the slot ring around the anchor at npcSlotSpacingCm (problem 23): slot n is on ring ⌊n / 8⌋ + 1 at angle 45° × (n mod 8), so no slot stands on the Save Point itself. The first slot that passes isFoundPlaceUsable and canSpawnAt and is not claimed this rollover wins.

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystem.cpp — the one placement check
bool USpawnSubsystem::canSpawnAt(const FVector& location, float halfHeight, float radius, float minPlayerDistanceCm, FGameplayTag& failReason) const{
    const UWorld* world = GetWorld();
    if(!isAreaLoaded(location)){
        failReason = T_Spawn_FailReason_AreaNotLoaded.GetTag();   // wait, not fail (problem 25)
        return false;
    }
    FVector grounded;
    if(!FGameFlowSafeSpot::isUsable(world, location, halfHeight, radius, grounded)){   // B06 capsule overload (problem 22)
        failReason = hasGroundAt(location) ? T_Spawn_FailReason_LocationBlocked.GetTag() : T_Spawn_FailReason_NavMeshInvalid.GetTag();
        return false;
    }
    const UNavigationSystemV1* navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(world);
    FNavLocation projected;
    if(navigation == nullptr || !navigation->ProjectPointToNavigation(grounded, projected, FVector(radius, radius, halfHeight))){
        failReason = T_Spawn_FailReason_NavMeshInvalid.GetTag();
        return false;
    }
    const float minSquared = FMath::Square(minPlayerDistanceCm);
    for(const APlayerState* player : world->GetGameState()->PlayerArray){
        const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
        if(pawn != nullptr && FVector::DistSquared(pawn->GetActorLocation(), grounded) < minSquared){
            failReason = T_Spawn_FailReason_LocationBlocked.GetTag();   // exactly at the distance is allowed (Doc02 19.9)
            return false;
        }
    }
    return true;
}
```

**Done when.** canSpawnAt refuses a spot inside a wall (LocationBlocked), in an unloaded cell (AreaNotLoaded), over a hole in the ground (NavMeshInvalid), and 10 cm closer to a player than the minimum (LocationBlocked), and allows one exactly at the minimum. A found place over a river resolves to a slot on the ring around the nearest Save Point, never in the river; three NPCs that share it take three different slots; with the Save Point's area unloaded the result is AreaNotLoaded, never the game start.

### Step 7 — requestSpawn: validation, ids, the creation queue and the lifecycle

**Goal.** The only way to create population (3.1). It validates completely, then reserves and queues; actors are created over several frames.

**Build.**

1. **Validation order** (3.1, S5-F04). Each failure returns FS\_SpawnResult with the reason and the rule tag, and nothing has changed:
   1. Authority → NotServerAuthoritative (Spawn.Rule.Authority).
   2. The units resolve to an ABaseAICharacter class and a profile → InvalidActorClass.
   3. Difficulty (3.7): a hostile unit (problem 9) while the profile's enemiesExist is false → NotAllowedOnDifficulty (Spawn.Rule.Difficulty).
   4. Budget and cap, **ambient requests only** (Spawn.Source.World without isDevRequest): the group's alive count plus the request must fit the scaled budget (Step 8) → PopulationBudgetExceeded; the ambient total must fit the scaled cap → GlobalCapReached. EnemyZone, Guard and FriendlyNPC skip both (S5-F04, A93); Dungeon skips both too (PROPOSED, problem 46).
   5. A place for each actor: a fixed transform (request.hasTransform), or a spawn point that is registered, Idle, allows the source tag, matches the group (ambient) or the zone (residents, guards) and is not cooling down → NoEligibleSpawnPoint / SpawnPointOnCooldown.
   6. canSpawnAt for each place (Step 6) → its reason. Places in an unloaded zone are not checked here: see Step 10 (problem 26).
2. **Acceptance.** Only after every check: reserve the points, assign a new GUID per actor (kind 2, problem 33) unless the context already carries one (a friendly NPC keeps its npcId), fill the contexts (sourceTag, zoneId, dutyTag, healthMultiplier per problem 42: the active UDifficultyProfile's enemyHealthMultiplier for a hostile unit, 1.0 otherwise, npcId, guardPointIndex), and push one FS\_PendingCreation per actor on the creation queue. Return acceptedCount and assignedIds.
2a. **Internal accept paths** (problem 51). fillZone (Step 10) and requestGuards (Step 12) do not call requestSpawn: they run items 1.1 to 1.3 themselves, plan their own posts, scale counts once, write the manifest and B12's pending set, and push their entries on the same creation queue.
3. **The creation queue** (3.14). While the queue is not empty, a timer re-armed with SetTimerForNextTick (*engine name*) runs once per frame; it is not re-armed when the queue is empty. Each run creates at most maxCreationsPerFrame entries whose notBeforeTime has passed (a wave entry's delaySeconds sets it). For each: re-check canSpawnAt (a failure returns the point to Idle and hands the entry back to its owner's retry rule, Steps 10 to 14; AreaNotLoaded leaves a resident or friendly entry waiting for its area), SpawnActorDeferred (*engine name*) of the unit class at the place, IBPI\_SpawnLifecycle::Execute\_onPreSpawn(actor, context, profile), FinishSpawning (*engine name*), Execute\_onPostSpawn, trackActor, raise Spawn.ActorSpawned, log. The actor is checked with IsValid after FinishSpawning and after onPostSpawn: the collision handling or B12's initializeFromProfile may have destroyed it (problem 55), which is a failed creation.
4. **Waves** (§5): a request with a wave expands to its entries; an entry with delaySeconds > 0 is queued with that delay; minDaysPassed (less lateGameSpawnDayShift for a hostile unit) skips an entry that is not yet allowed; sourceTagOverride replaces the request's source for that entry.
5. **Count scaling** (3.7): EnemyCountMultiplier scales the count of every hostile World request and every wave, rounded to the nearest whole number with at least 1 (PROPOSED rounding); never a Guard, FriendlyNPC or dev request. Zone and dungeon garrisons are scaled once, inside planResidents (Step 10), not here.

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystem.cpp (selected)
void USpawnSubsystem::processCreationQueue(){
    UWorld* world = GetWorld();
    const double now = world->GetTimeSeconds();
    int32 created = 0;
    for(int32 index = 0; index < creationQueue.Num() && created < USpawnSettings::get()->maxCreationsPerFrame;){
        if(creationQueue[index].notBeforeTime > now){
            index++;   // a delayed wave entry
            continue;
        }
        FS_PendingCreation pending = creationQueue[index];
        creationQueue.RemoveAt(index);
        FGameplayTag failReason;
        if(!canSpawnAt(pending.transform.GetLocation(), pending.halfHeight, pending.radius, pending.minPlayerDistanceCm, failReason)){
            handleCreationFailed(pending, failReason);   // AreaNotLoaded: the owner keeps it waiting
            continue;
        }
        UClass* actorClass = pending.unit.actorClass.LoadSynchronous();   // preloaded with the wave or garrison bundle in practice
        UDA_NPCProfile* profile = pending.unit.profile.LoadSynchronous();
        ABaseAICharacter* actor = world->SpawnActorDeferred<ABaseAICharacter>(actorClass, pending.transform, nullptr, nullptr,
            ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
        if(actor == nullptr){
            handleCreationFailed(pending, T_Spawn_FailReason_LocationBlocked);
            continue;
        }
        IBPI_SpawnLifecycle::Execute_onPreSpawn(actor, pending.context, profile);   // profile, ids, isSpawnPending (B12 Step 4)
        actor->FinishSpawning(pending.transform);
        if(!IsValid(actor)){
            handleCreationFailed(pending, T_Spawn_FailReason_LocationBlocked.GetTag());   // destroyed by the collision handling (problem 55)
            continue;
        }
        IBPI_SpawnLifecycle::Execute_onPostSpawn(actor, pending.context);         // B12 initializeFromSpawn
        if(!IsValid(actor)){
            handleCreationFailed(pending, T_Spawn_FailReason_NotAllowedOnDifficulty.GetTag());   // B12 removed it (Peaceful, a retired copy)
            continue;
        }
        trackActor(actor, pending.context.sourceTag, pending.groupTag, findSpawnPoint(pending.spawnPointId));
        afterCreated(pending, actor);   // links a manifest resident or a friendly entry to its actor (Steps 10, 14)
        created++;
    }
    if(creationQueue.Num() > 0){
        world->GetTimerManager().SetTimerForNextTick(this, &USpawnSubsystem::processCreationQueue);
    }
}
```

**verify** the SpawnActorDeferred overload and ESpawnActorCollisionHandlingMethod in the 5.8 World.h.

**Done when.** A request on Peaceful for a hostile unit is refused with NotAllowedOnDifficulty and nothing is reserved; a request for 10 actors with maxCreationsPerFrame 2 creates them over five frames; every created actor runs B12's initializeFromSpawn once and has the multiplied health when hostile.

### Step 8 — Budgets, player-count scaling and the global cap

**Goal.** Ambient population stays within a per-group budget and a global cap, both scaled by the player count (3.8, 3.14).

**Build.**

1. **Player count**: the number of PlayerStates in the GameState's PlayerArray (PROPOSED: every connected player counts). getPlayerCountMultiplier() reads DT\_PlayerCountScaling (Step 3). It is cached and recomputed on Session.PlayerJoined and Session.PlayerLeft, which the session framework raises on the host (problem 54), and at GameFlow.WorldRestored. A recompute that lowers the cap runs the trim of item 5. Awaken.Spawn.Players overrides it for tests.
2. **Scaled budget** of a group: maxAlive × multiplier for PerPlayerCount, maxAlive for Fixed, rounded down, at least 1.
3. **Scaled cap**: globalCap × multiplier (S5-F25). Only ambient actors count against it (3.14, problem 28): residents, guards and friendly NPCs are never counted and never trimmed, so a garrison may stand above the cap (A93).
4. **Refusal**: an ambient request that does not fit is refused (Step 7 item 1.4). When a group is full, raise Spawn.BudgetExhausted once until it has room again.
5. **Trimming** (problem 28): when the scaled cap falls below the ambient total (a player left), despawn the ambient actors farthest from every player (reason CapTrim, rule Spawn.Rule.CapTrim) until the total fits.

**Done when.** With one player a group of maxAlive 5 holds 5; with four players (×2.29) it holds 11; residents spawned above the cap stay; a player leaving trims the farthest wildlife and nothing else.

### Step 9 — Ambient population

**Goal.** Wildlife fills its groups from spawn points, honours day and night, scales with players and days, and is the only population removed by distance (3.8).

**Build.**

1. **Top-up** (problem 30): fillGroup(group) requests Spawn.Source.World actors from the group's wave until the scaled budget is reached or no eligible point is left. Only phase-active ambient actors count against the budget (problem 48): a night creature that B12 hides by day does not stop the day creatures from spawning. It runs when a point of the group becomes Idle (the point's delegate), when an ambient actor of the group leaves the books, on Time.PhaseChanged (which covers the one PhaseChanged after a skip, 3.15), and at GameFlow.WorldRestored. Each run makes one request per free slot; a refusal ends that run.
2. **Choosing the entry.** Entries are weighted by count. An entry is skipped when its minDaysPassed (less lateGameSpawnDayShift for a hostile unit) is above getDaysPassed(), when it is hostile and enemiesExist is false, and when its profile is not active in the current phase (activeAtDay / activeAtNight, Dawn and Day counting as day, the B12 guide's Step 19 split). Spawn only gates new spawns by phase; hiding a creature that is already out belongs to B12 (3.8 PROPOSED, R14 §11 RESOLVED).
3. **Distance despawn** (problem 31): one timer every ambientDistanceCheckSeconds, running only while ambient actors or R14 friendly NPCs exist, despawns (reason DistanceTrim) every Spawn.Source.World actor farther than ambientDespawnRadiusCm from every player, except dev-spawned ones, and writes one Log line per run that removed something. The same run handles R14 friendly NPCs whose spot is no longer loaded (Step 14 item 5). Residents, guards and friendly NPCs are never removed by distance (3.8).
4. **Streaming**: when an ambient point unregisters with RemovedFromWorld, its tied ambient actor is despawned (reason Streamed); the group refills when points come back.

**Done when.** A wolf group fills to its budget at night only when its profile is night-active; walking far away removes the wolves; coming back refills them; a skip from evening to morning ends with the day group filled from the one PhaseChanged.

### Step 10 — Enemy zone residents: the manifest, streaming and the first garrison

**Goal.** Every resident R14 creates can be re-created at its post, appears and disappears with its area, and never dies by streaming (3.11). Zones that start empty fill when their first stage allows (S5-F30).

**Build.**

1. **The manifest** (problem 14): TMap\<FGuid, FS\_SpawnedResident> of every living resident R14 created (garrison, re-garrison, guards, dungeon). Placed residents are B12's level actors and are not in it. An entry is added at acceptance, linked to its actor at creation, and removed on Combat.Death of that actor (Step 5 item 4).
2. **fillZone(zoneId, sourceTag, isRegarrison)** → E\_FillResult — shared by the first garrison, the re-garrison and the dungeon refill (problem 51: an internal accept path):
   1. The unit and difficulty checks of Step 7 items 1.1 to 1.3; a hostile unit while enemiesExist is false → Refused.
   2. The garrison asset and its active stage for getDaysPassed() and lateGameSpawnDayShift (Step 3). No stage → NothingYet (not a success: the caller keeps its timer, Step 11).
   3. Counts: each entry's count × enemyCountMultiplier, rounded as Step 7 item 5 says. This is the only place a garrison count is scaled.
   4. Posts, from UDA\_SpawnPointIndex (problem 15, so an unloaded zone has posts too): the zone's Resident points, in spawnPointId order, one resident per point, cycling when there are more residents than points (PROPOSED: the second and later residents of a post stand on a ring of residentRingRadiusCm around it, in freeTransform; only the first ties to the point's state machine). Every resident gets its spawnPointId.
   5. Loaded or not (problem 26): canSpawnAt runs only on the posts whose point is registered; any failure there aborts with Refused and changes nothing (the caller keeps its retry rule). Residents of unregistered posts are record-only.
   6. For a re-garrison only (isRegarrison), now that the fill is valid: UEnemyZoneSubsystem::beginRegarrison(zoneId) (B12 empties its dead and lost sets, S5-F09). It returns the lost ids it removed from the resident set (problem 47): R14 despawns those it created (reason SourceCleared) and drops them from the manifest.
   7. Accept: assign the ids, add the manifest entries, call UEnemyZoneSubsystem::addPendingResidents(zoneId, ids → INDEX\_NONE) so B12's zone is occupied before any actor exists (S5-F05), and queue the creations of the residents whose post is registered (Step 7). The others are created when their point registers (item 3). Return Filled.
3. **Streaming** (problem 15). registerSpawnPoint (after worldReady; before it, Step 17 does this work): when a point with a zoneId registers, every manifest resident tied to it that has no actor is queued for creation (canSpawnAt is checked by the queue; a failure retries the next time the point registers or at the next Time.DayPassed). unregisterSpawnPoint with RemovedFromWorld: every resident tied to it that has an actor is despawned with reason Streamed. onPreDespawn tells B12 it is not a death, so the zone record is unchanged (3.11: "streaming never kills anything").
4. **recreateResidents(zoneId, residents)** — B12 calls it at the end of its AI.Zones restore (row 5), before R14's own restore (row 5b), so R14's manifest is not restored yet. Before worldReady it only logs at Verbose (problem 8); Step 17 item 4.3 does the work at GameFlow.WorldRestored. After worldReady it reconciles the zone: for each id in the map that is in R14's manifest and has no actor, queue a creation if its point is registered; an unknown id logs a Warning. R14 re-creates its residents on stream-in through its spawn points (item 3), never through this call.
5. **The first garrison** (problem 17). At GameFlow.WorldRestored and on each Time.DayPassed, every zone that has a garrison asset and is E\_ZoneState::Unoccupied in B12 (getZoneState) is filled with fillZone(zoneId, its source, false). NothingYet is tried again on the next day. A dungeon is included: respawnsEnemies only decides whether a cleared dungeon refills (Step 13). On Peaceful nothing is filled: every garrison unit is hostile.
6. **Ids**: kind 2, given at acceptance (problem 33). B12 links the actor to its record through the context's npcId when the actor initializes.

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystemZones.cpp (selected)
E_FillResult USpawnSubsystem::fillZone(FName zoneId, const FGameplayTag& sourceTag, bool isRegarrison){
    const UDA_ZoneGarrison* garrison = findGarrison(zoneId);
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    if(garrison == nullptr || difficulty == nullptr || !difficulty->enemiesExist){
        return E_FillResult::Refused;
    }
    const FS_GarrisonStage* stage = garrison->activeStage(getDaysPassed(), difficulty->lateGameSpawnDayShift);
    if(stage == nullptr){
        return E_FillResult::NothingYet;   // the caller keeps its timer (S5-F30)
    }
    TArray<FS_SpawnedResident> residents = planResidents(zoneId, sourceTag, *stage, difficulty->enemyCountMultiplier);   // posts from the index
    for(const FS_SpawnedResident& resident : residents){
        FGameplayTag failReason;
        if(isPointRegistered(resident.spawnPointId)
            && !canSpawnAt(postLocationOf(resident), defaultHalfHeight, defaultRadius, USpawnSettings::get()->minPlayerDistanceCm, failReason)){
            return E_FillResult::Refused;   // nothing changed; the caller keeps the zone cleared and retries (S5-F03)
        }
    }
    if(isRegarrison){
        for(const FGuid& lostId : UEnemyZoneSubsystem::get(this)->beginRegarrison(zoneId)){   // B12 empties dead and lost (S5-F09)
            despawnManifestResident(lostId, E_SpawnDespawnReason::SourceCleared);           // problem 47
        }
    }
    TMap<FGuid, int32> pending;
    for(FS_SpawnedResident& resident : residents){
        resident.npcId = FGuid::NewGuid();   // kind 2, at acceptance (S5-F09)
        pending.Add(resident.npcId, INDEX_NONE);
        manifest.Add(resident.npcId, resident);
    }
    UEnemyZoneSubsystem::get(this)->addPendingResidents(zoneId, pending);   // the zone is occupied before any actor exists (S5-F05)
    queueManifestCreations(zoneId);   // only residents whose point is registered; the rest at stream-in
    SPAWN_LOG(Log, this, "zone %s filled: %d residents", *zoneId.ToString(), residents.Num());
    return E_FillResult::Filled;
}
```

**Done when.** A zone whose first stage starts on day 3 stays Unoccupied until the DayPassed of day 3, then fills; walking away despawns its R14 residents and B12's record still lists them as living; walking back re-creates them at their posts; killing one removes it from the manifest and from the zone record (B12) once.

### Step 11 — Re-garrison timers

**Goal.** A cleared base fills again after its day count, and a dungeon only when its flag allows (3.5). The timer is an absolute day (Doc02 19.4).

**Build.**

1. **startRegarrison(zoneId)** (§4), on AI.Zone.Cleared (FS\_AIZoneMessage). If a timer for the zone already exists, do nothing (S5-F08: guards never start, restart or reset a timer; "starting a timer when one already runs is ignored"). If the zone may not re-garrison (main world: canRegarrison false; dungeon: the row's respawnsEnemies false, Step 13), do nothing: a cleared dungeon stays cleared. Otherwise add FS\_RegarrisonTimer {zoneId, dayCleared = getDaysPassed(), regarrisonDay = dayCleared + regarrisonDays}. A difficulty change never touches a running timer (A53).
2. **The day check** (S5-F08), on Time.DayPassed (server, a new day only): every timer whose regarrisonDay is at or below the new day count is due. Nothing is advanced or decremented. Days pass whether or not anyone sleeps (every 05:00 is a new day); a sleep skip's rollover raises the same message, so timers due during a skip fire then (3.15).
3. **Running a due timer**: if any player is within regarrisonClearDistanceCm of the zone (A87: "a re-garrison waits until no player is near"; problem 44: never for guards), set waitingForPlayers and start the wait timer (problem 27). Otherwise fillZone(zoneId, EnemyZone or Dungeon source, true), which calls beginRegarrison itself only after the fill is valid (Step 10 item 2.6, "validate first"). Filled removes the timer. Refused (CanSpawnAt) or NothingYet keeps the timer with failedPlacement set, keeps the zone cleared and starts no new timer; it is retried on each Time.DayPassed and once when the last nearby player leaves (S5-F03).
4. **The wait timer** runs every regarrisonWaitCheckSeconds (pendingCheckSeconds) only while some timer has waitingForPlayers, and runs item 3 for each such zone that now has no player near. A failedPlacement zone is not retried by this timer, except once when its waitingForPlayers turns false.
5. **Guards as last residents** (S2-F19): when guards were the last residents and their deaths clear the zone again, AI.Zone.Cleared arrives with no timer running, and item 1 starts a normal one. No special case.
6. **Awaken.AI.Regarrison zoneId** (B22): sets the zone's timer due now and runs item 3 without the player-distance wait.

**Done when.** Clearing a base with regarrisonDays 10 refills it on the DayPassed of day + 10, including when the tenth rollover happens inside a sleep skip; standing in the base delays it until the player leaves; guards killed at a cleared base do not move a running timer; a dungeon with respawnsEnemies false never refills.

### Step 12 — Guards at a respawn

**Goal.** When B02 asks, guards of the zone's own types appear inside the base, a few metres from the restrained player, in sight, registered as residents from acceptance (3.3).

**Build.**

1. **requestGuards\_Implementation(checkpointId, zoneId, player, count, aroundLocation)** (problem 6). B02 has already filtered dungeons and underwater checkpoints, checked that the zone is clear and read guardCount (CheckpointSubsystemDeath.cpp). R14 does not repeat those rules. count is the whole count: EnemyCountMultiplier and the player curve never apply (S2-F29, S5-F04).
2. **Second request in the same moment** (S5-F05, S2-F18): the first request's guards are already pending residents, so B12's zone is not clear and B02 does not call again. R14 also refuses a second request for the same zone while that zone has pending guards (defensive, returns 0).
3. **Types** (problem 13): the guard pool is the active stage's entries with excludeFromGuards false; if empty, the first stage's entries (still without excluded ones); if still empty, return 0 and log. The pool is expanded by count (an entry with count 3 appears three times) and guards are drawn from it in order, so the mix follows the garrison's proportions.
4. **Positions**, in order (3.3, S5-F03): the zone's Guard points, nearest to aroundLocation first; then a ring around aroundLocation at guardRingRadiusCm; then the relaxed ring: nav-projected points within guardRelaxedRadiusCm. Each position must pass canSpawnAt with guardMinDistanceCm as the player distance and have line of sight to the player's eye (a visibility trace). Guard points and the first ring must also be at most guardMaxDistanceCm from the player; the relaxed ring's only maximum is guardRelaxedRadiusCm (otherwise it could never produce a guard). Guards spawn at as many positions as pass, up to count; none → 0, and B02 respawns the player without guards (S2-F25). These checks need the area loaded; the player is arriving there, so it is.
5. **Acceptance**: ids, manifest entries with sourceTag Guard, the spawnPointId of a Guard point (with its guardPointIndex), or for a ring position the zone's Guard point nearest to it (spawnPointId and guardPointIndex of that point, the exact place in freeTransform), so a ring guard streams and reloads with that point (problem 50); then addPendingResidents(zoneId, id → guardPointIndex) before any actor exists (S5-F05, S5-F06), then queue the creations with healthMultiplier = UDifficultyProfile::enemyHealthMultiplier (guards are enemies, S2-F29). Return the accepted count; with 0, log NoEligibleSpawnPoint (problem 45). A guard request is never retried (A110, S2-F25).
6. **Guards are never bosses** (S2-F18): the excludeFromGuards flag. **Guards are residents**: they keep the zone not clear while they live, they never touch the re-garrison timer (Step 11 item 1), and they are re-created at their guard points on a reload (S5-F06, through the manifest).
7. **Single player**: B02 never asks (a death reloads the last save, §8).

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystemZones.cpp (selected)
int32 USpawnSubsystem::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    const APawn* pawn = player != nullptr ? player->GetPawn() : nullptr;
    if(!isServer() || pawn == nullptr || count <= 0 || hasPendingGuards(zoneId)){
        return 0;
    }
    TArray<FS_SpawnUnit> types = buildGuardPool(zoneId);   // expanded by count; excludeFromGuards honoured; no count scaling (S2-F29)
    if(types.Num() == 0){
        SPAWN_LOG(Warning, this, "guards for zone %s: no guard-eligible garrison entry", *zoneId.ToString());
        return 0;
    }
    TArray<FS_GuardPlace> places = findGuardPlaces(zoneId, aroundLocation, *pawn, count);   // guard points, ring, relaxed ring (S5-F03)
    TMap<FGuid, int32> pending;
    for(int32 index = 0; index < places.Num(); index++){
        FS_SpawnedResident resident = makeGuardResident(zoneId, types[index % types.Num()], places[index]);
        resident.npcId = FGuid::NewGuid();
        pending.Add(resident.npcId, resident.guardPointIndex);
        manifest.Add(resident.npcId, resident);
    }
    if(pending.Num() > 0){
        UEnemyZoneSubsystem::get(this)->addPendingResidents(zoneId, pending);   // not clear from acceptance (S5-F05)
        queueManifestCreations(zoneId);
    }
    SPAWN_LOG(Log, this, "guards at checkpoint %s, zone %s: %d of %d%s", *checkpointId.ToString(), *zoneId.ToString(), pending.Num(), count,
        pending.Num() == 0 ? TEXT(" (NoEligibleSpawnPoint)") : TEXT(""));
    return pending.Num();
}
```

**Done when.** A client killed by an enemy and respawned at a clear base on Hard gets 3 guards of the zone's types within the distance band and in sight (test 4 of section 8.4); on Normal 2; with all positions blocked, 0 and the respawn still completes; two clients respawning together get one set; a reload re-creates the guards at their guard points.

### Step 13 — Dungeons

**Goal.** A dungeon is an enemy zone inside a sublevel, refilled only when its row allows (3.9).

**Build.**

1. A dungeon zone has a UDA\_ZoneGarrison with dungeonId set (problem 34). canRegarrisonZone(zoneId) reads respawnsEnemies of the DT\_DungeonDefinition row whose dungeonId field matches (the row name is not used: look it up by the field, as UCheckpointSubsystem does) (B02 4.2); the garrison's own canRegarrison is ignored for a dungeon (the data check warns when it is false, since it would suggest a rule that is not read).
2. Source tag Spawn.Source.Dungeon for its residents (3.2).
3. Its spawn points stream with the sublevel (or its region), so Step 10's streaming rule covers it: residents are data while it is unloaded and actors when it is loaded (3.9 PROPOSED, accepted A87).
4. No guards ever (B02 filters dungeon checkpoints).

**Done when.** A dungeon with respawnsEnemies true refills after its days; one with false stays cleared after a reload; leaving and re-entering a half-cleared dungeon shows the same living residents.

### Step 14 — Friendly NPCs: found places, death records, sleeps and respawn

**Goal.** A dead friendly NPC returns at the place where it was found, after one sleep on Normal, three on Hard, never on Survival (3.6), at a safe place when the found place is unusable (3.13).

**Build.**

1. **Found places** (problem 20). On Progression.UnlockGranted (server), a tag equal to a roster row's discoveryTag records foundPlaces[npcId]: the loaded NPC actor's transform (found through UAINPCLibrary::findByNpcId), else the roster's placedTransform. A second discovery of the same NPC changes nothing. An NPC that dies undiscovered uses its placedTransform (S5-F22).
2. **recordNpcDeath\_Implementation(npcId)** (B12 calls it). Read the rule now (A102 ST-02: a record already written never changes):
   - AfterNSleeps: FS\_NPCRespawnRecord {npcId, foundTransform, sleepsRemaining = profile sleepCount (1 Normal, 3 Hard)};
   - Never (Survival): a record with never = true, kept so the debug view and the save show the NPC as gone;
   - AllAtStart (Peaceful): problem 21 default, one sleep, at its found place.
   An Essential NPC never dies (B12), so no record is ever written for one. A second death report for an id that already has a record replaces nothing and logs a Warning. The id leaves spawnedFriendlyIds and the friendly manifest (problem 16), so a respawned NPC that dies again is not re-created at the next load.
3. **Counting sleeps** (problem 7). On Time.SkipAnnounced, when UTimeSubsystem::isGroupSleepSkipRunning() is true, decrement sleepsRemaining of every non-never record once (XQ-S3-11: one group skip is one sleep, a one-hour sleep counts too). A skip that is not a group sleep (a dev skip) counts nothing.
4. **Respawning.** On Time.DayPassed (the 05:00 rollover; inside a sleep skip it comes after the SkipAnnounced of item 3), every record with sleepsRemaining at or below 0 and never false is due:
   1. The unit and identity come from the roster row (problem 19).
   2. The place: resolveFriendlyPlace(foundTransform, slotIndex) (Step 6). AreaNotLoaded (the normal case at a group sleep's rollover, when the players are at their beds) keeps the record due; it is retried on the next DayPassed and by the low-rate timer (pendingCheckSeconds), which runs while a friendly record or friendly manifest entry is waiting.
   3. Call UNPCRecordSubsystem::retirePlacedCopy(npcId) (problems 18, 49): the level copy is retired for good, and a loaded placed copy is destroyed now, so it never stands beside the respawned one.
   4. Add a friendly manifest entry (FS\_SpawnedFriendly: npcId, unit, targetTransform) and queue the creation with source FriendlyNPC, the place as a fixed transform, the context's npcId = the NPC's own id (problem 33), healthMultiplier 1, dutyTag empty (the profile's default). FriendlyNPC skips the budget and cap (S5-F04). B12's initializeFromSpawn then removes the id from deadFriendlyIds.
   5. In afterCreated (not at acceptance), remove the respawn record and add the id to spawnedFriendlyIds. A failed creation keeps the record due, so the NPC is never lost.
5. **Streaming of R14 friendly NPCs** (problem 16). They are never despawned by distance (3.8), but the ground under them streams. The distance timer of Step 9 checks each R14 friendly NPC: when its spot is no longer loaded (isAreaLoaded), its B12 record is written (UNPCRecordSubsystem, the same write as EndPlay with RemovedFromWorld), its manifest targetTransform is updated, and it is despawned with reason Streamed. The low-rate timer re-creates it at targetTransform when that area is loaded again. B12's record then restores its duty, orders and health.

**Code.**

```cpp
// Private/SpawnFramework/SpawnSubsystemFriendly.cpp (selected)
void USpawnSubsystem::onSkipAnnounced(const FGameplayTag& channel, const FS_TimeSkipAnnouncedMessage& message){
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(!isServer() || time == nullptr || !time->isGroupSleepSkipRunning()){
        return;   // only an executed group sleep counts, once per skip (XQ-S3-11)
    }
    for(FS_NPCRespawnRecord& record : respawnRecords){
        if(!record.never && record.sleepsRemaining > 0){
            record.sleepsRemaining--;
        }
    }
    SPAWN_LOG(Log, this, "group sleep counted for %d friendly NPC records", respawnRecords.Num());
}
```

**Done when.** On Normal a friendly NPC killed by an enemy is back at its found place the morning after the group sleeps (test 6 of section 8.4); on Hard after three sleeps, and a one-hour sleep counts as one; on Survival it never returns and its placed copy never reappears; a found place now covered by a wall puts it beside the nearest Save Point; switching Normal → Hard after the death keeps the one-sleep record.

### Step 15 — Difficulty, Peaceful and resetting spawn points

**Goal.** Counts follow the difficulty for later spawns only (3.7, A53); Peaceful has no hostile spawn and places every friendly NPC at the start once (3.6).

**Build.**

1. **Difficulty.Changed** (server): nothing already spawned changes and no running timer moves (A53; B12 rescales the health of living enemies itself). Later requests read the new profile. Every spawn point that is Reserved with nothing queued for it, or Disabled, is returned to Idle with resetSpawner (Q4, PROPOSED callers).
2. **resetSpawner(point)** (§4): clears the cooldown timer and the tied actor reference and sets Idle. Also called by an area reset (none exists yet) and by the dev command.
3. **Peaceful** (3.7): the enemiesExist check of Step 7 and Step 10 item 5. Peaceful cannot be switched to or from (B13), so the only Peaceful case is a Peaceful world.
4. **Peaceful start placement** (3.6, §9). At GameFlow.WorldRestored, if the difficulty is Peaceful and peacefulStartDone is false: for every roster row except story-only NPCs (the unit class's default dialogueTree has whoCanTalk HostOnly: they do not exist when quests are off, Doc R11 3.1, S6-F20; the R16 guide, problem 13), retirePlacedCopy(npcId) (which also destroys a placed copy that is already loaded and waiting to initialize, problem 49), then a friendly manifest entry whose targetTransform is that NPC's slot on the ring around the game-start transform (one slot index per NPC), and its found place becomes that slot. Set peacefulStartDone once the entries are written (it is saved, so this happens once per world). The NPCs are created by the low-rate timer when the start area is loaded: at WorldRestored no player pawn exists yet, so the area may still be streaming.

**Done when.** A Peaceful world starts with every roster NPC near the game start and none at their placed spots, also after a reload and after walking to their placed cells; no hostile is ever spawned there; a Normal → Hard switch changes the next garrison's count but not a running timer.

### Step 16 — Despawning

**Goal.** One way to remove what R14 created (§4), with the talk lock respected.

**Build.**

1. **despawnActor(actor, reason)** (§4): only actors in R14's books. Refuse with Spawn.FailReason.TalkLocked when the actor implements IBPI\_DialogueNpc and getTalkingPlayer is not null (problem 38). Otherwise call IBPI\_SpawnLifecycle::Execute\_onPreDespawn(actor, reason), raise Spawn.ActorDespawned, Destroy (*engine name*). The OnEndPlay binding updates the books and frees the spawn point (OnCooldown).
2. **despawnAllForSource(sourceTag)** (§4): despawnActor for every actor of that source, reason SourceCleared; locked ones are skipped and logged. It never touches B12's records: removing guards this way is not a kill, so they stay residents in B12 and in the manifest (a dev tool, not gameplay).
3. **Streaming and trims** use the same function with reasons Streamed, DistanceTrim and CapTrim.
4. **Never despawned**: zone residents and friendly NPCs by distance or cap (3.8, 3.14), and any actor R14 did not create.

**Done when.** An NPC in conversation survives despawnAllForSource with one Log line; every other actor of the source is gone and its points cool down.

### Step 17 — Save, restore and the start of a world

**Goal.** R14's small World snapshot (§9) survives save and reload, and the actors it describes are re-created after every restore has run.

**Build.**

1. **Participant.** USpawnSubsystem implements IBPI\_SaveParticipant: getSaveKey Spawn, getSaveScope World, getSnapshotVersion 1, getSaveOwner null, getSnapshotForSave, restoreFromSnapshot, migrateSnapshotStep (false until a version 2), contributeToSlotHeader (false). It registers with USaveSubsystem::registerParticipant in OnWorldBeginPlay and unregisters in Deinitialize (Step 5).
2. **FS\_SpawnSaveRecord** (§9): regarrisonTimers, respawnRecords, foundPlaces (TMap\<FGuid, FTransform>), the resident manifest (problem 14; a sentence for §9, problem 52), the friendly manifest and spawnedFriendlyIds, peacefulStartDone. Not saved (§9): spawn point states (all start Idle), ambient wildlife, the zone resident sets (B12 saves them), loose items, worldReady.
3. **Restore order** (problem 36): GameFlowRestoreOrder gets row 5b "Spawn records and garrison timers (R14)" with the key Spawn, after B12's row 5 (AI.Zones) and before any pawn spawns (§9). restoreFromSnapshot only replaces the records; it creates nothing.
4. **GameFlow.WorldRestored** (host, after the World restore or the new-world setup; Time has already raised its DayPassed and PhaseChanged, which R14 ignored, problem 8) sets lastHandledDay = getDaysPassed() and worldReady = true, recomputes the player multiplier, then does every creation, in this order:
   1. Peaceful start placement if due (Step 15).
   2. Friendly NPCs in spawnedFriendlyIds, skipping any id that has a respawn record or that B12's isDeadFriendly reports: their friendly manifest targetTransform is set from the B12 record (UNPCRecordSubsystem::findRecord) or, with no record, the found place, and they are created when that area is loaded (the low-rate timer); B12 then restores the record into each.
   3. Residents: queue every manifest resident whose point is registered (Step 10 item 3).
   4. First garrisons (Step 10 item 5).
   5. Ambient top-up of every group (Step 9).
   6. Due re-garrison timers and due friendly records run on the next DayPassed as usual (nothing is advanced at load).
5. **Enemies after a load** are re-created at their posts at full health (A87 item 27): R14's residents through items 4.3, B12's placed residents through B12.

**Done when.** A save taken with a running re-garrison timer, a friendly respawn record at 2 sleeps, a guard set and a respawned friendly NPC restores all four: the timer fires on the same day, the record needs 2 more sleeps, the guards stand at their guard points at full health, the NPC is at its saved place, and no actor was created before GameFlow.WorldRestored.

### Step 18 — Edits to existing code and to the B12 files

**Goal.** Every piece that waited for R14 now uses it, and B12's stand-ins are gone.

| File | Edit |
| --- | --- |
| Public/AINPCFramework/03Interfaces/BPI\_AIPopulationService.h (B12) | The three signatures of Step 5 (problem 3) |
| Private/AINPCFramework/AIServices.cpp (B12) | requestGuards\_Implementation returns 0 when no population seam is registered (problem 3) |
| Public/AINPCFramework/BaseAICharacter.h and Private/.../BaseAICharacter.cpp (B12) | Implement IBPI\_SpawnLifecycle: onPreSpawn sets profile, npcId, zoneId and guardPointIndex from the context and sets isSpawnPending; onPostSpawn calls initializeFromSpawn(context); onPreDespawn with Streamed tells the zone and registry it is not a death (the B12 guide's Steps 4 and 18) |
| Public/AINPCFramework/AIServices.h and .cpp (B12) | The npcId lookup: registerLoadedAI does not overwrite an entry that points at a spawned copy; unregister removes an entry only when it points at that actor (problem 49) |
| Public/AINPCFramework/EnemyZoneSubsystem.h and .cpp (B12) | addPendingResidents(FName, const TMap\<FGuid, int32>&) for EnemyZone, Dungeon and Guard residents (problem 4); getZoneState(zoneId) (problem 17); beginRegarrison returns the lost ids it removed from the resident set (problem 47) |
| Public/AINPCFramework/NPCRecordSubsystem.h and .cpp (B12) | relocatedPlacedIds (saved); retirePlacedCopy(npcId), which also destroys a loaded placed copy with that id (one without isSpawnPending); isDeadFriendly checks both sets; findRecord(npcId) (problems 18, 49) |
| Public/ItemInventoryFramework/InventoryServices.h and Private/.../InventoryServices.cpp (R01) | unregisterSeam(interfaceClass, implementation): removes the entry only when it is that object (problem 3) |
| Public/GameFlowSaveSlotFramework/GameFlowSafeSpot.h and Private/.../GameFlowSafeSpot.cpp (B06) | findNearestSavePoint(world, from, savePointLocation) and an isUsable overload with a capsule size (problem 22) |
| Public/AINPCFramework/DA\_NPCProfile.h (B12) | Optional spawnClass (TSoftClassPtr\<ABaseAICharacter>) for Awaken.AI.Spawn (problem 39) |
| Private/AINPCFramework/Stubs/AIStubs.\* (B12) | UStubAIPopulationService stays for builds without R14; its comment says R14 replaces it |
| Private/AINPCFramework/AICheatCommands.cpp (B12) | Delete Awaken.AI.SpawnTest (problem 40) |
| Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp | Row 5b with the key Spawn (problem 36) |

**Done when.** grep finds no "owner R14" TEMPORARY stand-in still answering; the B12 tests still pass; Awaken.AI.Spawn works.

## 5. Networking and saving, in one place

**Authority (§8).** Everything is server authoritative. USpawnSubsystem does not exist on clients (ShouldCreateSubsystem). Every mutating function returns Spawn.FailReason.NotServerAuthoritative when called without authority. There is no client prediction. In single player the one machine is the server.

**Carrier (Doc02 19.1).** None: "server only, clients do not need it". Spawn points do not replicate. Spawned actors replicate through the normal character path, with B12's replicated fields (npcId and profile initial-only, the aware and wounded states).

**Messages (Doc02 19.2).** R14 listens only on the server. Its own messages, Spawn.ActorSpawned, Spawn.ActorDespawned and Spawn.BudgetExhausted, are server only. Nothing of R14 needs the cosmetic channel.

**Client requests (Doc02 19.6).** None. Every R14 entry point is called by another server-side framework (B02 through B12, B12, R12, R06, B06) or by a host dev command.

**Save (§9).** One World record, key Spawn, version 1: re-garrison timers, friendly respawn records, found places, the resident manifest, the spawned-friendly list and the Peaceful start flag. Restored at row 5b; actors are created at GameFlow.WorldRestored. Ids, never pointers (Doc02 19.3, 19.8).

**Streaming (Doc02 18.1).** (1) Records: the manifest, the timers and the respawn records. (2) Kept by USpawnSubsystem on the server while an area is unloaded. (3) An area streaming out despawns R14's residents tied to its spawn points (reason Streamed, never a death); streaming in re-creates the living ones at their posts. Friendly NPCs R14 spawned stay loaded; ambient wildlife is despawned with its points and refilled.

## 6. Files to create

Under Source/TheAwaken/, in the layout of Doc02 20.3. "(exists)" means an empty placeholder to fill.

```
Public/SpawnFramework/
    00Enums/E_SpawnFramework.h                (exists)
    01Structs/S_SpawnFramework.h              (exists)
    02Tags/T_SpawnFramework.h                 (exists)
    03Interfaces/BPI_SpawnLifecycle.h         (exists)
    04Delegates/D_SpawnFramework.h
    SpawnLog.h  SpawnMessages.h  USpawnSettings.h
    SpawnSubsystem.h (exists)  SpawnPoint.h (exists)
    DA_SpawnWaveDefinition.h (exists)  DA_ZoneGarrison.h (exists)  DA_FriendlyNPCRoster.h  DA_SpawnPointIndex.h
Private/SpawnFramework/
    02Tags/T_SpawnFramework.cpp               (exists)
    SpawnLog.cpp  USpawnSettings.cpp
    SpawnSubsystem.cpp (exists)  SpawnSubsystemZones.cpp  SpawnSubsystemFriendly.cpp
    SpawnSubsystemAmbient.cpp  SpawnSubsystemSave.cpp
    SpawnPoint.cpp (exists)  DA_SpawnWaveDefinition.cpp (exists)  DA_ZoneGarrison.cpp (exists)  DA_FriendlyNPCRoster.cpp  DA_SpawnPointIndex.cpp
    SpawnCheatCommands.cpp  SpawnDebugDraw.cpp
    Tests/SpawnFrameworkTests.cpp
```

Shared files changed: Config/DefaultGame.ini (USpawnSettings; Asset Manager types SpawnWaveDefinition and ZoneGarrison), Config/DefaultGameplayTags.ini (the Spawn.Group.\* content leaves only), GameFlowRestoreOrder.cpp (row 5b), and the B12 files of Step 18.

Content (not code): BP\_SpawnPoint (a Blueprint child of ASpawnPoint with an editor mesh, §12), one UDA\_ZoneGarrison per enemy zone and dungeon, one UDA\_SpawnWaveDefinition per ambient group, DT\_PlayerCountScaling, the baked UDA\_FriendlyNPCRoster and UDA\_SpawnPointIndex, and in TestMap\_AI (the B12 test map): one enemy zone with guard points near its Enemy checkpoint, ambient points for one wildlife group, a friendly NPC with a discovery tag, and a Save Point.

## 7. Hand-off: edits to other documents and decisions

### 7.1 Edits other documents need

Each one is a ripple edit under Doc00 7.1, asserted in the owning document.

| Document | Edit |
| --- | --- |
| R14 | §6: Combat.Death no longer removes zone residents or writes respawn records (problem 5); "OnSuccessfulSleep" is Time.SkipAnnounced with isGroupSleepSkipRunning (problem 7); RequestGuards uses the project's signature and returns a count (problems 6, 45). 3.1: Dungeon also skips budget and cap (problem 46). 3.5: a failed guard request is not retried (A110 supersedes S5-F03 for guards, problem 45). §4: add USpawnSettings, UDA\_FriendlyNPCRoster, UDA\_SpawnPointIndex, the resident and friendly manifests, recreateResidents, recordNpcDeath. §5: FS\_ names, canRegarrison, FS\_SpawnUnit, FS\_GarrisonStage, FS\_SpawnedResident, the Resident spawn point kind, the new tags. 3.7: the hostile flag is the profile's faction (problem 9). §9: R14 saves its resident manifest (problem 52). §12: the file list of section 6 |
| B12 (and the B12 guide) | IBPI\_AIPopulationService signatures, and UAIServices returns 0 guards with no seam; addPendingResidents with TMap\<FGuid, int32> for EnemyZone, Dungeon and Guard residents; getZoneState; beginRegarrison returns the lost ids; relocatedPlacedIds and retirePlacedCopy (which destroys a loaded placed copy), so Peaceful start and respawns use them instead of "marks the placed copies with the same set"; the NPC restore reconcile uses isDeadFriendly; findRecord; the npcId lookup rule of problem 49; ABaseAICharacter implements IBPI\_SpawnLifecycle and onPreSpawn sets profile, npcId, zoneId and guardPointIndex; R14 re-creates its residents on stream-in through its spawn points, and recreateResidents is only a post-restore hint; optional spawnClass on the profile; delete Awaken.AI.SpawnTest |
| R01 | UInventoryServices::unregisterSeam (problem 3) |
| B02 | None: the guard request is answered as written. Confirm that the guard filters (underwater, dungeon, zone clear) and the count stay on the B02 side |
| B06 | Restore row 5b "Spawn". FGameFlowSafeSpot::findNearestSavePoint and an isUsable overload with a capsule size (problem 22) |
| Session (B20) | None: R14 listens to Session.PlayerJoined and Session.PlayerLeft |
| B13 | None: every field R14 reads exists. LateGameSpawnDayShift stays PLACEHOLDER 0 (A112) |
| R12 | None: R14 reads the existing messages. Record in R12 that a group sleep raises SkipAnnounced before the rollover's DayPassed, because R14's sleep count depends on that order |
| R06, B15 | The found place is recorded from Progression.UnlockGranted with a Progression.Discovery.NPC.\* tag (problem 20). B15 needs no hook of its own |
| B01 | None: IBPI\_BuildKeepOut answers the keep-out request |
| B22 | 3.4: Awaken.AI.Spawn's typeId is a profile asset name (problem 39); add the commands of section 8. 3.5: the Spawn and Zones views. 3.7: the tests of section 8.4 |
| Tag Registry | The Spawn.\* leaves of Step 2, including Spawn.Rule.\*, Spawn.Group.\*, the three messages and the two new fail reasons |

### 7.2 Decisions still open

| Decision | Whose | Guide's default until decided |
| --- | --- | --- |
| A friendly NPC that dies on Peaceful (problem 21) | Designer | Back after one sleep at its found place |
| Every number: caps, budgets, radii, distances, frames (3.14, §11) | Designer after the grey-box test | Placeholders in USpawnSettings and the assets |
| The garrison table as day stages (problem 12) | Designer | FS\_GarrisonStage |
| The guard pool (problem 13) | Designer | Active stage minus bosses, else the first stage |
| More residents than posts (Step 10) | Designer | A small ring around the post |
| Rounding of the count multiplier (Step 7) | Designer | Nearest, at least 1 |
| Who counts as a player for the curve (Step 8) | Designer | Every connected player |
| Where a friendly respawn waits when its place is unloaded (Step 14) | Designer | It waits until the area is loaded |
| Phase-inactive wildlife: hidden and kept, or despawned when nobody sees it (problem 48) | Designer, B12 | Kept and hidden by B12; not counted against the budget |

### 7.3 Entries for the Index

Every PROPOSED (guide) item must be logged (Doc00 7.3): the IBPI\_AIPopulationService signatures and R14 as its implementer; addPendingResidents' map type; reading the hostile flag from the profile's faction; FS\_SpawnUnit; FS\_GarrisonStage and activeStage; the guard pool rule; the resident manifest and FS\_SpawnedResident; spawn points as the streaming signal, ASpawnPoint::zoneId and guardPointIndex; getZoneState and the first garrison; relocatedPlacedIds and retirePlacedCopy; UDA\_FriendlyNPCRoster and Awaken.Spawn.BuildNPCRoster; found places from Progression.UnlockGranted; the sleep count on SkipAnnounced; FGameFlowSafeSpot plus the water test; the slot ring; the loaded-area test; record-only re-garrison of unloaded zones; the wait timer; cap trimming; maxAlive on the wave asset; DT\_PlayerCountScaling; event-driven top-up; the distance timer; BPI\_SpawnLifecycle with B12's context; kind 2 ids at acceptance; dungeonId on the garrison; restore row 5b and creation at GameFlow.WorldRestored; Spawn.Rule.\*, Spawn.Group.\*, the three messages, TalkLocked and AreaNotLoaded; E\_SpawnDespawnReason; USpawnSettings and its fields; the Peaceful-death default; the world-ready gate; UInventoryServices::unregisterSeam; UAwakenServerWorldSubsystem as the base; findNearestSavePoint and the capsule overload; AreaNotLoaded and isAreaLoaded through World Partition; the slot ring formula; UDA\_SpawnPointIndex and the Resident point kind; E\_FillResult; the friendly manifest and its streaming rule; Dungeon skipping budget and cap; no retry for guards; ring guards tied to the nearest Guard point; beginRegarrison returning lost ids; phase-active budget counting; isDevRequest; FS\_PendingCreation and FS\_GuardPlace; the npcId lookup rule and retirePlacedCopy destroying a loaded copy.

## 8. Dev Tools and Testing

This closing section is required by Doc B22 3.10. The commands, the debug view and the tests are PROPOSED additions to Doc B22 3.4, 3.5 and 3.7 unless B22 already lists them.

### 8.1 Commands

Named by Doc B22 3.2. Each runs through the subsystem's public functions, writes one line to LogAwakenSpawn with the result or the refusal reason, never saves, and runs on the host. They live in Private/SpawnFramework/SpawnCheatCommands.cpp, non-shipping, as FAutoConsoleCommandWithWorldAndArgs inside a file-named namespace (the unity-build rule of the Mohamed integration).

| Command | What it does | Runs |
| --- | --- | --- |
| Awaken.AI.Spawn typeId [count] | Listed by B22 (owner R14). typeId is a UDA\_NPCProfile asset name; class from the profile's spawnClass or USpawnSettings::defaultAIClass. Spawns at the cursor through requestSpawn with isDevRequest (source World with a fixed transform): no count scaling, no budget or cap, never trimmed, but it still passes difficulty and CanSpawnAt. Prints the result | Host |
| Awaken.AI.Regarrison zoneId | Listed by B22 (owner R14). Makes the zone's timer due now and runs it without the player-distance wait (Step 11) | Host |
| Awaken.Spawn.Guards [player=\<i>] | Runs requestGuards for the player's nearest Enemy checkpoint as if B02 asked, with the difficulty's guardCount, so the guard placement can be tested without dying | Host |
| Awaken.Spawn.Dump | Prints the registered points with their states, the books by source and group, budgets and the scaled cap, the timers, the respawn records and the manifest | Host |
| Awaken.Spawn.Point id state | Sets a point Disabled or calls resetSpawner on it | Host |
| Awaken.Spawn.DespawnSource sourceTag | despawnAllForSource | Host |
| Awaken.Spawn.KillNpc npcId | Kills a friendly NPC through Combat with a dev damage type, so B12's death path and recordNpcDeath run | Host |
| Awaken.Spawn.CountSleep | Counts one sleep exactly as a group skip does, without sleeping | Host |
| Awaken.Spawn.Players n | Overrides the player count used by the curve, to test budgets for 8 players with one (non-shipping only; 0 clears it) | Host |
| Awaken.Spawn.BuildNPCRoster | Editor only. Bakes the roster and the spawn point index (Step 3) | Editor |
| Awaken.Spawn.Validate | Runs the data check of Step 3 | Any |

The situations most likely to break the framework are a clear base with two players respawning at once (Awaken.Spawn.Guards twice in a row, then a real double death), a re-garrison due inside a skip (Awaken.AI.Regarrison, and R12's Awaken.Time.SkipToMorning, which runs the same protocol as a sleep), and budgets for eight players (Awaken.Spawn.Players 8). The commands reach each in seconds.

### 8.2 Debug views

| View | Draws |
| --- | --- |
| Awaken.Debug.Spawn | B22 3.5 lists it (owners R14, B13): each spawn point with its kind, state (Spawn.PointState.\* name), group or zone, last result and fail reason, and on screen the guard count of the current difficulty, the player multiplier, each group's alive count against its budget and the cap |
| Awaken.Debug.Zones | Shared with B12 (B12 draws the zone, residents and cleared state): R14 adds the re-garrison timer's due day, waitingForPlayers and failedPlacement, and the manifest residents of the zone with their posts |

Both are TAutoConsoleVariable\<int32>, local only, never replicated, non-shipping, drawn on the host in SpawnDebugDraw.cpp.

### 8.3 Log category and Log-level lines

LogAwakenSpawn (Doc B22 3.6), written with SPAWN\_LOG, so every line names Host, Client or Offline, and the zoneId, npcId or spawnPointId where it applies. Log level: a request accepted (source, count) and every refusal with its reason and rule tag; actors created per queue run (count); a zone filled (residents, created or record only); a resident despawned by streaming and re-created; a re-garrison timer started, due, waiting and run; guards requested and accepted (n of count); a found place recorded; a respawn record written (rule, sleeps); a sleep counted; a friendly NPC respawned and where (found place or slot); the Peaceful start placement; a cap trim; a spawn point reset; every spawn point state change (B22 3.10: one Log line per state change); one summary per distance-check run that removed something; a friendly NPC despawned by streaming and re-created. Verbose: the detail of each ambient top-up and of each distance despawn, and every message ignored before worldReady.

### 8.4 Automated tests

Tiers are those of Doc B22 3.7.

| # | Tier | Test | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | 1 | Garrison stages and scaling | A garrison with stages at days 0, 5, 20 and a shift of 0 and 3; a second garrison whose first stage is day 3; the player table | activeStage picks the right stage, the last stage beyond day 20 (A93); the second garrison gives null before day 3 (S5-F30); the multiplier for 1, 2, 4, 8 players is 1, 1.43, 2.29, 4; counts round as Step 7 says |
| 2 | 2 | Validation order and refusals | A hostile unit on Peaceful, a full group, a full cap, a cooling point, a spot in an unloaded cell | Each request fails with its own reason, in the order of Step 7, and nothing is reserved; Guard, FriendlyNPC, Dungeon and dev requests skip the budget and cap |
| 3 | 2 | Creation queue and lifecycle | A request for 6 with maxCreationsPerFrame 2 | Six actors over three frames; onPreSpawn before FinishSpawning, onPostSpawn after; B12's initializeFromSpawn ran once each; hostile health multiplied |
| 4 | 2 | Guard spawn (the B22 row) | A clear zone with guard points near its Enemy checkpoint, Normal and Hard; a blocked variant; B02's arrival run with an occupied zone and with an underwater vibe | 2 and 3 guards of the zone's types, never a boss; within the distance band and in sight; pending residents from acceptance so the zone is not clear; guard points blocked gives ring guards tied to the nearest Guard point, and with everything blocked the relaxed ring, then 0; a second request at once gives 0; with the occupied zone or the underwater vibe requestGuards is never called |
| 5 | 2 | Re-garrison | A zone cleared on day 4 with regarrisonDays 10 | Due on day 14, also when that rollover is inside a skip; delayed while a player is near; guards dying at a cleared base do not move the timer; a dungeon whose row forbids it never refills |
| 6 | 2 | Friendly respawn | A friendly NPC killed on Normal, on Hard, on Survival; a found place covered by a wall | One sleep, three sleeps (a one-hour sleep counts), never; the wall puts it beside the nearest Save Point; the placed copy never reappears |
| 7 | 2 | Streaming is not death | A zone with R14 residents; its spawn points unloaded and loaded | The residents are despawned and re-created at their posts; B12's record still lists them; nothing raised a death |
| 8 | 2 | Save round trip | A running timer, a record at 2 sleeps, a guard set (one on the ring), a respawned friendly NPC, a respawned NPC that died again | All restored; no actor created and no zone filled before GameFlow.WorldRestored, although Time raised DayPassed and PhaseChanged in its restore; guards at their posts at full health; the NPC that died again is not re-created |
| 9 | 2 | Data check | One asset per defect of Step 3 item 6 | Each defect fails Awaken.Spawn.Validate with a line naming the asset |
| 10 | 3 | Two players at one clear base | A listen server and one client killed together at a clear base | One guard set; both see the guards; the client receives nothing from R14 directly and its world has no USpawnSubsystem |

### 8.5 Two-player check

On a listen server with one client. The client must see every item below on its own screen.

1. Both walk into a wildlife area at night: night creatures appear, day ones do not. The client walks far away and back: the wildlife is removed and refilled.
2. Both clear an enemy base. Both see B12's cleared feedback. Awaken.AI.Regarrison on the host refills it once both have walked away; the client sees the residents when it returns.
3. The client is killed by an enemy at a clear base on Hard: it respawns restrained with 3 guards in sight. The host is killed there at the same moment in a second run: the two share one set.
4. A friendly NPC the client discovered is killed by an enemy. Both sleep (the group skip). In the morning the client sees it back at the place where it was found.
5. Save on the host, quit, continue, the client joins: the guards, the timer and the respawned NPC are as they were.

### 8.6 Done when

The commands run, the ten tests pass, the two-player check has been done on a listen server plus one client, and Awaken.Spawn.Validate passes on the content of section 6.
