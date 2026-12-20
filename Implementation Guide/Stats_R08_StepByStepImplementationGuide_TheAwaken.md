# Doc R08 Stats Framework: Implementation Guide

Oct 21, 2026 · Framework v4 · Target engine: Unreal Engine 5.8

**Companion file:** `TheAwaken_DocR04_AbilityActionFramework_ImplementationGuide.md` (the Ability & Action guide, steps A1 to A13). This file holds the Stats guide (steps S1 to S10). Both files go to the same agent and must be worked together: Doc R04 and Doc R08 each list the other as a hard dependency, so neither can be finished or tested alone. The Ability System Component (ASC) and `AS_CoreVitals` are the shared foundation. Step IDs starting with `A` are in the Ability & Action file; step IDs starting with `S` are in the Stats file.

**AMENDMENT NOTICE (Oct 19, 2026):** this guide was revised after a review against the Framework v2 specs. The file name does not change (Doc00 7.4). Changes: health-loss refusal now also covers Downed, Restrained, Arriving and scene-lock targets, and Survival Tick damage goes through Combat; depletion fires only from a previous health above 0; maximum-attribute clamps move to `PostAttributeChange`; `UMMC_StaminaCost` moved to the Ability framework; `setStamina` and `setMaxHP` were added; low health also follows illness (Doc R08 4.2); messages are raised only for the local player; the heal source tags are defined; a prerequisites section and gap rows 26 to 30 were added; tests 3, 4, 5 and 7 and the dev tools were reworded. Gaps 10 and 14 were then resolved as approved (Index R04-R08-IG10 and IG14, entries to be assigned): B03 owns the illness record, and stamina is full after a co-op respawn (test 8 added). Then Index R04-R08-IG31: Dodge and Block are enemy abilities in version one, so the player's stamina is spent by Sprint, and the Dodge checks below use a Dodge granted with `Awaken.Action.Grant`.

**PROJECT ALIGNMENT (Oct 21, 2026):** both guides were updated to match the code that now exists in the project (`TheAwaken_R04_R08_Code.zip`). Changes: the Ability & Action framework folder is `AbilityActionFramework`, not `AbilityFramework`, and its file names follow it; the project's `AwakenPlayerState`, `AwakenCharacter` and `AwakenPlayerController` in `GameFrameworkClassTable` are edited, not replaced; the prerequisites are the project's TEMPORARY placeholder files; there is no shared `Common` folder: `LogAwakenStats`, `getRoleName` and `getPlayerId` live in `UStatsLibrary`, and `LogAwakenAbility` lives in `UAbilityLibrary`; messages are broadcast with `UGameplayMessageSubsystem` directly; the base ability file is `GA_AwakenBase`; timed abilities end on the authority; `GetLifetimeReplicatedProps` uses the parameter name `OutLifetimeProps`, which the replication macros need. Parts that have no code yet are marked **Not written yet**.

**IMPLEMENTATION STATUS (Oct 25, 2026):** the code of both guides is in the project, builds in Unreal Engine 5.8 and ran on a listen server with one client. Joint checkpoints J1 and J2 passed (J2 from the console); J3 has not been run. The section "Implementation status" below lists every step, and the open work is in `TODO_Readme.md`.

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `AS_CoreVitals` replication | `currentHP`, `maxHP`, `currentStamina`, `maxStamina` are `COND_OwnerOnly` (also for NPCs). Life state is unchanged and still goes to everyone. | D4 |
| `AS_CoreVitals` HP change | `reevaluate` (low-health tag) runs before `raiseHPChanged`; the regen component is cached. `StatsLibrary::refreshAfterRestore` uses the same order. | SIM-CAM-001, FIX-19 |
| `UVitalsRegenComponent` | The survival meter component is found once and cached (`findSurvival`). | FIX-19 (OPT-STA-002) |
| `UVitalsSaveParticipant` (new) | Save key `Vitals.Character`. Record `FS_VitalsSaveRecord {stats, timedEffects}`; Downed HP via `getHealthForCapture`; restore timed effects first, then stats. Lives on the PlayerState. | K9 |
| `UStatsArmorSink` (new, `StatsFramework/StatsArmorSink.h`) | The real `IBPI_ArmorStatsSink`: writes the worn armor total to `AggregatedArmor` (`UStatsLibrary::applyArmorAggregate`, host only). `UEquipmentServices` registers it instead of its stub. Display only. Tests `Awaken.Stats.StaminaMultiplierClamp`, `Awaken.Stats.ArmorAggregate`. | K16, SIM-TEST-003 |

---
**AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** Optimization decision D4 (card FIX-16, OPT-STA-001) changed replication, and the code grew in four places this guide does not describe. What changed in this guide, and nothing else:

1. **Health and stamina replicate to their owner only (`COND_OwnerOnly`).** That means `currentHP`, `maxHP`, `currentStamina`, `maxStamina` (the two stamina multipliers already were owner only). Spec R08 7 said "to everyone"; it is amended to match the code. No widget shows another player's stats. Life state (alive, downed, dead) is a separate value in the life component and still goes to everyone. If a later screen shows a teammate's health, send a coarse byte for it instead of turning the attribute back to `COND_None`.
2. **The survival meter component is found once (FIX-19)** instead of with `FindComponentByClass` on every health or stamina write.
3. **The low-health tag is settled before `Stats.HPChanged` goes out (SIM-CAM-001).** Before, the host and offline camera effect was one change late.
4. **Not changed:** the attribute set, the accessors, the health-loss refusal, regeneration, the messages, the data asset.
5. **Not yet written into this guide** (the code has them): `UVitalsSaveParticipant` (health, stamina, stats and timed effects are saved, restore row `P5b`, K9), the real armor sink (`StatsArmorSink`, K16), `StatsTests` (the first automated tests of this framework, SIM-TEST-003) and the `GE_Modify*` effects. Read those files for them until this guide is extended.

## Implementation status (Oct 25, 2026)

This section is the same in both guide files. It records what is built and checked in the project. What is still open is in `TODO_Readme.md`.

**Legend.** **Done**: written and checked in a play session. **Written**: the C++ is in the project and builds, but no check has exercised it yet. **Editor pending**: needs assets or Blueprint settings. **Not written yet**: no code.

**Overall.** The code builds in Unreal Engine 5.8 and ran on a listen server with one client. J1 and J2 passed (J2 from the console). J3 has not been run. Two defects found during the checks were fixed (see "Fixed during testing").

### Ability & Action (steps A1 to A13)

| Step | Status | Notes |
| --- | --- | --- |
| A1 Module skeleton, tags, log categories | Done | The project builds with it |
| A2 Action data assets | Done | Six `DA_Action_*` assets (Sprint, Crouch, Weapon Charge, Reload, Dodge, Block) and two loadouts: the player's (Sprint, Crouch, Weapon Charge, Reload) and one with Dodge and Block, used as `devGrantLoadout` and later for enemies. The data check on an empty `actionTag` has not been confirmed |
| A3 ASC on the PlayerState and the NPC pawn | Done for the PlayerState | Steps 6 and 7 done (loadouts set on the PlayerState Blueprint, replication of activation-owned tags on). J1 passed. The NPC pawn part is Not written yet (`NPC_Base` is empty) |
| A4 Base ability class | Done | Failure callback logs `activation refused: <ability>, reason <tag>`; failure tags set (A4 step 5) |
| A5 Grant abilities and bind input by tag | Granting Done, input Editor pending | Granting from data and `Awaken.Action.Grant` work. The Enhanced Input Actions, `DA_ActionInputMap` and `inputMap` on the controller Blueprint are not created. `onUnlockGranted` is not bound to `Progression.UnlockGranted` (Doc R06) |
| A6 Gating table | Written | The Sprint exhaustion latch refusal was checked (`Ability.ActivateFail.TagsBlocked`). The other gates (dialogue, carrying, incapacitated, held item) have not been exercised |
| A7 Dodge | Done (console) | Cost refusal, cost taken and cooldown refusal checked. The dash movement and the invulnerability window against attack damage are not checked (the second needs Combat) |
| A8 Sprint | Done on the server's own player | Drain, exhaustion latch, refusal while latched and clearing above the restart threshold checked. With a real key press on a client: waits for A5 |
| A9 Crouch and Block | Crouch Done, Block Written | Crouch activates and its `Action.Crouch` tag reaches the client. Block has not been exercised |
| A10 Weapon Charge and Reload | Written | Not exercised. They call TEMPORARY Combat and Held Item placeholders |
| A11 Timed effects, tier debuffs, temporary modifiers | Written | Not exercised. `advanceTo` is not bound to `Time.SkipAnnounced`; Doc B02 does not call `clearTimedEffects()` yet |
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
| S9 Save, sleep and respawn | Respawn Done, Save and sleep Not written yet | After `debugRespawn` the new pawn has no `Action.*` tag (J1). Nothing calls `getSnapshotForSave`, `restoreFromSnapshot` or `regenerateToCap` yet; the Save participant and the `OnSuccessfulSleep` call are missing |
| S10 Messages and tags | Written | Not exercised: no listener (HUD) exists yet |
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
| Stamina pool | S1, S2, S3 | Dodge and Sprint spend it through cost GameplayEffects (A7, A8); in version one the player has Sprint only, because Dodge is an enemy ability (Index R04-R08-IG31) |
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
9. **A6 to A8**: gating table, Dodge, Sprint. **J2:** Dodge and Sprint spend stamina, are refused when it is too low, and Sprint latches off at zero. Dodge is not in the player's loadout (Index R04-R08-IG31): grant it for this check with `Awaken.Action.Grant Action.Dodge`.
10. **A9, A10**: Crouch, Block, Weapon Charge, Reload.
11. **S4 to S6**: armor, health regeneration, low-health state, and the contracts with Combat, Survival Tick, Equipment and Items. **J3:** a hit passes dodge and block checks, reaches `modifyHP` once, and a lethal hit raises `OnHealthDepleted`. J3 needs the real Combat damage order (Doc R03 3.7, steps 1 to 9); with only a stub it checks the Stats half.
12. **A11, A12, A13 and S7 to S9**: timed effects, cues, NPC reuse, NPC stats, networking, save.
13. **Dev Tools and Testing** for each framework, then the two-player check.

## How this guide is written

- **Code style.** Every sample follows Doc02 section 20: camelCase variables and functions, no `b` prefix on booleans, `){` on one line, `}` alone, `}else{` joined, braces always. The specs write `ModifyHP` and `IsActionAllowed`; here they are `modifyHP` and `isActionAllowed`, as section 20.1 requires. Engine-defined names (`ActivateAbility`, `PostGameplayEffectExecute`, GAS accessor macros) keep their exact spelling under section 20.5.
- **PROPOSED names.** The specs do not name every tag, asset or field this work needs. Anything this guide names that a spec does not is marked PROPOSED, and the final section of this file lists the ones that belong to it, because Constitution 2.6 says a proposed default must also be logged in the Index.
- **Built and run.** The code in the project builds in Unreal Engine 5.8 and ran in the J1 and J2 checks (Oct 25, 2026), after the fixes listed under "Implementation status". Calls that those checks did not exercise were not individually verified against the 5.8 headers. The code in `TheAwaken_R04_R08_Code.zip` was first checked only for balanced braces and include paths.
- **Authority.** All state changes run on the authority (offline: local; co-op: host). Clients send intent only (Doc00 5.2).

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

## Stats implementation guide

Doc R08 owns current and maximum health, current and maximum stamina (with regeneration), and the aggregated armor value that Equipment pushes in. It does not own Hunger, Thirst, Fatigue or Illness (Doc B03), the stacking and duration of temporary modifiers (GameplayEffects, Part 1), or any weapon damage number (those live on the weapon item, including the always-available Unarmed entry, Doc R01). The character has no baseline attack stats and critical hits do not exist, so add no attribute for either. Maximum health is a fixed 100.

### S1. The attribute set `AS_CoreVitals`

**Requires A1** (module, tags and the Stats folders). Joint checkpoint J1 follows A3.

1. Create `UAS_CoreVitals` as a `UAttributeSet`. Attributes from R08 5 and 10: `currentHP`, `maxHP`, `currentStamina`, `maxStamina`, `aggregatedArmor`.
2. Add three attributes the specs need but do not list (all PROPOSED, see the open items):
   - `incomingHP`: a meta attribute that is never replicated and always read back to 0. It is the "one meta-attribute" through which health goes down (R03 3.7 step 6).
   - `staminaDrainMultiplier` and `staminaRegenMultiplier`, base value 1.0. R08 3.3 and B03 3.3 say Fatigue multiplies the stamina drain "on Stamina's existing drain calculation", and B03 3.2 says hunger and thirst tiers reduce regeneration, but no spec says where either multiplier lives (gap 9).
3. Write the accessors by hand in camelCase (`getCurrentHP()`, `setCurrentHP()`) instead of the GAS accessor macro. The macro would generate `GetcurrentHP()`, which breaks Doc02 20.1. Doc02 20.5 permits macro-generated names, so this is a style choice; confirm it with the designer.
4. Replication (amended Dec 18, 2026, D4): health and stamina (current and max) **and** the multipliers replicate to the owner only (`COND_OwnerOnly`). The owner needs the multipliers to predict stamina costs; nobody else needs any of these values. `aggregatedArmor` is not replicated: Combat reads it on the authority. R08 does not say; this is PROPOSED.
5. Create `DA_CoreVitalsDefinition` (name PROPOSED), a data asset for the base values: `maxHP` (100), `maxStamina`, `staminaRegenPerSecond`, `healthRegenPerSecond`, `regenTickSeconds`, and the percentages `naturalRegenCapPercent` (50), `hungryThirstyRegenCapPercent` (30), `bloodRegenCapPercent` (20), `lowHealthPercent` (20). The rates are data (R08 3.5); the percentages are the designer-confirmed values and stay data too (Doc00 2.7).
6. At world creation, health and stamina start full (R08, Index A106 S3-F15).

```cpp
UCLASS()
class UAS_CoreVitals : public UAttributeSet{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_currentHP)
    FGameplayAttributeData currentHP;
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_maxHP)
    FGameplayAttributeData maxHP;
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_currentStamina)
    FGameplayAttributeData currentStamina;
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_maxStamina)
    FGameplayAttributeData maxStamina;
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_staminaDrainMultiplier)
    FGameplayAttributeData staminaDrainMultiplier;
    UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_staminaRegenMultiplier)
    FGameplayAttributeData staminaRegenMultiplier;
    UPROPERTY(BlueprintReadOnly)
    FGameplayAttributeData aggregatedArmor;
    UPROPERTY(BlueprintReadOnly)
    FGameplayAttributeData incomingHP;

    UPROPERTY()
    TObjectPtr<UDA_CoreVitalsDefinition> definition;

    // Server only. An Essential NPC stops at the health floor (S7 step 4).
    bool essential = false;

    float getCurrentHP() const{
        return currentHP.GetCurrentValue();
    }
    float getMaxHP() const{
        return maxHP.GetCurrentValue();
    }
    float getCurrentStamina() const{
        return currentStamina.GetCurrentValue();
    }
    float getMaxStamina() const{
        return maxStamina.GetCurrentValue();
    }
    static FGameplayAttribute currentHPAttribute(){
        return FGameplayAttribute(FindFieldChecked<FProperty>(UAS_CoreVitals::StaticClass(), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentHP)));
    }
    static FGameplayAttribute currentStaminaAttribute(){
        return FGameplayAttribute(FindFieldChecked<FProperty>(UAS_CoreVitals::StaticClass(), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentStamina)));
    }

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& data) override;
    virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& data) override;
    virtual void PostAttributeChange(const FGameplayAttribute& attribute, float oldValue, float newValue) override;

    UFUNCTION()
    void OnRep_currentHP(const FGameplayAttributeData& oldValue);
};

void UAS_CoreVitals::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // D4 (FIX-16, OPT-STA-001): health and stamina go to their owner only. Life state is a separate value and still goes to everyone.
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, currentHP, COND_OwnerOnly, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, maxHP, COND_OwnerOnly, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, currentStamina, COND_OwnerOnly, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, maxStamina, COND_OwnerOnly, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, staminaDrainMultiplier, COND_OwnerOnly, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UAS_CoreVitals, staminaRegenMultiplier, COND_OwnerOnly, REPNOTIFY_Always);
}

void UAS_CoreVitals::OnRep_currentHP(const FGameplayAttributeData& oldValue){
    GAMEPLAYATTRIBUTE_REPNOTIFY(UAS_CoreVitals, currentHP, oldValue);
}
```

The sample shows one `OnRep` function. Repeat its shape for the other five. Declare the rest of the static attribute functions in the same shape as the two shown: `maxHPAttribute()`, `maxStaminaAttribute()`, `incomingHPAttribute()`, `staminaDrainMultiplierAttribute()` and `staminaRegenMultiplierAttribute()`. `GetLifetimeReplicatedProps`, `PreGameplayEffectExecute`, `PostGameplayEffectExecute`, `PostAttributeChange`, `OnRep_` and the `DOREPLIFETIME` macros are engine names that keep their spelling (Doc02 20.5). The parameter of `GetLifetimeReplicatedProps` must be called `OutLifetimeProps`, because the `DOREPLIFETIME` macros use that exact name. The project's `AS_CoreVitals.h` and `.cpp` were TEMPORARY empty classes; this code replaces them. The class also holds `essential`, `initializeFromDefinition`, `initializeNpc`, and the message helpers `raiseHPChanged`, `raiseStaminaChanged` and `isLocalPlayerTarget` (S10). Every attribute has a `get...()` and a static `...Attribute()`.

7. Register the attribute set. On the PlayerState it is a default subobject (A3). For an NPC it is a default subobject of the pawn (S7).
8. Initialise from `DA_CoreVitalsDefinition` on the server when the ASC is set up: `initializeFromDefinition(definition)` sets `definition`, `maxHP`, `maxStamina`, both multipliers to 1.0, and then the current values to their maximums, all with `SetNumericAttributeBase`, the maxima first. `AAwakenPlayerState::BeginPlay` calls it on the authority. Set `coreVitalsDefinition` on the PlayerState Blueprint.
9. The three hooks and what each one is for: `PreGameplayEffectExecute` refuses health loss (S2 step 4); `PostGameplayEffectExecute` handles instant and periodic writes (S2 step 5, S3 step 4); `PostAttributeChange` clamps when a duration or infinite effect changes a maximum, because those effects never call the execute hooks (S3 step 4).

**Done when (J1, with A3):** a listen server and one client show the same `currentHP`, `currentStamina`, `maxHP` and `maxStamina` through `showdebug abilitysystem`; with a second client, it sees the first client's values too.

### S2. One entry point for every health change

R08 3.4: every health change goes through `modifyHP(delta, sourceTag)`. R03 3.7 step 6: this is the only place health goes down. Health detection of zero happens inside the attribute hook, so a periodic effect such as starvation cannot skip it. **Requires S1 and the Combat stub or the real Combat component (see Prerequisites).** `modifyStamina` is declared here and finished in S3.

1. Sign convention: a negative `delta` is damage, a positive one is healing (R01 calls it with a positive amount, R08 3.5). `sourceTag` is a `DamageType.*` tag for damage. For a heal it is one of the PROPOSED tags `Stats.Source.Medicine`, `Stats.Source.Regeneration`, `Stats.Source.Sleep` or `Stats.Source.Respawn` (R08 5 does not define the vocabulary, gap 29).
2. Create `GE_ModifyHP`, an instant effect that runs `UExecCalc_ModifyHP`. The calculation reads a set-by-caller value named `delta` and outputs it as an additive change to `incomingHP`. R08 5 asks for an execution calculation. Its only job here is to forward the value into the meta attribute.
3. Create the entry function. R08 gives it two parameters. R03 3.7 also requires every health-reducing effect to name its instigator in the effect context, so add it as a third. Put it on a Blueprint function library, `UStatsLibrary` (name PROPOSED). The library also holds the helpers `getAbilitySystem`, `getVitals`, `getVitalsOwner`, `findCombatComponent` (it looks on the ASC owner first and then on the owner's pawn, because Combat lives on the Character), `getRoleName` and `getPlayerId`, and the log category `LogAwakenStats`. Both frameworks use the last three in their log lines.

```cpp
void UStatsLibrary::modifyHP(AActor* target, float delta, const FGameplayTag& sourceTag, AActor* instigator){
    UAbilitySystemComponent* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(target);
    if(asc == nullptr || !asc->GetOwner()->HasAuthority()){
        return;
    }
    FGameplayEffectContextHandle context = asc->MakeEffectContext();
    context.AddInstigator(instigator, instigator);
    FGameplayEffectSpecHandle spec = asc->MakeOutgoingSpec(UGE_ModifyHP::StaticClass(), 1.0f, context);
    spec.Data->AddDynamicAssetTag(sourceTag);
    spec.Data->SetSetByCallerMagnitude(FName("delta"), delta);
    asc->ApplyGameplayEffectSpecToSelf(*spec.Data.Get());
}
```

4. `PreGameplayEffectExecute`: if the effect targets `incomingHP` and the value is negative, return false when the target has `Dialogue.State.Active`, has `Player.State.Incapacitated`, or already has `currentHP` at 0. `Player.State.Incapacitated` covers Downed, Restrained, Arriving and a scene lock (B02 3.5; R03 3.7 step 1 and amendment A87: no damage from any source). Health loss from every source is refused during a dialogue, with no exceptions (R08 3.4, R11 3.5). The hunger and thirst meters keep running. The `Awaken.Player.God` dev flag is a loose tag, `Stats.Dev.God` (PROPOSED, gap 35), that the command adds and removes on the target's ASC; the hook checks it first. Survival Tick damage enters through Combat's `ApplyDamage` (S6, R03 1.2 and 3.7), and Combat's step 1 refuses the hit first; this check is the safety net for any direct caller (gap 26). The gating tags are read from the PlayerState's ASC (gap 23).
5. `PostGameplayEffectExecute`: when `incomingHP` was the changed attribute, in this order:
   1. Read `incomingHP`, set it back to 0, remember `currentHP` as `previousHP`, compute `previousHP` plus the change.
   2. Clamp to 0 and `maxHP`.
   3. Peaceful floor: if the target is a player and Doc B13 says the player cannot die, raise the result to B13's `HealthFloor` (1 of 100). The code reads `UDifficultySubsystem::canPlayerDie` and `getHealthFloor` (TEMPORARY until B13 is built). The same floor applies to a friendly NPC with the `Essential` flag (R03 3.7 step 7, B12 3.21). Wildlife is not floored.
   4. Write `currentHP`.
   5. If the change was a loss, `previousHP` was above 0, and the result is 0, call `onHealthDepleted` on the target's `UCombatComponent`, passing the effect context (which carries the instigator) and the effect's asset tags (which carry the damage-type tag, R03 3.10; gap 33). Combat sends `Combat.HPDepleted` and later `Combat.Death`; Stats sends no death event of its own.
   6. Raise `Stats.HPChanged` (S10) and refresh the low-health tag (S5). The hook does the second through `reevaluate()` on the owner's `UVitalsRegenComponent`. The message's `sourceTag` is the first `DamageType.*` or `Stats.Source.*` tag among the effect's asset tags.
6. `PostGameplayEffectExecute`: if the changed attribute is `currentHP` itself, an effect broke the authoring rule of A11. Write a Warning to `LogAwakenStats` with the effect's name, clamp `currentHP` to 0 and `maxHP`, and do nothing else. The drain is not a health change that can deplete: fix the effect.
7. In co-op, zero health means Downed and not death (Doc B02 3.5). Stats reports depletion once and leaves `currentHP` at 0. B02 3.5 says a Downed player is held at 1 HP: B02 raises it with `modifyHP(+1, Stats.Source.Respawn, ...)` when it enters Downed (gap 27). Do not clamp to 1 here, because the depletion check needs to see 0.
8. Never write `currentHP` directly from another framework. The only direct writes allowed are initialisation (S1) and save restore (S9).

**Done when (J3 part):** a periodic starvation effect that drains health to 0 calls `onHealthDepleted` exactly once with `DamageType.Starvation`, and a further tick while health is still 0 calls it no more; the same drain during a dialogue, or on a Downed player, changes nothing; on Peaceful, health stops at 1 and `onHealthDepleted` is never called for the player.

### S3. Stamina: cost, drain, regeneration and maximum

One stamina pool, spent by Sprint and Dodge (an enemy ability in version one, Index R04-R08-IG31) and drained faster by Fatigue's worst tiers (R08 3.3). No other action has its own pool. **Requires S1; A7 and A8 need this step.**

1. `UMMC_StaminaDelta` (a magnitude calculation): takes the set-by-caller `delta`, captures `staminaDrainMultiplier` and `staminaRegenMultiplier` from the target, and returns `delta` times the drain multiplier if negative, or the regeneration multiplier if positive. Its constructor adds the two capture definitions (target, not snapshotted), the same way `UMMC_StaminaCost` does in A7.
2. The cost calculation `UMMC_StaminaCost` is built in the Ability framework (A7), not here, so that Stats does not depend on `UDA_ActionDefinition`. It captures `staminaDrainMultiplier` from the attribute set of S1.

```cpp
float UMMC_StaminaDelta::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& spec) const{
    const float delta = spec.GetSetByCallerMagnitude(FName("delta"), false, 0.0f);
    FAggregatorEvaluateParameters params;
    params.SourceTags = spec.CapturedSourceTags.GetAggregatedTags();
    params.TargetTags = spec.CapturedTargetTags.GetAggregatedTags();
    float drainMultiplier = 1.0f;
    float regenMultiplier = 1.0f;
    GetCapturedAttributeMagnitude(drainDefinition, spec, params, drainMultiplier);
    GetCapturedAttributeMagnitude(regenDefinition, spec, params, regenMultiplier);
    if(delta < 0.0f){
        return delta * drainMultiplier;
    }
    return delta * regenMultiplier;
}
```

3. `GE_ModifyStamina`: an instant effect with one modifier on `currentStamina`, additive, using `UMMC_StaminaDelta`. Add `modifyStamina(target, delta, sourceTag)` to `UStatsLibrary` in the same way as `modifyHP`, server only. R08 5 and 10 ask for execution calculations behind both functions; stamina uses a modifier instead, because the engine's cost check (A7) only understands modifiers (gap 30).
4. Clamps. Two hooks are needed, because the two kinds of change reach different hooks:
   - `PostGameplayEffectExecute` for `currentStamina` (instant and periodic writes): clamp to 0 and `maxStamina`, raise `Stats.StaminaChanged`, then start or stop regeneration (step 7). An instant write to `maxStamina` or `maxHP` also clamps the current value there.
   - `PostAttributeChange` for `maxStamina` and `maxHP`: a tier debuff is an infinite effect, and infinite and duration effects change an attribute without calling the execute hooks. When a maximum drops below the current value, write the current value down to the new maximum (sample below). Verify in 5.8 that this hook fires for modifier changes from duration and infinite effects.

```cpp
void UAS_CoreVitals::PostAttributeChange(const FGameplayAttribute& attribute, float oldValue, float newValue){
    Super::PostAttributeChange(attribute, oldValue, newValue);
    UAbilitySystemComponent* asc = GetOwningAbilitySystemComponent();
    if(asc == nullptr || !asc->GetOwner()->HasAuthority()){
        return;
    }
    if(attribute == maxStaminaAttribute() && getCurrentStamina() > newValue){
        asc->SetNumericAttributeBase(currentStaminaAttribute(), newValue);
    }
    if(attribute == maxHPAttribute() && getCurrentHP() > newValue){
        asc->SetNumericAttributeBase(currentHPAttribute(), newValue);
    }
}
```

5. Maximum stamina comes from `DA_CoreVitalsDefinition` and is lowered by timed effects such as the worst Fatigue tiers (R08 8, B03). Those effects are written under the rules in A11 (additive modifier on `maxStamina`).
6. Add `setStamina(target, value)` (Command, PROPOSED), server only. It writes the base value of `currentStamina`, clamped to 0 and `maxStamina`, and raises the message. It skips the multipliers on purpose, so a dev command and a test can set an exact value. Gameplay never calls it, except B02 for the full refill after a co-op respawn (S9); everything else uses `modifyStamina`.
7. Regeneration is a server-side timer on a small component, `UVitalsRegenComponent` (name PROPOSED), not a per-frame check (Doc02 5). It is a default subobject of the PlayerState (`VitalsRegen`), next to the ASC, and binds the tag events for `Action.Sprint` and `Stats.State.MedicineActive` in `BeginPlay` on the server. The tick length is `regenTickSeconds` in `DA_CoreVitalsDefinition`. It starts when `currentStamina` is below `maxStamina` and stops when full, and while the player has `Action.Sprint` it is paused. Each tick calls `modifyStamina(+staminaRegenPerSecond × tickSeconds, ...)`, so the regeneration multiplier applies automatically. Re-evaluate when `currentStamina` changes, and when `Action.Sprint` is added or removed.
8. Stamina checks for Dodge and Sprint are the engine's cost check (A7) and `getCurrentStamina()` (A8). Stats does not duplicate them.

**Done when (J2):** with the drain multiplier set to 2, a Dodge (granted to the player for the test, Index R04-R08-IG31) costs twice its base cost; with the regeneration multiplier at 0.5, stamina refills at half speed; lowering `maxStamina` below the current value with a duration effect clamps the current value, and so does an instant write.

### S4. Armor aggregate

Doc R05 computes the aggregated armor of everything worn and pushes it in on every equip and unequip. Stats only holds the number. **Requires S1.**

1. Add `applyArmorAggregate(target, totalArmorValue)` to `UStatsLibrary` (Command, server only). It sets the base value of `aggregatedArmor` with `SetNumericAttributeBase`.
2. A temporary armor bonus from a GameplayEffect stacks on top of that base, because GAS keeps base and modified values apart.
3. Do not save armor. Equipment recomputes it on load and pushes it again (Doc02 9: derived values are not stored). R05 describes the push as a modifier; R08 describes a command. The base-value write satisfies both.
4. Combat reads the target's armor from this attribute for players and NPCs alike (R08, review R08-02), and applies the armor arithmetic itself (R03 3.7 step 4). Stats never subtracts armor from damage.

**Done when:** equipping and unequipping armor changes `aggregatedArmor` on the server, and Combat's next hit uses the new value.

### S5. Healing, regeneration and the low-health state

R08 3.5. All amounts and rates are data. **Requires S2, and Doc B03's three queries.**

1. **Healing.** Medicine calls `modifyHP(+amount, Stats.Source.Medicine)` (R01 3.9). It is never limited by the regeneration cap.
2. **Regeneration cap.** Add `getRegenCap()` (Query) to `UVitalsRegenComponent`. R08 names it `GetRegenCap(Player)`. It returns the lowest limit that applies, as a percent of maximum health: the natural limit (50), the hungry-or-thirsty limit (30, from B03's `isHungryOrThirsty()`), the blood limit (20, from B03's `hasBlood()`). Which hunger or thirst tier counts is B03 data (`HealthRegenLimitTierIndex`); Stats never reads meters or tiers itself.
   `getRegenCapWithSource(FName&)` returns the same number and also says which limit applies (`Natural`, `HungryOrThirsty` or `Blood`), for the dump command.
3. **What a limit does.** It only stops regeneration. It never lowers health already above it, and medicine ignores it.

```cpp
float UVitalsRegenComponent::getRegenCap() const{
    float cap = definition->naturalRegenCapPercent;
    if(survival->isHungryOrThirsty()){
        cap = FMath::Min(cap, definition->hungryThirstyRegenCapPercent);
    }
    if(survival->hasBlood()){
        cap = FMath::Min(cap, definition->bloodRegenCapPercent);
    }
    return cap;
}
```

4. **Who regenerates.** Players only, on the server, when all are true: health is above 0; the player is not Downed (no regeneration while Downed, but it continues while Restrained, R08 item 31 d); B03's `isIll()` is false; no medicine effect is running (a player counts as having taken medicine while the medicine's own timed effect runs, item 31 b); health is below the cap. For the medicine rule, the medicine effect must grant a tag. The name `Stats.State.MedicineActive` is PROPOSED, and the rule goes into the A11 authoring list for R01's medicine effects. Read the Downed state from Doc B02's life state (`E_PlayerLifeState.Downed`). Until B02 exists the PlayerState holds a TEMPORARY `lifeState` with `getLifeState()` and `setLifeState()`, and `setLifeState` re-evaluates regeneration.
5. **How it runs.** The same server timer component as stamina (S3). Each tick calls `modifyHP(min(rate × tickSeconds, capHP minus currentHP), T_Stats_Source_Regeneration)`. `Stats.Source.Regeneration` is PROPOSED (S2 step 1 lists the vocabulary). Start the timer when the player becomes eligible and stop it when not. Re-evaluate on events only, never by polling: a change of `currentHP`, a `Survival.Meter.TierChanged` message, a change of the blood amount, the medicine tag appearing or disappearing, and a life-state change. In the code the component binds the two tag events itself, and the attribute hook calls `reevaluate()` after every `currentHP` and `currentStamina` change. It does not listen for `Survival.Meter.TierChanged`: B03 must call `UVitalsRegenComponent::reevaluate()` on a tier change, a blood change and an Illness change. The survival queries come from the `USurvivalMeterComponent` on the PlayerState.
6. **Low-health state.** The state is on when `currentHP` is at or below `lowHealthPercent` of `maxHP` (20 percent confirmed; "at or below" is PROPOSED), or when B03's `isIll()` is true. R08 4.2 says illness alone triggers the state, and B03 3.8 defines `isIll()` as the Illness meter above its lowest tier. Add the tag `Stats.State.LowHealth` as a replicated loose tag and remove it when neither condition holds. In 5.8 `AddReplicatedLooseGameplayTag` and `RemoveReplicatedLooseGameplayTag` do not exist on `UAbilitySystemComponent` (error C2039). Add with `AddLooseGameplayTag` plus `AddMinimalReplicationGameplayTag`, and remove with `RemoveLooseGameplayTag` plus `RemoveMinimalReplicationGameplayTag` (the ASC is in Mixed mode). Doc R07 (slower movement), Doc B04 (the about-to-die screen) and the heavy-breathing audio read the tag. Run this refresh after every `currentHP` change, after a restore, and on `Survival.Meter.TierChanged`. It runs on the server only: replicated loose tags are added on the authority, and the tag replicates to clients. The hook of S2 calls it through the owner's `UVitalsRegenComponent`.
7. **A consequence to know about.** With blood on the player, the regeneration cap (20) equals the low-health threshold (20). A bloody player stops regenerating at the threshold and stays in the low-health state until washed. The designer confirmed this is intended, to push players to wash (item 31 c).

```cpp
void UVitalsRegenComponent::refreshLowHealthTag(){
    if(!GetOwner()->HasAuthority()){
        return;
    }
    const UAS_CoreVitals* vitals = abilitySystem->GetSet<UAS_CoreVitals>();
    const float threshold = definition->lowHealthPercent * 0.01f * vitals->getMaxHP();
    const bool isLow = vitals->getCurrentHP() <= threshold || survival->isIll();
    const bool hasTag = abilitySystem->HasMatchingGameplayTag(T_Stats_State_LowHealth);
    if(isLow && !hasTag){
        abilitySystem->AddLooseGameplayTag(T_Stats_State_LowHealth);
        abilitySystem->AddMinimalReplicationGameplayTag(T_Stats_State_LowHealth);
    }else if(!isLow && hasTag){
        abilitySystem->RemoveLooseGameplayTag(T_Stats_State_LowHealth);
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Stats_State_LowHealth);
    }
}
```

**Done when:** a player at 20 of 100 health has the tag and one at 21 does not; an ill player at full health has the tag and loses it when the Illness meter returns to its lowest tier; with blood on the player, regeneration stops at 20 and the tag stays until the blood is washed; with the medicine effect running, natural regeneration is off.

### S6. Contracts with the other frameworks

Stats is called by many frameworks. Check each row once, in the order the frameworks are built.

| Framework | Calls Stats | Stats calls it | What must be true |
| --- | --- | --- | --- |
| Combat (R03) | `modifyHP` at step 6 of the damage order; reads `aggregatedArmor` | `onHealthDepleted` from the hook | Combat has applied steps 1 to 5 first. The enemy damage multiplier is applied once, by Combat, and never in Stats |
| Survival Tick (B03) | Combat's `ApplyDamage` for worst-tier drain, with a `DamageType.*` tag; Combat ends in `modifyHP` (R03 1.2, 3.7; B03 3.2) | `isHungryOrThirsty()`, `hasBlood()`, `isIll()` | Fatigue tiers are GameplayEffects on the multiplier attributes (A11). Combat's step 1 refuses drain during a dialogue and on Downed, Restrained and scene-lock targets; the Stats hook repeats that refusal as a safety net. R08 3.4 lists drains under `ModifyHP` directly (gap 26) |
| Equipment (R05) | `applyArmorAggregate` | none | Called on every equip and unequip |
| Items (R01) | `modifyHP` with a positive delta and `Stats.Source.Medicine` for medicine | none | The Unarmed weapon entry lives in R01, so Stats holds no attack attributes |
| Difficulty (B13) | none | `canPlayerDie()`, `HealthFloor` | Floor of 1 point; health never reaches 0 for the player on Peaceful |
| Checkpoint and Respawn (B02) | `modifyHP` with `Stats.Source.Respawn` to set health after a respawn and to hold a Downed player at 1; `setStamina` to refill stamina after a respawn | life state | `RespawnHealthPercent` and `DownedRevivePercent` are B02's data |
| Time and Sleep (R12, B03) | `regenerateToCap` after a successful sleep (S9) | none | Called after the sleep cost is applied |
| UI, Camera, Movement (B17, B04, R07) | none | none | They read the messages and the low-health tag only |

### S7. NPC stats

R08 amendment R08-02: an NPC gets the same `AS_CoreVitals` class on the pawn (decision D5), with Minimal replication. Combat then reads an NPC's armor and health exactly as it reads a player's.

1. Create the attribute set as a default subobject of the NPC pawn base class and call `InitAbilityActorInfo(this, this)` as in A13. **Not written yet:** the NPC pawn base (`NPC_Base`, Doc B12) is an empty placeholder, so no pawn creates the attribute set yet.
2. Initialise `maxHP` and `aggregatedArmor` from fields of `DA_NPCProfile` (Doc B12 8.1). R08 says the field names are PROPOSED. Use `maxHP` and `armor`. Add `usesStamina`, also PROPOSED, because whether an NPC uses stamina is a profile choice. `UStatsLibrary::initializeNpcVitals(npc, profile)` does this on the server: `maxHP` is the profile's value times `UDifficultySubsystem::getEnemyHealthMultiplier` (step 3), armor comes from the profile, stamina is `vitalsDefinition->maxStamina` only when `usesStamina` is true (otherwise 0), and `essential` is set on the attribute set. The profile file is a TEMPORARY `DA_NPCProfile.h`.
3. The enemy health multiplier of the current difficulty (B13 3.6, for example 1.5 on Hard) scales `maxHP` at spawn. B12 and R14 read that value; Stats takes the product as the maximum. Never apply the enemy damage multiplier here. B13 3.5 says a live difficulty change is applied by B12 and R14 (`Difficulty.Changed`). If they rescale living enemies, they call `setMaxHP(target, value)` (Command, PROPOSED), which sets `maxHP` and keeps the health fraction. Stats does not listen to the message itself.
4. Peaceful: the floor applies to players and Essential NPCs only. An NPC with the `Essential` flag stops at 1 health (B12 3.21). Recovery of an Essential NPC is B12's job. Wildlife can die on Peaceful.
5. Do not run health regeneration for NPCs. R08 3.5 describes the player only.

**Done when:** a spawned enemy has the profile's health and armor times the difficulty multiplier, an Essential NPC stops at 1, and an ordinary NPC dies at 0 on every difficulty.

### S8. Networking

All state-changing code runs on the authority; clients send intent (Doc00 5.2).

1. `modifyHP`, `modifyStamina` and `applyArmorAggregate` return at once on a machine without authority. A client cannot change its own health. The refusal is logged at Warning with the machine role.
2. Health and stamina replicate to all clients, so a teammate's state is visible (R08 7). This is the same reasoning as carry pose and armor visuals (Doc02 8).
3. A one-time stamina cost (Dodge) is predicted on the owning client by the ability (A4) and confirmed by the server. Sprint's periodic drain is not predicted (GAS does not predict periodic effects, A8); it reaches the client by replication. The replicated value reconciles any difference. Health is never predicted: damage is resolved on the server only (R03 3.4a).
4. `Stats.State.LowHealth` is a replicated loose tag, so the owning client sees it for movement prediction (R07) and the screen effect (B04).
5. The regeneration timer runs on the server only.

### S9. Save, sleep and respawn

**Save.** Doc02 9: each persistent framework exposes `getSnapshotForSave()` (Query) and `restoreFromSnapshot()` (Command) with an `FS_` record. Doc R13 aggregates; Stats never writes a file.

1. `FS_StatsSaveRecord` holds `currentHP` and `currentStamina` only. Maximum health is a fixed 100 and is never stored. Maximum stamina comes from the base definition less timed effects, so it is not stored either (R08 8).
2. Restore on the server by writing the base values directly. Do not go through `modifyHP`: a restore must not raise depletion or a message per attribute. Clamp into range. Then refresh the low-health tag and the regeneration timers, and raise each message once.
3. Order matters. Timed effects (A11) and meter tiers (B03) that lower `maxStamina` must be restored before stats, or `currentStamina` is clamped to the wrong maximum. Doc B06 3.6 P5 lists these in one step and says the order among them is not significant, because none reads another while restoring. That does not hold here (gap 15), so restore timed effects and meter tiers first and stats last. The `PostAttributeChange` clamp (S3 step 4) also keeps the values consistent if a late effect lowers a maximum.
4. Armor is not restored here. Equipment pushes it after its own restore (S4).
5. Downed and Restrained are never saved (Doc00 9). A reload brings the player back Healthy under B02's rules.

```cpp
void UStatsLibrary::restoreFromSnapshot(AActor* target, const FS_StatsSaveRecord& record){
    UAbilitySystemComponent* asc = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(target);
    const UAS_CoreVitals* vitals = asc->GetSet<UAS_CoreVitals>();
    const float hp = FMath::Clamp(record.currentHP, 1.0f, vitals->getMaxHP());
    const float stamina = FMath::Clamp(record.currentStamina, 0.0f, vitals->getMaxStamina());
    asc->SetNumericAttributeBase(UAS_CoreVitals::currentHPAttribute(), hp);
    asc->SetNumericAttributeBase(UAS_CoreVitals::currentStaminaAttribute(), stamina);
    refreshAfterRestore(target);
}
```

The lower bound of 1 for health is a defensive PROPOSED choice: a player cannot be saved dead, and a restore must not leave a living player at 0. The code also logs a Warning when the saved health is below 1. **Not written yet:** nothing calls `getSnapshotForSave`, `restoreFromSnapshot` or `regenerateToCap` yet. The Save framework's participant for Stats and the `OnSuccessfulSleep` call are the next steps.

**Sleep.** At wake, health regenerates up to the limit that applies at that moment, read after the sleep cost is applied (R08 3.5, R12 3.6). Add `regenerateToCap(target)` (Command, name PROPOSED) that applies the same eligibility rules as S5 and raises health to the cap with one `modifyHP` (source tag `Stats.Source.Sleep`). Call it from `OnSuccessfulSleep`, only for players who were registered when the skip fired (Doc R12 3.2, Index A106 S3-F09).

**Respawn.** After a co-op death the player respawns with health at `RespawnHealthPercent` of maximum (start with 50, data in B02). A revive from Downed keeps `DownedRevivePercent`. B02 sets health through `modifyHP` with the difference and the source tag `Stats.Source.Respawn`. Single player is unchanged: death reloads the last save (B02 3.2). The Illness meter and Fatigue are not changed by a respawn (Index A96). Stamina is full after a respawn: B02 calls `setStamina(target, maxStamina)` (S3 step 6) together with its health call (PROPOSED, gap 14).

**Done when:** health 37 and stamina 12 survive a save and reload on both machines; a `maxStamina` reduced by a Fatigue effect is restored first and does not clamp stamina wrongly; a sleep skip raises health to the cap and no further; after a co-op respawn health is `RespawnHealthPercent` of maximum and stamina is full.

### S10. Messages and tags

One mechanism only: the Gameplay Message Subsystem. A message is local to the machine that sends it (Doc02 11, 19.2). Stats never calls up into UI or Camera (Doc00 4.3). Build the tags and structs of this step right after S1, because S2 and S3 raise the messages.

| Message | Payload | Delivery | Listener |
| --- | --- | --- | --- |
| `Stats.HPChanged` | `playerId` (PROPOSED), `newValue`, `maxValue`, `sourceTag` | Local to the owning player's machine | UI health bar, Camera low-health effect |
| `Stats.StaminaChanged` | `playerId` (PROPOSED), `newValue`, `maxValue` | Local to the owning player's machine | UI stamina bar |

1. Raise each message only on the machine that owns the player. In the post-execute hook on the server, raise it only when the target is the local player of that machine (offline, or the listen-server host's own player). For any other player, only that player's own machine raises it, from the replicated `OnRep` function. Raising for every target on the server would drive the host's HUD with a client's health. On the client the `sourceTag` is empty, because only the server knows it.
   In the code `UAS_CoreVitals::raiseHPChanged` and `raiseStaminaChanged` check `isLocalPlayerTarget()` (the PlayerState's controller is a local controller) and get the subsystem through `getMessages()` (the game instance's `UGameplayMessageSubsystem`, null-checked) and broadcast only when it exists, because `UGameplayMessageSubsystem::Get(...)` asserts when the world is being torn down. The `OnRep_` functions call them too.
2. Offline, the machine is both server and owner, so raise it once.
3. The `playerId` is the player's stable id (Doc02 19.8): `UStatsLibrary::getPlayerId` returns the primary id of the PlayerState's `PlayerIdentityComponent` (Doc B05), or the player name before the handshake has written it. A listener ignores a message whose id is not the local player's. The field is PROPOSED, because the payload in R08 6 names none (gap 28).
4. Stats sends no death event (R08 3.4). Combat sends `Combat.HPDepleted` and `Combat.Death`.
5. R08 marks the delivery column as PROPOSED (Doc02 19.2).

### Stats: Dev Tools and Testing

B22 3.10 asks every guide to end with this section. All commands follow B22 3.2 and write one `LogAwakenStats` line with the result.

**Status in the project.** Written: `Awaken.Player.SetStamina` and `Awaken.Stats.Dump`, in `StatsCheatCommands.cpp`. They register straight with the console inside `#if !UE_BUILD_SHIPPING`, like the Time commands. The existing B22 commands in the table (`SetMeter`, `Heal`, `Kill`, `God`, `Down`) are not in the project yet; when `God` is written it must add and remove the loose tag `Stats.Dev.God` on the target's ASC. **Not written yet:** the debug view `Awaken.Debug.Stats`, the `RegenCorner` scenario row, and the automated tests 1 to 8.

**Commands**

| Command | Runs | What it does |
| --- | --- | --- |
| `Awaken.Player.SetStamina <value>` | Host with target | Sets stamina to the value through `setStamina` (S3 step 6), which skips the multipliers (new; the B22 list sets health but not stamina) |
| `Awaken.Player.SetMeter health <value>` | Host with target | Existing B22 command. Sets health by calling `modifyHP` with the difference |
| `Awaken.Player.Heal`, `Awaken.Player.Kill <cause>` | Host with target | Existing B22 commands. Full heal, or lethal `modifyHP` with the chosen `DamageType.*`, so every death path can be reached |
| `Awaken.Player.God` | Host with target | Existing B22 command. Toggle. A dev flag makes `PreGameplayEffectExecute` refuse health loss. It never changes the Peaceful floor or any damage rule (B22 3.2) |
| `Awaken.Stats.Dump` | Local | Prints health, stamina, both multipliers, the regeneration cap and which limit applies, and whether the low-health tag is set. Whether regeneration is running is server state, so it prints on the host or offline and shows "server only" on a client |

The situation most likely to break is a player who is bloody and hungry at the edge of the low-health threshold. Add a scenario row `RegenCorner` to `DT_DevScenarios`: `Awaken.Player.SetMeter blood 100`, then `Awaken.Player.SetMeter hunger <value>`, then `Awaken.Player.SetMeter health 21`, then `Awaken.Stats.Dump`. The hunger value is a number inside the hungry tier, taken from B03's meter definition and written into the row after tuning. Medicine is covered by test 1 and by using a medicine item by hand, because no dev command applies a medicine effect. B22 marks `DT_DevScenarios` optional, so the same commands also work typed one by one.

**Debug view.** `Awaken.Debug.Stats` (PROPOSED addition to the B22 3.5 table, owner R08): draws health and stamina against their maximums, the multipliers, the cap and its source, and the regeneration state. Local only, never replicated.

**Log category and lines.** `LogAwakenStats`. At Log level: health reached 0 (with damage type and instigator), a health loss or a heal that is not a regeneration tick (with the source tag), a health loss refused (with the reason tag, for example `Dialogue.State.Active`), stamina reached 0, stamina full again, a maximum changed, regeneration started and stopped (with the reason), the low-health tag added and removed, a snapshot written and restored, a direct `currentHP` write caught (Warning), and a client attempt to call a server-only function. Each regeneration tick and each `modifyStamina` call is Verbose. Every line names the machine role and the player's stable id.

**Automated tests**

| # | Test | Tier | Sets up and checks |
| --- | --- | --- | --- |
| 1 | Regeneration cap and eligibility | 1, unit | Truth table over hungry, bloody, ill and medicine. Bloody plus hungry gives 20; a limit never lowers health above it; medicine is not limited |
| 2 | Health arithmetic | 1, unit | Clamp to 0 and 100; Peaceful floor of 1 for a player and an Essential NPC but not for wildlife; a loss is refused during a dialogue and on an Incapacitated target, and a heal is not |
| 3 | Depletion fires once | 2, functional | A periodic starvation effect drains health to 0. `onHealthDepleted` is called once with `DamageType.Starvation` and the instigator, and a further tick at 0 does not call it again. On Peaceful it is never called. On a Downed player (held at 1) the tick changes nothing |
| 4 | Stamina multipliers and maximum | 2, functional | Drain multiplier 2 doubles a Dodge cost (Dodge granted for the test, Index R04-R08-IG31); regeneration multiplier 0.5 halves the refill; lowering `maxStamina` with an infinite effect and with an instant write both clamp the current value |
| 5 | Low-health boundary | 2, functional | 21 has no tag, 20 has it, a heal to 21 removes it; an ill player at 100 has the tag; a bloody player stops regenerating at 20 and keeps the tag |
| 6 | Save round trip | 2, functional | Health 37 and stamina 12 reload equal; with a max-stamina effect, restore order gives no wrong clamp; a saved 0 health restores as 1 with a Warning |
| 7 | Authority and replication | 3, multiplayer | The client sees the host's values and a teammate's; each machine raises `Stats.HPChanged` only for its own local player, so the host's HUD ignores the client's change; a client call to `modifyHP` changes nothing and logs a Warning |
| 8 | Respawn values | 2, functional | After a co-op respawn, health is `RespawnHealthPercent` of maximum and stamina equals `maxStamina`; a revive from Downed keeps `DownedRevivePercent` and leaves stamina unchanged |

**Two-player check** (listen server plus one client, then once offline):

1. Host hurts the client. The client's bar moves. The host's `Awaken.Stats.Dump player=<client>` shows the client's new health, and the host's own bar does not move.
2. Client sprints. Both machines show the same stamina; stamina refills only after the sprint stops.
3. Client falls to 20 or less. The client sees the warning effect and slower movement; the host sees no effect on its own screen.
4. Client at 40 regenerates to 50 and stops. Add blood: regeneration stops at 20 and does not lower health.
5. Client opens a dialogue. A starvation tick changes nothing; the hunger meter still moves.
6. Client calls `modifyHP` through a cheat console command. It is refused and logged.
7. Save at a Save Point and reload. Health and stamina match on both machines.
8. Host runs `Awaken.Player.Down` on the client, then a starvation tick arrives. The client's health stays at 1.

**Done when:** the commands run, tests 1 to 8 pass, and the two-player check has been done on a listen server and once offline.

### Stats: Files To Create

Layout per Doc02 20.3. Headers are in `Public/StatsFramework/`, sources in `Private/StatsFramework/`.

| Path | Holds |
| --- | --- |
| `Public/StatsFramework/00Enums/E_StatsFramework.h` | None needed |
| `Public/StatsFramework/01Structs/S_StatsFramework.h` | `FS_StatsSaveRecord`, `FS_HPChangedMessage`, `FS_StaminaChangedMessage` (both with `playerId`) |
| `Public/StatsFramework/02Tags/T_StatsFramework.h`, `Private/StatsFramework/02Tags/T_StatsFramework.cpp` | `Stats.HPChanged`, `Stats.StaminaChanged`, `Stats.State.LowHealth`, plus the PROPOSED `Stats.State.MedicineActive`, `Stats.Source.Medicine`, `Stats.Source.Regeneration`, `Stats.Source.Sleep`, `Stats.Source.Respawn`, `Stats.Dev.God` |
| `Public/StatsFramework/03Interfaces/` | None needed: Stats calls B03, B13 and Combat through their public functions |
| `Public/StatsFramework/04Delegates/D_StatsFramework.h` | None needed |
| `Public/StatsFramework/AS_CoreVitals.h`, `Private/StatsFramework/AS_CoreVitals.cpp` | S1, S2, S3 |
| `Public/StatsFramework/GE_ModifyHP.h`, `GE_ModifyStamina.h`, and the matching `.cpp` files | R08 section 10. S2, S3. Each is configured in its constructor. Neither needs a GE component, but if one ever does, create it with `CreateDefaultSubobject` and add it to `GEComponents`; `AddComponent<>()` and `FindOrAddComponent<>()` crash inside a constructor (see Doc R04 A7) |
| `Public/StatsFramework/ExecCalc_ModifyHP.h`, `Private/StatsFramework/ExecCalc_ModifyHP.cpp` | S2 (not listed in R08 section 10) |
| `Public/StatsFramework/MMC_StaminaDelta.h`, `Private/StatsFramework/MMC_StaminaDelta.cpp` | S3. `MMC_StaminaCost` is in the Ability framework (A7) |
| `Public/StatsFramework/StatsLibrary.h`, `Private/StatsFramework/StatsLibrary.cpp` | `modifyHP`, `modifyStamina`, `setStamina`, `setMaxHP`, `applyArmorAggregate`, snapshot functions, `regenerateToCap`, `initializeNpcVitals` (names PROPOSED); the helpers `getRoleName`, `getPlayerId`, `getAbilitySystem`, `getVitals`, `getVitalsOwner`, `findCombatComponent`; and `LogAwakenStats` |
| `Public/StatsFramework/VitalsRegenComponent.h`, `Private/StatsFramework/VitalsRegenComponent.cpp` | S3, S5 (name PROPOSED) |
| `Public/StatsFramework/DA_CoreVitalsDefinition.h` | S1 (name PROPOSED) |
| `Private/StatsFramework/StatsCheatCommands.cpp` | The two dev commands (Dev Tools) |
| Edits to `GameFrameworkClassTable/AwakenPlayerState.h` and `.cpp` | S1, S3, S5: `coreVitalsDefinition`, the `VitalsRegen` subobject, `BeginPlay` initialisation, and the TEMPORARY life state. The ASC and attribute set subobjects were already there |
| TEMPORARY placeholders filled in | `CombatComponent`, `SurvivalMeterComponent`, `DA_NPCProfile`, `DifficultySubsystem`, `E_CheckpointRespawnFramework.h` (see Prerequisites) |

## Open items and names to log

Doc00 2.6 says the guide must not decide silently. These are the places where the specs are silent or disagree, with what this guide did. Log each in the Index (Doc00 7.3). Rows 9, 10, 23 and 33 also concern the Ability & Action file. Row numbers are shared by both files.

### Gaps found in the specs

| # | Where | Gap | What the guide did |
| --- | --- | --- | --- |
| 9 | R08 3.3, B03 3.2, 3.3 | Fatigue "multiplies the stamina drain" (B03 3.3) and hunger and thirst tiers reduce regeneration (B03 3.2), but no attribute holds either multiplier | Added `staminaDrainMultiplier` and `staminaRegenMultiplier` (S1) Approved, Index R04-R08-IG9 |
| 10 | R04 7, R13 3.3, B03 3.4 | R04 7 says timed effects are saved as (effect, time left). R13 3.3 narrows it: illness is saved, short timed effects are not. B03 3.4 and its save record store illness as registered sources with time left, not as effects. Two owners may save the same thing | B03 is the single owner of the illness record. R04 saves only a non-illness long effect marked `Effect.Saved`, and its snapshot is empty until one exists (A11). Amend R04 7 and the R13 3.3 row. Approved, Index R04-R08-IG10 |
| 12 | R08 3.5 f, B03 3.8 | (Withdrawn after review.) R08 4.2 resolves it: illness alone triggers the state, and B03 3.8 defines `isIll()` as the Illness meter above its lowest tier | Implemented in S5 step 6 |
| 13 | R08 4.2 | Regeneration during Arriving and a scene lock is open (review B03-06) | Regenerates there; only Downed stops it Approved, Index R04-R08-IG13 |
| 14 | R08 | Stamina after a co-op respawn is not stated | Stamina is full after a respawn, set by B02 through `setStamina` (S9). Approved, Index R04-R08-IG14 |
| 15 | B06 3.6 P5 | B06 says the order among the per-player restores "is not significant, since none reads another while restoring". That is false for `maxStamina` effects versus stats | S9 states the order stats need; asked B06 to amend P5 Approved, Index R04-R08-IG15 |
| 16 | R03 3.7, R08 3.4, B13 | (Withdrawn after review.) B13 says Doc R08 clamps health, so there is one owner | The floor is applied once, in the Stats hook (S2) |
| 18 | Doc02 20.5 | GAS accessor macros generate `GetcurrentHP`, which breaks 20.1 | Hand-written camelCase accessors (S1). Confirm with the designer Approved, Index R04-R08-IG18 |
| 23 | B07, B02, R11, R04 3.3 | The specs say the gating tags are "on the Character", "granted", or "on the player", not on the PlayerState ASC where R04 and R08 read them | Asked each owner to add its tag to the ASC as a replicated loose tag (A6 step 3). The S2 refusal reads them there |
| 26 | R03 1.2, 3.7, B03 3.2, R08 3.4 | R03 and B03 say Survival Tick drain uses the Combat pipeline. R08 3.4 lists Hunger, Thirst and Illness drain under `ModifyHP` directly | Survival Tick goes through Combat's `ApplyDamage` (S6). The hook also refuses loss for Incapacitated and Dialogue targets as a safety net (S2 step 4) Approved, Index R04-R08-IG26 |
| 27 | B02 3.5, R08 3.4, R03 3.7 | B02 holds a Downed player at 1 HP. R08 says depletion fires at 0 and does not say who raises health to 1 | Stats leaves health at 0 and reports once; B02 raises it with `modifyHP(+1)` (S2 step 7) Approved, Index R04-R08-IG27 |
| 28 | R08 6, Doc02 19.2 | The message payloads carry no player id, and delivery is local to the owning player, so a listen-server host raising for a client would drive its own HUD | Messages are raised only on the player's own machine, with a PROPOSED `playerId` field (S10) Approved, Index R04-R08-IG28 |
| 29 | R08 5 | The vocabulary of `sourceTag` for heals is not defined (damage uses `DamageType.*`) | PROPOSED `Stats.Source.Medicine`, `.Regeneration`, `.Sleep`, `.Respawn` (S2 step 1) Approved, Index R04-R08-IG29 |
| 30 | R08 5, 10 | R08 asks for execution calculations behind both ModifyHP and ModifyStamina. The engine's cost check (A7) works on modifiers, not on execution calculations | Stamina uses a modifier with `UMMC_StaminaDelta`; health keeps the execution calculation (S3 step 3) Approved, Index R04-R08-IG30 |
| 33 | R03 3.10, R08 S2 | The effect context carries the instigator but not the damage-type tag, which is on the effect's asset tags | `onHealthDepleted` receives the context and the asset tags (S2 step 5). PROPOSED, not yet approved; change it if R03 differs |
| 35 | R08 3.4, B22 3.2 | The `Awaken.Player.God` dev flag has no defined storage | A loose tag, `Stats.Dev.God`, on the target's ASC, checked first in the health-loss refusal (S2 step 4). PROPOSED, not yet approved |

### Names this guide proposes

| Kind | Names |
| --- | --- |
| Tags | `Stats.State.MedicineActive`, `Stats.Source.Medicine`, `Stats.Source.Regeneration`, `Stats.Source.Sleep`, `Stats.Source.Respawn`, `Stats.Dev.God` |
| Data assets and fields | `DA_CoreVitalsDefinition`; on `DA_NPCProfile`: `maxHP`, `armor`, `usesStamina`, `vitalsDefinition`; on `DA_CoreVitalsDefinition`: `regenTickSeconds`; on the two messages: `playerId` |
| Attributes | `incomingHP`, `staminaDrainMultiplier`, `staminaRegenMultiplier` |
| Classes and functions | `UStatsLibrary` (with `getRoleName`, `getPlayerId`, `initializeNpcVitals`), `UVitalsRegenComponent` (with `reevaluate`, `getRegenCapWithSource`), `initializeFromDefinition`, `refreshLowHealthTag`, `UExecCalc_ModifyHP`, `UMMC_StaminaDelta`, `regenerateToCap`, `setStamina`, `setMaxHP` |
| Dev tools | `Awaken.Player.SetStamina`, `Awaken.Stats.Dump`; debug view `Awaken.Debug.Stats`; scenario `RegenCorner` |

Names owned by the Ability & Action file (`DA_ActionDefinition`, `Action.*` tags, `UMMC_StaminaCost`, `cancelAction`, `clearTimedEffects`, and so on) are listed there.

### Sources

All content comes from the uploaded Framework v4 package (v4 differs from v2 only in Docs B03, B06, R12, R13, Doc02 and the Tag Registry, and none of those changes alters a statement here): Doc R08 (Stats), Doc00 Constitution, Doc02 Conventions, the Tag Registry and Consistency Audit, and sections of Docs R01, R03, R04, R05, R07, R11, R12, R13, B02, B03, B06, B07, B12, B13, B19 and B22 that this framework touches. Engine API names are from general Gameplay Ability System knowledge and have not been checked against Unreal Engine 5.8; every place marked "verify" needs a check against the 5.8 headers.
