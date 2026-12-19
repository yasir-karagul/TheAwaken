# Doc R04 Ability & Action Framework: Implementation Guide

Oct 21, 2026 · Framework v4 · Target engine: Unreal Engine 5.8

**Companion file:** `TheAwaken_DocR08_StatsFramework_ImplementationGuide.md` (the Stats guide, steps S1 to S10). This file holds the Ability & Action guide (steps A1 to A13). Both files go to the same agent and must be worked together: Doc R04 and Doc R08 each list the other as a hard dependency, so neither can be finished or tested alone. The Ability System Component (ASC) and `AS_CoreVitals` are the shared foundation. Step IDs starting with `A` are in the Ability & Action file; step IDs starting with `S` are in the Stats file.

**AMENDMENT NOTICE (Oct 19, 2026):** this guide was revised after a review against the Framework v2 specs. The file name does not change (Doc00 7.4). Changes: Block is refused while carrying (Doc B07 3.6); mid-action cancels are defined; the binding of a definition to its ability, the cost and the cooldown is explained (A4, A7); the stamina cost calculation moved into this framework; Sprint's drain is stated as server-driven; Sprint and Crouch have no cue (Doc R07 4.2); timed-effect saving follows Doc R13 3.3, and `clearTimedEffects` and `advanceTo` were added; the weapon-swap cancel is owned by Doc R01; a prerequisites section and gap rows 19 to 25 were added; tests 1, 4, 5 and 6 were reworded and test 7 added. Gaps 5, 6, 8 and 10 were then resolved as approved (Index R04-R08-IG5, IG6, IG8 and IG10, entries to be assigned): a Dodge dash, dialogue gating, Crouch refused while incapacitated, and B03 as the single owner of the illness record. A further decision, Index R04-R08-IG31, makes Dodge and Block enemy abilities in version one: the player's loadout leaves them out (A2, A5), enemy loadouts list them (A13), the player-side tests grant them with `Awaken.Action.Grant`, and test 8 and gap row 31 were added. The Dodge and Block rules in this guide are unchanged: they hold for any character that has the ability.

**PROJECT ALIGNMENT (Oct 21, 2026):** both guides were updated to match the code that now exists in the project (`TheAwaken_R04_R08_Code.zip`). Changes: the Ability & Action framework folder is `AbilityActionFramework`, not `AbilityFramework`, and its file names follow it; the project's `AwakenPlayerState`, `AwakenCharacter` and `AwakenPlayerController` in `GameFrameworkClassTable` are edited, not replaced; the prerequisites are the project's TEMPORARY placeholder files; there is no shared `Common` folder: `LogAwakenStats`, `getRoleName` and `getPlayerId` live in `UStatsLibrary`, and `LogAwakenAbility` lives in `UAbilityLibrary`; messages are broadcast with `UGameplayMessageSubsystem` directly; the base ability file is `GA_AwakenBase`; timed abilities end on the authority; `GetLifetimeReplicatedProps` uses the parameter name `OutLifetimeProps`, which the replication macros need. Parts that have no code yet are marked **Not written yet**.

**IMPLEMENTATION STATUS (Oct 25, 2026):** the code of both guides is in the project, builds in Unreal Engine 5.8 and ran on a listen server with one client. Joint checkpoints J1 and J2 passed (J2 from the console); J3 has not been run. The section "Implementation status" below lists every step, and the open work is in `TODO_Readme.md`.

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** This guide's status table is dated Oct 25. Since then:
> 1. **Rows corrected in the table below** (A3, A5, A11, S9, S10): the Progression listener is bound, B02 calls `clearTimedEffects()`, vitals are saved (`UVitalsSaveParticipant`, K9), and the HUD listens to the stats messages. Anything else in the table is still true as far as I could tell from the code: the Block, Weapon Charge and Reload checks, the debug views (`Awaken.Debug.Abilities`, `Awaken.Debug.Stats`), the `ActionRace` and `RegenCorner` scenarios and the automated tests 1 to 8 are **still not written** (no file in the code names them).
> 2. **Replication of the tag the abilities read.** UE 5.8 has no `AddReplicatedLooseGameplayTag` (error C2039). The frameworks that own a state tag use `AddLooseGameplayTag` with `AddMinimalReplicationGameplayTag`, or `SetLooseGameplayTagCount(tag, n, EGameplayTagReplicationState::TagOnly)` (Carry, Dialogue, Cinematic, Stats, Character Animation). Open item 3 below already says so.
> 3. **Not changed:** the abilities (Sprint, Crouch, Weapon Charge, Reload, Dodge, Block), the cost and cooldown effects, the gates, the loadouts, the cheat commands. The code has two `GE_` cost classes and `MMC_StaminaCost` as the guide says.
> 4. Not yet written into this guide (read the files): the preload entry (OPT-ABL-001).

## Implementation status (Oct 25, 2026)

This section is the same in both guide files. It records what is built and checked in the project. What is still open is in `TODO_Readme.md`.

**Legend.** **Done**: written and checked in a play session. **Written**: the C++ is in the project and builds, but no check has exercised it yet. **Editor pending**: needs assets or Blueprint settings. **Not written yet**: no code.

**Overall.** The code builds in Unreal Engine 5.8 and ran on a listen server with one client. J1 and J2 passed (J2 from the console). J3 has not been run. Two defects found during the checks were fixed (see "Fixed during testing").

### Ability & Action (steps A1 to A13)

| Step | Status | Notes |
| --- | --- | --- |
| A1 Module skeleton, tags, log categories | Done | The project builds with it |
| A2 Action data assets | Done | Six `DA_Action_*` assets (Sprint, Crouch, Weapon Charge, Reload, Dodge, Block) and two loadouts: the player's (Sprint, Crouch, Weapon Charge, Reload) and one with Dodge and Block, used as `devGrantLoadout` and later for enemies. The data check on an empty `actionTag` has not been confirmed |
| A3 ASC on the PlayerState and the NPC pawn | Done for the PlayerState | Steps 6 and 7 done (loadouts set on the PlayerState Blueprint, replication of activation-owned tags on). J1 passed. The NPC pawn part is still not written: `NPC_Base` exists now (Doc R16) but has no Ability System Component (checked in the code, Dec 18) |
| A4 Base ability class | Done | Failure callback logs `activation refused: <ability>, reason <tag>`; failure tags set (A4 step 5) |
| A5 Grant abilities and bind input by tag | Granting Done, input Editor pending | Granting from data and `Awaken.Action.Grant` work. The Enhanced Input Actions, `DA_ActionInputMap` and `inputMap` on the controller Blueprint are not created. `onUnlockGranted` **is bound** to `Progression.UnlockGranted` now, on `AAwakenPlayerState` (code, Dec 18; it re-grants the loadout, Doc R06) |
| A6 Gating table | Written | The Sprint exhaustion latch refusal was checked (`Ability.ActivateFail.TagsBlocked`). The other gates (dialogue, carrying, incapacitated, held item) have not been exercised |
| A7 Dodge | Done (console) | Cost refusal, cost taken and cooldown refusal checked. The dash movement and the invulnerability window against attack damage are not checked (the second needs Combat) |
| A8 Sprint | Done on the server's own player | Drain, exhaustion latch, refusal while latched and clearing above the restart threshold checked. With a real key press on a client: waits for A5 |
| A9 Crouch and Block | Crouch Done, Block Written | Crouch activates and its `Action.Crouch` tag reaches the client. Block has not been exercised |
| A10 Weapon Charge and Reload | Written | Not exercised. They call TEMPORARY Combat and Held Item placeholders |
| A11 Timed effects, tier debuffs, temporary modifiers | Written | Not exercised. `advanceTo` is still not bound to `Time.SkipAnnounced` (no file of this framework listens to it); `clearTimedEffects()` **is called now** by Doc B02 (`CheckpointSubsystemDeath`, `DownedComponent`) |
| A12 GameplayCues | Written | Not exercised |
| A13 NPCs reuse the same abilities | Not written yet | Blocked by `NPC_Base` (Doc B12) |
| Dev Tools and Testing | Cheat commands Done | `Awaken.Action.Grant`, `.Activate`, `.Cancel`, `.List` work. The debug view `Awaken.Debug.Abilities`, the `ActionRace` scenario and the automated tests 1 to 8 are Not written yet |

### Stats (steps S1 to S10)

| Step | Status | Notes |
| --- | --- | --- |
| S1 `AS_CoreVitals` | Done | `DA_CoreVitalsDefinition` created and set on the PlayerState Blueprint (steps 5 and 8). J1 passed |
| S2 One entry point for every health change | Written | The stamina path is exercised (cost, drain, `setStamina`). The `modifyHP` path has not been exercised; J3 needs a damage source |
| S3 Stamina: cost, drain, regeneration, maximum | Done | Regeneration start, stop and refill checked; drain through Sprint; cost through Dodge; `Awaken.Player.SetStamina` works |
| S4 Armor aggregate | Written | Not exercised. Equipment pushes it and is a TEMPORARY placeholder |
| S5 Healing, regeneration, low-health state | Written | Not exercised. The Doc B03 and B02 queries are TEMPORARY placeholders |
| S6 Contracts with the other frameworks | Placeholders in place | Combat, Survival Tick, Equipment and Items are TEMPORARY files |
| S7 NPC stats | Not written yet | Blocked by `NPC_Base` (Doc B12) |
| S8 Networking | Done for the J1 values | HP and stamina read the same on host and client; activation-owned tags replicate |
| S9 Save, sleep and respawn | Respawn Done, Save and sleep Not written yet | After `debugRespawn` the new pawn has no `Action.*` tag (J1). **Built since (Dec 18):** `UVitalsSaveParticipant` saves health, stamina and stats (restore row `P5b`, K9), and `regenerateToCap` is called by `SurvivalMeterComponent` and `VitalsRegenComponent` (sleep) |
| S10 Messages and tags | Written | Not exercised in this table's run. A listener exists now: `UHUDRootWidget` handles the HP, stamina and armor messages (Doc B17) |
| Dev Tools and Testing | Cheat commands Done | `Awaken.Stats.Dump` and `Awaken.Player.SetStamina` work. The debug view `Awaken.Debug.Stats`, the `RegenCorner` scenario and the automated tests 1 to 8 are Not written yet |

### Joint checkpoints

| Checkpoint | Status | Result |
| --- | --- | --- |
| J1 | Passed (Oct 25, 2026) | Listen server plus one client: `currentHP`, `maxHP`, `currentStamina` and `maxStamina` read 100 on both. `Action.Crouch` held on the client's player showed on the client. After `debugRespawn` no `Action.*` tag was left |
| J2 | Passed from the console (Oct 25, 2026) | Sprint drains, ends at 0, sets the latch, is refused while latched and works again above the threshold. Dodge is refused below its cost with `Ability.ActivateFail.Cost`, works with enough stamina, takes its cost and is refused during its cooldown with `Ability.ActivateFail.Cooldown`. Not covered: Sprint on a client with a real key press (A5) and a melee hit during a dodge (Combat) |
| J3 | Not run | Needs a damage source: Combat's real damage order (Doc R03 3.7) or a Dev Tools scenario |

### Fixed during testing

1. **Crash when an ability ends during world teardown.** `UGameplayMessageSubsystem::Get(...)` asserts when the game instance is already gone. `GA_AwakenBase::sendActionMessage`, `UAS_CoreVitals::raiseHPChanged` and `raiseStaminaChanged` now get the subsystem from the game instance and skip the broadcast when it is missing (A4 step 6, S10).
2. **Dodge cost check always passed.** `UMMC_StaminaCost` captured `staminaDrainMultiplier` from the target, which does not exist yet during the engine's cost check, so the cost read 0. It now captures from the source, which is the same ASC (A7 step 1).
3. **Settings page differs in 5.8.** The activation-failure settings are tag pickers, not name fields. Four tags were added and assigned (A4 step 5, A3 step 7).

### Notes for testing with the console commands

- The `Awaken.Action.*` and `Awaken.Player.SetStamina` commands run only on the host (the server window). `player=1` targets the second player; without `player=` the command targets the host's own player.
- For a client's player the host prints `activated` when it forwards the request. Read the `[Client] ability activated` or `activation refused` lines for the real result.
- A held ability (Sprint) cannot be held on a client's player from the console: the input is marked pressed on the host only, so on the client Sprint ends at once. Test Sprint on the host's own player, or with real input (A5).
- A grant from `Awaken.Action.Grant` lasts for one play session.

## Build order across both guides

| Shared seam | Built in | What the other framework relies on |
| --- | --- | --- |
| ASC on the PlayerState (players, Mixed) or pawn (NPCs, Minimal), decision D5 | A3 | Stats registers `AS_CoreVitals` on it (S1) |
| Stamina pool | S1, S2, S3 | Dodge and Sprint spend it through cost GameplayEffects (A7, A8) |
| Health and stamina changes | S2 | Combat, Survival Tick and GameplayEffects all enter through one path |
| Temporary modifiers and tier debuffs | A11 | They modify the base values Stats holds (S3) |
| Pawn death and replacement | A3 | Abilities end and tags clear; HP and stamina stay on the PlayerState (S9) |

Follow this order. Each joint checkpoint (J1 to J3) needs both frameworks, so do not skip it.

1. **A1**: module skeleton for both frameworks, tags and log categories.
2. **S1**: `AS_CoreVitals` attributes and replication.
3. **S10**: Stats messages, tags and structs. Build the definitions now; S2 and S3 raise the messages.
4. **A2**: action data assets.
5. **A3**: ASC on PlayerState and NPC pawn. **J1:** on a listen server plus one client, both machines read the same `currentHP` and `currentStamina` through the ASC.
6. **S2**: the single entry points `modifyHP` and `modifyStamina`.
7. **A4, A5**: base ability class, granting from data, input by tag.
8. **S3**: stamina regeneration, drain and regeneration multipliers.
9. **A6 to A8**: gating table, Dodge, Sprint. **J2:** Dodge and Sprint spend stamina, are refused when it is too low, and Sprint latches off at zero. Dodge is not in the player's loadout (IG31): grant it for this check with `Awaken.Action.Grant Action.Dodge`.
10. **A9, A10**: Crouch, Block, Weapon Charge, Reload.
11. **S4 to S6**: armor, health regeneration, low-health state, and the contracts with Combat, Survival Tick, Equipment and Items. **J3:** a hit passes dodge and block checks, reaches `modifyHP` once, and a lethal hit raises `OnHealthDepleted`. J3 needs the real Combat damage order (Doc R03 3.7, steps 1 to 9); with only a stub it checks the Stats half.
12. **A11, A12, A13 and S7 to S9**: timed effects, cues, NPC reuse, NPC stats, networking, save.
13. **Dev Tools and Testing** for each framework, then the two-player check.

## How this guide is written

- **Code style.** Every sample follows Doc02 section 20: camelCase variables and functions, no `b` prefix on booleans, `){` on one line, `}` alone, `}else{` joined, braces always. The specs write `ModifyHP` and `IsActionAllowed`; here they are `modifyHP` and `isActionAllowed`, as section 20.1 requires. Engine-defined names (`ActivateAbility`, `PostGameplayEffectExecute`, GAS accessor macros) keep their exact spelling under section 20.5.
- **PROPOSED names.** The specs do not name every tag, asset or field this work needs. Anything this guide names that a spec does not is marked PROPOSED, and the final section of this file lists the ones that belong to it, because Constitution 2.6 says a proposed default must also be logged in the Index.
- **Built and run.** The code in the project builds in Unreal Engine 5.8 and ran in the J1 and J2 checks (Oct 25, 2026), after the fixes listed under "Implementation status". Calls that those checks did not exercise were not individually verified against the 5.8 headers. The code in `TheAwaken_R04_R08_Code.zip` was first checked only for balanced braces and include paths.
- **Authority.** All state changes run on the authority (offline: local; co-op: host). Clients send intent only (Doc00 5.2).
- **Dodge and Block belong to enemies in version one (Index R04-R08-IG31).** The player's loadout leaves them out, so a player cannot use them, and no check is added. Every Dodge and Block rule below holds for any character that has the ability. Where a step or a test needs the player to dodge or block, grant the ability first with `Awaken.Action.Grant` (A5, Dev Tools). Giving the player either later is a loadout and input-map change, with no code change.
- **Index numbers.** Items marked `R04-R08-IG<n>` use the gap row number as their id, in the style of Doc R12's review items. The Index owner assigns the final A-numbers. All gap rows are approved except 12 and 16, which were withdrawn, and 32 to 34, which are new and not yet approved.

## Prerequisites from other frameworks

Neither guide builds the frameworks below, but steps call into them (Doc00 4.2: a hard dependency must exist). Before the step that needs one, check that it exists. If it does not, add a stub with the signature shown, so the code compiles and the step can be tested. Replace the stub when the owner is built.

**In this project** the stubs are not new classes. The project already has TEMPORARY placeholder files with these class names, so add the listed functions to those files and do not create a second class with the same name. Each row below says which file it is. A tag owned by another framework (`Carry.State.Active`, `Dialogue.State.Active`) is defined in that framework's own `T_` file for now, and the owner's guide keeps it when it overwrites the file.

| Needs | Owner | Used in | If it is not built yet |
| --- | --- | --- | --- |
| `UCombatComponent` with `onHealthDepleted(context)`, `isAttackAllowed()`, `beginWeaponCharge()`, `releaseWeaponCharge()` and `ApplyDamage` | Doc R03 | S2, S6, A6, A10 | `CombatFramework/CombatComponent.h` is a TEMPORARY placeholder (`UCombatComponent`, on the Character). Add the functions to it: `isAttackAllowed()` returns true, the others log and return. `onHealthDepleted` takes the effect context and the effect's asset tags (gap 33). Joint checkpoint J3 cannot pass in full until the real damage order of R03 3.7 exists |
| `isHungryOrThirsty()`, `hasBlood()`, `isIll()` | Doc B03 | S5 | `USurvivalMeterComponent` (`SurvivalTickFramework/SurvivalMeterComponent.h`, TEMPORARY, on the PlayerState): add the three queries, returning false |
| `canPlayerDie()`, `HealthFloor`, `EnemyHealthMultiplier` | Doc B13 | S2, S7 | `UDifficultySubsystem` (`DifficultyFramework/DifficultySubsystem.h`, TEMPORARY): three static functions, `canPlayerDie` (true), `getHealthFloor` (1.0) and `getEnemyHealthMultiplier` (1.0) |
| `E_PlayerLifeState` and the grant of `Player.State.Incapacitated` | Doc B02 | S5, A6 | The enum is in `CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h` (TEMPORARY: Healthy, Downed, Restrained, Arriving, Dead). The PlayerState holds a TEMPORARY `lifeState` with `getLifeState()` and `setLifeState()`. Add the tag by hand to test the gates |
| `DA_NPCProfile` with `Essential`, `CanDodge` and `CanBlock` (name PROPOSED; B12 names only `CanDodge`) | Doc B12 | S7, A13 | `AINPCFramework/DA_NPCProfile.h` is a TEMPORARY file with `maxHP`, `armor`, `usesStamina`, `essential`, `canDodge`, `canBlock`, `abilityLoadout` and `vitalsDefinition` |
| The project `PlayerState` and `Character` classes | Doc B19 | A3, S1 | They exist: `GameFrameworkClassTable/AwakenPlayerState` and `AwakenCharacter` (the Character already has `bindAbilitySystem()`), plus `AwakenPlayerController` for input (A5). Both guides edit them, so merge and do not add new classes |
| The Gameplay Abilities and Gameplay Message Router plugins | Doc02 1, 11 | all steps | Enable both. The module's Build.cs already lists `GameplayAbilities`, `GameplayTags`, `GameplayTasks`, `GameplayMessageRuntime` and `EnhancedInput`, so there is nothing to add |
| `GrantUnlock(Tag)` and the message `Progression.UnlockGranted` | Doc R06 | A5 | Skip unlock-gated loadout entries. The PlayerState's `onUnlockGranted(tag)` is the function R06 calls; it is not bound to the message yet |
| The held item component and `GetHeldItem`; a writer for the loaded state (`applyReload`, PROPOSED) | Doc R01 | A6, A10 | `UHeldItemComponent` (`ItemInventoryFramework/HeldItemComponent.h`, TEMPORARY, on the Character): `getHeldItem()` returns null and `applyReload` logs |
| `Time.SkipAnnounced` and `OnSuccessfulSleep` | Doc R12, B03 | A11, S9 | `T_Time_SkipAnnounced` exists in the Time framework. Nothing is bound to it yet (A11 step 5); `OnSuccessfulSleep` is not bound yet either (S9) |

## Ability & Action implementation guide

Build each Doc R04 action as a GameplayAbility on an ASC that lives on the PlayerState. Doc R04 owns which actions exist, their cost and cooldown, and the gating between them. It does not own damage (Doc R03), animation playback (Doc R07) or context-driven press-E animations (Doc B11). Actions covered: Dodge, Sprint, Weapon Charge, Crouch, Block and Reload. A firearm shot is not an ability; it is a request to Combat (Doc R03 3.4a). In version one Dodge and Block belong to enemies and not to the player (designer-approved, Index R04-R08-IG31): they are built and gated here, listed in enemy loadouts (A13) and left out of the player's loadout (A2). No check blocks the player. An ability that is not granted cannot be activated.

### A1. Module skeleton, tags and log category

1. The framework folder is `Public/AbilityActionFramework/` and `Private/AbilityActionFramework/`, with the layout of Doc02 20.3: `00Enums`, `01Structs`, `02Tags`, `03Interfaces`, `04Delegates`. One file per category, named with the category prefix and the framework name (`T_AbilityActionFramework`, `S_AbilityActionFramework`). The folders and empty files already exist in the project; fill them in.
2. Declare the tags in `02Tags/T_AbilityActionFramework.h` and define them in the `.cpp`. The tag string stays `Domain.Noun.Verb`; only the C++ variable gets the `T_` prefix. A tag owned by another framework (`Carry.State.Active`, Doc B07; `Dialogue.State.Active`, Doc R11) is not defined again here: include its owner's `T_` header. Those two owner files were empty, so each now holds just that one tag (`T_CarryEncumbranceFramework`, `T_DialogueFramework`); the owner's guide keeps it when it fills the file in. `Player.State.Incapacitated` is declared here until Doc B02 owns it.

```cpp
// T_AbilityActionFramework.h
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Dodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_WeaponCharge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Crouch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Block);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Reload);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Started);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Ended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_State);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_State_DodgeInvulnerable);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_State_SprintExhausted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Cooldown);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Action_Cooldown_Dodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Player_State_Incapacitated);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Effect_Saved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameplayCue_Action_Dodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameplayCue_Action_Block);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameplayCue_Action_WeaponCharge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameplayCue_Action_Reload);

// T_AbilityActionFramework.cpp
UE_DEFINE_GAMEPLAY_TAG(T_Action_Dodge, "Action.Dodge");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Sprint, "Action.Sprint");
UE_DEFINE_GAMEPLAY_TAG(T_Action_WeaponCharge, "Action.WeaponCharge");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Crouch, "Action.Crouch");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Block, "Action.Block");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Reload, "Action.Reload");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Started, "Action.Started");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Ended, "Action.Ended");
UE_DEFINE_GAMEPLAY_TAG(T_Action_State, "Action.State");
UE_DEFINE_GAMEPLAY_TAG(T_Action_State_DodgeInvulnerable, "Action.State.DodgeInvulnerable");
UE_DEFINE_GAMEPLAY_TAG(T_Action_State_SprintExhausted, "Action.State.SprintExhausted");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Cooldown, "Action.Cooldown");
UE_DEFINE_GAMEPLAY_TAG(T_Action_Cooldown_Dodge, "Action.Cooldown.Dodge");
UE_DEFINE_GAMEPLAY_TAG(T_Player_State_Incapacitated, "Player.State.Incapacitated");
UE_DEFINE_GAMEPLAY_TAG(T_Effect_Saved, "Effect.Saved");
UE_DEFINE_GAMEPLAY_TAG(T_GameplayCue_Action_Dodge, "GameplayCue.Action.Dodge");
UE_DEFINE_GAMEPLAY_TAG(T_GameplayCue_Action_Block, "GameplayCue.Action.Block");
UE_DEFINE_GAMEPLAY_TAG(T_GameplayCue_Action_WeaponCharge, "GameplayCue.Action.WeaponCharge");
UE_DEFINE_GAMEPLAY_TAG(T_GameplayCue_Action_Reload, "GameplayCue.Action.Reload");
```

3. Declare the log category `LogAwakenAbility` (the name Doc B22 assigns to R04) in `AbilityLibrary.h` with `DECLARE_LOG_CATEGORY_EXTERN`, and define it in `AbilityLibrary.cpp`, the way the Save framework declares `LogAwakenSave` in its subsystem header. There is no shared `Common` folder.
4. Add every new tag to the Tag Registry and log each PROPOSED name in the Index in the same pass (Doc02 2 keeps one registry of roots; Doc00 7.3 says open questions go to the Index in the same pass).
5. The Stats skeleton is needed now, because both frameworks share this module: `Public/StatsFramework/` and `Private/StatsFramework/` with the same five folders and an empty `T_StatsFramework.h` and `.cpp` (they already exist in the project). `LogAwakenStats` (the name Doc B22 assigns to R08) is declared in `StatsLibrary.h` and defined in `StatsLibrary.cpp`. The two helpers both frameworks use in their log lines, `UStatsLibrary::getRoleName` and `UStatsLibrary::getPlayerId`, live there too, because the Ability framework already depends on Stats. The Stats guide fills the rest in (S1, S10).

| Tag | Source | Status |
| --- | --- | --- |
| `Action.Dodge`, `Action.Sprint`, `Action.WeaponCharge`, `Action.Crouch` | R04 section 5 | Named in spec |
| `Action.Block`, `Action.Reload` | `GA_Block` and `GA_Reload` exist in R04 sections 3.1 and 6; the tag strings appear in no spec | PROPOSED, by the pattern of section 5 |
| `Action.Started`, `Action.Ended` (messages) | R04 section 5 | Named in spec; payload `actionTag`, `instigator` |
| `Action.State.DodgeInvulnerable` | R03 step 2 needs a dodge invulnerability tag, no name given | PROPOSED |
| `Action.Cooldown.Dodge` | R04 section 6 says a cooldown tag, no name given | PROPOSED |
| `Action.State.SprintExhausted` | Needed for the Sprint restart rule (A8) | PROPOSED |
| `Action.State`, `Action.Cooldown` (parents) | Needed only so one call can match every child (A3) | PROPOSED |
| `Player.State.Incapacitated` | R04 section 3.3, B02, R03 3.6 | PROPOSED name in the specs; not yet in the Tag Registry |
| `Effect.Saved`, `GameplayCue.Action.Dodge`, `.Block`, `.WeaponCharge`, `.Reload` | A11, A12 | PROPOSED |
| `Carry.State.Active`, `Dialogue.State.Active` | B07, R11 | Defined in their owners' `T_` files for now; this framework only reads them |

Tag matching in GAS is hierarchical: a check for `Action.Sprint` also matches a child such as `Action.Sprint.Exhausted`. The two state tags are therefore named under `Action.State` and not under the action they describe, so movement code that reads `Action.Sprint` never sprints while the player is exhausted. The parents `Action.State` and `Action.Cooldown` are declared so one removal call can match every child (A3).

**Done when:** the project compiles, the tags show in the tag picker, the registry lists them, and the Stats folders and `LogAwakenStats` exist.

### A2. Action data assets

Doc00 2.3 says content variation is data. Create two Primary Data Assets. Both names are PROPOSED; R04 3.4 says only that abilities are granted from "a data asset that lists the Action tags".

1. `DA_ActionDefinition`: one per action. Fields: `actionTag`, `abilityClass` (soft class), `staminaCost`, `cooldownSeconds`, `drainPerSecond`, `restartThreshold`, `invulnerabilitySeconds`, `durationSeconds`, `dashDistance`, `cueTag`. A field an action does not use stays at zero or empty: Sprint and Crouch have no `cueTag` (A12).
2. `DA_AbilityLoadout`: a list of `FS_AbilityLoadoutEntry` (`actionTag`, `definition`, `unlockTag`). An entry with an empty `unlockTag` is granted at spawn. An entry with a tag is granted when Progression (Doc R06) grants that unlock.
3. Create one `DA_ActionDefinition` instance per action and one loadout for the player. In version one the player's loadout lists Sprint, Crouch, Weapon Charge and Reload and leaves out Dodge and Block (Index R04-R08-IG31). To give the player either later, add its entry to the loadout, or to an unlock entry (A5). NPCs get their own loadouts, which list Dodge and Block (A13).
4. Every number is tuning data and not decided by the specs (Doc00 2.7). Start with obvious placeholders and tune in play.

```cpp
UCLASS(BlueprintType)
class UDA_ActionDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly)
    FGameplayTag actionTag;
    UPROPERTY(EditDefaultsOnly)
    TSoftClassPtr<UGameplayAbility> abilityClass;
    UPROPERTY(EditDefaultsOnly)
    float staminaCost = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float cooldownSeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float drainPerSecond = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float restartThreshold = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float invulnerabilitySeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float durationSeconds = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    float dashDistance = 0.0f;
    UPROPERTY(EditDefaultsOnly)
    FGameplayTag cueTag;
};
```

5. Add the data check of Doc02 19.8: fail the build on a missing `actionTag`, a duplicate `actionTag`, or an `abilityClass` that does not exist. It is `IsDataValid` (editor only) on `DA_ActionDefinition` (empty `actionTag`, empty `abilityClass`) and on `DA_AbilityLoadout` (empty or duplicate `actionTag`, missing definition).

**Done when:** the loadout opens in the editor and the data check fails on a deliberately empty `actionTag`. The player's loadout has no Dodge or Block entry.

### A3. Put the ASC where decision D5 says

Players: ASC and `AS_CoreVitals` on the PlayerState, replication mode Mixed. NPCs: on the pawn, Minimal. **Requires S1** (the attribute set class).

1. In the PlayerState constructor the ASC (`AbilitySystem`) and the attribute set (`CoreVitals`) are default subobjects, Mixed is set and the net update frequency is raised, which is low by default and makes the ASC feel laggy. All of this already exists in `AAwakenPlayerState`. Add the regeneration component (`VitalsRegen`, S3) next to them.
2. `IAbilitySystemInterface` is already implemented on the PlayerState and on the Character, and the Character's `GetAbilitySystemComponent()` returns the PlayerState's ASC for a player pawn. This is an engine function, so it keeps its exact name (Doc02 20.5). No hand-written `getAbilitySystem()` wrapper is added; the code calls `GetAbilitySystemComponent()`.
3. The Character's existing `bindAbilitySystem()` runs from `PossessedBy` on the server and from `OnRep_PlayerState` on the client, and calls `InitAbilityActorInfo(playerState, this)`. Doc B19 3.2 says exactly this order. Keep it and add the two steps below to it.
4. On the server, after `InitAbilityActorInfo`, call `playerState->grantLoadoutOnce()`. The `abilitiesGranted` flag lives on the PlayerState, so a respawned pawn does not grant twice (the ASC and its granted abilities outlive the pawn).
5. When the pawn dies or is replaced, end everything before the new pawn is bound. `bindAbilitySystem()` already cancels all abilities on the server before it calls `InitAbilityActorInfo`; add the removal of the effects that grant `Action.State.*` or `Action.Cooldown.*` tags (the two parent tags; tag matching is hierarchical, A1). Do not remove effects or loose tags other frameworks own, such as `Player.State.Incapacitated` (Doc B02). There is no separate `releaseAbilitySystem()`, because every new possession goes through `bindAbilitySystem()`. A co-op respawn also clears timed effects; that is `clearTimedEffects()` (A11 step 6), which Doc B02 calls. It is not part of this release.
6. Set `coreVitalsDefinition`, `abilityLoadout` and `devGrantLoadout` on the PlayerState Blueprint (`devGrantLoadout` is explained in A5 step 6).

```cpp
void AAwakenPlayerState::BeginPlay(){
    Super::BeginPlay();
    abilitySystem->AbilityFailedCallbacks.AddUObject(this, &AAwakenPlayerState::onAbilityFailed);
    if(HasAuthority()){
        coreVitals->initializeFromDefinition(coreVitalsDefinition);
        bindGatingEvents();
        abilitySystem->GetGameplayAttributeValueChangeDelegate(UAS_CoreVitals::currentStaminaAttribute()).AddUObject(this, &AAwakenPlayerState::onCurrentStaminaChanged);
        vitalsRegen->reevaluate();
    }
}

void AAwakenCharacter::bindAbilitySystem(){
    AAwakenPlayerState* awakenState = GetPlayerState<AAwakenPlayerState>();
    if(awakenState == nullptr){
        return;
    }
    UAbilitySystemComponent* abilitySystem = awakenState->GetAbilitySystemComponent();
    if(HasAuthority()){
        abilitySystem->CancelAllAbilities();
        FGameplayTagContainer actionStateTags;
        actionStateTags.AddTag(T_Action_State);
        actionStateTags.AddTag(T_Action_Cooldown);
        abilitySystem->RemoveActiveEffectsWithGrantedTags(actionStateTags);
    }
    abilitySystem->InitAbilityActorInfo(awakenState, this);
    if(HasAuthority()){
        awakenState->grantLoadoutOnce();
    }
}
```

7. Project settings (Project Settings, Game, Gameplay Abilities Settings; on 5.8 the setting is named **Replicate Activation Owned Tags**): turn on replication of activation-owned tags, so the `Action.*` tags that an ability holds while it runs are visible on the machines that read them. Without it those tags exist only on the machine that ran the ability. Set the activation-failure tags there too (A4 step 5).

**Done when (joint checkpoint J1):** on a listen server plus one client, `showdebug abilitysystem` on both machines shows the same ASC and the same `AS_CoreVitals` values. After a pawn is destroyed and respawned (the controller's temporary `debugRespawn` command does this), no `Action.*` tag remains.

### A4. The base ability class

One parent class holds what every action shares, so the six abilities only add their own rules.

1. Create `UGA_AwakenBase` (files `GA_AwakenBase.h` and `.cpp`, like the other `GA_` files) with `LocalPredicted` net execution and `InstancedPerActor` instancing. Doc R04 3.4 asks for prediction on the owning client with server confirmation and rollback on rejection, which is what `LocalPredicted` does when cost and cooldown are committed inside the activation window.
2. Bind a definition to the ability. At grant (A5) the spec's source object is the action's `UDA_ActionDefinition`. The ability instance reads it with `getDefinition()` (from the current spec's `SourceObject`) and takes the cue tag and every number from it. No ability hard-codes a number. Cost and cooldown checks can run on the class default object, where there is no instance, so override `MakeEffectContext` to add the definition as the context's source object; the cost and cooldown calculations read it from there (A7). Check in the 5.8 headers that `MakeEffectContext` is virtual and that the cost check uses it.
3. In `ActivateAbility`, call `CommitAbility` first. If it fails, end with cancel. If it succeeds, send `Action.Started`, then fire the start GameplayCue (animation and VFX react to cues; Doc R07 4.2, Doc R15 3.3).
4. In `EndAbility`, send `Action.Ended`, but only if `Action.Started` was sent (a `startedSent` flag, so a refused activation sends neither). Pass `wasCancelled` through in a `cancelled` field that is added to `FS_ActionMessage`, so listeners can tell the difference. A held cue is added with `K2_AddGameplayCue(tag, context, true)`, so the engine removes it when the ability ends.
5. Set the engine's activation-failure tags in the project's Gameplay Abilities settings (Project Settings, Game, Gameplay Abilities Settings). In 5.8 the page has tag pickers, not name fields: `Activate Fail Cooldown Tag`, `Activate Fail Cost Tag`, `Activate Fail Tags Blocked Tag` and `Activate Fail Tags Missing Tag`. The page also has `Activate Fail Can Activate Ability Tag` and `Activate Fail Networking Tag`; leave those empty. The tags must exist before they can be picked: add `Ability.ActivateFail.Cooldown`, `Ability.ActivateFail.Cost`, `Ability.ActivateFail.TagsBlocked` and `Ability.ActivateFail.TagsMissing` under Project Settings, GameplayTags, Manage Gameplay Tags (PROPOSED names), then pick them. Restart the editor after changing these settings. Bind the ASC's failure callback (`AbilityFailedCallbacks`; the PlayerState does it in `BeginPlay`, on every machine) and write one `LogAwakenAbility` line per refusal with the reason tag and the machine role. Doc02 section 6 and Doc B22 3.6 both require a refusal to carry a reason tag.
6. Raise `Action.Started` and `Action.Ended` only on machines that run the ability (server and owning client). Other clients see the result through the replicated GameplayCue and tags, because messages are local to the machine that sends them (Doc02 19.2). The base class gets the subsystem from the game instance (`world->GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>()`) and skips the broadcast when it is missing, because `UGameplayMessageSubsystem::Get(...)` asserts when an ability ends while the world is being torn down (for example a held ability ending as the play session stops). R04 has no delivery column for these messages; this is a PROPOSED reading. Tags held through `ActivationOwnedTags` are visible on other machines only with the setting of A3 step 7.

```cpp
void UGA_AwakenBase::ActivateAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo, const FGameplayAbilityActivationInfo activationInfo, const FGameplayEventData* triggerEventData){
    if(!CommitAbility(handle, actorInfo, activationInfo)){
        EndAbility(handle, actorInfo, activationInfo, true, true);
        return;
    }
    startedSent = true;
    sendActionMessage(T_Action_Started, false);
    triggerStartCue();
}

void UGA_AwakenBase::EndAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo, const FGameplayAbilityActivationInfo activationInfo, bool replicateEndAbility, bool wasCancelled){
    if(startedSent){
        startedSent = false;
        sendActionMessage(T_Action_Ended, wasCancelled);
    }
    Super::EndAbility(handle, actorInfo, activationInfo, replicateEndAbility, wasCancelled);
}

// Works on the class default object too: the definition is found through the spec handle, not through an instance.
const UDA_ActionDefinition* UGA_AwakenBase::findDefinition(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo) const{
    if(actorInfo == nullptr || actorInfo->AbilitySystemComponent.Get() == nullptr){
        return nullptr;
    }
    const FGameplayAbilitySpec* spec = actorInfo->AbilitySystemComponent.Get()->FindAbilitySpecFromHandle(handle);
    return spec != nullptr ? Cast<UDA_ActionDefinition>(spec->SourceObject.Get()) : nullptr;
}

FGameplayEffectContextHandle UGA_AwakenBase::MakeEffectContext(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo) const{
    FGameplayEffectContextHandle context = Super::MakeEffectContext(handle, actorInfo);
    const UDA_ActionDefinition* definition = findDefinition(handle, actorInfo);
    if(definition != nullptr){
        context.AddSourceObject(definition);
    }
    return context;
}
```

The base class also holds `endOnAuthority()`: timed abilities (Dodge, Reload) end only on the authority, and the end replicates to the owning client. A predicted client that ended its own copy on its own timer would send that end to the server and cut the server's work short (gap 32).

**Done when:** a throwaway test ability activates, commits, sends both messages, and a refused activation logs its reason tag.

### A5. Grant abilities and bind input by tag

Doc R04 3.4: Enhanced Input is bound to abilities through Action tags and not through class names, so a rebind or a gamepad (decision D7) is a data change.

1. Granting (server only) is `UAbilityLibrary::grantLoadout(asc, loadout, deniedActions)`. For each loadout entry without an `unlockTag` it builds a spec from the definition's `abilityClass` (loaded when granted) with the definition as the spec's source object (A4 step 2), adds the `actionTag` to the spec's dynamic source tags (`GetDynamicSpecSourceTags()`), and calls `GiveAbility`. An action that is already granted is skipped. For an entry with an `unlockTag`, `grantUnlockEntries(asc, loadout, unlockTag, deniedActions)` gives the entries whose tag matches, and the PlayerState's `onUnlockGranted(unlockTag)` calls it. When Doc R06 exists, listen for the message `Progression.UnlockGranted` and call `onUnlockGranted`. R06's payload is not defined yet, so nothing is bound now. `GrantUnlock(Tag)` is R06's command; this framework only listens.
2. Create `DA_ActionInputMap` (PROPOSED name): a list of `UInputAction` to `actionTag`. This is the only place an input is tied to an action. Key rebinding stays in the Enhanced Input mapping contexts of Doc B17 3.13; this asset only says which action an input action means.
3. `UActionInputComponent` (PROPOSED) lives on `AAwakenPlayerController`, which owns the input component. The controller creates it as a default subobject (`ActionInput`) and calls `actionInput->bindToInputComponent(InputComponent)` from its `SetupInputComponent` override. Set `inputMap` on it in the controller Blueprint. Each `UInputAction` binds to `Started` (press) and to `Completed` and `Canceled` (release). On press the component reports activity with the controller's `noteInputActivity()` (Doc R12 11.1), finds the granted spec whose dynamic tag matches, calls `AbilitySpecInputPressed(spec)` first and then `TryActivateAbility(spec.Handle)`, but only if the ability was not already active. The order matters, because a held ability tests the input state when it starts. On release it calls `AbilitySpecInputReleased(spec)`. Held abilities (Sprint, Block, Weapon Charge) wait on the release with `UAbilityTask_WaitInputRelease`. A press for an action that is not granted does nothing and logs nothing. `ActionInputComponent.cpp` must include `GameFramework/PlayerState.h`: the controller's `PlayerState` member is a `TObjectPtr<APlayerState>`, and without the full class the compiler cannot convert it to the `AActor*` that `GetAbilitySystemComponentFromActor` takes (error C2664 in `getAbilitySystem()`).
4. Crouch is a toggle. A press on a Crouch that is already active must not start a second activation, which the rule in step 3 guarantees. `GA_Crouch` ends on the second press in two ways, so it does not depend on one engine path: it overrides `InputPressed`, and it waits for a second press with `UAbilityTask_WaitInputPress` (initial state not tested, because the press that started it is still down). Whichever fires first ends the ability.
5. Do not bind a firearm shot here. It goes to `requestFireShot` in Combat.
6. In version one the player's `DA_ActionInputMap` has no entry for Dodge or Block (Index R04-R08-IG31). The entries are added together with the loadout entries if the player is given those abilities. For tests, the PlayerState has a `devGrantLoadout` property: a `DA_AbilityLoadout` with the Dodge and Block entries (the enemy loadout can be reused). `grantAction(tag)`, which `Awaken.Action.Grant` calls, searches the player's loadout first and `devGrantLoadout` second.

**Done when:** changing an input binding in `DA_ActionInputMap` changes which key triggers Sprint with no code change.

### A6. The gating table

Doc R04 3.3 wants one shared gating pattern, and section 6 says to implement it with GAS's own block and cancel tags and not with a bespoke check per action. Set the rows below on each ability class. In version one only enemies hold Dodge and Block (Index R04-R08-IG31), so for those two rows the columns that name player states (`Player.State.Incapacitated`, `Dialogue.State.Active`) apply to an enemy only if it carries those tags. They apply in full if the player is given the abilities. `Carry.State.Active` applies to an enemy that carries (B12 reuses the Carry component); A13 binds its tag event on the enemy pawn.

| Ability | Ability tag | Cancels on start | Blocks while active | Cannot start while the player has |
| --- | --- | --- | --- | --- |
| `GA_Dodge` | `Action.Dodge` | Weapon Charge, Reload | Weapon Charge, Reload | `Carry.State.Active`, `Player.State.Incapacitated`, `Dialogue.State.Active` |
| `GA_Sprint` | `Action.Sprint` | none | none | `Carry.State.Active`, `Player.State.Incapacitated`, `Dialogue.State.Active`, `Action.State.SprintExhausted` |
| `GA_WeaponCharge` | `Action.WeaponCharge` | none | none | Combat's `isAttackAllowed()` is false (carry, incapacitated, dialogue, mid-dodge, holding Block) |
| `GA_Reload` | `Action.Reload` | none | none | `Action.Dodge`, `Carry.State.Active`, `Player.State.Incapacitated`, `Dialogue.State.Active` |
| `GA_Block` | `Action.Block` | none | none | `Carry.State.Active`, `Player.State.Incapacitated`, `Dialogue.State.Active` |
| `GA_Crouch` | `Action.Crouch` | none | none | `Player.State.Incapacitated` |

Rules the table comes from: a Dodge cancels a draw and a draw cannot begin while dodging (R04 3.3; section 6 adds "and vice versa", which this guide does not follow, gap 19); carrying blocks Dodge and Sprint (designer-confirmed, R04 4.2) and, by B07 3.6, also Block, Reload and attacks, because B07 3.6 refuses everything not on its allowed list while a carry slot is occupied and names Block, Dodge and sprint as refused; `Player.State.Incapacitated` blocks Attack, Block, Dodge, Charge, Reload and Sprint (R04 3.3); a Bagless player is not blocked by that tag; carrying does not block Crouch (B07 3.6 allows jump and crouch). Sprint does not cancel a reload; a weapon swap does. The cooldown tag is left out of the last column on purpose: the cooldown effect class (A7) carries it, so a refused dodge reports the engine's cooldown reason and not a blocked-tag reason. A dialogue refuses Dodge, Sprint, Block and Reload (gap 6): R03 3.6 already gates attacks and R07 locks locomotion during a dialogue. Crouch is refused while `Player.State.Incapacitated` (gap 8): B02 locks normal actions for a Restrained player, a Downed player cannot move, and R04's blocked list omits Crouch.

1. Set each ability's tag, cancel tags, block tags and activation-blocked tags in its constructor from the table. Also put the ability's own action tag in ActivationOwnedTags, so the ASC shows which action is running. Combat's isAttackAllowed() (mid-dodge, holding Block) and Doc R07's movement component read those tags. In 5.5 and later the ability tag is set through `SetAssetTags`; check the 5.8 header for the exact spelling of the others. The gating rules are structure, not tuning data (Doc00 2.7), so they live in the constructors.
2. `ActivationBlockedTags` only stops an ability from starting. A tag that arrives while an ability runs (the player is Downed mid-sprint, picks up a log mid-dodge, or a dialogue opens mid-block) needs a cancel. In the PlayerState setup (A3), register tag-change events for `Player.State.Incapacitated`, `Carry.State.Active` and `Dialogue.State.Active`. Carrying and a dialogue cancel the five abilities those tags block: Dodge, Sprint, Block, Reload and Weapon Charge (`cancelOnBlockTags`). Incapacitated cancels those five and Crouch too (`cancelOnIncapacitatedTags`), because it also blocks Crouch; carrying does not block Crouch. Carrying also ends a Block that is already running: B07 3.6 refuses Block while carrying but does not say what happens to a Block in progress, so ending it is PROPOSED (gap 25). A dialogue does the same for the same reason (gap 6). Call `bindGatingEvents()` from the PlayerState's `BeginPlay`, on the authority only. Enemies have no PlayerState, so A13 binds the carry event on the enemy pawn. The handlers act only on the authority, because the server's cancel replicates to the owning client.
3. Where the tags live. B07 says `Carry.State.Active` is "present on the Character", B02 says Downed "grants" `Player.State.Incapacitated`, and R11 sets `Dialogue.State.Active` "on the player". The gates and the tag events above read the PlayerState's ASC, so each owner must add its tag there as a replicated loose tag, on the server. In 5.8 `AddReplicatedLooseGameplayTag` does not exist on `UAbilitySystemComponent` (error C2039); call `AddLooseGameplayTag(tag)` and `AddMinimalReplicationGameplayTag(tag)` together (the ASC is in Mixed mode), and the matching `RemoveLooseGameplayTag(tag)` and `RemoveMinimalReplicationGameplayTag(tag)` to clear it. Ask B07, B02 and R11 to do so (gap 23).
4. Add one query for other frameworks: `UAbilityLibrary::isActionAllowed(target, actionTag)` (static and Blueprint callable; named in R04 3.3) returns whether the ability with that tag could start now. It finds the granted spec by its tag and calls `CanActivateAbility`, so cost and cooldown count. UI and AI use it. It reads the same tags, so there is no second set of rules (Doc00 2.2).
5. Weapon swap cancels a reload (R04 3.3). R04 names no signal for this, and the held item belongs to Doc R01 (the `HeldItem` component, R01 3.5); Doc R05 is armor only (R05 0.1). Expose `UAbilityLibrary::cancelAction(target, actionTag)` (server only) and have R01's `HeldItem` component call it on the server whenever the held item changes. `Hotbar.Changed` is local on every machine, so it cannot be the trigger on the host. B07 3.6 refuses "equipping" while carrying, so no swap happens during a carry. The name `cancelAction` is PROPOSED (gap 17).

```cpp
void AAwakenPlayerState::bindGatingEvents(){
    cancelOnBlockTags.Reset();
    cancelOnBlockTags.AddTag(T_Action_Dodge);
    cancelOnBlockTags.AddTag(T_Action_Sprint);
    cancelOnBlockTags.AddTag(T_Action_Block);
    cancelOnBlockTags.AddTag(T_Action_Reload);
    cancelOnBlockTags.AddTag(T_Action_WeaponCharge);
    cancelOnIncapacitatedTags = cancelOnBlockTags;
    cancelOnIncapacitatedTags.AddTag(T_Action_Crouch);
    abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AAwakenPlayerState::onIncapacitatedChanged);
    abilitySystem->RegisterGameplayTagEvent(T_Carry_State_Active, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AAwakenPlayerState::onBlockingTagChanged);
    abilitySystem->RegisterGameplayTagEvent(T_Dialogue_State_Active, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &AAwakenPlayerState::onBlockingTagChanged);
}

void AAwakenPlayerState::onBlockingTagChanged(const FGameplayTag tag, int32 count){
    if(!HasAuthority()){
        return;
    }
    if(count > 0){
        abilitySystem->CancelAbilities(&cancelOnBlockTags);
    }
}

void AAwakenPlayerState::onIncapacitatedChanged(const FGameplayTag tag, int32 count){
    if(!HasAuthority()){
        return;
    }
    if(count > 0){
        abilitySystem->CancelAbilities(&cancelOnIncapacitatedTags);
    }
}
```

**Done when:** a Dodge started while a draw is held ends the draw without firing; a draw cannot start during a dodge; Sprint ends when the player picks up a carried object; Block cannot start while carrying and ends when an object is picked up; a dialogue refuses Dodge and ends a running Block; Crouch is refused while Incapacitated and ends when Incapacitated arrives, but stays when carrying starts.

### A7. Dodge

Doc R04 3.1 and 6: Stamina cost, short cooldown, a brief invulnerability window against attack damage only (Doc R03 3.9). Dodge starts when stamina is at least its cost (R04 3.4). In version one Dodge is an enemy ability (Index R04-R08-IG31). The player does not have it, so the player-side tests grant it with `Awaken.Action.Grant Action.Dodge`. The cost below applies to a character that has stamina; the enemy definition has cost 0 (PROPOSED, A13 step 4). **Requires S1 (the attributes, including the drain multiplier) and S3 (stamina regeneration and the shared multiplier rules).**

1. `UMMC_StaminaCost` is built here, in the Ability framework, so that Stats does not depend on `UDA_ActionDefinition`. It is a magnitude calculation: it reads `staminaCost` (or `drainPerSecond` times the period, A8) from the definition on the effect context's source object (A4 step 2), negates it, and multiplies it by `staminaDrainMultiplier`, captured from the source's `AS_CoreVitals` (S1). The source is the ability's owner, which applies the cost to itself, so it is the same ASC as the target. It is the source and not the target because the engine's cost check builds the effect before any target is captured: a target capture fails there, the cost reads 0 and the check never refuses (found during J2). `GE_Cost_Dodge` is an instant effect with one additive modifier on `currentStamina` that uses it. Because the effect targets the real attribute, the engine's default cost check refuses the dodge exactly when stamina is below the cost: the check rejects an additive cost that would take the attribute below 0, so a cost equal to the current stamina still passes. No custom check is needed.
2. `GE_Cooldown_Dodge`: a duration effect that grants `Action.Cooldown.Dodge`. Its duration is a set-by-caller value named `cooldownSeconds`. Override `ApplyCooldown` in the base class to build the spec, set that value from the definition, and apply it. Set the effect as the ability's cooldown effect class so the engine reads the cooldown tag.
3. `GE_Dodge_Invulnerable`: a duration effect for `invulnerabilitySeconds` that grants `Action.State.DodgeInvulnerable`. Combat's pipeline reads this tag at step 2 and ignores attack damage only; poison, starvation, drowning, burning and falls still pass through a dodge (R03 3.9, designer-approved, Index A92). Dodge never needs to know damage types.
4. In `ActivateAbility`, call the base class (which commits cost and cooldown), apply the invulnerability effect, then wait `durationSeconds` and end. On any early end, remove the invulnerability effect. The invulnerability effect is applied and removed on the authority only, because Combat resolves damage on the server. The ability ends on the authority when the wait finishes (`endOnAuthority()`, A4), and the end replicates to the owning client.

Effect authoring: each `GE_*` is a C++ subclass of `UGameplayEffect`, configured in its constructor (duration policy, modifiers, calculation class, granted tags), with a `.h` and a `.cpp`. In 5.3 and later granted tags are set through GE components. Inside a constructor, never call `AddComponent<>()` or `FindOrAddComponent<>()`: both call `NewObject` with no name, and 5.8 stops with a fatal error ("NewObject with empty name can't be used to create default subobjects") the first time the class default object is built, which is when the editor starts Play. The cooldown, invulnerability and exhausted effects instead create the component with a named `CreateDefaultSubobject`, set the tag changes on it with `SetAndApplyTargetTagChanges`, and add it to `GEComponents` themselves:

```cpp
UGE_Cooldown_Dodge::UGE_Cooldown_Dodge(){
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    FSetByCallerFloat setByCaller;
    setByCaller.DataName = FName("cooldownSeconds");
    DurationMagnitude = FGameplayEffectModifierMagnitude(setByCaller);
    UTargetTagsGameplayEffectComponent* tagsComponent = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("TargetTagsComponent"));
    FInheritedTagContainer tagChanges;
    tagChanges.Added.AddTag(T_Action_Cooldown_Dodge);
    tagsComponent->SetAndApplyTargetTagChanges(tagChanges);
    GEComponents.Add(tagsComponent);
}
```

`GE_Dodge_Invulnerable` and `GE_State_SprintExhausted` follow the same shape with their own tag and duration policy. The component name can repeat across classes, because each class has its own default object. `AddComponent<>()` and `FindOrAddComponent<>()` are fine outside constructors, for example when an effect is built at runtime.

```cpp
UMMC_StaminaCost::UMMC_StaminaCost(){
    drainDefinition.AttributeToCapture = UAS_CoreVitals::staminaDrainMultiplierAttribute();
    // Source, not Target: the engine's cost check (CanApplyAttributeModifiers) evaluates this effect before any target is
    // captured, so a Target capture fails and the cost reads 0. A cost is always applied by the ability's owner to itself,
    // so the source and the target are the same ASC and the value is the same.
    drainDefinition.AttributeSource = EGameplayEffectAttributeCaptureSource::Source;
    drainDefinition.bSnapshot = false;
    RelevantAttributesToCapture.Add(drainDefinition);
}

float UMMC_StaminaCost::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& spec) const{
    const UDA_ActionDefinition* definition = Cast<UDA_ActionDefinition>(spec.GetContext().GetSourceObject());
    if(definition == nullptr){
        return 0.0f;
    }
    float baseCost = definition->staminaCost;
    if(spec.GetPeriod() > 0.0f){
        baseCost = definition->drainPerSecond * spec.GetPeriod();
    }
    FAggregatorEvaluateParameters params;
    params.SourceTags = spec.CapturedSourceTags.GetAggregatedTags();
    params.TargetTags = spec.CapturedTargetTags.GetAggregatedTags();
    float drainMultiplier = 1.0f;
    GetCapturedAttributeMagnitude(drainDefinition, spec, params, drainMultiplier);
    return -baseCost * drainMultiplier;
}

UGA_Dodge::UGA_Dodge(){
    SetAssetTags(FGameplayTagContainer(T_Action_Dodge));
    CancelAbilitiesWithTag.AddTag(T_Action_WeaponCharge);
    CancelAbilitiesWithTag.AddTag(T_Action_Reload);
    BlockAbilitiesWithTag.AddTag(T_Action_WeaponCharge);
    BlockAbilitiesWithTag.AddTag(T_Action_Reload);
    ActivationBlockedTags.AddTag(T_Carry_State_Active);
    ActivationBlockedTags.AddTag(T_Player_State_Incapacitated);
    ActivationBlockedTags.AddTag(T_Dialogue_State_Active);
    ActivationOwnedTags.AddTag(T_Action_Dodge);
    CostGameplayEffectClass = UGE_Cost_Dodge::StaticClass();
    CooldownGameplayEffectClass = UGE_Cooldown_Dodge::StaticClass();
}

void UGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo, const FGameplayAbilityActivationInfo activationInfo, const FGameplayEventData* triggerEventData){
    Super::ActivateAbility(handle, actorInfo, activationInfo, triggerEventData);
    if(!IsActive()){
        return;
    }
    applyInvulnerability();
    UAbilityTask_WaitDelay* wait = UAbilityTask_WaitDelay::WaitDelay(this, getDefinition()->durationSeconds);
    wait->OnFinish.AddDynamic(this, &UGA_Dodge::onDodgeFinished);
    wait->ReadyForActivation();
}
```

5. Movement (PROPOSED, gap 5). R04 and R07 do not say how a Dodge moves the character, so this guide adds a short dash. `UDA_ActionDefinition` has a `dashDistance` field (data, Dodge only, 0 elsewhere); the dash takes `durationSeconds`. The movement component (Doc R07 3.5) reads `Action.Dodge`, as it reads `Action.Sprint` (A8 step 3), and moves the character `dashDistance` along the direction the trigger passes in (the player's input direction, or the direction an enemy's AI chooses), along the movement direction when none is passed, and along the facing when the character is not moving (approved as recommended, R04-R08-IG5), using a root motion source so the move predicts and replicates with the character's movement. Check in 5.8 that the movement component accepts a root motion source on a predicted client. Enemies move on the server, so for them the check is that an AI-controlled character accepts the same dash (Index R04-R08-IG31). R07 adds a Dodge locomotion state, which replicates with the locomotion state. The animation and VFX reach every player through the Dodge cue (R07 4.2).

**Done when (part of J2), on a character that has Dodge (an enemy, or a player granted it for the test):** with stamina below the cost, the dodge is refused with `ActivateFailCostTag` and no cooldown starts; with enough stamina, stamina drops by the cost, the cooldown tag appears, and a melee hit during the window does no damage while a starvation tick still does; the character moves `dashDistance`.

### A8. Sprint

Doc R04 3.1 and 6: a continuous stamina drain while held, from the same stamina pool. Sprint ends when stamina reaches 0 and cannot restart until stamina is above a data threshold (R04 3.4, designer-approved). **Requires S1 and S3.**

1. `GE_Cost_Sprint`: an infinite, periodic effect with one modifier on `currentStamina`. Its magnitude is `drainPerSecond` times the period, through the same `UMMC_StaminaCost` (A7). The period is a named constant, `sprintDrainPeriodSeconds` (0.25 s), in `GE_Cost_Sprint.cpp`; it is not data yet (gap 34). Do not set it as the ability's cost effect: the engine's cost check is built for a one-time cost, and Sprint's start rule is different (stamina above 0 and not exhausted, step 2). Apply the effect by hand in `ActivateAbility`, on the authority only, and remove it in `EndAbility`. Periodic effects are not predicted by GAS (verify in 5.8), so the owning client predicts only the start of the Sprint; the drain ticks on the server and reaches the client through replication (S8). R04 3.4 asks for predicted cost, and this is the part of it that cannot be predicted.
2. Override `CanActivateAbility` to add the stamina check: refuse if `currentStamina` is 0 or less. The exhausted latch is already refused through `ActivationBlockedTags`, from the table in A6.
3. `ActivationOwnedTags` includes `Action.Sprint`. R07 3.5 says one function collects every speed multiplier, but it names neither Sprint nor any `Action.*` tag, and R07 3.6 says Sprint and Crouch are abilities without saying how they reach `E_LocomotionState`. This guide's reading is PROPOSED (gap 21): the movement component reads `Action.Sprint` to enter the Sprint state and apply its speed. The ability never changes speed itself.
4. Wait on input release (`UAbilityTask_WaitInputRelease`) and end. Also wait on a change of `currentStamina` with `UAbilityTask_WaitAttributeChange`, and test the value in the callback. When the value reaches 0, apply `GE_State_SprintExhausted` (infinite, grants `Action.State.SprintExhausted`) and end the ability. The task runs on every machine, so the callback acts on the authority only; the end replicates to the owning client.
5. The latch clears on the server. The PlayerState watches `currentStamina` (`onCurrentStaminaChanged`, bound in `BeginPlay`). When it rises above `restartThreshold` (from the Sprint definition, read through the definition of the granted Sprint spec) and the player has the tag, remove `GE_State_SprintExhausted`.
6. Stamina regeneration must not run while Sprint is active. That is S3's job: the regeneration timer pauses while the player has the `Action.Sprint` tag.

```cpp
bool UGA_Sprint::CanActivateAbility(const FGameplayAbilitySpecHandle handle, const FGameplayAbilityActorInfo* actorInfo, const FGameplayTagContainer* sourceTags, const FGameplayTagContainer* targetTags, FGameplayTagContainer* optionalRelevantTags) const{
    if(!Super::CanActivateAbility(handle, actorInfo, sourceTags, targetTags, optionalRelevantTags)){
        return false;
    }
    const UAS_CoreVitals* vitals = actorInfo->AbilitySystemComponent->GetSet<UAS_CoreVitals>();
    return vitals != nullptr && vitals->getCurrentStamina() > 0.0f;
}
```

The accessor `getCurrentStamina()` is a hand-written camelCase accessor on `AS_CoreVitals`, defined in S1.

**Done when (J2):** holding Sprint drains stamina steadily; at 0 the sprint ends and cannot restart until stamina passes the threshold; a client sees the same result as the host.

### A9. Crouch and Block

**GA\_Crouch** (R04 6): no cost effect, a simple toggle. Its only jobs are to hold the tag `Action.Crouch` and to ask the movement component (Doc R07 3.5) to enter or leave the Crouch state (how the ability reaches it is not specified, gap 21). The movement component owns the capsule and the speed, so the ability never changes either. Carrying does not block Crouch (B07 3.6 allows jump and crouch). The toggle is described in A5 step 4.

**GA\_Block** (R04 3.1 and 6, R03 3.8): a held ability, no timing window and no Parry. In version one it is an enemy ability (Index R04-R08-IG31).

1. Block cannot start while carrying (Doc B07 3.6) or while `Player.State.Incapacitated` (both in the A6 table). `ActivationOwnedTags` includes `Action.Block`. Add the query `UAbilityLibrary::isBlocking(target)`, which returns true while the ASC has that tag. Combat reads it at step 3 of its damage order (R03 3.7). The front-arc angle and the amount of mitigation belong to Combat and are data there.
2. Wait on input release and end. End also when `Player.State.Incapacitated` or `Carry.State.Active` arrives (A6 step 2).
3. Block mitigates attack damage only (Melee, Projectile, Explosion, per R03 3.9; R04 section 6 still lists only Melee and Projectile, gap 20). Body and environment damage ignores it (R03 3.9). Block never inspects the damage type; Combat does.
4. Combat must refuse an attack while its holder holds Block (R03 3.8, which says "the player"; the ripple edit makes it say the holder, Index R04-R08-IG31). Combat's `isAttackAllowed()` therefore reads `Action.Block`. Record this as a requirement on R03, not something Block enforces.
5. Stamina cost: R04 says none is specified, and R03 3.8 says the cost stays a data value. Give Block's definition the `staminaCost` and `drainPerSecond` fields and leave both at 0 until the designer decides. See the open items.

**Done when:** a character holding Block (an enemy, or a player granted it for the test) takes reduced melee damage from the front, takes full poison damage, and cannot swing a weapon.

### A10. Weapon Charge and Reload

**GA\_WeaponCharge** (R04 6, R03 3.4) wraps Combat's `beginWeaponCharge()` and `releaseWeaponCharge()`. The ability's lifecycle calls them directly and holds no charge state of its own. It covers the bow and the crossbow draw. A firearm has no draw and no charge, so it never uses this ability (R04, Index A116).

1. `CanActivateAbility` calls Combat's `isAttackAllowed()` and nothing else for the attack side. Combat lives on the Character, so the ability finds it with `FindComponentByClass<UCombatComponent>()` on the avatar. That single check already reads carry, `Player.State.Incapacitated`, `Dialogue.State.Active` and the ability-side gates (R03 3.6, which says "there is one check, not two"). The only rule left to the tags is the Dodge block in A6.
2. `ActivateAbility`: commit (no cost), call `beginWeaponCharge()`, then wait on input release.
3. On release, call `releaseWeaponCharge()` and end normally. The shot resolves on the server at release only (R03 3.4).
4. If the ability is cancelled (a Dodge, a tag arrives), end with `wasCancelled` true and do **not** call `releaseWeaponCharge()`. A cancelled draw spends nothing (R04 3.3, designer-confirmed).
5. Doc R03 lists only `beginWeaponCharge()` and `releaseWeaponCharge()`. If `beginWeaponCharge()` sets charge state that other players see, a cancel needs a way to clear it. Ask R03 for a cancel function (name PROPOSED: `cancelWeaponCharge()`). See the open items.
6. The slowdown while drawing is R07's data, driven by `Action.WeaponCharge` through the one speed function (R07 3.4, 3.5).

**GA\_Reload** (R04 6, PROPOSED; the reload itself is designer-confirmed): crossbow and firearm.

1. Duration is `durationSeconds` in the definition. Use a wait task and end at the time, on the authority only (`endOnAuthority()`, A4), so the server's loading cannot be cut short by a client's earlier end (gap 32).
2. Gating row is in A6: cannot start while dodging or carrying or incapacitated; Dodge cancels it; a weapon swap cancels it (through `cancelAction`, called by Doc R01's `HeldItem` component, A6 step 5); sprinting does not.
3. R03 3.4a and R04 section 6 give the loading to `GA_Reload` itself, so on normal completion, on the authority, the ability calls one Doc R01 function, `applyReload(player, weaponInstance)` on the avatar's `UHeldItemComponent` (name PROPOSED, a request to R01, gap 4). For a crossbow it sets `bLoaded` and removes one arrow from the bag (R03 3.4: the arrow is spent at reload). For a firearm it moves bullets from the bag into `LoadedRounds`, up to `MagazineSize`, one bullet spent per round loaded (R03 3.4a). On a cancel, nothing moves. R01 3.2 holds the loaded state but names no writer for it.

**Done when (J3 part):** a bow draw released normally fires and spends one arrow; the same draw cancelled by a Dodge (granted to the player for the test, Index R04-R08-IG31) spends none; a crossbow reload cancelled by a weapon swap loads nothing, and one interrupted by sprinting continues.

### A11. Timed effects, tier debuffs and temporary modifiers

Doc R04 7 makes GAS the substrate for Survival Tick's tier debuffs (Doc B03) and for every temporary modifier on Stats (Doc R08). This framework writes the rules for authoring those effects. B03 applies and removes them; R08 holds the values they change.

1. Effect authoring rules, to put in the team's style notes:
   - A stamina or health effect modifies only the attributes of `AS_CoreVitals` (S1).
   - A health-reducing effect writes `incomingHP` (it applies `GE_ModifyHP`, or it has a modifier on `incomingHP`) and never `currentHP`. Only the `incomingHP` path runs the depletion check, the Peaceful floor and the dialogue refusal (S2).
   - A drain multiplier is a multiplicative modifier on `staminaDrainMultiplier`. A regeneration change is a multiplicative modifier on `staminaRegenMultiplier`. A max-stamina reduction is an additive modifier on `maxStamina`. These multiplier attributes are PROPOSED (see S1). GAS adds the deviations from 1 of several multiplicative modifiers in one channel (two modifiers of 2 give 3, not 4), so state the intended stacking when two tier effects can be active together.
   - Any effect that reduces health carries a `DamageType.*` asset tag and names its instigator in the effect context. Otherwise Combat's step 5 and Doc B02's death classification cannot work (R03 3.7).
   - Tier effects are infinite effects that grant their `Survival.Tier.Debuff.*` tag and are removed when the tier changes (B03 3.2).
   - A medicine effect (Doc R01 3.9) grants `Stats.State.MedicineActive` for as long as its timed effect runs. Natural regeneration reads that tag (S5). The name is PROPOSED.
2. Saving. R04 7 says timed effects are saved with the character as (effect, time left), but Doc R13 3.3 narrows that: illness is saved and short timed effects are not (designer-approved, Index A87). Add `getSnapshotForSave()` (Query) and `restoreFromSnapshot()` (Command) with an `FS_TimedEffectSaveRecord` holding the effect's stable id and `timeLeft`. Doc R13 aggregates; this framework never writes files (Doc02 9). Store ids, never object pointers (Doc02 19.8). Both functions, `advanceTo` and `clearTimedEffects` are on `UTimedEffectLibrary` (Blueprint function library); the record holds the effect class path as its id.
3. Illness belongs to B03: B03 3.4 registers illness sources and saves them with their time left, so this framework marks no illness effect and never saves illness (gap 10). Only a non-illness long effect marked with an asset tag (name PROPOSED: `Effect.Saved`) goes into the snapshot. The design has none today, so `getSnapshotForSave()` returns an empty list until one is authored. Poison and other short effects are not saved (R13 3.3). Tier debuffs are not saved, because B03 re-derives the tier from the saved meter value on load. Amend R04 7 and the R13 3.3 row to name B03 as the owner of the illness record.
4. Restoring: apply the effect again with its remaining duration set to `timeLeft`. `UAbilitySystemComponent::ActiveGameplayEffects` is protected in 5.8, so the start time cannot be shifted after the effect is applied (error C2248). Instead build the spec with `MakeOutgoingSpec`, call `SetDuration(timeLeft, true)` on it (the `true` locks the duration so the effect's own duration is not recalculated), and apply it with `ApplyGameplayEffectSpecToSelf`. A record with `timeLeft` of 0 or less is skipped.
5. Sleep skip: timed effects are frozen across a skip (R04 7, designer-approved XQ-S3-09), and R12 3.6 gives this framework a row in its time-skip table. Register an `advanceTo(newGameTime)` handler (the `AdvanceTo` of R12 3.6 step 3) on `Time.SkipAnnounced`, server only. It leaves the remaining time of every timed effect unchanged. GAS effect durations run on world time; if the Time framework moves the game clock without advancing world time, the freeze already holds, and the handler only states and tests it. R12 3.6 now marks the row resolved (Index A87, item 26; R04-R08-IG22). Test it (test 6). **Not written yet:** `UTimedEffectLibrary::advanceTo` exists and leaves the effects unchanged, but nothing calls it. The Time framework now exists (`T_Time_SkipAnnounced`), so binding it is the next step.
6. Respawn: Doc B02 3.2 clears timed effects at a co-op respawn. Add `clearTimedEffects()` (Command, PROPOSED), called by B02. It removes every duration effect except the tier debuffs (B03 re-derives them from the meters, which a respawn leaves as B02 and B03 decide) and the `Action.*` state effects, which A3 already releases (gap 24).
7. Do not save abilities, cooldowns or any mid-action state (Doc00 section 9).

**Done when:** a test-only long effect marked `Effect.Saved`, with 60 s left, saved with 40 s left after waiting, reloads with 40 s; an unmarked short effect is gone after the reload; `getSnapshotForSave()` returns an empty list when no marked effect exists; a sleep skip changes the remaining time by 0; `clearTimedEffects()` removes a poison effect and leaves a tier debuff.

### A12. GameplayCues for presentation

Animation, VFX and audio react to cues, never to ability logic (Doc02 13, R07 4.2, R15 3.3). Cues replicate to every client, which is the cosmetic path Doc02 19.2 says to reuse.

1. Every ability that has a cue reads its `cueTag` from the definition. Cue tags must sit under the engine's `GameplayCue.` root; names are PROPOSED (for example `GameplayCue.Action.Dodge`). R07 4.2 lists cues for Dodge, Block, Weapon Charge and Reload only. Sprint and Crouch have an empty `cueTag`, and the base class skips the cue when it is empty. Remote players see Sprint and Crouch through the locomotion state that the movement component replicates (R07 3.6, gap 21). A Sprint or Crouch cue would be PROPOSED and is not added here.
2. One-shot actions (Dodge) call `ExecuteGameplayCue`. Held actions (Block, Weapon Charge, Reload) call `K2_AddGameplayCue(tag, context, true)` on start; the `true` removes the cue when the ability ends, so a late joiner sees the right state. Dodge calls `K2_ExecuteGameplayCue`.
3. The cue handlers are not in this framework. Doc R07's AnimInstance plays the montage or layer and Doc R15 spawns the effect. This framework only guarantees that the cue fires on activation and is removed on end.

**Done when:** a client sees the host's dodge and block (granted for the test, Index R04-R08-IG31), draw and reload through the cue alone, with no ability logic running on the client for another player's ability; sprint and crouch show through the replicated locomotion state.

### A13. NPCs reuse the same abilities

Doc02 13: NPCs reuse the same `GA_*` classes where the action is the same.

1. NPCs keep the ASC on the pawn with Minimal replication (decision D5). Call `InitAbilityActorInfo(this, this)` on the server when the AI controller possesses, and on clients in `BeginPlay`.
2. Give `DA_NPCProfile` (Doc B12 8.1) a loadout reference (field name PROPOSED: `abilityLoadout`). Grant from it at spawn, using the same code as A5. Grant an action only if the profile's capability flag allows it (for example `CanDodge`, Doc B12). In version one this is where Dodge and Block are used (Index R04-R08-IG31): enemy loadouts list them and the player's does not. B12 names only `CanDodge`; the Block flag is `CanBlock` (name PROPOSED). This is `UAbilityLibrary::grantNpcLoadout(npc, profile)`: it grants the profile's loadout, skips Dodge when `canDodge` is false and Block when `canBlock` is false, and binds the carry event of step 3. Call it once per spawn, on the server, after `InitAbilityActorInfo`. **Not written yet:** the call itself, because the NPC pawn base (`NPC_Base`, Doc B12) is an empty placeholder.
3. The StateTree (decision D3) activates an ability by tag with `TryActivateAbilitiesByTag`. The same gating applies, so an NPC cannot dodge while carrying (`Carry.State.Active`, B12 reuses the Carry component). `Player.State.Incapacitated` belongs to players. Doc B12 keeps the NPC Wounded model as a separate system, so no tag stops a wounded NPC from dodging; if the designer wants one, B12 grants a tag for it (not decided here, gap 8). Bind the carry tag event on the enemy pawn the way A6 step 2 does on the PlayerState: `Carry.State.Active` cancels a running Dodge or Block. `grantNpcLoadout` binds it on the enemy's own ASC with a weak lambda. `Player.State.Incapacitated` and `Dialogue.State.Active` are player states and need no binding here. Which enemies dodge or block, and when the StateTree triggers them, is a B12 decision that the specs do not make (Index R04-R08-IG31).
4. Whether an NPC spends stamina is a profile choice (R08, review R08-02). An NPC with no stamina has no stamina cost on its abilities; an NPC action with a cost needs the attribute set to hold a stamina value. PROPOSED default (Index R04-R08-IG31): enemy Dodge and Block use their own `DA_ActionDefinition` instances with `staminaCost` and `drainPerSecond` at 0 and a cooldown only, so an enemy needs no stamina. A zero cost passes the engine's cost check, so an enemy with no stamina pool can still dodge. An enemy that has a stamina pool can use a definition with a cost.

**Done when:** an NPC with `CanDodge` dodges with the cooldown and cue of its definition and plays the Dodge state, and an NPC without it cannot. The same holds for `CanBlock` and Block. A player granted Dodge for a test uses the same cooldown and cue.

### Ability & Action: Dev Tools and Testing

Doc B22 3.10 asks every guide to end with this section. Command names follow B22 3.2 (`Awaken.Domain.Verb`). A command that changes state runs on the host, takes an optional `player=` argument, calls the owner's public function, and writes one `LogAwakenAbility` line with its result.

**Status in the project.** Written: the four commands, in `AbilityCheatCommands.cpp`. They register straight with the console inside `#if !UE_BUILD_SHIPPING`, like the Time commands, so they do not need the Doc B22 cheat router yet. `Awaken.Action.Grant` also searches `devGrantLoadout` (A5 step 6). **Not written yet:** the debug view `Awaken.Debug.Abilities`, the `ActionRace` scenario row, and the automated tests 1 to 8.

**Commands**

| Command | Runs | What it does |
| --- | --- | --- |
| `Awaken.Action.Grant <actionTag>` | Host with target | Grants an ability from its definition, including unlock-gated ones and the ones the player's loadout leaves out (Dodge and Block, Index R04-R08-IG31). It is how to test them on a player |
| `Awaken.Action.Activate <actionTag>` | Host with target | Tries to activate; logs success or the refusal reason tag. A held ability (Sprint, Block, Weapon Charge) stays active until `Awaken.Action.Cancel`, a refusal event or the end of its own rules, because a command cannot send the input release |
| `Awaken.Action.Cancel <actionTag>` | Host with target | Cancels the ability if active |
| `Awaken.Action.List` | Local | Prints granted abilities, active `Action.*` tags and cooldown time left |

The situation most likely to break is a race between a draw, a dodge and a Downed state. Add a scenario row `ActionRace` to `DT_DevScenarios` that runs, in order: `Awaken.Action.Grant Action.Dodge` (the player's loadout leaves it out, Index R04-R08-IG31), `Awaken.Player.SetStamina` with a value equal to the Dodge definition's `staminaCost` (added in the Stats guide), `Awaken.Action.Activate Action.WeaponCharge`, `Awaken.Action.Activate Action.Dodge`, `Awaken.Player.Down`. With that stamina the dodge is accepted and cancels the draw; the Downed state then ends everything. B22 marks `DT_DevScenarios` optional, so the same five commands also work typed one by one.

**Debug view.** `Awaken.Debug.Abilities` (PROPOSED addition to the B22 3.5 table, owner R04): draws on the local machine the granted abilities, the active `Action.*` tags, cooldown time left and current stamina. It never replicates.

**Log category and lines.** `LogAwakenAbility`. At Log level, one line for each of: ability granted, ability removed, ability activated, ability ended (with whether it was cancelled), activation refused (with the reason tag), Sprint exhaustion latch set and cleared, ASC released on pawn change, timed effect saved, timed effect restored, timed effects cleared. Every line names the machine role (Host, Client, Offline) and the player's stable id. The per-tick Sprint drain is Verbose only.

**Automated tests**

| # | Test | Tier | Sets up and checks |
| --- | --- | --- | --- |
| 1 | Gating matrix | 1, unit | For every row of the A6 table and each owned-tag set, `isActionAllowed` returns the table's answer. The expected answers are the A6 table typed into the test as constants, so a changed constructor fails the test. Includes Block refused while carrying, Dodge refused during a dialogue, and Crouch refused while Incapacitated Approved, Index R04-R08-IG1 |
| 2 | Dodge cost, cooldown, invulnerability | 2, functional | Grant Dodge to the player first (IG31). Stamina at cost minus 1: refused with the cost tag, no cooldown. Stamina at cost: accepted, stamina 0, cooldown tag present. During the window a melee hit does 0 and a starvation tick does damage Approved, Index R04-R08-IG2 |
| 3 | Sprint latch | 2, functional | Drain to 0: Sprint ends and cannot restart. At the restart threshold minus a little: refused. Above it: accepted Approved, Index R04-R08-IG3 |
| 4 | Rejected activation rolls back | 3, multiplayer | Grant Dodge to the client's player (IG31), then run with a bad network profile (`Awaken.Net.Emulate Bad`, B22 3.4) and make the server's stamina low just before the client's dodge arrives, so the client still holds the old stamina and predicts the dodge. Both machines then end with no cooldown tag and unchanged stamina Approved, Index R04-R08-IG4 |
| 5 | Pawn replacement and respawn | 2, functional | Kill the pawn mid-sprint. After respawn there is no `Action.*` tag and each ability is granted once. A co-op respawn calls `clearTimedEffects()`: a poison effect is gone and a tier debuff stays |
| 6 | Timed effect save and sleep skip | 2, functional | A test-only long effect marked `Effect.Saved` with 60 s, wait 20 s, save, reload: 40 s left. An unmarked short effect is gone after the reload. With no marked effect the snapshot is empty. Run a sleep skip: remaining time changes by 0 |
| 7 | Tag arrival cancels | 2, functional | Grant Dodge and Block first (IG31). Mid-action, add `Carry.State.Active`, then separately `Dialogue.State.Active`: Sprint, Block, a held draw and a reload all end, and Crouch stays. Then add `Player.State.Incapacitated`: those four end and Crouch ends too Approved, Index R04-R08-IG7 |
| 8 | Player and enemy loadouts | 1, unit | The player's `DA_AbilityLoadout` has no `Action.Dodge` or `Action.Block` entry, and `DA_ActionInputMap` maps no input to them. A loadout built for an enemy with `CanDodge` has the Dodge entry, and one without it does not. A data change that gives the player Dodge fails the test, so it has to be deliberate (Index R04-R08-IG31) |

**Two-player check** (listen server plus one client, then once offline). Grant Dodge and Block to the client's player first (`Awaken.Action.Grant`, IG31), because the player's loadout leaves them out; steps 1, 3, 5 and 6 need them:

1. Client dodges. The host sees the dodge through the cue. The client's stamina on both machines matches.
2. Client sprints until exhausted. The host sees the sprint stop. The client cannot restart until stamina passes the threshold.
3. Client draws a bow and dodges. The host sees the draw cancelled and no arrow spent.
4. Client picks up a carried object while sprinting. Sprint ends on both machines.
5. Host runs `Awaken.Player.Down` on the client. The client's abilities end, and an attempt to dodge, sprint, block, reload or draw is refused (the refusal is logged on the machine that tried).
6. Client forces a refusal (dodge on cooldown). Nothing wrong shows afterwards on either machine.
7. On a fresh player with no grant, press the keys that would dodge or block (or find none bound). Nothing happens, and no failure is logged.

**Done when:** the four commands run, tests 1 to 8 pass, and the two-player check has been done on a listen server and once offline.

### Ability & Action: Files To Create

Layout per Doc02 20.3. Headers are in `Public/AbilityActionFramework/`, sources in `Private/AbilityActionFramework/`. One file per category.

| Path | Holds |
| --- | --- |
| `Public/AbilityActionFramework/00Enums/E_AbilityActionFramework.h` | None needed: no closed ordinal set drives branching here (Doc02 3). Leave the folder in place |
| `Public/AbilityActionFramework/01Structs/S_AbilityActionFramework.h` | `FS_AbilityLoadoutEntry`, `FS_ActionInputBinding`, `FS_ActionMessage` (`actionTag`, `instigator`, `cancelled`), `FS_TimedEffectSaveRecord` |
| `Public/AbilityActionFramework/02Tags/T_AbilityActionFramework.h`, `Private/AbilityActionFramework/02Tags/T_AbilityActionFramework.cpp` | Every tag in A1 |
| `Public/AbilityActionFramework/03Interfaces/` | None needed |
| `Public/AbilityActionFramework/04Delegates/D_AbilityActionFramework.h` | None needed: messages carry events (Doc02 11) |
| `Public/AbilityActionFramework/GA_AwakenBase.h`, `Private/AbilityActionFramework/GA_AwakenBase.cpp` | A4 |
| `GA_Dodge.h`, `GA_Sprint.h`, `GA_WeaponCharge.h`, `GA_Crouch.h`, `GA_Block.h`, `GA_Reload.h`, and the matching `.cpp` files | A7 to A10. R04 section 8 omits `GA_Reload`; add it |
| `GE_Cost_Dodge.h`, `GE_Cost_Sprint.h`, `GE_Cooldown_Dodge.h`, `GE_Dodge_Invulnerable.h`, `GE_State_SprintExhausted.h`, and the matching `.cpp` files | A7, A8. R04 section 8 lists only the first two. Each is configured in its constructor (A7) |
| `MMC_StaminaCost.h`, `.cpp` | A7. Built here, not in Stats, so that Stats does not depend on `UDA_ActionDefinition` |
| `DA_ActionDefinition.h`, `DA_AbilityLoadout.h`, `DA_ActionInputMap.h` and the two `.cpp` files with the data checks | A2, A5 (names PROPOSED) |
| `ActionInputComponent.h`, `.cpp` | A5 input binding (name PROPOSED) |
| `AbilityLibrary.h`, `.cpp` | `isActionAllowed`, `isBlocking`, `cancelAction`, `grantLoadout`, `grantUnlockEntries`, `grantEntry`, `findSpecByActionTag`, `grantNpcLoadout`, and `LogAwakenAbility` (names PROPOSED) |
| `TimedEffectLibrary.h`, `.cpp` | A11 (name PROPOSED) |
| `Private/AbilityActionFramework/AbilityCheatCommands.cpp` | The four dev commands (Dev Tools) |
| Edits to `GameFrameworkClassTable/AwakenPlayerState.h` and `.cpp` | A3, A5, A6, A8: ASC accessors already there; added `BeginPlay`, `coreVitalsDefinition`, `abilityLoadout`, `devGrantLoadout`, `grantLoadoutOnce`, `onUnlockGranted`, `grantAction`, `findDefinitionByTag`, the gating events, the Sprint latch watcher, the failure log, and the TEMPORARY life state |
| Edits to `AwakenCharacter.cpp` | A3: `bindAbilitySystem()` removes the Action state effects and grants the loadout once |
| Edits to `AwakenPlayerController.h` and `.cpp` | A5: the `ActionInput` component and `SetupInputComponent` |
| TEMPORARY placeholders filled in | `CombatComponent`, `SurvivalMeterComponent`, `HeldItemComponent`, `DA_NPCProfile`, `DifficultySubsystem`, `E_CheckpointRespawnFramework.h`, and the Carry and Dialogue tag files (see Prerequisites) |

The stamina delta calculation `UMMC_StaminaDelta` lives in the Stats framework (S3), because it only reads Stats attributes. `UMMC_StaminaCost` lives here and reads the Stats multiplier attribute by capture.

## Open items and names to log

Doc00 2.6 says the guide must not decide silently. These are the places where the specs are silent or disagree, with what this guide did. Log each in the Index (Doc00 7.3). Rows 9, 10, 23 and 33 also concern the Stats file. Row numbers are shared by both files.

### Gaps found in the specs

| # | Where | Gap | What the guide did |
| --- | --- | --- | --- |
| 1 | R04 5, Tag Registry | `Action.*` and `Player.State.Incapacitated` are not in the Tag Registry. `GA_Block` and `GA_Reload` exist in R04 3.1 and 6, but R04 section 5 has no tags for them, and the strings `Action.Block` and `Action.Reload` appear in no spec | Declared all of them in A1; the Block and Reload tags are PROPOSED, by the pattern of section 5 Approved, Index R04-R08-IG1 |
| 2 | R04 8 | The file list omits `GA_Reload` and the cooldown, invulnerability and exhausted effects | Added them to the file list Approved, Index R04-R08-IG2 |
| 3 | R03 4 | No cancel for Weapon Charge, so a cancelled draw cannot clear its charge state | Asked R03 for `cancelWeaponCharge()` (A10) Approved, Index R04-R08-IG3 |
| 4 | R03 3.4a, R04 6, R01 3.2 | R03 3.4a and R04 6 give the loading to `GA_Reload`. R01 holds the loaded state (`bLoaded`, `LoadedRounds`) but names no function that writes it | `GA_Reload` calls a PROPOSED R01 function `applyReload` (A10). Asked R01 for it Approved, Index R04-R08-IG4 |
| 5 | R04, R07 | Who moves the character during a Dodge (a dash or roll) is not specified; R07 has no Dodge state | Added a short dash: `dashDistance` on the definition, the movement component reads `Action.Dodge`, R07 adds a Dodge state (A7 step 5). The distance is tuning data and the direction rule is approved as recommended (A7 step 5). Approved, Index R04-R08-IG5 |
| 6 | R04, R11, R07 | Whether Dodge, Block and Reload are refused during `Dialogue.State.Active` is not stated for R04. R07 locks locomotion and R03 gates attack | Added `Dialogue.State.Active` to the blocked column of Dodge, Sprint, Block and Reload, and a tag event that cancels them when a dialogue opens (A6). Approved, Index R04-R08-IG6 |
| 7 | R04 3.1, R03 3.8 | Block's stamina cost: R04 says none specified, R03 says it stays a data value | Fields exist on the definition, default 0 (A9) Approved, Index R04-R08-IG7 |
| 8 | R04 3.3, B07 3.6, B02, B12 | Not stated: Dodge while sprinting or crouching; Block while sprinting; Crouch while incapacitated (not in R04's blocked list, while B02 says normal actions are locked while Restrained); a wounded NPC dodging (B12 keeps NPC Wounded separate). Block while carrying is answered by B07 3.6 (refused) | Followed R04's list for Dodge and for Block while sprinting. Crouch is refused while `Player.State.Incapacitated` and ends when it arrives (A6). Applied B07 3.6 to Block. No tag stops a wounded NPC; B12 grants one if the designer wants it (A13). Approved, Index R04-R08-IG8 |
| 9 | R08 3.3, B03 3.2, 3.3 | Fatigue "multiplies the stamina drain" (B03 3.3) and hunger and thirst tiers reduce regeneration (B03 3.2), but no attribute holds either multiplier | Added `staminaDrainMultiplier` and `staminaRegenMultiplier` (S1) Approved, Index R04-R08-IG9 |
| 10 | R04 7, R13 3.3, B03 3.4 | R04 7 says timed effects are saved as (effect, time left). R13 3.3 narrows it: illness is saved, short timed effects are not. B03 3.4 and its save record store illness as registered sources with time left, not as effects. Two owners may save the same thing | B03 is the single owner of the illness record. R04 saves only a non-illness long effect marked `Effect.Saved`, and its snapshot is empty until one exists (A11). Amend R04 7 and the R13 3.3 row. Approved, Index R04-R08-IG10 |
| 11 | R04 | No Networking, Save or message-delivery sections | Wrote them as PROPOSED in A3, A4, A8 and A11. Sprint's drain is server-driven (A8) Approved, Index R04-R08-IG11 |
| 17 | R04 3.3, R01 3.5, R05 0.1 | No signal is named for a weapon swap cancelling a reload. R01 owns the held item, `Hotbar.Changed` is local on every machine, and R05 is armor only | Added `cancelAction`, called by R01's `HeldItem` component on the server (A6) Approved, Index R04-R08-IG17 |
| 19 | R04 3.3, 6 | 3.3 says a draw cannot begin while dodging; section 6 says Dodge and Weapon Charge cancel each other ("and vice versa") | Followed 3.3: Dodge cancels a draw, and a draw is blocked during a dodge (A6) Approved, Index R04-R08-IG19 |
| 20 | R04 6, R03 3.9, R03 6, Tag Registry | R04 6 says Block covers Melee and Projectile; R03 3.9 says attack damage is Melee, Projectile and Explosion. R03 section 6 and the Tag Registry list no `DamageType.Explosion` (or Debris) | Followed R03 3.9 (A9). Asked R03 and the Registry to add `DamageType.Explosion` Approved, Index R04-R08-IG20 |
| 21 | R04 3.1, R07 3.5, 3.6, 4.2 | R07 does not say how `GA_Sprint`, `GA_Crouch` and `GA_Dodge` drive `E_LocomotionState`, the speed or the move, and lists no cue for Sprint or Crouch | PROPOSED: the movement component reads `Action.Sprint`, `Action.Crouch` and `Action.Dodge`; no cue for Sprint or Crouch (A7 step 5, A8, A12) Approved, Index R04-R08-IG21 |
| 22 | R12 3.6 | The time-skip row for timed effects (B03, R04) is "PROPOSED, OPEN" | Added an `advanceTo` handler that leaves remaining time unchanged (A11) Approved, Index R04-R08-IG22 |
| 23 | B07, B02, R11, R04 3.3 | The specs say the gating tags are "on the Character", "granted", or "on the player", not on the PlayerState ASC where R04 and R08 read them | Asked each owner to add its tag to the ASC as a replicated loose tag (A6 step 3) Approved, Index R04-R08-IG23 |
| 24 | B02 3.2, R04 7 | B02 clears timed effects at a co-op respawn, but R04 names no call for it | Added `clearTimedEffects()`, called by B02 (A11) Approved, Index R04-R08-IG24 |
| 25 | B07 3.6, R04 3.3 | B07 refuses Block while carrying but does not say whether a Block already running ends when an object is picked up | PROPOSED: it ends (A6 step 2) Approved, Index R04-R08-IG25 |
| 31 | Game design, R04 3.1 and 6, R03 3.8, B12 | The specs treat Dodge and Block as player actions (R03 3.8: "the player cannot attack while holding Block"). The plan is that they belong to enemies in version one | The player's loadout leaves them out and enemy loadouts list them. No other spec text changes beyond one line in R04, one in R07, one in R08 and the Index entry. Players are given them for tests with `Awaken.Action.Grant`. Approved, Index R04-R08-IG31. Open: which enemies use them and when the AI triggers them (B12), the Block flag name, and the enemy cost default (A13 step 4) |
| 32 | A7, A10, Doc02 5 | A predicted client that ends a timed ability (Dodge, Reload) on its own timer sends that end to the server, which can cut the server's work short, so a reload would never load | Timed abilities end on the authority only, and the end replicates to the owning client. The client's tag lingers about one round trip longer. PROPOSED, not yet approved |
| 33 | R03 3.10, R08 S2 | The effect context carries the instigator but not the damage-type tag, which is on the effect's asset tags | `onHealthDepleted` receives the context and the asset tags. PROPOSED, not yet approved; change it if R03 differs |
| 34 | A8, Doc00 2.7 | The Sprint drain period is a tuning number | A named constant (0.25 s) in `GE_Cost_Sprint.cpp`, not data. PROPOSED, not yet approved; make it a definition field if the designer wants to tune it |

### Names this guide proposes

| Kind | Names |
| --- | --- |
| Tags | `Action.Block`, `Action.Reload`, `Action.State.DodgeInvulnerable`, `Action.State.SprintExhausted`, `Action.Cooldown.Dodge`, the parents `Action.State` and `Action.Cooldown`, `GameplayCue.Action.Dodge`, `.Block`, `.WeaponCharge`, `.Reload`, `Effect.Saved` (a new root; Doc02 2 says to extend an existing root first, and none fits) |
| Tags (activation failure) | `Ability.ActivateFail.Cooldown`, `.Cost`, `.TagsBlocked`, `.TagsMissing`. They are a new root `Ability` (Doc02 2 says to extend an existing root first; the Index owner confirms). Added in the editor on Oct 25, 2026 and picked in the Gameplay Abilities settings (A4 step 5) |
| Data assets and fields | `DA_ActionDefinition`, `DA_AbilityLoadout`, `DA_ActionInputMap`; on `DA_NPCProfile`: `abilityLoadout`, `canBlock`; on `DA_ActionDefinition`: `dashDistance`; on the PlayerState: `devGrantLoadout`; on `FS_ActionMessage`: `cancelled` |
| Classes and functions | `UActionInputComponent`, `UAbilityLibrary`, `UTimedEffectLibrary`, `UMMC_StaminaCost`, `getDefinition`, `findDefinition`, `endOnAuthority`, `bindGatingEvents`, `grantLoadoutOnce`, `onUnlockGranted`, `grantAction`, `grantNpcLoadout`, `cancelAction`, `cancelWeaponCharge` (a request to Doc R03), `applyReload` (a request to Doc R01), `clearTimedEffects` |
| Dev tools | `Awaken.Action.Grant`, `.Activate`, `.Cancel`, `.List`; debug view `Awaken.Debug.Abilities`; scenario `ActionRace` |

Named by R04 and only written in camelCase here: `isActionAllowed` (R04 3.3), `advanceTo` (R12 3.6 `AdvanceTo`). Also named but not defined by R04 and not yet in the Tag Registry: `Player.State.Incapacitated`. Names owned by the Stats file (`UMMC_StaminaDelta`, `staminaDrainMultiplier`, `staminaRegenMultiplier`, `setStamina`, `Awaken.Player.SetStamina`) are listed there.

### Sources

All content comes from the uploaded Framework v4 package (v4 differs from v2 only in Docs B03, B06, R12, R13, Doc02 and the Tag Registry, and none of those changes alters a statement here): Doc R04 (Ability & Action), Doc00 Constitution, Doc02 Conventions, the Tag Registry and Consistency Audit, and sections of Docs R01, R03, R05, R06, R07, R08, R11, R12, R13, B02, B03, B06, B07, B12, B17, B19 and B22 that this framework touches. Engine API names are from general Gameplay Ability System knowledge and have not been checked against Unreal Engine 5.8; every place marked "verify" needs a check against the 5.8 headers.
