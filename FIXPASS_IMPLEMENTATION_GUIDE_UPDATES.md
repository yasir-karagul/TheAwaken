# Fix pass: what was changed in the implementation guides

Date: 2026-12-11. Branch `yasir`, not committed.

**How the guides were updated.** Each guide that covers a framework changed by this fix pass got one new section, **"Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps"**, placed before the guide's first section. It is a table: where (class or file), what is different now, and which decision or finding it comes from. The step text below it was not rewritten: where a step shows older code, the section says the code in `Source/TheAwaken` is the reference. Nothing else in the guides was changed.

Why this way: the guides are long (108,000 lines in total) and many steps quote whole files. Rewriting the quoted code would have changed thousands of lines and could have broken your renamed guides. One marked section per guide shows every change in one place and is easy to review or move.

Guides **not** changed, because their framework code did not change: Ability and Action (R04), Area Trigger (B15), Camera (B04), Cinematic (R17), DevTools (B22), Dialogue (R11), Equipment (R05), Interaction Extension (B11), Localization (R10), Progression (R06), Survival Tick (B03), VFX (R15), Weather (B14), and `ItemInventory(TestCodes)_R01` (test code only; the main R01 guide was updated).

Also not changed: `IMPLEMENTATION_STATUS.md` and the per-guide reports in `Implementation Guide/Reports/` (left for after your review of this pass).

## AINPC_B12_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 9 rows:

- `UAISimulationSubsystem` (.h/.cpp) (SIM-AI-001): Message listeners capture a weak `this`; unregistering goes through a cached router (`listenerRouter`).
- `UAIMemoryComponent::shutDownForDeath`, `BaseAICharacter::handleDeath` (SIM-AI-003): A dead AI turns off perception and its memory timers; `ensureTimer` and `evaluateTarget` return early when the owner is dead.
- `BaseAICharacter::BeginPlay` (SIM-AI-002): On authority, an AI that is not waiting for the spawner and has no valid `npcId` gets a new one, with a Warning.
- `FS_TierSettings`, `UAINPCSettings` (D6, FIX-3, FIX-10): New tier columns: `actorTickInterval`, `movementTickEnabled`, `movementTickInterval`, `poseTickEnabled`, `poseTickInterval`, `skipPoseWhenNotRendered`, `footstepsEnabled`.
- `UAISimulationSubsystem::registerAI`, `applyTier` (D6): The tier is picked and applied at registration.
- `BaseAICharacter` constructor (OPT-ANI-001): Body mesh `OnlyTickMontagesWhenNotRendered` and update rate optimisations.
- `AIStateTreeTasks` ReachTarget (FIX-8): The path query runs at most every `pathRequeryIntervalSeconds` (0.5 s) or when the target moved more than `pathRequeryDistanceCm` (200).
- `isBaseTarget`, `baseTargetCacheSeconds` (FIX-8): Uses `UBuildingSubsystem::hasPlayerBasePieceWithin` and a per-post cache (1 s).
- Piece messages (`queuePieceChange`, `flushPieceChanges`) (FIX-8): Building piece messages are queued and handled next tick: one replan per AI per frame and one boss `onStructureRemoved` per frame, instead of one per piece.

## Audio_R09_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 2 rows:

- `AudioSubsystemFootsteps.cpp` (FIX-21, D6): A footstep is skipped when the AI tier has footsteps off, or when it is farther than `DA_AudioTuning::footstepMaxDistanceCm` (new, 3000) from the local camera.
- `AudioSubsystem::startSound` (FIX-20 (OPT-AUD-001)): The "no sound spawned" refusal logs at Verbose (it is common for distant sounds).

## Building_B01_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 12 rows:

- `UBuildingSubsystem` collapse (`tickIntegrity`, `takeDownRecord`, `finishTakedown`, `drainTakedowns`) (D7, FIX-12): Records of a fallen batch are removed at once; the views (actor removal, contents, damage, messages, logs) are taken down `takedownsPerFrame` (16) per frame.
- Build requests during a collapse (D7 rule 8): `requestPlacePiece`, demolish and `requestPlaceBlueprint` are refused with `InUse` while `isCollapseInProgress()`.
- Debris (D7 rules 3, 6): `ABuildingDebrisActor` no longer replicates.
- `UDA_BuildingPieceDefinition` (D7, FIX-23): New fields: `collapseOutcome` (`Break` / `Recover`), `collapseRecoverPercent`, `affectsNavigation` (default true), `lightCastsShadows` (default false).
- `E_CollapseOutcome` (D7): New enum in `E_BuildingFramework.h`.
- Integrity score (`BuildingPieceActor`, `UBuildingSubsystem`, `BPC_BuildComponent`) (D8, FIX-13): `currentIntegrityScore` is no longer replicated; only `integrityState` is.
- `FBuildingSupportGraph::predictFallingIfRemoved` (OPT-BLD-002): Copies only the connected part of the graph, unless a recompute is running.
- `movePiece` (OPT-BLD-005): Rebuilds the view with `spawnViewFor` instead of `SetActorTransform`.
- `UBuildingSettings` (D3, D7): New: `pieceCullDistanceCm` (20000), `takedownsPerFrame` (16), `debrisMaxDistanceCm` (10000).
- Wake and sleep (`BlueprintSiteActor`, `BuildingLineActor`, `BuildingPieceActor`) (FIX-5, D3): Writes to replicated values go through `AwakenNet::wakeForWrite`; sites and lines go dormant after BeginPlay; pieces set their cull distance.
- `BuildingLightPieceActor::applyLightLook`, `BuildingPieceActor::BeginPlay` (FIX-23): Shadows come from `lightCastsShadows`; the mesh nav effect comes from `affectsNavigation`.
- `hasPlayerBasePieceWithin` (FIX-8): New query used by the AI base-target check.
- `UBuildingSettings::pieceNetUpdateFrequency` (FIX-22 follow-up, added later): pieces are checked once a second; `wakeForChange` forces the update so changes still go at once.

## CarryEncumbrance_B07_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 2 rows:

- `UCarryComponent.cpp` (SIM-CARRY-001): Uses a local `findMessageRouter()` (world valid, not tearing down, game world) instead of `HasInstance` / `Get`.
- `AThrownItemActor` constructor (D9, FIX-18): Net update rate 20 Hz, minimum 10 Hz (was the 100 Hz default).

## CharacterAnimation_R07_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 5 rows:

- `UCharacterAnimationSettings` (FIX-11): Caches `climbKindByTag` and `weaponSetByType` (cleared in `resetForTest`).
- `AwakenAnimInstance` (FIX-11): Caches the carry component and the look-target source; refreshes the climb set only when the climb kind changes.
- `AwakenMovementComponent::onLanded` (FIX-15): Fall damage is applied on the next tick (weak lambda), not inside the landing callback.
- `DA_MovementTuning`, `AwakenCharacter::startRagdoll` (FIX-15): New `ragdollSleepAfterSeconds` (5).
- `ClimbPointActor`, `ClimbablePieceActor` (FIX-5): Wake before writes; climb points go dormant after BeginPlay.

## CheckpointRespawn_B02_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 4 rows:

- `DeathBagActor` (D2, FIX-4): Has a `UAwakenNetRestComponent`: it sleeps at rest (new BeginPlay) and `wakeAndMove` wakes it when resettled.
- `UDA_CheckpointRules` (D2, D3): New: `bagRestMode`, `bagLowRateHz`, `bagCullDistanceCm` (0 = engine default).
- `resetForNewCharacter` (K5): Called by Game Flow before a new character spawns.
- `CheckpointSpec.cpp` (SIM-CHK-001): Expects the "is Friendly inside dungeon" error once.

## Combat_R03_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 7 rows:

- `AAwakenProjectile` (D9, FIX-18): Never replicates.
- Arrow range (D9 rules 3, 5): `arrowLongestRange` is removed.
- Break chance and broken arrow (D9 rules 6, 7): `arrowBreakChance` default 0.10.
- `UCombatVisualSubsystem` (new) (D9): World subsystem that listens to `Cosmetic.Received` and draws the arrow copies and broken arrows.
- `CombatLibrary` damage-type lookup (SIM-COMBAT-001, OPT-CMB-003): Tag-keyed row cache, rebuilt when the table changes (editor `OnDataTableChanged`).
- `CombatFrameworkTests.cpp` (SIM-COMBAT-002): The table test fails (AddError) when `DT_DamageTypes` is missing.
- `CombatSelfTestSpec.cpp` (SIM-COMBAT-002, added later): the damage-order self-test runs as `Awaken.Combat.SelfTest.DamageOrder`.
- `CombatComponentDamage.cpp` (FIX-20): Per-hit and dodge logs at Verbose.

## CosmeticEventsEnvironment_B21_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 3 rows:

- `FS_CosmeticEvent` (D7, D9): Three optional fields: `detailId` (FName), `detailVector` (FVector_NetQuantize10), `detailYaw`.
- Tags (D9): New `Cosmetic.Event.Combat.ArrowLaunched` and `Cosmetic.Event.Combat.ArrowBroken`, both in `getCosmeticEventTags`.
- `EnvironmentManagerEffects.cpp` (OPT-UI-003): "Quality preset applied" logs at Verbose (it ran per slider step).
- `Tests/CosmeticEnvironmentTests.cpp` (SIM-ENV-001, added later): NightMinimum clears a new colour curve's default keys first; it passes now.

## Crafting_R02_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 2 rows:

- `UCraftingComponent.cpp` (K30): Local `findMessageRouter()` instead of `HasInstance` / `Get`.
- `UCraftingStationComponent` `tryLock` / `release` (FIX-5): Wake before the write, sleep after.

## GameFlowSaveSlot_B06_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 6 rows:

- `runPlayerRestore` (K5): A new character (source None or FileRefused) calls `UCheckpointSubsystem::resetForNewCharacter` before the spawn, then `UBFL_InventoryBag::startNewCharacter` and `UEquipmentComponent::resetForNewCharacter` after the P5 loop.
- `canReturnToMainMenu` (SIM-FLOW-001): Refuses with `LevelNotConfigured` when `mainMenuLevel` is not set.
- Loading cover wiring (`GameFlowSubsystem`) (SIM-LOAD-001, SIM-LOAD-002): New: `getLoading`, loading listeners (registered in Initialize), `onLoadingFinished`, `onLoadingFailed`, `onLoadingRetryRequested` (retries `continueGame(retrySlotName)`, a join returns to the menu), `onLoadingReturnToMenuRequested`.
- `GameFlowRestoreOrder.cpp` (SIM-SAVE-004, K9): Row 12 relabelled; world row 12b `DialogueSeen`; P5b key `Vitals.Character`; player row P5e `Cinematic`.
- `GameFlowDevCommands` CheckParticipants (SIM-SAVE-004): Compares `USaveSubsystem::getRegisteredKeys` with the restore order in both directions (MISSING / NOT RESTORED).
- Config (SIM-FLOW-002): `mainMenuLevel` = MainMenu, `gameLevel` = GameLevel (`DefaultGame.ini`); the maps are created in the editor.

## GameFrameworkClassTable_B19_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 9 rows:

- `AwakenNetWake.h` (new) (FIX-5): `AwakenNet::wakeForWrite(actor or component, sendNow)` and `goDormantSoon(actor, cullCm, delay)`.
- `UAwakenNetRestComponent` (new) (D2, FIX-4): `E_NetRestMode {Sleep, LowRate}`; `configure`, `notifyRested`, `notifyMoving`, physics sleep and wake bindings.
- `UAwakenNetSettings` (new) (D5, D3, FIX-16): `playerStateNetRate` (30), `playerStateMinNetRate` (2), `playerCharacterCullDistanceCm` (0 = engine default).
- `AwakenPlayerState` (D5, K9): Net rate from `UAwakenNetSettings` instead of 100 Hz.
- `AwakenCharacter` (OPT-ANI-001, D3, FIX-15): Body mesh `OnlyTickMontagesWhenNotRendered` and update rate optimisations; outfit `OnlyTickPoseWhenRendered`; the local body ticks always (set in `NotifyControllerChanged`); cull distance from settings when above 0; ragdoll sleep.
- `UCutTreesCarrierComponent` (FIX-17 (OPT-CLS-003)): The cut-tree list is a fast array (`FS_CutTreeList`); only changed trees are sent.
- `AwakenGameMode` handshake dev door (SIM-HAND-001): `Awaken.Handshake.DevAdmitAll` defaults to 0; the dev identity is `dev-<peerId>` (stable for rejoin); logs use `LogAwakenHandshake` / `LogAwakenGameFlow`.
- `AwakenPlayerController` (SIM-GFC-001): `debugRespawn` / `serverDebugRespawn` removed.
- `AwakenServerProbeSubsystem` (K69): Deleted.

## HarvestCorpse_B08_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 3 rows:

- `HarvestableCorpseActor` (D2, FIX-4): Has a `UAwakenNetRestComponent`.
- `UHarvestSettings` (D2, D3): New: `corpseRestMode`, `corpseLowRateHz`, `corpseCullDistanceCm` (6500).
- Cut trees (FIX-17): The carrier is now a fast array (see B19); `pushCutTrees` is unchanged.

## InteractionCore_B18_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `UInteractionLockComponent` acquire / release (FIX-5): Wake before the write.

## ItemInventory_R01_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 5 rows:

- `ALooseItemActor` (D2, D3, FIX-4): Has a `UAwakenNetRestComponent` (sleeps at rest, about 10 Hz while moving); wakes in `setEntry` and `reduceQuantity`; cull distance from the definition or the class default.
- `UInventorySettings` (D2, D3): `defaultLooseLifetimeSeconds` = 0 (no lifetime).
- `UDA_ItemDefinition` (D3): New `looseCullDistanceCm` (0 = class default).
- `ULooseItemSpawner` (OPT-INV-002): Spawns at the same point in the same frame are spread on a golden-angle spiral.
- `UBFL_InventoryBag::startNewCharacter` (K5): Called by Game Flow for a new character.

## ItemTransport_B09_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `TransportLinkActor` (FIX-5, FIX-7): `setTransitState` wakes before the write.

## LoadingScreen_B16_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 5 rows:

- Gate `Loading.Gate.ShadersReady` (new) (D10, FIX-6): Added to MenuToWorld, ReloadSave, JoinSession and StartAgain.
- `UAwakenPreloadSubsystem` (new) (FIX-7): Game instance subsystem.
- `findLayerHost` (OPT-LDS-002): The found host is cached (weak) instead of walking every object each time.
- Build.cs (FIX-6): Needs `RHI` and `RenderCore` (PSO counters).
- Game Flow wiring (SIM-LOAD-001/002): Game Flow now drives the cover (see B06); a failed cover offers Retry and Return to menu that work.

## NPC_R16_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `ANPC_Base::canInteract` (OPT-NPC-001): The "Busy (held by a scene)" refusal logs at Verbose (it ran at the focus rate).

## Processing_B10_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `ProcessingComponent::setJobView` (FIX-5): Wake before the write.

## Save_R13_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 6 rows:

- `USaveSubsystem` recovery (SIM-SAVE-003): New `slotNeedsRecovery`, `writeStarted`.
- `isUsableSlotName` (SIM-SAVE-002): One check, `FSaveSlotStore::isUsableSlotName`.
- `SaveSmokeTest` (SIM-SAVE-001): The command exists only outside shipping.
- `FSaveSlotStore::finalizeFiles` (new), `FS_SaveWriteJob::FS_OutFile` (FIX-14 (part)): `addFileToJob` only serializes; bytes, CRC and manifest sizes are built on the worker at the start of `executeWriteJob`.
- `getRegisteredKeys(scope, owner)` (new) (SIM-SAVE-004): Used by the Game Flow participant check.
- `SavePoint` (FIX-5): New BeginPlay that goes dormant.

## SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `USessionSubsystem::abandonGuestJoin` (SIM-LOAD-002): Fails the JoinSession cover (`T_Session_EndReason_ConnectionLost`) when it is up and not already failed.

## SessionHandshake_B05_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- Dev door (in `AwakenGameMode`, B19) (SIM-HAND-001): `Awaken.Handshake.DevAdmitAll` defaults to 0 and the dev guest id is stable (`dev-<peerId>`).

## Spawn_R14_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `USpawnSubsystem` (.h/.cpp) (SIM-SPAWN-001): Listeners capture a weak `this`; unregistering goes through a cached router.

## Stats_R08_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 4 rows:

- `AS_CoreVitals` replication (D4): `currentHP`, `maxHP`, `currentStamina`, `maxStamina` are `COND_OwnerOnly` (also for NPCs).
- `AS_CoreVitals` HP change (SIM-CAM-001, FIX-19): `reevaluate` (low-health tag) runs before `raiseHPChanged`; the regen component is cached.
- `UVitalsRegenComponent` (FIX-19 (OPT-STA-002)): The survival meter component is found once and cached (`findSurvival`).
- `UVitalsSaveParticipant` (new) (K9): Save key `Vitals.Character`.

## Time_R12_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- `UTimeGameClockSeam` (new), `UTimeSubsystem` (SIM-INV-001): The time subsystem registers itself as `IBPI_GameClock` in `OnWorldBeginPlay` and unregisters in `Deinitialize`, so there is one game clock (spoil times use it).

## UIHUDSettings_B17_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 2 rows:

- `UITests.cpp` (SIM-UI-002): The test local player is `NewObject<ULocalPlayer>(GEngine)`, with the manager inside it.
- Config (Common UI setup): The viewport uses `CommonGameViewportClient`; `GameUserSettingsClassName` = `AwakenGameUserSettings` (`DefaultEngine.ini`).

## Difficulty_B13_StepByStepImplementationGuide_TheAwaken.md

Added the fix-pass section with 1 row:

- Config only (SIM-DIFF-001): The asset manager scans `DifficultyProfile` assets in `/Game/Awaken/Difficulty` (`DefaultGame.ini`).

## Added after the merges (K34)

- `SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md` (added later, K34 gap): one row. A bleed-out whose hold ends without a return is kept as a pending death in the Session save record and applied on the next return; `detachHeldBag` stays false on purpose.

- `CheckpointRespawn_B02_StepByStepImplementationGuide_TheAwaken.md`: one row (CP9.6 away-death resolver; B20's `USessionHeldLifeBook` is now the registered resolver; tests `Awaken.Checkpoint.Away (K34)`).
- `SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md`: one row (`runLeave` captures the life state; `USessionHeldLifeBook`; `applyHeldLifeState` after the player restore).

## Added after the merges (K11, K7)

- `SessionHandshake_B05_StepByStepImplementationGuide_TheAwaken.md`: one row in the fix-pass table (K11), and a "K11 done" block under "Step 11. The Steam and Epic providers" (identity, guest token, host checks, new files and settings, build flags, the setup to ship, what is still open).
- `SessionLobby_B20_StepByStepImplementationGuide_TheAwaken.md`: one row in the fix-pass table (K7); a "Built (K7)" block at the end of Step 18.1; conflict 6 marked settled in section 3 and in the open questions (every file of the copy is restamped, Doc R13 3.10).
- The section files the sessions left (`*_GuideSection.md`) were pasted in and deleted.

## Added on 2026-12-12 (FIX-9, D9 pooling, D3)

- `CharacterAnimation_R07_...`: 2 rows (movement, anim instance and visuals on the fan-out router).
- `GameFrameworkClassTable_B19_...`: 3 rows (`UMessageFanOutSubsystem`, character listeners, player cull distance 300 m).
- `InteractionCore_B18_...`: 1 row (scene listeners).
- `CosmeticEventsEnvironment_B21_...`: 1 row (instigator cache).
- `Combat_R03_...`: 1 row (`UProjectilePoolSubsystem`, pooled projectiles).
- `ItemInventory_R01_...`: 1 row (override minimum data check).
- `CheckpointRespawn_B02_...`: 1 row (bag cull distance 80 m).

## Added on 2026-12-12 (OPT-TIM-003, K16, K23, K18, K25/K49, K62, SIM-TEST-003)

- `Stats_R08_...`: 1 row (real armor sink, tests).
- `Combat_R03_...`: 1 row (real throw-impact sink).
- `CarryEncumbrance_B07_...`: 2 rows (carried items saved as loose items; real throw sink in Combat). This replaces C9.4's "a save does not contain what is carried".
- `Crafting_R02_...`: 1 row (station range check).
- `InteractionCore_B18_...`: 1 row (`trackLock`, `onLostOutOfRange`).
- `Time_R12_...`: 1 row (calendar first-sync flag).
- `GameFlowSaveSlot_B06_...`: 1 row (restore step 11b).
- `Save_R13_...`: 1 row (new key `Carry`).
- `Difficulty_B13_...`: 1 row (first tests).
- `ItemInventory_R01_...`: 1 row (fixture stubs).
- `SessionLobby_B20_...`: 1 row (helper rename).
- `DevToolsAndTesting_B22_...`, `Camera_B04_...`, `Equipment_R05_...`: a new "Fix pass 2026-12" section each (5, 1 and 1 rows).
