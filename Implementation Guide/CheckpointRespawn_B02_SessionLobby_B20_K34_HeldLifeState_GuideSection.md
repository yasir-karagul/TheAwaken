# B02 and B20 guides: K34 note (held life state and the away-death resolver)

Add one row to the **"Fix pass 2026-12"** table at the top of each guide below. Then delete this file.

## `TheAwaken_DocB02_StepByStep_Implementation_Guide.md` (Checkpoint and Respawn)

| Where | What is different now | From |
|---|---|---|
| CP9.6, `IBPI_AwayDeathResolver`, `UStubAwayDeathResolver` | The CP9.6 calls are made, by B20. `captureHeldLifeState` runs at every leave, `restoreHeldLifeState` or `resolveReturnedPlayer` at the return inside the hold. B20's `USessionHeldLifeBook` is the registered resolver, so the stub is only used where no `USessionSubsystem` exists. B02 code did not change. `detachHeldBag` still answers false, which is the contract's fallback: a pawn that bled out while away drops its bag on the return, from the restored inventory, at the stored death spot. Tests: `Awaken.Checkpoint.Away (K34)` (5 cases). | K34 |

## `SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md` (Session and Lobby)

| Where | What is different now | From |
|---|---|---|
| Step 13 `runLeave`, Step 10 return, new `USessionHeldLifeBook` | Before the leave's cleanups, B20 captures the life state (`UCheckpointSubsystem::captureHeldLifeState`). When Save stores the held character, the book keeps that life state for the same hold (`awayHoldSeconds`, real time). The book is B02's `IBPI_AwayDeathResolver`: the kept Downed pawn's outcome (bled out, or revived by a teammate) is stored next to it. After B06's player restore succeeds (P6), `AAwakenGameMode::beginPlayerRestore` calls `USessionSubsystem::applyHeldLifeState`: a stored outcome goes to `resolveReturnedPlayer` (bled out: the bag drops at the death spot and the respawn runs; revived: `DownedRevivePercent`), otherwise a non-Healthy state goes to `restoreHeldLifeState` (still Downed with the same absolute bleed-out end, still Restrained, the respawn under way). The entry is dropped when the hold ends (expiry, remove, ban, Start Again, a leave without a hold), but kept on a `RestoreFailed` leave, where Save keeps its held character too. The life state still replicates to everyone (`UPlayerLifeComponent`, unchanged). | K34 |

## Not covered

- **The hold runs out after the kept pawn bled out.** The outcome goes with the hold, and the player comes back later from their last Character file, so that bag loss does not happen. Closing this needs a real `detachHeldBag`: turn the held character's `Inventory.Character` snapshot into a world bag record (`UDeathBagSubsystem::createBag` / `setBagContents`) with the held bag's id, so Save's bag rule makes the returning player Bagless.
- **A real rejoin in co-op.** `Awaken.Handshake.DevAdmitAll` gives each PIE connection a new id, so the `Awaken.Coop.` harness cannot rejoin as the same player. The tests drive the book and B02 directly in the Checkpoint fixture.
