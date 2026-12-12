# TheAwaken: Findings and Fixes (phone edition, self-contained)

Everything you need is in this file. Nothing here needs the internet or an AI to explain it. Section 1 is a glossary of the terms. Each finding has a "How it happens" paragraph in plain words.

Source: the optimization analysis (sessions O0 to O9). Branch `opttest/2026-12-06`, base commit `adc338c`.

**Nothing has been applied.** The analysis was report-only. Every "Fix" below is a recommendation, not something already done.

**71 findings in total.** 62 are covered by 23 fix cards (FIX-1 to FIX-23). 9 have no card and are listed in section 6.

**Contents**
1. Glossary (read this first)
2. Where to start
3. Decisions only you can make
4. First-run fixes that must come first
5. Findings and fixes, batch by batch
6. Findings with no fix card
7. Editor checks only you can do
8. What could not be measured
9. Spec promises (Appendix C)
10. Index of every finding

---

## 1. Glossary (plain words)

**Speed and frames**
- **Frame time:** how long one picture takes. 60 fps = 16.6 ms per frame. 30 fps = 33 ms. If game code takes longer than that, the game slows.
- **ms / µs:** milliseconds / microseconds (1 ms = 1000 µs).
- **Game thread:** the main thread that runs gameplay code. On a listen host it also does the network work, and the same PC draws the game.
- **Hitch:** one frame much longer than its neighbours. You see a freeze or stutter. Averages hide hitches, so the analysis tracks the worst frame.
- **Steady cost:** a small cost paid every frame, multiplied by how many things pay it.
- **Scaling:** the cost grows with something (players, enemies, placed pieces, items, time played).
- **Tick:** code that runs every frame on an actor or component. A timer with a rate of 0 is also a tick.
- **Timer:** code that runs every N seconds. Cheap if N is large and it stops when idle.

**Network words**
- **Listen server / host / guest:** one player's PC is both the server (the "host") and a player. The other players are "guests". The host PC pays for game, drawing and network together.
- **Replication:** the host sending game state to the guests.
- **Replicated property:** a variable the engine sends to guests when it changes.
- **Update frequency (Hz):** how often the engine considers sending an actor. 100 Hz is above 60 fps, so the actor is checked every single frame.
- **Relevancy / cull distance:** how far from a player an actor must be before that player stops receiving it. The default here is 150 m for everything.
- **Dormancy:** an actor sleeps, and the engine stops checking it for changes until something wakes it. A sleeping actor costs almost nothing.
- **Wake before write:** if you change a replicated value on a sleeping actor without waking it first, guests may never get the change. The rule is: wake it, then change the value.
- **ForceNetUpdate:** tells the engine "send this actor now". Whether it also wakes a sleeping actor in UE 5.8 is marked VERIFY.
- **COND_OwnerOnly / COND_None:** replication conditions. OwnerOnly sends the value to its owner only. None sends it to everyone.
- **RepNotify (OnRep):** a function that runs on the guest when a replicated value arrives.
- **Fast array:** a replicated list that sends only the entries that changed, instead of the whole list.
- **RPC:** a function call across the network. "Server" RPCs go guest to host. "Client" RPCs go host to one guest. "Multicast" goes to everyone (the project avoids it).
- **Carrier:** a component on the GameState that holds one shared piece of world state for all players.
- **Push model:** an engine option where code tells the engine exactly which property changed. The project does not use it, so the engine compares every property of every replicated actor each time.
- **Iris:** an experimental engine replication system. The project keeps it off, on purpose.
- **PlayerState:** the actor that holds each player's data. Always relevant to everyone.

**Loading and shaders**
- **Soft reference:** points to an asset without loading it.
- **LoadSynchronous:** loads an asset right now and makes the game wait. In the middle of play this is a freeze. "FlushAsyncLoading" is the engine waiting for every pending load.
- **Loading cover:** the screen shown while loading. It shows only 4 times (menu to world, reload, guest joining, Start Again).
- **Gate:** a condition the cover waits for before lifting (map loaded, pawn ready, and so on).
- **Shader / PSO:** a PSO is the finished GPU instruction set for one thing (a material on a mesh). If it is not ready the first time the thing appears, the game freezes while it builds, often 100 ms or more.
- **Precache:** building PSOs ahead of time. "PSO miss" means it was not ready.
- **Cold / warm run:** cold = fresh PC cache, so everything compiles. Warm = a repeat, much of it cached by the graphics driver.
- **Cook / package:** turning the project into a runnable build.

**Characters and animation**
- **Skeletal mesh:** a character body with bones. **Pose update** = working out where every bone is this frame.
- **AlwaysTickPose:** updates the pose every frame, even when off-screen or far away.
- **Update Rate Optimization (URO):** the engine updates far poses less often. Off here.
- **LOD:** lower-detail version of a mesh used when far away.
- **Leader pose:** a second mesh (clothes) copying the body's bones instead of animating itself.
- **Animation Blueprint / AnimInstance:** the asset and the C++ class that drive a character's animation.
- **Montage / notify:** an animation clip played on demand / an event fired from a clip at a given moment.
- **Ragdoll:** a body that collapses under physics when it dies.
- **Thread-safe update:** an animation update that can run on a worker thread, not the game thread.

**AI and world**
- **StateTree:** the AI behaviour asset. None exists yet, so no AI behaviour runs.
- **Tier (Near, Far, Dormant):** how much simulation an AI gets based on distance to the nearest player.
- **Path search (A\*):** finding a route for an AI. A "synchronous" search blocks the game thread until it finishes. A "partial path" means the target cannot be fully reached (behind walls), and is the most expensive case.
- **Overlap / trace / sweep:** a physics question ("what is inside this sphere?", "what does this line hit?").
- **Support graph:** the Building system's network of which pieces hold up which. Collapse = pieces that lost support.
- **Record vs actor:** Building keeps a data record per piece (the truth, on the host) and an actor per piece (the visible view).
- **Debris:** the physics pieces that fall during a collapse.
- **Nav mesh:** the walkable surface AI uses for paths. "Dynamic" means it rebuilds when things change.

**Report words**
- **Measured:** the analysis ran it and has numbers. **Code-proven:** certain from reading code, size of the cost is an estimate. **Suspected:** plausible, not proven.
- **DECIDE-NOW:** hard to change later because more systems get built on top, so fix early. **MEASURE-FIRST:** easy to change later; fix when measured or when you are already in that file.
- **Dev door:** a temporary shortcut that lets any peer join without a check (SIM-HAND-001).
- **SIM-xxx, K5, K70, K34:** findings and known items from the first run (the simulation risk test, `SimTestReports/`). Several must be fixed before cards here.
- **Batch:** a group of fix cards to apply and re-measure together.
- **Dev commands:** console commands like `Awaken.AI.Spawn`, used to set up test scenes.
- **P1, P2, P3, P4, P5, W1, M0, M1:** test scenes. P1 placed pieces, P2 save and load, P3 enemies, P4 loose items and bodies, P5 cold shader route, W1 whole-game world with guests, M0 empty idle map, M1 host plus joining guests.

---

## 2. Where to start

Recommended order:

1. **Batch P:** first-run blockers (crash on level change, no save can be written, no game or menu level).
2. **Batch 0:** FIX-1, FIX-2. Clean cook, engine 5.8.4+, one shader target. These change shader settings and recompile everything, so do them before re-measuring anything.
3. **Batch 1:** FIX-5, FIX-3, FIX-4. Wake-before-write helper, AI tier at creation, dormancy for world objects. The biggest network cost you can measure today.
4. **Batch 2:** FIX-7, FIX-6. Preload assets behind the cover, add a shaders-ready gate.
5. **Batch 3:** FIX-8, FIX-9. AI queries and message fan-out. Needs a StateTree to measure.
6. **Batch 4:** FIX-11, FIX-10. Animation base and one relevance value per actor.
7. **Batch 5:** FIX-13, FIX-12. Building region scoping, collapse and bulk-spawn budget.
8. **Batch 6:** FIX-15, FIX-14. Death chain, save serialization (needs saves working).
9. **Batch 7:** FIX-16, FIX-17, FIX-18. PlayerState, list formats, projectiles.
10. **Batch 8:** FIX-20, FIX-19, FIX-21. Log levels, cached lookups, footstep and squeeze traces.
11. **Batch 9:** FIX-22. Piece storage model (after measuring placed pieces).
12. **Batch 10:** FIX-23. Lights, navigation, editor work.

**The five biggest costs:**
1. **Shaders compile in play.** The cover lifts before shaders are ready. Measured on an almost empty map: 333 ms of compute shader compiling and a 52 ms frame two frames after the cover lifts.
2. **AI during a base raid.** Each chasing enemy runs a full path search every frame, each attacker runs a 50 m overlap every frame, and a collapse makes nearby enemies re-plan. Breaks the moment AI has behaviour.
3. **Nothing gets cheaper with distance.** Every character animates every frame on every machine, and far-away AI cost the same as near (measured).
4. **A base collapse is one huge frame.** Every fallen piece comes down in a single host frame, then hundreds of debris bodies simulate on every machine for 8 s.
5. **The idle world costs network time for every guest.** Loose items, corpses, lines and enemies keep being checked while still. Cost = objects x guests.

The save hitch (OPT-SAV-001) may belong in the list, but it cannot be measured until a save can be written.

---

## 3. Decisions only you can make

You already decided: **no cap on placed pieces and no cap on loose items.** So every option below lowers the cost without a cap.

**D1. Keep DirectX 11?**
- Today both DX11 (SM5) and DX12 (SM6) are targeted. Every material compiles twice and the PSO cache would be doubled.
- (a) Drop DX11: half the compile work, one cache. Players with a GPU that only supports DX11 cannot run the game.
- (b) Keep both: more work forever.
- Recommended: **(a)** unless a minimum-spec PC needs DX11. Decide before any PSO cache is recorded. Card: FIX-2.

**D2. How should a loose item, corpse or death bag replicate once it comes to rest?**
- Today items send 100 times per second and never sleep, even when still.
- (a) Sleep (dormant) once the body rests, wake on pick-up, touch or push. Near-zero idle cost; the first move after waking can arrive about 0.1 s late.
- (b) Stay awake at 2 to 5 Hz. Simple, but still costs per object per guest.
- (c) One record per area with no actor per item. Cheapest, but a big rewrite of the item system.
- Recommended: **(a)**, with a cull distance (D3). Moving items at about 10 Hz. Card: FIX-4.

**D3. How far away do world objects stay visible to other players?**
- Today everything uses the engine default, 150 m.
- (a) Per class from data: items and corpses 50 to 80 m, placed pieces 150 to 300 m.
- (b) One distance for all. (c) Keep 150 m.
- Recommended: **(a)**. A far base popping in late is very visible, so pieces get the longer distance. Cards: FIX-4, FIX-22.

**D4. Who gets stamina?**
- The spec (R08 7) says HP and stamina go to everyone. Nothing in the code reads another player's stamina.
- (a) Stamina to its owner only, HP still to everyone (amend R08 7).
- (b) Keep for everyone but send less often. (c) Keep.
- Recommended: **(a)**. If a future UI shows teammates' stamina, send a coarse byte instead. Card: FIX-16.

**D5. PlayerState update rate.**
- Today 100 Hz, always relevant, 11 components, so it is checked for every guest every frame.
- (a) 10 Hz, plus a forced update on each discrete change (a hit, equip, life state). A teammate's HP bar may lag up to 0.1 s.
- (b) 30 Hz. (c) Keep.
- Recommended: **(a)**. Card: FIX-16.

**D6. How far away may characters skip work?**
- (a) A relevance tier per character from data: far poses tick only when drawn and at a lower rate, far AI ticks less, Dormant AI ticks not at all. Far characters can look choppier.
- (b) Skip only off-screen characters. (c) Keep.
- Recommended: **(a)**. The analysis found no host gameplay waits for an animation event, so the "host must always animate" list can be empty. Cards: FIX-10, FIX-11.

**D7. How a collapse is shown.**
- Today all fallen pieces are removed in one frame, each becomes a replicated debris actor, and every machine simulates them colliding for 8 s.
- (a) Take down N pieces per frame (N is data), spawn debris locally on each machine (not replicated), debris does not collide with other debris. A big collapse finishes over a few frames (about 0.2 s for 200 pieces at 16 per frame).
- (b) One frame, local debris only. (c) Keep.
- Recommended: **(a)**. It is a pace, not a cap. Card: FIX-12.

**D8. Integrity score on clients.**
- Building sends every piece's support score to everyone, so one change wakes every piece above it.
- (a) Replicate only the state (Stable or Strained); the build preview asks the host for a score when needed. The preview estimate arrives about 100 ms later on a guest.
- (b) Keep the score but only for pieces whose state changed. (c) Keep.
- Recommended: **(a)**, with an amendment to B01 sections 4 and 12. Card: FIX-13.

**D9. How arrows and thrown items reach other players.**
- Today each arrow is a replicated, moving actor.
- (a) The host sends launch data once (origin, direction, speed, time, ammo id); each machine simulates the flight; the host still decides the hit. A lost packet means one arrow not drawn on that guest.
- (b) Keep the actor at 10 to 20 Hz. (c) Keep.
- Recommended: **(a)** for arrows, **(b)** for thrown items (they bounce and land). Card: FIX-18.

**D10. How long may the loading cover wait for shaders?**
- (a) Soft gate: wait for precaching or a time limit from data (for example 10 s), then lift anyway. Never fail the load.
- (b) Hard gate. (c) No gate.
- Recommended: **(a)**. A hard gate could send players into the dead end of SIM-LOAD-002 (failure buttons that do nothing). Card: FIX-6.

**D11. How placed pieces are stored.**
- Today each piece is its own actor with a mesh, a collision body and a dormant channel per guest.
- (a) Keep actors only for pieces with behaviour (stations, doors, lights, Save Points, ladders). Draw plain structural pieces as instanced meshes per area cell with one replicated carrier per cell.
- (b) Keep one actor per piece, add a relevancy distance. (c) Keep.
- Recommended: **measure placed pieces first.** If 2,000 pieces cost more than a few ms or a 250 KB join burst, choose (a) together with the planned world streaming (Doc02 18.1). Card: FIX-22.

**D12. When to update the engine to 5.8.4 or later.**
- (a) Now. (b) Later.
- Recommended: **(a)**. An engine change re-cooks everything and invalidates any recorded PSO cache. Card: FIX-2.

---

## 4. First-run fixes that must come first (Batch P)

These come from the earlier simulation test, not from this plan.

- **SIM-AI-001 + SIM-SPAWN-001:** listeners stay registered on the game-instance message router after a level change, and crash the game (about half of the first level changes). Needed by FIX-8, FIX-9, FIX-14, FIX-15 and every reload test.
- **K5 / K70:** every new player starts without a bag, so no save can be written. FIX-14 cannot be measured without it.
- **SIM-FLOW-002 (+ FLOW-001, -003):** no game or menu level is set; `GameDefaultMap` is the engine template. Same line as FIX-1.
- **SIM-LOAD-001 / 002:** Game Flow never shows the loading cover, and the failure buttons have no handler. Needed by FIX-6 and FIX-7.
- **SIM-DIFF-001:** no difficulty profiles exist. Same config section as FIX-1. Fixing it also removes OPT-DIF-001.
- **SIM-HAND-001:** the dev door admits everyone. FIX-16's join numbers should be measured through the real join path.
- **SIM-SAVE-003:** a failed save commit reuses its staging folder. Same function as FIX-14.
- **SIM-CAM-001:** the HP message is sent before the low-health tag is set. Same code block as FIX-19.

---

## 5. Findings and fixes

Each finding has: **Where** (file:line), **What is wrong**, **How it happens**, **Fix**, and sometimes **Watch out**.

---

### BATCH 0: build config, engine, shader targets

#### FIX-1: Clean cook and package config
*Effort small. Priority 9.0 (highest in the plan).*

**OPT-ENG-002: No cook ends clean**
Impact High · Measured · DECIDE-NOW
- **Where:** `Config/DefaultGame.ini`, section `AssetManagerSettings`.
- **What is wrong:** The cook finishes its work, then reports failure (exit code 25). Every package needs a two-step workaround.
- **How it happens:** The project loads about 222 built-in game feature plugins. The engine requires an Asset Manager rule for the type `GameFeatureData`. The project has none, so the cook logs two errors at the end and counts them as a failed cook. A normal one-command build therefore never completes.
- **Fix:** Add a `PrimaryAssetTypesToScan` rule for `GameFeatureData` (VERIFY the exact line against a 5.8 template project). Add the difficulty profile type in the same edit (SIM-DIFF-001 needs it too).
- **Check:** `BuildCookRun ... -build -cook -stage -pak -archive` with no extra flags exits 0.

**OPT-ENG-003: No game map is cooked unless named on the command line**
Impact Medium · Measured · DECIDE-NOW
- **Where:** `Config/DefaultEngine.ini:4` and `DefaultGame.ini`.
- **What is wrong:** A default package contains the engine's OpenWorld template and its landscape, not your game.
- **How it happens:** `GameDefaultMap` is still `/Engine/Maps/Templates/OpenWorld`. There is no `MapsToCook` entry. The `Map` scan path points to `/Game/Maps`, which does not exist. So the cook only finds the template, compiles its landscape shaders, and the game map fails to load at run time.
- **Fix:** Point the map scan at `/Game/04Maps` and `/Game/Awaken/Tests`. Add `MapsToCook` for the real game level and menu level. Set `GameDefaultMap` to the menu level. Do this together with SIM-FLOW-002.
- **You decide:** which levels are the game level and the menu level.

#### FIX-2: Engine 5.8.4 and one shader target
*Effort medium. Priority 2.0.*

**OPT-ENG-001: Engine is 5.8.3**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `Engine/Build/Build.version` (5.8.3). `DefaultEngine.ini` targets DX11 SM5 and DX12 SM6.
- **What is wrong:** The project's own guide wants 5.8.4 or later.
- **How it happens:** 5.8.0 changed how shaders are hashed, which broke the bundled-cache cook. A listen-server problem where animation events can be missed is tracked as UE-391029. Whether 5.8.4 fixes either is VERIFY. Separately, two shader targets mean every material compiles twice and any PSO cache doubles.
- **Fix:** Install 5.8.4+, update `EngineAssociation`, bump `IncludeOrderVersion` from `Unreal5_6`. If you choose D1 "drop DX11", remove `+D3D11TargetedShaderFormats=PCD3D_SM5`. Re-cook once together with FIX-1.
- **Watch out:** an engine patch can change things the code relies on (whether `ForceNetUpdate` wakes a sleeping actor, the curve API for SIM-ENV-001). Re-run every `Awaken.*` test.
- **You decide:** D1 and D12.

---

### BATCH 1: idle world replication (measurable now)

Order inside the batch: FIX-5 first, then FIX-3, then FIX-4. FIX-4 makes more actors sleep, so every write must wake first.

#### FIX-5: Wake before write, one helper
*Effort large. Priority 0.67 but needed first (correctness).*

**What the fix does:** one shared function `wakeForWrite(owner)` that wakes a sleeping actor, called before any replicated value changes.

**OPT-CRF-001: Crafting station `inUse` written while dormant**
Impact Low (correctness) · Code-proven (latent) · MEASURE-FIRST
- **Where:** `UCraftingStationComponent.cpp:67` (`tryLock`), `:79` (`release`).
- **How it happens:** The station component is meant to live on a Crafting Table or Forge building piece. Building pieces go to sleep 2 s after placement. `tryLock` sets `inUse = true` without waking the piece, so guests may keep seeing "free". The host still decides the lock, so it is a display bug, not an exploit. Latent today because no piece carries the component yet.
- **Fix:** call the helper first in `tryLock` and `release`.

**OPT-INT-001: Interaction lock `isInUse` written while dormant**
Impact Low · Suspected · DECIDE-NOW
- **Where:** `InteractionLockComponent.cpp:36` to `:57` (`acquire`, `release`).
- **How it happens:** A grab, hold or station use on a sleeping piece sets `isInUse` while the owner's network channel sleeps. Guests keep the old value, so a prompt shows the object free (or still in use after release) until something else wakes the piece. Whether any content piece carries this component is an editor check.
- **Fix:** `wakeForWrite(GetOwner())` as the first line of both functions.

**OPT-ANI-006: Climbable piece `occupant` written while dormant**
Impact Low · Code-proven · DECIDE-NOW
- **Where:** `ClimbablePieceActor.cpp:35` to `:51`.
- **How it happens:** `setOccupant` and `clearOccupant` change the replicated `occupant` on a ladder or rope piece that is asleep. Other players' prompts show the ladder free. The host still refuses with "InUse".
- **Fix:** same helper before the write.

**OPT-BLD-005: `movePiece` moves a sleeping, non-replicated piece (same as SIM-BUILD-001)**
Impact Low (correctness) · Code-proven (latent: nothing calls it yet) · MEASURE-FIRST
- **Where:** `BuildingSubsystemIntegrity.cpp:230` to `:289` (the line at `:281`).
- **How it happens:** The planned furniture grab will call `movePiece` when a grab ends. It does `actor->SetActorTransform(...)` on a piece that is dormant and replicates neither movement nor transform. Other players keep seeing the piece at the old place. The host's records, collision and support graph use the new place, so players collide with an invisible piece and walk through the visible one.
- **Fix:** remove the view and respawn it, as restore does (`removeView(pieceId); spawnViewFor(*record);`). Make sure the host closes any open UI sessions on that piece.

**Also in this card:** replace `ForceNetUpdate()` in `UProcessingComponent::setJobView` with the helper (whether `ForceNetUpdate` wakes sleepers in 5.8 is VERIFY).
**Tests:** none exist for the guest's view (SIM-TEST-002). Add client-role tests for each writer.

#### FIX-3: Apply the AI tier at registration
*Effort small. Priority 6.0.*

**OPT-AI-001: Enemies created near a player keep 100 Hz replication**
Impact Medium · Measured · DECIDE-NOW
- **Where:** `AISimulationSubsystem.cpp:124` to `:134` (`registerAI`), `:195` to `:198`, `:230`.
- **What is wrong:** The tier table says hostile Near enemies replicate at 30 Hz. Newly created enemies replicate at 100 Hz.
- **How it happens:** `registerAI` puts the AI in the table as Near but never calls `applyTier`. The settings (net rate, tree interval, memory interval) are only applied when the tier changes. So an enemy created near a player stays at the engine default of 100 Hz until it changes tier once. Measured with 1 guest and 20 enemies: +0.185 ms per frame at 100 Hz versus +0.088 ms at 30 Hz. At 7 guests that is roughly 1.3 ms versus 0.6 ms (estimate).
- **Fix:** In `registerAI`, pick the tier from the distance to the nearest player and call `applyTier(*character, tier)` immediately. Optionally set `MinNetUpdateFrequency` from the tier row (the Dormant row's 1 Hz is below the engine minimum of 2).
- **Watch out:** `applyTier` can switch perception off. Do not re-enable perception on a dead NPC (SIM-AI-003). Fix SIM-AI-001 first (same file).
- **Check:** `getall BaseAICharacter NetUpdateFrequency` right after spawn should read 30.

#### FIX-4: Net settings and dormancy for numerous world objects
*Effort large. Priority 3.0.*

**What the fix does:** loose items, corpses, lines, bags and Save Points go to sleep when they rest, send less often, and have a distance limit from data.

**OPT-INV-001: Loose items replicate at 100 Hz and never sleep**
Impact High · Measured · DECIDE-NOW
- **Where:** `ALooseItemActor.cpp:11` to `:12` (constructor), `:37`, `:68`; `UInventorySettings.h:37` (lifetime 600 s).
- **How it happens:** The constructor only sets `bReplicates = true` and `SetReplicatingMovement(true)`. Nothing else, so engine defaults apply. Measured on the packaged build: `NetUpdateFrequency = 100`, `NetDormancy = DORM_Awake`, `NetCullDistanceSquared` 150 m, movement replication stays on even after the body sleeps. Every item is checked for every guest every frame. Cost is about 1.3 to 2.4 µs per object per guest per frame. 300 loose objects x 7 guests is about 5 ms per host frame, spent on things that do not move. There is no item cap and each item lives 10 minutes. The spec (Appendix C 5: "low-rate position, bodies sleep quickly") is not met, and the item guide itself left the rate at "engine default" until a shared owner existed.
- **Fix:** Set a data-driven net rate (about 10 Hz), a low minimum rate, a cull distance from data, and `DORM_Initial`. When the physics body sleeps, set `DORM_DormantAll` (via `OnComponentSleep`). When it wakes, call `FlushNetDormancy()`.
- **Watch out:** a write while dormant loses the change (land FIX-5 first). A cull distance shorter than a bow shot hides a target item.
- **You decide:** D2 and D3.

**OPT-HRV-001: Corpses never sleep, and every machine ticks their skeleton**
Impact Low to Medium · Measured · DECIDE-NOW
- **Where:** `HarvestableCorpseActor.cpp:19` to `:23`, `:115` to `:120`, `:156`, `:163` to `:167`; `UHarvestSettings.h:36`, `:38`.
- **How it happens:** The host checks every 0.5 s whether the ragdoll settled and sets `hasSettled`. After that the corpse still replicates at 10 Hz with movement for 10 to 30 minutes (600 s, or 1,800 s for monsters), never dormant. Its skeletal mesh also ticks every frame on every machine for that whole time. Clients also simulate the ragdoll "for looks only" until `hasSettled` arrives. There is no cap on corpses.
- **Fix:** After `hasSettled = true; ForceNetUpdate();`, set `DORM_DormantAll` on a short timer (same pattern as the building piece). Later changes (harvest step, pick-up, carry) wake first. Also stop the settled corpse's skeletal tick (VERIFY the engine option; part of FIX-10).

**OPT-TRN-001: Transport lines never sleep**
Impact Medium · Code-proven · DECIDE-NOW (SPEC-DRIFT; the base class belongs to Building)
- **Where:** `BuildingLineActor.cpp:8` to `:11` (base), `TransportLinkActor.cpp:34` to `:35`, `:66` to `:71`.
- **How it happens:** Building pieces sleep 2 s after placement, but the line base class never does. Each rope or slider line is considered for every guest at the default rate forever, though `packets` and `ride` change only a few times per trip. Placed pieces have no cap, so lines have none either. This is not measured (no line can be placed by command) but it uses the same per-object mechanism as loose items.
- **Fix:** `NetDormancy = DORM_Initial;` in the base constructor. Change `setTransitState`'s `ForceNetUpdate()` to the FIX-5 helper.

**OPT-CHK-001: Death bags never sleep**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `DeathBagActor.cpp:24` to `:33`.
- **How it happens:** Each bag replicates with movement on at engine defaults, though its place changes only when resettled (rare). One bag per unrecovered death, including players who are away.
- **Fix:** `NetDormancy = DORM_Initial;`, wake in `resettleBag`.

**OPT-SAV-002: Save Points never sleep**
Impact Low to Medium · Code-proven · DECIDE-NOW
- **Where:** `SavePoint.cpp:11`.
- **How it happens:** The Save Point replicates only so its interaction lock (in use or not, during a 2 s hold) reaches every prompt. It stays awake at the default rate for every guest in range. Players build these with no spacing rule. No Save Point exists on the test map, so it was not run.
- **Fix:** `NetDormancy = DORM_Initial;`. Its lock writes go through the FIX-5 helper.

**Also covered:** `ABlueprintSiteActor`, `AClimbPointActor`, `ABuildingDebrisActor` (the same constructor change).
**Check:** the W1 scene with 1 to 3 guests. Today the host's replication cost is 0.56, 0.81, 1.06 ms and 87 to 90 replicate calls per connection per frame. Expect toward +0.05 ms per guest.

---

### BATCH 2: loading and first appearance

Needs SIM-LOAD-001/002 first, so the covers actually show. Order: FIX-7, then FIX-6.

#### FIX-7: Preload data-named assets behind the cover
*Effort large. Priority 1.33.*

**What the fix does:** one preload subsystem collects the soft asset paths each framework's data names, loads them all at once behind the loading cover, and keeps them loaded. At the use sites, `LoadSynchronous()` is replaced by `Get()` with an async fallback and a placeholder.

**The root cause for all 12 findings below:** a soft reference is resolved with `LoadSynchronous` the first time something appears during play. That makes the game thread wait for the load and for any other load in progress (`FlushAsyncLoading`). It also happens at the first use of that asset's PSOs, outside any cover. The project's data already lists everything that can appear, so all of it can be loaded early.

**OPT-CLS-002: Mesh pool and tuning loaded at every join and death**
Impact Low to Medium · Measured · MEASURE-FIRST
- **Where:** `AwakenGameMode.cpp:153` to `UCharacterAnimationSettings.cpp:35`; `AwakenCharacter.cpp:186`, `:250`.
- **How it happens:** The mesh pool is held only by a soft pointer, so the engine frees it between joins and loads it again. `LoadSynchronous` waits for every load in flight. Measured: the first join frame was 15.95 ms of game thread, 11.9 ms of it in `NetworkIncoming` (the `FlushAsyncLoading`). In a streamed open world, a join or death can stall the host for whatever is streaming then. Same for the movement tuning at each death.
- **Fix:** hold both in a `UPROPERTY` or preload at start.

**OPT-CMB-001: Projectile class and ammo meshes load at first shot**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `AwakenProjectile.cpp:35`, `:80`.
- **How it happens:** The projectile Blueprint class loads synchronously on the host at the first shot, and each ammo mesh at the first arrow of that kind on every machine, in the middle of a fight. Not run (no command fires a shot).

**OPT-ABL-001: NPC ability classes load at creation**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `AbilityLibrary.cpp:77`, `:134`; `BaseAICharacter.cpp:227`.
- **How it happens:** Each NPC creation during play loads its loadout's ability classes. Free today because the abilities are C++ classes (always loaded). It becomes a hitch the day an ability is a Blueprint.

**OPT-HRV-002: Tree stump and growth meshes and corpse class load in play**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `HarvestableTreeActor.cpp:83` to `:85`, `:135`, `:145`; `HarvestSubsystem.cpp:132`.
- **How it happens:** The first cut of each tree type, and the first time each growth stage shows, loads its mesh synchronously on the host and every guest. The corpse class loads at the first death (unset today, so free). No tree exists on the test map.

**OPT-TRN-002: Packet mesh loaded inside `Tick`**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `TransportLinkActor.cpp:118` to `:147`.
- **How it happens:** On the first visible frame of a line, the line loads its packet mesh synchronously, and if none is set it loads the engine cube with `LoadObject` inside `Tick`. A mid-play hitch on every machine at the first packet.
- **Fix:** preload the packet mesh with the line definitions and delete the `LoadObject` from `Tick`.

**OPT-BLD-004: Piece meshes and classes load at first appearance**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `BuildingPieceActor.cpp:111`, `BuildingSubsystem.cpp:284`, `:303`, `BlueprintSiteActor.cpp:61`, `:62`, `:103`, `BuildingLineActor.cpp:47`, `BuildingSubsystemLines.cpp:200`, `BPC_BuildComponent.cpp:198`, `:210`.
- **How it happens:** Each piece actor loads its mesh synchronously in `BeginPlay`. The first station or Save Point placement loads a Blueprint class with its components. A late joiner pays for every piece type in the base during its first frames. 18 definitions exist today.

**OPT-SPN-001: Enemy and NPC classes load at first spawn**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `SpawnSubsystem.cpp:502` to `:514`, `:528`, `:751`, `:848`.
- **How it happens:** The first request or creation of each enemy class loads its Blueprint (mesh, animation Blueprint, materials) synchronously. Nothing preloads the classes named by garrisons, waves or the roster. Also, `DT_PlayerCountScaling` is missing, so every player join or leave retries a failing load. In the test the class was already loaded in the start-up frame, so the hitch could not be isolated.

**OPT-AI-006: StateTrees, duty definitions and dialogue trees load in play**
Impact Low to Medium · Code-proven · DECIDE-NOW
- **Where:** `BaseAIController.cpp:53`, `BaseAICharacter.cpp:240`, `:249`, `GoalComponent.cpp:195`, `DA_NPCProfile.cpp:77`, `NPC_Base.cpp:42`, `:66`, `:130`.
- **How it happens:** The first creation of each AI profile loads its StateTree and related assets on the game thread. A StateTree with its linked subtrees is the largest asset an NPC pulls. None exists yet, so cost is low today and grows when they are authored. An NPC also loads its dialogue tree in `BeginPlay`.

**OPT-ANI-004: Item, armor and outfit meshes load when first shown**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `CharacterVisualsComponent.cpp:84` to `:157`.
- **How it happens:** Every time a player draws a weapon or a guest walks in wearing armor, the game loads that mesh synchronously on every machine that sees it, then sets it on a component created in code during play (`NewObject` + `RegisterComponent`), which can also miss PSO precaching. One blocking load plus a first-use PSO compile per new mesh.

**OPT-VFX-001: Niagara effects load at first use**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `VFXSubsystem.cpp:81`.
- **How it happens:** The first request of each effect (a hit, a splash, a weather change, a footstep dust) loads its Niagara system synchronously, then compiles its first PSOs. Every guest and the host pay separately, in play. No effect definition exists yet.

**OPT-UI-001: HUD and screens load synchronously, and the HUD is built after the cover**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `LocalUIManager.cpp:1079` to `:1097`, `:1036`, `:602`, `:802`, `:813`; `HUDRootWidget.cpp:39` to `:55`, `:196` to `:235`, `:455`.
- **How it happens:** The HUD is built when `GameFlow.ReadyForGameplay` fires, which is raised after the cover is gone. It loads the HUD class, walks every HUD element asset with a synchronous load each, and creates a widget per element, all on the first gameplay frame after every cover. Each screen (bag, map, pause, dialogue) loads its widget class on first open. The first switch to each input mode loads its input mapping contexts. The bag is the heaviest. The UI spec already says "if the bag opens with a visible hitch, switch to async".

**OPT-UI-002: UI data assets are not held, so garbage collection can force a reload**
Impact Low to Medium · Suspected · MEASURE-FIRST
- **Where:** `LocalUIManager.cpp:92` to `:106`, `HUDRootWidget.cpp:34` to `:37`, `AwakenGameUserSettings.cpp:42` to `:44`, `BagOpenCheck.cpp:73`, `ControlsSettingsSubsystem.cpp:27`, `LoadingScreenSubsystem.cpp:141`.
- **How it happens:** The UI config, screen registry, settings config and loading table are reached through soft pointers and local variables, and nothing holds them. If garbage collection frees one, the next call loads it again from disk on the game thread. The 10 Hz name-tag timer touches the config, so that happens at least once per collection while online. Localization avoids this by holding its assets in `TObjectPtr`. Needs VERIFY once the assets exist.
- **Fix:** hold each in a `TObjectPtr` after first load.

**Verify FIX-7:** PSO misses at the world's first frame (8 today), the first join frame (7.0 ms), and the log should show no `FlushAsyncLoading` after `Loading.Finished`.
**Watch out:** an async callback after its owner is gone (use weak lambdas); release handles in `Deinitialize`; memory grows with content.

#### FIX-6: A shaders-ready gate on the loading cover
*Effort medium. Priority 3.0.*

**OPT-LDS-001: Nothing makes the cover wait for shaders or PSOs**
Impact Medium to High · Measured · DECIDE-NOW
- **Where:** `AwakenLoadingSettings.cpp:30` to `:43` (gate lists), `LoadingScreenSubsystem.cpp:266` to `:275`, `:310` to `:343`.
- **What is wrong:** The cover lifts while shaders are still being built.
- **How it happens:** The cover opens for five gates (map loaded, save restored, pawn ready, character restored, ground ready, plus world state received for a join). None checks PSOs. Measured on an almost empty map, cold: 65 PSO misses while the cover was up ("0 of them were precached"). The cover lifted 0.37 s after being shown. Two frames after `Loading.Finished`, 10 more compute PSOs missed: 333 ms of compute PSO creation and a 52 ms frame. On a warm run the misses are the same but the creation time drops to 42 ms, so the cold cost is compile time that the cover could absorb. 8 more graphics PSOs missed at the first frame of the spawned world, cold and warm. Each machine builds its own PSOs, and the host never has a cover when a guest joins, so the host's own new PSOs still compile in play. Real content (characters, items, effects, UI) will add more.
- **Fix:** add a `ShadersReady` gate to every reason's gate list. In the cover tick, open it when PSO precaching and the FIX-7 preload are done, or when a data timeout (D10, e.g. 10 s) passes. **Never fail the load from this gate.** Later, record a PSO cache and enable the D3D12 PSO disk cache (off today); both VERIFY in 5.8.
- **Watch out:** precache counter names are engine internals (VERIFY). A counter that never reaches 0 holds the cover until the timeout. Do not record a cache before FIX-1 and FIX-2.
- **You decide:** D10.

---

### BATCH 3: AI and message fan-out

Needs SIM-AI-001 first, and a StateTree to measure. Order: FIX-8, then FIX-9.

#### FIX-8: AI world queries: throttle, share, batch
*Effort medium. Priority 3.0.*

**OPT-AI-002: A synchronous path search every frame for every chasing hostile**
Impact High · Code-proven · DECIDE-NOW
- **Where:** `AIStateTreeTasks.cpp:288` to `:350` (`FS_AITaskReachTarget::Tick`, search at `:301`, trace at `:320`); the hostile Near tree interval is 0.0 (`UAINPCSettings.cpp:38`).
- **How it happens:** A hostile that is Near has a StateTree tick interval of 0, so its tree ticks every frame. The "reach target" task calls `FindPathToLocationSynchronously` on every tick: a full A\* path query on the host's game thread, which also draws the game. 20 chasers means 20 searches per frame. If the target is inside walls the path is partial and the search exhausts everything reachable, the worst case. If the profile can breach, a visibility trace runs per tick too. The spec (B12 3.2) says never per frame. Not measured: no StateTree exists, so the task never ran.
- **Fix:** re-query the path at a data interval (about 0.5 s) or when the target moved more than a data distance. Keep the last path in the task data. Keep `unreachableSeconds` growing on delta time every tick so the give-up timings do not change. Put the breach trace inside the same throttle. Consider an async path query (VERIFY). Expected: about 40 queries per second instead of 1,200 at 60 fps (estimate).

**OPT-AI-003: A 50 m overlap per attacker per frame when a friendly NPC is the target**
Impact Medium to High · Code-proven · DECIDE-NOW
- **Where:** `AISimulationSubsystem.cpp:245` to `:272` (`isBaseTarget`), `:274` to `:296`, `:235` to `:243`; callers `AIStateTreeTasks.cpp:247`, `:323`, `AIMemoryComponent.cpp:236`.
- **How it happens:** To decide "is this friendly NPC in a player's base", `isBaseTarget` runs a physics overlap of every WorldStatic and WorldDynamic object within 50 m of the base post. It is called from the attack task every frame, from the tier timer once per second per hostile, and from the memory timer every 0.5 s per hostile. Every placed building piece (no cap) is inside that overlap. Harmless in the open; a raid on a guarded base runs it per attacker per frame.
- **Fix:** replace the physics overlap with a query against Building's records (`hasPlayerBasePieceWithin(post, radius)`, host only, no physics) and cache the answer per base post for 1 s. Clear the cache when a piece is placed near the post.

**OPT-AI-004: Each collapsed piece makes every AI within 15 m re-plan**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `AISimulationSubsystem.cpp:92` to `:109`, `:341` to `:351`; `BaseAIController.cpp:167` to `:174`; raised per piece by `BuildingSubsystemIntegrity.cpp:161`.
- **How it happens:** The AI simulation listens for piece placed / collapsed / destroyed. A collapse sends one message per fallen piece, all in the same frame. For each message `replanNear` builds an array of every registered AI, tests distance, and every moving AI within 15 m calls `MoveTo` again (a new synchronous path query). It also builds a string, requests a tag and searches a component per AI per piece for the boss trigger. A 100-piece collapse beside 20 attackers means up to 2,000 path queries in one frame.
- **Fix:** collect the piece locations and removed tags for the frame and flush once on next tick: one re-plan per AI per frame. Register the listener in the object form `RegisterListener(tag, this, &UAISimulationSubsystem::onPieceMessage)`, which is also the SIM-AI-001 fix.
- **Watch out:** do not write it in the old leaking `[this]` lambda form (SIM-AI-001). Dead NPCs must not keep path requests alive (SIM-AI-003). Do not key caches by `npcId`, which is all zero for NPCs spawned outside the spawn framework (SIM-AI-002).

#### FIX-9: Message fan-out: one listener per system
*Effort large. Priority 1.33.*

**OPT-ALL-001: Per-character listeners on world-wide message channels**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `GameplayMessageSubsystem.cpp:86` to `:107`; listeners at `AwakenMovementComponent.cpp:833` to `:836`, `AwakenCharacter.cpp:167` to `:168`, `AwakenAnimInstance.cpp:48` to `:50`, `GoalComponent.cpp:399`, `NPC_Base.cpp:267`, `InteractionComponent.cpp:78`, `CharacterVisualsComponent.cpp:41`.
- **How it happens:** Every framework talks through the message router. When a message is broadcast, the router copies the whole listener array (a `TFunction` each), then calls every listener. Many classes register one listener per character on channels everyone shares (damage, death, piece collapsed). Almost all calls return at once because the message is about someone else. A hit on the host runs about 41 calls and 41 copies (33 movement components plus 8 characters). A 300-piece collapse runs about 9,900 in the takedown frame (about 2 to 5 ms, estimate). Every cosmetic event on every machine runs 33 animation instances. The cost grows with every per-instance listener added later.
- **Fix:** one subsystem per message family that dispatches by victim id or piece id to a map of weak pointers. Instances register and unregister in `EndPlay`. Rare ones (goals, NPC scene messages) can stay as they are.
- **Watch out:** listener lifetime (SIM-AI-001, SIM-SPAWN-001, SIM-CARRY-001): use the object form and unregister through the game instance. Id collisions (SIM-AI-002).

**OPT-CEV-001: Cosmetic listeners hash ids and walk all players and AI per event**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `CosmeticEventSubsystem.cpp:153` to `:196`, `CosmeticEnvironmentMath.cpp:13` to `:20`, `AwakenAnimInstance.cpp:190`, `AudioSubsystem.cpp:795`, `VFXCosmeticBridge.cpp`; host `findRule` `:126` to `:141`.
- **How it happens:** For every received cosmetic event, each listener builds a string for its instigator id and hashes it (`FGuid::NewDeterministicGuid`). Audio and VFX each walk every PlayerState and every loaded AI to find the actor. The host builds an `FString` and up to three row names per event.
- **Fix:** compute the id once per event and resolve the actor from an id-to-actor map kept on join, leave and AI registration.

---

### BATCH 4: relevance and the animation base

Order: FIX-11 first, then FIX-10.

#### FIX-11: Animation C++ base: cached state, thread-safe update
*Effort medium. Priority 2.0.*

**OPT-ANI-002: Per-frame searches inside the AnimInstance**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `AwakenAnimInstance.cpp:67` to `:97` (`FindComponentByClass<UCarryComponent>` at `:85`, life-state lookup at `:87`, an interface test at `:71` and `:101`); no `NativeThreadSafeUpdateAnimation`.
- **How it happens:** Every animated character on every machine, every frame, searches for its carry component, looks up the life state on the PlayerState, and tests an interface. About 0.1 ms per machine at 33 characters (estimate). It also keeps all of it on the game thread, so an animation Blueprint can never move to the thread-safe update without a C++ change first. No animation Blueprint exists yet (`AnimClass` is None on every mesh).
- **Fix:** cache the carry and life components (weak) at initialize, bind their change delegates, and move the continuous reads (speed, direction, yaw, climb) to `NativeThreadSafeUpdateAnimation` from a property copy.
- **Watch out:** a cached flag that no delegate updates stays wrong. Test carry, life and climb on host, owner and remote.

**OPT-ANI-003: Uncached climb-kind and weapon-set lookups**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `UCharacterAnimationSettings.cpp:7` to `:20`, `:40`, `:59`; callers `AwakenAnimInstance.cpp:88` to `:90`, `:118` to `:125`, `:175`, `:184`; `AwakenMovementComponent.cpp:607`, `:693`.
- **How it happens:** `forEachAsset` calls `GetPrimaryAssetIdList` (a new array) and `TryLoad` per asset, every call, no cache. `refreshClimbSet` runs every animation update while a character is climbing, and also does `LoadSynchronous` on its set. The attack and held-item paths walk every weapon set. A set not in memory is a synchronous load in play.
- **Fix:** build tag-keyed maps once (after the FIX-7 preload). Refresh only when `climbKind` changes.

#### FIX-10: One relevance value per actor
*Effort large. Priority 3.0.*

**What the fix does:** one subsystem decides, per character, how relevant it is to any player (near, far, dormant), and everything else (AI, mesh updates, audio, name tags, footsteps) reads that one value.

**OPT-ALL-002: No project-wide relevance owner**
Impact High · Measured · DECIDE-NOW
- **How it happens:** The AI tier system reduces only perception, the tree interval, a `StopMovement()` call and the network rate. Mesh update policy is set nowhere. Footstep notifies fire for far characters. The audio listener, the AI tier timer and the name-tag timer each compute their own distances to players. So the cost of a character does not depend on whether you can see or hear it. Measured: 200 Dormant bandits 283 m away still cost 1.30 ms of `CharacterMovement` and 831 ticks, the same as when near.
- **Fix:** one `URelevanceSubsystem` with one timer at a data rate (for example 0.25 s) that assigns each registered character a tier. The AI tier table becomes its data. The engine Significance Manager is an option (VERIFY).

**OPT-AI-005: Far and Dormant AI keep all their ticks**
Impact Medium · Measured · DECIDE-NOW
- **Where:** `AISimulationSubsystem.cpp:212` to `:231` (`applyTier`), `UAINPCSettings.cpp:40` to `:41`, `BaseAIController.cpp:110` to `:134`.
- **How it happens:** A Far or Dormant AI keeps its character, controller, movement and mesh ticks every frame. "Movement not allowed" is only a `StopMovement()`. Measured: about 10 µs per far AI per frame stays. Only perception dropped (0.49 to 0.05 ms for 200 AI). The tier system also has no row for a dead NPC, so dead bodies keep perception and memory timers (also SIM-AI-003).
- **Fix:** in `applyTier`, apply per-tier columns: actor and controller tick interval, movement component tick interval (off for Dormant), mesh tick option. Remove dead NPCs from the tier table.

**OPT-ANI-001: Every character mesh updates every frame, with no distance optimization**
Impact High · Measured (settings) and Code-proven (cost) · DECIDE-NOW (SPEC-DRIFT)
- **Where:** `AwakenCharacter.cpp:52`, `BaseAICharacter.cpp`. No code in `Source/` or `Config/` sets the policy.
- **How it happens:** Measured on the packaged build: the player body is `AlwaysTickPose`, the outfit is `AlwaysTickPoseAndRefreshBones`, all 18 AI bodies are `AlwaysTickPose`, and update rate optimization is off on all of them. So every pose is worked out every frame on every machine, whether the character is near, 200 m away in the forest, or off-screen, and far characters' footstep notifies keep firing too. Today the cost is only empty component ticks because no skeletal mesh or animation exists yet. It becomes the largest per-character cost once animation exists (estimate 1 to 4 ms per machine for 41 meshes). The project's own guide (R07 Step 16) says to set this explicitly and not rely on the default. Appendix C 13 ("host ticks a pose only when an event feeds gameplay, small list") fails: the list is everyone.
- **Fix:** set the policy in the C++ constructors that every Blueprint inherits: `OnlyTickMontagesWhenNotRendered` with URO on for bodies; `OnlyTickPoseWhenRendered` for the leader-pose outfit; the local player's own body stays `AlwaysTickPose` (set on possess). Same for the corpse actor.
- **Watch out:** a Blueprint can override the C++ default (editor check). Host gameplay must never read a bone of an off-screen character (it does not today). A listen host only "renders" its own view.
- **You decide:** D6.

---

### BATCH 5: building and bulk spawns

Needs placed pieces to measure. Order: FIX-13, then FIX-12.

#### FIX-13: Building work scoped to the region
*Effort medium. Priority 2.0.*

**OPT-BLD-002: Every demolish copies the whole world's support graph**
Impact Low to Medium · Code-proven · DECIDE-NOW
- **Where:** `BuildingSupportGraph.cpp:300` to `:318` (`FBuildingSupportGraph copy = *this;`), `BuildingSubsystemDemolish.cpp:117` to `:130`, `:148`.
- **How it happens:** To tell whether demolishing a piece would make others fall, `predictFallingIfRemoved` makes a full copy of the support graph, every node with its two edge arrays, then simulates the cascade on the copy. The graph holds every placed piece in the world, every base, loaded or not, no cap. Cost is about 1 ms at 2,000 pieces and 5 ms at 10,000 (estimate), per demolish press. It grows with the whole world, not with the base being changed.
- **Fix:** copy only the region the cascade can touch (`copyRegionAbove(removedIds)`). Compare against the full copy on the Building test bases.

**OPT-BLD-003: One placement or removal wakes and resends the score of every piece above it**
Impact Medium · Code-proven · DECIDE-NOW
- **Where:** `BuildingPieceActor.cpp:39` to `:40`, `:238` to `:263`; `BuildingSubsystem.cpp:261` to `:269`; `BuildingSubsystemIntegrity.cpp:76` to `:79`.
- **How it happens:** Every piece replicates its integrity score to everyone. When a recompute finishes, every piece whose score changed gets `setIntegrity`, which wakes it (`FlushNetDormancy`), restarts its 2 s sleep timer, and sends the new float. Remove or add one low piece in a large base and every piece above it wakes, for every guest. Only `integrityState` (Stable or Strained) has a visible effect on other machines. The score is read on clients only by the build preview and a debug view. B01 says the score goes to everyone by design, so this is a cost note, not a spec violation.
- **Fix:** keep the score in the host record only. Wake and replicate only when `integrityState` changes. The build preview asks the host for a score on demand (an owner-only request, range-checked like the other build requests).
- **You decide:** D8. Amend B01 sections 4 and 12.

#### FIX-12: Per-frame budget for bulk spawn and takedown
*Effort large. Priority 2.0.*

**OPT-BLD-001: A collapse is taken down in one frame, with uncapped debris**
Impact Medium to High · Code-proven · DECIDE-NOW
- **Where:** `BuildingSubsystemIntegrity.cpp:101` to `:122`, `:124` to `:165`, `:182` to `:212`, `:214` to `:227`; `BuildingDebrisActor.cpp:9` to `:45`; `UBuildingSettings.h:44`, `:48`, `:52`.
- **How it happens:** The support recompute is spread over frames (256 nodes per frame). Once it decides what falls, `tickIntegrity` takes down the entire fallen batch in one call. For every piece: find the actor, release crafting, drop its contents (one loose item per stack), run a box overlap and damage event for pawns, walk every line record, cancel its light timer, destroy the actor (a channel close per guest), spawn a replicated debris actor (a channel open per guest), send a message (to about 33 listeners, see FIX-9), send a cosmetic event, and write a Log line. The next cascade level repeats it. Then every machine simulates one rigid body per collapsed piece for 8 s, with a collision profile that lets them hit each other, and no cap. Also, any build request calls `flushIntegrity()`, which forces a running recompute to finish in that one frame, so the budget does not hold while anyone builds during a collapse. A base of a few hundred pieces losing its anchor means hundreds of destroys, spawns, overlaps and log lines in one host frame. Collapses are rare, so this is a hitch, not a steady cost.
- **Fix:**
  1. Take down N pieces per frame from a queue (`takedownsPerFrame`, data). Unregister the whole batch's records at once first. `flushIntegrity()` must drain the queue or refuse the request.
  2. Spawn debris locally on each machine from the collapse cosmetic event that already exists. It is not replicated. Use a collision profile that ignores other debris.
  3. Index lines by end piece.
  4. One overlap per batch area, one Log line per batch.
- **You decide:** D7. Needs a `Debris` collision profile in the editor.

**OPT-INV-003: Bulk loose-item spawns in one frame**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `FallingTreeActor.cpp:91` to `:99`, `ProcessingSubsystemLoss.cpp:48`, `UBFL_Inventory.cpp:107` to `:115`, `TransportSubsystemLines.cpp:85` to `:89`.
- **How it happens:** A felled tree (4 logs per tree at scale 1, more for tall trees), a destroyed processing station (up to 10 held units), heavy items with full hands, and a destroyed transport line all spawn one loose-item actor per unit in a single frame. Each spawn opens a channel per guest and requests a mesh. Measured: 200 spawns by command took about 0.38 s of log time (about 1.9 ms each, Development with logging), so 10 units is about 20 ms in one frame. Appendix C 24 (bulk spawns go through a per-frame data budget) fails.
- **Fix:** route them through one loose-item spawn queue with a per-frame budget (data) and spread the spawn points on a small disc.

**OPT-INV-002: Items dropped at one point never sleep**
Impact Medium · Measured · MEASURE-FIRST
- **Where:** `ULooseItemSpawner.cpp:13` to `:14`; callers `UBFL_Inventory.cpp:114`, `:126`, `:134`, `:177`; `ProcessingSubsystemLoss.cpp:45` to `:49`; `TransportSubsystem.cpp:494`.
- **How it happens:** Each loose unit is its own physics body, spawned with "adjust if possible but always spawn" so it overlaps its neighbours at the same point. The overlapping bodies keep pushing each other and never settle. Measured: 200 units at one spot kept every body awake for 40 s or more, costing +0.97 ms in `SyncBodies` and +0.96 ms in `EndPhysics` per host frame (game thread 1.65 to 3.7 ms). Spread apart, 100 units were asleep in about 10 s and cost 0.04 ms. In one repeat run 42 of 200 piled items disappeared (probably pushed out of the world; nothing was logged). 200 at one spot is a stress case; real drops are 1 to about 10 units.
- **Fix:** same spawn queue with spread points as above. Merge same-item units into one stack actor where the carry system allows. Add a KillZone or world-bounds rule for flung items.

---

### BATCH 6: save and death hitches

FIX-15 can be measured now. FIX-14 needs K5/K70, SIM-AI-001, SIM-FLOW-002 and SIM-SAVE-003 first.

#### FIX-15: Death chain out of the movement tick; ragdolls that rest
*Effort medium. Priority 3.0.*

**OPT-ANI-007: A fall death runs damage, death, respawn and ragdoll inside the movement tick**
Impact Medium · Measured · MEASURE-FIRST
- **Where:** `AwakenMovementComponent.cpp:1163` to `:1191` (`ProcessLanded -> onLanded -> combat->applyDamage`).
- **How it happens:** The character movement component's tick lands the player, applies fall damage, which depletes health, which confirms death, sets life state Dead then Arriving, spawns and possesses a new pawn (with a `FlushAsyncLoading`), and starts the ragdoll, all inside that one tick, in one frame. Measured on the first death of the session: 66.6 ms in `CharacterMovement` (game thread 69.1 ms, frame 84.4 ms). By log timestamps: about 26 ms from damage start to the first Stats line (first-use lookups of missing combat tables), about 16 ms for the new pawn, and the rest messages, AI target loss, UI and logs. The respawn itself came 0.22 s later, so death was not delayed. Only one death per packaged run could be driven, so a warm second death was not measured.
- **Fix:** queue the fall damage to the next tick with a weak lambda (`SetTimerForNextTick(CreateWeakLambda(...))`). Queue once per landing. The pawn load is FIX-7's job.
- **Watch out:** a queued call after the world began tearing down (a single-player death reload crashed 3 of 3 times in the first run). One frame is not a design delay, but check R07 3.11's wording.

**OPT-ANI-008: The ragdoll keeps animating, never sleeps, has no cap**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `AwakenCharacter.cpp:231` to `:257` (`startRagdoll`).
- **How it happens:** `startRagdoll` turns on physics for all bodies but does not pause animation, change animation mode or call `PutAllRigidBodiesToSleep`. Once animation exists, the animation graph keeps evaluating under the simulating body for the whole linger time. At most 8 player bodies. Not run (no mesh: "ragdoll started (no body mesh to simulate)").
- **Fix:** `bPauseAnims = true`, disable the mesh component's tick under the ragdoll, optionally put bodies to sleep after half the linger time.

**OPT-CLS-004: Player ragdoll simulated on every machine, no sleep or limit**
Impact Low · Suspected · MEASURE-FIRST (SPEC-DRIFT)
- **Where:** `AwakenCharacter.cpp:231`.
- **How it happens:** The code comment chooses on purpose that each machine simulates its own copy of a dead player (visual only, no network cost for 8 bodies). Appendix C 17 says "host simulates, clients get a low-rate position". The analysis thinks the code is right and the spec line is about loose bodies; consider changing the spec wording. Whether the bodies sleep depends on the physics asset (editor check).
- **Fix:** same as OPT-ANI-008.

#### FIX-14: Save serialization off the capture frame
*Effort medium. Priority 3.0.*

**OPT-SAV-001: The whole world is saved on the game thread in one frame**
Impact High (estimate) · Code-proven · DECIDE-NOW
- **Where:** `SaveSubsystem.cpp:318` (`captureSet`), `:427` (`addFileToJob`); `SaveFileIO.cpp:18`, `:27`.
- **How it happens:** When any player saves, the host (1) reads every world participant and every connected or held character, (2) turns each into bytes with `SaveGameToMemory`, (3) computes a CRC and (4) makes a second full copy of the bytes. All of this runs on the host's game thread in a single frame while the host plays and draws. Only the disk write goes to a worker. The world save grows without bound with building pieces. In co-op any player's save writes everyone's files, so saves are frequent. Size and time are not measured: no save can be written today. The spec requires one capture step, but does not require serialization on the game thread.
- **Fix:** keep the capture in one frame. Then serialize one file per frame on the game thread (snapshots held with `TStrongObjectPtr`) and do the CRC and copy on a worker. Option B: if no snapshot struct holds a `UObject` reference, serialize on the worker too.
- **Format does not change:** same file format, version and restore order.
- **Watch out:** a UObject freed while the job holds it; a level change in the middle of the job; SIM-SAVE-003 (fix first); do not hide SIM-SAVE-004 or K9 (saved-but-not-restored keys).
- **Check:** the 2,000-piece world with a guest connected (MEASURE_REQUEST section 2).

---

### BATCH 7: players, lists and projectiles

Order: FIX-16, FIX-17, FIX-18.

#### FIX-16: PlayerState rate and who gets vitals
*Effort large. Priority 2.0.*

**OPT-CLS-001: PlayerState replicates at 100 Hz, always relevant, with 11 components**
Impact Medium · Measured (1 to 2 guests) · DECIDE-NOW
- **Where:** `AwakenPlayerState.cpp:58` (`SetNetUpdateFrequency(100.0f)`).
- **How it happens:** Each player's PlayerState carries the ability system (Mixed mode) and 11 components (survival, equipment, inventory x3, life, identity, save participants). It is always relevant to everyone. 100 Hz is above the 60 fps frame rate, so the engine compares it for every guest on every host frame, with push model off. 8 PlayerStates x 7 guests = 56 checks per host frame. Measured: about 10 replicate calls per connection with 1 guest, 11.5 with 2; `ServerReplicateActors` 0.16 ms then 0.25 ms; host game thread +0.19 ms then +0.26 ms per guest. Estimate at 8 players: about 1 ms per frame for the player actors, about 40% of it PlayerStates. It grows with players squared.
- **Fix:** a data-driven rate (about 10 Hz) with a minimum of 2 Hz. Discrete changes already call `ForceNetUpdate`. Check every replicated property of the 11 components has a writer that forces an update (HP through the ability system: VERIFY).
- **You decide:** D5.

**OPT-STA-001: Stamina goes to everyone at 4 Hz while sprinting or regenerating**
Impact Low to Medium · Measured (rate) and Code-proven (bytes) · DECIDE-NOW
- **Where:** `AS_CoreVitals.cpp:39` to `:42`; writers `GE_Cost_Sprint.cpp:7` (period 0.25 s), `VitalsRegenComponent.cpp:173` (0.25 s).
- **How it happens:** While a player sprints, a periodic effect changes `currentStamina` four times a second. Regeneration does the same. The attribute set is a subobject of the PlayerState, so every change goes out on the next host frame to every guest. Measured: sprint from 100 to 0 took 33.2 s with 134 drain ticks; regen from 0 to 100 took 6.74 s with 29 ticks. With 8 players, up to 224 property updates per second. The spec (R08 7) sends stamina to everyone on purpose ("shared situational awareness"), but nothing in the code or specs reads another player's stamina: `Stats.StaminaChanged` is raised only on the owner's machine.
- **Fix:** `COND_OwnerOnly` for `currentStamina`. HP stays `COND_None`. Amend R08 7.
- **You decide:** D4. Check that no Blueprint reads another player's stamina.

**OPT-EQP-001: One armor durability change reruns the whole OnRep on every guest**
Impact Low · Measured and Code-proven · MEASURE-FIRST
- **Where:** `UEquipmentComponent.cpp:51`, `:154`, `:161`, `:191`.
- **How it happens:** Every attack that reaches a player's gear writes the durability of the top piece, then `ForceNetUpdate`. The array is a plain `TArray`, so only the changed element is sent, but every guest reruns the whole `OnRep_armorStack`: a recalculation with a catalog lookup per piece, two O(n x n) passes, and an `onEquipmentChanged` broadcast, for a durability-only change. The stack cap is 14. The comment justifying `ForceNetUpdate` ("a PlayerState replicates slowly by default") is out of date at 100 Hz.
- **Fix:** compare instance ids with the previous stack. If the same set and order, update durability only, no broadcast. Optionally a fast array keyed by instance id.

#### FIX-17: Wire format of growing lists and tags
*Effort large. Priority 0.67.*

**OPT-NET-001: Fast tag replication is off**
Impact Medium · Suspected · MEASURE-FIRST
- **Where:** `Config/DefaultGameplayTags.ini:8` (`FastReplication=False`).
- **How it happens:** With fast replication off, every replicated `FGameplayTag` (ability tags, life states, reasons, carriers, RPC arguments) may go over the wire as its name instead of a compact index. Not measured (bytes on the wire read about 0 in the CSV). Settle with a net trace.
- **Fix:** `FastReplication=True`. Every machine needs the same tag list; the join build-check already ensures that.

**OPT-CLS-003: Cut-tree list rebuilt and resent whole**
Impact Low to Medium · Code-proven · DECIDE-NOW
- **Where:** `CutTreesCarrierComponent.h:24`, `.cpp:19`; writer `HarvestSubsystemTrees.cpp:291` (`pushCutTrees`).
- **How it happens:** Every cut and every regrowth stage rebuilds a list from the whole map of tree records and replaces the replicated array, then forces a network update. Entries can change order (it comes from a map), so the array delta resends the tail. On every client `OnRep_cutTrees` builds a map of the old list and walks both lists. It is O(trees cut since the world began) on the host and every client, about 24 bytes per entry, and grows with time played. A late joiner is O(cut trees squared). Many trees regrow on the same day, which changes many entries at once.
- **Fix:** make it a fast array (`FFastArraySerializer`) with one entry per tree and `MarkItemDirty` per changed tree.
- **Watch out:** cut trees are saved through `Harvest.Trees`, not through this carrier, so no saved field changes. The restore row must push to the carrier after the records exist.

**OPT-PRG-001: Every unlock resends the whole set**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `ProgressionComponent.cpp:40`, `ProgressionComponent.h:50`.
- **How it happens:** The unlocked set is one `FGameplayTagContainer` on the GameState. A change sends the whole container. A late joiner gets the whole set at once. It grows with every unlock since the world began.
- **Fix:** with fast replication on, the delta is cheap. If the set grows to hundreds, use a fast array of tags.

#### FIX-18: Projectiles as launch data, not moving actors
*Effort medium. Priority 1.5.*

**OPT-CMB-002: Each arrow and thrown item is a replicated, ticking, 100 Hz actor**
Impact Low to Medium · Code-proven (thrown item settings Measured) · DECIDE-NOW
- **Where:** `AwakenProjectile.cpp:14` to `:17`, `:86`, `:123`, `:164`, `:180`; `AThrownItemActor.cpp:19` to `:21`.
- **How it happens:** Each arrow is a new replicated actor with a mesh component. The host sweeps it every frame, replicated movement goes to every guest at the engine default rate for up to 2 s of flight, then it is destroyed, and an arrow that did not break spawns a second actor (a loose arrow). No pool. Per arrow per guest: a channel open and close plus about 2 s of movement updates. At 10 arrows a second with 7 guests, 70 channels open per second (estimate). An arrow's flight is fully determined by origin, direction, speed, gravity and time, so the spec's own rule for moving things (send the start, let clients compute the rest) applies. Bullets are already host-only. The thrown item's measured net settings: `NetUpdateFrequency = 100`, movement replicated.
- **Fix:** arrows: host-only projectile (`bReplicates = false`), plus one unreliable launch message (quantized origin, direction, speed, server time, ammo id) to players in range. Each machine simulates a visual copy. The host still decides the hit. Pool the actors. Thrown items keep a replicated actor at 10 to 20 Hz.
- **Watch out:** a dropped packet means one arrow not drawn on that guest. No new Server RPC should be needed; if one is added, validate like the existing shot request.
- **You decide:** D9.

---

### BATCH 8: steady small costs

Needs SIM-CAM-001 for FIX-19. Order: FIX-20, FIX-19, FIX-21.

#### FIX-20: Log lines on repeating paths
*Effort medium. Priority 1.5.*

**OPT-NPC-001: A Log line every focus update at a held NPC**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `NPC_Base.cpp:146` to `:152` (`canInteract`).
- **How it happens:** When the host's own player looks at an NPC that a scene holds, the interaction focus timer (every 0.1 s) calls `canInteract`, which writes a `Log` line "Talk to ... refused: Busy" each time. That is 10 lines per second, which breaks the rule "nothing logs at Log level every frame" (Appendix C 23).
- **Fix:** change it to `Verbose`.

**OPT-CMB-003: Two Log lines and a string-built lookup per hit**
Impact Low · Measured (upper bound) · MEASURE-FIRST
- **Where:** `CombatComponentDamage.cpp:97`, `:186` to `:187`, `:272`; `CombatLibrary.cpp:60` to `:63`; `AS_CoreVitals.cpp:251`.
- **How it happens:** Every hit writes two `Log` lines (Stats and Combat), each building role and player id strings. `getDamageTypeRow` builds an `FName` from a string (a string is built and the name table searched), then `FindRow`, 2 to 3 times per hit. The self-test ran 25 damage events in about 35 ms, roughly 1 ms per event upper bound including logging in Development. Small per event, but fights have up to 28 characters. Survival drain and explosions take the same path.
- **Fix:** per-hit lines to `Verbose`. Build a `TMap<FGameplayTag, const FS_DamageTypeRow*>` once when the combat services load the table (use the real table from SIM-COMBAT-001's fix).
- **Watch out:** tests that look for these lines (SIM-TEST-001, SIM-CHK-001).

#### FIX-19: Cached lookups on hot paths
*Effort large. Priority 1.0.*

**OPT-STA-002: Component searches and a new effect spec per stamina or health tick**
Impact Low · Measured · MEASURE-FIRST
- **Where:** `AS_CoreVitals.cpp:270`, `:287`; `VitalsRegenComponent.cpp:79`, `:118`, `:137`, `:220`.
- **How it happens:** Every stamina or health write on the host runs `handleCurrentStamina`, which calls `FindComponentByClass` for the regen component, then `reevaluate`, which searches the survival component and, through `isHealthRegenEligible`, two more searches. Every tick also builds a new effect spec and runs the MMC capture. Measured: 0.109 ms per drain tick, 0.070 ms per regen tick, about 0.05 ms per frame with 8 players sprinting.
- **Fix:** cache both components as weak pointers at BeginPlay. `reevaluate` touches only the timer that can change. In the same edit, fix SIM-CAM-001: call `reevaluate()` before `raiseHPChanged`.

**OPT-LDS-002: Four or more walks of the whole object list per cover**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `LoadingScreenSubsystem.cpp:190` to `:207` (`findLayerHost`), callers `:219`, `:242`, `:510`, `:533`, `:323` to `:325`.
- **How it happens:** To find one local-player subsystem, `findLayerHost` iterates every `ULocalPlayerSubsystem` in the engine's object list. It is called when the cover is created, removed, recreated and for the failure widget. `finishLoading` runs on a gameplay frame, after the lift. The walk grows with everything loaded (pieces, items, bodies: no cap). Not run, because no cover class is set in the build. Whether `TObjectIterator` walks the global object array in 5.8 is VERIFY.
- **Fix:** use `GetGameInstance()->GetFirstGamePlayer()->GetSubsystem<ULocalUIManager>()`.

**OPT-UI-003: A settings slider drag fans out on every step**
Impact Low to Medium · Code-proven (step rate Suspected) · MEASURE-FIRST
- **Where:** `AwakenGameUserSettings.cpp:671` to `:726`; `LocalUIManager.cpp:479` to `:500`; `EnvironmentManager.cpp:79`; `EnvironmentManagerEffects.cpp:118` to `:138`; `AudioSubsystem.cpp:901`; `DisplayGradeSubsystem.cpp:48`.
- **How it happens:** Dragging a slider broadcasts "Settings changed" on each value step ("a slider being dragged: tell the others"). Every listener re-reads everything. The environment manager is found with a `TActorIterator` world search, applies every quality preset console variable, and writes a `Log` line "Quality preset %d applied". Audio re-applies five sound-class overrides. The display grade refreshes three material parameters. In co-op the host's world keeps running under the options screen. A Log line every frame while a slider moves breaks Appendix C 23. No slider widget exists, so the step rate is unproven.
- **Fix:** broadcast on release, cache the environment manager, re-apply quality variables only when the scalability level changed, log at `Verbose`. A live preview of the one dragged value is a UI-owner decision.

#### FIX-21: Footstep and squeeze traces: gate first
*Effort medium. Priority 2.0.*

**OPT-AUD-001: A footstep trace, water scan and spawn attempt for characters nobody can hear**
Impact Medium · Code-proven · MEASURE-FIRST
- **Where:** `AnimNotify_AwakenFootstep.cpp:7` to `:18`; `AudioSubsystemFootsteps.cpp:23` to `:69`; `AudioSubsystem.cpp:336` to `:401` (the Log at `:381` to `:384`).
- **How it happens:** Each footstep notify on every machine calls `playFootstep`, which scans every water body, then does a line trace for the surface, then tries to spawn a sound. A sound too far to hear returns null, and the code writes a `Log` line "startSound refused ... (or out of earshot)". Because every pose ticks (OPT-ANI-001), far characters' footsteps fire too. About 66 trace and spawn attempts per second per machine for 33 walking characters, with a Log line for each unheard one (Appendix C 23 fails). No animation exists yet, so no notify fires today.
- **Fix:** test listener distance against the attenuation radius before tracing. Reuse the movement component's floor hit and physical material (keep the trace as a fallback). Cache the water query once per move. Log refusals at `Verbose`.

**OPT-ANI-005: A capsule overlap on every move of every moving player**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `AwakenMovementComponent.cpp:513` to `:535`, `:985` to `:1034`.
- **How it happens:** Before every move, the squeeze check runs one capsule overlap ahead (two if the first does not fit, up to three while squeezing). It runs on the owner, on the host for each remote player's moves, and again on the owner for every replayed move after a correction. 8 moving players at about 60 moves per second is about 480 capsule overlaps per second on the host, in the open forest where no gap exists. No input could be driven, so it was not run.
- **Fix:** first do one cheap forward trace. Run the capsule probe only when it hits something low.

---

### BATCH 9: decision-gated structure

#### FIX-22: Placed-piece storage model
*Effort large. Priority 0.67 (but DECIDE-NOW: decide before more frameworks hang off the piece actor).*

**OPT-BLD-006: One replicated actor per placed piece, every piece in the world loaded**
Impact Medium · Suspected · DECIDE-NOW
- **Where:** `BuildingSubsystem.cpp:273` to `:317` (`isAreaLoaded` returns true, marked TEMPORARY BD25), `BuildingSubsystemSave.cpp:114` to `:120`; `BuildingPieceActor.cpp:22` to `:29`.
- **How it happens:** Each placed piece is its own replicated actor with its own Movable static mesh component and a `BlockAll` collision body. Until the planned world streaming exists, every piece of every base is loaded and gets a view at restore and placement. Sleeping removes the per-frame replication cost, so what remains grows with the world: a late joiner or a player coming within 150 m receives one actor channel per piece (about 100 to 150 bytes of initial data each; 2,000 pieces is about 250 KB for one joiner, estimate), and every machine holds one primitive and one physics body per piece in the renderer and physics scene. Several systems (transport, processing, crafting, grab, locks, Save Points) hang off the piece actor, so changing the model later is expensive. Not measured: no pieces could be placed.
- **Fix (option a, if D11 says so):** plain structural pieces as instances in one instanced mesh component per definition per area cell, owned by one replicated cell actor holding a fast array of piece records. Pieces with behaviour (stations, doors, lights, Save Points, ladders, containers) keep their own actor. Roll it out behind a per-definition `needsActor` switch. **Option (b):** keep actors, set a relevancy distance from data (D3), and check render cost in the editor.
- **Watch out:** the biggest change in the plan. Everything that assumes "a piece is an actor" breaks (traces returning an actor, casts, damage routing, interaction focus). Saves and restore order cannot be round-trip tested until K5 is fixed. The cell's array must be written through the wake helper too.
- **You decide:** D11 (measure placed pieces first) and D3.

---

### BATCH 10: editor-owned settings

#### FIX-23: Asset and editor-owned settings
*Effort medium. Priority 1.0. Needs editor work.*

**OPT-BLD-007: Every lit light piece is a shadow-casting dynamic point light**
Impact Medium (GPU) · Suspected · MEASURE-FIRST
- **Where:** `BuildingLightPieceActor.cpp:9` to `:13`, `:33` to `:40`.
- **How it happens:** Every campfire, lantern and furnace carries a Movable point light component. The code sets radius, intensity, colour and visibility but never `CastShadows`, so the engine default applies (shadows on; VERIFY in 5.8 and in any Blueprint subclass). Each shadowed point light renders its own shadow depths every frame it or something near it moves. The count has no cap: the player decides how many lights a base has. Not measured.
- **Fix:** `light->SetCastShadows(definition->lightCastsShadows);` with a new data field, default false. Decide per light type in the editor.

**OPT-BLD-008: Dynamic nav mesh rebuilds from building changes**
Impact Unclear · Suspected · MEASURE-FIRST
- **Where:** `Config/DefaultEngine.ini:272` to `:273` (`RuntimeGeneration=Dynamic`); `BuildingPieceActor.cpp:26` to `:28`, `BuildingDebrisActor.cpp:13` to `:15`, `:40`. No `SetCanEverAffectNavigation(false)` anywhere in Building, Spawn or Checkpoint.
- **How it happens:** With dynamic navigation, every placed piece, removed piece and collapse dirties nav tiles on the host that must be rebuilt. Debris bodies move for 8 s; whether a moving simulating body re-dirties the nav mesh is VERIFY. No test map has nav data, so the cost is unknown. The building spec asks for nav updates around placed and collapsed pieces while loaded (A104), which dynamic generation gives without code, at an unmeasured cost. Appendix C 25 (nav updates limited to loaded areas) is Unclear because no streaming exists.
- **Fix:** `SetCanEverAffectNavigation(false)` on debris. For pieces, take it from the definition (`affectsNavigation`): true for walls and floors, false for decor and lights. Decide in the editor whether "Dynamic Modifiers Only" is enough.
- **Watch out:** a piece that should block AI but is marked "does not affect navigation" lets enemies walk through it.
- **You decide:** shadows per light type, and which piece types affect navigation.

**Editor-side halves of other cards:** loose item and corpse physics sleep settings (FIX-4), Blueprint mesh settings not overriding the C++ defaults (FIX-10), thread-safe animation Blueprints (FIX-11), footstep attenuation radius (FIX-21).

---

## 6. Findings with no fix card (deferred)

Pick one up only when a measurement shows it matters, or when you are already in that file.

**OPT-GFL-001: Guest join restore hitch**
Impact Low · Measured · MEASURE-FIRST
- **Where:** `AwakenGameMode` to `GameFlowSubsystem`, `GameFlowSafeSpot.cpp:63`, `:92`.
- **How it happens:** For each joining guest the host picks a mesh, restores the character in one call, and finds a safe spot with one or two ground traces, each after a `TActorIterator<APawn>` over every pawn. Measured with an empty character: 16 ms from "Join request" to "Join succeeded" over 2 frames. A real character file adds deserialization (not measured: the dev door skips the real path).
- **Action:** leave it. It is one restore order by design. Revisit when a real character file through the real join path measures well above 16 ms.

**OPT-TIM-001: The group-sleep skip runs in one frame**
Impact Low · Measured · MEASURE-FIRST
- **Where:** `TimeSubsystemSleep.cpp:226` (`executeSkip`).
- **How it happens:** When everyone sleeps, every framework's "advance time" (lights, processing, weather, survival, harvest, spawn) runs synchronously in one host frame, then one day rollover per 05:00. Measured on an empty map: 2 ms for a skip, 6 ms for a 441-day dev jump. The fade hides it and only the host pays. Spec R12 3.7 asks for exactly this.
- **Action:** leave it. Revisit if a big base measures a skip frame that shows through the fade.

**OPT-TIM-002: The scheduler re-sorts on every add and scans every second**
Impact Low · Code-proven · MEASURE-FIRST
- **Where:** `TimeSubsystemScheduler.cpp:19`, `:26`, `:34`.
- **How it happens:** `scheduleAt` adds a timer and stable-sorts the whole list on every add. The 1 Hz clock scans the list. Cancelling is a linear remove. One timer exists per lit light and per processing station. Well under 0.1 ms at 1,000 lit lights (estimate).
- **Action:** leave it until lit lights reach many thousands (placed pieces have no cap).

**OPT-TIM-003: A day-0 late joiner never gets `Time.DayPassed`**
Impact Low (correctness, not a cost) · Measured · MEASURE-FIRST
- **Where:** `TimeSubsystem.cpp:202` to `:218`, `:282` to `:294`.
- **How it happens:** On a client join, the first clock step uses up a "first watch" flag before the calendar arrives. When the calendar arrives, only fields that differ from the default calendar raise their messages. On day 0 the day equals the default, so no `DayPassed` is raised. Any day N greater than 0 raises it. The spec (R12-IG15) says a joiner gets one fresh of each message, so the spec is right and the code is wrong.
- **Action:** give the calendar its own first-sync flag. A one-line fix to do with the next R12 edit.

**OPT-CAR-001: Carry meshes may miss PSO precaching**
Impact Low · Suspected · MEASURE-FIRST
- **Where:** `UCarryComponent.cpp:273` to `:277`.
- **How it happens:** The mesh in the hands is built locally with `NewObject<UStaticMeshComponent>` + `RegisterComponent`, and its mesh is set after registration. A component made at run time this way may skip PSO precaching. Not proven: the test character has no skeletal mesh and no carry sockets, so it is not known that the mesh was ever drawn.
- **Action:** FIX-7 preloads the meshes anyway. Confirm with `r.PSOPrecache.Validation 2` on the real character.

**OPT-DIF-001: A start-up `ensure` of 0.5 to 1.7 s (Development only)**
Impact Low · Measured · MEASURE-FIRST
- **Where:** `DifficultySubsystem.cpp:111`.
- **How it happens:** No difficulty profile assets exist and no scan rule exists for them (`Profiles loaded: 0 of 4`). The data check fails and calls `ensureMsgf(false)`, whose handler walks and symbolicates the stack on the game thread at every start. Measured 0.47 s, 0.573 s and 1.685 s in different runs. Not in Shipping. It also distorts every start measurement. A consequence of the same missing data: every survival meter is switched off.
- **Action:** create the four profiles (SIM-DIFF-001's fix) and the scan rule (FIX-1).

**OPT-VFX-002: No Niagara pooling**
Impact Low to Medium · Code-proven · MEASURE-FIRST
- **Where:** `VFXSubsystem.cpp:110` to `:117`.
- **How it happens:** Every effect request creates and registers a new `UNiagaraComponent` (`ENCPoolMethod::None`) and a temporary one destroys itself at the end, creating garbage. Footstep dust, hits and splashes spawn most often.
- **Action:** switch to `AutoRelease` pooling (one argument) once effects exist and a fight shows component churn in `stat Niagara` (VERIFY).

**OPT-UI-004: A full-screen post-process pass that is always on**
Impact Low to Medium (about 0.1 to 0.3 ms of GPU, estimate) · Code-proven · MEASURE-FIRST
- **Where:** `DisplayGradeSubsystem.cpp:18` to `:62`.
- **How it happens:** At world start the subsystem spawns an unbound post-process volume with the grade material blended in at weight 1. It stays on every frame on every machine, even when brightness, saturation and contrast are neutral, and also with HDR on, where the grade is forced neutral. No grade material exists yet, so nothing was measured.
- **Action:** when the material exists, set the blend weight to 0 (or remove the blendable) while the values are neutral or HDR is on.

**OPT-LOC-001: A localization lookup bound to a widget runs every frame**
Impact Low to Medium · Suspected · MEASURE-FIRST
- **Where:** `LocalizationService.cpp:248` to `:379`; `LocalizationBlueprintLibrary.h:14` to `:21`.
- **How it happens:** The C++ callers are all on events. But `getLocalizedText`, `formatLocalizedText` and `getLocalizedReason` are `BlueprintPure`. A UMG text binding (or a pure node in a widget Tick) that calls one runs the whole lookup and format every frame for every bound text, on every machine. No widget exists yet.
- **Action:** in widgets, set text once on the event. The string-table text re-resolves on a language change by itself. Check for such bindings in the editor (section 7).

The roughly 90 one-line deferred items from every session (quantizing `FS_HitReport`, `sweepMelee` sorting, array allocations in `getRegistered()`, debug timers and so on) are in `DEFERRED.md`. None needs work now.

---

## 7. Editor checks only you can do

None of these can be answered from code because the analysis cannot open `.uasset` files. Do them after the C++ fixes.

**Character meshes** (each one in the mesh pool, plus enemy, NPC, animal, corpse meshes)
- LOD count (1 means none), bones, triangles at LOD 0, material slots, morph targets.
- Textures at 4096 or 8192.
- Physics asset body count, cloth on or off.
- **Every mesh uses the one skeleton.**
- Feeds FIX-10, FIX-22.

**Animation Blueprints**
- Warn About Blueprint Usage on?
- Blueprint Thread Safe Update Animation used?
- Fast Path on every pin?
- Casts or "Get All Actors" in the graph?
- Feeds FIX-11.

**Mesh components in character Blueprints**
- Visibility Based Anim Tick Option, Update Rate Optimizations, Fixed Skel Bounds, budgeted class.
- **Check no Blueprint overrides the C++ defaults.**
- Feeds FIX-10.

**Notifies and montages**
- The footstep notify is `UAnimNotify_AwakenFootstep`.
- No notify decides gameplay.
- List notifies near the start of a clip (can be skipped on a listen server, UE-391029).
- Feeds FIX-21.

**Effects and materials**
- Niagara: fixed bounds, CPU or GPU, scalability settings, usage flags.
- Material static switch counts.
- The loading throbber must be a Slate Circular Throbber with no UMG animation track (Appendix C 20).
- Feeds FIX-7.

**Sound**
- Footstep attenuation max distance and concurrency.
- Preload ticked only for footsteps, hits and UI.
- Feeds FIX-21.

**UI Blueprints**
- Event Tick used? (it should not be)
- Property bindings, especially to localization functions (OPT-LOC-001).
- Looping UMG animations while hidden.
- Invalidation Boxes around the static HUD.
- Bag screen: how many 3D slots render at once.
- Cover widget: progress or hint text for a long cold start (FIX-6).
- Feeds FIX-7, FIX-6.

**Building pieces**
- Triangles, LODs, Nanite.
- **Collision simple or complex.** (Complex multiplies physics and the AI 50 m overlap.)
- Light Cast Shadows and radius (FIX-23).
- Can Ever Affect Navigation per piece type (FIX-23).
- Piece Blueprints with Event Tick or extra components.
- A `Debris` collision profile that ignores itself (FIX-12).

**Loose items and corpses**
- Simple collision, damping, sleep thresholds, corpse physics assets. A body that never sleeps never goes dormant (FIX-4).

**Project and shader settings**
- Gameplay Cue Notify Paths (the log says the whole `/Game/` folder is scanned at start-up).
- Game User Settings class (not set).
- Enhanced Input "Enable User Settings" (off).
- Asset Manager rules (FIX-1).
- DX11 + DX12 both targeted (D1).
- Shader permutation switches: sky atmosphere, skylight, point-light whole-scene shadows.
- PSO cache plan.
- Engine 5.8.3 vs 5.8.4.
- Nav `RuntimeGeneration` and whether "Dynamic Modifiers Only" is enough.
- World Partition loading range for the real forest map.

**Questions the fix cards need answered first**
- Does anything read another player's stamina? (FIX-16 / D4)
- Any Blueprint-replicated variable written without a forced update? (FIX-16 / D5)

---

## 8. What could not be measured

These findings are Code-proven or Suspected, not Measured. `MEASURE_REQUEST.md` has the exact setup and result tables.

- **Placed pieces, damage, demolish, collapse.**
  - Affects OPT-BLD-001, -002, -003, -006, OPT-AI-003, -004, OPT-ALL-001.
  - Reason: `Awaken.Build.Place` cannot aim on frame 0 from the console.
  - Needed: place by hand or with a blueprint on `TestMap_Building`.
- **Save and load of a big world.**
  - Affects OPT-SAV-001.
  - Reason: no save can be written (K5/K70) and the first level change crashes.
  - Needed: fix K5, SIM-AI-001, SIM-FLOW-002 first.
- **8 players.**
  - Affects the 8-player figures and every per-guest extrapolation.
  - Reason: 16 GB fits about 4 game instances.
  - Needed: a second PC.
- **Animation scenes A to D (33 characters).**
  - Affects OPT-ANI-001 (cost), -002, -008, OPT-AUD-001, OPT-CLS-004.
  - Reason: no skeletal mesh or animation Blueprint, mesh pool empty.
  - Needed: content.
- **AI with behaviour.**
  - Affects OPT-AI-002, -003, -004.
  - Reason: no StateTree asset.
  - Needed: a StateTree on the bandit profile.
- **A rendered guest's PSOs.**
  - Affects OPT-LDS-001 (guest side), OPT-ANI-004, OPT-UI-001.
  - Reason: two rendered windows on one PC crash the engine (UE-288175).
  - Needed: a second PC.
- **Bytes on the wire.**
  - Affects OPT-NET-001, -STA-001, -PRG-001, -EQP-001, -BLD-006, -CMB-002.
  - Reason: the CSV reads about 0.
  - Needed: `-trace=net -NetTrace=1`.
- **Projectiles and melee.** Reason: the attack input is unbound. Affects OPT-CMB-001, -002.
- **Transport lines, stations, trees.** Reason: nothing can be placed; no tree on test maps. Affects OPT-TRN-001, -002, OPT-HRV-002, OPT-CRF-001.
- **Effects, sounds, UI widgets.** Reason: no content. Affects OPT-VFX-001, -002, OPT-UI-001 to -004, OPT-LOC-001.
- **The real join and restore.** Reason: every join used the dev door (SIM-HAND-001). Affects OPT-GFL-001.
- **Nav mesh rebuilds.** Reason: no nav data on any test map. Affects OPT-BLD-008.

**The analysis can re-measure these by itself, without your help:**
- The W1 idle world with 0 to 3 guests (Batch 1).
- P5 cold and warm, and the cover runs (Batches 0 and 2).
- P3 near and far (Batches 3 and 4).
- The fall death (Batch 6).
- The sprint run (Batches 7 and 8).
- P4 piles (Batch 5).

Re-measuring after one fix batch takes about 30 to 45 minutes of machine time. The `MEASURE_REQUEST.md` tests take about 2 to 3 hours in one sitting, once content and Batch P exist.

---

## 9. Spec promises (Appendix C)

25 promises the specs make, checked against the code.
- **Pass (15):** 1, 2, 4, 6, 7, 8, 9, 10, 11, 14, 15, 16, 19, 21, 22.
- **Fail or partly (6):**
  - 3: pieces replicate once then sleep. Lines never sleep, and 4 writes hit sleeping pieces. Fixed by FIX-4, FIX-5.
  - 5: loose bodies sleep quickly with a low-rate position. Fixed by FIX-4.
  - 13: the host ticks a pose only when needed. Every mesh always ticks. Fixed by FIX-10.
  - 17: ragdoll never delays death. "Never delays" passes; there is no cap and no animation stop. Fixed by FIX-15.
  - 23: nothing logs at Log level every frame. Footsteps, slider drag, NPC focus. Fixed by FIX-19, FIX-20, FIX-21.
  - 24: bulk spawns go through a per-frame budget. Spawn passes (2 per frame, measured); collapse, blueprint completion, tree logs, station loss, heavy grants do not. Fixed by FIX-12.
- **Unclear (4):**
  - 12 (one skeleton): passes in code, no mesh asset exists.
  - 18 (cover lifts only when all gates open): gate logic passes, but Game Flow's three covers are not wired (`TODO_B16`).
  - 20 (throbber is Slate): passes in code, no widget asset exists.
  - 25 (nav limited to loaded areas): no streaming and no nav data yet.

---

## 10. Index: every finding and its card

Format: ID, short name, impact / certainty, class, then the card.

**Build and engine**
- OPT-ENG-001, engine 5.8.3 (want 5.8.4+): Medium, Code-proven, DECIDE-NOW → **FIX-2**
- OPT-ENG-002, no clean cook: High, Measured, DECIDE-NOW → **FIX-1**
- OPT-ENG-003, no game map cooked by default: Medium, Measured, DECIDE-NOW → **FIX-1**

**Foundations (O1)**
- OPT-SAV-001, whole save on game thread: High, Code-proven, DECIDE-NOW → **FIX-14**
- OPT-CLS-001, PlayerState 100 Hz: Medium, Measured, DECIDE-NOW → **FIX-16**
- OPT-CLS-002, sync mesh-pool load at join/death: Low–Med, Measured, MEASURE-FIRST → **FIX-7**
- OPT-GFL-001, join restore hitch: Low, Measured → **Deferred**
- OPT-CLS-003, cut-tree list resent whole: Low–Med, Code-proven, DECIDE-NOW → **FIX-17**
- OPT-SAV-002, Save Points never sleep: Low–Med, Code-proven, DECIDE-NOW → **FIX-4**
- OPT-NET-001, fast tag replication off: Medium, Suspected → **FIX-17**
- OPT-TIM-001, sleep-skip in one frame: Low, Measured → **Deferred**
- OPT-TIM-002, scheduler sort/scan: Low, Code-proven → **Deferred**
- OPT-CLS-004, player ragdoll no sleep/limit: Low, Suspected → **FIX-15**
- OPT-TIM-003, day-0 joiner misses DayPassed: Low, Measured → **Deferred**

**Character core (O2)**
- OPT-STA-001, stamina to everyone at 4 Hz: Low–Med → **FIX-16**
- OPT-STA-002, component searches per vitals tick: Low, Measured → **FIX-19**
- OPT-CMB-001, sync projectile/ammo loads: Low–Med → **FIX-7**
- OPT-CMB-002, arrows as 100 Hz actors: Low–Med → **FIX-18**
- OPT-CMB-003, per-hit logs and string lookup: Low, Measured → **FIX-20**
- OPT-EQP-001, armor OnRep rerun per hit: Low → **FIX-16**
- OPT-CAR-001, carry meshes may miss PSO: Low, Suspected → **Deferred**
- OPT-PRG-001, unlock set resent whole: Low → **FIX-17**
- OPT-ABL-001, sync ability class load: Low → **FIX-7**
- OPT-DIF-001, start-up difficulty `ensure`: Low, Measured → **Deferred**

**Items and economy (O3)**
- OPT-INV-001, loose items 100 Hz never dormant: High, Measured → **FIX-4**
- OPT-INV-002, piled items never sleep: Medium, Measured → **FIX-12**
- OPT-HRV-001, corpses never dormant: Low–Med, Measured → **FIX-4**
- OPT-TRN-001, lines never dormant: Medium, Code-proven → **FIX-4**
- OPT-HRV-002, sync tree/corpse class loads: Low–Med → **FIX-7**
- OPT-INV-003, bulk loose spawns: Low → **FIX-12**
- OPT-TRN-002, sync packet mesh load in Tick: Low → **FIX-7**
- OPT-CRF-001, station inUse written while dormant: Low → **FIX-5**

**World (O4)**
- OPT-BLD-001, collapse in one frame: Med–High → **FIX-12**
- OPT-BLD-002, demolish copies whole graph: Low–Med → **FIX-13**
- OPT-BLD-003, score change wakes whole region: Medium → **FIX-13**
- OPT-BLD-004, sync piece/class loads: Low–Med → **FIX-7**
- OPT-BLD-005, `movePiece` on dormant piece: Low → **FIX-5**
- OPT-BLD-006, one actor per placed piece: Medium, Suspected → **FIX-22**
- OPT-BLD-007, shadowed light per lit piece: Medium, Suspected → **FIX-23**
- OPT-BLD-008, dynamic nav rebuilds: Unclear, Suspected → **FIX-23**
- OPT-SPN-001, sync enemy class loads: Low–Med → **FIX-7**
- OPT-CHK-001, death bags never dormant: Low → **FIX-4**

**AI and interaction (O5)**
- OPT-AI-001, enemies keep 100 Hz at creation: Medium, Measured → **FIX-3**
- OPT-AI-002, sync path search per frame: High → **FIX-8**
- OPT-AI-003, 50 m overlap per attacker per frame: Med–High → **FIX-8**
- OPT-AI-004, re-plan per collapsed piece: Medium → **FIX-8**
- OPT-AI-005, far/Dormant AI keep all ticks: Medium, Measured → **FIX-10**
- OPT-AI-006, sync StateTree/dialogue loads: Low–Med → **FIX-7**
- OPT-INT-001, interaction lock written while dormant: Low, Suspected → **FIX-5**
- OPT-NPC-001, NPC prompt log at 10 Hz: Low → **FIX-20**

**Presentation (O6)**
- OPT-ANI-001, every mesh AlwaysTickPose: High, Measured → **FIX-10**
- OPT-ANI-002, AnimInstance per-frame searches: Medium → **FIX-11**
- OPT-ANI-003, uncached climb/weapon lookups: Low–Med → **FIX-11**
- OPT-ANI-004, sync item/armor/outfit loads: Medium → **FIX-7**
- OPT-ANI-005, squeeze capsule per move: Low–Med → **FIX-21**
- OPT-ANI-006, climbable occupant while dormant: Low → **FIX-5**
- OPT-ANI-007, fall death in movement tick (66.6 ms): Medium, Measured → **FIX-15**
- OPT-ANI-008, ragdoll keeps animating: Low → **FIX-15**
- OPT-AUD-001, footstep trace/log for unheard: Medium → **FIX-21**
- OPT-VFX-001, sync Niagara load: Medium → **FIX-7**
- OPT-VFX-002, no Niagara pooling: Low–Med → **Deferred**
- OPT-CEV-001, cosmetic listeners hash per event: Low → **FIX-9**

**UI and shell (O7)**
- OPT-LDS-001, no shaders-ready gate: Med–High, Measured → **FIX-6**
- OPT-UI-001, HUD/screens load sync, HUD after cover: Medium → **FIX-7**
- OPT-UI-002, UI assets not held: Low–Med, Suspected → **FIX-7**
- OPT-UI-003, slider drag fan-out: Low–Med → **FIX-19**
- OPT-UI-004, display-grade pass always on: Low–Med → **Deferred**
- OPT-LDS-002, `TObjectIterator` per cover: Low–Med → **FIX-19**
- OPT-LOC-001, localization function bound per frame: Low–Med, Suspected → **Deferred**

**Whole game (O8)**
- OPT-ALL-001, per-instance listener fan-out: Medium → **FIX-9**
- OPT-ALL-002, no relevance owner: High, Measured → **FIX-10**

---

*Source: the O0 to O9 reports in `OptReports/`. This file is a consolidation. The full evidence, code snippets, risks and verification steps for each card are in `FIX_PLAN.md`.*
