# TheAwaken — Doc B09 Step-by-Step Implementation Guide
## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `TransportLinkActor` | `setTransitState` wakes before the write. The fallback packet cube is found once in the constructor (`fallbackPacketMesh`) instead of `LoadObject` in Tick. | FIX-5, FIX-7 |

---

## Item Transport Framework (rope and slider lines: sending packets, riding, direction, the far end, line removal)

Prepared for Yasir · Target: Unreal Engine 5.8 · C++ core with a thin layer of Blueprints
Companion to: *TheAwaken_DocB09_ItemTransportFramework_ImplementationSpec* (the spec wins on any conflict) and *TheAwaken_DocB01_StepByStep_Implementation_Guide* (Building places, checks, records and saves every line; this guide gives a line its behaviour). It uses the same format, task-id style and rules as the R01, R05, B07, R02 and B01 guides and, like the B01 guide, is written against the **real project as it is today** (module `TheAwaken`, macro `THEAWAKEN_API`, the existing empty `ItemTransportFramework` files, and the real classes of the frameworks already built). Section 0.4 lists every outside name it calls.

---

## How to use this guide

1. Work top to bottom. Each section ends with **Verify** and **Handoff**. Do not start a section until the previous one compiles and its checks pass.
2. Task ids read `TR7.3` = Transport Section 7, task 3. `TR` keeps them apart from `S` (R01), `E` (R05), `C` (B07), `CR` (R02) and `BU` (B01). Each task cites the B09 clause (or related doc) it implements.
3. **Honesty note:** the code was written against UE 5.8 and against the class and function names that exist in the project on 2026-11-28 (and, for Building, the names of the B01 guide), but **was not compiled**. Expect a few small API or include fixes. After each section, paste the first compiler error (if any) and fix it before moving on; do not "fix forward" across sections.
4. **Prerequisite: the B01 guide is built through Section 9 (lines), Section 13 (save) and task BU14.4 (the test helper).** Building is a "Soft" dependency in the spec (B09 §1), but in this project Building is the only thing that places, checks and saves a line, and `ATransportLinkActor` is a subclass of B01's `ABuildingLineActor` (B01 guide BD21). If you renamed something while building B01, the same rename applies here; the B01 names this guide calls are in 0.4.
5. Everything marked **PROPOSED** (in the spec or in 0.2) is built as written but kept easy to change: every number and every content choice lives in data (Doc00 §2.7).
6. A later section sometimes adds members to a class an earlier section created. Those places say **Header additions** and show only the new lines; the earlier code stays as it is.
7. Build commands: the project builds clean only with `-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity` while Rider is open (Integration notes in `IMPLEMENTATION_STATUS.md`). Every dev-command and debug-view file wraps its anonymous namespace in a file-named namespace (unity-build rule of the 2026-11-14 maintenance).

**What this framework is, in six sentences.** A *line* (a rope or a slider) connects two building pieces; Building places it, checks that nothing is in the way and that it is not too long, records it and saves it, and this framework makes it move things. Items and riders go from the higher end to the lower end, unless the ends are within a height margin (10 m) or the line is an *advanced* one, and then it runs both ways but only one way at a time. A line whose ends hold storage sends the start storage's contents (up to a capacity) as one *packet* that arrives in the far storage after length ÷ speed seconds; a line without storage takes only what a player carries in their hands, and it lands loose at the far end. A player who looks at a line and presses E rides it from wherever they look, unless they carry something, in which case the carried item is sent instead; a hit from an attack, a jump, zero health or a lost line ends a ride and the rider falls. Nothing on a line is ever saved: packets in transit are lost on reload, a rider is saved at the end the ride heads to, and the line itself is part of Building's save. Every machine draws packets and riders from a start time and a duration replicated once, so nothing is sent per frame.

---

## 0.1 Code style reminder (Doc02 §20, designer-confirmed)

| Rule | Right | Wrong |
| --- | --- | --- |
| Variables, params, members, functions | `travelSpeed`, `requestSendPacket()` | `TravelSpeed`, `RequestSendPacket()` |
| Booleans: no `b` prefix | `runsBothWays`, `isActive()` | `bRunsBothWays` |
| Enum / struct / interface / delegate / tag | `E_LineDirection`, `FS_TransportPacket`, `UBPI_RideMovement` + `IBPI_RideMovement`, `FD_TransportLineChanged`, `T_Transport_PacketSent` | anything else |
| Components and data assets (Doc02 §2) | `UTransportRiderComponent`, `UDA_TransportLinkDefinition` | `URiderComp` |
| Keyword spacing and braces | `if(x){` … `}else{` … closing `}` alone on its line, braces always | `if (x) {`, `} else {`, `if(x) return;` |
| Indent | 4 spaces | tabs |

Names Unreal forces on us that are new in this guide (Doc02 §20.5): `OnRep_packets` / `OnRep_ride` (the replication-notify rule), `OnDestroyed`, `bUseControllerRotationYaw`, `bIgnoreClientMovementErrorChecksAndCorrection`, `MOVE_Custom` / `MOVE_Falling`, `GetServerWorldTimeSeconds`, `GetBaseAimRotation`, `GetPawnViewLocation`. Everything else PascalCase in the code is already on the R01/B01 lists (`BeginPlay`, `EndPlay`, `Tick`, `Initialize`, `Deinitialize`, `GetLifetimeReplicatedProps`, `_Implementation`, `IsDataValid`, `GetPrimaryAssetId`, the macros).

> The spec writes names the old way (`RequestSendPacket`, `S_TransportPacket`, `TraversalDuration`, `DA_TransportLinkDefinition`). In code they become `requestSendPacket`, `FS_TransportPacket`, `fullDuration`, `UDA_TransportLinkDefinition`. Same thing, Doc02 §20 spelling.

---

## 0.2 Decisions this guide makes where the spec is silent

B09 is a medium spec with many PROPOSED mechanisms and a long amendment tail. These are the choices made so you can build without waiting. Each is small and easy to reverse. **Confirm or override any of them** (they are repeated in Appendix C as questions); none blocks Section 0.

| # | Open point | Choice in this guide | Why |
| --- | --- | --- | --- |
| TD1 | Who owns what of a line | **Building** (B01 guide BU9) places the line, runs the collision rule (3.5), the distance limit, the "each end is a piece" rule, keeps the line record and saves it. **Transport** owns travel, direction, packets, riders and what happens at the far end. `ATransportLinkActor` subclasses `ABuildingLineActor`; a line's B01 piece definition points `lineActorClass` at it | Spec §9 "Building provides two-point placement, validation and save record"; B01 guide BD21 and its Appendix C handoff |
| TD2 | How a line finds its transport data | `UDA_TransportLinkDefinition` is keyed by `lineDefinitionId`, which **is** the B01 piece id of the line (`Rope`, `Slider`, `AdvancedSlider`). `maxDistance` lives here (spec Q1–Q21); B01 still checks `maxLineDistance` at placement, so `Awaken.Transport.Validate` fails when the two differ | One id, no second lookup table; the B01 guide invited B09 to own the distance and the check keeps the two equal |
| TD3 | The clock of a packet and a ride (3.3, 3.10 say "game time") | **Server world seconds** (`AGameStateBase::GetServerWorldTimeSeconds`, synchronised on every client). Arrival is one world timer set for the earliest due time: no tick in the subsystem, nothing at all when no line is busy | A traversal lasts seconds: Doc02 19.4 puts animation-length timers on real time. R12's game time is a whole number of game seconds running 24× faster (`realSecondsPerGameDay = 3600`), far too coarse to draw a basket moving. Asked in Appendix C |
| TD4 | `S_TransportPacket` (ItemStack, LinkID, StartTime, Duration) | `FS_TransportPacket` keeps exactly that (plus `packetId` and the two line fractions of a partway start) and is what replicates. The **cargo** (full `FS_InventoryEntry`s: spoil time, instance id, durability) stays on the host in the subsystem | Clients only draw the packet; R01 entries carry state nobody else needs |
| TD5 | "Sends the content of its start storage up to Capacity in one packet" (3.2, A103) | One send = one packet holding up to `capacity` units, possibly of several item types, taken in the storage's entry order. Units staged for a craft (R01 3.6 `reservedQuantity`) are skipped | The sentence, literally. A mixed packet is the "wood and stones" storage of 3.7 |
| TD6 | "The number of items in transit, per line and in total, is a data value" (3.10, X-15) | Both caps count **packets**: `maxPacketsInTransit` on the definition, `maxPacketsInTransitTotal` in the settings. A rider is not a packet (one-rider rule) | A carried log is one packet; a slider crate of 10 sticks is one packet too |
| TD7 | "A send is refused up front when the destination is known to be full" (3.8, 3.10) | Storage to storage: the packet takes only what fits at the destination **now**, minus what is already on its way there; if nothing fits, `Transport.FailReason.DestinationFull` and nothing moves. A carried item must fit whole, or the send is refused and it stays in the hands. If the destination fills up while the packet travels, the rest lands loose at the landing spot (ST-06) | Nothing is ever lost (3.8), and the refusal happens while the player can still react |
| TD8 | How Transport knows an end "has storage" (3.7) | An end has storage when R01's registry holds an inventory whose id is that end piece's id. The B01 guide gives a container piece its own piece id as `containerId` (BD13) | No flag to keep in sync; the content decides (the slider blueprint's end piece carries a container or does not). It also works while the area is unloaded (3.10 "contents come from the container records") |
| TD9 | Where the "landing spot" is (3.8, 3.10) | `landingInset` (definition) back from the end point along the line, then straight down onto the ground (trace ≤ `landingTraceDepth`). Loose items and an arriving rider are placed there | Under the line, beside the end post, never on top of it |
| TD10 | "The busy-line refusal reason approved in Index A99" has no tag name | `Interaction.FailReason.InUse` (Doc B18; R07 writes its text as "someone is already on it"). Used for a second rider and for a press against the locked direction | Reuse an approved reason instead of inventing one (Doc02 §6) |
| TD11 | A send from an end with no storage, or an empty storage | `Inventory.FailReason.NotFound` (R01) | Nothing to send; no new tag needed |
| TD12 | "The boarding point is where the player's look trace meets the line, and RequestRide carries it" (S4-F12) | The host computes it: the closest point between the line and the pawn's aim segment, from the host eye (`GetPawnViewLocation`, the same TEMPORARY eye Doc B18's checks use) along `GetBaseAimRotation` (the control rotation the client already sends with every move). Range: host eye to that point, inclusive, `boardRange` | B18's `interact(instigator)` passes only the instigator; nothing extra crosses the network, and the client cannot claim a point it is not looking at (Doc02 19.6) |
| TD13 | Which way a ride goes from "the closer end" (A109) when the player stands **at** an end of a two-way line | **PROPOSED, waiting for the designer (Appendix C question 6).** Within `endZoneLength` (3 m, data) of an end, the ride or the sent item goes to the **other** end; elsewhere to the closer end, end A on an exact tie (A109). Less than `minTravelDistance` (1 m) of line left: refused `NotAllowedInState`. Setting `endZoneLength = 0` gives the literal A109 rule | Two spec sentences meet here: A109 says "the closer end", and A100 says "a ride from the end of the line lasts TraversalDuration", which means it goes to the far end. Read literally, A109 alone means a player standing at end A of a two-way line could never ride or send to end B, because A is always the closer end. The end zone keeps both sentences true |
| TD14 | RopeRide is Doc R07's movement mode, and R07's files are empty | A seam `IBPI_RideMovement` (begin / update / end). This guide registers a TEMPORARY default, `UDefaultRideMovement`: `MOVE_Custom` (mode number in settings), the host ignores client corrections during the ride, the host and the owning client place the character each frame from start time + duration, simulated proxies follow the character's normal replicated movement. It also sets Doc B04's `setLookLimit` (about 90° each way) on the owning client | R07 replaces one registration; B09 never changes. Proxies already receive the character's movement, so no extra traffic is added (3.3 is about not replicating a *position stream*; the character's own replication is not new) |
| TD15 | "Falls under the normal fall rules of Doc R03 3.8" | The character is set to `MOVE_Falling` where it is. Fall **damage** is R03/R07's landing rule, which is not in the project yet (handoff) | B09 owns the release, not the landing |
| TD16 | What ends a ride, and how Transport hears it | `Combat.DamageApplied` on the host with the rider as victim, damage type Melee or Projectile, amount > 0 → `Damaged` (A94, A107 S5-F33: a fully blocked or dodged attack applies 0 and does not end the ride; a partly blocked hit that still does damage does). Health at zero after that hit, `Combat.HPDepleted`, or `Player.State.Incapacitated` added (Downed, Restrained) → `HealthZero` (S4-F10). Jump → `Jumped`. The player leaves, or the pawn is destroyed → `Disconnected`, placed at the end the ride heads to first (127e). The line removed → `LineDestroyed` | Every source already exists as a message or a tag; no other framework needs a call into Transport |
| TD17 | How Transport hears that a line was removed (end demolished or collapsed, regrown tree) | A small **B01 patch** (TR4): `UBuildingSubsystem::removeLine(lineId, cause)` and a native delegate `onLineRemoved`, raised before the record goes. Transport drops the packets at their break points and the rider falls. A second delegate, `onLinesCleared`, is raised when B01's `clearAll()` empties every record before a restore: Transport then **discards** all traffic (3.9: lost, not loose) and ends every ride | The B01 guide destroys the line actor and expects B09's `EndPlay` to clean up; but an actor's `EndPlay` also runs on unload and level end, and an unloaded line has no actor (3.10). A delegate from the record's owner is exact |
| TD18 | Who detects "a regrown tree collides with the rope" (3.5) — Doc B08's files are empty | Transport exposes `destroyLinesTouchingBox(box)`: a straight segment, thickened by B01's `lineSweepRadius`, against the tree's box (A104 B09-03: straight, sag is visual). B08 calls it when a tree regrows; only the line is removed, never the ends | B08 owns trees; Transport owns the geometry of a line |
| TD19 | "Hand demolition of an end piece is refused while a rider or a packet is on a line attached to it" (S4-F16) | While a line is busy, both end piece actors get `registerUse(Transport.State.InTransit, lineActor)` (B01 BD12); removed when the line is idle | B01's demolition already refuses a piece in use with `InUse` |
| TD20 | §7 "Needs the cosmetic channel" for four messages, but B21 declares only `Cosmetic.Event.Building.PacketSent` for B09 (A89) | The host broadcasts the four `Transport.*` messages (server only). Every client raises the **same four messages locally** from the line actor's replicated list (Doc02 19.2 "local on every machine, raised from replicated state"); late joiners and relevancy are handled by the actor. The host also raises `Cosmetic.Event.Building.PacketSent` through `UCosmeticEventSubsystem` | Audio and VFX get their start events on every machine without new cosmetic tags; B21 is not changed |
| TD21 | "A distinct Interaction verb 'Send'" for a storage line (3.2) | A server request on the character's `UTransportRiderComponent`: `requestSendFromStorage(line, fromEnd)`. Doc B17's container screen shows a **Send** button that calls it (handoff); the dev command `Awaken.Transport.Send` calls it today. Range: host eye to the start end point ≤ `sendRange` | The end piece's storage screen is R01's and B17's; the line's own E press is already "ride or send carried" (3.11) |
| TD22 | A rider at save time (S4-F11, R13 3.3) | Transport is **not** a save participant. Doc B06's `UGameFlowPositionSaveParticipant` asks `getSavePositionFor(pawn)` and writes the end the ride heads to (a two-line patch, TR11) | The position record belongs to B06; the ride is never saved |
| TD23 | The debug view (Doc B22 3.5: `Awaken.Debug.Carry` shows "any rope or slider line with its direction", owners B07 and B09) | B07's view calls one Transport function that prints each line's direction, packets and rider, and draws the lines in 3D | One view, two owners, as B22 lists it (B07's file already says "Doc B09 adds the rope / slider line part") |
| TD24 | `Transport.State.*` (Idle, InTransit, Riding) | `Transport.State.Riding` is a replicated loose tag on the rider's Ability System Component while they ride (same call as B07's carry tag). `InTransit` is the use tag on the end pieces (TD19); `Idle` / `InTransit` are also what `getLinkState` reports | Other frameworks (B17 bag rule, R04 abilities) read one tag |
| TD25 | `RequestSendPacket(LinkID, ItemStack)` (§4) | `requestSendPacket(lineId, sender, fromEnd)`: since A103 the packet is "the content of its start storage up to Capacity", so no stack is chosen | Follows the later amendment |
| TD26 | Jump releases the rider (127b) — the project has no jump input yet | `UTransportRiderComponent::requestReleaseRide()` (owning client → host). R04/B17 bind the jump key to it while `Transport.State.Riding` is set (handoff); `Awaken.Transport.Jump` today | Same situation as B07's drop and throw keys |
| TD27 | How packets look | One `UInstancedStaticMeshComponent` on the line actor, `packetMesh` from the definition, placed each frame from the replicated start time and duration. The actor ticks only while something is on the line | 3.3; nothing ticks on an idle line (§2) |

---

## 0.3 Section map and dependency order

```
TR0 scaffolding ─ TR1 types, tags, the ride seam ─ TR2 the line definition and content
TR3 the pure rules (direction, fractions, durations; unit-tested, no world)
TR4 the B01 patch: removeLine + onLineRemoved
TR5 the transport subsystem core (definitions, the clock, the busy-line state, uses, the mirror)
TR6 the line actor (replication, drawing, the Interaction.Rope press, local messages)
TR7 sending a packet from storage, and arrival ─ TR8 sending a carried item
TR9 riding (the rider component, the default RopeRide mover, what ends a ride)
TR10 a line removed: break points, the regrown tree
TR11 patches outside Transport (Character, GameMode, B06 save position, B18 settings, B07 debug view)
TR12 networking summary ─ TR13 dev tools, debug view, tests, test map, acceptance
```

Each section depends only on earlier ones. TR3 has no Unreal world in it at all, so you can write and test it in isolation.

## 0.4 What this guide uses from the project (check once)

These names were read from the code on 2026-11-28 (Building: from the B01 guide). If one differs in your tree, fix the guide's call, not their code.

| Piece | Used for |
| --- | --- |
| **B01 guide** `UBuildingSubsystem` (`get`, `isServer`, `findLineRecord`, `findPieceActor`, `getCarrier()->lines`, `removePiece`, `requestPlacePiece`, `fixLineStart`, `requestDemolishPiece`), `ABuildingLineActor` (`applyRecord`, `getLineId`, `getDefinitionId`, `getPointA/B`, the `cable` mesh), `ABuildingPieceActor` (`registerUse`, `unregisterUse`), `UBuildingCatalogSubsystem` (`get`, `getPiece`, `getAllPieces`), `UDA_BuildingPieceDefinition` (`isTwoPoint`, `maxLineDistance`, `lineActorClass`, `placementMode`), `UBuildingSettings::get()->lineSweepRadius`, `FS_LineRecord`, `FS_BuildCheckOptions`, `FS_BuildPlacementRequest`, `E_PieceRemovalReason`, `E_BuildPlacementMode`, `BUILD_LOG` | the line itself (TD1) |
| **B01 guide tests** `FBuildingTestWorld` (`fixture`, `building`, `catalog`, `addPiece`, `makeBuilder`, `place`) | automation |
| **R01** `UInventoryServices` (`get`, `registerSeam`, `getSeam`, `isIncapacitated`, `spawnLooseItem`), `UInventoryRegistrySubsystem` (`get`, `findInventory`, `findOrCreateInventory`), `UInventoryData` (`getEntries`, `canFit`, `addStack`, `addInstance`, `removeStack`, `removeInstance`, `isDeathBag`), `UInventoryRequestComponent` (`findFor`, `gate`, `refuse`), `FS_InventoryEntry`, `FS_ItemStack`, `FS_InventoryResult::succeeded()`, `FS_ContainerRules`, `E_InventoryType::Container`, `InventoryLog::roleName`, tags `T_Inventory_FailReason_NotFound` / `_NotServer` / `_DeathBagLocked` | storage ends, loose items, request gate |
| **R01 tests** `FInventoryTestFixture` (`world`, `services`, `registry`, `addStackable`, `addHeavy`, `makePlayer`, `makeCharacterFor`, `stub`, `expectForeignStartupErrors`), `AInventoryTestPlayerState`, `AInventoryTestCharacter`, `UStubLooseItemSpawner` (`spawnedEntries`, `spawnLocations`), `UStubPlayerStateQuery` (`incapacitatedPlayers`), `UBPI_LooseItemSpawner`, `UBPI_PlayerStateQuery` | automation |
| **B07** `UCarryComponent` (`findOn`, `findFor`, `isCarryActive`, `getActiveSlotIndex`, `isActorCarry`, `getCarrySlots`, `endCarry`, `beginCarry`, `beginCarryActor`), `E_EndCarryReason::Sent`, `FS_CarryEndResult` (`failReason`, `entry`), `AStubCarryableActor`, `CarryDebugView.cpp` | sending a carried item (3.11), the debug view |
| **B18** `IBPI_Interactable` (all nine functions), `E_InteractionKind::Press`, `E_InteractionLockPolicy::None`, `FS_InteractionPrompt`, `FS_InteractionNoise`, `UInteractionComponent::clientInteractRefused`, `UDA_InteractionSettings::allowedWhileCarrying`, tags `T_Interaction_FailReason_OutOfRange` / `_InUse` / `_NotAllowedInState` / `_HandsFull` | the press on a line |
| **B11** `T_Interaction_Rope` (already declared, `InteractionFrameworkExtension/02Tags`) | the interaction tag (A101) |
| **R04** `T_Player_State_Incapacitated` (`AbilityActionFramework/02Tags`) | Downed / Restrained ends and refuses a ride |
| **R11** `T_Dialogue_State_Active` (`DialogueFramework/02Tags`) | no ride while talking (3.11) |
| **R03** `T_Combat_DamageApplied`, `T_Combat_HPDepleted`, `FS_DamageEvent` (`victim`, `amount`, `damageTypeTag`, `isBlocked`), `FS_HPDepletedMessage`, `T_DamageType_Melee` / `_Projectile` | what ends a ride (TD16) |
| **R08** `UStatsLibrary::getVitals`, `UAS_CoreVitals::getCurrentHP` | a lethal hit ends with `HealthZero`, not `Damaged` |
| **B04** `UFirstPersonCameraComponent` (`setLookLimit`, `clearLookLimit`) | the look limit while riding (R07 3.14) |
| **B21** `UCosmeticEventSubsystem` (`get`, `raiseCosmeticEvent`, `makeInstigatorId`), `FS_CosmeticEvent`, `T_Cosmetic_Event_Building_PacketSent` | the A89 cosmetic event |
| **B06** `UGameFlowPositionSaveParticipant::getSnapshotForSave` | where a rider is saved (TD22) |
| **B19** `AAwakenCharacter` (component list), `AAwakenGameMode::runLeaveCleanups` / `runStandInCleanups` | the rider component, the player-left cleanup |
| **GameplayAbilities** `UAbilitySystemGlobals::GetAbilitySystemComponentFromActor`, `SetLooseGameplayTagCount(…, EGameplayTagReplicationState::TagOnly)`, `RegisterGameplayTagEvent` | the Riding tag, the Incapacitated watch |
| **GameplayMessageRouter** `UGameplayMessageSubsystem` (`HasInstance`, `Get`, `BroadcastMessage`, `RegisterListener`) | messages. **Always** check `GetWorld() != nullptr` before `HasInstance` (the integration crash noted in the status file) |

## 0.5 What already exists in the Transport folders

The folders are there with empty files (Doc02 §20.3 layout). This guide fills them and adds the rest beside them:

```
Public/ItemTransportFramework/
    00Enums/E_ItemTransportFramework.h      (empty)
    01Structs/S_ItemTransportFramework.h    (empty)
    02Tags/T_ItemTransportFramework.h       (empty)
    DA_TransportLinkDefinition.h            (empty)   ← DA_TransportLinkDefinition (B09 §6)
    TransportLinkActor.h                    (empty)   ← ATransportLinkActor (B09 §4)
    TransportSubsystem.h                    (empty)   ← UTransportSubsystem (B09 §2, §4)
Private/ItemTransportFramework/
    02Tags/T_ItemTransportFramework.cpp     (empty)
    TransportLinkActor.cpp, TransportSubsystem.cpp   (empty)
```

Nothing in the project calls any of them yet. Neighbours that are **empty files today** and that Transport therefore does not call: everything in `CharacterAnimationFramework` (R07: the RopeRide mode → TD14 seam), `HarvestCorpseFramework` (B08: the regrown tree → TD18), `CheckpointRespawnFramework` except `DownedComponent.h` (B02: Downed arrives as `Player.State.Incapacitated`). Each one is a handoff in Appendix C.

---

# SECTION 0 — Scaffolding

**Goal:** an empty Transport framework that compiles and logs.
**Spec:** Doc02 §14, §20.3; Doc B22 §3.6 (`LogAwakenTransport`); B09 3.6, 3.10 (the tuning values are data).
**Depends on:** the B01 guide through BU9, BU13 and BU14.4 (see "How to use", item 4).

### Files

```
Public/ItemTransportFramework/
    00Enums/   01Structs/   02Tags/   03Interfaces/   04Delegates/
    TransportLog.h                 (new)
    UTransportSettings.h           (new)
Private/ItemTransportFramework/
    02Tags/   Stubs/   DevTools/   Tests/
    TransportLog.cpp               (new)
    UTransportSettings.cpp         (new)
```

### TR0.1 — Folders

From `Source/TheAwaken`:

```bash
mkdir -p Public/ItemTransportFramework/03Interfaces Public/ItemTransportFramework/04Delegates
mkdir -p Private/ItemTransportFramework/Stubs Private/ItemTransportFramework/DevTools Private/ItemTransportFramework/Tests
```

No `TheAwaken.Build.cs` change: `GameplayAbilities`, `GameplayTags`, `GameplayMessageRuntime`, `DeveloperSettings` and `NetCore` are already dependencies (R01, B07, B18).

### TR0.2 — Log category (Doc B22 3.6 names it `LogAwakenTransport`)

`Public/ItemTransportFramework/TransportLog.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenTransport.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenTransport, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: TRANSPORT_LOG(Log, this, "text %d", value);
#define TRANSPORT_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenTransport, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

`Private/ItemTransportFramework/TransportLog.cpp`

```cpp
#include "ItemTransportFramework/TransportLog.h"

DEFINE_LOG_CATEGORY(LogAwakenTransport);
```

### TR0.3 — Project settings (every tuning number that is not per line type)

`Public/ItemTransportFramework/UTransportSettings.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UTransportSettings.generated.h"

// Project Settings -> Game -> Awaken Transport. Every value is tuning data (Doc00 2.7). Per line type values
// (speed, capacity, distance, both-ways) are on UDA_TransportLinkDefinition instead.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Transport"))
class THEAWAKEN_API UTransportSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UTransportSettings();

    static const UTransportSettings* get(){
        return GetDefault<UTransportSettings>();
    }

    // ---- direction (3.6) ----
    // Ends whose heights differ by at most this run both ways. Inclusive (A103 S4-F35). PROPOSED 10 m; 5 m is confirmed to work.
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "0")) float bothWaysHeightMargin = 1000.0f;
    // TD13 (PROPOSED, Appendix C q6): within this distance of an end, a ride or a sent item goes to the OTHER end of a
    // two-way line. 0 = the literal A109 rule (always the closer end).
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "0")) float endZoneLength = 300.0f;
    // TD13: less line than this left in the travel direction = nothing to ride or send (NotAllowedInState).
    UPROPERTY(Config, EditAnywhere, Category = "Direction", meta = (ClampMin = "1")) float minTravelDistance = 100.0f;

    // ---- packets (3.10, review X-15) ----
    // TD6: packets in transit in the whole world. The per-line cap is on the definition.
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "1")) int32 maxPacketsInTransitTotal = 64;
    // TD9: how far below an end's landing point the ground is searched.
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "0")) float landingTraceDepth = 500.0f;
    // Visual only: packets hang this far below the straight line (A104: sag is visual).
    UPROPERTY(Config, EditAnywhere, Category = "Packets", meta = (ClampMin = "0")) float packetHangDepth = 40.0f;

    // ---- requests (Doc02 19.6). Inclusive (S4-F35) ----
    // TD21: host eye to the start end point, for a send from storage.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float sendRange = 350.0f;
    // TD12: host eye to the boarding point. Keep it at or above Doc B18's interactionRange + rangeSlack,
    // or a press that B18 accepted is refused here as OutOfRange.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float boardRange = 350.0f;

    // ---- the ride (3.11; TD14 default mover until Doc R07 exists) ----
    // Doc R07 3.14 RopeRideLookLimit (name approved, A99): degrees each way the camera may turn from the travel direction.
    // Moves to R07's data when R07 is built.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "10", ClampMax = "180")) float ropeRideLookLimit = 90.0f;
    // How far below the line the rider's capsule centre hangs.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "0")) float riderHangDepth = 150.0f;
    // The MOVE_Custom sub-mode of RopeRide used by the default mover. Doc R07 chooses the final number.
    UPROPERTY(Config, EditAnywhere, Category = "Ride", meta = (ClampMin = "0", ClampMax = "255")) int32 ropeRideCustomMode = 1;
};
```

`Private/ItemTransportFramework/UTransportSettings.cpp`

```cpp
#include "ItemTransportFramework/UTransportSettings.h"

UTransportSettings::UTransportSettings(){
    CategoryName = TEXT("Game");
}
```

### Verify (Section 0)
Clean Editor + Development build, zero warnings. *Project Settings → Game → Awaken Transport* shows `bothWaysHeightMargin = 1000` and `ropeRideLookLimit = 90`.

### Handoff
Folders, the log helper and the settings exist. Nothing is exported to other frameworks yet.

---

# SECTION 1 — Types, Tags, Delegates and the Ride Seam

**Goal:** every shared type in one place, the tags, and the one interface Doc R07 will implement.
**Spec:** B09 §5, §7; 3.6 (E_LineDirection), 3.11 (ride end reasons); Tag Registry (A92, A99, A101, A103, A104); Doc02 §2, §20.2.
**Depends on:** Section 0.

### TR1.1 — Enums (B09 §5, §7)

`Public/ItemTransportFramework/00Enums/E_ItemTransportFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "E_ItemTransportFramework.generated.h"

// B09 §5. Cosmetic only: a rope and a slider are the same mechanism (3.1).
UENUM(BlueprintType)
enum class E_TransportPresentation : uint8{
    Rope,
    Slider
};

// B09 §5 (PROPOSED name, A103/A104). Host only, derived from what is on the line, never saved (3.6).
UENUM(BlueprintType)
enum class E_LineDirection : uint8{
    Free,     // nothing on the line: either direction may start
    AToB,
    BToA
};

// Guide addition: the two ends of a line, in the order of the B01 line record ("the first end defined in the data" = A).
UENUM(BlueprintType)
enum class E_LineEnd : uint8{
    A,
    B
};

// B09 §7 Transport.RideEnded reasons (Arrived, Damaged, LineDestroyed A92; Jumped, Disconnected A99; HealthZero A104).
UENUM(BlueprintType)
enum class E_RideEndReason : uint8{
    Arrived,          // reached the end the ride heads to; released on the feet at the landing spot (3.8)
    Damaged,          // attack damage (Melee, Projectile) actually applied (A94, A107 S5-F33): falls
    LineDestroyed,    // an end piece went, or a regrown tree touched the line (3.5): falls
    Jumped,           // the rider pressed jump (127b): falls
    Disconnected,     // the player left; the host places them at the end the ride heads to (127e)
    HealthZero        // zero health or Downed, from any source (S4-F10): falls, then B02 runs
};

// Guide addition: how a packet left the line. Carried by Transport.PacketArrived.
UENUM(BlueprintType)
enum class E_PacketEndReason : uint8{
    Arrived,          // everything went into the far end's storage
    LandedLoose,      // no storage at the far end, or it was full: some or all of it lies at the landing spot (3.8, ST-06)
    DroppedAtBreak    // the line was destroyed: it fell where it was at that moment (3.10, ST-06)
};
```

### TR1.2 — Structs, messages and the one dynamic delegate

`Public/ItemTransportFramework/01Structs/S_ItemTransportFramework.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_ItemTransportFramework.generated.h"

class APawn;
class ATransportLinkActor;

// B09 §5 S_TransportPacket: what every machine needs to draw one packet (3.3). The cargo stays on the host (TD4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportPacket{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid packetId;
    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    // The first item of the cargo, with the TOTAL units of the packet (for the mesh, the UI and the messages).
    UPROPERTY(BlueprintReadOnly) FS_ItemStack itemStack;
    // Server world seconds (TD3).
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    // Where on the line it starts and stops: 0 = end A, 1 = end B. A partway send starts between (A98 143b).
    UPROPERTY(BlueprintReadOnly) float fromFraction = 0.0f;
    UPROPERTY(BlueprintReadOnly) float toFraction = 1.0f;

    double getArrivalTime() const{
        return startTime + duration;
    }

    E_LineDirection getDirection() const{
        return toFraction >= fromFraction ? E_LineDirection::AToB : E_LineDirection::BToA;
    }

    E_LineEnd getDestination() const{
        return toFraction >= 0.5f ? E_LineEnd::B : E_LineEnd::A;
    }
};

// 3.11 / 3.3: the one rider of a line (one at a time, 127d), replicated as a start time and a duration like a packet.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportRide{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> rider = nullptr;
    // New for every ride, so a client tells two rides of the same rider apart. Invalid = nobody rides.
    UPROPERTY(BlueprintReadOnly) FGuid rideId;
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    UPROPERTY(BlueprintReadOnly) float fromFraction = 0.0f;
    UPROPERTY(BlueprintReadOnly) float toFraction = 1.0f;
    // The last ride that ended on this line and why. Kept when the next ride starts, so a client that receives
    // "ride X ended" and "ride Y started" in one update still raises Transport.RideEnded with X's real reason.
    UPROPERTY(BlueprintReadOnly) FGuid lastEndedRideId;
    UPROPERTY(BlueprintReadOnly) E_RideEndReason lastEndReason = E_RideEndReason::Arrived;

    bool isActive() const{
        return rideId.IsValid();
    }

    double getArrivalTime() const{
        return startTime + duration;
    }

    E_LineDirection getDirection() const{
        return toFraction >= fromFraction ? E_LineDirection::AToB : E_LineDirection::BToA;
    }

    E_LineEnd getDestination() const{
        return toFraction >= 0.5f ? E_LineEnd::B : E_LineEnd::A;
    }
};

// B09 §4 GetLinkState: everything a caller (UI, debug view, a test) may want to know about one line.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportLinkState{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FName definitionId;
    // Transport.State.Idle or Transport.State.InTransit (TD24).
    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    UPROPERTY(BlueprintReadOnly) E_LineDirection direction = E_LineDirection::Free;
    UPROPERTY(BlueprintReadOnly) bool runsBothWays = false;
    // One-way lines only: where everything goes.
    UPROPERTY(BlueprintReadOnly) E_LineEnd lowerEnd = E_LineEnd::B;
    UPROPERTY(BlueprintReadOnly) float length = 0.0f;
    // TraversalDuration (3.1, A104): length / travelSpeed, seconds.
    UPROPERTY(BlueprintReadOnly) float traversalDuration = 0.0f;
    UPROPERTY(BlueprintReadOnly) bool hasStorageA = false;
    UPROPERTY(BlueprintReadOnly) bool hasStorageB = false;
    UPROPERTY(BlueprintReadOnly) TArray<FS_TransportPacket> packets;
    UPROPERTY(BlueprintReadOnly) FS_TransportRide ride;
};

// The result of every command (Doc02 §6: a refusal is a tag, nothing is applied partially).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;
    // The packet or the ride the command started.
    UPROPERTY(BlueprintReadOnly) FGuid id;
    // Units sent (0 for a ride).
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReason.IsValid();
    }

    static FS_TransportResult refusal(const FGameplayTag& reason){
        FS_TransportResult result;
        result.failReason = reason;
        return result;
    }
};

// ---- Message payloads (B09 §7). Gameplay Messages are local to the machine that sends them (Doc02 19.2, TD20). ----

// Transport.PacketSent and Transport.PacketArrived.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportPacketMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) FS_TransportPacket packet;
    // PacketArrived only. A client raising it from replicated state always says Arrived (the host knows more).
    UPROPERTY(BlueprintReadOnly) E_PacketEndReason endReason = E_PacketEndReason::Arrived;
    // Where it was sent from, or where it arrived / fell.
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
};

// Transport.RideStarted and Transport.RideEnded (approved names, A101).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_TransportRideMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid lineId;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<APawn> rider = nullptr;
    UPROPERTY(BlueprintReadOnly) double startTime = 0.0;
    UPROPERTY(BlueprintReadOnly) float duration = 0.0f;
    // RideEnded only.
    UPROPERTY(BlueprintReadOnly) E_RideEndReason reason = E_RideEndReason::Arrived;
};

// Raised on every machine when what is on a line changed (Blueprint presentation: a creak, a UI marker).
// Lives here, not in D_ItemTransportFramework.h: the project's UHT delegate-only-header fix (R01, R05, B07, R02).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_TransportLineChanged, ATransportLinkActor*, line);
```

`Public/ItemTransportFramework/04Delegates/D_ItemTransportFramework.h`

```cpp
#pragma once

// Doc02 §20.3 layout. The dynamic delegate lives in S_ItemTransportFramework.h (UHT delegate-only-header fix).
#include "ItemTransportFramework/01Structs/S_ItemTransportFramework.h"
```

### TR1.3 — Tags (B09 §5, §7; Tag Registry)

`Public/ItemTransportFramework/02Tags/T_ItemTransportFramework.h`

```cpp
#pragma once

#include "NativeGameplayTags.h"

// Declared natively like every built framework; the project has no DefaultGameplayTags.ini entries for these.
// Already defined elsewhere, do not redefine: T_Interaction_Rope (B11 header), T_Cosmetic_Event_Building_PacketSent (B21),
// T_Interaction_FailReason_* (B18), T_Inventory_FailReason_* (R01).

// ---- messages (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_PacketSent);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_PacketArrived);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_RideStarted);    // approved, A101
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_RideEnded);      // approved, A101

// ---- states (§5, TD24) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_InTransit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_Riding);   // PROPOSED name (A101 note)

// ---- refusals (§5, approved A104). Add one DT_ReasonText row per tag (Doc R10 3.9). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_DestinationFull);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_CapReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_WrongWay);
```

`Private/ItemTransportFramework/02Tags/T_ItemTransportFramework.cpp`

```cpp
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_PacketSent, "Transport.PacketSent", "A packet left an end or a partway point (B09 §7). Server; clients raise it locally from the line actor.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_PacketArrived, "Transport.PacketArrived", "A packet left the line: arrived, landed loose or dropped at a break (B09 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_RideStarted, "Transport.RideStarted", "A player started riding a line (B09 3.11, A101).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_RideEnded, "Transport.RideEnded", "A ride ended; the payload carries the reason (B09 §7).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_Idle, "Transport.State.Idle", "Nothing is on the line (B09 §5).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_InTransit, "Transport.State.InTransit", "A packet or a rider is on the line. Also the use tag on the two end pieces (Doc B01 BD12).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_State_Riding, "Transport.State.Riding", "On a player while they ride a line (B09 §5, PROPOSED). Replicated loose tag.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_DestinationFull, "Transport.FailReason.DestinationFull", "The far end's storage cannot take it (B09 3.8, A104).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_CapReached, "Transport.FailReason.CapReached", "Too many packets in transit on this line or in the world (B09 3.10, A104).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Transport_FailReason_WrongWay, "Transport.FailReason.WrongWay", "Sent from the lower end of a one-way line (B09 3.6, A104).");
```

### TR1.4 — The ride seam (TD14)

`Public/ItemTransportFramework/03Interfaces/BPI_RideMovement.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_RideMovement.generated.h"

class ACharacter;

UINTERFACE(BlueprintType)
class UBPI_RideMovement : public UInterface{
    GENERATED_BODY()
};

// Doc R07 owns the RopeRide movement mode (R07 3.6, 3.14); Doc B09 owns when it starts, how long it lasts and what ends it.
// Transport calls these through R01's seam registry. Until R07 exists, UDefaultRideMovement (TEMPORARY) is registered.
// R07 replaces it with one line: UInventoryServices::get(world)->registerSeam(UBPI_RideMovement::StaticClass(), myMover);
class THEAWAKEN_API IBPI_RideMovement{
    GENERATED_BODY()

public:
    // Every machine that shows the rider, once. RopeRide: no walking or sprinting, the body faces travelYaw,
    // the camera turns within RopeRideLookLimit on the owning machine (R07 3.14, Doc B04).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void beginRideMovement(ACharacter* rider, float travelYaw);

    // The host and the owning client, every frame of the ride: where the rider is now (computed, never replicated, 3.3).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void updateRideMovement(ACharacter* rider, FVector location, float travelYaw);

    // Every machine that shows the rider, once. falls = leave into the normal falling state from where the rider is
    // (Doc R03 3.8); otherwise place the rider on its feet at placeAt (Arrived, Disconnected).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void endRideMovement(ACharacter* rider, bool falls, FVector placeAt);
};
```

### TR1.5 — The test stub of the seam

`Private/ItemTransportFramework/Stubs/TransportStubs.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "TransportStubs.generated.h"

// Test only: records what Transport asked of the RopeRide mode and moves nothing.
UCLASS()
class UStubRideMovement : public UObject, public IBPI_RideMovement{
    GENERATED_BODY()

public:
    int32 beginCount = 0;
    int32 updateCount = 0;
    int32 endCount = 0;
    bool lastFalls = false;
    FVector lastPlaceAt = FVector::ZeroVector;
    float lastTravelYaw = 0.0f;

    virtual void beginRideMovement_Implementation(ACharacter* rider, float travelYaw) override;
    virtual void updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw) override;
    virtual void endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt) override;
};
```

`Private/ItemTransportFramework/Stubs/TransportStubs.cpp`

```cpp
#include "ItemTransportFramework/Stubs/TransportStubs.h"

void UStubRideMovement::beginRideMovement_Implementation(ACharacter* rider, float travelYaw){
    beginCount++;
    lastTravelYaw = travelYaw;
}

void UStubRideMovement::updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw){
    updateCount++;
}

void UStubRideMovement::endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt){
    endCount++;
    lastFalls = falls;
    lastPlaceAt = placeAt;
}
```

The default mover (`UDefaultRideMovement`) is written in Section 9, where the ride is built; Section 5 registers it.

### Verify (Section 1)
Clean build. In the editor, *Project Settings → Gameplay Tags* lists `Transport.PacketSent`, `Transport.State.Riding`, `Transport.FailReason.WrongWay` (native tags, read-only).

### Handoff
Doc R07 can already write its RopeRide implementation of `IBPI_RideMovement`.

---

# SECTION 2 — The Line Definition, the Asset Type and Content

**Goal:** one data asset per line type, loaded on every machine, with a data check.
**Spec:** B09 §6 (`TravelSpeed`, `Capacity`, `PresentationType`), Q1–Q21 amendment (`MaxDistance`: rope 30 m, slider 60 m), 3.1 (A104 B09-06: duration = length ÷ speed), 3.6 (advanced line), 3.7 (two prebuilt versions), 3.10 (cap, X-15); Doc02 19.8.
**Depends on:** Section 1.

### TR2.1 — `UDA_TransportLinkDefinition`

`Public/ItemTransportFramework/DA_TransportLinkDefinition.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "DA_TransportLinkDefinition.generated.h"

class UStaticMesh;

// B09 §6: one line type. A new line type is a new asset (plus its B01 piece), never new code (Doc02 19.8).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_TransportLinkDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType(){
        return FPrimaryAssetType(TEXT("TransportLink"));
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override{
        return FPrimaryAssetId(getPrimaryAssetType(), lineDefinitionId);
    }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif

    // TD2: the B01 piece id of this line (Rope, Slider, AdvancedSlider). The line record stores it. Never rename after release.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") FName lineDefinitionId;
    // §5: cosmetic only (3.1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity") E_TransportPresentation presentation = E_TransportPresentation::Rope;

    // A104 (B09-06): the traversal time is the length divided by this, in centimetres per second. Slope ignored (version one).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) float travelSpeed = 500.0f;
    // §6 Capacity: units in one packet (TD5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) int32 capacity = 10;
    // Q1-Q21 amendment MaxDistance (rope 3000, slider 6000). Must equal the B01 piece's maxLineDistance (TD2).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "100")) float maxDistance = 3000.0f;
    // 3.6: an advanced line runs both ways whatever the height difference.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel") bool runsBothWays = false;
    // 3.10 (X-15), TD6: packets in transit on one line at the same time.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Travel", meta = (ClampMin = "1")) int32 maxPacketsInTransit = 4;

    // TD9: the landing spot is this far back from an end point along the line, then down onto the ground.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (ClampMin = "0")) float landingInset = 150.0f;

    // TD27: what a packet looks like (a basket, a crate). Empty = the engine cube.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UStaticMesh> packetMesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look") FVector packetMeshScale = FVector(0.3f);

    // 3.1: TraversalDuration of a line of this type and this length, in seconds.
    float getTraversalDuration(float length) const{
        return length / FMath::Max(1.0f, travelSpeed);
    }
};
```

`Private/ItemTransportFramework/DA_TransportLinkDefinition.cpp`

```cpp
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_TransportLinkDefinition::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto fail = [&context, &result](const FString& text){
        context.AddError(FText::FromString(text));
        result = EDataValidationResult::Invalid;
    };
    if(lineDefinitionId.IsNone()){
        fail(TEXT("lineDefinitionId is empty: it must be the B01 piece id of the line (TD2)."));
    }
    if(travelSpeed <= 0.0f){
        fail(TEXT("travelSpeed must be above zero (A104)."));
    }
    if(capacity < 1 || maxPacketsInTransit < 1){
        fail(TEXT("capacity and maxPacketsInTransit must be at least 1 (3.10)."));
    }
    if(maxDistance <= 0.0f){
        fail(TEXT("maxDistance must be above zero (Q1-Q21 amendment)."));
    }
    // The cross-check against the B01 piece (maxLineDistance, lineActorClass) needs the catalogs: Awaken.Transport.Validate (TR13).
    return result;
}
#endif
```

### TR2.2 — Register the asset type (`Config/DefaultGame.ini`)

Under `[/Script/Engine.AssetManagerSettings]`, next to the `Recipe` line:

```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="TransportLink",AssetBaseClass="/Script/TheAwaken.DA_TransportLinkDefinition",bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Awaken/Transport")),SpecificAssets=,Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

Loading happens in the subsystem (TR5.3), on every machine: clients need `travelSpeed` and `runsBothWays` to draw packets and to show the right prompt.

### TR2.3 — Content (editor)

In `/Game/Awaken/Transport` (new folder), create three *Data Asset → DA_TransportLinkDefinition*:

| Asset | lineDefinitionId | presentation | travelSpeed | capacity | maxDistance | runsBothWays | maxPacketsInTransit |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `DA_Transport_Rope` | `Rope` | Rope | 500 | 1 | 3000 | off | 4 |
| `DA_Transport_Slider` | `Slider` | Slider | 800 | 20 | 6000 | off | 4 |
| `DA_Transport_AdvancedSlider` | `AdvancedSlider` | Slider | 800 | 20 | 6000 | **on** | 4 |

All numbers are PROPOSED test values except the two distances (designer-confirmed starting values, to be changed in testing). A manual rope has no storage at either end (3.4), so its capacity only matters if a designer later builds a rope between two container pieces.

Then the B01 side (the B01 guide's content, BU3):
- `DA_Piece_Rope` (already exists, TwoPoint, `maxLineDistance` 3000): set **`lineActorClass` = `TransportLinkActor`**.
- If not there yet, create `DA_Piece_Slider` and `DA_Piece_AdvancedSlider` the same way (TwoPoint, `maxLineDistance` 6000, `manuallyBuildable` off, `lineActorClass` = `TransportLinkActor`), and the B01 blueprints that use them (`isLine = true`, `lineDefinitionId` = `Slider` / `AdvancedSlider`). For the **storage version** (3.7), the end-slot pieces of the blueprint are container pieces (`pieceActorClass` = a Blueprint child of `ABuildingPieceActor` carrying a `UContainerComponent`, B01 BD13); for the **no-storage version**, plain posts.

### Verify (Section 2)
- *Tools → Data Validation* on `/Game/Awaken/Transport`: 0 errors.
- An asset with `lineDefinitionId` empty or `travelSpeed` 0 shows the error.

### Handoff
Line types exist as data. Section 13's `Awaken.Transport.Validate` adds the cross-check against the B01 pieces.

---

# SECTION 3 — The Pure Rules (no world, unit-tested)

**Goal:** every rule of direction, height, partway travel and geometry as plain functions, tested without a world.
**Spec:** B09 3.1 (A104: duration = length ÷ speed), 3.3 (position computed from start time + duration), 3.5 (A104 B09-03: straight line), 3.6 (direction, margin, lock, inclusive checks), 3.11 (A97, A100, A109: partway share, closer end, first end on a tie).
**Depends on:** Section 1.

### Files

```
Public/ItemTransportFramework/TransportMath.h          (new)
Private/ItemTransportFramework/TransportMath.cpp       (new)
Private/ItemTransportFramework/Tests/TransportMathTests.cpp   (new)
```

### TR3.1 — `TransportMath.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"

class UDA_TransportLinkDefinition;

// Everything about one line that does not change while it exists. Built from the B01 record on the host, or from the
// line actor's replicated points on a client. Plain struct: never replicated, never saved.
struct FS_TransportLineShape{
    FGuid lineId;
    FName definitionId;
    const UDA_TransportLinkDefinition* definition = nullptr;
    FVector pointA = FVector::ZeroVector;
    FVector pointB = FVector::ZeroVector;
    FGuid endPieceIdA;
    FGuid endPieceIdB;
    float length = 0.0f;
    // TraversalDuration (3.1): length / travelSpeed, computed from the placed length (A104).
    float fullDuration = 0.0f;
    bool bothWays = false;
    // One-way lines: where everything goes (3.6).
    E_LineEnd lowerEnd = E_LineEnd::B;

    const FVector& pointOf(E_LineEnd end) const{
        return end == E_LineEnd::A ? pointA : pointB;
    }

    const FGuid& pieceOf(E_LineEnd end) const{
        return end == E_LineEnd::A ? endPieceIdA : endPieceIdB;
    }
};

// Options of a command. Tests and dev commands skip the player checks (range, state), never the line rules.
struct FS_TransportCheckOptions{
    bool skipPlayerChecks = false;
};

// The pure rules of Doc B09. The subsystem and the line actor call these; TransportMathTests.cpp calls the same functions.
struct THEAWAKEN_API FTransportMath{
    // 3.6: an advanced line always; otherwise ends whose heights differ by at most the margin. Inclusive (S4-F35).
    static bool runsBothWays(const FVector& pointA, const FVector& pointB, bool isAdvanced, float heightMargin);
    // 3.6: the end things travel to on a one-way line.
    static E_LineEnd getLowerEnd(const FVector& pointA, const FVector& pointB);
    static E_LineEnd otherEnd(E_LineEnd end);
    // 0 for end A, 1 for end B.
    static float endFraction(E_LineEnd end);
    static E_LineDirection directionToward(E_LineEnd destination);
    // 3.6: a send from storage at `from` (toward the other end). One-way lines: never from the lower end.
    static bool canLeaveFrom(E_LineEnd from, bool bothWays, E_LineEnd lowerEnd);
    // 3.6 (S4-F14): a two-way line carries one direction at a time. Free, or already that way.
    static bool directionAllows(E_LineDirection lineState, E_LineDirection wanted);
    // 3.11: where a ride or a carried item starting at `fraction` goes. One-way: the lower end (A97). Both ways: the
    // closer end, end A on an exact tie (A109 XQ-S7-17); from inside an end zone, the other end (TD13).
    static E_LineEnd getDestinationFrom(float fraction, float length, bool bothWays, E_LineEnd lowerEnd, float endZoneLength);
    // A100: a start partway lasts the share of the line that is left.
    static float travelDuration(float fullDuration, float fromFraction, float toFraction);
    // 3.3: where on the line (0..1) something is at `now`.
    static float fractionAt(double now, double startTime, float duration, float fromFraction, float toFraction);
    static FVector pointAt(const FVector& pointA, const FVector& pointB, float fraction);
    // The fraction of the point of A-B closest to `point`.
    static float projectFraction(const FVector& pointA, const FVector& pointB, const FVector& point);
    // TD12 (S4-F12): the fraction where an aim segment from the eye comes closest to the line.
    static float boardingFraction(const FVector& pointA, const FVector& pointB, const FVector& eye, const FVector& aimDirection, float aimLength);
    // TD18 (A104 B09-03): the straight line, thickened by `radius`, touches the box.
    static bool segmentTouchesBox(const FVector& pointA, const FVector& pointB, float radius, const FBox& box);
    // 3.11: the yaw a rider faces (the direction of travel, flattened). fallbackYaw for a vertical or empty span.
    static float travelYaw(const FVector& pointA, const FVector& pointB, float fromFraction, float toFraction, float fallbackYaw);
    // 3.11: which ride ends leave the rider falling where they are (A92, A94, A97, S4-F10). Arrived and Disconnected place them.
    static bool rideEndFalls(E_RideEndReason reason);
};
```

### TR3.2 — `TransportMath.cpp`

```cpp
#include "ItemTransportFramework/TransportMath.h"

bool FTransportMath::runsBothWays(const FVector& pointA, const FVector& pointB, bool isAdvanced, float heightMargin){
    return isAdvanced || FMath::Abs(pointA.Z - pointB.Z) <= heightMargin;
}

E_LineEnd FTransportMath::getLowerEnd(const FVector& pointA, const FVector& pointB){
    return pointB.Z <= pointA.Z ? E_LineEnd::B : E_LineEnd::A;
}

E_LineEnd FTransportMath::otherEnd(E_LineEnd end){
    return end == E_LineEnd::A ? E_LineEnd::B : E_LineEnd::A;
}

float FTransportMath::endFraction(E_LineEnd end){
    return end == E_LineEnd::A ? 0.0f : 1.0f;
}

E_LineDirection FTransportMath::directionToward(E_LineEnd destination){
    return destination == E_LineEnd::B ? E_LineDirection::AToB : E_LineDirection::BToA;
}

bool FTransportMath::canLeaveFrom(E_LineEnd from, bool bothWays, E_LineEnd lowerEnd){
    return bothWays || from != lowerEnd;
}

bool FTransportMath::directionAllows(E_LineDirection lineState, E_LineDirection wanted){
    return lineState == E_LineDirection::Free || lineState == wanted;
}

E_LineEnd FTransportMath::getDestinationFrom(float fraction, float length, bool bothWays, E_LineEnd lowerEnd, float endZoneLength){
    if(!bothWays){
        return lowerEnd;
    }
    const float clamped = FMath::Clamp(fraction, 0.0f, 1.0f);
    const float toA = clamped * length;
    const float toB = (1.0f - clamped) * length;
    // TD13: a player standing at an end goes to the far end.
    if(toA <= endZoneLength && toA < toB){
        return E_LineEnd::B;
    }
    if(toB <= endZoneLength && toB < toA){
        return E_LineEnd::A;
    }
    // A109: the closer end; the first defined end (A) on an exact tie.
    return toB < toA ? E_LineEnd::B : E_LineEnd::A;
}

float FTransportMath::travelDuration(float fullDuration, float fromFraction, float toFraction){
    return fullDuration * FMath::Abs(toFraction - fromFraction);
}

float FTransportMath::fractionAt(double now, double startTime, float duration, float fromFraction, float toFraction){
    if(duration <= KINDA_SMALL_NUMBER){
        return toFraction;
    }
    const float alpha = FMath::Clamp(static_cast<float>((now - startTime) / duration), 0.0f, 1.0f);
    return FMath::Lerp(fromFraction, toFraction, alpha);
}

FVector FTransportMath::pointAt(const FVector& pointA, const FVector& pointB, float fraction){
    return FMath::Lerp(pointA, pointB, FMath::Clamp(fraction, 0.0f, 1.0f));
}

float FTransportMath::projectFraction(const FVector& pointA, const FVector& pointB, const FVector& point){
    const FVector span = pointB - pointA;
    const double lengthSquared = span.SizeSquared();
    if(lengthSquared <= KINDA_SMALL_NUMBER){
        return 0.0f;
    }
    return FMath::Clamp(static_cast<float>(FVector::DotProduct(point - pointA, span) / lengthSquared), 0.0f, 1.0f);
}

float FTransportMath::boardingFraction(const FVector& pointA, const FVector& pointB, const FVector& eye, const FVector& aimDirection, float aimLength){
    FVector onLine = pointA;
    FVector onAim = eye;
    FMath::SegmentDistToSegmentSafe(pointA, pointB, eye, eye + aimDirection.GetSafeNormal() * aimLength, onLine, onAim);
    return projectFraction(pointA, pointB, onLine);
}

bool FTransportMath::segmentTouchesBox(const FVector& pointA, const FVector& pointB, float radius, const FBox& box){
    const FBox grown = box.ExpandBy(radius);
    if(grown.IsInside(pointA) || grown.IsInside(pointB)){
        return true;
    }
    const FVector span = pointB - pointA;
    if(span.IsNearlyZero()){
        return false;
    }
    return FMath::LineBoxIntersection(grown, pointA, pointB, span);
}

float FTransportMath::travelYaw(const FVector& pointA, const FVector& pointB, float fromFraction, float toFraction, float fallbackYaw){
    FVector travel = pointAt(pointA, pointB, toFraction) - pointAt(pointA, pointB, fromFraction);
    travel.Z = 0.0f;
    return travel.IsNearlyZero() ? fallbackYaw : travel.Rotation().Yaw;
}

bool FTransportMath::rideEndFalls(E_RideEndReason reason){
    return reason != E_RideEndReason::Arrived && reason != E_RideEndReason::Disconnected;
}
```

### TR3.3 — Tier 1 tests (`TransportMathTests.cpp`)

```cpp
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ItemTransportFramework/TransportMath.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathDirectionTest, "Awaken.Transport.Math.Direction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathDirectionTest::RunTest(const FString& Parameters){
    // 3.6: the designer's example (35 m and 30 m) runs both ways; exactly the margin too (inclusive, S4-F35); 1 cm more does not.
    TestTrue(TEXT("35 m and 30 m run both ways"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 3500.0f), FVector(1000.0f, 0.0f, 3000.0f), false, 1000.0f));
    TestTrue(TEXT("exactly the margin runs both ways"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 1000.0f), FVector(1000.0f, 0.0f, 0.0f), false, 1000.0f));
    TestFalse(TEXT("1 cm over the margin is one way"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 1001.0f), FVector(1000.0f, 0.0f, 0.0f), false, 1000.0f));
    TestTrue(TEXT("an advanced line runs both ways at any height"), FTransportMath::runsBothWays(FVector(0.0f, 0.0f, 5000.0f), FVector(1000.0f, 0.0f, 0.0f), true, 1000.0f));
    TestTrue(TEXT("the lower end"), FTransportMath::getLowerEnd(FVector(0.0f, 0.0f, 1500.0f), FVector(1000.0f, 0.0f, 0.0f)) == E_LineEnd::B);
    TestTrue(TEXT("one way: leaves the higher end"), FTransportMath::canLeaveFrom(E_LineEnd::A, false, E_LineEnd::B));
    TestFalse(TEXT("one way: never leaves the lower end"), FTransportMath::canLeaveFrom(E_LineEnd::B, false, E_LineEnd::B));
    TestTrue(TEXT("a free line allows either way"), FTransportMath::directionAllows(E_LineDirection::Free, E_LineDirection::BToA));
    TestTrue(TEXT("a locked line allows its own way"), FTransportMath::directionAllows(E_LineDirection::AToB, E_LineDirection::AToB));
    TestFalse(TEXT("a locked line refuses the other way (S4-F14)"), FTransportMath::directionAllows(E_LineDirection::AToB, E_LineDirection::BToA));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathDestinationTest, "Awaken.Transport.Math.Destination", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathDestinationTest::RunTest(const FString& Parameters){
    const float length = 4000.0f;
    const float zone = 300.0f;
    // One-way: always the lower end, from anywhere (A97, the 40 m rope example).
    TestTrue(TEXT("one way, middle -> lower end"), FTransportMath::getDestinationFrom(0.5f, length, false, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("one way, near the lower end -> lower end"), FTransportMath::getDestinationFrom(0.95f, length, false, E_LineEnd::A, zone) == E_LineEnd::A);
    // Both ways: the closer end (A109), A on an exact tie.
    TestTrue(TEXT("both ways, 30 percent -> A"), FTransportMath::getDestinationFrom(0.3f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    TestTrue(TEXT("both ways, 70 percent -> B"), FTransportMath::getDestinationFrom(0.7f, length, true, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("both ways, exact tie -> A"), FTransportMath::getDestinationFrom(0.5f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    // TD13: at an end, the far end.
    TestTrue(TEXT("both ways, standing at A -> B"), FTransportMath::getDestinationFrom(0.02f, length, true, E_LineEnd::B, zone) == E_LineEnd::B);
    TestTrue(TEXT("both ways, standing at B -> A"), FTransportMath::getDestinationFrom(0.99f, length, true, E_LineEnd::B, zone) == E_LineEnd::A);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathTravelTest, "Awaken.Transport.Math.Travel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathTravelTest::RunTest(const FString& Parameters){
    // A100: from the middle, half the time.
    TestEqual(TEXT("half the line, half the time"), FTransportMath::travelDuration(10.0f, 0.5f, 1.0f), 5.0f);
    TestEqual(TEXT("the whole line, the whole time"), FTransportMath::travelDuration(10.0f, 1.0f, 0.0f), 10.0f);
    // 3.3: position from start time and duration only.
    TestEqual(TEXT("not started"), FTransportMath::fractionAt(100.0, 100.0, 10.0f, 0.0f, 1.0f), 0.0f);
    TestEqual(TEXT("halfway in time"), FTransportMath::fractionAt(105.0, 100.0, 10.0f, 0.0f, 1.0f), 0.5f);
    TestEqual(TEXT("clamped after arrival"), FTransportMath::fractionAt(130.0, 100.0, 10.0f, 1.0f, 0.0f), 0.0f);
    TestEqual(TEXT("a partway start"), FTransportMath::fractionAt(102.5, 100.0, 5.0f, 0.5f, 1.0f), 0.75f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTransportMathGeometryTest, "Awaken.Transport.Math.Geometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FTransportMathGeometryTest::RunTest(const FString& Parameters){
    const FVector a(0.0f, 0.0f, 1000.0f);
    const FVector b(4000.0f, 0.0f, 1000.0f);
    // S4-F12: standing under the middle of a 40 m rope and looking up boards at the middle.
    const float under = FTransportMath::boardingFraction(a, b, FVector(2000.0f, 0.0f, 170.0f), FVector(0.0f, 0.0f, 1.0f), 2000.0f);
    TestTrue(TEXT("under the middle boards at the middle"), FMath::IsNearlyEqual(under, 0.5f, 0.01f));
    TestTrue(TEXT("projection"), FMath::IsNearlyEqual(FTransportMath::projectFraction(a, b, FVector(1000.0f, 300.0f, 0.0f)), 0.25f, 0.001f));
    // A104 B09-03: the straight line, never the sag.
    TestTrue(TEXT("a tree box on the line touches it"), FTransportMath::segmentTouchesBox(a, b, 8.0f, FBox(FVector(1900.0f, -100.0f, 0.0f), FVector(2100.0f, 100.0f, 995.0f))));
    TestFalse(TEXT("a tree box below the line does not"), FTransportMath::segmentTouchesBox(a, b, 8.0f, FBox(FVector(1900.0f, -100.0f, 0.0f), FVector(2100.0f, 100.0f, 900.0f))));
    return true;
}

#endif
```

### Verify (Section 3)
Session Frontend → Automation → `Awaken.Transport.Math`: 4/4 pass.

### Handoff
The rules exist once. Nothing else in the guide re-implements a direction or a duration rule.

---

# SECTION 4 — The B01 Patch: `removeLine` and `onLineRemoved`

**Goal:** Transport hears every line removal from the record's owner, even for a line whose area is not loaded, and can remove one line itself (the regrown tree).
**Spec:** B09 3.5 (a regrown tree destroys the rope; a line goes when an end goes; no refund, S4-F16), 3.10 (items on a destroyed line drop at the break point, ST-06); B01 3.13; TD17.
**Depends on:** Section 3, and the B01 guide's BU9.

This is a patch to **B01's files** (owner: Building, Yasir). It changes no Building rule: removing a line still gives no refund and still destroys its view.

### TR4.1 — The cause enum (B01's `E_BuildingFramework.h`, after `E_PieceRemovalReason`)

```cpp
// Doc B09 guide TR4: why a line left the registry. Passed to onLineRemoved.
UENUM(BlueprintType)
enum class E_LineRemovalCause : uint8{
    EndRemoved,     // an end piece was demolished, collapsed, destroyed or moved (3.13)
    TreeRegrowth,   // a regrown tree touches the straight line (Doc B09 3.5, Doc B08 3.5)
    Removed         // a dev command or a test
};
```

### TR4.2 — Header additions to `UBuildingSubsystem` (`BuildingSubsystem.h`)

Above the class (file scope, after the includes):

```cpp
// Doc B09 guide TR4. Host only. Raised just before a line record is removed, while it can still be read.
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_BuildingLineRemoved, const FS_LineRecord&, E_LineRemovalCause);
// Doc B09 guide TR4. Host only. Raised at the start of clearAll() (a restore), while every record can still be read.
DECLARE_MULTICAST_DELEGATE(FD_BuildingLinesCleared);
```

Public, in the Section 9 block:

```cpp
    // Doc B09 guide TR4. Host. Removes one line record and its view. No refund of its own (S4-F16).
    // Raises onLineRemoved first, so Transport drops what is on the line at the break point (ST-06).
    void removeLine(const FGuid& lineId, E_LineRemovalCause cause);
    // Doc B09 guide TR4. Host: the loaded view of a line, or null.
    ABuildingLineActor* findLineActor(const FGuid& lineId) const;
    // Doc B09 guide TR4. Host only. Bound by UTransportSubsystem.
    FD_BuildingLineRemoved onLineRemoved;
    // Doc B09 guide TR4. Host only. clearAll() empties carrier->lines without removeLine (no per-line message, no drops):
    // Transport discards every packet and ends every ride, because nothing in transit survives a load (B09 3.9, §8, A93).
    FD_BuildingLinesCleared onLinesCleared;
```

### TR4.3 — `BuildingSubsystemLines.cpp`: one removal path

Add the two functions and replace `removeLinesAttachedTo` with this version (its record loop now calls `removeLine`):

```cpp
void UBuildingSubsystem::removeLine(const FGuid& lineId, E_LineRemovalCause cause){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    const FS_LineRecord* found = carrier != nullptr ? carrier->lines.Find(lineId) : nullptr;
    if(found == nullptr){
        return;
    }
    const FS_LineRecord record = *found;   // a copy: listeners read it while the map changes
    onLineRemoved.Broadcast(record, cause);   // Doc B09: the rider falls, packets drop at the break point
    carrier->lines.Remove(lineId);   // no refund of its own (S4-F16)
    TWeakObjectPtr<ABuildingLineActor> actor;
    if(lineViews.RemoveAndCopyValue(lineId, actor) && actor.IsValid()){
        actor->Destroy();
    }
    BUILD_LOG(Log, this, "Line %s removed (%s)", *lineId.ToString(), *UEnum::GetValueAsString(cause));
}

ABuildingLineActor* UBuildingSubsystem::findLineActor(const FGuid& lineId) const{
    const TWeakObjectPtr<ABuildingLineActor>* found = lineViews.Find(lineId);
    return found != nullptr ? found->Get() : nullptr;
}

void UBuildingSubsystem::removeLinesAttachedTo(const FGuid& pieceId){
    UBuildingRegistryCarrierComponent* carrier = getCarrier();
    if(carrier == nullptr){
        return;
    }
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_LineRecord>& line : carrier->lines){
        if(line.Value.endPieceIdA == pieceId || line.Value.endPieceIdB == pieceId){
            doomed.Add(line.Key);
        }
    }
    for(const FGuid& lineId : doomed){
        removeLine(lineId, E_LineRemovalCause::EndRemoved);   // 3.13: a line whose end goes away is removed
    }
    // A held first point on that piece is discarded too (S4-F33).
    for(auto iterator = pendingLineStarts.CreateIterator(); iterator; ++iterator){
        if(iterator->Value.endPieceId == pieceId){
            iterator.RemoveCurrent();
        }
    }
}
```

> Order matters and is already right in B01: `takeDownPiece` calls `removeLinesAttachedTo` **before** it unregisters and removes the end piece, so Transport can still unregister its use on the piece actor (TD19).

### TR4.4 — `BuildingSubsystemSave.cpp`: tell Transport before a restore clears everything

`clearAll()` (B01 BU13.2) destroys the line views and resets `carrier->lines` directly. Make its **first line**:

```cpp
    onLinesCleared.Broadcast();   // Doc B09 guide TR4: traffic on the lines is discarded, never saved (B09 3.9, A93)
```

Without it, packets that were on a line when the game was saved would still arrive after the load (the restore brings back the same line ids), and a rider from before the load would keep its Riding state.

### Verify (Section 4)
Clean build. B01's `Awaken.Building` "Lines" tests still pass (demolishing an end removes the line, no refund). A temporary lambda bound to `onLineRemoved` logs once per removed line.

### Handoff
Building has one public way to remove a line and tells listeners first. Transport binds it in TR10.

---

# SECTION 5 — The Transport Subsystem Core

**Goal:** the host-side owner of everything on a line: definitions, the clock, the busy-line state, the direction, the end-piece uses, the mirror on the line actor, and the one timer.
**Spec:** B09 §2 (an active subset, no cost for idle lines), 3.3, 3.6 (direction derived, never saved), 3.10 (records, arrival by absolute time, cap), §4 (`GetLinkState`), §8 (nothing in transit is saved); Doc02 19.1 ("server only" + the line actor as the carrier), 19.4.
**Depends on:** Sections 2–4.

### Design rules this section enforces

- **One owner of traffic.** Only `UTransportSubsystem` on the host changes what is on a line. The line actor is a mirror (3.3, S4-F17): it never decides anything.
- **No tick.** One world timer is set for the earliest arrival; it is cleared when nothing is in transit (§2).
- **Derived, not stored.** The direction of a line is computed from what is on it (3.6). Nothing here is saved (3.9, §8).
- **Lines are records.** A line is read from the B01 record (`describeLine`), so it works while its area is unloaded (3.10). An actor is only needed to draw.

### Files

```
Public/ItemTransportFramework/TransportSubsystem.h      (empty file filled)
Private/ItemTransportFramework/TransportSubsystem.cpp   (empty file filled)
```

### TR5.1 — `TransportSubsystem.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/01Structs/S_ItemTransportFramework.h"
#include "BuildingFramework/00Enums/E_BuildingFramework.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "TransportSubsystem.generated.h"

class ACharacter;
class APawn;
class APlayerState;
class ATransportLinkActor;
class UAbilitySystemComponent;
class UDA_TransportLinkDefinition;
class UInventoryData;

// One line that has something on it. Host only: never replicated (the line actor mirrors it, 3.3), never saved (3.9).
struct FS_TransportLineRuntime{
    FGuid lineId;
    TArray<FS_TransportPacket> packets;
    // TD4: the real items of each packet, by packetId.
    TMap<FGuid, TArray<FS_InventoryEntry>> cargo;
    FS_TransportRide ride;
    // TD19: the actor registered as the user of the two end pieces while the line is busy.
    TWeakObjectPtr<AActor> useUser;
    bool usesRegistered = false;
    // TD16: the rider's Player.State.Incapacitated watch (Section 9).
    TWeakObjectPtr<UAbilitySystemComponent> riderAbilitySystem;
    FDelegateHandle incapacitatedHandle;

    bool isBusy() const{
        return packets.Num() > 0 || ride.isActive();
    }
};

// B09 §2: the transport subsystem. The logic of every line lives here; Building keeps the line records (TD1).
UCLASS()
class THEAWAKEN_API UTransportSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UTransportSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ---- definitions (TD2). Loaded on every machine. ----
    const UDA_TransportLinkDefinition* getDefinition(FName lineDefinitionId) const;
    void registerDefinition(UDA_TransportLinkDefinition* definition);
    void resetDefinitionsForTest();
    // Awaken.Transport.Validate (TR13): every definition against its B01 piece, and every B01 line piece has one.
    void validateDefinitions(TArray<FString>& outErrors) const;

    // ---- the shape of a line ----
    // Any machine: from the points and the definition id. False for an unknown definition.
    bool makeShape(const FGuid& lineId, FName definitionId, const FVector& pointA, const FVector& pointB, const FGuid& endPieceIdA, const FGuid& endPieceIdB, FS_TransportLineShape& outShape) const;
    // Host: from the B01 line record. False when the line does not exist (any more).
    bool describeLine(const FGuid& lineId, FS_TransportLineShape& outShape) const;

    // ---- §4 queries ----
    // Host. A client reads the line actor (getPackets / getRide) instead.
    FS_TransportLinkState getLinkState(const FGuid& lineId) const;
    // 3.6: derived from what is on the line, never stored (A103).
    static E_LineDirection directionOf(const TArray<FS_TransportPacket>& packets, const FS_TransportRide& ride);
    // Host: the rider map. Client: the replicated Transport.State.Riding tag.
    bool isRiding(const APawn* pawn) const;
    int32 getPacketsInTransitTotal() const;
    // Host, TD8: the storage of that end, or null when the end has none.
    UInventoryData* findEndStorage(const FS_TransportLineShape& shape, E_LineEnd end) const;
    // Any machine, TD9. ignoreActor: the line actor itself.
    FVector getLandingSpot(const FS_TransportLineShape& shape, E_LineEnd end, const AActor* ignoreActor = nullptr) const;
    // Any machine: where a rider stands after being released at that end (the landing spot plus the capsule).
    FVector getRiderPlacement(const FS_TransportLineShape& shape, E_LineEnd end, const ACharacter* rider, const AActor* ignoreActor = nullptr) const;

    // ---- the clock (TD3) ----
    double now() const;
    // Tests: >= 0 freezes the clock there and stops the timer (the test calls processDue). < 0 = the real clock again.
    void setTestNow(double newTestNow);
    // Runs every arrival and every ride end that is due now. The timer calls it.
    void processDue();
    // Dev command and tests: everything on every line arrives now.
    void devFinishAll();

    // ---- seams and views ----
    // The IBPI_RideMovement implementation (TD14), from R01's seam registry. Null only before Section 9 is built.
    UObject* getRideMovement() const;
    // Host: the loaded line actor, or null.
    ATransportLinkActor* findLineActor(const FGuid& lineId) const;

protected:
    bool isServer() const;
    void loadAllDefinitions();
    FS_TransportLineRuntime& findOrAddRuntime(const FGuid& lineId);
    const FS_TransportLineRuntime* findRuntime(const FGuid& lineId) const;
    // What a check reads about a line's traffic: the runtime on the host, the actor's replicated copy on a client.
    void getTraffic(const FGuid& lineId, const ATransportLinkActor* line, TArray<FS_TransportPacket>& outPackets, FS_TransportRide& outRide) const;

    // ---- shared checks (Doc02 19.6) ----
    FGameplayTag checkPlayerNear(const APawn* pawn, const FVector& point, float range) const;
    FGameplayTag checkCap(const FS_TransportLineShape& shape, int32 packetsOnLine) const;
    // TD7: units of that item already travelling toward that end of that line.
    int32 countInTransitTo(const FGuid& lineId, E_LineEnd end, FName itemId) const;

    // ---- after every change ----
    // Uses on the end pieces (TD19), the mirror on the actor (3.3), the timer.
    void afterChange(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape);
    void updateUses(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape);
    void syncActor(const FS_TransportLineRuntime& runtime) const;
    void scheduleNext();
    void processDueAt(double time);
    // Forgets runtimes with nothing on them (an idle line costs nothing, §2).
    void pruneIdle();

    // ---- filled by later sections (TR5.3 has TEMPORARY bodies) ----
    void deliverPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const FGuid& packetId);   // TR7
    void endRide(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, E_RideEndReason reason);         // TR9

    // ---- helpers ----
    void spawnLoose(const FS_InventoryEntry& entry, const FVector& location) const;
    void broadcastPacket(const FGameplayTag& channel, const FS_TransportPacket& packet, E_PacketEndReason reason, const FVector& location) const;
    void broadcastRide(const FGameplayTag& channel, const FGuid& lineId, const FS_TransportRide& ride, E_RideEndReason reason) const;
    void raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, const AActor* instigator) const;
    static UAbilitySystemComponent* findAbilitySystem(const APawn* pawn);

    UPROPERTY() TMap<FName, TObjectPtr<UDA_TransportLinkDefinition>> definitions;
    TMap<FGuid, FS_TransportLineRuntime> runtimes;
    TMap<TWeakObjectPtr<APawn>, FGuid> riderLines;
    FTimerHandle dueTimer;
    double testNow = -1.0;
};
```

### TR5.2 — `TransportSubsystem.cpp` (core)

```cpp
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- lifecycle

UTransportSubsystem* UTransportSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UTransportSubsystem>() : nullptr;
}

bool UTransportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTransportSubsystem::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // Building's subsystem first: Section 10 binds its onLineRemoved here.
    Collection.InitializeDependency<UBuildingSubsystem>();
    loadAllDefinitions();
    TRANSPORT_LOG(Log, this, "Transport framework started (%d line type(s))", definitions.Num());
}

void UTransportSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(dueTimer);
    }
    runtimes.Reset();
    riderLines.Reset();
    Super::Deinitialize();
}

bool UTransportSubsystem::isServer() const{
    const UWorld* world = GetWorld();
    return world != nullptr && world->GetNetMode() != NM_Client;
}

// ---------------------------------------------------------------- definitions

void UTransportSubsystem::loadAllDefinitions(){
    UAssetManager* manager = UAssetManager::GetIfInitialized();
    if(manager == nullptr){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    manager->GetPrimaryAssetIdList(UDA_TransportLinkDefinition::getPrimaryAssetType(), ids);
    for(const FPrimaryAssetId& id : ids){
        registerDefinition(Cast<UDA_TransportLinkDefinition>(manager->GetPrimaryAssetPath(id).TryLoad()));
    }
}

void UTransportSubsystem::registerDefinition(UDA_TransportLinkDefinition* definition){
    if(definition == nullptr || definition->lineDefinitionId.IsNone()){
        TRANSPORT_LOG(Error, this, "A transport definition without lineDefinitionId was not registered (%s)", *GetNameSafe(definition));
        return;
    }
    if(definitions.Contains(definition->lineDefinitionId)){
        TRANSPORT_LOG(Error, this, "Duplicate transport definition %s: %s was not registered", *definition->lineDefinitionId.ToString(), *definition->GetName());
        return;
    }
    definitions.Add(definition->lineDefinitionId, definition);
}

void UTransportSubsystem::resetDefinitionsForTest(){
    definitions.Reset();
}

const UDA_TransportLinkDefinition* UTransportSubsystem::getDefinition(FName lineDefinitionId) const{
    const TObjectPtr<UDA_TransportLinkDefinition>* found = definitions.Find(lineDefinitionId);
    return found != nullptr ? found->Get() : nullptr;
}

void UTransportSubsystem::validateDefinitions(TArray<FString>& outErrors) const{
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    if(catalog == nullptr){
        outErrors.Add(TEXT("Transport: no building catalog, nothing can be checked"));
        return;
    }
    for(const TPair<FName, TObjectPtr<UDA_TransportLinkDefinition>>& pair : definitions){
        const UDA_TransportLinkDefinition* definition = pair.Value;
        const UDA_BuildingPieceDefinition* piece = catalog->getPiece(pair.Key);
        if(definition == nullptr){
            continue;
        }
        if(piece == nullptr || !piece->isTwoPoint()){
            outErrors.Add(FString::Printf(TEXT("transport %s: there is no TwoPoint B01 piece with that id (TD2)"), *pair.Key.ToString()));
            continue;
        }
        if(!FMath::IsNearlyEqual(piece->maxLineDistance, definition->maxDistance, 1.0f)){
            outErrors.Add(FString::Printf(TEXT("transport %s: maxDistance %.0f differs from the B01 piece's maxLineDistance %.0f (TD2)"), *pair.Key.ToString(), definition->maxDistance, piece->maxLineDistance));
        }
        UClass* actorClass = piece->lineActorClass.LoadSynchronous();
        if(actorClass == nullptr || !actorClass->IsChildOf(ATransportLinkActor::StaticClass())){
            outErrors.Add(FString::Printf(TEXT("transport %s: the B01 piece's lineActorClass must be TransportLinkActor or a child (TD1)"), *pair.Key.ToString()));
        }
    }
    for(const TPair<FName, TObjectPtr<UDA_BuildingPieceDefinition>>& pair : catalog->getAllPieces()){
        if(pair.Value != nullptr && pair.Value->isTwoPoint() && !definitions.Contains(pair.Key)){
            outErrors.Add(FString::Printf(TEXT("B01 line piece %s has no transport definition: it would be a line that moves nothing"), *pair.Key.ToString()));
        }
    }
}

// ---------------------------------------------------------------- shape

bool UTransportSubsystem::makeShape(const FGuid& lineId, FName definitionId, const FVector& pointA, const FVector& pointB, const FGuid& endPieceIdA, const FGuid& endPieceIdB, FS_TransportLineShape& outShape) const{
    const UDA_TransportLinkDefinition* definition = getDefinition(definitionId);
    if(definition == nullptr){
        return false;
    }
    outShape.lineId = lineId;
    outShape.definitionId = definitionId;
    outShape.definition = definition;
    outShape.pointA = pointA;
    outShape.pointB = pointB;
    outShape.endPieceIdA = endPieceIdA;
    outShape.endPieceIdB = endPieceIdB;
    outShape.length = FVector::Dist(pointA, pointB);
    outShape.fullDuration = definition->getTraversalDuration(outShape.length);   // 3.1, A104
    outShape.bothWays = FTransportMath::runsBothWays(pointA, pointB, definition->runsBothWays, UTransportSettings::get()->bothWaysHeightMargin);
    outShape.lowerEnd = FTransportMath::getLowerEnd(pointA, pointB);
    return true;
}

bool UTransportSubsystem::describeLine(const FGuid& lineId, FS_TransportLineShape& outShape) const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const FS_LineRecord* record = building != nullptr ? building->findLineRecord(lineId) : nullptr;
    if(record == nullptr){
        return false;
    }
    return makeShape(record->lineId, record->definitionId, record->pointA, record->pointB, record->endPieceIdA, record->endPieceIdB, outShape);
}

// ---------------------------------------------------------------- queries

FS_TransportLinkState UTransportSubsystem::getLinkState(const FGuid& lineId) const{
    FS_TransportLinkState state;
    state.lineId = lineId;
    state.stateTag = T_Transport_State_Idle;
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return state;
    }
    state.definitionId = shape.definitionId;
    state.runsBothWays = shape.bothWays;
    state.lowerEnd = shape.lowerEnd;
    state.length = shape.length;
    state.traversalDuration = shape.fullDuration;
    state.hasStorageA = findEndStorage(shape, E_LineEnd::A) != nullptr;
    state.hasStorageB = findEndStorage(shape, E_LineEnd::B) != nullptr;
    getTraffic(lineId, nullptr, state.packets, state.ride);
    state.direction = directionOf(state.packets, state.ride);
    if(state.packets.Num() > 0 || state.ride.isActive()){
        state.stateTag = T_Transport_State_InTransit;
    }
    return state;
}

E_LineDirection UTransportSubsystem::directionOf(const TArray<FS_TransportPacket>& packets, const FS_TransportRide& ride){
    if(ride.isActive()){
        return ride.getDirection();
    }
    // The lock (S4-F14) keeps every packet on a two-way line going the same way, so the first one says it.
    return packets.Num() > 0 ? packets[0].getDirection() : E_LineDirection::Free;
}

bool UTransportSubsystem::isRiding(const APawn* pawn) const{
    if(pawn == nullptr){
        return false;
    }
    if(isServer()){
        return riderLines.Contains(TWeakObjectPtr<APawn>(const_cast<APawn*>(pawn)));
    }
    const UAbilitySystemComponent* abilitySystem = findAbilitySystem(pawn);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Transport_State_Riding);
}

int32 UTransportSubsystem::getPacketsInTransitTotal() const{
    int32 total = 0;
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        total += pair.Value.packets.Num();
    }
    return total;
}

UInventoryData* UTransportSubsystem::findEndStorage(const FS_TransportLineShape& shape, E_LineEnd end) const{
    const UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(this);
    const FGuid& pieceId = shape.pieceOf(end);
    if(registry == nullptr || !pieceId.IsValid()){
        return nullptr;
    }
    // TD8: a container piece's inventory id is its piece id (B01 BD13). The data is reachable while unloaded (3.10).
    UInventoryData* storage = registry->findInventory(pieceId);
    if(storage == nullptr || storage->getInventoryType() != E_InventoryType::Container || storage->isDeathBag()){
        return nullptr;   // A110 (XQ-S2-06): a death bag is never a line end
    }
    return storage;
}

FVector UTransportSubsystem::getLandingSpot(const FS_TransportLineShape& shape, E_LineEnd end, const AActor* ignoreActor) const{
    const FVector endPoint = shape.pointOf(end);
    const FVector inward = (shape.pointOf(FTransportMath::otherEnd(end)) - endPoint).GetSafeNormal();
    const float inset = shape.definition != nullptr ? FMath::Min(shape.definition->landingInset, shape.length * 0.5f) : 0.0f;
    const FVector start = endPoint + inward * inset;
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return start;
    }
    FCollisionQueryParams params(SCENE_QUERY_STAT(TransportLanding), false);
    if(ignoreActor != nullptr){
        params.AddIgnoredActor(ignoreActor);   // never land on the line itself
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FHitResult hit;
    if(world->LineTraceSingleByObjectType(hit, start, start - FVector(0.0f, 0.0f, UTransportSettings::get()->landingTraceDepth), objects, params)){
        return hit.ImpactPoint + FVector(0.0f, 0.0f, 5.0f);
    }
    return start;   // nothing below within the depth: it falls from under the line
}

FVector UTransportSubsystem::getRiderPlacement(const FS_TransportLineShape& shape, E_LineEnd end, const ACharacter* rider, const AActor* ignoreActor) const{
    const float halfHeight = (rider != nullptr && rider->GetCapsuleComponent() != nullptr) ? rider->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
    return getLandingSpot(shape, end, ignoreActor) + FVector(0.0f, 0.0f, halfHeight + 2.0f);
}

// ---------------------------------------------------------------- the clock (TD3)

double UTransportSubsystem::now() const{
    if(testNow >= 0.0){
        return testNow;
    }
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return 0.0;
    }
    // Synchronised on every client by the engine, so a client computes the same position as the host (3.3).
    const AGameStateBase* gameState = world->GetGameState();
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
}

void UTransportSubsystem::setTestNow(double newTestNow){
    testNow = newTestNow;
    scheduleNext();
}

void UTransportSubsystem::processDue(){
    processDueAt(now());
}

void UTransportSubsystem::devFinishAll(){
    processDueAt(TNumericLimits<double>::Max());
}

void UTransportSubsystem::scheduleNext(){
    UWorld* world = GetWorld();
    if(world == nullptr || !isServer()){
        return;
    }
    FTimerManager& timers = world->GetTimerManager();
    timers.ClearTimer(dueTimer);
    double earliest = TNumericLimits<double>::Max();
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        for(const FS_TransportPacket& packet : pair.Value.packets){
            earliest = FMath::Min(earliest, packet.getArrivalTime());
        }
        if(pair.Value.ride.isActive()){
            earliest = FMath::Min(earliest, pair.Value.ride.getArrivalTime());
        }
    }
    if(earliest == TNumericLimits<double>::Max() || testNow >= 0.0){
        return;   // nothing in transit: no timer at all (§2). A frozen test clock: the test calls processDue.
    }
    const float delay = FMath::Max(0.01f, static_cast<float>(earliest - now()));
    timers.SetTimer(dueTimer, this, &UTransportSubsystem::processDue, delay, false);
}

void UTransportSubsystem::processDueAt(double time){
    if(!isServer()){
        return;
    }
    struct FDue{
        FGuid lineId;
        FGuid packetId;
        bool isRide = false;
    };
    TArray<FDue> due;
    for(const TPair<FGuid, FS_TransportLineRuntime>& pair : runtimes){
        for(const FS_TransportPacket& packet : pair.Value.packets){
            if(packet.getArrivalTime() <= time + 0.001){
                due.Add({pair.Key, packet.packetId, false});
            }
        }
        if(pair.Value.ride.isActive() && pair.Value.ride.getArrivalTime() <= time + 0.001){
            due.Add({pair.Key, FGuid(), true});
        }
    }
    // Each step looks its line up again: a message listener may have changed the map in between.
    for(const FDue& item : due){
        FS_TransportLineRuntime* runtime = runtimes.Find(item.lineId);
        FS_TransportLineShape shape;
        if(runtime == nullptr || !describeLine(item.lineId, shape)){
            continue;   // the line is gone. TR10.2 replaces this line with discardRuntime, so a busy runtime never lingers
        }
        if(item.isRide){
            if(runtime->ride.isActive()){
                endRide(*runtime, shape, E_RideEndReason::Arrived);
            }
        }else{
            deliverPacket(*runtime, shape, item.packetId);
        }
    }
    pruneIdle();
    scheduleNext();
}

// ---------------------------------------------------------------- the busy-line state

FS_TransportLineRuntime& UTransportSubsystem::findOrAddRuntime(const FGuid& lineId){
    FS_TransportLineRuntime* found = runtimes.Find(lineId);
    if(found != nullptr){
        return *found;
    }
    FS_TransportLineRuntime& added = runtimes.Add(lineId);
    added.lineId = lineId;
    return added;
}

const FS_TransportLineRuntime* UTransportSubsystem::findRuntime(const FGuid& lineId) const{
    return runtimes.Find(lineId);
}

void UTransportSubsystem::getTraffic(const FGuid& lineId, const ATransportLinkActor* line, TArray<FS_TransportPacket>& outPackets, FS_TransportRide& outRide) const{
    if(isServer()){
        const FS_TransportLineRuntime* runtime = findRuntime(lineId);
        outPackets = runtime != nullptr ? runtime->packets : TArray<FS_TransportPacket>();
        outRide = runtime != nullptr ? runtime->ride : FS_TransportRide();
        return;
    }
    outPackets = line != nullptr ? line->getPackets() : TArray<FS_TransportPacket>();
    outRide = line != nullptr ? line->getRide() : FS_TransportRide();
}

void UTransportSubsystem::pruneIdle(){
    for(auto iterator = runtimes.CreateIterator(); iterator; ++iterator){
        if(!iterator->Value.isBusy() && !iterator->Value.usesRegistered){
            iterator.RemoveCurrent();
        }
    }
}

void UTransportSubsystem::afterChange(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape){
    updateUses(runtime, shape);
    syncActor(runtime);
    scheduleNext();
}

void UTransportSubsystem::updateUses(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape){
    const bool isBusy = runtime.isBusy();
    if(isBusy == runtime.usesRegistered){
        return;
    }
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    AActor* user = isBusy ? static_cast<AActor*>(findLineActor(runtime.lineId)) : runtime.useUser.Get();
    if(building != nullptr && user != nullptr){
        for(const FGuid& pieceId : {shape.endPieceIdA, shape.endPieceIdB}){
            ABuildingPieceActor* piece = building->findPieceActor(pieceId);
            if(piece == nullptr){
                continue;   // an end that is gone or not loaded
            }
            if(isBusy){
                piece->registerUse(T_Transport_State_InTransit, user);   // S4-F16: hand demolition of an end is refused, InUse
            }else{
                piece->unregisterUse(T_Transport_State_InTransit, user);
            }
        }
    }else if(isBusy){
        TRANSPORT_LOG(Warning, this, "Line %s is busy but has no loaded actor: its ends are not marked in use", *runtime.lineId.ToString());
    }
    runtime.useUser = user;
    runtime.usesRegistered = isBusy;
}

void UTransportSubsystem::syncActor(const FS_TransportLineRuntime& runtime) const{
    if(ATransportLinkActor* line = findLineActor(runtime.lineId)){
        line->setTransitState(runtime.packets, runtime.ride);
    }
}

ATransportLinkActor* UTransportSubsystem::findLineActor(const FGuid& lineId) const{
    const UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    return building != nullptr ? Cast<ATransportLinkActor>(building->findLineActor(lineId)) : nullptr;
}

// ---------------------------------------------------------------- shared checks

FGameplayTag UTransportSubsystem::checkPlayerNear(const APawn* pawn, const FVector& point, float range) const{
    if(pawn == nullptr){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    const APlayerState* player = pawn->GetPlayerState();
    if(services != nullptr && player != nullptr && services->isIncapacitated(player)){
        return T_Interaction_FailReason_NotAllowedInState;   // Downed, Restrained, Arriving, a scene (Doc02 19.6)
    }
    // TEMPORARY eye, the same one Doc B18's host checks use; Doc B04 3.1's stance eye height replaces it in both places.
    if(FVector::Dist(pawn->GetPawnViewLocation(), point) > range){
        return T_Interaction_FailReason_OutOfRange;   // inclusive: exactly the range is allowed (S4-F35)
    }
    return FGameplayTag();
}

FGameplayTag UTransportSubsystem::checkCap(const FS_TransportLineShape& shape, int32 packetsOnLine) const{
    if(shape.definition != nullptr && packetsOnLine >= shape.definition->maxPacketsInTransit){
        return T_Transport_FailReason_CapReached;
    }
    if(isServer() && getPacketsInTransitTotal() >= UTransportSettings::get()->maxPacketsInTransitTotal){
        return T_Transport_FailReason_CapReached;
    }
    return FGameplayTag();
}

int32 UTransportSubsystem::countInTransitTo(const FGuid& lineId, E_LineEnd end, FName itemId) const{
    const FS_TransportLineRuntime* runtime = findRuntime(lineId);
    if(runtime == nullptr){
        return 0;
    }
    int32 total = 0;
    for(const FS_TransportPacket& packet : runtime->packets){
        if(packet.getDestination() != end){
            continue;
        }
        if(const TArray<FS_InventoryEntry>* entries = runtime->cargo.Find(packet.packetId)){
            for(const FS_InventoryEntry& entry : *entries){
                if(entry.itemId == itemId){
                    total += entry.totalQuantity;
                }
            }
        }
    }
    return total;
}

// ---------------------------------------------------------------- helpers

void UTransportSubsystem::spawnLoose(const FS_InventoryEntry& entry, const FVector& location) const{
    const UInventoryServices* services = UInventoryServices::get(this);
    if(services == nullptr || entry.itemId.IsNone() || entry.totalQuantity < 1){
        return;
    }
    // 3.10 ST-06: a line end has no player, so not grantOrDrop. Loose items are never saved (3.9) and follow Doc02 19.7.
    services->spawnLooseItem(nullptr, entry, location);
    TRANSPORT_LOG(Log, this, "%s x%d left loose at %s", *entry.itemId.ToString(), entry.totalQuantity, *location.ToCompactString());
}

void UTransportSubsystem::broadcastPacket(const FGameplayTag& channel, const FS_TransportPacket& packet, E_PacketEndReason reason, const FVector& location) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportPacketMessage message;
    message.lineId = packet.lineId;
    message.packet = packet;
    message.endReason = reason;
    message.location = location;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);   // server only (TD20)
}

void UTransportSubsystem::broadcastRide(const FGameplayTag& channel, const FGuid& lineId, const FS_TransportRide& ride, E_RideEndReason reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportRideMessage message;
    message.lineId = lineId;
    message.rider = ride.rider;
    message.startTime = ride.startTime;
    message.duration = ride.duration;
    message.reason = reason;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);   // server only (TD20)
}

void UTransportSubsystem::raiseCosmetic(const FGameplayTag& eventTag, const FVector& location, const AActor* instigator) const{
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this);
    if(cosmetics == nullptr){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = eventTag;
    event.location = location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    event.magnitude = 1.0f;
    cosmetics->raiseCosmeticEvent(event);   // after the result is applied (B21 A.1)
}

UAbilitySystemComponent* UTransportSubsystem::findAbilitySystem(const APawn* pawn){
    if(pawn == nullptr){
        return nullptr;
    }
    // A player's Ability System Component is on the PlayerState (decision D5); AAwakenCharacter answers for it.
    UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn);
    return abilitySystem != nullptr ? abilitySystem : UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(pawn->GetPlayerState());
}

UObject* UTransportSubsystem::getRideMovement() const{
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getSeam(UBPI_RideMovement::StaticClass()) : nullptr;
}
```

### TR5.3 — TEMPORARY bodies (end of `TransportSubsystem.cpp`)

The timer already calls these two. Sections 7 and 9 delete them and add the real ones in their own files.

```cpp
// ---- TEMPORARY: deleted by TR7.3 and TR9.3 ----
void UTransportSubsystem::deliverPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const FGuid& packetId){
}

void UTransportSubsystem::endRide(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, E_RideEndReason reason){
}
```

> `TransportSubsystem.cpp` includes `TransportLinkActor.h`, which Section 6 fills. Write Sections 5 and 6, then compile once.

### Verify (Sections 5 and 6 together, after TR6)
- PIE: the log shows `LogAwakenTransport: [Host] Transport framework started (3 line type(s))`.
- `getLinkState` of a placed rope (the tier-2 helper of TR13, or B01's dev commands) reports `Transport.State.Idle`, `Free`, the length and `traversalDuration = length / 500`.

### Handoff
The subsystem knows every line type and every line's shape from the record, and can mirror traffic to a line actor. Nothing can be put on a line yet.

---

# SECTION 6 — The Line Actor

**Goal:** the loaded view of a line: it carries the replicated traffic list (late joiners read it), draws packets, places the rider on the machines that must, raises the four messages locally on clients, and is the `Interaction.Rope` target.
**Spec:** B09 §4 (`ATransportLinkActor`), 3.3 (S4-F17: one replicated list per line, item, start time, duration, plus the rider), 3.11 (the press), §7 and Doc02 19.2 (TD20); Doc B18 3.2; B01 guide BD21.
**Depends on:** Section 5 (build together).

### Files

```
Public/ItemTransportFramework/TransportLinkActor.h      (empty file filled)
Private/ItemTransportFramework/TransportLinkActor.cpp   (empty file filled)
```

### Networking of this actor (Doc02 19.1)

| Property | Replication | Why |
| --- | --- | --- |
| `lineId`, `definitionId`, `pointA`, `pointB` (B01 base) | `COND_InitialOnly` | a line never moves (B01) |
| `packets` (`TArray<FS_TransportPacket>`) | `COND_None`, RepNotify | every machine draws them; a late joiner gets the list on spawn (S4-F17) |
| `ride` (`FS_TransportRide`) | `COND_None`, RepNotify | every machine shows the rider; the owning client also starts its RopeRide mode from it |

The list changes only on a send, an arrival, a ride start or a ride end: a handful of updates per trip, never per frame.

### TR6.1 — `TransportLinkActor.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/BuildingLineActor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/01Structs/S_ItemTransportFramework.h"
#include "TransportLinkActor.generated.h"

class UInstancedStaticMeshComponent;

// B09 §4: the loaded view of one line. Building owns the record (TD1); this actor mirrors what is on the line (3.3),
// draws it, and is the Interaction.Rope target (3.11). It never decides anything: UTransportSubsystem does.
UCLASS(Blueprintable)
class THEAWAKEN_API ATransportLinkActor : public ABuildingLineActor, public IBPI_Interactable{
    GENERATED_BODY()

public:
    ATransportLinkActor();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    // Host: the subsystem mirrors the line's traffic here after every change.
    void setTransitState(const TArray<FS_TransportPacket>& newPackets, const FS_TransportRide& newRide);
    const TArray<FS_TransportPacket>& getPackets() const;
    const FS_TransportRide& getRide() const;
    // Any machine: the shape. The host reads the record (with the end piece ids); a client uses the replicated points.
    bool getShape(FS_TransportLineShape& outShape) const;
    // Any machine: the direction of what this machine sees (3.6).
    UFUNCTION(BlueprintPure, Category = "Awaken|Transport") E_LineDirection getVisibleDirection() const;
    // Any machine, TD12: where the pawn's aim meets the line, as a fraction (0 = A, 1 = B).
    float computeBoardingFraction(const APawn* pawn) const;

    // ---- IBPI_Interactable (Doc B18 3.2: all nine are overridden) ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // Every machine, after any change of the traffic (Blueprint presentation).
    UPROPERTY(BlueprintAssignable, Category = "Awaken|Transport") FD_TransportLineChanged onTransitChanged;

protected:
    UFUNCTION()
    void OnRep_packets(const TArray<FS_TransportPacket>& previousPackets);
    UFUNCTION()
    void OnRep_ride(const FS_TransportRide& previousRide);

    // Ticks only while something is on the line (TD27, §2).
    void refreshTick();
    void updatePacketVisuals(double time);
    void updateRider(double time) const;
    // Client: start / end the RopeRide mode of a rider this machine shows (TD14) and raise the local message (TD20).
    void presentRideStart(const FS_TransportRide& startedRide) const;
    void presentRideEnd(const FS_TransportRide& endedRide, E_RideEndReason reason) const;
    float getTravelYaw(const FS_TransportRide& forRide) const;
    void raiseLocalPacket(const FGameplayTag& channel, const FS_TransportPacket& packet) const;
    void raiseLocalRide(const FGameplayTag& channel, const FS_TransportRide& forRide, E_RideEndReason reason) const;

    UPROPERTY(ReplicatedUsing = OnRep_packets) TArray<FS_TransportPacket> packets;
    UPROPERTY(ReplicatedUsing = OnRep_ride) FS_TransportRide ride;
    // Local on each machine, never replicated: one instance per packet in transit (TD27).
    UPROPERTY(VisibleAnywhere, Category = "Transport") TObjectPtr<UInstancedStaticMeshComponent> packetVisuals;
};
```

### TR6.2 — `TransportLinkActor.cpp`

```cpp
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/InteractionComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Net/UnrealNetwork.h"

ATransportLinkActor::ATransportLinkActor(){
    // The B01 base does not tick. This one ticks only while something is on the line (refreshTick).
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    packetVisuals = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PacketVisuals"));
    packetVisuals->SetupAttachment(GetRootComponent());
    // The base stretches its root along the line (layoutCable): packets live in world space, untouched by that scale.
    packetVisuals->SetUsingAbsoluteLocation(true);
    packetVisuals->SetUsingAbsoluteRotation(true);
    packetVisuals->SetUsingAbsoluteScale(true);
    packetVisuals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATransportLinkActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATransportLinkActor, packets);
    DOREPLIFETIME(ATransportLinkActor, ride);
}

void ATransportLinkActor::BeginPlay(){
    Super::BeginPlay();
    refreshTick();
}

void ATransportLinkActor::EndPlay(const EEndPlayReason::Type EndPlayReason){
    // A client whose own character rides this line when the actor goes away (the line was destroyed, or it left
    // relevancy) leaves RopeRide here: the host's ride end may not arrive before the actor is gone. The host ends rides
    // in the subsystem (TR10), never here.
    if(!HasAuthority() && ride.isActive()){
        const ACharacter* character = Cast<ACharacter>(ride.rider);
        if(character != nullptr && character->IsLocallyControlled()){
            presentRideEnd(ride, E_RideEndReason::LineDestroyed);
        }
    }
    Super::EndPlay(EndPlayReason);
}

void ATransportLinkActor::Tick(float DeltaSeconds){
    Super::Tick(DeltaSeconds);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const double time = transport != nullptr ? transport->now() : GetWorld()->GetTimeSeconds();
    updatePacketVisuals(time);
    updateRider(time);
}

// ---------------------------------------------------------------- state

void ATransportLinkActor::setTransitState(const TArray<FS_TransportPacket>& newPackets, const FS_TransportRide& newRide){
    packets = newPackets;
    ride = newRide;
    refreshTick();
    ForceNetUpdate();   // a start time that arrives late draws the packet late: send it now
    onTransitChanged.Broadcast(this);
}

const TArray<FS_TransportPacket>& ATransportLinkActor::getPackets() const{
    return packets;
}

const FS_TransportRide& ATransportLinkActor::getRide() const{
    return ride;
}

bool ATransportLinkActor::getShape(FS_TransportLineShape& outShape) const{
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr){
        return false;
    }
    if(HasAuthority() && transport->describeLine(getLineId(), outShape)){
        return true;
    }
    // A client has no end piece ids (records are host-only, B01 BD1). Every rule a client checks needs only the points.
    return transport->makeShape(getLineId(), getDefinitionId(), getPointA(), getPointB(), FGuid(), FGuid(), outShape);
}

E_LineDirection ATransportLinkActor::getVisibleDirection() const{
    return UTransportSubsystem::directionOf(packets, ride);
}

float ATransportLinkActor::computeBoardingFraction(const APawn* pawn) const{
    if(pawn == nullptr){
        return 0.0f;
    }
    // TD12: the host eye (TEMPORARY, same as Doc B18's checks) along the aim the client already sends with its moves.
    const FVector eye = pawn->GetPawnViewLocation();
    const FVector aim = pawn->GetBaseAimRotation().Vector();
    return FTransportMath::boardingFraction(getPointA(), getPointB(), eye, aim, UTransportSettings::get()->boardRange * 2.0f);
}

void ATransportLinkActor::refreshTick(){
    const bool isBusy = packets.Num() > 0 || ride.isActive();
    SetActorTickEnabled(isBusy);
    if(packets.Num() == 0 && packetVisuals != nullptr && packetVisuals->GetInstanceCount() > 0){
        packetVisuals->ClearInstances();
    }
}

// ---------------------------------------------------------------- drawing (every machine but a dedicated server)

void ATransportLinkActor::updatePacketVisuals(double time){
    if(GetNetMode() == NM_DedicatedServer || packetVisuals == nullptr){
        return;
    }
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const UDA_TransportLinkDefinition* definition = transport != nullptr ? transport->getDefinition(getDefinitionId()) : nullptr;
    if(packetVisuals->GetStaticMesh() == nullptr){
        UStaticMesh* mesh = definition != nullptr ? definition->packetMesh.LoadSynchronous() : nullptr;
        if(mesh == nullptr){
            mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        }
        packetVisuals->SetStaticMesh(mesh);
    }
    if(packetVisuals->GetInstanceCount() != packets.Num()){
        packetVisuals->ClearInstances();
        for(int32 index = 0; index < packets.Num(); index++){
            packetVisuals->AddInstance(FTransform::Identity, true);
        }
    }
    const FVector scale = definition != nullptr ? definition->packetMeshScale : FVector(0.3f);
    const FVector hang(0.0f, 0.0f, UTransportSettings::get()->packetHangDepth);
    const FRotator facing = (getPointB() - getPointA()).Rotation();
    for(int32 index = 0; index < packets.Num(); index++){
        const FS_TransportPacket& packet = packets[index];
        // 3.3: computed from the start time and the duration, never replicated per frame.
        const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
        const FTransform transform(facing, FTransportMath::pointAt(getPointA(), getPointB(), fraction) - hang, scale);
        packetVisuals->UpdateInstanceTransform(index, transform, true, index == packets.Num() - 1, true);
    }
}

void ATransportLinkActor::updateRider(double time) const{
    ACharacter* character = Cast<ACharacter>(ride.rider);
    if(!ride.isActive() || character == nullptr){
        return;
    }
    // TD14: the host and the rider's own machine place the character. Others follow its normal replicated movement.
    if(!HasAuthority() && !character->IsLocallyControlled()){
        return;
    }
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    if(mover == nullptr){
        return;
    }
    const float fraction = FTransportMath::fractionAt(time, ride.startTime, ride.duration, ride.fromFraction, ride.toFraction);
    const FVector location = FTransportMath::pointAt(getPointA(), getPointB(), fraction) - FVector(0.0f, 0.0f, UTransportSettings::get()->riderHangDepth);
    IBPI_RideMovement::Execute_updateRideMovement(mover, character, location, getTravelYaw(ride));
}

float ATransportLinkActor::getTravelYaw(const FS_TransportRide& forRide) const{
    return FTransportMath::travelYaw(getPointA(), getPointB(), forRide.fromFraction, forRide.toFraction, GetActorRotation().Yaw);
}

// ---------------------------------------------------------------- replication notifies (clients)

void ATransportLinkActor::OnRep_packets(const TArray<FS_TransportPacket>& previousPackets){
    // TD20: the host's messages, raised locally from the replicated list (Doc02 19.2). A late joiner hears PacketSent for
    // every packet already on the line, which is what starts the travel sound there.
    for(const FS_TransportPacket& packet : packets){
        const bool isNew = !previousPackets.ContainsByPredicate([&packet](const FS_TransportPacket& old){
            return old.packetId == packet.packetId;
        });
        if(isNew){
            raiseLocalPacket(T_Transport_PacketSent.GetTag(), packet);
        }
    }
    for(const FS_TransportPacket& old : previousPackets){
        const bool isGone = !packets.ContainsByPredicate([&old](const FS_TransportPacket& current){
            return current.packetId == old.packetId;
        });
        if(isGone){
            raiseLocalPacket(T_Transport_PacketArrived.GetTag(), old);
        }
    }
    refreshTick();
    onTransitChanged.Broadcast(this);
}

void ATransportLinkActor::OnRep_ride(const FS_TransportRide& previousRide){
    if(previousRide.isActive() && previousRide.rideId != ride.rideId){
        // The host keeps the reason of the last ended ride even after a new ride starts (TR9.3).
        const E_RideEndReason reason = ride.lastEndedRideId == previousRide.rideId ? ride.lastEndReason : E_RideEndReason::Arrived;
        presentRideEnd(previousRide, reason);
    }
    if(ride.isActive() && ride.rideId != previousRide.rideId){
        presentRideStart(ride);
    }
    refreshTick();
    onTransitChanged.Broadcast(this);
}

void ATransportLinkActor::presentRideStart(const FS_TransportRide& startedRide) const{
    ACharacter* character = Cast<ACharacter>(startedRide.rider);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    if(character != nullptr && mover != nullptr){
        IBPI_RideMovement::Execute_beginRideMovement(mover, character, getTravelYaw(startedRide));
    }
    raiseLocalRide(T_Transport_RideStarted.GetTag(), startedRide, E_RideEndReason::Arrived);
}

void ATransportLinkActor::presentRideEnd(const FS_TransportRide& endedRide, E_RideEndReason reason) const{
    ACharacter* character = Cast<ACharacter>(endedRide.rider);
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    UObject* mover = transport != nullptr ? transport->getRideMovement() : nullptr;
    FS_TransportLineShape shape;
    if(character != nullptr && mover != nullptr && getShape(shape)){
        const FVector placeAt = transport->getRiderPlacement(shape, endedRide.getDestination(), character, this);
        IBPI_RideMovement::Execute_endRideMovement(mover, character, FTransportMath::rideEndFalls(reason), placeAt);
    }
    raiseLocalRide(T_Transport_RideEnded.GetTag(), endedRide, reason);
}

void ATransportLinkActor::raiseLocalPacket(const FGameplayTag& channel, const FS_TransportPacket& packet) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportPacketMessage message;
    message.lineId = getLineId();
    message.packet = packet;
    const float fraction = channel == T_Transport_PacketSent.GetTag() ? packet.fromFraction : packet.toFraction;
    message.location = FTransportMath::pointAt(getPointA(), getPointB(), fraction);
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

void ATransportLinkActor::raiseLocalRide(const FGameplayTag& channel, const FS_TransportRide& forRide, E_RideEndReason reason) const{
    UWorld* world = GetWorld();
    if(world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    FS_TransportRideMessage message;
    message.lineId = getLineId();
    message.rider = forRide.rider;
    message.startTime = forRide.startTime;
    message.duration = forRide.duration;
    message.reason = reason;
    UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------- IBPI_Interactable (Doc B18 3.2)

FGameplayTag ATransportLinkActor::getInteractionTag_Implementation() const{
    return T_Interaction_Rope;   // approved, A101
}

E_InteractionKind ATransportLinkActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;   // a short press, not a hold (B18, A92)
}

FS_InteractionPrompt ATransportLinkActor::getPrompt_Implementation(AActor* instigator) const{
    // PLACEHOLDER keys: Doc R10 adds the String Table rows. B18 stamps key, isHold, holdProgress and blockedReason.
    FS_InteractionPrompt prompt;
    const UCarryComponent* carry = UCarryComponent::findOn(instigator);
    const bool isCarrying = carry != nullptr && carry->isCarryActive();
    prompt.verbText = isCarrying ? FName(TEXT("Interaction.Rope.Send")) : FName(TEXT("Interaction.Rope.Ride"));
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    const UDA_TransportLinkDefinition* definition = transport != nullptr ? transport->getDefinition(getDefinitionId()) : nullptr;
    const bool isSlider = definition != nullptr && definition->presentation == E_TransportPresentation::Slider;
    prompt.objectName = isSlider ? FName(TEXT("Transport.Line.Slider")) : FName(TEXT("Transport.Line.Rope"));
    return prompt;
}

E_InteractionLockPolicy ATransportLinkActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // the one-rider rule is Transport's own check (127d), not a B18 lock
}

bool ATransportLinkActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ATransportLinkActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool ATransportLinkActor::isInteractableBy_Implementation(AActor* instigator) const{
    return true;
}

// ---- TEMPORARY until TR9.6 (the press needs the send and ride checks) ----
bool ATransportLinkActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    failReason = T_Interaction_FailReason_NotAllowedInState;
    return false;
}

void ATransportLinkActor::interact_Implementation(AActor* instigator){
}
```

### TR6.3 — Point the line pieces at this class
Done in TR2.3 (`lineActorClass` = `TransportLinkActor` on every B01 line piece). B01's `spawnLineView` already spawns `lineActorClass` and calls `applyRecord` before `FinishSpawning`.

### Verify (Sections 5 and 6)
- Clean build.
- PIE: place a rope with B01's build mode (or `Awaken.Build.Place` + the line start). The World Outliner shows a `TransportLinkActor`; looking at the line shows the B18 prompt `Interaction.Rope.Ride` with the blocked reason `NotAllowedInState` (TEMPORARY until TR9).
- `getLinkState(lineId)` on the host: `Transport.State.Idle`, direction `Free`.

### Handoff
Every line in the world is now a `TransportLinkActor` that can show traffic. Section 7 puts the first packet on it.

---

# SECTION 7 — Sending a Packet from Storage, and Arrival

**Goal:** a storage line sends its start storage's contents (up to capacity) as one packet, which arrives in the far storage, or lands loose at the far end when there is no storage or no room.
**Spec:** B09 3.2 (A103 S4-F13, S4-F35), 3.6 (one-way, lock, WrongWay), 3.7, 3.8 (refused up front when full), 3.9 (not saved), 3.10 (arrival by time, works while unloaded, full on arrival → loose at the landing spot, cap), §4 `RequestSendPacket`, §7 `PacketSent` / `PacketArrived`, A89 (cosmetic `PacketSent`); Doc02 19.5 exception (ST-06).
**Depends on:** Section 6.

### The check order of a send from storage (first failure wins; nothing changes on a refusal)

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | Host; the line exists; player able to act and within `sendRange` of the start end point (skipped by tests) | `Inventory.FailReason.NotServer` / `NotFound`; `Interaction.FailReason.NotAllowedInState` / `OutOfRange` |
| 1 | The start end has storage (TD8) | `Inventory.FailReason.NotFound` (TD11) |
| 2 | Not from the lower end of a one-way line (3.6); on a two-way line, not against the locked direction (S4-F14) | `Transport.FailReason.WrongWay`; `Interaction.FailReason.InUse` (TD10) |
| 3 | Fewer than `maxPacketsInTransit` packets on the line, fewer than `maxPacketsInTransitTotal` in the world (TD6) | `Transport.FailReason.CapReached` |
| 4 | Something to send; at least one unit fits at a storage far end, counting what is already on its way (TD7) | `Inventory.FailReason.NotFound` (empty); `Transport.FailReason.DestinationFull` |
| 5 | Apply last: take the planned units out of the start storage, start the packet, `Transport.PacketSent`, `Cosmetic.Event.Building.PacketSent` | — |

### Files

```
Private/ItemTransportFramework/TransportSubsystemPackets.cpp   (new)
```

### TR7.1 — Header additions to `UTransportSubsystem`

Public:

```cpp
    // ---- Section 7: a packet from storage (3.2, TD25). Host. ----
    FS_TransportResult requestSendPacket(const FGuid& lineId, APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());
```

Protected:

```cpp
    // What one send from storage would take (TD5, TD7). Plain struct.
    struct FS_TransportSendPlan{
        TArray<FS_InventoryEntry> take;
        int32 units = 0;
    };
    FGameplayTag checkSendPacket(const FS_TransportLineShape& shape, const APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options, FS_TransportSendPlan& outPlan) const;
    // Starts a packet with that cargo; the caller has already taken the cargo out of wherever it was.
    FS_TransportPacket beginPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const TArray<FS_InventoryEntry>& cargo, float fromFraction, float toFraction, const AActor* instigator);
```

### TR7.2 — `TransportSubsystemPackets.cpp`

```cpp
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

FGameplayTag UTransportSubsystem::checkSendPacket(const FS_TransportLineShape& shape, const APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options, FS_TransportSendPlan& outPlan) const{
    outPlan = FS_TransportSendPlan();
    // 0. The player (Doc02 19.6): able to act and near the start end.
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(sender != nullptr ? sender->GetPawn() : nullptr, shape.pointOf(fromEnd), UTransportSettings::get()->sendRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 1. Storage at the start (3.2 A103: a line with no storage at its start sends only what a player carries).
    const UInventoryData* start = findEndStorage(shape, fromEnd);
    if(start == nullptr){
        return T_Inventory_FailReason_NotFound;
    }
    // 2. Direction (3.6).
    const E_LineEnd destination = FTransportMath::otherEnd(fromEnd);
    if(!FTransportMath::canLeaveFrom(fromEnd, shape.bothWays, shape.lowerEnd)){
        return T_Transport_FailReason_WrongWay;
    }
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(shape.lineId, nullptr, onLine, rideOnLine);
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;   // TD10: the busy-line reason (A99), S4-F14
    }
    // 3. The caps (3.10, TD6).
    const FGameplayTag cap = checkCap(shape, onLine.Num());
    if(cap.IsValid()){
        return cap;
    }
    // 4. What goes: up to capacity (TD5), and only what fits at a storage far end now (TD7).
    const UInventoryData* target = findEndStorage(shape, destination);
    int32 left = shape.definition->capacity;
    bool hadAnything = false;
    TMap<FName, int32> planned;
    for(const FS_InventoryEntry& entry : start->getEntries()){
        if(left <= 0){
            break;
        }
        const int32 available = entry.totalQuantity - entry.reservedQuantity;   // units staged for a craft stay (R01 3.6)
        if(available <= 0){
            continue;
        }
        hadAnything = true;
        int32 take = FMath::Min(available, left);
        if(target != nullptr){
            const int32 alreadyGoing = planned.FindRef(entry.itemId) + countInTransitTo(shape.lineId, destination, entry.itemId);
            FS_ItemStack probe;
            probe.itemId = entry.itemId;
            probe.quantity = alreadyGoing + take;
            take = FMath::Clamp(target->canFit(probe) - alreadyGoing, 0, take);
        }
        if(take <= 0){
            continue;
        }
        FS_InventoryEntry piece = entry;
        piece.totalQuantity = take;
        piece.reservedQuantity = 0;
        outPlan.take.Add(piece);
        outPlan.units += take;
        planned.FindOrAdd(entry.itemId) += take;
        left -= take;
    }
    if(outPlan.take.Num() == 0){
        return hadAnything ? T_Transport_FailReason_DestinationFull : T_Inventory_FailReason_NotFound;
    }
    return FGameplayTag();
}

FS_TransportResult UTransportSubsystem::requestSendPacket(const FGuid& lineId, APlayerState* sender, E_LineEnd fromEnd, const FS_TransportCheckOptions& options){
    if(!isServer()){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_TransportSendPlan plan;
    const FGameplayTag reason = checkSendPacket(shape, sender, fromEnd, options, plan);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Send on %s from %s refused: %s", *lineId.ToString(), *UEnum::GetValueAsString(fromEnd), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    // Apply last (Doc02 §6). Every unit taken out of the start storage goes into the packet, nothing in between.
    UInventoryData* start = findEndStorage(shape, fromEnd);
    TArray<FS_InventoryEntry> cargo;
    int32 units = 0;
    for(const FS_InventoryEntry& piece : plan.take){
        const FS_InventoryResult removed = piece.instanceId.IsValid() ? start->removeInstance(piece.instanceId) : start->removeStack(piece.itemId, piece.totalQuantity);
        if(!removed.succeeded()){
            TRANSPORT_LOG(Warning, this, "Could not take %s x%d from the start storage (%s): it stays there", *piece.itemId.ToString(), piece.totalQuantity, *removed.failReason.ToString());
            continue;
        }
        cargo.Add(piece);
        units += piece.totalQuantity;
    }
    if(cargo.Num() == 0){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    const float fromFraction = FTransportMath::endFraction(fromEnd);
    const float toFraction = FTransportMath::endFraction(FTransportMath::otherEnd(fromEnd));
    const FS_TransportPacket packet = beginPacket(runtime, shape, cargo, fromFraction, toFraction, sender != nullptr ? sender->GetPawn() : nullptr);
    FS_TransportResult result;
    result.id = packet.packetId;
    result.quantity = units;
    return result;
}

FS_TransportPacket UTransportSubsystem::beginPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const TArray<FS_InventoryEntry>& cargo, float fromFraction, float toFraction, const AActor* instigator){
    FS_TransportPacket packet;
    packet.packetId = FGuid::NewGuid();
    packet.lineId = shape.lineId;
    packet.itemStack.itemId = cargo.Num() > 0 ? cargo[0].itemId : NAME_None;
    packet.itemStack.quantity = 0;
    for(const FS_InventoryEntry& entry : cargo){
        packet.itemStack.quantity += entry.totalQuantity;
    }
    packet.startTime = now();
    packet.duration = FTransportMath::travelDuration(shape.fullDuration, fromFraction, toFraction);   // A100: the share that is left
    packet.fromFraction = fromFraction;
    packet.toFraction = toFraction;
    runtime.packets.Add(packet);
    runtime.cargo.Add(packet.packetId, cargo);
    afterChange(runtime, shape);

    const FVector from = FTransportMath::pointAt(shape.pointA, shape.pointB, fromFraction);
    TRANSPORT_LOG(Log, this, "Packet %s on %s: %s x%d, %.1f s", *packet.packetId.ToString(), *shape.lineId.ToString(), *packet.itemStack.itemId.ToString(), packet.itemStack.quantity, packet.duration);
    broadcastPacket(T_Transport_PacketSent, packet, E_PacketEndReason::Arrived, from);
    raiseCosmetic(T_Cosmetic_Event_Building_PacketSent, from, instigator);   // A89 (Doc B21 A.4)
    return packet;
}
```

### TR7.3 — Arrival: `deliverPacket` (same file; delete its TEMPORARY body in `TransportSubsystem.cpp`)

```cpp
void UTransportSubsystem::deliverPacket(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, const FGuid& packetId){
    const int32 index = runtime.packets.IndexOfByPredicate([&packetId](const FS_TransportPacket& packet){
        return packet.packetId == packetId;
    });
    if(index == INDEX_NONE){
        return;
    }
    const FS_TransportPacket packet = runtime.packets[index];
    const FGuid lineId = runtime.lineId;
    TArray<FS_InventoryEntry> cargo;
    runtime.cargo.RemoveAndCopyValue(packetId, cargo);
    runtime.packets.RemoveAt(index);
    // From here on `runtime` is not used: adding to an inventory and spawning a loose item run listeners that may start
    // a send on another line and reallocate the runtime map. It is looked up again below.

    // 3.10: the far end's contents come from its container record, so this works while that area is unloaded.
    const E_LineEnd destination = packet.getDestination();
    UInventoryData* target = findEndStorage(shape, destination);
    const FVector landing = getLandingSpot(shape, destination, findLineActor(shape.lineId));
    bool anyLoose = false;
    for(const FS_InventoryEntry& entry : cargo){
        int32 stored = 0;
        if(target != nullptr){
            if(entry.instanceId.IsValid()){
                stored = target->addInstance(entry).succeeded() ? entry.totalQuantity : 0;
            }else{
                const FS_InventoryResult added = target->addStack(entry.itemId, entry.totalQuantity, entry.spoilAtTime);
                stored = added.succeeded() ? added.quantity : 0;
            }
        }
        if(stored < entry.totalQuantity){
            // 3.8: no storage at that end; or 3.10 (ST-06): the storage filled up while the packet travelled.
            FS_InventoryEntry rest = entry;
            rest.totalQuantity = entry.totalQuantity - stored;
            spawnLoose(rest, landing);
            anyLoose = true;
        }
    }
    if(FS_TransportLineRuntime* again = runtimes.Find(lineId)){
        afterChange(*again, shape);
    }
    TRANSPORT_LOG(Log, this, "Packet %s arrived at end %s%s", *packetId.ToString(), *UEnum::GetValueAsString(destination), anyLoose ? TEXT(" (some or all loose at the landing spot)") : TEXT(""));
    broadcastPacket(T_Transport_PacketArrived, packet, anyLoose ? E_PacketEndReason::LandedLoose : E_PacketEndReason::Arrived, anyLoose ? landing : shape.pointOf(destination));
}
```

> **Never saved (3.9, §8, A93).** Nothing in this file writes to a save. A packet on a line when the game is saved is in neither file and is lost on reload; that is the designer's rule, not a bug. The test "Transport is not a save participant" (TR13) keeps it so.

### Verify (Section 7)
Tier-2 tests "Storage send" (TR13.5): capacity split (15 sticks, capacity 10 → 10 leave, 5 stay, all 10 arrive at B), `WrongWay` from the lower end, `DestinationFull` up front with nothing moved, a far storage that fills up during transit (the rest is loose at the landing spot), no far storage (all loose), `CapReached` at `maxPacketsInTransit`.

### Handoff
Storage lines work end to end on the host. Doc B17 can add a **Send** button to the container screen of a line end (it calls `UTransportRiderComponent::requestSendFromStorage`, TR9.4).

---

# SECTION 8 — Sending a Carried Item

**Goal:** a player carrying a heavy item (a log, a rock) presses E on a line: the item in the active carry slot leaves the hands and travels from where they look to the end the rules choose.
**Spec:** B09 3.11 (A92, A97, A98 143b, A100, A109; S4-F32: only the active slot, one item per press; XQ-S4-03: never a corpse; refused up front if the far storage is full, so the item stays in the hands), 3.2 (S4-F13: items in the bag are never sent), §4 `RequestSendCarried`, §9 (Carry, `EndCarry` with the reason Sent); Doc B07 C5, C6.
**Depends on:** Section 7.

### The check order of a carried send

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | Something is in the hands (the bag never counts) | `Inventory.FailReason.NotFound` |
| 1 | Player able to act; the boarding point within `boardRange` (skipped by tests) | `NotAllowedInState`, `OutOfRange` |
| 2 | The active carry slot holds an item, not an actor (a corpse) | `Interaction.FailReason.NotAllowedInState` |
| 3 | Destination by 3.11 (TD13). One-way line and nothing left toward the lower end: the player is at the lower end and the item would go up | `Transport.FailReason.WrongWay` |
| 4 | Two-way line: not against the locked direction; less than `minTravelDistance` left: `NotAllowedInState` | `Interaction.FailReason.InUse` |
| 5 | Caps | `Transport.FailReason.CapReached` |
| 6 | A storage far end takes it whole, counting what is already on its way | `Transport.FailReason.DestinationFull` (the item stays in the hands) |
| 7 | Apply: `endCarry(activeSlot, Sent)` (B07 hands the entry over), start the packet from the boarding point | — |

### TR8.1 — Header additions to `UTransportSubsystem`

Public:

```cpp
    // ---- Section 8: a carried item (3.11). Host. boardingPoint: where the sender's aim meets the line (TD12). ----
    FS_TransportResult requestSendCarried(const FGuid& lineId, APawn* sender, const FVector& boardingPoint, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());
```

Protected:

```cpp
    // Read-only. On a client only what it can see is checked (the host checks everything again).
    FGameplayTag checkSendCarried(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* sender, float fraction, const FS_TransportCheckOptions& options) const;
```

### TR8.2 — Additions to `TransportSubsystemPackets.cpp`

Extra include: `#include "CarryEncumbranceFramework/UCarryComponent.h"`.

```cpp
FGameplayTag UTransportSubsystem::checkSendCarried(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* sender, float fraction, const FS_TransportCheckOptions& options) const{
    // 0. Only what is in the hands; the bag never counts (3.2 S4-F13, 3.11).
    const UCarryComponent* carry = UCarryComponent::findOn(sender);
    if(carry == nullptr || !carry->isCarryActive()){
        return T_Inventory_FailReason_NotFound;
    }
    const UTransportSettings* settings = UTransportSettings::get();
    // 1. The player (Doc02 19.6).
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(sender, FTransportMath::pointAt(shape.pointA, shape.pointB, fraction), settings->boardRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 2. The active slot only (S4-F32), and never a carried corpse (XQ-S4-03, Doc B08 3.2).
    const int32 slot = carry->getActiveSlotIndex();
    if(slot == INDEX_NONE || carry->isActorCarry(slot)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    // 3. Where it goes (3.11, A98 143b): the lower end of a one-way line; the closer end of a two-way line (TD13).
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, settings->endZoneLength);
    const float remaining = FMath::Abs(FTransportMath::endFraction(destination) - fraction) * shape.length;
    if(remaining < settings->minTravelDistance){
        // One-way: the player stands at the lower end and the item would have to go up (3.6 PROPOSED wrong-way message).
        return shape.bothWays ? T_Interaction_FailReason_NotAllowedInState : T_Transport_FailReason_WrongWay;
    }
    // 4. One direction at a time on a two-way line (S4-F14).
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;
    }
    // 5. Caps.
    const FGameplayTag cap = checkCap(shape, onLine.Num());
    if(cap.IsValid()){
        return cap;
    }
    // 6. A storage far end that cannot take it refuses up front: the item stays in the hands (3.11, 3.8). Host only.
    if(isServer()){
        const FName itemId = carry->getCarrySlots()[slot].itemId;
        if(const UInventoryData* target = findEndStorage(shape, destination)){
            const int32 alreadyGoing = countInTransitTo(shape.lineId, destination, itemId);
            FS_ItemStack probe;
            probe.itemId = itemId;
            probe.quantity = alreadyGoing + 1;
            if(target->canFit(probe) - alreadyGoing < 1){
                return T_Transport_FailReason_DestinationFull;
            }
        }
    }
    return FGameplayTag();
}

FS_TransportResult UTransportSubsystem::requestSendCarried(const FGuid& lineId, APawn* sender, const FVector& boardingPoint, const FS_TransportCheckOptions& options){
    if(!isServer()){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    const float fraction = FTransportMath::projectFraction(shape.pointA, shape.pointB, boardingPoint);
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(lineId, nullptr, onLine, rideOnLine);
    const FGameplayTag reason = checkSendCarried(shape, onLine, rideOnLine, sender, fraction, options);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Send carried on %s by %s refused: %s", *lineId.ToString(), *GetNameSafe(sender), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    UCarryComponent* carry = UCarryComponent::findOn(sender);
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, UTransportSettings::get()->endZoneLength);
    // B07 C6: Sent hands the entry to the caller. From here Transport owns it, and it is never lost.
    const FS_CarryEndResult ended = carry->endCarry(carry->getActiveSlotIndex(), E_EndCarryReason::Sent);
    if(ended.failReason.IsValid() || ended.entry.itemId.IsNone()){
        return FS_TransportResult::refusal(ended.failReason.IsValid() ? ended.failReason : T_Inventory_FailReason_NotFound);
    }
    // No second fit check: a carried thing is always one unit (B07 C4: "no slot ever holds a quantity"), so step 6 of
    // checkSendCarried was already the whole check, and the carry is ended only once the send is certain.
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    const FS_TransportPacket packet = beginPacket(runtime, shape, TArray<FS_InventoryEntry>{ended.entry}, fraction, FTransportMath::endFraction(destination), sender);
    FS_TransportResult result;
    result.id = packet.packetId;
    result.quantity = ended.entry.totalQuantity;
    return result;
}
```

> **Where it lands (3.8).** On a rope with no storage (every manual rope), the item lies at the landing spot of the far end as a loose item; `deliverPacket` already does that. On a storage line it goes into the far storage.

### Verify (Section 8)
Tier-2 tests "Carried send" (TR13.5): a carried Log on a 30 m rope with no storage leaves the hands (`Carry.Ended` with `Sent`) and lands loose at the far landing spot after 6 s; sent from the middle it takes 3 s (A100); a carried corpse (`AStubCarryableActor`) is refused `NotAllowedInState`; a full far storage refuses `DestinationFull` and the Log is still carried; at the lower end of a one-way slider: `WrongWay`.

### Handoff
Doc B07's `E_EndCarryReason::Sent` is now used. The press that triggers it is wired in Section 9.

---

# SECTION 9 — Riding a Line

**Goal:** a player who looks at a line and presses E rides it from where they look to the end the rules choose; one rider at a time; an attack, a jump, zero health, a dropped connection or a lost line ends the ride; a save while riding writes the end the ride heads to.
**Spec:** B09 3.11 (A92, A94 q128, A97 q127 a–e, A98 q143, A99, A100, A103 S4-F10/F11/F12/F14/F31, A104 HealthZero, A107 S5-F33, A109 XQ-S7-17), 3.6 (the lock counts a rider like a packet), §4 `RequestRide`, §5 `Transport.State.Riding`, §7 `RideStarted` / `RideEnded`; Doc R07 3.6, 3.14 (RopeRide, look limit); Doc B04 (the camera clamp); Doc R03 3.8, 3.9; Doc B02 (Downed); Doc B20 3.8 (disconnect); Doc R13 3.3.
**Depends on:** Section 8.

### The check order of a ride (first failure wins)

| Step | Check | Refusal |
| --- | --- | --- |
| 0 | A character; not already riding; nothing in the hands (a carrying player sends instead, A92) | `NotAllowedInState`; `HandsFull` |
| 1 | Not Downed, Restrained, in a scene (`Player.State.Incapacitated`) or talking (`Dialogue.State.Active`); the boarding point within `boardRange` (skipped by tests) | `NotAllowedInState`, `OutOfRange` |
| 2 | Nobody else rides this line (127d) | `Interaction.FailReason.InUse` (TD10, A99) |
| 3 | Destination by 3.11 (TD13); less than `minTravelDistance` left (the player is at that end already) | `NotAllowedInState` |
| 4 | Two-way line: not against the locked direction; never turned around for a rider (S4-F14) | `InUse` |
| 5 | Apply: the ride starts (Riding tag, RopeRide mode, the watches), `Transport.RideStarted` | — |

### What ends a ride (TD16)

| Event (host) | Reason | Rider |
| --- | --- | --- |
| The ride's time is up (timer, TR5) | `Arrived` | placed on its feet at the landing spot of the end it headed to (3.8) |
| `Combat.DamageApplied`: victim is the rider, Melee or Projectile, amount > 0 (a full block or a dodge applies 0) | `Damaged` (health still above 0) or `HealthZero` (that hit emptied it) | falls where it is (R03 3.8) |
| `Combat.HPDepleted` for the rider, or `Player.State.Incapacitated` added (Downed, Restrained) | `HealthZero` | falls; then B02's Downed or death flow runs (S4-F10) |
| `requestReleaseRide` (jump) | `Jumped` | falls |
| The line is removed (TR10) | `LineDestroyed` | falls |
| The player leaves (`handlePlayerLeft`), or the pawn is destroyed | `Disconnected` | placed at the end the ride headed to, before the pawn goes (127e) |

Hunger, thirst, illness, poison, bleeding, drowning, burning and debris never end a ride (A94): they are not Melee or Projectile.

### Files

```
Public/ItemTransportFramework/DefaultRideMovement.h          (new)   TEMPORARY until Doc R07
Private/ItemTransportFramework/DefaultRideMovement.cpp        (new)
Public/ItemTransportFramework/TransportRiderComponent.h      (new)
Private/ItemTransportFramework/TransportRiderComponent.cpp    (new)
Private/ItemTransportFramework/TransportSubsystemRides.cpp    (new)
```

### TR9.1 — The default RopeRide mover (TD14)

`Public/ItemTransportFramework/DefaultRideMovement.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "DefaultRideMovement.generated.h"

// TEMPORARY until Doc R07 builds RopeRide (R07 3.6, 3.14). R07 registers its own IBPI_RideMovement and this one is no longer used.
// MOVE_Custom with no physics: the host and the owning client place the character from the ride's start time and duration;
// the host does not correct the owning client during the ride; simulated proxies follow the character's normal movement.
UCLASS()
class THEAWAKEN_API UDefaultRideMovement : public UObject, public IBPI_RideMovement{
    GENERATED_BODY()

public:
    virtual void beginRideMovement_Implementation(ACharacter* rider, float travelYaw) override;
    virtual void updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw) override;
    virtual void endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt) override;

private:
    // The character's own setting, put back when the ride ends. Per machine.
    TMap<TWeakObjectPtr<ACharacter>, bool> savedControllerYaw;
};
```

`Private/ItemTransportFramework/DefaultRideMovement.cpp`

```cpp
#include "ItemTransportFramework/DefaultRideMovement.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

void UDefaultRideMovement::beginRideMovement_Implementation(ACharacter* rider, float travelYaw){
    if(rider == nullptr){
        return;
    }
    UCharacterMovementComponent* movement = rider->GetCharacterMovement();
    if(!savedControllerYaw.Contains(rider)){
        savedControllerYaw.Add(rider, rider->bUseControllerRotationYaw);
    }
    // R07 3.14: the body is locked facing the direction of travel; the camera may turn, the body does not follow it.
    rider->bUseControllerRotationYaw = false;
    rider->SetActorRotation(FRotator(0.0f, travelYaw, 0.0f));
    if(movement != nullptr){
        movement->StopMovementImmediately();
        // No walking, no sprinting (3.11): a custom mode with no physics; Transport places the character every frame.
        movement->SetMovementMode(MOVE_Custom, static_cast<uint8>(UTransportSettings::get()->ropeRideCustomMode));
        if(rider->HasAuthority()){
            // The host moves the rider itself; it must not fight the owning client's copy of the same computed position.
            movement->bIgnoreClientMovementErrorChecksAndCorrection = true;
        }
    }
    if(rider->IsLocallyControlled()){
        // 127c / Doc B04: about 90 degrees each way from the direction of travel; the player cannot look behind.
        if(AController* controller = rider->GetController()){
            const FRotator view = controller->GetControlRotation();
            controller->SetControlRotation(FRotator(view.Pitch, travelYaw, 0.0f));   // centre the limit
        }
        if(UFirstPersonCameraComponent* camera = rider->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->setLookLimit(travelYaw, UTransportSettings::get()->ropeRideLookLimit);
        }
    }
}

void UDefaultRideMovement::updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw){
    if(rider == nullptr){
        return;
    }
    rider->SetActorLocationAndRotation(location, FRotator(0.0f, travelYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void UDefaultRideMovement::endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt){
    if(rider == nullptr){
        return;
    }
    bool previousControllerYaw = false;
    if(savedControllerYaw.RemoveAndCopyValue(rider, previousControllerYaw)){
        rider->bUseControllerRotationYaw = previousControllerYaw;
    }
    if(!falls){
        rider->SetActorLocation(placeAt, false, nullptr, ETeleportType::TeleportPhysics);   // 3.8: released on the feet
    }
    if(UCharacterMovementComponent* movement = rider->GetCharacterMovement()){
        if(rider->HasAuthority()){
            movement->bIgnoreClientMovementErrorChecksAndCorrection = false;
        }
        // A placed rider settles on its feet in a frame; a released one falls under the normal rules (Doc R03 3.8, TD15).
        movement->SetMovementMode(MOVE_Falling);
    }
    if(rider->IsLocallyControlled()){
        if(UFirstPersonCameraComponent* camera = rider->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->clearLookLimit();
        }
    }
}
```

### TR9.2 — Header additions to `UTransportSubsystem`

Above the class, with the other forward declarations:

```cpp
struct FS_DamageEvent;
struct FS_HPDepletedMessage;
```

Public:

```cpp
    // ---- Section 9: riding (3.11). Host. ----
    // boardingPoint: where the rider's aim meets the line (TD12).
    FS_TransportResult requestRide(const FGuid& lineId, APawn* rider, const FVector& boardingPoint, const FS_TransportCheckOptions& options = FS_TransportCheckOptions());
    // 127b: jump. Refused NotAllowedInState (and nothing shown) when the pawn is not riding.
    FS_TransportResult releaseRide(APawn* rider);
    // Doc B20 3.8 / 127e: the leaving player's ride ends with Disconnected, at the end it heads to.
    void handlePlayerLeft(APlayerState* player);
    // TD22 (S4-F11, Doc R13 3.3): where a rider's character is written in a save. False when the pawn is not riding.
    bool getSavePositionFor(const APawn* pawn, FVector& outLocation) const;
    // The Interaction.Rope press (3.11, A92): a carrying player sends the carried item, anyone else rides.
    FS_TransportResult handleRopePress(ATransportLinkActor* line, APawn* pawn);
    // The same decision, read-only, for canInteract on every machine. A client checks only what it can see.
    FGameplayTag checkRopePress(const ATransportLinkActor* line, const APawn* pawn) const;
```

Protected:

```cpp
    FGameplayTag checkRide(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* rider, float fraction, const FS_TransportCheckOptions& options) const;
    // Finds the pawn's line and ends its ride there. Safe for a pawn that does not ride.
    void endRideOf(const APawn* pawn, E_RideEndReason reason);
    void watchRider(FS_TransportLineRuntime& runtime, APawn* rider);
    void unwatchRider(FS_TransportLineRuntime& runtime, APawn* rider);
    // TD24: Transport.State.Riding on the rider's Ability System Component, replicated (same call as B07's carry tag).
    void setRidingTag(APawn* pawn, bool isRidingNow) const;
    void onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damageEvent);
    void onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message);
    void onRiderIncapacitatedChanged(const FGameplayTag tag, int32 newCount, TWeakObjectPtr<APawn> rider);
    UFUNCTION()
    void onRiderDestroyed(AActor* destroyedActor);

    FGameplayMessageListenerHandle damageHandle;
    FGameplayMessageListenerHandle depletedHandle;
```

### TR9.3 — `TransportSubsystemRides.cpp` (delete the TEMPORARY `endRide` body in `TransportSubsystem.cpp`)

```cpp
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

// ---------------------------------------------------------------- checks

FGameplayTag UTransportSubsystem::checkRide(const FS_TransportLineShape& shape, const TArray<FS_TransportPacket>& onLine, const FS_TransportRide& rideOnLine, const APawn* rider, float fraction, const FS_TransportCheckOptions& options) const{
    const UTransportSettings* settings = UTransportSettings::get();
    // 0. A character, not already riding, empty hands (3.11, A92).
    if(Cast<ACharacter>(rider) == nullptr || isRiding(rider)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const UCarryComponent* carry = UCarryComponent::findOn(rider);
    if(carry != nullptr && carry->isCarryActive()){
        return T_Interaction_FailReason_HandsFull;
    }
    // 1. Not Downed, Restrained, in a scene or talking (3.11; Dialogue.State.Active, Doc R11); within reach (S4-F31).
    const UAbilitySystemComponent* abilitySystem = findAbilitySystem(rider);
    if(abilitySystem != nullptr && (abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated) || abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active))){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayerNear(rider, FTransportMath::pointAt(shape.pointA, shape.pointB, fraction), settings->boardRange);
        if(playerReason.IsValid()){
            return playerReason;
        }
    }
    // 2. One rider at a time (127d); the refusal "someone is already on it" (A99, TD10).
    if(rideOnLine.isActive()){
        return T_Interaction_FailReason_InUse;
    }
    // 3. Where the ride goes (3.11): the lower end of a one-way line from anywhere (A97); the closer end of a two-way one (A109).
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, settings->endZoneLength);
    if(FMath::Abs(FTransportMath::endFraction(destination) - fraction) * shape.length < settings->minTravelDistance){
        return T_Interaction_FailReason_NotAllowedInState;   // TD13: already at the end the ride would go to
    }
    // 4. A rider counts for the lock like a packet; the line is never turned around for a rider (S4-F14).
    if(shape.bothWays && !FTransportMath::directionAllows(directionOf(onLine, rideOnLine), FTransportMath::directionToward(destination))){
        return T_Interaction_FailReason_InUse;
    }
    return FGameplayTag();
}

FGameplayTag UTransportSubsystem::checkRopePress(const ATransportLinkActor* line, const APawn* pawn) const{
    FS_TransportLineShape shape;
    if(line == nullptr || pawn == nullptr || !line->getShape(shape)){
        return T_Interaction_FailReason_NotAllowedInState;
    }
    const float fraction = line->computeBoardingFraction(pawn);
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(line->getLineId(), line, onLine, rideOnLine);
    const FS_TransportCheckOptions options;
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return checkSendCarried(shape, onLine, rideOnLine, pawn, fraction, options);   // A92: carrying sends instead of riding
    }
    return checkRide(shape, onLine, rideOnLine, pawn, fraction, options);
}

FS_TransportResult UTransportSubsystem::handleRopePress(ATransportLinkActor* line, APawn* pawn){
    if(!isServer() || line == nullptr || pawn == nullptr){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    const FVector boardingPoint = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
    const UCarryComponent* carry = UCarryComponent::findOn(pawn);
    if(carry != nullptr && carry->isCarryActive()){
        return requestSendCarried(line->getLineId(), pawn, boardingPoint);
    }
    return requestRide(line->getLineId(), pawn, boardingPoint);
}

// ---------------------------------------------------------------- start and end

FS_TransportResult UTransportSubsystem::requestRide(const FGuid& lineId, APawn* rider, const FVector& boardingPoint, const FS_TransportCheckOptions& options){
    if(!isServer()){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotServer);
    }
    FS_TransportLineShape shape;
    if(!describeLine(lineId, shape)){
        return FS_TransportResult::refusal(T_Inventory_FailReason_NotFound);
    }
    const float fraction = FTransportMath::projectFraction(shape.pointA, shape.pointB, boardingPoint);
    TArray<FS_TransportPacket> onLine;
    FS_TransportRide rideOnLine;
    getTraffic(lineId, nullptr, onLine, rideOnLine);
    const FGameplayTag reason = checkRide(shape, onLine, rideOnLine, rider, fraction, options);
    if(reason.IsValid()){
        TRANSPORT_LOG(Log, this, "Ride on %s by %s refused: %s", *lineId.ToString(), *GetNameSafe(rider), *reason.ToString());
        return FS_TransportResult::refusal(reason);
    }
    const E_LineEnd destination = FTransportMath::getDestinationFrom(fraction, shape.length, shape.bothWays, shape.lowerEnd, UTransportSettings::get()->endZoneLength);
    FS_TransportRide started;
    started.rider = rider;
    started.rideId = FGuid::NewGuid();
    started.startTime = now();
    started.fromFraction = fraction;
    started.toFraction = FTransportMath::endFraction(destination);
    started.duration = FTransportMath::travelDuration(shape.fullDuration, started.fromFraction, started.toFraction);   // A100

    // TD16: the ride listeners, once per world (the bare automation world has no message router at Initialize).
    ensureRideListeners();
    FS_TransportLineRuntime& runtime = findOrAddRuntime(lineId);
    // Keep why the previous ride ended, for a client that gets the end and this start in one update (TR6). The actor
    // keeps it even when the idle runtime was already pruned.
    const ATransportLinkActor* lineActor = findLineActor(lineId);
    const FS_TransportRide& previous = lineActor != nullptr ? lineActor->getRide() : runtime.ride;
    started.lastEndedRideId = previous.lastEndedRideId;
    started.lastEndReason = previous.lastEndReason;
    runtime.ride = started;
    riderLines.Add(rider, lineId);
    watchRider(runtime, rider);   // registering a watch fires nothing
    afterChange(runtime, shape);
    // From here on `runtime` is not used: the tag and the mover may run callbacks that change the runtime map.
    setRidingTag(rider, true);
    // The host's copy of the character enters RopeRide now; every client does it from the replicated ride (TR6).
    if(UObject* mover = getRideMovement()){
        const float yaw = FTransportMath::travelYaw(shape.pointA, shape.pointB, started.fromFraction, started.toFraction, rider->GetActorRotation().Yaw);
        IBPI_RideMovement::Execute_beginRideMovement(mover, Cast<ACharacter>(rider), yaw);
    }
    TRANSPORT_LOG(Log, this, "%s rides %s to end %s from %.0f%% (%.1f s)", *GetNameSafe(rider), *lineId.ToString(), *UEnum::GetValueAsString(destination), fraction * 100.0f, started.duration);
    broadcastRide(T_Transport_RideStarted, lineId, started, E_RideEndReason::Arrived);
    FS_TransportResult result;
    result.id = started.rideId;
    return result;
}

void UTransportSubsystem::endRide(FS_TransportLineRuntime& runtime, const FS_TransportLineShape& shape, E_RideEndReason reason){
    if(!runtime.ride.isActive()){
        return;
    }
    const FS_TransportRide ended = runtime.ride;
    APawn* pawn = ended.rider;
    unwatchRider(runtime, pawn);   // removing a watch fires nothing
    riderLines.Remove(pawn);
    runtime.ride = FS_TransportRide();
    runtime.ride.lastEndedRideId = ended.rideId;   // a client raises Transport.RideEnded with this reason (TR6)
    runtime.ride.lastEndReason = reason;
    afterChange(runtime, shape);
    // From here on `runtime` is not used: the tag, the mover and the message may run callbacks that change the runtime map.
    setRidingTag(pawn, false);
    if(ACharacter* character = Cast<ACharacter>(pawn)){
        if(UObject* mover = getRideMovement()){
            // 3.8, 127e: Arrived and Disconnected stand at the landing spot of the end the ride headed to; the rest fall (TD15).
            const FVector placeAt = getRiderPlacement(shape, ended.getDestination(), character, findLineActor(shape.lineId));
            IBPI_RideMovement::Execute_endRideMovement(mover, character, FTransportMath::rideEndFalls(reason), placeAt);
        }
    }
    TRANSPORT_LOG(Log, this, "Ride of %s on %s ended: %s", *GetNameSafe(pawn), *shape.lineId.ToString(), *UEnum::GetValueAsString(reason));
    broadcastRide(T_Transport_RideEnded, shape.lineId, ended, reason);
}

void UTransportSubsystem::endRideOf(const APawn* pawn, E_RideEndReason reason){
    if(pawn == nullptr){
        return;
    }
    const TWeakObjectPtr<APawn> key(const_cast<APawn*>(pawn));
    const FGuid* found = riderLines.Find(key);
    if(found == nullptr){
        return;
    }
    const FGuid lineId = *found;
    FS_TransportLineRuntime* runtime = runtimes.Find(lineId);
    FS_TransportLineShape shape;
    if(runtime == nullptr || !describeLine(lineId, shape)){
        riderLines.Remove(key);   // stale: the line is gone (TR10 already ended the ride)
        return;
    }
    endRide(*runtime, shape, reason);
    pruneIdle();
}

FS_TransportResult UTransportSubsystem::releaseRide(APawn* rider){
    if(!isServer() || !isRiding(rider)){
        return FS_TransportResult::refusal(T_Interaction_FailReason_NotAllowedInState);
    }
    endRideOf(rider, E_RideEndReason::Jumped);   // 127b: falls from that point (R03 3.8)
    return FS_TransportResult();
}

void UTransportSubsystem::handlePlayerLeft(APlayerState* player){
    // 127e: the host places the rider at the end the ride heads to (B20 3.8), while the pawn still exists.
    endRideOf(player != nullptr ? player->GetPawn() : nullptr, E_RideEndReason::Disconnected);
}

bool UTransportSubsystem::getSavePositionFor(const APawn* pawn, FVector& outLocation) const{
    if(pawn == nullptr){
        return false;
    }
    const FGuid* lineId = riderLines.Find(TWeakObjectPtr<APawn>(const_cast<APawn*>(pawn)));
    const FS_TransportLineRuntime* runtime = lineId != nullptr ? findRuntime(*lineId) : nullptr;
    FS_TransportLineShape shape;
    if(runtime == nullptr || !runtime->ride.isActive() || !describeLine(*lineId, shape)){
        return false;
    }
    // S4-F11: the end the ride heads to, the same place the disconnect rule uses. The ride itself continues.
    outLocation = getRiderPlacement(shape, runtime->ride.getDestination(), Cast<ACharacter>(pawn), findLineActor(*lineId));
    return true;
}

// ---------------------------------------------------------------- the watches (TD16)

void UTransportSubsystem::watchRider(FS_TransportLineRuntime& runtime, APawn* rider){
    if(rider == nullptr){
        return;
    }
    if(UAbilitySystemComponent* abilitySystem = findAbilitySystem(rider)){
        runtime.riderAbilitySystem = abilitySystem;
        runtime.incapacitatedHandle = abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &UTransportSubsystem::onRiderIncapacitatedChanged, TWeakObjectPtr<APawn>(rider));
    }
    rider->OnDestroyed.AddUniqueDynamic(this, &UTransportSubsystem::onRiderDestroyed);
}

void UTransportSubsystem::unwatchRider(FS_TransportLineRuntime& runtime, APawn* rider){
    if(UAbilitySystemComponent* abilitySystem = runtime.riderAbilitySystem.Get()){
        abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved).Remove(runtime.incapacitatedHandle);
    }
    runtime.incapacitatedHandle.Reset();
    runtime.riderAbilitySystem.Reset();
    if(rider != nullptr){
        rider->OnDestroyed.RemoveDynamic(this, &UTransportSubsystem::onRiderDestroyed);
    }
}

void UTransportSubsystem::setRidingTag(APawn* pawn, bool isRidingNow) const{
    if(UAbilitySystemComponent* abilitySystem = findAbilitySystem(pawn)){
        // 5.8 has no AddReplicatedLooseGameplayTag: one call sets the host's count AND replicates the tag (as B07 does).
        abilitySystem->SetLooseGameplayTagCount(T_Transport_State_Riding, isRidingNow ? 1 : 0, EGameplayTagReplicationState::TagOnly);
    }
}

void UTransportSubsystem::onDamageApplied(FGameplayTag channel, const FS_DamageEvent& damageEvent){
    APawn* victim = Cast<APawn>(damageEvent.victim);
    if(!isServer() || victim == nullptr || !riderLines.Contains(victim)){
        return;
    }
    // A94 (question 128): only attack damage, Melee or Projectile. A107 (S5-F33): only when it was really applied.
    const bool isAttack = damageEvent.damageTypeTag.MatchesTagExact(T_DamageType_Melee) || damageEvent.damageTypeTag.MatchesTagExact(T_DamageType_Projectile);
    // A block only reduces damage in R03 (3.7 step 3): a partly blocked hit that still does damage ends the ride; a full block (0) does not.
    if(!isAttack || damageEvent.amount <= 0.0f){
        return;
    }
    // S4-F10: a hit that empties health ends the ride as HealthZero. Combat.HPDepleted comes after this message (R03 step 9).
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(victim);
    const bool isLethal = vitals != nullptr && vitals->getCurrentHP() <= 0.0f;
    endRideOf(victim, isLethal ? E_RideEndReason::HealthZero : E_RideEndReason::Damaged);
}

void UTransportSubsystem::onHealthDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message){
    if(isServer()){
        endRideOf(Cast<APawn>(message.victim), E_RideEndReason::HealthZero);   // any source (S4-F10)
    }
}

void UTransportSubsystem::onRiderIncapacitatedChanged(const FGameplayTag tag, int32 newCount, TWeakObjectPtr<APawn> rider){
    if(newCount > 0){
        endRideOf(rider.Get(), E_RideEndReason::HealthZero);   // Downed (B02), Restrained: the ride ends first, then B02 runs
    }
}

void UTransportSubsystem::onRiderDestroyed(AActor* destroyedActor){
    endRideOf(Cast<APawn>(destroyedActor), E_RideEndReason::Disconnected);
}
```

### TR9.4 — The rider component (requests from the owning client)

`Public/ItemTransportFramework/TransportRiderComponent.h`

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"
#include "TransportRiderComponent.generated.h"

class ATransportLinkActor;

// On the Character (Doc B19). The two Transport requests that are not the Interaction.Rope press: jump to let go (127b)
// and Send from a line end's storage (3.2, TD21). The owning client calls them; on the host they run directly.
// No replicated properties, no tick, nothing saved.
UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UTransportRiderComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UTransportRiderComponent();

    static UTransportRiderComponent* findOn(const AActor* actor);

    // TD26: Doc R04 / B17 bind the jump key to this while Transport.State.Riding is set.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Transport") void requestReleaseRide();
    // TD21: Doc B17's Send button on the storage screen of a line end.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Transport") void requestSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd);
    UFUNCTION(BlueprintPure, Category = "Awaken|Transport") bool isRiding() const;

protected:
    UFUNCTION(Server, Reliable)
    void serverReleaseRide();
    UFUNCTION(Server, Reliable)
    void serverSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd);

    // Logs and tells only the requester (Doc02 §6), through R01's request component.
    void refuse(const FGameplayTag& reason, const TCHAR* operation) const;
};
```

`Private/ItemTransportFramework/TransportRiderComponent.cpp`

```cpp
#include "ItemTransportFramework/TransportRiderComponent.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemInventoryFramework/UInventoryRequestComponent.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UTransportRiderComponent::UTransportRiderComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);   // Server RPCs need a replicated component; it has no replicated properties
}

UTransportRiderComponent* UTransportRiderComponent::findOn(const AActor* actor){
    if(actor == nullptr){
        return nullptr;
    }
    if(const APlayerState* player = Cast<APlayerState>(actor)){
        actor = player->GetPawn();
    }
    return actor != nullptr ? actor->FindComponentByClass<UTransportRiderComponent>() : nullptr;
}

void UTransportRiderComponent::requestReleaseRide(){
    serverReleaseRide();
}

void UTransportRiderComponent::requestSendFromStorage(ATransportLinkActor* line, E_LineEnd fromEnd){
    serverSendFromStorage(line, fromEnd);
}

bool UTransportRiderComponent::isRiding() const{
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    return transport != nullptr && transport->isRiding(Cast<APawn>(GetOwner()));
}

void UTransportRiderComponent::serverReleaseRide_Implementation(){
    // No gate: letting go must never be refused for a rate limit. Not riding: nothing happens (jump is also a normal jump).
    if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
        transport->releaseRide(Cast<APawn>(GetOwner()));
    }
}

void UTransportRiderComponent::serverSendFromStorage_Implementation(ATransportLinkActor* line, E_LineEnd fromEnd){
    APawn* pawn = Cast<APawn>(GetOwner());
    APlayerState* player = pawn != nullptr ? pawn->GetPlayerState() : nullptr;
    // R01's gate: one rate limit for every request, and the player-state check (Doc02 19.6).
    if(UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(player)){
        const FGameplayTag blocked = requests->gate(false, false);
        if(blocked.IsValid()){
            requests->refuse(blocked, TEXT("TransportSend"));
            return;
        }
    }
    UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr || line == nullptr){
        refuse(T_Inventory_FailReason_NotFound, TEXT("TransportSend"));
        return;
    }
    const FS_TransportResult result = transport->requestSendPacket(line->getLineId(), player, fromEnd);
    if(!result.succeeded()){
        refuse(result.failReason, TEXT("TransportSend"));
    }
}

void UTransportRiderComponent::refuse(const FGameplayTag& reason, const TCHAR* operation) const{
    const APawn* pawn = Cast<APawn>(GetOwner());
    UInventoryRequestComponent* requests = UInventoryRequestComponent::findFor(pawn != nullptr ? pawn->GetPlayerState() : nullptr);
    if(requests != nullptr){
        requests->refuse(reason, operation);
        return;
    }
    TRANSPORT_LOG(Log, this, "%s refused for %s: %s", operation, *GetNameSafe(GetOwner()), *reason.ToString());
}
```

> `line` crosses the network as an actor reference; the host only uses its `lineId` and re-reads the line from the B01 record, so a client cannot invent a line (Doc02 19.6).

### TR9.5 — Additions to `Initialize` and `Deinitialize` (`TransportSubsystem.cpp`)

Extra includes: `"ItemTransportFramework/DefaultRideMovement.h"`, `"CombatFramework/01Structs/S_CombatFramework.h"`, `"CombatFramework/02Tags/T_CombatFramework.h"`.

**Header addition** (protected, next to the other Section 9 helpers):

```cpp
    // TD14 + TD16: registers the default mover (if none) and the two ride-ending listeners, once. Safe to call often.
    // Called from Initialize and again at the start of every ride: the bare automation world creates world subsystems
    // before its game instance has a message router (the project's VFXCosmeticBridge notes the same), so Initialize alone
    // is not enough there.
    void ensureRideListeners();
```

The function (in `TransportSubsystem.cpp`):

```cpp
void UTransportSubsystem::ensureRideListeners(){
    // TD14: the default RopeRide mover, unless Doc R07 (or a test) registered one first. Outer: the game-instance services.
    if(UInventoryServices* services = UInventoryServices::get(this)){
        if(services->getSeam(UBPI_RideMovement::StaticClass()) == nullptr){
            services->registerSeam(UBPI_RideMovement::StaticClass(), NewObject<UDefaultRideMovement>(services));
        }
    }
    // TD16: what ends a ride. Combat raises both messages on the host (R03 §7).
    UWorld* world = GetWorld();
    if(damageHandle.IsValid() || world == nullptr || !UGameplayMessageSubsystem::HasInstance(world)){
        return;
    }
    UGameplayMessageSubsystem& router = UGameplayMessageSubsystem::Get(world);
    damageHandle = router.RegisterListener(T_Combat_DamageApplied.GetTag(), this, &UTransportSubsystem::onDamageApplied);
    depletedHandle = router.RegisterListener(T_Combat_HPDepleted.GetTag(), this, &UTransportSubsystem::onHealthDepleted);
}
```

At the end of `Initialize`, before the log line:

```cpp
    ensureRideListeners();
```

`requestRide` (TR9.3) calls it again before it starts a ride; it does nothing once the listeners exist.

At the start of `Deinitialize`:

```cpp
    damageHandle.Unregister();
    depletedHandle.Unregister();
```

### TR9.6 — The press: replace the two TEMPORARY bodies in `TransportLinkActor.cpp`

```cpp
bool ATransportLinkActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    // Read-only (B18 3.2). The client calls it for the prompt with what it can see; the host calls it again with everything.
    const UTransportSubsystem* transport = UTransportSubsystem::get(this);
    failReason = transport != nullptr ? transport->checkRopePress(this, Cast<APawn>(instigator)) : T_Interaction_FailReason_NotAllowedInState.GetTag();
    return !failReason.IsValid();
}

void ATransportLinkActor::interact_Implementation(AActor* instigator){
    // Host only (B18). B18's check 6 already ran canInteract; this is the safety net for a change in the same frame.
    APawn* pawn = Cast<APawn>(instigator);
    UTransportSubsystem* transport = UTransportSubsystem::get(this);
    if(transport == nullptr || pawn == nullptr){
        return;
    }
    const FS_TransportResult result = transport->handleRopePress(this, pawn);
    if(!result.succeeded()){
        if(UInteractionComponent* interaction = pawn->FindComponentByClass<UInteractionComponent>()){
            interaction->clientInteractRefused(this, result.failReason);   // the requester's one-line reason (B17 3.8)
        }
    }
}
```

### Verify (Section 9)
- Tier-2 tests "Ride" (TR13.5) pass with the stub mover.
- PIE (offline): look at a one-way rope from under its middle, press E: the character hangs under the line, faces down the line, cannot walk, the camera stops about 90° each side; it arrives at the lower end on its feet after half the traversal time. `Awaken.Transport.Jump` mid-ride: the character falls from there. `Awaken.Combat.Hit DamageType.Melee 5` mid-ride: falls; `Awaken.Combat.Hit DamageType.Starvation 5`: keeps riding.

### Handoff
Riding works with a TEMPORARY mover. Doc R07 replaces `UDefaultRideMovement` with its RopeRide mode (one `registerSeam` line); Doc R04 / B17 bind the jump key to `requestReleaseRide`.

---

# SECTION 10 — A Line Removed: Break Points and the Regrown Tree

**Goal:** when a line goes (an end demolished, collapsed or destroyed, or a regrown tree), the rider falls and every packet drops as loose items where it was at that moment; Doc B08 has one call for the tree.
**Spec:** B09 3.5 (straight-line check, A104 B09-03; only the rope is destroyed, the ends stay; S4-F16: no refund, in-use refusal, an end that collapses anyway ends the ride with LineDestroyed), 3.10 (ST-06: break points), §8; Doc B08 3.5; TD17, TD18.
**Depends on:** Sections 4 and 9.

### TR10.1 — Header additions to `UTransportSubsystem`

Public:

```cpp
    // ---- Section 10 (TD18). Host. Doc B08 calls it when a tree regrows; only the touching lines go, never their ends. ----
    int32 destroyLinesTouchingBox(const FBox& box);
```

Protected:

```cpp
    // B01 TR4: raised before the record is removed, so the record is still readable here.
    void onLineRemoved(const FS_LineRecord& record, E_LineRemovalCause cause);
    // B01 TR4.4: a restore is about to clear every record. Everything in transit is discarded (3.9, A93).
    void onLinesCleared();
    // Forgets one line's traffic WITHOUT dropping it (lost, not loose): ends its ride, releases its end pieces.
    void discardRuntime(const FGuid& lineId);
    FDelegateHandle lineRemovedHandle;
    FDelegateHandle linesClearedHandle;
```

### TR10.2 — Bind it (`TransportSubsystem.cpp`)

In `Initialize`, replace the `InitializeDependency` line with:

```cpp
    // Building's subsystem first: its two delegates are how Transport hears lines go (TD17).
    UBuildingSubsystem* building = Collection.InitializeDependency<UBuildingSubsystem>();
    if(building != nullptr){
        lineRemovedHandle = building->onLineRemoved.AddUObject(this, &UTransportSubsystem::onLineRemoved);
        linesClearedHandle = building->onLinesCleared.AddUObject(this, &UTransportSubsystem::onLinesCleared);
    }
```

In `Deinitialize`, before `runtimes.Reset()`:

```cpp
    if(UBuildingSubsystem* building = UBuildingSubsystem::get(this)){
        building->onLineRemoved.Remove(lineRemovedHandle);
        building->onLinesCleared.Remove(linesClearedHandle);
    }
```

In `processDueAt` (TR5.2), replace the `continue;` of the "line is gone" check with:

```cpp
            discardRuntime(item.lineId);   // a runtime whose record vanished must never linger (it would re-arm the timer)
            continue;
```

### Files

```
Private/ItemTransportFramework/TransportSubsystemLines.cpp   (new)
```

### TR10.3 — `TransportSubsystemLines.cpp`

```cpp
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "GameFramework/Character.h"

void UTransportSubsystem::discardRuntime(const FGuid& lineId){
    FS_TransportLineRuntime* runtime = runtimes.Find(lineId);
    if(runtime == nullptr){
        return;
    }
    FS_TransportLineShape shape;
    if(describeLine(lineId, shape)){
        // The record is still readable (onLinesCleared runs before B01 resets it): the rider falls the normal way.
        if(runtime->ride.isActive()){
            endRide(*runtime, shape, E_RideEndReason::LineDestroyed);
            runtime = runtimes.Find(lineId);   // a RideEnded listener may have changed the map
        }
        if(runtime != nullptr){
            runtime->packets.Reset();   // 3.9: items in transit are lost on a load, never dropped
            runtime->cargo.Reset();
            updateUses(*runtime, shape);
        }
        runtimes.Remove(lineId);
        return;
    }
    // No record any more: release the rider where it is; the end pieces are gone with the record.
    APawn* pawn = runtime->ride.isActive() ? runtime->ride.rider.Get() : nullptr;
    unwatchRider(*runtime, pawn);
    riderLines.Remove(pawn);
    runtimes.Remove(lineId);   // `runtime` is not used after this line
    if(pawn != nullptr){
        setRidingTag(pawn, false);
        ACharacter* character = Cast<ACharacter>(pawn);
        UObject* mover = getRideMovement();
        if(character != nullptr && mover != nullptr){
            IBPI_RideMovement::Execute_endRideMovement(mover, character, true, character->GetActorLocation());
        }
    }
}

void UTransportSubsystem::onLinesCleared(){
    TArray<FGuid> lineIds;
    runtimes.GetKeys(lineIds);
    for(const FGuid& lineId : lineIds){
        discardRuntime(lineId);
    }
    riderLines.Reset();
    scheduleNext();   // nothing left: the timer is cleared
    TRANSPORT_LOG(Log, this, "Building cleared its lines for a load: the traffic of %d line(s) was discarded (3.9, A93)", lineIds.Num());
}

void UTransportSubsystem::onLineRemoved(const FS_LineRecord& record, E_LineRemovalCause cause){
    FS_TransportLineRuntime* runtime = runtimes.Find(record.lineId);
    if(runtime == nullptr){
        return;   // nothing was on it
    }
    FS_TransportLineShape shape;
    if(!makeShape(record.lineId, record.definitionId, record.pointA, record.pointB, record.endPieceIdA, record.endPieceIdB, shape)){
        // An unknown definition: the points and the ends are all this needs.
        shape.lineId = record.lineId;
        shape.pointA = record.pointA;
        shape.pointB = record.pointB;
        shape.endPieceIdA = record.endPieceIdA;
        shape.endPieceIdB = record.endPieceIdB;
        shape.length = FVector::Dist(record.pointA, record.pointB);
    }
    // 3.5 / 3.11: the rider falls from where they are.
    if(runtime->ride.isActive()){
        endRide(*runtime, shape, E_RideEndReason::LineDestroyed);
        runtime = runtimes.Find(record.lineId);   // a RideEnded listener may have changed the map
    }
    // 3.10 (ST-06): every packet drops as loose items at its break point: where it was on the line at this moment.
    if(runtime != nullptr){
        const double time = now();
        const TArray<FS_TransportPacket> dropped = runtime->packets;
        const TMap<FGuid, TArray<FS_InventoryEntry>> cargo = runtime->cargo;
        runtime->packets.Reset();
        runtime->cargo.Reset();
        updateUses(*runtime, shape);   // B01 removes lines before their end piece, so the use is still removable
        for(const FS_TransportPacket& packet : dropped){
            const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
            const FVector breakPoint = FTransportMath::pointAt(record.pointA, record.pointB, fraction) - FVector(0.0f, 0.0f, UTransportSettings::get()->packetHangDepth);
            if(const TArray<FS_InventoryEntry>* entries = cargo.Find(packet.packetId)){
                for(const FS_InventoryEntry& entry : *entries){
                    spawnLoose(entry, breakPoint);   // loose: never saved, Doc02 19.7 lifetime (3.10)
                }
            }
            broadcastPacket(T_Transport_PacketArrived, packet, E_PacketEndReason::DroppedAtBreak, breakPoint);
        }
    }
    runtimes.Remove(record.lineId);
    scheduleNext();
    TRANSPORT_LOG(Log, this, "Line %s removed (%s): its traffic was dropped", *record.lineId.ToString(), *UEnum::GetValueAsString(cause));
}

int32 UTransportSubsystem::destroyLinesTouchingBox(const FBox& box){
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    const UBuildingRegistryCarrierComponent* carrier = building != nullptr ? building->getCarrier() : nullptr;
    if(!isServer() || carrier == nullptr || !box.IsValid){
        return 0;
    }
    // A104 (B09-03): the straight line between the ends, as thick as Building's placement sweep; the sag is visual only.
    const float radius = UBuildingSettings::get()->lineSweepRadius;
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_LineRecord>& line : carrier->lines){
        if(FTransportMath::segmentTouchesBox(line.Value.pointA, line.Value.pointB, radius, box)){
            doomed.Add(line.Key);
        }
    }
    for(const FGuid& lineId : doomed){
        building->removeLine(lineId, E_LineRemovalCause::TreeRegrowth);   // 3.5: only the rope; both end structures stay
    }
    return doomed.Num();
}
```

> **A tree is never an end (3.5, XQ-S4-15).** B01's `findEndPieceAt` only accepts placed pieces, so a tree's growth stage can never change an end; only `destroyLinesTouchingBox` connects trees to lines.

### Verify (Section 10)
Tier-2 tests "Line removed" (TR13.5): with a packet halfway and a rider on a line, `removePiece(endA, Removed)` → `RideEnded` with `LineDestroyed` (mover `falls`), one loose entry at the halfway point, `getLinkState` reports nothing; while a packet is on a line, `requestDemolishPiece(endA)` is refused `InUse`; a box across the middle of a line removes the line and keeps both ends; `clearAll()` discards a packet and a ride without dropping anything.

### Handoff
Doc B08: when a tree regrows (B08 3.5), call `UTransportSubsystem::get(world)->destroyLinesTouchingBox(treeBounds)`; B08's own rule already postpones regrowth while a piece occupies the spot.

---

# SECTION 11 — Patches Outside Transport

**Goal:** the five small changes other frameworks' files need so Transport works in the real game.
**Spec:** B09 3.11 (127e disconnect, S4-F11 save position, A92 press while carrying), §9; Doc B19 3.3 (components on the Character), Doc B20 3.8, Doc R13 3.3, Doc B18 §10 (`allowedWhileCarrying`), Doc B22 3.5.
**Depends on:** Section 10.

| Task | File (owner) | Change |
| --- | --- | --- |
| TR11.1 | `AwakenCharacter.h/.cpp` (B19) | the rider component |
| TR11.2 | `AInventoryTestCharacter.h/.cpp` (R01 test stub) | the same component, for tests |
| TR11.3 | `AwakenGameMode.cpp` (B19 / B20) | the leaving rider is placed at the end (127e) |
| TR11.4 | `GameFlowPositionSaveParticipant.cpp` (B06, Mohamed) | a rider is saved at the end the ride heads to (S4-F11) |
| TR11.5 | `DA_InteractionSettings` asset (B18 content) | `Interaction.Rope` works with full hands (A92) |
| TR11.6 | `CarryDebugView.cpp` (B07) | the line part of `Awaken.Debug.Carry` (TD23) |

### TR11.1 — The rider component on the Character (Doc B19)

`AwakenCharacter.h`: forward declaration `class UTransportRiderComponent;` and, after `shelter`:

```cpp
    // Doc B09 guide TR11.1: jump to let go of a line (127b) and the Send request of a line end's storage (3.2).
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UTransportRiderComponent> transportRider;
```

`AwakenCharacter.cpp`: include `"ItemTransportFramework/TransportRiderComponent.h"` and, at the end of the constructor:

```cpp
    transportRider = CreateDefaultSubobject<UTransportRiderComponent>(TEXT("TransportRider"));
```

### TR11.2 — The test character (R01's stub, used by every spec)

`AInventoryTestCharacter.h`: forward declaration and

```cpp
    // Doc B09 guide TR11.2. The real Character (AAwakenCharacter) carries the same component.
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTransportRiderComponent> transportRiderComponent;
```

`AInventoryTestCharacter.cpp`: include and `transportRiderComponent = CreateDefaultSubobject<UTransportRiderComponent>(TEXT("TransportRider"));`.

### TR11.3 — The leaving rider (Doc B20 3.8, 127e)

`AwakenGameMode.cpp`: include `"ItemTransportFramework/TransportSubsystem.h"`.

In `runLeaveCleanups(APlayerState* player)`, right after the dialogue block:

```cpp
    // Doc B09 3.11 (127e): a rider whose connection drops is placed at the end the ride heads to, while the pawn exists.
    if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
        transport->handlePlayerLeft(player);
    }
```

In `runStandInCleanups(AController* exiting)`, as the first line inside the existing `if(exiting != nullptr && exiting->PlayerState != nullptr){` block (that function has no `player` variable):

```cpp
        // Doc B09 3.11 (127e): the same, for a leave the session does not own.
        if(UTransportSubsystem* transport = UTransportSubsystem::get(this)){
            transport->handlePlayerLeft(exiting->PlayerState);
        }
```

Safe to run twice and for a player who does not ride. A pawn destroyed without these calls still ends its ride (`onRiderDestroyed`, `Disconnected`).

### TR11.4 — Where a rider is saved (Doc B06, owner Mohamed; Doc R13 3.3, S4-F11)

`GameFlowPositionSaveParticipant.cpp`: include `"ItemTransportFramework/TransportSubsystem.h"`. In `getSnapshotForSave_Implementation`, right after `record.location = pawn->GetActorLocation();`:

```cpp
    // Doc B09 3.11 (S4-F11) / Doc R13 3.3: a rider is written at the end the ride heads to; the ride itself continues.
    if(const UTransportSubsystem* transport = UTransportSubsystem::get(pawn)){
        FVector rideEnd = FVector::ZeroVector;
        if(transport->getSavePositionFor(pawn, rideEnd)){
            record.location = rideEnd;
        }
    }
```

Nothing else about a ride is saved (3.9); a reload starts the character on its feet at that end.

### TR11.5 — Full hands may press `Interaction.Rope` (Doc B18 §10)

Open the `DA_InteractionSettings` asset (`/Game/Awaken/Interaction`) and add **`Interaction.Rope`** to `allowedWhileCarrying`. Without it, B18's check 5 refuses a carrying player with `HandsFull` before Transport is asked, and a log can never be sent (A92).

### TR11.6 — The line part of `Awaken.Debug.Carry` (Doc B22 3.5, TD23)

`CarryDebugView.cpp` (B07): include `"ItemTransportFramework/DevTools/TransportDebugView.h"` and, inside `drawCarryDebug`, after the `for(const APlayerState* player …)` loop of each world:

```cpp
            TransportDebugView::appendCarryView(world, messageKey);   // Doc B09: each line, its direction, packets and rider
```

The function itself is written in TR13.2.

### Verify (Section 11)
- Clean build; `BP_AwakenCharacter` shows a `TransportRider` component.
- PIE: carry a log (`Awaken.Carry.Give Log`, B07), look at a rope: the prompt is `Interaction.Rope.Send` with no blocked reason.
- Save while riding (`Awaken.Save` path of R13), reload: the character stands at the end the ride headed to.

### Handoff
Transport is reachable from the real Character, the real leave flow and the real save.

---

# SECTION 12 — Networking Summary (Doc02 19.1, 19.2, 19.6)

**Carrier:** `UTransportSubsystem` is **server only** (clients do not need it to decide anything). What clients need — the packets in transit and the rider of each line — is replicated by **the line actor** (`ATransportLinkActor::packets` / `ride`, `COND_None`, RepNotify), which is what 3.3 (S4-F17) asks: one small list per line, read by late joiners. The line's geometry is `COND_InitialOnly` (B01). `Transport.State.Riding` replicates as a loose tag on the rider's Ability System Component.

**Messages (B09 §7, TD20):**

| Message | On the host | On a client |
| --- | --- | --- |
| `Transport.PacketSent` | broadcast by the subsystem; `Cosmetic.Event.Building.PacketSent` through B21 (A89) | raised locally from `OnRep_packets` (a new packet id) |
| `Transport.PacketArrived` | broadcast with the real reason (Arrived, LandedLoose, DroppedAtBreak) | raised locally when a packet id leaves the list (reason Arrived) |
| `Transport.RideStarted` | broadcast | raised locally from `OnRep_ride` |
| `Transport.RideEnded` | broadcast with the reason | raised locally from `OnRep_ride` with `lastEndReason` |

**Requests and what the host checks (Doc02 19.6):**

| Request | Travels as | Host checks |
| --- | --- | --- |
| Ride / send carried (`Interaction.Rope` press) | B18 `serverRequestInteract(line)` | B18's six checks (state, range to the cable, line of sight, hands via `allowedWhileCarrying`), then `checkRopePress`: boarding point from the **host's** eye and aim (TD12), `boardRange`, state, one rider, direction lock, caps, destination room |
| Send from storage | `UTransportRiderComponent::serverSendFromStorage(line, end)` | R01's request gate (rate, Downed / Restrained), the line re-read from the B01 record, `sendRange` to the start end, every rule of TR7 |
| Jump to let go | `UTransportRiderComponent::serverReleaseRide()` | the sender rides (else nothing); never rate-limited |

No position, fraction or item list is ever accepted from a client.

**Two machines, one ride (TD14):** the host and the rider's own machine both place the character from the same start time and duration on the synchronised server clock; the host does not correct the owning client during the ride; other machines see the character through its normal replicated movement. When the ride ends, the host re-enables corrections and both machines place or release the character the same way.

---

# SECTION 13 — Dev Tools, the Debug View, Tests, the Test Map, Acceptance

**Goal:** everything Doc B22 asks of a framework: console commands, the debug view, the log category, automated tests (including B22's two starter tests for B09), and the two-player check.
**Spec:** Doc B22 3.4 (commands), 3.5 (debug view), 3.6 (`LogAwakenTransport`), 3.7 (data checks), 3.8 (two-player rule), A103 (S4-F10, S4-F14 starter tests), A102 (a save while someone rides loads cleanly).
**Depends on:** Section 12.

### Files

```
Private/ItemTransportFramework/DevTools/TransportDevCommands.cpp   (new)
Private/ItemTransportFramework/DevTools/TransportDebugView.h       (new)
Private/ItemTransportFramework/DevTools/TransportDebugView.cpp     (new)
Private/ItemTransportFramework/Tests/TransportTestWorld.h          (new)
Private/ItemTransportFramework/Tests/TransportTestWorld.cpp        (new)
Private/ItemTransportFramework/Tests/TransportSpec.cpp             (new)
```

### TR13.1 — Dev commands (`TransportDevCommands.cpp`)

| Command | Does | Machine |
| --- | --- | --- |
| `Awaken.Transport.List` | every loaded line: type, length, traversal time, one way / both ways, direction, storage at each end, packets, rider | Host |
| `Awaken.Transport.Connect <lineType> <pieceIdA> <pieceIdB>` | places a line between the tops of two placed pieces (ids from `Awaken.Build.List`), free, no player checks | Host |
| `Awaken.Transport.Fill <pieceId> <itemId> <quantity>` | dev only: gives that piece a storage (TD8) if it has none and adds items | Host |
| `Awaken.Transport.Send <A\|B> [pN]` | the nearest line (≤ 10 m): send from that end's storage, through the real request (gate and checks) | Host |
| `Awaken.Transport.Ride [pN]` / `Awaken.Transport.SendCarried [pN]` | the nearest line: ride / send the carried item from where the player looks, player checks skipped | Host |
| `Awaken.Transport.Jump [pN]` | let go (127b) | Host |
| `Awaken.Transport.Finish` | everything on every line arrives now | Host |
| `Awaken.Transport.Regrow [halfSizeCm]` | a "regrown tree" box (default 100) at the point of the nearest line closest to the player: destroys the touching lines (TD18) | Host |
| `Awaken.Transport.Validate` | the B01 cross-check of TR5 (`validateDefinitions`): 0 errors expected | Any |

```cpp
// Doc B22 3.4: the Transport dev commands. Non-shipping only. Host unless noted.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportLog.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/TransportRiderComponent.h"
#include "ItemTransportFramework/TransportSubsystem.h"

// The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
namespace TransportDevCommands{
namespace{
    // "p1" picks the second player; nothing = the first. The other arguments are returned in outPlain.
    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments, TArray<FString>& outPlain){
        int32 index = 0;
        outPlain.Reset();
        for(const FString& argument : arguments){
            if(argument.Len() > 1 && argument.StartsWith(TEXT("p")) && argument.Mid(1).IsNumeric()){
                index = FCString::Atoi(*argument.Mid(1));
            }else{
                outPlain.Add(argument);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return (gameState != nullptr && gameState->PlayerArray.IsValidIndex(index)) ? gameState->PlayerArray[index].Get() : nullptr;
    }

    // The loaded line closest to the pawn's eye, within 10 m.
    ATransportLinkActor* nearestLine(UWorld* world, const APawn* pawn){
        ATransportLinkActor* best = nullptr;
        float bestDistance = 1000.0f;
        const FVector eye = pawn->GetPawnViewLocation();
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const float fraction = FTransportMath::projectFraction(iterator->getPointA(), iterator->getPointB(), eye);
            const float distance = FVector::Dist(eye, FTransportMath::pointAt(iterator->getPointA(), iterator->getPointB(), fraction));
            if(distance < bestDistance){
                best = *iterator;
                bestDistance = distance;
            }
        }
        return best;
    }

    // Shared start of the commands that act on the nearest line.
    bool prepare(UWorld* world, const TArray<FString>& arguments, const TCHAR* usage, APawn*& outPawn, ATransportLinkActor*& outLine, UTransportSubsystem*& outTransport, TArray<FString>& outPlain){
        const APlayerState* player = resolvePlayer(world, arguments, outPlain);
        outPawn = player != nullptr ? player->GetPawn() : nullptr;
        outTransport = UTransportSubsystem::get(world);
        outLine = outPawn != nullptr ? nearestLine(world, outPawn) : nullptr;
        if(!UBFL_Inventory::isServerWorld(world) || outTransport == nullptr || outLine == nullptr){
            TRANSPORT_LOG(Warning, world, "Usage: %s (host; stand within 10 m of a line)", usage);
            return false;
        }
        return true;
    }

    void report(UWorld* world, const TCHAR* what, const FS_TransportResult& result){
        const FString outcome = result.succeeded() ? FString::Printf(TEXT("done (%d unit(s))"), result.quantity) : FString::Printf(TEXT("refused %s"), *result.failReason.ToString());
        TRANSPORT_LOG(Log, world, "%s: %s", what, *outcome);
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(transport == nullptr || !UBFL_Inventory::isServerWorld(world)){
            TRANSPORT_LOG(Warning, world, "Awaken.Transport.List runs on the host");
            return;
        }
        int32 count = 0;
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const FS_TransportLinkState state = transport->getLinkState(iterator->getLineId());
            const FString way = state.runsBothWays ? FString(TEXT("both ways")) : FString::Printf(TEXT("one way to %s"), *UEnum::GetValueAsString(state.lowerEnd));
            const FString rider = state.ride.isActive() ? GetNameSafe(state.ride.rider) : FString(TEXT("none"));
            TRANSPORT_LOG(Log, world, "   %s %s: %.1f m, %.1f s, %s, %s, storage A %d B %d, %d packet(s), rider %s", *state.lineId.ToString(), *state.definitionId.ToString(),
                state.length / 100.0f, state.traversalDuration, *way, *UEnum::GetValueAsString(state.direction), state.hasStorageA ? 1 : 0, state.hasStorageB ? 1 : 0, state.packets.Num(), *rider);
            count++;
        }
        TRANSPORT_LOG(Log, world, "%d line(s), %d packet(s) in transit", count, transport->getPacketsInTransitTotal());
    }

    void cmdConnect(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        APlayerState* player = resolvePlayer(world, arguments, plain);
        UBuildingSubsystem* building = UBuildingSubsystem::get(world);
        FGuid pieceA;
        FGuid pieceB;
        if(player == nullptr || building == nullptr || plain.Num() < 3 || !FGuid::Parse(plain[1], pieceA) || !FGuid::Parse(plain[2], pieceB)){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Connect lineType pieceIdA pieceIdB [pN] (host)");
            return;
        }
        const FS_PieceSaveRecord* recordA = building->findPieceRecord(pieceA);
        const FS_PieceSaveRecord* recordB = building->findPieceRecord(pieceB);
        const UDA_BuildingPieceDefinition* definitionA = recordA != nullptr ? building->getPieceDefinition(recordA->definitionId) : nullptr;
        const UDA_BuildingPieceDefinition* definitionB = recordB != nullptr ? building->getPieceDefinition(recordB->definitionId) : nullptr;
        if(definitionA == nullptr || definitionB == nullptr){
            TRANSPORT_LOG(Warning, world, "Connect: both ids must be placed pieces (Awaken.Build.List)");
            return;
        }
        // The tops of the two pieces, as B01 does for a prebuilt line (BU9.3).
        FS_BuildPlacementRequest request;
        request.definitionId = FName(*plain[0]);
        request.proposedTransform = FTransform(recordA->transform.TransformPosition(FVector(0.0f, 0.0f, definitionA->supportBounds.Max.Z)));
        request.hasSecondTransform = true;
        request.secondTransform = FTransform(recordB->transform.TransformPosition(FVector(0.0f, 0.0f, definitionB->supportBounds.Max.Z)));
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        options.skipCost = true;
        options.skipUnlock = true;
        FGuid lineId;
        const FS_BuildValidationResult result = building->requestPlacePiece(player, request, lineId, options);
        TRANSPORT_LOG(Log, world, "Connect %s: %s", *plain[0], result.isValid ? *lineId.ToString() : *result.failReasonTag.ToString());
    }

    void cmdFill(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        resolvePlayer(world, arguments, plain);
        UInventoryRegistrySubsystem* registry = UInventoryRegistrySubsystem::get(world);
        FGuid pieceId;
        if(registry == nullptr || plain.Num() < 3 || !FGuid::Parse(plain[0], pieceId) || !UBFL_Inventory::isServerWorld(world)){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Fill pieceId itemId quantity (host)");
            return;
        }
        FS_ContainerRules rules;
        rules.defaultPerTypeLimit = 50;
        // Dev only: a real storage end is a container piece (B01 BD13); this gives a plain piece a data-only storage (TD8).
        UInventoryData* storage = registry->findOrCreateInventory(E_InventoryType::Container, pieceId, rules);
        const FS_InventoryResult added = storage != nullptr ? storage->addStack(FName(*plain[1]), FCString::Atoi(*plain[2])) : FS_InventoryResult();
        TRANSPORT_LOG(Log, world, "Fill %s: %d x %s %s", *pieceId.ToString(), added.quantity, *plain[1], added.succeeded() ? TEXT("added") : *added.failReason.ToString());
    }

    void cmdSend(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Send A|B [pN]"), pawn, line, transport, plain) || plain.Num() == 0){
            return;
        }
        // Through the real request: the gate and every check (TD21).
        if(UTransportRiderComponent* rider = UTransportRiderComponent::findOn(pawn)){
            rider->requestSendFromStorage(line, plain[0].Equals(TEXT("B"), ESearchCase::IgnoreCase) ? E_LineEnd::B : E_LineEnd::A);
            TRANSPORT_LOG(Log, world, "Send requested (see the line above or the refusal line)");
        }
    }

    void cmdRide(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Ride [pN]"), pawn, line, transport, plain)){
            return;
        }
        FS_TransportCheckOptions options;
        options.skipPlayerChecks = true;
        const FVector point = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
        report(world, TEXT("Ride"), transport->requestRide(line->getLineId(), pawn, point, options));
    }

    void cmdSendCarried(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.SendCarried [pN]"), pawn, line, transport, plain)){
            return;
        }
        FS_TransportCheckOptions options;
        options.skipPlayerChecks = true;
        const FVector point = FTransportMath::pointAt(line->getPointA(), line->getPointB(), line->computeBoardingFraction(pawn));
        report(world, TEXT("SendCarried"), transport->requestSendCarried(line->getLineId(), pawn, point, options));
    }

    void cmdJump(const TArray<FString>& arguments, UWorld* world){
        TArray<FString> plain;
        const APlayerState* player = resolvePlayer(world, arguments, plain);
        UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(player == nullptr || transport == nullptr){
            TRANSPORT_LOG(Warning, world, "Usage: Awaken.Transport.Jump [pN] (host)");
            return;
        }
        report(world, TEXT("Jump"), transport->releaseRide(player->GetPawn()));
    }

    void cmdFinish(const TArray<FString>& arguments, UWorld* world){
        if(UTransportSubsystem* transport = UTransportSubsystem::get(world)){
            transport->devFinishAll();
            TRANSPORT_LOG(Log, world, "Everything in transit arrived");
        }
    }

    void cmdRegrow(const TArray<FString>& arguments, UWorld* world){
        APawn* pawn = nullptr;
        ATransportLinkActor* line = nullptr;
        UTransportSubsystem* transport = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Transport.Regrow [halfSizeCm] [pN]"), pawn, line, transport, plain)){
            return;
        }
        const float halfSize = plain.Num() > 0 ? FCString::Atof(*plain[0]) : 100.0f;
        const float fraction = FTransportMath::projectFraction(line->getPointA(), line->getPointB(), pawn->GetPawnViewLocation());
        const FVector centre = FTransportMath::pointAt(line->getPointA(), line->getPointB(), fraction);
        const int32 destroyed = transport->destroyLinesTouchingBox(FBox::BuildAABB(centre, FVector(halfSize)));
        TRANSPORT_LOG(Log, world, "Regrow at %s: %d line(s) destroyed, their ends kept", *centre.ToCompactString(), destroyed);
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        if(transport == nullptr){
            return;
        }
        TArray<FString> errors;
        transport->validateDefinitions(errors);
        for(const FString& error : errors){
            TRANSPORT_LOG(Error, world, "%s", *error);
        }
        TRANSPORT_LOG(Log, world, "Awaken.Transport.Validate: %d error(s)", errors.Num());
    }

    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Transport.List"), TEXT("Every loaded line, its direction, packets and rider. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs connectCommand(TEXT("Awaken.Transport.Connect"), TEXT("Awaken.Transport.Connect lineType pieceIdA pieceIdB: a free line between the tops of two pieces. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdConnect));
    FAutoConsoleCommandWithWorldAndArgs fillCommand(TEXT("Awaken.Transport.Fill"), TEXT("Awaken.Transport.Fill pieceId itemId quantity: dev-only storage at a line end. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdFill));
    FAutoConsoleCommandWithWorldAndArgs sendCommand(TEXT("Awaken.Transport.Send"), TEXT("Awaken.Transport.Send A|B [pN]: send from that end's storage on the nearest line. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSend));
    FAutoConsoleCommandWithWorldAndArgs rideCommand(TEXT("Awaken.Transport.Ride"), TEXT("Awaken.Transport.Ride [pN]: ride the nearest line from where the player looks. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRide));
    FAutoConsoleCommandWithWorldAndArgs sendCarriedCommand(TEXT("Awaken.Transport.SendCarried"), TEXT("Awaken.Transport.SendCarried [pN]: send the carried item on the nearest line. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdSendCarried));
    FAutoConsoleCommandWithWorldAndArgs jumpCommand(TEXT("Awaken.Transport.Jump"), TEXT("Awaken.Transport.Jump [pN]: let go of the line (127b). Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdJump));
    FAutoConsoleCommandWithWorldAndArgs finishCommand(TEXT("Awaken.Transport.Finish"), TEXT("Everything in transit arrives now. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdFinish));
    FAutoConsoleCommandWithWorldAndArgs regrowCommand(TEXT("Awaken.Transport.Regrow"), TEXT("Awaken.Transport.Regrow [halfSizeCm]: a regrown-tree box on the nearest line (B09 3.5). Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdRegrow));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Transport.Validate"), TEXT("Checks every line type against its B01 piece."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
```

### TR13.2 — The debug view part (`TransportDebugView.h/.cpp`, TD23)

`Private/ItemTransportFramework/DevTools/TransportDebugView.h`

```cpp
#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

class UWorld;

namespace TransportDebugView{
    // Doc B22 3.5: the rope / slider part of Awaken.Debug.Carry (owners B07 and B09). Called by B07's view (TR11.6)
    // on its own 0.25 s ticker, only while the view is on. Local, never replicated.
    void appendCarryView(const UWorld* world, int32& messageKey);
}

#endif
```

`Private/ItemTransportFramework/DevTools/TransportDebugView.cpp`

```cpp
#include "ItemTransportFramework/DevTools/TransportDebugView.h"

#if !UE_BUILD_SHIPPING

#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportMath.h"
#include "ItemTransportFramework/TransportSubsystem.h"

namespace TransportDebugView{
    void appendCarryView(const UWorld* world, int32& messageKey){
        if(GEngine == nullptr || world == nullptr){
            return;
        }
        const UTransportSubsystem* transport = UTransportSubsystem::get(world);
        const double time = transport != nullptr ? transport->now() : world->GetTimeSeconds();
        for(TActorIterator<ATransportLinkActor> iterator(world); iterator; ++iterator){
            const ATransportLinkActor* line = *iterator;
            FS_TransportLineShape shape;
            const bool isKnown = line->getShape(shape);
            const E_LineDirection direction = line->getVisibleDirection();
            const FString way = !isKnown ? FString(TEXT("unknown type")) : (shape.bothWays ? FString(TEXT("both ways")) : FString::Printf(TEXT("one way to %s"), shape.lowerEnd == E_LineEnd::A ? TEXT("A") : TEXT("B")));
            const FString rider = line->getRide().isActive() ? GetNameSafe(line->getRide().rider) : FString(TEXT("none"));
            GEngine->AddOnScreenDebugMessage(messageKey++, 0.3f, direction == E_LineDirection::Free ? FColor::Green : FColor::Orange,
                FString::Printf(TEXT("[Line] %s %s, %s, now %s, %d packet(s), rider %s"), *line->getDefinitionId().ToString(), *line->getLineId().ToString(EGuidFormats::Short),
                    *way, *UEnum::GetValueAsString(direction), line->getPackets().Num(), *rider));
            // 3D: the straight line (A104 B09-03), an arrow for the direction in use, a sphere per packet.
            const FColor colour = direction == E_LineDirection::Free ? FColor::Green : FColor::Orange;
            DrawDebugLine(world, line->getPointA(), line->getPointB(), colour, false, 0.3f, 0, 2.0f);
            if(direction != E_LineDirection::Free){
                const FVector travel = (direction == E_LineDirection::AToB ? line->getPointB() - line->getPointA() : line->getPointA() - line->getPointB()).GetSafeNormal();
                const FVector middle = (line->getPointA() + line->getPointB()) * 0.5f;
                DrawDebugDirectionalArrow(world, middle - travel * 100.0f, middle + travel * 100.0f, 60.0f, colour, false, 0.3f, 0, 3.0f);
            }
            for(const FS_TransportPacket& packet : line->getPackets()){
                const float fraction = FTransportMath::fractionAt(time, packet.startTime, packet.duration, packet.fromFraction, packet.toFraction);
                DrawDebugSphere(world, FTransportMath::pointAt(line->getPointA(), line->getPointB(), fraction), 20.0f, 8, FColor::Yellow, false, 0.3f);
            }
        }
    }
}

#endif
```

### TR13.3 — The tier-2 helper (`TransportTestWorld.h/.cpp`)

```cpp
// Private/ItemTransportFramework/Tests/TransportTestWorld.h
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/Tests/BuildingTestWorld.h"

class APawn;
class AInventoryTestPlayerState;
class UDA_TransportLinkDefinition;
class UInventoryData;
class UStubRideMovement;
class UTransportSubsystem;

// B01's test world (R01 fixture, a 100 m static floor, an empty building catalog) plus Transport: test line types,
// the stub mover and a frozen clock. Lines are placed through B01's real placement, with the player checks skipped.
struct FTransportTestWorld{
    FTransportTestWorld();

    FBuildingTestWorld build;
    UTransportSubsystem* transport = nullptr;
    UStubRideMovement* mover = nullptr;
    AInventoryTestPlayerState* builder = nullptr;
    double clock = 1000.0;
    int32 lineCount = 0;

    // A line type: a B01 TwoPoint piece and its transport definition, both called lineTypeId.
    UDA_TransportLinkDefinition* addLineType(FName lineTypeId, float travelSpeed, int32 capacity, bool isAdvanced, int32 maxPackets = 4, float maxDistance = 6000.0f);
    // Two posts standing on the floor, `distance` apart along X, tops at topA / topB (cm), and a line between the tops.
    FGuid makeLine(FName lineTypeId, float distance, float topA, float topB, FGuid* outEndA = nullptr, FGuid* outEndB = nullptr);
    // TD8: a container inventory whose id is that end piece's id.
    UInventoryData* addStorage(const FGuid& endPieceId, int32 perTypeLimit = 50);
    AInventoryTestPlayerState* makePlayerAt(const FVector& location);
    APawn* pawnOf(AInventoryTestPlayerState* player) const;
    FVector pointOn(const FGuid& lineId, float fraction) const;
    // Moves the frozen clock forward and runs everything due.
    void advance(double seconds);
};
```

```cpp
// Private/ItemTransportFramework/Tests/TransportTestWorld.cpp
#include "ItemTransportFramework/Tests/TransportTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "ItemTransportFramework/Stubs/TransportStubs.h"

FTransportTestWorld::FTransportTestWorld(){
    transport = UTransportSubsystem::get(build.fixture.world());
    transport->resetDefinitionsForTest();
    transport->setTestNow(clock);
    // Replaces the TEMPORARY default mover registered by the subsystem: tests never move a character.
    mover = NewObject<UStubRideMovement>(build.fixture.services());
    build.fixture.services()->registerSeam(UBPI_RideMovement::StaticClass(), mover);
    builder = build.makeBuilder(FVector(0.0f, 4800.0f, 100.0f));   // far from every line: never in a sweep
}

UDA_TransportLinkDefinition* FTransportTestWorld::addLineType(FName lineTypeId, float travelSpeed, int32 capacity, bool isAdvanced, int32 maxPackets, float maxDistance){
    UDA_BuildingPieceDefinition* piece = build.addPiece(lineTypeId, false, FVector(5.0f), 1.0f, 0.0f, {});
    piece->placementMode = E_BuildPlacementMode::TwoPoint;
    piece->maxLineDistance = maxDistance;
    piece->lineActorClass = TSoftClassPtr<ABuildingLineActor>(ATransportLinkActor::StaticClass());
    UDA_TransportLinkDefinition* definition = NewObject<UDA_TransportLinkDefinition>(transport);
    definition->lineDefinitionId = lineTypeId;
    definition->travelSpeed = travelSpeed;
    definition->capacity = capacity;
    definition->runsBothWays = isAdvanced;
    definition->maxPacketsInTransit = maxPackets;
    definition->maxDistance = maxDistance;
    transport->registerDefinition(definition);
    return definition;
}

FGuid FTransportTestWorld::makeLine(FName lineTypeId, float distance, float topA, float topB, FGuid* outEndA, FGuid* outEndB){
    // Each line on its own row of the 100 m floor (y from -40 m, 8 m apart), so no line ever blocks another's sweep.
    const float y = -4000.0f + lineCount * 800.0f;
    const float x = -2500.0f;
    const FName postA(*FString::Printf(TEXT("TestPostA%d"), lineCount));
    const FName postB(*FString::Printf(TEXT("TestPostB%d"), lineCount));
    lineCount++;
    build.addPiece(postA, true, FVector(20.0f, 20.0f, topA * 0.5f), 1.0f, 0.0f, {});
    build.addPiece(postB, true, FVector(20.0f, 20.0f, topB * 0.5f), 1.0f, 0.0f, {});
    const FGuid endA = build.place(builder, postA, FVector(x, y, 0.0f));
    const FGuid endB = build.place(builder, postB, FVector(x + distance, y, 0.0f));
    if(outEndA != nullptr){
        *outEndA = endA;
    }
    if(outEndB != nullptr){
        *outEndB = endB;
    }
    FS_BuildPlacementRequest request;
    request.definitionId = lineTypeId;
    request.proposedTransform = FTransform(FVector(x, y, topA));
    request.hasSecondTransform = true;
    request.secondTransform = FTransform(FVector(x + distance, y, topB));
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    options.skipCost = true;
    options.skipUnlock = true;
    FGuid lineId;
    build.building->requestPlacePiece(builder, request, lineId, options);
    return lineId;
}

UInventoryData* FTransportTestWorld::addStorage(const FGuid& endPieceId, int32 perTypeLimit){
    FS_ContainerRules rules;
    rules.defaultPerTypeLimit = perTypeLimit;
    return build.fixture.registry()->findOrCreateInventory(E_InventoryType::Container, endPieceId, rules);
}

AInventoryTestPlayerState* FTransportTestWorld::makePlayerAt(const FVector& location){
    return build.makeBuilder(location);
}

APawn* FTransportTestWorld::pawnOf(AInventoryTestPlayerState* player) const{
    return player != nullptr ? player->GetPawn() : nullptr;
}

FVector FTransportTestWorld::pointOn(const FGuid& lineId, float fraction) const{
    FS_TransportLineShape shape;
    transport->describeLine(lineId, shape);
    return FTransportMath::pointAt(shape.pointA, shape.pointB, fraction);
}

void FTransportTestWorld::advance(double seconds){
    clock += seconds;
    transport->setTestNow(clock);
    transport->processDue();
}

#endif
```

### TR13.4 — What the tier-2 spec covers

| Describe | Covers | Spec |
| --- | --- | --- |
| Data and defaults | settings defaults; a line's traversal time = length ÷ speed; Transport is **not** a save participant | 3.1 (A104), 3.6, 3.9, §8 |
| Direction | 12 m drop: one way, a send from the lower end `WrongWay`; exactly 10 m: both ways; advanced 20 m: both ways | 3.6 (S4-F35) |
| Storage send | 15 sticks, capacity 10: 10 leave, 5 stay, 10 arrive after the traversal time; far limit 4: only 4 leave; far full: `DestinationFull`, nothing moves; far fills during transit: rest loose at the landing spot; no far storage: all loose; `CapReached` | 3.2, 3.8, 3.10 |
| Direction lock (B22 starter) | both-ways line, a packet A→B in transit: a ride toward A is refused `InUse`; after arrival it starts | 3.6 (S4-F14), B22 A103 |
| Carried send | rope without storage: the log leaves the hands, arrives loose after 6 s; from the middle in 3 s; a carried actor `NotAllowedInState`; far storage full: `DestinationFull`, still carried; at the lower end: `WrongWay` | 3.11 (A92, A100, S4-F32, XQ-S4-03) |
| Ride | boards at the middle of a one-way line, half the time; a second rider `InUse`; jump `Jumped` (falls); melee `Damaged` (falls); a fully blocked hit (0 damage) and starvation keep riding; `HPDepleted` → `HealthZero` (B22 starter); arrival places at the far landing spot; the save position is that end; a player leaving → `Disconnected` | 3.11 (A94, A97, A100, S4-F10, S4-F11, S5-F33) |
| Line removed | rider `LineDestroyed`, a halfway packet loose at the halfway point; a busy end refuses hand demolition; a regrown-tree box removes the line, both ends stay; B01's `clearAll()` (a load) discards the packet and the ride and drops nothing | 3.5 (S4-F16, B09-03), 3.9, 3.10 (ST-06), §8 (A93) |

### TR13.5 — `TransportSpec.cpp`

```cpp
// Doc B09 guide TR13.5: the automation spec of the Item Transport framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/Stubs/CarryStubs.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Stubs/InventoryStubs.h"
#include "ItemInventoryFramework/03Interfaces/BPI_LooseItemSpawner.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/Stubs/TransportStubs.h"
#include "ItemTransportFramework/Tests/TransportTestWorld.h"

namespace TransportSpecHelpers{
    FS_InventoryEntry makeTransportUnit(FName itemId){
        FS_InventoryEntry entry;
        entry.itemId = itemId;
        entry.totalQuantity = 1;
        return entry;
    }

    const UStubLooseItemSpawner* transportLooseSpawner(FTransportTestWorld& test){
        return test.build.fixture.stub<UStubLooseItemSpawner, UBPI_LooseItemSpawner>();
    }

    // The reason of the next Transport.RideEnded on this world.
    struct FTransportRideEndWatch{
        FGameplayMessageListenerHandle handle;
        bool hasEnded = false;
        E_RideEndReason reason = E_RideEndReason::Arrived;

        explicit FTransportRideEndWatch(UWorld* world){
            handle = UGameplayMessageSubsystem::Get(world).RegisterListener<FS_TransportRideMessage>(T_Transport_RideEnded.GetTag(), [this](FGameplayTag channel, const FS_TransportRideMessage& message){
                hasEnded = true;
                reason = message.reason;
            });
        }

        ~FTransportRideEndWatch(){
            handle.Unregister();
        }
    };

    void broadcastTransportHit(UWorld* world, APawn* victim, const FGameplayTag& damageType, float amount, bool isBlocked){
        FS_DamageEvent damageEvent;
        damageEvent.victim = victim;
        damageEvent.amount = amount;
        damageEvent.amountBefore = amount;
        damageEvent.damageTypeTag = damageType;
        damageEvent.isBlocked = isBlocked;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_DamageApplied, damageEvent);
    }
}

using namespace TransportSpecHelpers;

BEGIN_DEFINE_SPEC(FTransportSpec, "Awaken.Transport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTransportSpec)

void FTransportSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    Describe("Data and defaults", [this](){
        It("uses the spec defaults, times a line by its length, and is never a save participant", [this](){
            FTransportTestWorld test;
            TestEqual(TEXT("10 m both-ways margin (3.6)"), UTransportSettings::get()->bothWaysHeightMargin, 1000.0f);
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 3000.0f);
            const FGuid line = test.makeLine(TEXT("Rope"), 2000.0f, 300.0f, 300.0f);
            TestTrue(TEXT("the line was placed"), line.IsValid());
            const FS_TransportLinkState state = test.transport->getLinkState(line);
            TestTrue(TEXT("20 m at 5 m/s is 4 s (A104)"), FMath::IsNearlyEqual(state.traversalDuration, 4.0f, 0.05f));
            TestTrue(TEXT("idle and free"), state.stateTag == T_Transport_State_Idle && state.direction == E_LineDirection::Free);
            TestFalse(TEXT("nothing in transit is ever saved (3.9, A93)"), test.transport->GetClass()->ImplementsInterface(UBPI_SaveParticipant::StaticClass()));
        });
    });

    Describe("Direction", [this](){
        It("runs one way past the margin, both ways at the margin and on an advanced line", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 800.0f, 10, false);
            test.addLineType(TEXT("AdvancedSlider"), 800.0f, 10, true);
            FGuid highEnd;
            FGuid lowEnd;
            const FGuid steep = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &highEnd, &lowEnd);
            test.addStorage(highEnd)->addStack(TEXT("Stick"), 5);
            test.addStorage(lowEnd)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("12 m drop: one way"), !test.transport->getLinkState(steep).runsBothWays);
            TestTrue(TEXT("never up from the lower end"), test.transport->requestSendPacket(steep, test.builder, E_LineEnd::B, options).failReason == T_Transport_FailReason_WrongWay);
            TestTrue(TEXT("down from the higher end"), test.transport->requestSendPacket(steep, test.builder, E_LineEnd::A, options).succeeded());
            const FGuid margin = test.makeLine(TEXT("Slider"), 3000.0f, 1300.0f, 300.0f);
            TestTrue(TEXT("exactly 10 m: both ways (inclusive)"), test.transport->getLinkState(margin).runsBothWays);
            const FGuid advanced = test.makeLine(TEXT("AdvancedSlider"), 3000.0f, 2300.0f, 300.0f);
            TestTrue(TEXT("advanced, 20 m: both ways"), test.transport->getLinkState(advanced).runsBothWays);
        });
    });

    Describe("Storage send", [this](){
        It("sends up to capacity, keeps the rest, and arrives after the traversal time", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            UInventoryData* start = test.addStorage(endA);
            UInventoryData* target = test.addStorage(endB);
            start->addStack(TEXT("Stick"), 15);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            const FS_TransportResult sent = test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            TestTrue(TEXT("sent"), sent.succeeded());
            TestEqual(TEXT("capacity 10 in one packet (TD5)"), sent.quantity, 10);
            TestEqual(TEXT("the rest stays (3.2)"), start->getTotalQuantity(TEXT("Stick")), 5);
            TestEqual(TEXT("in transit"), test.transport->getPacketsInTransitTotal(), 1);
            test.advance(2.0);
            TestEqual(TEXT("not yet at 2 s of about 3 s"), target->getTotalQuantity(TEXT("Stick")), 0);
            test.advance(2.0);
            TestEqual(TEXT("arrived in the far storage"), target->getTotalQuantity(TEXT("Stick")), 10);
            TestEqual(TEXT("nothing in transit"), test.transport->getPacketsInTransitTotal(), 0);
        });

        It("takes only what fits, refuses a full far end up front, and lands loose when it fills up on the way", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false, 2);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            UInventoryData* start = test.addStorage(endA);
            UInventoryData* target = test.addStorage(endB, 4);
            start->addStack(TEXT("Stick"), 20);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestEqual(TEXT("only 4 fit at the far end (TD7)"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).quantity, 4);
            TestTrue(TEXT("the 4 on the way count: full up front"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Transport_FailReason_DestinationFull);
            TestEqual(TEXT("nothing moved on the refusal"), start->getTotalQuantity(TEXT("Stick")), 16);
            target->addStack(TEXT("Stick"), 4);   // someone filled the far storage while the packet travels
            test.advance(10.0);
            TestEqual(TEXT("still 4 in the far storage"), target->getTotalQuantity(TEXT("Stick")), 4);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestTrue(TEXT("the 4 lie at the landing spot (ST-06)"), spawner->spawnedEntries.Num() == 1 && spawner->spawnedEntries[0].totalQuantity == 4);
        });

        It("lands loose without far storage, refuses an empty start, and stops at the cap", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 5, false, 2);
            FGuid endA;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA);
            UInventoryData* start = test.addStorage(endA);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("empty start: nothing to send"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Inventory_FailReason_NotFound);
            start->addStack(TEXT("Stick"), 20);
            TestTrue(TEXT("first"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("second"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("third: CapReached (TD6)"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Transport_FailReason_CapReached);
            test.advance(10.0);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestEqual(TEXT("both packets lie loose at the far end (3.8)"), spawner->spawnedEntries.Num(), 2);
        });
    });

    Describe("Direction lock", [this](){
        It("refuses a rider against a packet on a two-way line, and frees the line after arrival (S4-F14)", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 300.0f, 300.0f, &endA, &endB);
            test.addStorage(endA)->addStack(TEXT("Stick"), 3);
            test.addStorage(endB);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("a packet A to B"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("the line is locked A to B"), test.transport->getLinkState(line).direction == E_LineDirection::AToB);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.9f) - FVector(0.0f, 0.0f, 150.0f));
            const FVector nearB = test.pointOn(line, 0.95f);   // inside B's end zone: the ride would go to A
            TestTrue(TEXT("a ride toward A is refused InUse"), test.transport->requestRide(line, test.pawnOf(rider), nearB, options).failReason == T_Interaction_FailReason_InUse);
            test.advance(5.0);
            TestTrue(TEXT("free again"), test.transport->getLinkState(line).direction == E_LineDirection::Free);
            TestTrue(TEXT("now the ride starts"), test.transport->requestRide(line, test.pawnOf(rider), nearB, options).succeeded());
        });
    });

    Describe("Carried send", [this](){
        It("sends the active carried item, times a partway send by its share, and refuses a corpse", [this](){
            FTransportTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 3000.0f);
            // Level ends: exactly 30 m, so 6 s at 5 m/s; it runs both ways, and from end A's zone a send goes to B (TD13).
            const FGuid line = test.makeLine(TEXT("Rope"), 3000.0f, 300.0f, 300.0f);
            AInventoryTestPlayerState* player = test.makePlayerAt(test.pointOn(line, 0.0f) + FVector(100.0f, 0.0f, -150.0f));
            UCarryComponent* carry = UCarryComponent::findFor(player);
            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("sent from end A"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).succeeded());
            TestFalse(TEXT("the hands are empty (B07 Sent)"), carry->isCarryActive());
            test.advance(5.9);
            TestEqual(TEXT("not before 6 s"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
            test.advance(0.2);
            TestEqual(TEXT("loose at the far end of a rope without storage (3.8)"), transportLooseSpawner(test)->spawnedEntries.Num(), 1);

            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            const FS_TransportResult middle = test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.5f), options);
            TestTrue(TEXT("from the middle"), middle.succeeded());
            const TArray<FS_TransportPacket> packets = test.transport->getLinkState(line).packets;
            TestTrue(TEXT("half the time (A100)"), packets.Num() == 1 && FMath::IsNearlyEqual(packets[0].duration, 3.0f, 0.05f));

            AStubCarryableActor* corpse = test.build.fixture.world()->SpawnActor<AStubCarryableActor>();
            carry->beginCarryActor(corpse);
            TestTrue(TEXT("a carried corpse is refused (XQ-S4-03)"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).failReason == T_Interaction_FailReason_NotAllowedInState);
            TestTrue(TEXT("and stays in the hands"), carry->isCarryActive());
        });

        It("keeps the item in the hands when the far storage is full, and refuses at the lower end", [this](){
            FTransportTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            // A far storage that is full for logs: limit 1, and one log already in it (forced past the rules).
            test.addStorage(endB, 1)->addStackForced(TEXT("Log"), 1, 0);
            AInventoryTestPlayerState* player = test.makePlayerAt(test.pointOn(line, 0.0f) + FVector(100.0f, 0.0f, -150.0f));
            UCarryComponent* carry = UCarryComponent::findFor(player);
            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("DestinationFull up front"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).failReason == T_Transport_FailReason_DestinationFull);
            TestTrue(TEXT("still carried (3.11)"), carry->isCarryActive());
            TestTrue(TEXT("at the lower end of a one-way line: WrongWay"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 1.0f), options).failReason == T_Transport_FailReason_WrongWay);
        });
    });

    Describe("Ride", [this](){
        It("rides from the middle in half the time, one rider at a time, and arrives on its feet at the far end", [this](){
            FTransportTestWorld test;
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 5000.0f);
            // 40 m along the ground with a 12 m drop: one way, to end B.
            const FGuid line = test.makeLine(TEXT("Rope"), 4000.0f, 1500.0f, 300.0f);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.5f) - FVector(0.0f, 0.0f, 300.0f));
            AInventoryTestPlayerState* second = test.makePlayerAt(test.pointOn(line, 0.2f) - FVector(0.0f, 0.0f, 300.0f));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            FTransportRideEndWatch watch(test.build.fixture.world());
            const float fullTime = test.transport->getLinkState(line).traversalDuration;
            TestTrue(TEXT("boards under the middle of a 40 m rope (A97)"), test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.5f), options).succeeded());
            TestEqual(TEXT("RopeRide began"), test.mover->beginCount, 1);
            TestTrue(TEXT("half the traversal time (A100)"), FMath::IsNearlyEqual(test.transport->getLinkState(line).ride.duration, fullTime * 0.5f, 0.05f));
            TestTrue(TEXT("one rider at a time (127d)"), test.transport->requestRide(line, test.pawnOf(second), test.pointOn(line, 0.2f), options).failReason == T_Interaction_FailReason_InUse);
            FVector saved = FVector::ZeroVector;
            TestTrue(TEXT("a save writes the far end (S4-F11)"), test.transport->getSavePositionFor(test.pawnOf(rider), saved) && saved.X > test.pointOn(line, 0.9f).X);
            test.advance(fullTime * 0.5f + 0.1f);
            TestTrue(TEXT("arrived"), watch.hasEnded && watch.reason == E_RideEndReason::Arrived);
            TestFalse(TEXT("placed on its feet, not falling (3.8)"), test.mover->lastFalls);
            TestFalse(TEXT("no longer riding"), test.transport->isRiding(test.pawnOf(rider)));
        });

        It("ends on jump, on attack damage and at zero health, never on a blocked hit or starvation", [this](){
            FTransportTestWorld test;
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 5000.0f);
            const FGuid line = test.makeLine(TEXT("Rope"), 4000.0f, 1500.0f, 300.0f);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            APawn* pawn = test.pawnOf(rider);
            UWorld* world = test.build.fixture.world();
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch jumped(world);
            TestTrue(TEXT("jump lets go"), test.transport->releaseRide(pawn).succeeded());
            TestTrue(TEXT("Jumped, falls (127b)"), jumped.reason == E_RideEndReason::Jumped && test.mover->lastFalls);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch hit(world);
            broadcastTransportHit(world, pawn, T_DamageType_Melee.GetTag(), 0.0f, true);   // a full block applies 0 (R03 3.7)
            broadcastTransportHit(world, pawn, T_DamageType_Starvation.GetTag(), 5.0f, false);
            TestFalse(TEXT("a fully blocked hit and starvation keep the ride (A94, S5-F33)"), hit.hasEnded);
            broadcastTransportHit(world, pawn, T_DamageType_Melee.GetTag(), 3.0f, true);   // a partial block still does damage
            TestTrue(TEXT("damaging melee ends it, even partly blocked: Damaged"), hit.hasEnded && hit.reason == E_RideEndReason::Damaged);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch depleted(world);
            FS_HPDepletedMessage message;
            message.victim = pawn;
            UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_HPDepleted, message);
            TestTrue(TEXT("zero health: HealthZero (S4-F10, B22 starter)"), depleted.hasEnded && depleted.reason == E_RideEndReason::HealthZero);
            TestTrue(TEXT("the line is free at once"), test.transport->getLinkState(line).stateTag == T_Transport_State_Idle);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch left(world);
            test.transport->handlePlayerLeft(rider);
            TestTrue(TEXT("a dropped connection is placed at the end (127e)"), left.reason == E_RideEndReason::Disconnected && !test.mover->lastFalls);
        });
    });

    Describe("Line removed", [this](){
        It("drops the rider and the packets where they are, protects busy ends, and a regrown tree takes only the line", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &endA, &endB);
            test.addStorage(endA)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.1f), options);

            FS_BuildCheckOptions demolish;
            demolish.skipPlayerChecks = true;
            TestFalse(TEXT("a busy end refuses hand demolition (S4-F16)"), test.build.building->requestDemolishPiece(test.builder, endA, demolish).succeeded());

            test.advance(test.transport->getLinkState(line).traversalDuration * 0.5f);   // the packet is exactly halfway
            const FVector halfway = test.pointOn(line, 0.5f);   // read before the record goes
            FTransportRideEndWatch watch(test.build.fixture.world());
            test.build.building->removePiece(endA, E_PieceRemovalReason::Removed, FGuid());
            TestTrue(TEXT("the rider falls: LineDestroyed"), watch.reason == E_RideEndReason::LineDestroyed && test.mover->lastFalls);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestEqual(TEXT("the packet dropped loose"), spawner->spawnedEntries.Num(), 1);
            TestTrue(TEXT("at the break point, halfway (ST-06)"), spawner->spawnLocations.Num() == 1 && FMath::IsNearlyEqual(spawner->spawnLocations[0].X, halfway.X, 50.0f));
            TestEqual(TEXT("nothing left in transit"), test.transport->getPacketsInTransitTotal(), 0);

            FGuid treeEndA;
            FGuid treeEndB;
            const FGuid second = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &treeEndA, &treeEndB);
            const FVector middle = test.pointOn(second, 0.5f);
            TestEqual(TEXT("a regrown tree across the middle (3.5)"), test.transport->destroyLinesTouchingBox(FBox::BuildAABB(middle, FVector(100.0f))), 1);
            TestTrue(TEXT("the line is gone"), test.build.building->findLineRecord(second) == nullptr);
            TestTrue(TEXT("both ends stay"), test.build.building->findPieceRecord(treeEndA) != nullptr && test.build.building->findPieceRecord(treeEndB) != nullptr);
        });

        It("discards everything in transit when Building clears its records for a load, and drops nothing (3.9, A93)", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            const FGuid line = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &endA);
            test.addStorage(endA)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.1f), options);
            test.build.building->clearAll();   // what restoreFromSnapshot does first (B01 BU13.2, TR4.4)
            TestEqual(TEXT("nothing in transit"), test.transport->getPacketsInTransitTotal(), 0);
            TestEqual(TEXT("lost, not loose: nothing was dropped"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
            TestFalse(TEXT("the rider is free to ride again"), test.transport->isRiding(test.pawnOf(rider)));
            test.advance(10.0);
            TestEqual(TEXT("and nothing arrives later"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
        });
    });
}

#endif
```

> `pointOn(line, 0.5f) - (0, 0, 300)` puts the stub character under the line; with `skipPlayerChecks` the range is not tested here. Range, line of sight and the aim-based boarding point are tested in PIE (TR13.7, TR13.8).

### TR13.6 — The test map

Use the B01 test map (BU14.6). Add, once, two foundations with a wall each about 25 m apart on level ground, and a third wall on a 12 m high stack of foundations (a one-way line from it). Lines are runtime records: connect them with `Awaken.Transport.Connect` (ids from `Awaken.Build.List`). No new assets.

### TR13.7 — Offline acceptance (standalone `-game`, read the log)

1. `Awaken.Transport.Validate` → `0 error(s)`.
2. `Awaken.Transport.Connect Rope <wallA> <wallB>` (level walls): a `TransportLinkActor` exists; `Awaken.Transport.List` shows `both ways, Free`.
3. `Awaken.Carry.Give Log` (B07), stand at wall A, look at the rope, press E: the log leaves the hands, travels (a cube moves along the rope), lands loose under the rope beside wall B.
4. Without carrying, press E under the middle of the rope: the character rides to the closer end, cannot walk, the camera stops about 90° each way; it arrives on its feet. Ride again, `Awaken.Transport.Jump`: falls from there.
5. `Awaken.Transport.Connect Slider <highWall> <lowWall>`; `Awaken.Transport.Fill <highWall> Stick 25` and `Fill <lowWall> Stick 1`: `Awaken.Transport.Send B` near the low wall → refused `Transport.FailReason.WrongWay`; `Send A` near the high wall → 20 (capacity) leave, 5 stay; after the traversal time `List` shows nothing in transit.
6. Start a ride and, mid-ride, `Awaken.Combat.Hit DamageType.Melee 5`: `RideEnded … Damaged`, falls.
7. With a packet in transit, demolish an end by hand (B01 build mode): refused `InUse`. `Awaken.Transport.Regrow` on the rope: `1 line(s) destroyed`, both walls stay.
8. Save while riding, reload: the character stands at the end the ride headed to; no packet remains (A93).

### TR13.8 — The two-player check (Doc B22 3.8; listen server + 1 client, then a late joiner)

1. The client rides; the host sees the client hang under the line and move down it smoothly; both arrive together.
2. The host sends a packet; the client sees it move and hears `Transport.PacketSent` locally (log line on the client).
3. While the host's packet travels A→B on a two-way line, the client presses E toward A: refused `InUse`, the one-line reason shows only on the client.
4. A second client joins while a packet and a rider are on a line: it sees both at the right place at once (S4-F17).
5. The riding client disconnects: the host's log shows `Disconnected`; on rejoin the character stands at the end the ride headed to.
6. The client's E on a line while carrying a corpse: refused `NotAllowedInState`.

Record each row as done or open in the status file (as R01/B07/R02 did).

### Verify (Section 13)
- `Awaken.Transport` 16/16 pass (the spec's 12 `It` blocks plus the 4 `Awaken.Transport.Math` tests, which the same filter runs); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13, and B01's `Awaken.Building`).
- TR13.7 rows 1–8 verified from the log; TR13.8 done or recorded as open.

### Handoff
Transport is complete on its side. What other owners still have to do is Appendix C.

---

# Appendix A — Files

```
Public/ItemTransportFramework/
    00Enums/E_ItemTransportFramework.h              TR1.1   (was empty)
    01Structs/S_ItemTransportFramework.h            TR1.2   (was empty)
    02Tags/T_ItemTransportFramework.h               TR1.3   (was empty)
    03Interfaces/BPI_RideMovement.h                 TR1.4
    04Delegates/D_ItemTransportFramework.h          TR1.2
    DA_TransportLinkDefinition.h                    TR2.1   (was empty)
    DefaultRideMovement.h                           TR9.1   TEMPORARY until Doc R07
    TransportLinkActor.h                            TR6.1   (was empty)
    TransportLog.h                                  TR0.2
    TransportMath.h                                 TR3.1
    TransportRiderComponent.h                       TR9.4
    TransportSubsystem.h                            TR5.1 + TR7.1, TR8.1, TR9.2, TR10.1   (was empty)
    UTransportSettings.h                            TR0.3
Private/ItemTransportFramework/
    02Tags/T_ItemTransportFramework.cpp             TR1.3   (was empty)
    DA_TransportLinkDefinition.cpp                  TR2.1
    DefaultRideMovement.cpp                         TR9.1
    TransportLinkActor.cpp                          TR6.2, TR9.6   (was empty)
    TransportLog.cpp                                TR0.2
    TransportMath.cpp                               TR3.2
    TransportRiderComponent.cpp                     TR9.4
    TransportSubsystem.cpp                          TR5.2, TR9.5 (ensureRideListeners), TR10.2   (was empty)
    TransportSubsystemPackets.cpp                   TR7.2, TR7.3, TR8.2
    TransportSubsystemRides.cpp                     TR9.3
    TransportSubsystemLines.cpp                     TR10.3
    UTransportSettings.cpp                          TR0.3
    Stubs/TransportStubs.h/.cpp                     TR1.5
    DevTools/TransportDevCommands.cpp               TR13.1
    DevTools/TransportDebugView.h/.cpp              TR13.2
    Tests/TransportMathTests.cpp                    TR3.3
    Tests/TransportTestWorld.h/.cpp                 TR13.3
    Tests/TransportSpec.cpp                         TR13.5
Patched outside Transport:
    BuildingFramework: E_BuildingFramework.h, BuildingSubsystem.h, BuildingSubsystemLines.cpp, BuildingSubsystemSave.cpp   TR4
    GameFrameworkClassTable: AwakenCharacter.h/.cpp, AwakenGameMode.cpp                           TR11.1, TR11.3
    ItemInventoryFramework/Stubs: AInventoryTestCharacter.h/.cpp                                 TR11.2
    GameFlowSaveSlotFramework: GameFlowPositionSaveParticipant.cpp                               TR11.4
    CarryEncumbranceFramework/DevTools: CarryDebugView.cpp                                       TR11.6
    Config/DefaultGame.ini (asset type)                                                         TR2.2
Content:
    /Game/Awaken/Transport/DA_Transport_Rope, DA_Transport_Slider, DA_Transport_AdvancedSlider  TR2.3
    B01 line pieces: lineActorClass = TransportLinkActor                                       TR2.3
    DA_InteractionSettings: allowedWhileCarrying += Interaction.Rope                            TR11.5
```

# Appendix B — Tags and data to register

| Tag | Status | Declared in |
| --- | --- | --- |
| `Transport.PacketSent`, `Transport.PacketArrived` | Tag Registry | `T_ItemTransportFramework` |
| `Transport.RideStarted`, `Transport.RideEnded` | approved, A101 | `T_ItemTransportFramework` |
| `Transport.State.Idle`, `Transport.State.InTransit` | Tag Registry (`Transport.State.*`) | `T_ItemTransportFramework` |
| `Transport.State.Riding` | PROPOSED (A101 note) | `T_ItemTransportFramework` |
| `Transport.FailReason.DestinationFull`, `CapReached`, `WrongWay` | approved, A104 | `T_ItemTransportFramework` |
| `Interaction.Rope` | approved, A101 | already in B11's `T_InteractionFrameworkExtension` |
| `Cosmetic.Event.Building.PacketSent` | A89 | already in B21's tag file |

DT_ReasonText rows (Doc R10 3.9): the three `Transport.FailReason.*` tags. String Table keys (PLACEHOLDER): `Interaction.Rope.Ride`, `Interaction.Rope.Send`, `Transport.Line.Rope`, `Transport.Line.Slider`.

Data names beyond spec §6: `lineDefinitionId`, `presentation` (spec `PresentationType`), `runsBothWays`, `maxPacketsInTransit`, `landingInset`, `packetMesh`, `packetMeshScale` on the definition (TD2, TD6, TD9, TD27); every value in `UTransportSettings`. Enums beyond spec §5: `E_LineEnd`, `E_RideEndReason`, `E_PacketEndReason` (the reasons are the approved payload values of §7).

# Appendix C — Open points

**Questions for the designer (each has a working default in the guide):**

1. TD3 — packets and rides are timed in real seconds on the server clock, not R12 game time (which runs 24× and has 1 s steps). A sleep skip therefore does not rush a packet; it arrives a few seconds later as normal. Confirm, and should 3.10 say "absolute server time" instead of "game time"?
2. TD5 — one storage send is one packet of up to `capacity` units and may mix item types (wood and stones in one crate). Confirm, or one item type per packet?
3. TD6 — the caps count packets, not units. Confirm.
4. TD7 — a storage send takes only what fits at the far end now (minus what is already on its way); nothing at all fits → `DestinationFull`. Confirm.
5. TD9 — loose items and an arriving rider land 1.5 m back from the end, under the line, on the ground. Confirm.
6. TD13 — on a two-way line, a player standing within 3 m of an end rides (or sends) to the far end; elsewhere to the closer end. Confirm the end zone (the spec's "closer end" alone would make two-way lines unusable from their ends).
7. TD13 — less than 1 m of line left: refused (`NotAllowedInState`; for a carried item on a one-way line, `WrongWay`). Confirm.
8. TD10 — the busy-line reason of A99 is `Interaction.FailReason.InUse` ("someone is already on it"). Confirm, or name a `Transport.FailReason.Busy`.
9. TD16 — a lethal attack ends the ride as `HealthZero`, not `Damaged`. Confirm.
10. TD16 — `Player.State.Incapacitated` (Downed, but also Restrained or a scene start) ends a ride as `HealthZero`. Is a separate reason wanted for a scene?

**Handoffs to other owners:**

| Owner | What |
| --- | --- |
| R07 | Implement RopeRide as an `IBPI_RideMovement` and register it (replaces `UDefaultRideMovement`); move `ropeRideLookLimit` into R07's data; `E_LocomotionState::RopeRide` from `Transport.State.Riding` |
| R03 / R07 | Fall damage on landing after `Damaged`, `Jumped`, `LineDestroyed`, `HealthZero` (R03 3.8); Transport only sets `MOVE_Falling` |
| R04 / B17 | Bind the jump key to `UTransportRiderComponent::requestReleaseRide` while `Transport.State.Riding` is set; block Sprint / Dodge / attacks while riding (R07 3.6: "cannot walk or sprint") by `Transport.State.Riding` |
| B17 | A **Send** button on the storage screen of a line end (calls `requestSendFromStorage`); `CanOpenBag` refuses RopeRide by `Transport.State.Riding`; the three refusal lines; a "this line runs one way" marker in the build preview (3.6 PROPOSED) |
| B01 (Yasir) | Accept the TR4 patch (`removeLine`, `onLineRemoved`, `onLinesCleared` raised first in `clearAll`, `findLineActor`); BU12's preview may show the line's direction from `FTransportMath::runsBothWays` / `getLowerEnd` (3.6) |
| B06 (Mohamed) | Accept the TR11.4 patch in `GameFlowPositionSaveParticipant` |
| B08 | Call `UTransportSubsystem::destroyLinesTouchingBox(treeBounds)` when a tree regrows (3.5) |
| B02 | Nothing new: Downed sets `Player.State.Incapacitated`, which ends a ride (`HealthZero`) before B02's flow runs from that spot |
| B11 | The manual rope-fixing tool and its animation (3.4) drive B01's `fixLineStart` / `requestPlacePiece`; Transport adds nothing |
| R09 / R15 | Travel loop and arrival sounds and effects from `Transport.PacketSent` / `PacketArrived` (local on every machine, TD20) and `Cosmetic.Event.Building.PacketSent`; the rope-snap effect when a line is removed (B01 has no message for it yet) |
| R10 | String Table rows for the prompt keys and DT_ReasonText rows for the three `Transport.FailReason.*` tags |
| B04 | Replace the TEMPORARY host eye (`GetPawnViewLocation`) in `checkPlayerNear` and `computeBoardingFraction` with the stance eye height, as in B18 |
| Doc02 18.1 | When areas stream, a line actor may be missing: Transport already works from records; `updateUses` then cannot mark the ends in use (logged) |

# Appendix D — Definition of done

- Clean Editor Development build, no new warnings; whole-module unity stress build clean (`-StressTestUnity -DisableAdaptiveUnity`).
- `Awaken.Transport` 16/16 green (spec 12/12 plus Math 4/4); the other groups unchanged (R01 36/36, R05 12/12, B07 10/10, R02 13/13, B01 `Awaken.Building`).
- `Awaken.Transport.Validate` = 0 errors on the content; *Data Validation* on `/Game/Awaken/Transport` = 0 errors.
- TR13.7 steps 1–8 verified from the log; TR13.8 done or recorded as open.
- Doc02 §20.7 checklist: no PascalCase project names, no `b` prefixes, `E_/FS_/BPI_/FD_/T_` everywhere, braces per 20.4, the 00Enums–04Delegates layout with one file per category, every Unreal-forced name listed in 0.1.
- After finishing (the project's framework routine): add the **Doc B09 Item Transport** section to `Implementation Guide/IMPLEMENTATION_STATUS.md` (sections table TR0–TR13, deviations, open/handoffs, build/test log, imported FAB assets — same format as R01/R05/B07/R02), run `graphify update .`, then commit and push to `yasir`.
