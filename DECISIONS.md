# Decisions

Source: `Findings_and_Fixes.md`, section 3 "Decisions only you can make".
Standing decision from that file: no cap on placed pieces and no cap on loose items.

Status: D1 to D12 decided (D3 numbers, the D5 rate, the D6 tier numbers, the D7 numbers, the D8 preview delay, the D9 numbers and the D10 time limit to be tested; D11 depends on a measurement). The items from `PROBLEMS_AND_ACTIONS.md` are decided, except two that wait for the editor (see the last section before the change log).

---

## D1. Keep DirectX 11?

**Decision: (a) Drop DX11. Target DX12 (SM6) only.**

- Every material compiles once instead of twice.
- One PSO cache instead of two.
- Players whose GPU supports only DX11 cannot run the game. Accepted.

**What changes (card FIX-2):**
- In `Config/DefaultEngine.ini`, remove `+D3D11TargetedShaderFormats=PCD3D_SM5`. Keep the SM6 line.
- Do this before any PSO cache is recorded.
- Re-cook once together with FIX-1 (engine 5.8.4+).
- D12 (engine version) is decided with D1 in OPT-ENG-001: update to 5.8.4 or later now (see D12).

---

## D2. How should a loose item, corpse or death bag replicate once it comes to rest?

**Decision: (a) Sleep, with a per-class fallback to (b) Low rate. Not decided as a split now.**

**Applies to:**
- Loose items (`ALooseItemActor`, OPT-INV-001)
- Corpses (`HarvestableCorpseActor`, OPT-HRV-001)
- Death bags (`DeathBagActor`, OPT-CHK-001)

**Does not apply to** (own cards): arrows and thrown items in flight (OPT-CMB-002), placed building pieces (D11, D3), PlayerState (OPT-CLS-001), enemies (OPT-AI-001).
Transport lines and Save Points get the same sleep fix in FIX-4, with no choice needed.

**Rule:**
- Default for all three classes is **Sleep**: dormant once the body rests, woken on pick-up, touch, push, harvest step, carry or resettle.
- While moving: about 10 Hz.
- Each class has a **rest mode** setting: `Sleep` or `LowRate`.
- Change a class to `LowRate` (2 to 5 Hz, never dormant) only if testing shows that class missing updates and the writes cannot be fixed quickly.
- Expected first candidate for the fallback: corpses, because harvest, pick-up and carry all change them while they rest.

**Lifetime (changed by the designer, 2026-12-09):**
- Loose items have **no lifetime**. `defaultLooseLifetimeSeconds` changes from 600 to 0. In `ALooseItemActor::setEntry` a lifetime of 0 means no `SetLifeSpan`, so this is a data change. No item definition sets `looseLifetimeSeconds`. The per-item override stays available for later.
- An item that nobody takes stays while the game runs. Checked in the specs (Framework v14): loose items are never saved (Doc00 section 9, Doc02 19.7, R13 3.5). So they are gone after the game is closed and a save is loaded, and a new game starts without them. Sleeping does not remove loose items (Doc02, designer-confirmed; Doc R01 was corrected). In the code the only removals are a full pick-up (`reduceQuantity`) and the old lifetime timer.
- This reverses an earlier designer decision: Doc02 19.7 says "the lifetimes stay" (Index A102, question 151).
- Applies to loose items (`ALooseItemActor`) only. Corpses (their own despawn timer), building debris (8 s) and bags (already never despawn) are not changed. Fallen logs and trunks land as loose items (heavy items, Doc B08 and R01 3.7 step 0), so they have no lifetime too (designer, 2026-12-09). Setting it: `defaultLooseLifetimeSeconds` = 0 and `looseLifetimeSeconds` = 0 on every item definition. An item with a value above 0 would still expire. The field stays for later.
- Cost: with no cap and no lifetime, the number of loose items only grows during a session. Sleep and the cull distance keep each item cheap, but the actor count, memory and save size are not bounded. This includes recovered pieces (D7) and loose arrows (D9). Loose objects also stay as data while their area is streamed out (Doc02 19.7), so they stay in memory too. Test with the P4 scene at a large count.
- **Spec amendments:** Doc02 19.7 ("each kind has a lifetime", "the lifetimes stay") and the rule 7 line in the full-bag section, Doc R01 (field `LooseLifetimeSeconds` and the resolved items about lifetimes), and the text about fallen logs in Doc02 19.7, B07 and B08.

**Requirements:**
- FIX-5 (wake-before-write helper) must land before FIX-4. Every write to a replicated value on these actors must wake first.
- Cull distance comes from D3 (open). Items and corpses were recommended at 50 to 80 m. It must not be shorter than a bow shot.

**Test (card FIX-4):** W1 scene with 1 to 3 guests. Today the host replication cost is 0.56, 0.81, 1.06 ms. Expect close to +0.05 ms per guest.

### Where the rest mode lives in the editor

Checked against the code (TheAwaken.zip). Both settings classes are `UDeveloperSettings` with `Config = Game, DefaultConfig`, so they appear in **Project Settings -> Game** and save to `DefaultGame.ini`. The checkpoint numbers are different: `UCheckpointSettings` holds only pointers, and every number lives on the data asset `UDA_CheckpointRules` (CD21).

**Chosen place:** the place where each class already keeps its numbers. One enum field per class, `Sleep` or `LowRate`:

| Class | Where | Field |
|---|---|---|
| Loose item | `UInventorySettings` (Project Settings -> Awaken Inventory), category "Loose Items" | `looseItemRestMode` |
| Corpse | `UHarvestSettings` (Project Settings -> Awaken Harvest), category "Corpse" | `corpseRestMode` |
| Death bag | `UDA_CheckpointRules` (the data asset), category "Bag" | `bagRestMode` |

Next to each field:
- `UHarvestSettings` already has `corpseNetUpdateFrequency` (10 Hz). Keep it as the moving rate. Add `corpseLowRateHz` for the `LowRate` fallback.
- `UInventorySettings` has no net values today. Add `looseItemMovingNetRate` (about 10 Hz) and `looseItemLowRateHz`.
- `UDA_CheckpointRules` gets `bagLowRateHz`. A bag only moves when resettled, so it needs no moving rate.
- The cull distance for all three comes from D3 (open).

The actor constructors read the field, so changing the mode needs no code change. `ALooseItemActor`'s constructor today sets only `bReplicates` and `SetReplicatingMovement(true)`, which matches the card.

**Why not one data asset for everything:** the decision is per class of object, so there is one value per class. A per-item-type override (an optional field on `UDA_ItemDefinition`) is only worth adding if one item type needs a different mode.

---

## D3. How far away do world objects stay visible to other players?

**Decision: (a) Per class from data, with an optional per-definition override. Numbers are starting values, to be confirmed by testing.**

**What it controls:** the net cull distance, meaning how far from a guest the server still sends an object. Past it the object does not exist on that guest's machine (it is not a lower LOD). The host always has everything. Server-side range checks (for example `pickupRange`) are not affected.

**Applies to:** replicated actors: loose items, corpses, death bags, placed building pieces, and player characters (fifth class, added later).
**Does not apply to:** trees and terrain. They exist on every machine, and render distance and LOD handle them. Only the cut-tree list replicates, with no distance.

**Starting values (all tuning data):**

| Class | Distance | Note |
|---|---|---|
| Loose items | 50 to 80 m | Must be above the longest bow shot (bow range still to check in combat settings). |
| Corpses | 50 to 80 m | |
| Death bags | to be set | |
| Placed pieces | 200 m start, up to 300 m or more | A base that pops in late is very visible. Confirm by testing on a weak PC in a dense forest area. |
| Player characters | to be set (300 m suggested as a test value) | Today most likely the 150 m engine default (no code sets it; not yet confirmed in the editor). Players move constantly and never sleep, so a longer distance costs the host movement updates for every player to every guest all the time. Test with 8 players. |

**Where it lives:**
- Class default: next to the D2 fields (`UInventorySettings`, `UHarvestSettings`, `UDA_CheckpointRules`, `UBuildingSettings` for pieces). For player characters the settings class is not chosen yet.
- Per-item override: an optional field on the item definition (`UDA_ItemDefinition`, category "Loose"), where **0 = use the class default**. This is the same pattern as the existing `looseLifetimeSeconds`. `ALooseItemActor::setEntry` already looks up the definition right after the spawn, so it can set the actor's cull distance there.
- Use overrides only for exceptions (for example a very large item). The class default does the rest.

**Rules for overrides (keep these in mind when editing assets):**
1. **Keep overrides rare.** If every asset gets its own number, you can't tell later which values were tested and which were guessed. Use an override only for an exception. The class default does the rest.
2. **An override must not go below the safe minimum.** For loose items the minimum is the longest bow shot (bow range still to check in combat settings), so even a small item must not be set shorter than a bow shot. Otherwise an item you are aiming at can be hidden. This is a rule for whoever sets the values. It is not enforced in code yet. Whether to add a minimum clamp is not decided.

**Open points:**
- Player characters: confirm in the editor that they use 150 m today, then choose the settings class for their distance. A per-player or per-viewer distance (one player sees farther than another) is not planned; it needs custom per-connection relevancy code.
- Whether to add a host-side distance scale (1x, 1.5x, 2x) for stronger hosts. Not decided. A per-player setting is not planned.
- Minimum CPU and GPU for 200 m is not known. Test with a large base in a dense forest on a weak PC. Environment cost is separate from these numbers.

---

## D4. Who gets stamina?

**Decision: (a), widened. Stamina and HP go to their owner only.**

- Each player sees only their own stats, on their own HUD. There is no widget for other players' stats, so no one needs another player's HP or stamina.
- This is wider than option (a) in the findings file, which kept HP for everyone. Decided by the project owner: no widget shows other players' stats.
- Today `currentHP`, `maxHP`, `currentStamina` and `maxStamina` are all `COND_None` (`AS_CoreVitals.cpp`), so every guest receives them for every player. Stamina changes about 4 times per second while sprinting or regenerating (OPT-STA-001). HP changes on every hit.

**What changes (card FIX-16):**
- Set `COND_OwnerOnly` for `currentHP`, `maxHP`, `currentStamina` and `maxStamina`.
- Amend spec R08 7, which today says HP and stamina go to everyone.
- The findings file said HP stays `COND_None`. That line in OPT-STA-001 and FIX-16 must be updated to match.

**Still to check before committing:**
1. Life state (alive, downed, dead) is a separate value in the life component. Other players still need it. Do not make it owner-only.
2. That no Blueprint or widget reads another player's HP or stamina (name plate, health bar over a head, spectator view, downed-player prompt). In the C++ code, `Stats.StaminaChanged` is raised only on the owner's machine, but Blueprints were not searched.
3. Anything on a guest that reacts to another player being hit (hit reaction, sound) must use an event, not the HP value.

**Effect on D5:** the warning "a teammate's HP bar may lag up to 0.1 s" no longer applies, because no teammate HP bar exists.

**Later option:** if a UI ever shows teammates' stats (for example a tired icon), send one coarse byte instead of the full value.

---

## D5. PlayerState update rate

**Decision: (b) 30 Hz to start, with a forced update on each discrete change. Lower toward 10 Hz after testing.**

- Today the rate is 100 Hz (`AwakenPlayerState.cpp:58`). That is above the 60 fps frame rate, so every PlayerState is checked for every guest on every host frame. With 8 players that is 56 checks per frame (OPT-CLS-001).
- This is a co-op survival game, not a competitive one, so a delay of a few hundredths of a second on a teammate's state is not noticeable.
- 30 Hz is the safe start: a value that changes without a forced update arrives at most about 0.03 s late.
- The rate is a data value, so changing it needs no recompile. Move toward 10 Hz (option a) once testing shows nothing arrives late.

**Rules:**
- Rate in data, starting at 30 Hz. Minimum rate 2 Hz, so nothing goes stale.
- Discrete changes (a hit, equip, life state) already call `ForceNetUpdate` and stay immediate.

**What changes (card FIX-16):**
- Replace `SetNetUpdateFrequency(100.0f)` with the data-driven rate.

**Still to check before committing:**
- That every replicated property of the 11 PlayerState components (survival, equipment, inventory x3, life, identity, save participants) has a writer that forces an update. HP through the ability system was marked VERIFY, but D4 made HP owner-only, so the check matters most for the other components.

**Effect of D4:** the warning "a teammate's HP bar may lag up to 0.1 s" no longer applies, because no teammate HP bar exists.

---

## D6. How far away may characters skip work?

**Decision: (a) A relevance tier per character, from data. All numbers are starting values, to be tested.**

**What it controls:** how much work a machine does for a character that is far away or not in view (animation, AI thinking, movement ticks). It does not remove the character. The character still exists and its position still updates. Network distance (whether the character exists on a guest's machine at all) is D3, not D6.

**Today (OPT-ALL-002, OPT-AI-005, OPT-ANI-001):**
- Every character does the same work whether it is near or 283 m away, on screen or not. Measured: 200 Dormant bandits 283 m away still cost 1.30 ms of `CharacterMovement` and 831 ticks, the same as near. Far AI keep all their ticks, about 10 us per far AI per frame.
- Every pose is worked out every frame on every machine. Estimate once animation exists: 1 to 4 ms per machine for 41 meshes.
- The AI, audio and name-tag systems each compute their own distances to players.

**Design:**
1. **One relevance owner** (`URelevanceSubsystem` in the card, FIX-10). One timer at a data rate (for example 0.25 s) assigns each registered character a tier from its distance to the players. The AI, audio and name-tag systems read this result instead of computing their own.
2. **A tier table in data.** The existing AI table (`hostileTierSettings`, `friendlyTierSettings` in `UAINPCSettings`, struct `FS_TierSettings`) already has `maxDistanceCm`, `perceptionEnabled`, `stateTreeTickInterval`, `movementAllowed` and `netUpdateFrequency`. New columns per tier:
   - pose update rate (every frame, every Nth frame, or not at all)
   - skip the pose when not drawn
   - actor and controller tick interval
   - movement component tick interval (off for Dormant)
   - footstep events on or off
3. **The table becomes project-wide.** Players, enemies, NPCs and corpses read it. Player characters get their own rows, so another player never freezes at a distance. Hostile and friendly AI keep their own rows.

**Example (starting values only):**

| Tier | Up to | Pose rate | AI think | Movement tick | Footsteps |
|---|---|---|---|---|---|
| Near | 40 m | every frame | every frame | every frame | on |
| Mid | 100 m | every 2nd frame | 0.1 s | every frame | on |
| Far | 200 m | every 6th frame | 0.5 s | 0.1 s | off |
| Dormant | beyond | not at all | none | off | off |

**Where it lives (proposed):** a settings class like the AI table today (Project Settings, saved in the ini), since it is one project-wide table. Not final.

**Rules and checks:**
- A character not in view skips its pose. A character in view but far uses a lower rate. When it comes closer, the rate rises again. Far characters can look a little choppy.
- Montages (for example attacks) can keep ticking while the rest of the pose is skipped.
- Footstep sounds come from animation events. A skipped pose fires none, so a character behind you could go silent. Check with the footstep radius (FIX-21). Sounds that matter must not depend on a skipped pose.
- The analysis found no host gameplay waits for an animation event, so the "host must always animate" list can be empty. Host gameplay must never read a bone of an off-screen character. A listen host only renders its own view.
- A Blueprint can override the C++ mesh defaults. Check in the editor.
- The local player's own body stays at full rate (set on possess).
- Dead NPCs need a row or removal from the tier table (today they keep perception and memory timers).

**Cards:** FIX-10 (relevance value per actor), FIX-11 (animation C++ base). Order: FIX-11 first, then FIX-10.

## D7. How a collapse is shown

**Decision: (a) Take pieces down over several frames (16 per frame), show debris locally on each machine, and let some piece types give their materials back as real loose items.**

**What it controls:** how a base collapse is carried out and shown. Card FIX-12 (OPT-BLD-001). It does not change which pieces fall. The support recompute (256 nodes per frame) stays as it is.

**Today (OPT-BLD-001, checked in `BuildingSubsystemIntegrity.cpp` and `BuildingDebrisActor.cpp`):**
- `tickIntegrity` calls `takeDownPiece` for the whole fallen batch in one frame. Per piece: station release, contents dropped as loose items, a box overlap with debris damage, line removal, light timer, record unregistered, actor removed, a replicated `ABuildingDebrisActor` spawned, a message, a cosmetic event, a Log line.
- The debris actor replicates only its creation (`definitionId` and `startImpulse` are `COND_InitialOnly`, movement replication is off). Each machine already simulates the fall itself, so the cost is the channel open per guest, not the movement.
- Debris collision profile is `PhysicsActor`, so debris can collide with each other and may shove players. Lifetime 8 s.
- A collapsed or destroyed piece gives **no refund** (enum comment on `E_PieceRemovalReason`). Only its stored contents drop.

**Rules:**
1. **Pace.** `takedownsPerFrame` in `UBuildingSettings` (category "Collapse"), **starting value 16**, data. 200 pieces take 13 frames, about 0.2 s at 60 fps. Takedown goes in cascade-level order. The cost per frame becomes the cost of 16 pieces instead of 200.
2. **Records at once, views over frames.** The whole batch's records are unregistered in one step, so the support graph and the building truth are never half-collapsed. Actor removal, debris, damage, messages and logs are queued and run 16 pieces per frame. The next cascade level queues behind the current one.
3. **Debris is local, not replicated.** Each machine spawns its own debris. `ABuildingDebrisActor` stops replicating (`bReplicates = false`) and is spawned from the collapse cosmetic event. That event today carries only a location (tag, location, instigator id, magnitude), so it needs the piece definition id and the impulse. Check that the cosmetic event struct can carry them.
4. **Debris collision.** A new collision profile `BuildingDebris`, set in `collapseCollisionProfile`: collides with the world, **ignores Pawn and other debris**. Debris never shoves a player, and debris on one machine never blocks another player's predicted movement. Needs the profile created in the editor.
5. **Damage stays host-side.** The box overlap and damage event (`applyDebrisDamage`) stay on the host. Debris on guests is only the visual.
6. **Debris far from the viewer is skipped.** A machine spawns no debris for a piece farther than a data distance from the local player. The piece still goes. Distance to be set by testing, same idea as the D6 tiers.
7. **Debris lifetime stays data** (`debrisLifetimeSeconds`, 8 s today). 30 s was given as an example. It costs physics on every machine for the whole time, so test before raising it. Fading and shrinking the debris near the end is an option.
8. **Build requests during a collapse.** While the queue drains, the host refuses build requests with an existing fail reason, and the client can retry. `flushIntegrity()` must not force the queue through in one frame.

**Collapse recovery (new behaviour):**
- Some pieces give their **materials** back as real loose items when they collapse. **Confirmed by the designer: materials come back, not the piece itself.** Example: a wooden wall that cost 4 planks drops up to 4 planks as loose items. The player picks them up and can build anything with them. The wall is gone and cannot be placed again as it was.
- The piece itself does **not** return. There is no item per piece type, no way to place a fallen piece back, and no durability or blueprint link to carry over. That bigger design was considered and not chosen.
- New fields on `UDA_BuildingPieceDefinition` (category "Structure", next to `debrisDamage`):
  - `collapseOutcome`: `Break` (default) or `Recover`.
  - `collapseRecoverPercent`: how much comes back. Used only for `Recover`.
- A piece that is **Destroyed** (durability zero: axe, monster) is always `Break`, whatever its definition says. Demolish keeps its refund into the player's inventory. Removed gives nothing.
- In `takeDownPiece`, for `Collapsed` + `Recover`: work out the materials with the existing refund functions (`computeRefund`, `computeStructureRefund`) and spawn them with `spawnLooseItem` at the piece position. **One loose item per material line, with a count**, not one actor per unit. They are spawned in the same queued step as the piece, so they share the 16 per frame limit, with spread spawn points.
- **Recover must never beat demolish.** The returned amount is at most the demolish refund. Blueprint-built structures return at most `blueprintRefundFraction` (50%).
- A `Recover` piece also spawns its local debris.
- Recovered items follow D2: they sleep once they rest, and by D2 they have no lifetime. They stay until a player picks them up.

**Still to check before committing:**
1. That the cosmetic event can carry the definition id and impulse (rule 3).
2. Whether the structure refund ledger (`computeStructureRefund`) must record a collapse recovery.
3. That no Blueprint or test reads `ABuildingDebrisActor` as a replicated actor.

**Spec amendments:** B01 3.6 and the `Collapsed` comment in `E_PieceRemovalReason` ("no refund") change for `Recover` pieces. B01 10.3 (debris) changes for local debris.

**Cards:** FIX-12. Affects FIX-9 (the message per piece is now spread over frames), FIX-8 (AI re-plan listens to the same messages).

## D8. Integrity score on clients

**Decision: (a) Replicate only the state (Stable or Strained). The score stays on the host. The build preview asks the host for a score when needed.**

**What it controls:** what the host tells guests about how well supported each piece is. Card FIX-13 (OPT-BLD-003). It does not change how support is computed, which pieces fall, or the host's check of every placement.

**Today (OPT-BLD-003):**
- Every piece replicates its integrity score to everyone.
- When a recompute finishes, every piece whose score changed gets `setIntegrity`, which wakes it (`FlushNetDormancy`), restarts its 2 s sleep timer and sends the new float.
- Remove or add one low piece in a large base and every piece above it wakes, for every guest.
- Only `integrityState` (Stable or Strained) has a visible effect on other machines. The score is read on clients only by the build preview and a debug view.

**Rules:**
1. **State only on the wire.** A piece wakes and replicates only when `integrityState` changes. The score stays in the host record and is no longer replicated.
2. **Preview asks the host.** When the build preview needs a score, the client sends an owner-only request to the host, range-checked like the other build requests, and the host answers.
3. **Accepted delay.** A guest's preview support estimate arrives about 100 ms (0.1 s, an estimate that follows the guest's ping) after the host's. The preview ghost still moves with the mouse at once. The host player sees no delay.
4. **Placement is unchanged.** The host still checks every real placement, so the delay can only affect what the preview shows, never what gets built.

**Still to check before committing:**
1. What exactly the preview shows from the score (colour, strength estimate), and that other preview checks (for example a blocked spot) do not need the host and stay instant.
2. What the debug view does without the score on clients (host-only, or asks the host).
3. That nothing else on clients reads the replicated score.

**Spec amendments:** B01 sections 4 and 12 (they say the score goes to everyone) change to state-only replication plus the preview request.

**Cards:** FIX-13. The same card also covers OPT-BLD-002 (demolish copies the whole support graph).

## D9. How arrows and thrown items reach other players

**Decision: (a) for arrows, (b) for thrown items.** Arrows: the host sends launch data once and each machine draws the flight. Thrown items: keep a replicated actor at 10 to 20 Hz.

**What it controls:** how other players see an arrow or a thrown item in flight. Card FIX-18 (OPT-CMB-002). It does not change who decides a hit: the host does. Bullets are already host-only and do not change.

**Today (OPT-CMB-002, checked in `AwakenProjectile.cpp`):**
- Each arrow is a replicated actor (`bReplicates = true`, movement replicated). The host moves it every tick and sweeps from the previous position to the new one.
- The flight ends only by range: the arrow is destroyed when it has travelled `arrowLongestRange` (12000 cm by default, 6000 cm/s, so 2 s). The safety lifespan is range / speed + 5 s. An arrow that reaches its range without a hit is destroyed and drops nothing.
- On a hit, `impact` applies the damage, then `dropArrow` rolls `arrowBreakChance` (0.15 by default). If it survives, the host spawns a loose arrow at the impact point with `spawnLooseItem`. If it breaks, nothing drops and nothing is shown.
- Thrown items (`AThrownItemActor`): `NetUpdateFrequency = 100`, movement replicated.

**Rules (arrows):**
1. **Launch data, not a moving actor.** The host's arrow stops replicating (`bReplicates = false`) and is pooled. At launch the host sends one unreliable message: quantized origin, direction, speed, server time, ammo id. Each machine simulates a visual copy of the flight. The host still decides the hit.
2. **The message goes to all connected players.** Not only players near the shooter, because a long flight can end near a player who was far from the shooter. A machine draws the copy only while it is near the local player.
3. **No range limit.** An arrow flies until it touches and hits something, however far it goes. `arrowLongestRange` is no longer used for arrows (bullets keep `bulletLongestRange`). Example: an arrow shot from a high mountain flies the whole way down.
4. **A guest's copy stops at the first hit.** Each guest does its own cheap sweep for its copy, or the host sends a short "stopped here" cosmetic message. To be chosen when it is written (see the checks).
5. **Safety net.** Without a range an arrow could fly forever (over the void, or into an area with no collision). The world kill height destroys it, and a long hard time limit in the tuning data ends any arrow that never hits anything. The value is 600 s (10 minutes), chosen by the designer (data, `arrowMaxFlightSeconds`, to be tested). It is not a gameplay range, and a normal shot lands long before it. The host ends the arrow and tells guests, because a guest's copy cannot predict it.
6. **Break chance on a hit.** `arrowBreakChance` is the chance, rolled on every hit whatever the distance flown. 10% to start (data, today 15%). A hit that survives spawns the loose arrow at the impact point, as today.
7. **A broken arrow is shown for 10 s.** When the roll breaks the arrow, a broken arrow stays at the impact point for 10 s (data, `brokenArrowLifetimeSeconds`) and then disappears. It cannot be picked up. It is local, not replicated: each machine spawns it from the cosmetic event, like the D7 debris, so it costs no network traffic. The cosmetic event must carry that the arrow broke, the impact point and the ammo id.
8. **The loose arrow follows the loose-item rules.** It spawns on the host from the real arrow, never from a guest's copy. It follows D2: it sleeps once it rests, and it has no lifetime, so it stays until a player picks it up. D9 adds no lifetime of its own.
9. **A lost message** means one arrow is not drawn on that guest. The hit, the damage and the loose arrow are not affected.

**Rules (thrown items):** keep the replicated actor, lower the rate to 10 to 20 Hz, with the movement as today. They bounce and land, so their path cannot be computed from the start.

**Still to check before committing:**
1. That the cosmetic event can carry the arrow data and the broke / impact point (same check as D7 rule 3).
2. That guests can read the arrow speed, gravity and hit radius (`DA_CombatTuning`), so a copy matches the host's arrow.
3. Whether a guest sweep or a host "stopped here" message stops the copy (rule 4).
4. That water, foliage and other terrain have collision on a channel the sweep checks (Pawn, WorldStatic, WorldDynamic, PhysicsBody), or an arrow passes through them.
5. Streaming (Doc02 18.1): an arrow flying into an area that is not loaded has nothing to hit there.
6. That no Blueprint or test reads `AAwakenProjectile` as a replicated actor.

**Spec amendments:** R03 3.4 and 3.4a (an arrow replicates, and the arrow's longest range) change to launch data, no range limit for arrows, and the broken arrow display.

**Cards:** FIX-18. OPT-CMB-001 (the projectile class and ammo meshes load at the first shot) stays on FIX-7.

## D10. How long may the loading cover wait for shaders?

**Decision: (a) Soft gate. The cover waits for shader precaching, or for a time limit from data, and then lifts anyway. The load never fails because of this gate.**

**What it controls:** whether the loading cover stays up while the graphics card's pipeline state objects (PSOs, the compiled shaders) are built. Card FIX-6 (OPT-LDS-001).

**Today (OPT-LDS-001, measured):**
- The cover opens for five gates: map loaded, save restored, pawn ready, character restored, ground ready, plus world state received for a join. None checks PSOs.
- Cold run on an almost empty map: 65 PSO misses while the cover was up. The cover lifted 0.37 s after it was shown. Two frames after `Loading.Finished`, 10 more compute PSOs missed: 333 ms of creation and a 52 ms frame. 8 more graphics PSOs missed at the first frame of the spawned world.
- Warm run: the same misses, but the creation time drops to 42 ms. So the cold cost is compile time the cover could absorb.
- Each machine builds its own PSOs. The host has no cover when a guest joins, so the host's new PSOs still compile during play.

**Rules:**
1. **A `ShadersReady` gate** is added to every reason's gate list (`AwakenLoadingSettings.cpp`, `LoadingScreenSubsystem.cpp`).
2. **It opens** when PSO precaching and the FIX-7 preload are done, or when the time limit passes.
3. **The time limit is a data value.** 10 s is only an example from the analysis. The value is set by testing.
4. **Never fail the load from this gate.** When the time limit passes, the cover lifts. It cannot lead to the failure screen of SIM-LOAD-002 (failure buttons that do nothing).
5. **Later:** record a PSO cache and enable the D3D12 PSO disk cache (off today). Both need a VERIFY in 5.8. Do not record a cache before FIX-1 and FIX-2.

**Still to check before committing:**
1. The names of the precache counters (engine internals, VERIFY in 5.8).
2. That a counter which never reaches 0 only holds the cover until the time limit.
3. That the time limit also applies to a guest joining (the gate list with world state received).

**Test (card FIX-6):** a cold run on the same map. Expect the PSO misses under the cover to drop, and no 333 ms or 52 ms frame after `Loading.Finished`.

**Spec amendments:** Doc B16 (the gate list and when the cover lifts).

**Cards:** FIX-6. It depends on FIX-7 (the preload).

## D11. How placed pieces are stored

**Decision: measure placed pieces first (the recommendation). If 2,000 pieces cost more than a few ms of host time or a 250 KB join burst, choose (a) together with the planned world streaming (Doc02 18.1). If the result is below that, the pieces stay as they are (c), to be confirmed at the test.**

**Measured (2026-12-11, `OptReports/FIX22_PIECE_STORAGE_MEASURE.md`): (c) by the thresholds.** 2,000 pieces, one guest: join burst 234 to 238 KB (117 B per piece, just under 250 KB). Host +0.01 to +0.13 ms per frame with the pieces dormant near the guest, +0.9 to +1.2 ms while they are far from a guest (a piece a guest has never seen is checked every frame; about 0.5 ms per 1,000 pieces). Both grow in a straight line: 4,000 pieces gave 447 KB and +2.3 ms. Pieces stay one actor per piece. Confirm at the test. Follow-up inside (c): piece update rate from data (1 Hz halved the far cost).

**What it controls:** how every placed building piece exists in the game. Card FIX-22 (OPT-BLD-006), Batch 9. The findings mark it DECIDE-NOW: decide before more frameworks hang off the piece actor. It does not change the no-cap decision on placed pieces.

**Today (OPT-BLD-006, suspected, not measured):**
- Each placed piece is its own replicated actor with its own Movable static mesh component and a `BlockAll` collision body.
- Until the planned world streaming exists, every piece of every base is loaded (`isAreaLoaded` returns true, marked TEMPORARY BD25) and each gets a view at restore and placement.
- Sleeping removes the per-frame replication cost. What remains grows with the world: a late joiner, or a player coming within 150 m, receives one actor channel per piece (about 100 to 150 bytes of initial data each; 2,000 pieces is about 250 KB for one joiner, an estimate). Every machine also holds one primitive and one physics body per piece.

**The options:**
- **(a)** Keep actors only for pieces with behaviour (stations, doors, lights, Save Points, ladders, containers). Draw plain structural pieces as instances, in one instanced mesh component per definition per area cell, owned by one replicated cell actor that holds a fast array of piece records.
- **(b)** Keep one actor per piece and add a relevancy distance from data (D3), then check render cost in the editor.
- **(c)** Keep it as it is.

**Rules:**
1. **Measure first**, in the editor, with the P1 scene (placed pieces): host cost with 2,000 pieces, and the join burst for one joiner. The thresholds are the ones above.
2. **If the thresholds are exceeded, (a).** Rolled out behind a per-definition `needsActor` switch. The cell's array is written through the wake helper (FIX-5) too.
3. **Measure early.** Decide before more frameworks depend on "a piece is an actor".

**Watch out:** (a) is the biggest change in the plan. Everything that assumes "a piece is an actor" breaks (traces returning an actor, casts, damage routing, interaction focus). Saves and restore order cannot be round-trip tested until K5 is fixed.

**Cards:** FIX-22. It connects to D3 (the cull distance for pieces).

---

## D12. When to update the engine to 5.8.4 or later

**Decision: (a) Update now.**

**What it controls:** the engine version. Card FIX-2 (OPT-ENG-001, code-proven). The project is on 5.8.3, and its own guide wants 5.8.4 or later.

**Why now:**
- 5.8.0 changed how shaders are hashed, which broke the bundled-cache cook. A listen-server problem where animation events can be missed is tracked as UE-391029. Whether 5.8.4 fixes either is a VERIFY.
- An engine change re-cooks everything and invalidates any recorded PSO cache. No cache is recorded yet, so now is the cheap time. D10 says to record one later.

**What changes (card FIX-2):**
1. Install 5.8.4 or later and update `EngineAssociation`.
2. Bump `IncludeOrderVersion` from `Unreal5_6`.
3. Remove `+D3D11TargetedShaderFormats=PCD3D_SM5` (D1 dropped DX11). Keep the SM6 line.
4. Re-cook once together with FIX-1.

**Watch out:** an engine patch can change things the code relies on: whether `ForceNetUpdate` wakes a sleeping actor (D2 and FIX-5 depend on this), and the curve API for SIM-ENV-001. Re-run every `Awaken.*` test after the update.

---

## Deferred until the editor is built

**Decided (2026-12-10, from `PROBLEMS_AND_ACTIONS.md`):**
- **Maps:** `MainMenu` is the menu level and `GameLevel` is the game level. `gameLevel` is `GameLevel`, `mainMenuLevel` and `GameDefaultMap` are `MainMenu`, and both maps go into `MapsToCook` (SIM-FLOW-002, OPT-ENG-003).
- **Launch platform:** the game is released on Steam and on Epic Games. Both auth providers must be implemented (K11, a release blocker for co-op).
- **Dev door (SIM-HAND-001):** keep it for everyday co-op testing, but default `Awaken.Handshake.DevAdmitAll` to 0, and give the dev guest a stable id so rejoin and per-player Character files can be tested.
- **Spoil times (SIM-INV-001):** R12 is registered as `IBPI_GameClock`, so there is one clock. No conversion step: no real save can be written today, so no stub-clock spoil times exist. A test save that has some would be accepted as it is, and its food would spoil at once.
- **Carried items (K23):** they stay unsaved, as Doc B07 3.5 already says (designer-confirmed, Index A93). No warning.
- **Host handover (K7):** in scope. The copy functions of Doc B20 3.10 must be built, not removed.
- **Difficulty profiles (SIM-DIFF-001):** create the four profiles with the starting values already confirmed in Doc B13 3.6 (enemy health, damage and count multipliers, guard counts 2, 3 and 4). `LateGameSpawnDayShift` starts at 0 on every difficulty, as a placeholder tuned in playtest (Doc R14, Index A112). Nothing is open here.

The designer (2026-12-10): nothing has been built in the editor yet (only the UI, on a different computer than the one that was tested), so the rest are decided when the editor work starts.
- Shadows per light type, and which piece types affect navigation (OPT-BLD-007, OPT-BLD-008).
- The loose-item cull distance minimum in D3, which was to stay above the longest bow shot. With D9 an arrow has no range limit, so a different minimum is needed.

---

## Change log

**Fixed: where the death bag setting lives.**
- Wrong: the first version put `DeathBagRestMode` in "the checkpoint settings class" and said all three settings were in Project Settings.
- Old text: `| Death bag | checkpoint settings class | DeathBagRestMode (Sleep / LowRate) |`
- New text: `| Death bag | UDA_CheckpointRules (the data asset), category "Bag" | bagRestMode |`
- Reason: `UCheckpointSettings` holds only pointers; every number is on `UDA_CheckpointRules`.

**Fixed: field names and the editor-location paragraph.**
- Old text: `LooseItemRestMode`, `CorpseRestMode`, `DeathBagRestMode`, and "the existing per-system settings classes ... Next to each field go the moving rate, the low rate and the cull distance".
- New text: `looseItemRestMode`, `corpseRestMode`, `bagRestMode` (the project's lower-camel-case names), and the table and list above.
- Reason: names now match the code style; corpse already has `corpseNetUpdateFrequency` (10 Hz), loose items have none.

**Added: D3 section.**
- Old text: none (D1 and D2 only; header said "D3 onward still open").
- New text: the D3 section above. Header line changed from "Status: D1, D2 and D3 decided (D3 numbers to be tested). D4 onward still open." to "Status: D1, D2 and D3 decided (D3 numbers to be tested). D4 onward still open."

**Added: override rules under D3 "Where it lives".**
- Old text: none.
- New text: two rules, "keep overrides rare" and "an override must not go below the safe minimum (bow range for items)".
- Reason: so the reasoning is still here when overrides are added later.

**Added: D4 section.**
- Old text: none (header said "D4 onward still open").
- New text: the D4 section above. Header changed to "D1, D2, D3 and D4 decided ... D5 onward still open".
- Reason: decided that stamina goes to its owner only.


**Changed: D4 widened to HP as well as stamina.**
- Old text: "Stamina goes to its owner only. HP still goes to everyone."
- New text: "Stamina and HP go to their owner only", with `maxHP` and `maxStamina` included, three checks, and the D5 note.
- Reason: no widget shows other players' stats, so HP does not need to reach other players either.

**Added: D5 section.**
- Old text: none (header said "D5 onward still open").
- New text: the D5 section above. Header changed to "D1 to D5 decided ... D6 onward still open".
- Reason: decided to start at 30 Hz and lower toward 10 Hz after testing.

**Added: player characters as a fifth D3 class.**
- Old text: four classes (loose items, corpses, death bags, placed pieces).
- New text: a fifth row "Player characters", to be set, with a note on the cost and an open point to confirm the 150 m default.
- Reason: no code sets a cull distance for the player character, so two players farther apart than the default may not see each other (not yet confirmed in the editor).

**Added: D6 section.**
- Old text: none (header said "D6 onward still open").
- New text: the D6 section above. Header changed to "D1 to D6 decided ... D7 onward still open".
- Reason: decided on (a), a relevance tier per character from data.

**Added: D7 section.**
- Old text: none (header said "D7 onward still open").
- New text: the D7 section above. Header changed to "D1 to D7 decided ... D8 onward still open".
- Reason: decided on (a): 16 pieces per frame (not 10), local debris, and per-definition collapse recovery of materials (`collapseOutcome`), with a destroyed piece always `Break`.

**Clarified: D7 collapse recovery (materials, not the piece).**
- Old text: "Materials only: the piece itself does not return as a placeable item."
- New text: the same decision, written out with the 4-plank wall example, and the piece-itself option listed as not chosen.
- Reason: an earlier answer ("yes") to "materials or the piece itself?" did not choose between them. The designer has now chosen materials.

**Added: D8 section.**
- Old text: none (header said "D8 onward still open").
- New text: the D8 section above. Header changed to "D1 to D8 decided ... D9 onward still open".
- Reason: decided on (a): replicate only the Stable or Strained state, keep the score on the host, and let the build preview ask the host. The designer accepted the guest preview delay of about 100 ms.

**Added: D9 section.**
- Old text: none (header said "D9 onward still open").
- New text: the D9 section above. Header changed to "D1 to D9 decided ... D10 onward still open".
- Reason: decided on (a) for arrows and (b) for thrown items. The designer added three rules: an arrow has no range limit and flies until it hits something, the break chance is rolled on every hit whatever the distance (10% to start), and a broken arrow stays visible for 10 s and then disappears. Loose items keep their existing lifetime rules (D2).

**Clarified: D9 rule 5 (arrow safety time limit).**
- Old text: "The value is set by testing (for example 30 s)."
- New text: the limit is 600 s (10 minutes), chosen by the designer, in the tuning data and still to be tested.
- Reason: 30 s was only an example from the analysis, not a designer value. The designer chose 600 s, so an arrow that never hits anything is ended after 10 minutes.

**Changed: D2 loose item lifetime (also D7 and D9 rule 8).**
- Old text: loose items had the normal loose-item lifetime (`defaultLooseLifetimeSeconds`, 600 s, or the item's own `looseLifetimeSeconds`).
- New text: loose items have no lifetime. They are removed when a player takes them. They are never saved, so closing the game and loading a save, or starting a new game, also leaves none (specs checked). Sleeping does not remove them. D7 and D9 rule 8 now point to this.
- Reason: the designer decided an untaken item should not expire. The code and Doc02 19.7 had a 600 s default, and the specs say "the lifetimes stay" (Index A102, question 151), so this reverses an earlier designer decision. It has a cost: the count of loose items is not bounded.

**Clarified: D2 loose item lifetime covers every item kind, logs and trunks included.**
- Old text: whether fallen logs and trunks lose their lifetime was to be decided.
- New text: they lose it too. Every loose item has no lifetime (`defaultLooseLifetimeSeconds` = 0 and `looseLifetimeSeconds` = 0 on every item definition).
- Not changed: corpses (own despawn timer), building debris (8 s) and bags.

**Added: D10 section.**
- Old text: none (header said "D10 onward still open").
- New text: the D10 section above. Header changed to "D1 to D10 decided ... D11 onward still open".
- Reason: decided on (a), the soft gate. The cover waits for shaders up to a time limit from data, then lifts anyway, and the load never fails because of it. The 10 s in the analysis is an example, not a designer value.

**Added: D11 and D12 sections, and the deferred list.**
- Old text: none (header said "D11 onward still open"). D1 said "Still open: D12".
- New text: the D11 and D12 sections and the "Deferred until the editor is built" list above. Header changed to "D1 to D12 decided". The D1 line now points to D12.
- Reason: D11 goes with the recommendation (measure placed pieces first, then (a) if the thresholds are exceeded). D12 is (a): update the engine to 5.8.4 or later now. The other "You decide" items wait for the editor.

**Confirmed: corpses keep their own despawn timer.**
- The designer (2026-12-10): corpses can despawn. No change to corpses; D2 stays as written (the no-lifetime rule covers loose items only).

**Decided: game and menu levels, and launch platform.**
- Old text: both were in the deferred list.
- New text: the maps are `MainMenu` and `GameLevel`. The game is released on Steam and Epic Games, so both auth providers are needed.
- Reason: the designer answered these two items from `PROBLEMS_AND_ACTIONS.md` (rows 3 and K11).

**Decided: the remaining items from `PROBLEMS_AND_ACTIONS.md`.**
- Old text: the dev door, spoil times, carried items, host handover and difficulty numbers were in the deferred list.
- New text: the dev door stays but defaults off with a stable guest id; no spoil conversion; carried items stay unsaved; host handover is built; the difficulty profiles use the B13 3.6 values with `LateGameSpawnDayShift` 0.
- Reason: the designer chose the recommendations, and confirmed that host handover must be built. Checking Doc R14 showed that `LateGameSpawnDayShift` was already set to 0 as a placeholder (Index A112), so it was not open.
