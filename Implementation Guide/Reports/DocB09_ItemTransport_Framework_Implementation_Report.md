# Implementation Report — Doc B09 Item Transport Framework

**Guide:** `Implementation Guide/TheAwaken_DocB09_StepByStep_Implementation_Guide.md` (sections TR0–TR13)
**Date:** 2026-11-29 · **Branch:** `yasir` (committed locally, **not pushed**)
**Module:** `TheAwaken` (`THEAWAKEN_API`) · **Engine:** UE 5.8

---

## 1. Summary

The Item Transport framework is built as the guide describes. Rope and slider lines now move things:
- **Line types as data:** `UDA_TransportLinkDefinition` (speed, capacity, distance, two-way flag, packet cap), keyed by the B01 piece id of the line.
- **Rules without a world:** `FTransportMath` holds direction, the height margin, the end zone, partway duration, the boarding point, and the line-against-box test.
- **The subsystem (host):** `UTransportSubsystem` owns all traffic, timed on the server clock with one world timer. Nothing ticks when idle, and nothing is saved.
- **The line actor:** `ATransportLinkActor`, a subclass of `ABuildingLineActor`. It replicates the packet list and the ride, draws packets with instanced meshes, raises the four `Transport.*` messages locally on clients, and is the `Interaction.Rope` target.
- **Send from storage:** sends the start storage's contents up to capacity, counting only what fits at the far end. Arrival goes into the far storage, or loose at the landing spot.
- **Send carried:** the active carry slot only, never a carried actor (corpse), through B07's `endCarry(Sent)`.
- **Riding:** one rider per line, using a TEMPORARY `UDefaultRideMovement` until R07 exists. A ride ends on arrival, jump, attack damage, zero health, Downed/Restrained, disconnect or line removal.
- **Line removed:** packets drop loose at their break points and the rider falls. A regrown-tree box removes only the line. B01's `clearAll()` (a load) discards all traffic without dropping anything.
- **Tools and tests:** dev commands, the line part of `Awaken.Debug.Carry`, tier-1 and tier-2 tests.

| Result | State |
| --- | --- |
| Editor Development build | Clean on the first compile, **no code fixes needed**, 0 warnings |
| Whole-module unity stress build | Clean |
| `Awaken.Transport` automation | **16 / 16** (4 Math + 12 spec) |
| Groups re-run | Building 18/18, Inventory 36/36, Equipment 12/12, Carry 10/10, Crafting 13/13, Checkpoint 16/16, GameFlow 5/5, Save 8/8, Interaction 9/9, Combat 4/4 |
| Content | 3 line definitions, 2 new slider pieces, `lineActorClass` set on all three line pieces (section 5) |
| TR13.7 offline acceptance | Step 1 verified (`Validate` 0 errors, 3 line types loaded). Steps 2–8 open |
| TR13.8 two-player check | Not done |

---

## 2. Files created (B09 framework)

### Public — `Source/TheAwaken/Public/ItemTransportFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `TransportLog.h` | 11 | `LogAwakenTransport` and `TRANSPORT_LOG` (adds the machine role) |
| `UTransportSettings.h` | 52 | Project Settings → Game → Awaken Transport: margin 10 m, end zone 3 m, min travel 1 m, world packet cap 64, ranges, ride look limit 90°, hang depths, RopeRide custom mode |
| `03Interfaces/BPI_RideMovement.h` | 34 | The RopeRide seam for R07 (begin / update / end) (TD14) |
| `04Delegates/D_ItemTransportFramework.h` | 4 | Layout file; includes the structs header (UHT delegate-only-header fix) |
| `TransportMath.h` | 71 | `FS_TransportLineShape`, `FS_TransportCheckOptions`, `FTransportMath` (the pure rules) |
| `DefaultRideMovement.h` | 23 | TEMPORARY RopeRide mover (`MOVE_Custom`, no client corrections while riding, B04 look limit) |
| `TransportRiderComponent.h` | 37 | On the Character: `requestReleaseRide` (jump, TD26), `requestSendFromStorage` (TD21), server RPCs |

### Public — filled (they existed as empty files)

| File | Change |
| --- | --- |
| `00Enums/E_ItemTransportFramework.h` | +45: `E_TransportPresentation`, `E_LineDirection`, `E_LineEnd`, `E_RideEndReason`, `E_PacketEndReason` |
| `01Structs/S_ItemTransportFramework.h` | +149: `FS_TransportPacket`, `FS_TransportRide`, `FS_TransportLinkState`, `FS_TransportResult`, the two message payloads, `FD_TransportLineChanged` |
| `02Tags/T_ItemTransportFramework.h` | +23: `Transport.PacketSent/PacketArrived/RideStarted/RideEnded`, `Transport.State.Idle/InTransit/Riding`, `Transport.FailReason.DestinationFull/CapReached/WrongWay` |
| `DA_TransportLinkDefinition.h` | +55: the line-type data asset (`TransportLink` primary asset type) |
| `TransportLinkActor.h` | +72: `ATransportLinkActor` (`ABuildingLineActor` + `IBPI_Interactable`) |
| `TransportSubsystem.h` | +207: `UTransportSubsystem` with every header addition (TR5.1, TR7.1, TR8.1, TR9.2, TR9.5, TR10.1) |

### Private — `Source/TheAwaken/Private/ItemTransportFramework/`

| File | Lines | What it is |
| --- | --- | --- |
| `TransportLog.cpp`, `UTransportSettings.cpp` | 3, 5 | TR0 |
| `02Tags/T_ItemTransportFramework.cpp` (was empty) | 12 | Native tag definitions |
| `DA_TransportLinkDefinition.cpp` | 27 | `IsDataValid` |
| `TransportMath.cpp` | 101 | TR3.2 |
| `TransportSubsystem.cpp` (was empty) | 567 | Lifecycle, definitions, `validateDefinitions`, shapes, queries, the clock and timer, uses on end pieces, actor mirror, checks, helpers, `ensureRideListeners`, B01 delegate binding |
| `TransportSubsystemPackets.cpp` | 275 | Send from storage, `beginPacket`, `deliverPacket`, send carried (TR7, TR8) |
| `TransportSubsystemRides.cpp` | 280 | Ride checks, the rope press, start and end of a ride, release, player left, save position, the watches (TR9.3) |
| `TransportSubsystemLines.cpp` | 119 | `discardRuntime`, `onLinesCleared`, `onLineRemoved`, `destroyLinesTouchingBox` (TR10.3) |
| `TransportLinkActor.cpp` (was empty) | 318 | Replication, drawing, the rider on host and owner, OnReps, local messages, the interactable (TR6.2 + TR9.6) |
| `DefaultRideMovement.cpp` | 70 | TR9.1 |
| `TransportRiderComponent.cpp` | 75 | TR9.4 |
| `Stubs/TransportStubs.h/.cpp` | 24 / 16 | `UStubRideMovement` (test only) |
| `DevTools/TransportDevCommands.cpp` | 245 | `Awaken.Transport.List/Connect/Fill/Send/Ride/SendCarried/Jump/Finish/Regrow/Validate` |
| `DevTools/TransportDebugView.h/.cpp` | 15 / 47 | The line part of `Awaken.Debug.Carry` (TD23) |
| `Tests/TransportMathTests.cpp` | 67 | 4 tier-1 tests |
| `Tests/TransportTestWorld.h/.cpp` | 36 / 100 | The tier-2 helper on B01's `FBuildingTestWorld` |
| `Tests/TransportSpec.cpp` | 377 | 12 tier-2 tests (`Awaken.Transport.*`) |

---

## 3. Files changed outside Transport

| File | Owner | Change |
| --- | --- | --- |
| `Public/BuildingFramework/00Enums/E_BuildingFramework.h` | B01 (Yasir) | +`E_LineRemovalCause` (EndRemoved, TreeRegrowth, Removed) (TR4.1) |
| `Public/BuildingFramework/BuildingSubsystem.h` | B01 | +`FD_BuildingLineRemoved`, `FD_BuildingLinesCleared` delegates; public `removeLine`, `findLineActor`, `onLineRemoved`, `onLinesCleared` (TR4.2) |
| `Private/BuildingFramework/BuildingSubsystemLines.cpp` | B01 | +`removeLine` (broadcasts before the record goes), +`findLineActor`; `removeLinesAttachedTo` now calls `removeLine(…, EndRemoved)` (TR4.3) |
| `Private/BuildingFramework/BuildingSubsystemSave.cpp` | B01 | `clearAll()` first broadcasts `onLinesCleared` (TR4.4) |
| `Public/GameFrameworkClassTable/AwakenCharacter.h` / `.cpp` | B19 (Mohamed) | `transportRider` (`UTransportRiderComponent`) on the Character (TR11.1) |
| `Private/ItemInventoryFramework/Stubs/AInventoryTestCharacter.h` / `.cpp` | R01 test stub | `transportRiderComponent` (TR11.2) |
| `Private/GameFrameworkClassTable/AwakenGameMode.cpp` | B19 / B20 | `handlePlayerLeft` in `runLeaveCleanups` (after the dialogue block) and `runStandInCleanups` (TR11.3) |
| `Private/GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.cpp` | B06 (Mohamed) | A rider is saved at the end the ride heads to (`getSavePositionFor`) (TR11.4) |
| `Private/CarryEncumbranceFramework/DevTools/CarryDebugView.cpp` | B07 | Calls `TransportDebugView::appendCarryView` per world (TR11.6) |
| `Config/DefaultGame.ini` | shared | `+PrimaryAssetTypesToScan` `TransportLink` → `/Game/Awaken/Transport` (TR2.2) |

Patches to Mohamed's frameworks (B19, B06) are applied directly (no approval needed). They are checked by the build and by the GameFlow 5/5 and Save 8/8 groups.

`TheAwaken.Build.cs`, `TheAwaken.uproject` and `DefaultGameplayTags.ini` are not changed. Every needed module was already a dependency, and the tags are native.

---

## 4. Deviations from the guide

1. **No code fixes were needed.** The guide's code compiled clean as written. The only adjustment: TR5.3's TEMPORARY `deliverPacket` / `endRide` bodies were never written, because all sections went in before the first compile, so there was nothing to delete.
2. **TR11.5:** `Interaction.Rope` was already in `DA_InteractionSettings.allowedWhileCarrying` (from an earlier B11/B18 setup), so the asset was not changed.
3. **TR2.3 blueprints:** `DA_Piece_Slider` and `DA_Piece_AdvancedSlider` were created by duplicating `DA_Piece_Rope` (TwoPoint, `maxLineDistance` 6000, `manuallyBuildable` off). The B01 **blueprints** that would place a slider with or without storage ends (`isLine`, end-slot container pieces) were **not** created. The sliders can be placed with `Awaken.Transport.Connect` today.
4. **TR13.6 test map:** not added to. The walls and stacked foundations for the live acceptance are runtime pieces, and placing them needs a player aiming in a live session.
5. Content was made headlessly (`UnrealEditor-Cmd -run=pythonscript`), as in B01/B02.

---

## 5. Content

| Asset | Path | Values |
| --- | --- | --- |
| `DA_Transport_Rope` | `/Game/Awaken/Transport` | `Rope`, Rope, speed 500, capacity 1, maxDistance 3000, one way by height, 4 packets |
| `DA_Transport_Slider` | `/Game/Awaken/Transport` | `Slider`, Slider, 800, 20, 6000, off, 4 |
| `DA_Transport_AdvancedSlider` | `/Game/Awaken/Transport` | `AdvancedSlider`, Slider, 800, 20, 6000, **both ways**, 4 |
| `DA_Piece_Slider` (new) | `/Game/Awaken/Building/Pieces` | Copy of `DA_Piece_Rope`; pieceId `Slider`, maxLineDistance 6000, not manually buildable |
| `DA_Piece_AdvancedSlider` (new) | `/Game/Awaken/Building/Pieces` | Same; pieceId `AdvancedSlider` |
| `DA_Piece_Rope` (changed) | `/Game/Awaken/Building/Pieces` | `lineActorClass` = `TransportLinkActor` (also on the two new pieces) |

All numbers are the guide's PROPOSED test values, except the two distances (confirmed starting values).

---

## 6. Tests and acceptance

### Automation (each group in its own editor process, logged foreign errors suppressed)

| Group | Result |
| --- | --- |
| Awaken.Transport | **16 / 16** — Math: Direction, Destination, Travel, Geometry; spec: Data and defaults, Direction, Storage send ×3, Direction lock, Carried send ×2, Ride ×2, Line removed ×2 |
| Awaken.Building | 18 / 18 (B01 patch) |
| Awaken.Inventory | 36 / 36 |
| Awaken.Equipment | 12 / 12 |
| Awaken.Carry | 10 / 10 |
| Awaken.Crafting | 13 / 13 |
| Awaken.Checkpoint | 16 / 16 |
| Awaken.GameFlow | 5 / 5 (B06 patch) |
| Awaken.Save | 8 / 8 |
| Awaken.Interaction | 9 / 9 |
| Awaken.Combat | 4 / 4 |

### TR13.7 offline acceptance (standalone `-game`, `TestMap_Building`)

| Step | State |
| --- | --- |
| 1 `Awaken.Transport.Validate` | **Done:** `0 error(s)`; log shows `Transport framework started (3 line type(s))` |
| 2–8 (connect, carried send, ride, slider send, hit mid-ride, busy end / regrow, save while riding) | **Open.** They need placed walls (`Awaken.Build.Place` aims from the player view) and a player at the mouse, so they cannot be driven from `-ExecCmds` |

### TR13.8 two-player check
Not done (listen server + client, late joiner, disconnect).

---

## 7. Build log

- Editor Development (`-NoUBA -MaxParallelActions=2 -DisableAdaptiveUnity`): **Result: Succeeded**, 0 warnings. All 20 new Transport .cpp files are in the unity files.
- Whole-module unity stress build (`-StressTestUnity -DisableAdaptiveUnity`): clean (**Result: Succeeded**, whole module as one translation unit)

---

## 8. Open / handoffs

- **Designer questions:** guide Appendix C 1–10 (TD3 server clock, TD5 mixed packets, TD6 caps count packets, TD7 fit-now rule, TD9 landing inset, TD13 end zone and min travel, TD10 `InUse` as busy reason, TD16 lethal = HealthZero, Incapacitated = HealthZero).
- **R07:** a RopeRide `IBPI_RideMovement` replaces `UDefaultRideMovement`; move `ropeRideLookLimit` to R07 data.
- **R03 / R07:** fall damage on landing after a ride that ends falling.
- **R04 / B17:** bind jump to `requestReleaseRide` while `Transport.State.Riding` is set; block sprint, dodge and attacks while riding.
- **B17:** a Send button on a line end's storage screen (`requestSendFromStorage`), the three refusal lines, a one-way marker.
- **B08:** call `destroyLinesTouchingBox(treeBounds)` on regrowth.
- **R09 / R15:** sounds and effects from the `Transport.*` messages and `Cosmetic.Event.Building.PacketSent`.
- **R10:** String Table keys `Interaction.Rope.Ride/Send`, `Transport.Line.Rope/Slider`; `DT_ReasonText` rows for the three `Transport.FailReason.*` tags.
- **B04:** replace the TEMPORARY host eye in `checkPlayerNear` / `computeBoardingFraction`.
- **B01 content:** slider blueprints (storage and no-storage versions).
- **Acceptance:** TR13.7 steps 2–8 and TR13.8.

## 9. Imported FAB assets

None. Packets use the engine cube (`packetMesh` empty).
