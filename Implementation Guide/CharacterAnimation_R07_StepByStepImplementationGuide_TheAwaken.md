# The Awaken — Implementation Guide: Character & Animation Framework (Doc R07)

Step-by-step build guide · Unreal Engine 5.8 · Written from Framework\_v14 (Doc R07 and the documents it depends on) · Code follows Doc02 §20 · Version 3: checked against the TheAwaken project source a second time

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `UCharacterAnimationSettings` | Caches `climbKindByTag` and `weaponSetByType` (cleared in `resetForTest`). | FIX-11 |
| `AwakenAnimInstance` | Caches the carry component and the look-target source; refreshes the climb set only when the climb kind changes. | FIX-11 |
| `AwakenMovementComponent::onLanded` | Fall damage is applied on the next tick (weak lambda), not inside the landing callback. | FIX-15 |
| `DA_MovementTuning`, `AwakenCharacter::startRagdoll` | New `ragdollSleepAfterSeconds` (5). The ragdoll pauses animation and is put to sleep after that time. | FIX-15 |
| `ClimbPointActor`, `ClimbablePieceActor` | Wake before writes; climb points go dormant after BeginPlay. | FIX-5 |
| Mesh tick per character | A character's body mesh tick (on, interval, `VisibilityBasedAnimTickOption`) is now set by its relevance tier (`URelevanceSubsystem::applyPoseRow`), not only by the constructor default. The local body is set to full rate on possession (`applyFullRatePose`). | FIX-10 |
| `UAwakenMovementComponent::ensureListeners`, `listenForClimbedPiece` | Damage and HP-depleted messages come through `UMessageFanOutSubsystem` keyed by this character; a piece's collapse and destroy messages reach only the character climbing that piece (registered at the climb start, dropped at its end). | FIX-9 |
| `UAwakenAnimInstance`, `UCharacterVisualsComponent` | Cosmetic and hold messages (anim) and armor and clothes messages (visuals) come through the fan-out router keyed by this pawn. The cosmetic instigator is resolved once per event. The context-montage subscriptions are unchanged. | FIX-9 |

---

## 1. How to use this guide

This guide turns Doc R07 into an ordered build. It changes no design decision. Where the documents are silent, contradict each other or carry stale text, section 2 says so. Anything the guide has to invent is marked **PROPOSED (guide)** so it can be logged in the Index (Doc00 7.3). Version 2 also checks the guide against the project source (TheAwaken.zip). Where the project already holds a class, a folder, a property or a tag, this guide uses it and says so. Section 2.1 lists what exists and what does not yet. Version 3 repeats the check against the same source, now with every file read, and corrects what that found: rows 30 to 41 of section 2, and the rows of section 2.1 that were added.

Every step has four parts: **Goal**, **Build**, **Code** (only where the spec leaves room for mistakes) and **Done when**. Steps run in dependency order, so each one can be compiled and tested before the next begins. Spec sections are cited as (3.5) for Doc R07 and (Doc B04 3.1) for other documents.

**Conventions used in every code block**

- Doc02 §20: camelCase for every variable, parameter and function; no b prefix on booleans; enum values in PascalCase; the prefixes E\_, FS\_, UBPI\_/IBPI\_, FD\_ and T\_; braces as in 20.4 (`){` on one line, `}` alone on its line, `}else{` joined, braces always).
- The spec writes data names in PascalCase (BeginClimb, TurnInPlaceAngle, ClimbSpeedUp). In code they are camelCase (beginClimb, turnInPlaceAngle, climbSpeedUp).
- Names that Unreal defines keep their exact spelling (Doc02 20.5) and are marked *engine name* where they first appear.
- There is no new module. All code goes in the existing module TheAwaken, in the folder CharacterAnimationFramework (under Public/ and Private/), with the export macro THEAWAKEN\_API. Where Doc B22 says "one module per framework" it means one folder per framework here. Do not add a Build.cs or a second module.
- Awaken.Net.Emulate (Doc B20) is not built yet. Until it is, wherever this guide says "a bad network", use the engine's own commands on the client: Net PktLag=100, Net PktLoss=5 and p.NetShowCorrections 1 (**verify** that they exist in 5.8).
- The engine classes used are long-standing, but check exact signatures against the 5.8 headers wherever you see **verify**.

## 2. Read this first: problems found in the documents

I read R07 together with Doc00, Doc02, the Tag Registry and the documents it touches (B01, B02, B04, B07, B09, B12, B18, B19, B21, B22, R01, R03, R04, R05, R08, R09). These are the points where building from R07 alone would go wrong. **Stale** and **Naming** rows are small text fixes. **Gap** rows are filled by a proposal in this guide. **Open** rows need a decision from the designer or another framework owner. **Closed** rows were open in version 1 and the project has settled them. **Project** rows (21 and later) come from the check against the project source: the code already holds something that version 1 would have created again, or differs from what version 1 assumed. **Risk** rows are network or timing risks in the code of version 1, each fixed in the step named.

| # | Type | What the documents say | What this guide does |
| --- | --- | --- | --- |
| 1 | Stale | R07 §7 says the mesh index is saved (PROPOSED). R07 3.1 (Index A107, S5-F34) and Doc B19 3.2 say it is chosen again each session and not saved | Not saved. Fix R07 §7 |
| 2 | Stale | R07 3.12 still shows OPEN Q13 (one outfit mesh or top and bottom). R07 §9 and Doc R05 3.6 say one outfit, one piece | One outfit mesh. Remove the OPEN marker |
| 3 | Stale | Doc B04, amendment A97, last sentence: climb sets include first-person arm versions. R07 3.13 and 3.17 removed them | No arm versions. Fix Doc B04 |
| 4 | Naming | R07 4.3 names IClimbable. Doc02 20.2 requires UBPI\_ and IBPI\_. Doc B01 and the Tag Registry use the old name | UBPI\_Climbable and IBPI\_Climbable. Ripple edit to B01 and the registry |
| 5 | Naming | R07 3.1 calls the mesh index Character.MeshAssigned, and §5 uses the same name for the message. Doc B19 puts the index on the PlayerState | The index is the PlayerState property cosmeticMeshIndex, which already exists (int32, repnotify). Character.MeshAssigned is only the message |
| 6 | Naming | The approved name bStrugglingInCurrent (Index A99) has a b prefix, which Doc02 20.1 forbids | isStrugglingInCurrent. Designer to confirm the rename |
| 7 | Closed | R07 3.5 lists carry, aim, low health and fatigue as speed multipliers. Doc B03 puts movement penalties in tier effects, and no document said how R07 reads them | The project answers it. Carry: UCarryComponent::getSpeedMultiplier(), whose value is in UCarrySettings and is written "for Doc R07's speed stack". Hunger, thirst, fatigue and illness: the tags Survival.Tier.Debuff.\<Meter>.Tier\<N> that the tier effects grant (their header says Doc R07 reads them to slow walking). Low health: Stats.State.LowHealth. Aim: Action.WeaponCharge. The last three groups are rows in data (Step 5) |
| 8 | Gap | R07 3.7: free climb on special surfaces needs Progression.Ability.Climbing. Ladders and fixed climb points do not. The climb interface has no field that says which is which | PROPOSED (guide): requiresUnlock on the route struct (Step 9) |
| 9 | Gap | R07 says no sprint, crouch, attack or weapon use while climbing. Neither Doc R03 (IsAttackAllowed) nor Doc R04 gating names Climb | The movement component adds the mirror tag Locomotion.State.\* as a replicated tag (SetLooseGameplayTagCount with TagOnly, problem 30; Step 5). In the project the blocking is code, not data (problem 36): Step 5 item 9 names the six abilities and the three functions to edit |
| 10 | Gap | RopeRide has no entry or exit function in R07. Doc B09 3.11 says RequestRide starts the RopeRide mode | beginRopeRide and endRopeRide, PROPOSED names (Step 10) |
| 11 | Gap | Ragdoll starts on Combat.Death (3.11). That message is server only (Doc R03 3.10), messages are local (Doc02 19.2), and enemies have no replicated death flag | PROPOSED (guide): the host writes a small replicated death presentation struct. Every machine ragdolls from its OnRep (Step 13) |
| 12 | Gap | R07 owns the breath counter and the drowning damage (A85, A112) but has no section, class or replication rule for it | PROPOSED (guide): UBreathComponent on the Character (Step 7) |
| 13 | Gap | Doc B12 says R07 raises the movement noises. R07 never says how | A server timer by locomotion state, never animation notifies (3.9). The project already has the seam, UCombatServices::reportNoise, a stub that logs PLACEHOLDER until Doc B12 fills it. R07 calls it (Step 15) |
| 14 | Gap | Dodge direction is the one the trigger passes in (3.6), but no mechanism is given | GA\_Dodge::ActivateAbility, on the host, calls beginDodge(direction, dashDistance, durationSeconds) on the movement component (Step 10). The engine grants the ability's owned tags before ActivateAbility runs, so a call "just before the tag" is not possible. PROPOSED (guide) |
| 15 | Open | R07 3.4 slows aiming a firearm as data. Doc R03 says fire on press, and no document says what aiming a firearm is | Build the bow and crossbow slowdown (Action.WeaponCharge). Leave the firearm rule empty until the designer decides on a hold-to-aim input |
| 16 | Open | Climb and ride end on Melee or Projectile damage (3.6, 3.17). Doc R03 3.9 attack damage also includes Explosion | The ending types are a data list, default Melee and Projectile as written. Designer to confirm Explosion |
| 17 | Open | Doc R01 says what the diving tool does for breath belongs to R07. R07 says the tool belongs to content (R01). Nobody says how the game knows the player has it | One function, hasBreathExtension(), so either answer is a one-function change (Step 7). Options: held, in the bag, worn |
| 18 | Open | Doc B08 spawns AHarvestableCorpseActor from Combat's death handling, while R07 3.11 has the ragdoll become the harvestable corpse. Nobody says whether the actor adopts the ragdolling body | Settle with B08 before enemy death is built (Step 13). Player death is unaffected |
| 19 | Open | Doc B04 UNRESOLVED: is the full-body view drawn in the normal pass or on a first-person layer, and how does head bob relate to the body | Not decided here. The Camera framework already hides the owner's head bone on the body mesh, so Step 14 extends that to the outfit mesh and builds no second copy. Settle the rest in the first build and the grey-box test |
| 20 | Closed | Animation needs the wielded item's weapon type on every machine. Doc R01 3.8 says Bagless hold-slot items replicate to their owner only | The project's UHeldItemComponent replicates the held item to everyone (COND\_None) and raises onHeldItemChanged on every machine. Step 12 reads the type from it. Nothing to confirm |
| 21 | Project | Version 1 proposed a new module AwakenCharacter, the macro AWAKENCHARACTER\_API and the folder CharacterAnimationFramework. The project has one module, TheAwaken, with the macro THEAWAKEN\_API, and each framework folder is named after the full framework name | No new module. The folder is CharacterAnimationFramework, which already exists with empty files (Step 1) |
| 22 | Project | UAwakenMovementComponent already exists as an empty B19 stub in GameFrameworkClassTable, and the Character constructor already installs it. The R07 folder also holds an empty placeholder pair named AwakenCharacterMovementComponent | PROPOSED (guide): the component moves into the R07 folder under the same class name, because R07 owns what it does. The class path does not change, so the Blueprint is not affected. The placeholder pair is deleted. The designer decides (7.2) |
| 23 | Project | The PlayerState already holds cosmeticMeshIndex with an OnRep\_cosmeticMeshIndex stub, and AAwakenGameMode::PostLogin already exists. Version 1 used the name meshIndex and wrote a second PostLogin | Reuse the property and its OnRep. Add the random pick inside the existing PostLogin (Step 4) |
| 24 | Project | The Camera framework already hides the owner's head bone (applyOwnerHeadHiding, applyOwnerHeadHidingFromConfig, clearOwnerHeadHiding). Version 1 built a second copy in R07, with setOwnerHeadHidden and headBoneName | R07 builds no head hiding of its own. It asks the Camera to cover the outfit mesh too (Step 14, PROPOSED edit) |
| 25 | Gap | The attack, shot and break montages (3.2) need a trigger on every machine. The owner can bind UCombatComponent::onAttackStarted. Other machines get Cosmetic.Event.Combat.Shot and Cosmetic.Event.Combat.WeaponBroke, but nothing for a melee swing or a throw | PROPOSED (guide): Combat raises Cosmetic.Event.Combat.Swing on the host (Step 12). The designer decides (7.2). Until then other players see no melee swing |
| 26 | Naming | Version 1 named the Combat.Death payload FS\_CombatDeath. The project's type is FS\_DeathMessage. E\_WeaponType has a None value that version 1 did not mention | FS\_DeathMessage (Step 13). None means nothing wielded or not a weapon: it resolves to Unarmed and is left out of the data check (Steps 2 and 12) |
| 27 | Project | Dev commands are FAutoConsoleCommandWithWorldAndArgs, one CheatCommands file per framework. Awaken.Player.Teleport and Awaken.Player.Down, which version 1 called existing, are not in the project. Awaken.Net.Emulate (Doc B20) is not built either | R07 builds Awaken.Player.Teleport. Awaken.Player.Down waits for Doc B02. Until Awaken.Net.Emulate exists the guide names the engine's own network emulation (sections 1 and 8) |
| 28 | Open | Parts R07 builds against are not in the project yet: the Building framework (BuildingPieceActor.h is an empty placeholder), the replicated life state of Doc B02 (a TEMPORARY, non-replicated field today) and the hearing side of Doc B12 | AClimbPointActor is the climbing stand-in for every test. The Downed, Restrained and Arriving poses wait for B02. The movement noise goes to the existing seam (Steps 9, 13 and 15) |
| 29 | Risk | Version 1 replicated the locomotion properties to every machine and let the owner write them as well, derived the climb alpha on other machines, ran custom modes on simulated proxies, started the dodge from a tag that the engine grants before the ability runs, and assumed that Sprint, Crouch and RopeRide need no correction work | Owner-skip conditions, a replicated alpha byte, a simulated-proxy guard, beginDodge called by the ability, and a correction measurement with a fallback. Each one is marked **verify** against the 5.8 source (Steps 5, 6, 9, 10 and 11) |
| 30 | Error | Version 2 mirrored the locomotion state with AddReplicatedLooseGameplayTag. UE 5.8 has no such function, and the project's own code says so (UCarryComponent, VitalsRegenComponent, DialogueComponent) | SetLooseGameplayTagCount(tag, count, EGameplayTagReplicationState::TagOnly), the call Carry uses: one call counts on the host and replicates the tag (Step 5 item 6) |
| 31 | Error | Version 2 read the mesh pool from GetDefault\<AAwakenCharacter>(DefaultPawnClass). AAwakenGameMode sets DefaultPawnClass to the native class, while the Character's data is set in the Blueprint child (the Character header says so for its TEMPORARY inputs). The pool would read as empty on every join | PROPOSED (guide): UCharacterAnimationSettings, a UDeveloperSettings class like UCombatSettings, UEquipmentSettings and UCarrySettings, holds soft references to the mesh pool, the tuning and the montage mapping (Step 2). Nothing is read from a Blueprint class default |
| 32 | Project | Version 2 proposed a new data asset DA\_ArmorVisualLayout for the armor sockets. The project already has UDA\_ArmorStackLayout (a positionTag, socketName and offset per position), reached through UEquipmentSettings::armorStackLayout and commented "read by Doc R07". Item definitions already hold armorMesh, outfitMesh and worldMesh | Use them. DA\_ArmorVisualLayout is withdrawn (Step 14) |
| 33 | Gap | UHeldItemComponent::getShownDefinition() is commented as what Animation shows in the hand, and nothing reads it. No framework attaches the held item to the body. Carry draws its own carried meshes (UCarryComponent, carrySocketNames), so only the held item is missing | R07 attaches the held item's worldMesh to a hand socket (Step 14 item 5). PROPOSED (guide): the socket name is data |
| 34 | Project | UCombatComponent::getStance() is a stopgap that answers from the engine's IsSwimming() and IsCrouched() for the host's eye check. The Camera's stanceByLocomotionState is keyed by the entry names of E\_LocomotionState, and its data check fails if a name is missing | R07 offers getLocomotionState(), valid on every machine, and Combat maps it to a stance through that table (Step 5 item 10, a PROPOSED edit of Combat). The entry names are a contract: do not rename them |
| 35 | Risk | A pawn rotates with the controller yaw by default (bUseControllerRotationYaw is true), and the engine refuses Crouch() unless NavAgentProps.bCanCrouch is true. Neither the Character nor the movement stub sets either | Step 11 item 1 and Step 5 item 1 set them in the constructors |
| 36 | Project | Ability blocking is code, not data. Each GA\_ constructor lists its ActivationBlockedTags (GA\_Dodge: Carry.State.Active, Player.State.Incapacitated, Dialogue.State.Active), UCombatComponent::canAttack tests tags in code, and AAwakenPlayerState::bindGatingEvents cancels a running ability when a tag arrives | Step 5 item 9 names the six abilities and the three functions to edit |
| 37 | Project | Version 2 put the beginDodge call "after applyInvulnerability()" and used the local definition there. In GA\_Dodge::ActivateAbility, definition is declared one line after that call | The block goes after the line that reads seconds (Step 10) |
| 38 | Project | Version 2 wrote its own getRoleName helper. Carry, Equipment, Inventory and Survival each have an XLog.h with the category and a macro that names the role through InventoryLog::roleName | CharacterAnimationLog.h with CHARACTER\_LOG, the same pattern (Step 1) |
| 39 | Project | onAttackStarted (FD\_CombatAttackStarted) and onHeldItemChanged (FD\_HeldItemChanged) are dynamic multicast delegates, which can be bound only with AddDynamic and a UFUNCTION. The guide said "bind" | Steps 12 and 14 say AddDynamic. R07's own onStateChanged stays a native delegate (AddUObject) |
| 40 | Gap | R07 4.1 lists BeginSwim and EndSwim next to BeginSqueeze and EndSqueeze. Version 2 called SetMovementMode inline | beginSwim and endSwim (Step 7) |
| 41 | Project | Dev commands take player=\<index>, not a name. Debug views are TAutoConsoleVariable\<int32> values (Awaken.Debug.Water, Awaken.Debug.Carry). Each CheatCommands file has its own resolve-target helper | Section 8 follows them |

### 2.1 What the project already holds

Checked against TheAwaken.zip. "Exists" means the file is in the source and has content.

| Piece | In the project | What this guide does |
| --- | --- | --- |
| AAwakenCharacter | Exists. The constructor installs UAwakenMovementComponent. PossessedBy and OnRep\_PlayerState call a private bindAbilitySystem(). GetAbilitySystemComponent forwards to the PlayerState. NotifyControllerChanged applies the camera's head hiding. findCamera() is private | Adds to it and never replaces it (Steps 3, 4, 5 and 13) |
| UAwakenMovementComponent | An empty B19 stub in GameFrameworkClassTable | Moved into the R07 folder and filled (problem 22, PROPOSED) |
| The folder CharacterAnimationFramework | Exists with ten empty files: the enum, tag and Climbable files, four DA\_ classes and the placeholder movement component pair. There is no 01Structs or 04Delegates folder yet | Fill the empty files and create the rest (Step 1) |
| AAwakenPlayerState | cosmeticMeshIndex (int32, repnotify) with an OnRep\_cosmeticMeshIndex stub. getLifeState and setLifeState are TEMPORARY and the life state is not replicated | Reuse the index. The life state waits for Doc B02 (Step 13) |
| AAwakenGameMode::PostLogin | Exists: the identity, the admission and kick path, then Super::PostLogin | The mesh pick goes inside it (Step 4) |
| UFirstPersonCameraComponent | Head hiding exists for the body mesh | Reuse it and extend it (Step 14) |
| UCombatComponent, UCombatServices | applyDamage, onAttackStarted, FS\_DamageEvent, FS\_DeathMessage, and a reportNoise stub that logs PLACEHOLDER | Call them (Steps 7, 8, 13 and 15) |
| UHeldItemComponent | The held item replicates COND\_None. getHeldDefinition() returns the Unarmed entry when nothing is wielded. onHeldItemChanged is raised on every machine | The weapon type is read from it (Step 12) |
| UWaterRegistrySubsystem, AAwakenWaterBody | The registry has isLocationInWater, isFrozenWalkable, getFlowAt and isFreezing. The water body lifts swimmers onto the ice itself, and its comment names this as gap G8 | Use the registry. applyIceLift takes over the lift (Step 7) |
| UProgressionComponent | isUnlocked(tag), found with findProgression(world) | The climb unlock query (Step 9) |
| The cosmetic event channel | Cosmetic.Received with FS\_CosmeticEvent. Tags exist for Hit, ArmorBroken, Blood, Death, WeaponBroke and Shot | Use them. Swing is PROPOSED (Step 12) |
| UAnimNotify\_AwakenFootstep | Exists (Doc R09), with a state tag and a foot bone | Author it on the animations (Step 12) |
| Dev commands | FAutoConsoleCommandWithWorldAndArgs, one CheatCommands file per framework | Same pattern (section 8) |
| UCarryComponent, UCarrySettings | getSpeedMultiplier() answers 1 when nothing is carried and carrySpeedMultiplier of UCarrySettings otherwise, written "for Doc R07's speed stack". Carry draws the carried meshes itself | Step 5 calls getSpeedMultiplier(). R07 draws no carried item |
| Survival tier effects, Stats | The tier effects grant Survival.Tier.Debuff.\<Meter>.Tier\<N>, and their header says Doc R07 reads them to slow walking. Stats raises Stats.State.LowHealth through minimal replication | Step 5: one speed row per tag |
| UEquipmentComponent, UEquipmentSettings, UDA\_ArmorStackLayout | The component is on the PlayerState (findFor(player), getArmorStack(), getArmorStackCap()). The settings point at the layout: a socketName and an offset per stack position tag. The Equipment messages carry the itemId | Step 14 reads them. No new layout asset |
| UItemCatalogSubsystem, UDA\_ItemDefinition | getDefinition(itemId). Fields worldMesh and armorMesh (static meshes) and outfitMesh (skeletal mesh) | Step 14 |
| The settings classes | UCarrySettings, UEquipmentSettings, UCombatSettings, UInventorySettings, UCraftingSettings and USurvivalSettings are UDeveloperSettings with Config = Game, DefaultConfig and a static get() | UCharacterAnimationSettings follows the pattern (Step 2) |
| Ability blocking | ActivationBlockedTags hard-coded in each GA\_ constructor, tag tests in UCombatComponent::canAttack, cancel sets in AAwakenPlayerState::bindGatingEvents | Step 5 item 9 |
| UCombatComponent::getStance | A stopgap from IsSwimming() and IsCrouched() | Step 5 item 10 |
| XLog.h files | CarryLog.h, EquipmentLog.h, InventoryLog.h and SurvivalLog.h: a category, a role macro, InventoryLog::roleName | Step 1 |
| T\_Interaction\_Climb | Declared in InteractionFrameworkExtension | Step 9 uses it. R07 does not declare it |
| Not built | The Building framework (empty placeholders), the replicated life state of Doc B02, the hearing side of Doc B12, Awaken.Net.Emulate (Doc B20) | See problem 28 |

## 3. Architecture at a glance

### 3.1 What lives where

Names marked \* are PROPOSED (guide). Placement follows Doc B19 and the ownership test of Doc00 §3.

| Piece | Class | Lives on | State and replication | Spec |
| --- | --- | --- | --- | --- |
| Cosmetic mesh index | AAwakenPlayerState, property cosmeticMeshIndex (exists) | PlayerState | int32, COND\_None, not saved | 3.1, Doc B19 3.2 |
| Movement and locomotion | UAwakenMovementComponent (exists as a stub, moved into this folder, PROPOSED) | Character, every machine | locomotionState, climbKind, isStrugglingInCurrent: COND\_SkipOwner. climbAlphaByte and lookYawOffsetByte (uint8): COND\_SkipOwner. The owner derives its own values. Custom modes run inside prediction | 3.5 to 3.8, 3.14 to 3.17 |
| Breath | UBreathComponent\* | Character | Counter on the host. Value to the owner only (COND\_OwnerOnly) | Amendments A85, A112 |
| Presentation | UAwakenAnimInstance\* | Skeletal mesh | None. Reads state, never decides | 4.2 |
| Outfit and armor | UCharacterVisualsComponent\* | Character | None. Follows the Equipment messages | 3.12, 3.13 |
| Death presentation | FS\_DeathPresentation\* | Character | COND\_None, repnotify | 3.11 |
| Content | DA\_CharacterMeshPool, DA\_WeaponAnimSet, DA\_ClimbKind, DA\_ClimbAnimSet, DA\_MovementTuning\*, DA\_ContextMontageMapping\* | Content | Primary Data Assets with soft references (Doc02 19.8) | 3.1 to 3.4, 3.10, 3.17 |

### 3.2 Three rules to keep in mind for every step

- **Animation is presentation.** The AnimInstance reads state and plays. It never owns cost, cooldown, damage or timing logic (4.2, Doc02 13).
- **State reaches every machine by replication, and messages are raised locally from it** (Doc02 19.2). The listen-server host never receives an OnRep, so it raises the message directly on the authority path. Forgetting this is the classic host-only bug.
- **Server decisions use state and timers, never notify timing** (3.9). Notifies drive sound, effects and footsteps.

### 3.3 What R07 reads and sends

| R07 reads | How it arrives | What R07 does with it |
| --- | --- | --- |
| Action.Sprint, Action.Crouch, Action.Dodge, Action.WeaponCharge | Loose tags on the ability system component, replicated | Enter the matching state, apply speed |
| Carry.State.Active, Stats.State.LowHealth, Dialogue.State.Active, Player.State.Incapacitated | Same | Speed rules, carry pose, input lock, Downed lock |
| The wielded item (Doc R01 GetHeldItem) | HeldItem component on the Character | Weapon animation set |
| E\_PlayerLifeState (Doc B02) | Replicated COND\_None | Downed, Restrained and Arriving poses |
| Equipment.\* messages (Doc R05) | Local on every machine, from replicated state | Outfit and armor visuals |
| Water queries (Doc B21 C.2) | Calls on the local machine, through UWaterRegistrySubsystem::get(world) | Swim, Dive, ice rule, current |
| Combat.DamageApplied, Combat.HPDepleted, Combat.Death, Combat.WeaponBroke (Doc R03) | Server messages. WeaponBroke: server, then local to the owner | End a climb or ride, death presentation, break montage |
| Building.Piece.Collapsed and Building.Piece.Destroyed (Doc B01) | Server messages | End a climb with PieceLost |
| UCombatComponent::onAttackStarted, and Cosmetic.Received for Cosmetic.Event.Combat.Shot, WeaponBroke and Swing (PROPOSED) (Doc R03, Doc B21) | A delegate on the owner. The cosmetic channel is local on every machine | Attack, shot and break montages (Step 12) |

**R07 sends:** Locomotion.StateChanged and Character.MeshAssigned (both local on every machine); damage as DamageType.Fall and DamageType.Drowning through Doc R03; movement noise through UCombatServices::reportNoise, the seam for Doc B12; footstep and landing notifies that Doc R09 plays.

## 4. The build

### Step 1 — Folders, log category, enums, structs and tags

**Goal.** Everything the later steps include exists, in the layout of Doc02 20.3.

**Build.**

1. Use the existing module TheAwaken (problem 21). The folder CharacterAnimationFramework already exists with ten empty files (section 2.1). Fill them and create the rest of this tree beside them, including the 01Structs and 04Delegates folders, which do not exist yet. Never create a second tree. The same tree exists under Public/ and Private/. One file per category holds every type of that category (20.3).

```
Public/CharacterAnimationFramework/
    00Enums/E_CharacterAnimationFramework.h        (exists, empty)
    01Structs/S_CharacterAnimationFramework.h      (new folder)
    02Tags/T_CharacterAnimationFramework.h         (exists, empty; the .cpp is under Private/02Tags, exists, empty)
    03Interfaces/BPI_Climbable.h                   (exists, empty)
    04Delegates/D_CharacterAnimationFramework.h    (new folder)
    AwakenMovementComponent.h                      (moved here from GameFrameworkClassTable, PROPOSED)
    AwakenAnimInstance.h
    BreathComponent.h  CharacterVisualsComponent.h
    DA_CharacterMeshPool.h  DA_WeaponAnimSet.h  DA_ClimbKind.h  DA_ClimbAnimSet.h   (exist, empty)
    DA_MovementTuning.h  DA_ContextMontageMapping.h
    UCharacterAnimationSettings.h  CharacterAnimationLog.h
```

**Move the movement component (PROPOSED, problem 22).** Move UAwakenMovementComponent, the header and the source, from GameFrameworkClassTable into this folder, because R07 owns what it does, and change the include in AwakenCharacter.cpp. The class name and the class path /Script/TheAwaken.AwakenMovementComponent do not change, so the Blueprint that uses the component keeps working. Delete the empty B19 stub files and the empty placeholder pair AwakenCharacterMovementComponent.h and .cpp, so there is one component class and never two. If the designer decides against the move (7.2), leave the class where it is, delete only the placeholder pair, and put the code of Steps 5 to 11 in the existing files.

2. Declare the log category LogAwakenCharacter (Doc B22 3.6) in Public/CharacterAnimationFramework/CharacterAnimationLog.h, the way CarryLog.h and EquipmentLog.h do it: the category, and a macro whose every line names Host, Client or Offline through the project's InventoryLog::roleName(worldContext) (problem 38). Define the category in CharacterAnimationLog.cpp.
3. Add the three enums, the structs and the delegate below.
4. Register the tags in the table. R07 owns only the Locomotion and Character tags. Every other tag is owned elsewhere: include the owner's tag header and never declare it again (Doc00 2.2).

**Code.**

```cpp
// 00Enums/E_CharacterAnimationFramework.h
UENUM(BlueprintType)
enum class E_LocomotionState : uint8{
    Idle,
    Walk,
    Sprint,
    Crouch,
    Jump,
    Dodge,
    Climb,
    Swim,
    Dive,
    Squeeze,
    RopeRide
};

UENUM(BlueprintType)
enum class E_ClimbEndReason : uint8{
    ReachedTop,
    ReachedBottom,
    Jumped,
    Hit,
    PieceLost,
    HealthZero,
    Disconnected
};

// PROPOSED (guide): the byte stored in MOVE_Custom
UENUM()
enum class E_CustomMoveMode : uint8{
    None,
    Climb,
    Squeeze,
    RopeRide,
    Dodge
};
```

```cpp
// 01Structs/S_CharacterAnimationFramework.h
USTRUCT(BlueprintType)
struct FS_ClimbRoute{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FVector bottomPoint = FVector::ZeroVector;

    UPROPERTY(BlueprintReadWrite)
    FVector topPoint = FVector::ZeroVector;

    UPROPERTY(BlueprintReadWrite)
    FVector facing = FVector::ForwardVector;

    UPROPERTY(BlueprintReadWrite)
    FGameplayTag climbKind;

    // PROPOSED (guide, problem 8): true for a free-climb special surface
    UPROPERTY(BlueprintReadWrite)
    bool requiresUnlock = false;
};

USTRUCT(BlueprintType)
struct FS_LocomotionStateChanged{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    E_LocomotionState oldState = E_LocomotionState::Idle;

    UPROPERTY(BlueprintReadWrite)
    E_LocomotionState newState = E_LocomotionState::Idle;
};

USTRUCT(BlueprintType)
struct FS_CharacterMeshAssigned{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 playerId = 0;

    UPROPERTY(BlueprintReadWrite)
    int32 meshIndex = 0;
};

USTRUCT(BlueprintType)
struct FS_FallInfo{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    float fallDistance = 0.0f;

    UPROPERTY(BlueprintReadWrite)
    float fallSpeed = 0.0f;
};

// PROPOSED (guide, problem 11): replicated once, read by every machine
USTRUCT()
struct FS_DeathPresentation{
    GENERATED_BODY()

    UPROPERTY()
    bool isDead = false;

    UPROPERTY()
    FVector_NetQuantizeNormal impulseDirection;

    UPROPERTY()
    uint8 impulseStrength = 0;

    UPROPERTY()
    FName hitBone;
};
```

```cpp
// 02Tags/T_CharacterAnimationFramework.h  (the .cpp holds the matching UE_DEFINE_GAMEPLAY_TAG lines)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Walk);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Crouch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Jump);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Dodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Climb);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Swim);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Dive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Squeeze);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_RopeRide);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_StateChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_ClimbKind_Ladder);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_ClimbKind_Rope);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Character_MeshAssigned);

// T_CharacterAnimationFramework.cpp
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Idle, "Locomotion.State.Idle");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Walk, "Locomotion.State.Walk");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Sprint, "Locomotion.State.Sprint");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Crouch, "Locomotion.State.Crouch");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Jump, "Locomotion.State.Jump");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Dodge, "Locomotion.State.Dodge");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Climb, "Locomotion.State.Climb");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Swim, "Locomotion.State.Swim");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Dive, "Locomotion.State.Dive");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_Squeeze, "Locomotion.State.Squeeze");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_State_RopeRide, "Locomotion.State.RopeRide");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_StateChanged, "Locomotion.StateChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_ClimbKind_Ladder, "Locomotion.ClimbKind.Ladder");
UE_DEFINE_GAMEPLAY_TAG(T_Locomotion_ClimbKind_Rope, "Locomotion.ClimbKind.Rope");
UE_DEFINE_GAMEPLAY_TAG(T_Character_MeshAssigned, "Character.MeshAssigned");
```

```cpp
// 04Delegates/D_CharacterAnimationFramework.h
DECLARE_MULTICAST_DELEGATE_TwoParams(FD_LocomotionStateChanged, E_LocomotionState, E_LocomotionState);

```

```cpp
// Public/CharacterAnimationFramework/CharacterAnimationLog.h
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCharacter, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: CHARACTER_LOG(Log, this, "text %d", value);
#define CHARACTER_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenCharacter, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
```

| Tag | Owner | Status |
| --- | --- | --- |
| Locomotion.State.Idle, Walk, Sprint, Crouch, Jump, Dodge, Climb, Swim, Dive, Squeeze, RopeRide | R07 | Mirrors E\_LocomotionState (5). Dodge added by R04-R08-IG5 |
| Locomotion.StateChanged | R07 | Message. Local on every machine |
| Locomotion.ClimbKind.Ladder, Locomotion.ClimbKind.Rope | R07 | PROPOSED, Index A117. A new kind is a new leaf plus a new DA\_ClimbKind |
| Character.MeshAssigned | R07 | Message. Local on every machine |
| Action.*, Carry.State.Active, Stats.State.LowHealth, Dialogue.State.Active, Player.State.Incapacitated, Progression.Ability.Climbing, Interaction.Climb, Interaction.FailReason.*, GameplayCue.Action.*, DamageType.* | R04, B07, R08, R11, B02, R06, B11/B18, R04, R03 | Referenced only. Several are PROPOSED in the Tag Registry |

**Done when.** The project compiles with the filled files. The Locomotion and Character tags appear in the tag picker. A second declaration of any tag fails the build, because only one owner declares it.

### Step 2 — Data assets and the data check

**Goal.** All content is data before any code reads it (Doc00 2.3, Doc02 19.8). Each asset is a Primary Data Asset with a PrimaryAssetId and soft references to heavy assets. The C++ type carries the U prefix (UDA\_ClimbKind). The editor shows DA\_ClimbKind.

**Build.** Create the six asset classes, then the content instances. Four of the class files already exist in the folder, empty: fill them.

| Asset | Fields | Instances |
| --- | --- | --- |
| DA\_CharacterMeshPool | meshes: soft references to skeletal meshes. Every mesh uses the one project skeleton (0.1) | One pool |
| DA\_WeaponAnimSet | weaponType (E\_WeaponType, Doc R03 5), linked animation layer class, attack montages, draw and release montages (Bow, Crossbow), reload montage (Crossbow, Firearm), shot montage (Firearm), break montage (3.10) | One per E\_WeaponType: Melee, Bow, Crossbow, Firearm, Thrown. Unarmed is a Melee weapon and uses the Melee set (Doc R01 3.10). E\_WeaponType is declared in ItemInventoryFramework/00Enums/E\_ItemInventoryFramework.h and has a None value (nothing wielded, or not a weapon). None has no set of its own and resolves to Unarmed (Step 12) |
| DA\_ClimbKind | kindTag, animSet, climbSpeedUp, climbSpeedDown, climbLookLimit, mount offsets at the bottom and the top | Ladder, Rope (3.17) |
| DA\_ClimbAnimSet | mountBottom, mountTop, climbUp (loop), climbDown (loop), hold, dismountTop, dismountBottom, plus authoredSpeedUp and authoredSpeedDown (PROPOSED, guide: the loops need them for the play rate in Step 12) | Ladder set, Rope set |
| DA\_MovementTuning\* | walkSpeed, sprintSpeed, crouchSpeed; speedRules (a tag and a multiplier, for the tag-driven slowdowns only, Step 5); handSocketName (PROPOSED, Step 14); turnInPlaceAngle; ropeRideLookLimit; strongCurrentThreshold; strongCurrentSpeedFactor; safe fall distance and speed; fall damage curve; climbEndingDamageTypes; movement noise table; baseBreathSeconds, extendedBreathSeconds, breathRefillSeconds, drowning damage amount and interval | One asset. Starting values: breath 30, 120 and 10 seconds (approved starting data, A85). Every other number is tuning (Doc00 2.7) |
| DA\_ContextMontageMapping\* | Per row: sourceMessageTag, montage, playOnAllMachines. Same pattern as DA\_ScreenEffectMapping (Doc B04 6.1) | One asset (Step 15) |

The dash distance of Dodge is data of Doc R04. Do not copy it into DA\_MovementTuning.

**The settings class (PROPOSED, problem 31).** Combat, Equipment and Carry each reach their data through a UDeveloperSettings class (UCombatSettings, UEquipmentSettings, UCarrySettings: Config = Game, DefaultConfig, a static get(), soft references). R07 does the same with UCharacterAnimationSettings, in Public/CharacterAnimationFramework/, shown in Project Settings as Awaken Character Animation. It holds three soft references: the mesh pool, the movement tuning and the context montage mapping. Nothing is read from a Blueprint class default. A component that needs the tuning loads it from the settings in BeginPlay and keeps it in a UPROPERTY, so the garbage collector cannot drop an asset that only a soft reference points at (UCombatServices holds its tuning the same way).

```cpp
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Character Animation"))
class THEAWAKEN_API UCharacterAnimationSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    static const UCharacterAnimationSettings* get(){
        return GetDefault<UCharacterAnimationSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_CharacterMeshPool> meshPool;

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_MovementTuning> movementTuning;

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_ContextMontageMapping> contextMontageMapping;

    const UDA_CharacterMeshPool* loadMeshPool() const{
        return meshPool.LoadSynchronous();
    }

    const UDA_MovementTuning* loadMovementTuning() const{
        return movementTuning.LoadSynchronous();
    }
};
```

**Code.** One asset class shows the pattern. Do not give numeric defaults in code: the data check rejects an unset value.

```cpp
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_ClimbKind : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FGameplayTag kindTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TSoftObjectPtr<UDA_ClimbAnimSet> animSet;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float climbSpeedUp = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float climbSpeedDown = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    float climbLookLimit = 0.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FVector mountBottomOffset = FVector::ZeroVector;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FVector mountTopOffset = FVector::ZeroVector;

    // engine name: registers the asset with the Asset Manager
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
```

**Data check** (Doc02 19.8). It runs at build time and before a release, and it fails on any of these. Put the per-asset checks in IsDataValid (*engine name*, **verify** the 5.8 signature) and the cross-asset checks in one automation test.

- The mesh pool is empty, holds an empty entry, or holds a mesh that does not use the project skeleton.
- An E\_WeaponType value other than None has no DA\_WeaponAnimSet.
- A Locomotion.ClimbKind.\* leaf has no DA\_ClimbKind, two assets share a kindTag, an animation slot is empty, or a climb speed is 0 or less.
- A duplicate or empty PrimaryAssetId.
- A soft reference of UCharacterAnimationSettings is empty (the mesh pool, the tuning or the montage mapping).

**Done when.** The assets are saved and registered. Validate All reports no error. Deleting one climb animation makes the check fail.

### Step 3 — The Character class and its components

**Goal.** The one Character class uses the custom movement component and owns the R07 parts.

**Build.**

1. The Character class itself comes from the Game Framework build (Doc B19 6, name AAwakenCharacter, which exists). Add only the R07 parts to it.
2. The Character's constructor already installs UAwakenMovementComponent as the movement component. Add nothing for it here. The class moves into this folder in Step 1 (PROPOSED) and Step 5 fills it.
3. Add the outfit mesh component, the visuals component and the breath component. Both meshes use the one skeleton, so the outfit follows the body by leader pose (*engine name* SetLeaderPoseComponent, **verify**). Whether the outfit replaces the body mesh or follows it is not decided in the spec (3.12). Following is the safer start, because the cosmetic mesh and the outfit change independently.
4. GetAbilitySystemComponent (*engine name*) already forwards to the PlayerState for a player (Doc B19 3.2). The NPC branch, the pawn's own component (Doc B19 3.8), belongs to the enemy build of Doc B12. Do not change the function here.
5. The camera rig is not added here. Doc B04 attaches it to the head socket (Doc B04 2).
6. Add the members that later steps use (the code below). appliedMeshIndex starts at INDEX\_NONE, so the first refresh always applies, even for index 0 (Step 4). deathPresentation is the replicated death struct and lastHitDirection, lastHitStrength and lastHitBone live on the host only (Step 13). The data references are not members: UCharacterAnimationSettings holds them (Step 2, problem 31), and each component that needs the tuning loads it in BeginPlay. The movement component and the breath component each cache the Character's UCombatComponent in BeginPlay (FindComponentByClass, *engine name*), so a call to applyDamage never searches.

**Code.**

```cpp
// AAwakenCharacter::AAwakenCharacter already exists and already installs UAwakenMovementComponent.
// Add only these lines at the end of its body:
    outfitMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("OutfitMesh"));
    outfitMesh->SetupAttachment(GetMesh());
    visuals = CreateDefaultSubobject<UCharacterVisualsComponent>(TEXT("Visuals"));
    breath = CreateDefaultSubobject<UBreathComponent>(TEXT("Breath"));

UAwakenMovementComponent* AAwakenCharacter::getAwakenMovement() const{
    return Cast<UAwakenMovementComponent>(GetCharacterMovement());
}

// AwakenCharacter.h: the members added for R07 (the data references are in UCharacterAnimationSettings, Step 2)
UPROPERTY(ReplicatedUsing = OnRep_deathPresentation)
FS_DeathPresentation deathPresentation;

int32 appliedMeshIndex = INDEX_NONE; // a sentinel: index 0 must still apply the first time

// host only, not replicated: the last damage event while the character is alive (Step 13)
FVector lastHitDirection = FVector::ZeroVector;
uint8 lastHitStrength = 0;
FName lastHitBone;

bool isRagdolling = false;
```

**Done when.** The Character spawns with its default mesh. A log line at BeginPlay (*engine name*) prints the role and the class of the movement component.

### Step 4 — Cosmetic mesh assignment (3.1)

**Goal.** Each player gets a random mesh when joining a session. Every machine shows it. Nothing is saved and nothing tracks which meshes are in use.

**Build.**

1. The host picks the index when the player joins. Players may share a mesh (designer-confirmed). The pick is made again every session and is never saved (problem 1).
2. Use the existing cosmeticMeshIndex on AAwakenPlayerState (int32, replicated COND\_None, repnotify) and its existing OnRep\_cosmeticMeshIndex, which is a stub today. Add no second property.
3. Apply the mesh on every machine from three entry points, because the Character and the PlayerState can arrive in either order and the host receives no OnRep: the Character's OnRep\_PlayerState (*engine name*, clients), the Character's PossessedBy (*engine name*, the host, including every respawn) and the PlayerState's OnRep\_cosmeticMeshIndex. All three call refreshCosmeticMesh(). Load the mesh through the Asset Manager (soft reference).
4. From OnRep\_cosmeticMeshIndex raise the local message Character.MeshAssigned with FS\_CharacterMeshAssigned. On the host, call OnRep\_cosmeticMeshIndex yourself after setting the value (3.2).
5. A respawn creates a new Character. The PlayerState stays, so the same mesh is applied again. The new Character starts with appliedMeshIndex at INDEX\_NONE, so refreshCosmeticMesh applies the mesh even though the index did not change.
6. An empty pool is a data error. Log an Error, keep index 0 and carry on.
7. Read the pool from UCharacterAnimationSettings (Step 2), never from the Character's Blueprint defaults. AAwakenGameMode sets DefaultPawnClass to the native AAwakenCharacter class, so GetDefault\<AAwakenCharacter>(DefaultPawnClass) returns the native defaults, and a pool assigned in BP\_AwakenCharacter would read as empty on every join (problem 31).

**Code.**

```cpp
// AAwakenGameMode::PostLogin already exists. Do not write a second one. Add this block to it, after the
// admission and kick path and immediately before the final Super::PostLogin(newPlayer). That call
// spawns the pawn, and PossessedBy must already see the index.
    if(AAwakenPlayerState* state = Cast<AAwakenPlayerState>(newPlayer->PlayerState)){
        state->assignRandomMesh(UCharacterAnimationSettings::get()->loadMeshPool());
    }

// AAwakenCharacter::PossessedBy (host) and AAwakenCharacter::OnRep_PlayerState (client) already exist.
// Add this line at the end of each, after the existing bindAbilitySystem() call:
    refreshCosmeticMesh();

void AAwakenPlayerState::assignRandomMesh(const UDA_CharacterMeshPool* pool){
    if(!HasAuthority()){
        return;
    }
    if(pool == nullptr || pool->meshes.Num() == 0){
        CHARACTER_LOG(Error, this, "mesh pool is empty, keeping mesh 0");
        cosmeticMeshIndex = 0;
    }else{
        cosmeticMeshIndex = FMath::RandRange(0, pool->meshes.Num() - 1);
    }
    OnRep_cosmeticMeshIndex();
}

void AAwakenPlayerState::OnRep_cosmeticMeshIndex(){
    FS_CharacterMeshAssigned payload;
    payload.playerId = GetPlayerId();
    payload.meshIndex = cosmeticMeshIndex;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Character_MeshAssigned, payload);
    if(AAwakenCharacter* character = GetPawn<AAwakenCharacter>()){
        character->refreshCosmeticMesh();
    }
}

void AAwakenCharacter::refreshCosmeticMesh(){
    const AAwakenPlayerState* state = GetPlayerState<AAwakenPlayerState>();
    if(state == nullptr || appliedMeshIndex == state->cosmeticMeshIndex){
        return;
    }
    const UDA_CharacterMeshPool* pool = UCharacterAnimationSettings::get()->loadMeshPool();
    if(pool == nullptr || !pool->meshes.IsValidIndex(state->cosmeticMeshIndex)){
        return;
    }
    appliedMeshIndex = state->cosmeticMeshIndex;
    const TSoftObjectPtr<USkeletalMesh> soft = pool->meshes[state->cosmeticMeshIndex];
    auto onLoaded = [this, soft](){
        GetMesh()->SetSkeletalMesh(soft.Get());
        visuals->onBodyMeshChanged();
    };
    UAssetManager::GetStreamableManager().RequestAsyncLoad(soft.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, onLoaded));
}
```

**Done when.** On a listen server with one client, each player sees the other with the assigned mesh. A player who joins late sees both correctly. A respawn keeps the mesh, on the host's own character as well as on a client's. A new session may change it. Save and reload never writes the index.

### Step 5 — The movement component: speed, tags and locomotion state

**Goal.** One place collects every speed multiplier. The component enters Sprint and Crouch from the Action tags. The locomotion state is replicated, and Locomotion.StateChanged is raised on every machine (3.5, 3.6).

**Build.**

1. Add FS\_SpeedRule (tag, multiplier) to S\_CharacterAnimationFramework.h and a UPROPERTY pointer to DA\_MovementTuning on the component, loaded from UCharacterAnimationSettings in BeginPlay (Step 2). In the constructor of UAwakenMovementComponent set NavAgentProps.bCanCrouch = true (the engine refuses Crouch() without it, *engine name*, problem 35) and call SetIsReplicatedByDefault(true) (section 5). Find the character's UCarryComponent with FindComponentByClass in BeginPlay and keep it as carry.
2. Bind the ability system. The Character already has a private bindAbilitySystem(), which PossessedBy (*engine name*, host) and OnRep\_PlayerState (client) call for a player. Add the movement component's own bindAbilitySystem(asc) and call it at the end of the Character's function. For an NPC, call it from BeginPlay. Register tag events (RegisterGameplayTagEvent, *engine name*) for Action.Sprint, Action.Crouch, Action.Dodge, Action.WeaponCharge, Carry.State.Active, Stats.State.LowHealth, Dialogue.State.Active and Player.State.Incapacitated. Each event marks the speed cache dirty. There is no polling (Doc02 5). Unregister in EndPlay, because the ability system on the PlayerState outlives the pawn.
3. Collect speed in getSpeedMultiplier() and nowhere else (3.5): the product of every rule in speedRules whose tag is present, times the strong-current factor (Step 7). The stack has two kinds of source (problem 7). Carry is not a rule: ask the character's UCarryComponent, whose getSpeedMultiplier() answers 1 when nothing is carried and the carrySpeedMultiplier of UCarrySettings otherwise, so R07 holds no carry number. Every other source is a row in speedRules, a tag and a multiplier: the Survival.Tier.Debuff.\<Meter>.Tier\<N> tags of the tiers that slow walking, Stats.State.LowHealth, and Action.WeaponCharge for aim (problem 15). The tag headers list Hunger tiers 1 to 3, Thirst tiers 1 to 3, Fatigue tiers 1 and 2 and Illness tiers 1 to 4. Which of them slow movement is the designer's choice (the table of Doc B03 says Hungry and Dehydrated slow it slightly, and the tier effects name Fatigue and Illness tier 3). Each tier effect grants only its own tag and only one tier per meter is active, so every tier that slows needs its own row. The multipliers are the designer's numbers.
4. Read Action.Sprint and Action.Crouch (3.6). Sprint selects the sprint speed in GetMaxSpeed. Crouch sets the engine's crouch request (bWantsToCrouch, *engine name*), so the capsule is resized by the engine and never by the ability. In the project the two tags come from ActivationOwnedTags on GA\_Sprint and GA\_Crouch, which hold no movement logic, so the abilities need no change. **Prediction (verify):** the tag reaches the owner when the ability activates and the host a round trip later, so the owner and the host can disagree on the speed for a few moves. Step 6 says how to measure that and what to do about it.
5. Lock input. While Dialogue.State.Active or Player.State.Incapacitated is present: no movement input, no jump (override CanAttemptJump, *engine name*), and velocity set to zero once. This covers the dialogue lock (Index A87) and the Downed player who cannot move at all (Doc B02 3.5).
6. Mirror the state as a tag. On the host, when the locomotion state changes, remove the old Locomotion.State.\* tag and add the new one with SetLooseGameplayTagCount(tag, 1, EGameplayTagReplicationState::TagOnly) on the ability system component (*engine names*, code below). UE 5.8 has no AddReplicatedLooseGameplayTag: the project's UCarryComponent sets the count this way, where one call counts on the host and replicates the tag, and Dialogue and Stats use AddLooseGameplayTag plus AddMinimalReplicationGameplayTag. A count, not add and remove, so a repeated call can never stack (problem 30). Docs R03 and R04 gate on these tags (problem 9). Remove the tag when the pawn goes.
7. Replicate locomotionState with COND\_SkipOwner and a repnotify. The owner never receives the host's value. It derives the state itself with computeLocomotionState() at the end of every move (OnMovementUpdated, *engine name*, on the owning client and on the host, never on a simulated proxy). Other machines receive the state by replication. Every path goes through setLocomotionState(), so the message is raised exactly once per change, on the host as well.
8. The speed cache members (cachedSpeedMultiplier and speedCacheDirty) are declared mutable, because getSpeedMultiplier() is const.
9. **Block the abilities while climbing and riding (problem 36).** The blocking is code in three places. Add T\_Locomotion\_State\_Climb and T\_Locomotion\_State\_RopeRide (R07's own tags) to: (a) ActivationBlockedTags in the constructors of GA\_Sprint, GA\_Crouch, GA\_Dodge, GA\_Block, GA\_Reload and GA\_WeaponCharge, which each list their tags there (GA\_Dodge holds Carry.State.Active, Player.State.Incapacitated and Dialogue.State.Active); (b) the tag tests of UCombatComponent::canAttack, with the reason T\_Combat\_FailReason\_NotAllowed, as it already does for Incapacitated, Dialogue, Dodge and Block; (c) AAwakenPlayerState::bindGatingEvents, which registers a tag event for the two tags and calls CancelAbilities(&cancelOnIncapacitatedTags), because ActivationBlockedTags stops only a new activation and a Sprint that is already running must end when the climb starts. That set already holds Sprint, Dodge, Block, Reload, WeaponCharge and Crouch.
10. **A state getter that is true on every machine (problem 34).** getLocomotionState() is a Query. On the owner and on the host (for every player) it returns the state derived in the last move. On a simulated proxy it returns the replicated value. Two readers need it: Doc B17's bag check, which cannot use the mirror tag because that tag reaches the owner a round trip late, and UCombatComponent::getStance(), which today answers from IsSwimming() and IsCrouched(). The PROPOSED edit of Combat: map the state to a Camera.Stance.\* tag through stanceByLocomotionState of UDA\_FirstPersonCameraConfig, whose keys are the entry names of E\_LocomotionState (UEnum::GetNameStringByValue gives them). The entry names are a contract with the Camera's data check, so never rename one.
11. The mirror-tag code. mirrorTagFor() is a small map from each E\_LocomotionState value to its Locomotion.State.\* tag.

```cpp
void UAwakenMovementComponent::syncMirrorTag(E_LocomotionState oldState, E_LocomotionState newState){
    UAbilitySystemComponent* ability = abilitySystem.Get();
    if(ability == nullptr || !CharacterOwner->HasAuthority()){
        return;
    }
    // 5.8 has no AddReplicatedLooseGameplayTag. One call counts on the host and replicates the tag. A count cannot stack.
    ability->SetLooseGameplayTagCount(mirrorTagFor(oldState), 0, EGameplayTagReplicationState::TagOnly);
    ability->SetLooseGameplayTagCount(mirrorTagFor(newState), 1, EGameplayTagReplicationState::TagOnly);
}
```

**Code.**

```cpp
float UAwakenMovementComponent::getSpeedMultiplier() const{
    if(!speedCacheDirty){
        return cachedSpeedMultiplier;
    }
    float result = carry != nullptr ? carry->getSpeedMultiplier() : 1.0f; // UCarryComponent (Doc B07): 1 when nothing is carried
    const UAbilitySystemComponent* ability = abilitySystem.Get();
    if(ability != nullptr && tuning != nullptr){
        for(const FS_SpeedRule& rule : tuning->speedRules){
            if(ability->HasMatchingGameplayTag(rule.tag)){
                result *= rule.multiplier;
            }
        }
        if(isStrugglingInCurrent){
            result *= tuning->strongCurrentSpeedFactor;
        }
    }
    cachedSpeedMultiplier = result;
    speedCacheDirty = false;
    return result;
}

float UAwakenMovementComponent::GetMaxSpeed() const{ // engine name
    float base = Super::GetMaxSpeed();
    if(MovementMode == MOVE_Walking && tuning != nullptr){
        if(hasTag(T_Action_Sprint)){
            base = tuning->sprintSpeed;
        }else if(IsCrouching()){
            base = tuning->crouchSpeed;
        }else{
            base = tuning->walkSpeed;
        }
    }
    return base * getSpeedMultiplier();
}

void UAwakenMovementComponent::setLocomotionState(E_LocomotionState newState){
    if(newState == locomotionState){
        return;
    }
    const E_LocomotionState oldState = locomotionState;
    locomotionState = newState;
    onLocomotionStateApplied(oldState, newState);
}

void UAwakenMovementComponent::OnRep_locomotionState(E_LocomotionState oldState){
    onLocomotionStateApplied(oldState, locomotionState);
}

void UAwakenMovementComponent::onLocomotionStateApplied(E_LocomotionState oldState, E_LocomotionState newState){
    if(oldState == newState){
        return;
    }
    syncMirrorTag(oldState, newState); // host only
    onStateChanged.Broadcast(oldState, newState); // FD_LocomotionStateChanged, bound by the AnimInstance
    FS_LocomotionStateChanged payload;
    payload.oldState = oldState;
    payload.newState = newState;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Locomotion_StateChanged, payload);
}

E_LocomotionState UAwakenMovementComponent::computeLocomotionState() const{
    if(tuning == nullptr){
        return E_LocomotionState::Idle;
    }
    if(MovementMode == MOVE_Swimming){
        return isDiving ? E_LocomotionState::Dive : E_LocomotionState::Swim;
    }
    if(MovementMode == MOVE_Falling){
        return E_LocomotionState::Jump;
    }
    if(MovementMode == MOVE_Custom){
        return stateOfCustomMode(static_cast<E_CustomMoveMode>(CustomMovementMode)); // Climb, Squeeze, RopeRide or Dodge
    }
    if(IsCrouching()){
        return E_LocomotionState::Crouch;
    }
    const bool moving = Velocity.Size2D() > tuning->movingSpeedThreshold;
    if(hasTag(T_Action_Sprint) && moving){
        return E_LocomotionState::Sprint;
    }
    return moving ? E_LocomotionState::Walk : E_LocomotionState::Idle;
}

void UAwakenMovementComponent::OnMovementUpdated(float deltaSeconds, const FVector& oldLocation, const FVector& oldVelocity){ // engine name
    Super::OnMovementUpdated(deltaSeconds, oldLocation, oldVelocity);
    if(CharacterOwner != nullptr && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy){
        setLocomotionState(computeLocomotionState()); // the owner and the host. A proxy takes the replicated value
    }
}
```

**Done when.** In data only, a rule for Carry.State.Active slows a carrying player and a rule for Stats.State.LowHealth slows a hurt one. Idle to Walk to Sprint raises Locomotion.StateChanged on the host and on the client with the same pair of states. Opening a dialogue freezes the player and closing it frees them. On the owning client the state never flips back after a host update.

### Step 6 — Prediction for the custom modes

**Goal.** Climb, Squeeze and Dodge are entered and left through the component's own move, so the owning client predicts them and the host corrects them. This avoids the stutter of a mode run outside prediction (3.5, review R07-02, M-07), which 3.5 leaves to this guide. This is the riskiest step. Build it before any custom mode and test it first.

| Mode | Entered by | Predicted on the owner | Note |
| --- | --- | --- | --- |
| Walk, Jump | Engine rules | Yes | |
| Sprint, Crouch | The Action tags (ActivationOwnedTags) | Partly | Crouch uses the engine's saved flag. Sprint and the crouch speed depend on a tag that reaches the host a round trip after the owner. **Verify** with the correction count (Done when). Fallback: a compressed flag in the saved move (below) |
| Swim, Dive | The water check inside the move (Step 7) | Yes | PROPOSED (guide): the engine's swimming mode, with Dive as a state inside it |
| Squeeze | The narrow-gap trace inside the move | Yes | Never while Carry.State.Active (3.6, Index A93) |
| Climb | A request that rides inside the move (below) | Yes | The hardest case |
| Dodge | GA\_Dodge on the host calls beginDodge (Step 10) | No | Enemies only in version one, so no owning client exists. Host-run and replicated like any AI movement |
| RopeRide | Doc B09 on the host (Step 10) | No | The owner follows the host. The position is computed from replicated server time, and the host may ignore the owner's position errors while the ride lasts (item 9) |

**Build.**

1. **The request rides in the move.** If the owner sent an RPC and then changed mode, the RPC and the moves could arrive in either order and the host would disagree with the owner for a few frames. Instead the owner writes the request into the move it is about to send, and the host reads it in the same move. The engine's compressed flags are too small to carry a target, so extend the network move data (FCharacterNetworkMoveData and its container, *engine names*, **verify** in 5.8).
2. Subclass the saved move (FSavedMove\_Character) with a climb request (E\_ClimbRequest: None, Begin, Release) and a target. Add E\_ClimbRequest to E\_CharacterAnimationFramework.h. Override Clear, SetMoveFor, PrepMoveFor and CanCombineWith (*engine names*). **CanCombineWith must return false for a move that carries a request**, or the engine merges the request away.
3. Return that saved-move type from the client prediction data (GetPredictionData\_Client and a FNetworkPredictionData\_Client\_Character subclass whose AllocateNewMove makes it, *engine names*).
4. Read the request in UpdateCharacterStateBeforeMovement (*engine name*), which runs in the same move on the owner and on the host. Begin validates with canBeginClimb and starts the climb (Step 9). Release ends it with the reason Jumped.
5. Implement PhysCustom (*engine name*) as a switch on the E\_CustomMoveMode byte. The same code runs on both sides from the same inputs.
6. Keep custom state recoverable from position. A correction restores only location, velocity and mode, so the position along a climb route is recomputed from the location at the start of every climb move (Step 9).
7. A refused request changes nothing. The host sends the failure reason, an Interaction.FailReason tag, to the owner with one client RPC so the prompt can explain it (Doc02 6).
8. NPCs, enemies and remote players (simulated proxies). Their custom modes run on the host and, for a player, in the owner's own move. A proxy never predicts, but the engine's simulated-proxy path (SimulateMovement, *engine name*) may still call PhysCustom for a replicated custom mode. **Verify** in the 5.8 source whether it does. Whatever the answer, guard it: PhysCustom returns at once on a ROLE\_SimulatedProxy, so a proxy never moves a climber, a squeezer or a dodger by itself. Other machines show the position that the host replicates and animate from the engine's replicated movement mode and our replicated locomotion state. RopeRide is the one exception, because its position is a function of replicated time (Step 10).
9. **RopeRide and corrections (PROPOSED, verify).** The owner's own moves know nothing about a ride until the host's state reaches it, and the ride position depends on the client's estimate of the server time, so small differences can turn into a stream of corrections at ride speed. PROPOSED: while a ride lasts, the host sets bIgnoreClientMovementErrorChecksAndCorrection (*engine name*, **verify**) on the rider's movement component, so the host does not correct the owner's position, and the owner computes the same ride position from replicated time. endRopeRide clears the flag first, before any placement or fall, so the ending is an ordinary correction. Measure the corrections during a ride (Done when).
10. **Network move data (verify against the 5.8 headers).** Subclass FCharacterNetworkMoveData with climbRequest and climbTarget. Override ClientFillNetworkMoveData to copy them from FAwakenSavedMove, and Serialize to write both, with the target as an object reference so the host finds the piece without a search. Subclass the container (FCharacterNetworkMoveDataContainer) so that it points at the subclass storage, and install it in the component's constructor with SetNetworkMoveDataContainer (*engine names*). Without this the request never leaves the owner.
11. **Owner cleanup.** If a correction from the host takes the owner out of the Climb mode (the host ended the climb), the owner must not keep a climb target for a mode it is no longer in. In OnMovementModeChanged (*engine name*), when the old mode was Climb and the new one is not, clear climbTarget and climbKind on the owner too. The host's endClimb already does it for the host.

**Code.**

```cpp
struct FAwakenNetworkMoveData : public FCharacterNetworkMoveData{
    E_ClimbRequest climbRequest = E_ClimbRequest::None;
    TWeakObjectPtr<AActor> climbTarget;

    virtual void ClientFillNetworkMoveData(const FSavedMove_Character& clientMove, ENetworkMoveType moveType) override; // copies from FAwakenSavedMove
    virtual bool Serialize(UCharacterMovementComponent& movement, FArchive& archive, UPackageMap* packageMap, ENetworkMoveType moveType) override; // writes the request and the target as an object reference
};

class FAwakenSavedMove : public FSavedMove_Character{
public:
    E_ClimbRequest climbRequest = E_ClimbRequest::None;
    TWeakObjectPtr<AActor> climbTarget;

    virtual void Clear() override;
    virtual void SetMoveFor(ACharacter* character, float deltaTime, const FVector& newAccel, FNetworkPredictionData_Client_Character& clientData) override;
    virtual void PrepMoveFor(ACharacter* character) override;
    virtual bool CanCombineWith(const FSavedMovePtr& newMove, ACharacter* character, float maxDelta) const override;
};

bool FAwakenSavedMove::CanCombineWith(const FSavedMovePtr& newMove, ACharacter* character, float maxDelta) const{
    const FAwakenSavedMove* other = static_cast<const FAwakenSavedMove*>(newMove.Get());
    if(climbRequest != E_ClimbRequest::None || other->climbRequest != E_ClimbRequest::None){
        return false;
    }
    return FSavedMove_Character::CanCombineWith(newMove, character, maxDelta);
}

void UAwakenMovementComponent::UpdateCharacterStateBeforeMovement(float deltaSeconds){ // engine name
    consumeClimbRequest();
    updateWaterState();
    updateSqueezeState();
    Super::UpdateCharacterStateBeforeMovement(deltaSeconds);
}

void UAwakenMovementComponent::PhysCustom(float deltaTime, int32 iterations){ // engine name
    const E_CustomMoveMode mode = static_cast<E_CustomMoveMode>(CustomMovementMode);
    if(CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy && mode != E_CustomMoveMode::RopeRide){
        return; // a proxy shows what the host replicates and never runs a custom mode itself
    }
    switch(mode){
        case E_CustomMoveMode::Climb:
            physClimb(deltaTime);
            break;
        case E_CustomMoveMode::Squeeze:
            physSqueeze(deltaTime);
            break;
        case E_CustomMoveMode::Dodge:
            physDodge(deltaTime);
            break;
        case E_CustomMoveMode::RopeRide:
            physRopeRide(deltaTime);
            break;
        default:
            break;
    }
}
```

**Done when.** Run with a bad network (Net PktLag=100, Net PktLoss=5 and p.NetShowCorrections 1 until Awaken.Net.Emulate exists, see section 1). Begin and release a climb: the owner does not snap. A refused begin (hands full) leaves the owner standing and logs the reason tag. The number of corrections per minute while climbing is logged and is close to the number while walking. The same count is logged for sprinting, for crouching and for a rope ride, and each one is close to the walking baseline. If sprinting or crouching is not close, use the fallback: a compressed flag in the saved move (GetCompressedFlags and UpdateFromCompressedFlags, *engine names*), set by the owner from the same tag and read by the host in place of its own tag.

### Step 7 — Water: Swim, Dive, solid ice, strong current and breath

**Goal.** Swim and Dive start on their own from a water body (3.6). A player on solid ice walks. A player in the water when the ice turns solid is lifted onto it. A strong current pushes, slows and shows the struggle (3.15). Diving has a breath limit (amendments A85, A112).

**Build.**

1. **Overlap count.** The capsule's begin and end overlap with the swim volume of AWaterBody (Doc B21 C.1) change overlappingWaterCount. This is the only trigger, so nothing is polled.
2. **Water check inside the move.** While the count is above zero, updateWaterState() runs inside UpdateCharacterStateBeforeMovement (Step 6), on the owner and on the host (Doc B21 C.4). The queries are in Doc B21 C.2. In the project they live on UWaterRegistrySubsystem, reached with UWaterRegistrySubsystem::get(world), so waterRegistry in the code below is that pointer, set in BeginPlay. Its functions are isLocationInWater, isFrozenWalkable, getFlowAt and isFreezing. R07 does not raise Water.Entered or Water.Exited. Doc B21 does, on the host.
   - Feet in water and **not** IsFrozenWalkable at the feet: Swim. This is the ice rule (B21-IG-8).
   - Eye point in water: Dive. The eye height for the swimming stance is Doc B04 data (Doc B04 3.1).
   - Otherwise leave the water: back to Falling, and the engine lands the character.
   - The two switches are beginSwim() and endSwim() (R07 4.1, problem 40), the same shape as beginSqueeze and endSqueeze in Step 10. beginSwim sets the engine's swimming mode and endSwim sets Falling. The locomotion state change that follows is logged at Log level (section 8.3), so the two functions log nothing themselves.
3. **applyIceLift(targetLocation).** Host only. AWaterBody (Doc B21 C.3) calls it for each character in the water when the ice collision turns on, with the point it worked out. Teleport the character there, set the mode to Falling and log it. The engine corrects the owner on the next move. Do not predict it. In the project AAwakenWaterBody::liftSwimmersOntoIce moves the swimmer itself today (TeleportTo, then SetMovementMode), and its comment names this as gap G8. Keep its computeIceLiftTarget. Replace the TeleportTo and SetMovementMode lines of liftSwimmersOntoIce with a call to applyIceLift on each swimmer's UAwakenMovementComponent, so that there is one lift and one log line.
4. **Strong current.** The flow comes from GetFlowAt (Doc B21 C.2). The strength for the threshold comes from Doc B14 getRiverStrength(BodyId), which is replicated, so the host and the owner compute the same push (Doc B14 3.7).
   - Always add the push to Velocity after the engine's velocity calculation (CalcVelocity, *engine name*, **verify**).
   - At or above strongCurrentThreshold (about 85 percent, data): also set isStrugglingInCurrent while the player has move input, and apply strongCurrentSpeedFactor through getSpeedMultiplier. Below it, push only (Index A100).
   - isStrugglingInCurrent is replicated COND\_SkipOwner (the owner computes it in its own move) and drives the struggle animation on the other machines. It is not a locomotion state, and E\_LocomotionState does not change (A100).
   - Whether a crossing still works is two numbers in data, the push and the slowed speed. If the push is stronger than the slowed walking speed, a crossing fails at the top of the range. NPCs are pushed by Doc B12, not here.
5. **Breath** (UBreathComponent, PROPOSED guide, problem 12). Add E\_BreathMode (Full, Draining, Refilling) and FS\_BreathState (mode, startTime, startValue, capacity, refillRate) to the enum and struct files.
   - The host owns the counter. On Dive start the capacity is the extended value when hasBreathExtension() is true, otherwise the base value. Start one timer for the moment breath runs out. When it fires, start a repeating timer at the drowning interval.
   - Each repeat sends damage to Doc R03 as DamageType.Drowning with no instigator (A112). R03 already refuses it during a dialogue, and Doc R08 floors health on Peaceful.
   - Leaving Dive cancels the timers and starts the refill, about 10 seconds to full (data).
   - Replicate FS\_BreathState to the owner only (COND\_OwnerOnly). The owner derives the value from it, and the indicator shows only while Dive (Doc B17). Never replicate a per-tick value (Doc02 8).
   - hasBreathExtension() is the one open point (problem 17). Start with a version that returns false and logs once, so the diving tool is a one-function change.
   - Breath is runtime state and is not saved. Short gameplay timers use real time (Doc02 19.4).

**Code.**

```cpp
void UAwakenMovementComponent::updateWaterState(){
    if(overlappingWaterCount <= 0 || waterRegistry == nullptr){
        return;
    }
    const FVector feet = getFeetLocation();
    const bool onSolidIce = waterRegistry->isFrozenWalkable(feet);
    const bool inWater = waterRegistry->isLocationInWater(feet) && !onSolidIce;
    if(inWater && MovementMode != MOVE_Swimming){
        beginSwim();
    }else if(!inWater && MovementMode == MOVE_Swimming){
        endSwim();
    }
    isDiving = inWater && waterRegistry->isLocationInWater(getEyeLocation());
}

void UAwakenMovementComponent::beginSwim(){
    SetMovementMode(MOVE_Swimming); // engine name
}

void UAwakenMovementComponent::endSwim(){
    SetMovementMode(MOVE_Falling);
}

void UAwakenMovementComponent::applyIceLift(const FVector& targetLocation){
    if(!CharacterOwner->HasAuthority()){
        return;
    }
    CharacterOwner->SetActorLocation(targetLocation, false, nullptr, ETeleportType::TeleportPhysics);
    SetMovementMode(MOVE_Falling);
    CHARACTER_LOG(Log, CharacterOwner, "ice lift to %s", *targetLocation.ToString());
}

float UBreathComponent::currentBreath() const{
    const float now = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    const float elapsed = now - state.startTime;
    switch(state.mode){
        case E_BreathMode::Draining:
            return FMath::Max(0.0f, state.startValue - elapsed);
        case E_BreathMode::Refilling:
            return FMath::Min(state.capacity, state.startValue + elapsed * state.refillRate);
        default:
            return state.capacity;
    }
}

void UBreathComponent::onDrowningTick(){
    FS_DamageEvent damage;
    damage.victim = GetOwner();
    damage.instigator = nullptr;
    damage.amount = tuning->drowningDamageAmount;
    damage.damageTypeTag = T_DamageType_Drowning;
    combat->applyDamage(damage); // Doc R03 4.1, host only
}
```

**Done when.** Walking into a river gives Swim on both machines, and going under gives Dive. On a frozen river the character walks. When the ice turns solid under a swimmer, the swimmer is lifted. At a strong current the character is pushed, slowed and struggles, and below the threshold it is only pushed. Staying under for the full breath time logs DamageType.Drowning events with no instigator, and breath refills in about 10 seconds at the surface.

### Step 8 — Falling, fall damage and the drop-ahead query (3.8)

**Goal.** The movement component detects landings and asks Combat for fall damage. No other framework repeats landing detection (Doc R03 3.8). isDropAhead answers the bag-open check of Doc B17.

**Build.**

1. Track the fall. When the mode becomes Falling (OnMovementModeChanged, *engine name*), set fallApexZ to the current height and raise it each move while the character is rising. Remember the downward velocity of the last move before landing, because the engine clears it when the character lands.
2. Override ProcessLanded (*engine name*). Build an FS\_FallInfo (distance = apex minus landing height, speed = the remembered downward speed), call the engine, then call onLanded(info).
3. onLanded runs on the host only. The host runs the same move, so it is authoritative. Severity is how far the distance and the speed each exceed their safe limit, taking the larger. Damage comes from the data curve. The limits and the curve are data (3.8). The severity rule is PROPOSED (guide).
4. Send the damage to Doc R03 as DamageType.Fall through applyDamage. Fall is body and environment damage, so Combat skips armor, clothes, Block and Dodge (Doc R03 3.9). Combat also attributes a lethal fall with no instigator to a recent enemy (Doc R03 3.10). Nothing to do here.
5. Which falls count. Every end of a mode that drops the character sets the apex to the height where it let go, so the fall rules run from there: Climb ending Jumped, Hit, PieceLost or HealthZero, and a RopeRide that ends early. The spec is silent on falling into water. The engine enters swimming instead of landing, so there is no damage. Confirm that this is intended.
6. isDropAhead(distance, depth) traces down from a point distance ahead of the character. It is true when nothing is hit within depth. Doc B17 3.6 owns both numbers and calls it once, when the bag key is pressed. Fall detection never uses it.

**Code.**

```cpp
void UAwakenMovementComponent::ProcessLanded(const FHitResult& hit, float remainingTime, int32 iterations){ // engine name
    FS_FallInfo info;
    info.fallDistance = fallApexZ - UpdatedComponent->GetComponentLocation().Z;
    info.fallSpeed = -lastFallVelocityZ;
    Super::ProcessLanded(hit, remainingTime, iterations);
    onLanded(info);
}

void UAwakenMovementComponent::onLanded(const FS_FallInfo& info){
    if(!CharacterOwner->HasAuthority() || tuning == nullptr){
        return;
    }
    const float amount = computeFallDamage(info);
    if(amount <= 0.0f){
        return;
    }
    FS_DamageEvent damage;
    damage.victim = CharacterOwner;
    damage.amount = amount;
    damage.damageTypeTag = T_DamageType_Fall;
    combat->applyDamage(damage);
    CHARACTER_LOG(Log, CharacterOwner, "fall damage %.1f after %.0f cm", amount, info.fallDistance);
}

bool UAwakenMovementComponent::isDropAhead(float distance, float depth) const{
    const FVector origin = getFeetLocation() + CharacterOwner->GetActorForwardVector() * distance;
    FHitResult hit;
    const FVector end = origin - FVector(0.0f, 0.0f, depth);
    const bool hitGround = GetWorld()->LineTraceSingleByChannel(hit, origin, end, ECC_Visibility);
    return !hitGround;
}
```

**Done when.** Stepping off a low ledge deals nothing. A high drop deals one Fall damage event, logged once on the host, and armor makes no difference (that part is Doc R03's test). A fall after releasing a climb is measured from the release height.

### Step 9 — Climbing a ladder, a climbing rope or a special surface (3.7, 3.17, 4.3)

**Goal.** Climb is gated and event-driven. Everything climbable offers a vertical route through one interface, and the kind asset decides the speed, the look limit and the animations. A climb ends in seven ways. Nothing in R07 names a ladder or a rope (3.17).

**Build.**

**9.1 The interface.** Two implementers: ABuildingPieceActor (Doc B01 6.2, route from BottomAnchor, TopAnchor and the placed transform, kind from the piece definition, occupant replicated by the piece) and a level-placed climb point, AClimbPointActor (PROPOSED guide, with two anchors, a kind, requiresUnlock and an editor GUID, Doc02 19.3 kind 1). The Building framework is not built yet (BuildingPieceActor.h is an empty placeholder), so AClimbPointActor is also the stand-in that every climb test uses until ABuildingPieceActor exists. Add two more offsets to DA\_ClimbKind, landingBottomOffset and landingTopOffset (PROPOSED guide: the spec names a landing point but gives no data for it).

```cpp
UINTERFACE(BlueprintType)
class UBPI_Climbable : public UInterface{
    GENERATED_BODY()
};

class IBPI_Climbable{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    FS_ClimbRoute getClimbRoute() const;

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isOccupied() const;

    // host only
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void setOccupant(ACharacter* character);

    // host only
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void clearOccupant();
};
```

**9.2 The gate.** canBeginClimb(target) is a Query. It returns an empty tag when the climb may start, otherwise an Interaction.FailReason tag. First failure wins (Doc02 6). Range and line of sight are Doc B18's checks, not this one.

| Order | Check | Reason tag |
| --- | --- | --- |
| 1 | Player.State.Incapacitated (Downed, Restrained, Arriving) | Interaction.FailReason.NotAllowedInState |
| 2 | Dialogue.State.Active | Interaction.FailReason.NotAllowedInState |
| 3 | Already climbing, or riding | Interaction.FailReason.NotAllowedInState |
| 4 | Carry.State.Active (a carry slot is occupied) | Interaction.FailReason.HandsFull |
| 5 | route.requiresUnlock and Progression.Ability.Climbing not unlocked | Interaction.FailReason.NotAllowedInState. PROPOSED (guide): hide the prompt while locked |
| 6 | Another player is on the piece | Interaction.FailReason.InUse. The text reads someone is already on it |

The Interaction.Climb interactable of Doc B18 calls canBeginClimb to show the prompt. On E the owner calls requestBeginClimb(target), which writes the request into the next move (Step 6). The unlock query exists: UProgressionComponent::isUnlocked(tag), reached with UProgressionComponent::findProgression(world), which finds the component on the GameState. Pass Progression.Ability.Climbing.

**9.3 Begin** (runs in the move, on the owner and the host). Pass the gate. Call setOccupant (host). Choose the entry end: the bottom if the character is below the middle of the route, otherwise the top. Place the character at that end plus the kind's mount offset, facing the route. Set the Climb mode, climbKind, climbTarget and climbAlpha (0 or 1), and zero the velocity. On the host also write climbAlphaByte (9.4). Validate everything first and change state last (Doc02 6). The mount animation is chosen in Step 12 from the alpha.

**9.4 While climbing.** The forward key goes up, the back key goes down, nothing sideways, no sprint, no crouch, no attack, no weapon (3.17). The tag Locomotion.State.Climb blocks the last three through Docs R03 and R04 (problem 9). Climbing costs no Stamina. Speed is climbSpeedUp or climbSpeedDown of the kind, times getSpeedMultiplier(), so low health and fatigue slow it like any movement. The noise is the same as walking and is data (Step 15).

**The alpha on other machines.** climbAlpha is a float member that the owner and the host compute from position. It cannot be derived on another machine, because that machine does not run the route move. So the host also writes it into climbAlphaByte (uint8, 0 to 255, COND\_SkipOwner). Everything that reads the alpha, the mount and dismount choice and the AnimInstance, calls getClimbAlpha(). It returns climbAlpha on the owner and the host, and climbAlphaByte divided by 255 on a simulated proxy. Both keep their last value when a climb ends, so the dismount can read it.

**Code.**

```cpp
void UAwakenMovementComponent::physClimb(float deltaTime){
    AActor* targetActor = climbTarget.Get();
    if(targetActor == nullptr || climbKindAsset == nullptr){
        endClimb(E_ClimbEndReason::PieceLost);
        return;
    }
    const FS_ClimbRoute route = IBPI_Climbable::Execute_getClimbRoute(targetActor);
    const FVector line = route.topPoint - route.bottomPoint;
    const float length = line.Size();
    if(length < KINDA_SMALL_NUMBER){
        endClimb(E_ClimbEndReason::PieceLost);
        return;
    }
    const FVector here = UpdatedComponent->GetComponentLocation();
    // recomputed from position, so a correction never leaves the alpha wrong
    const float alpha = FMath::Clamp(FVector::DotProduct(here - route.bottomPoint, line) / (length * length), 0.0f, 1.0f);
    // the forward axis of the control yaw, so a turned head does not slow the climb
    const FRotator yawOnly(0.0f, CharacterOwner->GetControlRotation().Yaw, 0.0f);
    const float axis = FVector::DotProduct(GetLastInputVector(), yawOnly.Vector());
    const float speed = (axis >= 0.0f ? climbKindAsset->climbSpeedUp : climbKindAsset->climbSpeedDown) * getSpeedMultiplier();
    const float nextAlpha = FMath::Clamp(alpha + axis * speed * deltaTime / length, 0.0f, 1.0f);
    const FVector nextPoint = pointOnRoute(route, nextAlpha); // adds the kind's offset in one place
    FHitResult hit;
    SafeMoveUpdatedComponent(nextPoint - here, FRotationMatrix::MakeFromX(route.facing).Rotator(), true, hit); // engine name
    Velocity = (nextPoint - here) / deltaTime;
    climbAlpha = nextAlpha;
    if(CharacterOwner->HasAuthority()){
        climbAlphaByte = static_cast<uint8>(FMath::RoundToInt(nextAlpha * 255.0f)); // replicated to the other machines
    }
    if(nextAlpha >= 1.0f && axis > 0.0f){
        endClimb(E_ClimbEndReason::ReachedTop);
    }else if(nextAlpha <= 0.0f && axis < 0.0f){
        endClimb(E_ClimbEndReason::ReachedBottom);
    }
}

void UAwakenMovementComponent::endClimb(E_ClimbEndReason reason){
    if(!isClimbing()){
        return; // the first reason wins, later calls do nothing
    }
    AActor* targetActor = climbTarget.Get();
    const FVector here = UpdatedComponent->GetComponentLocation();
    switch(reason){
        case E_ClimbEndReason::ReachedTop:
            placeOnLanding(targetActor, true);
            SetMovementMode(MOVE_Walking);
            break;
        case E_ClimbEndReason::ReachedBottom:
        case E_ClimbEndReason::Disconnected:
            placeOnLanding(targetActor, false);
            SetMovementMode(MOVE_Walking);
            break;
        default:
            beginFall(here); // Jumped, Hit, PieceLost, HealthZero: fall from where the character is
            break;
    }
    if(targetActor != nullptr && CharacterOwner->HasAuthority()){
        IBPI_Climbable::Execute_clearOccupant(targetActor);
    }
    climbTarget = nullptr;
    climbKind = FGameplayTag();
    CHARACTER_LOG(Log, CharacterOwner, "climb ended: %s", *UEnum::GetValueAsString(reason));
}

float UAwakenMovementComponent::getClimbAlpha() const{
    if(CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return static_cast<float>(climbAlphaByte) / 255.0f;
    }
    return climbAlpha;
}
```

**9.5 How it ends.** The first reason wins and later calls do nothing. Whatever ends the climb on the host reaches the owner as an ordinary correction.

| E\_ClimbEndReason | Raised by | Result |
| --- | --- | --- |
| ReachedTop, ReachedBottom | physClimb, inside the move | Placed on the landing point of that end, on their feet. The dismount animation is chosen in Step 12 from the alpha |
| Jumped | The Release request in the move (Step 6) | Falling from here, no jump impulse. The fall rules of Step 8 apply |
| Hit | Combat.DamageApplied on the host: the victim is this character, the damage type is in climbEndingDamageTypes, and the amount is above 0 after Doc R03 steps 2 to 4 | Falling from here, with fall damage by Step 8. A blocked or dodged attack does not end the climb |
| PieceLost | Building.Piece.Collapsed or Building.Piece.Destroyed for this piece, on the host | Falling from here |
| HealthZero | Combat.HPDepleted on the host for this character | Falling from here. Doc B02 then runs the Downed or death flow (Doc B02 3.5) |
| Disconnected | Session.PlayerLeft (Doc B20 3.6), on the host | Placed at the bottom of the route |

Only attack damage ends a climb. Hunger, thirst, illness, poison, bleeding and burning do not (A117). climbEndingDamageTypes is data, default Melee and Projectile as written (problem 16).

```cpp
void UAwakenMovementComponent::onDamageApplied(const FGameplayTag& channel, const FS_DamageEvent& damage){
    if(!CharacterOwner->HasAuthority() || !isClimbing() || damage.victim != CharacterOwner){
        return;
    }
    if(damage.amount > 0.0f && tuning->climbEndingDamageTypes.HasTag(damage.damageTypeTag)){
        endClimb(E_ClimbEndReason::Hit);
    }
}
```

**9.6 The other rules.**

- One climber per piece. The refusal is InUse (9.2).
- A piece cannot be demolished by hand while someone climbs it. Doc B01 3.6 refuses with Building.FailReason.InUse, which it reads from isOccupied(). A collapse or destruction is never refused. The climber falls (PieceLost).
- A climb is never saved. A character saved while climbing is written at the bottom of the route. Expose getSaveLocation() (a Query: the bottom of the route while climbing, the lower end while riding, otherwise the actor location). The Save aggregator of Doc R13 must call it, which is a ripple edit to Docs R13 and B06.
- Enemies and NPCs never climb. They have no Climb prompt. The pieces do not change the nav mesh (Doc B12 3.17).
- The camera turns within the kind's climbLookLimit of the route facing, with free pitch. Doc B04 owns the clamp. Expose getLookConstraint(), which returns an FS\_LookConstraint (active, centerYaw, limitDegrees) for Climb and RopeRide. Add FS\_LookConstraint to the struct file.

**Done when.** The B22 starter test passes: place a ladder, climb to the top and to the bottom, a climb is refused while a carry slot is occupied, a second player is refused while one is on it, hand demolition is refused during a climb, and a collapse during a climb makes the climber fall with fall damage. Repeat the first two with a bad network (section 1).

### Step 10 — The remaining custom modes: Squeeze, RopeRide and Dodge (3.6)

**Goal.** The three other custom modes run through the same PhysCustom switch of Step 6.

**Build.**

**Squeeze.** Automatic, from a narrow-gap trace, with no prompt and no gate.

1. Run updateSqueezeState() inside the move (Step 6). Skip the trace when there is no move input and the character is not already squeezing.
2. Begin when the trace ahead finds a gap that is too low for the standing capsule but wide enough for the squeezed capsule. The squeezed size, the speed and the gap tests are data. The spec gives no numbers.
3. Do not begin while Carry.State.Active is present (3.6, Index A93, Doc B07 3.6). Nothing is lost: the player drops or throws the item first.
4. End when the trace shows room to stand.

```cpp
void UAwakenMovementComponent::updateSqueezeState(){
    if(GetLastInputVector().IsNearlyZero() && !isSqueezing()){
        return;
    }
    const bool gapAhead = traceNarrowGap();
    if(gapAhead && !isSqueezing() && !hasTag(T_Carry_State_Active)){
        beginSqueeze();
    }else if(isSqueezing() && !gapAhead && hasRoomToStand()){
        endSqueeze();
    }
}
```

**RopeRide.** Entered and ended by Doc B09 3.11 on the host. R07 owns the locked movement and the look limit.

1. Add beginRopeRide(rideState) and endRopeRide(reason), PROPOSED names (problem 10). Doc B09 calls them from RequestRide and from the rules that end a ride. The reason type is Doc B09's (Arrived, Damaged, LineDestroyed, Jumped, Disconnected, HealthZero).
2. Replicate a small FS\_RopeRideState (line, startTime, duration, fromPoint, toPoint) COND\_None. Doc B09 3.3 says the line actor is the carrier of the ride. If Doc B09 can offer an accessor, read from it and drop this copy, so there is one source of truth.
3. The position is a function of the replicated server time, so every machine computes the same point (Doc02 8). Nothing is predicted, but the owner's own moves still reach the host, and a small difference in the estimated server time becomes a position error at ride speed. Step 6, item 9 says what to do: the host ignores the owner's position errors while the ride lasts, and clears that first when the ride ends.
4. While it lasts: no walk, no sprint, the body locked facing the direction of travel, the camera limited to RopeRideLookLimit (about 90 degrees each way, data) through getLookConstraint() (3.14). The rider cannot look behind.
5. Jump releases the rider. R07 sends the press to the host. The host asks Doc B09 to end the ride with the reason Jumped. B09 then calls endRopeRide.
6. Endings: Arrived places the rider on their feet at the end the ride heads to. Every other reason (Damaged, LineDestroyed, Jumped, HealthZero) makes the rider fall from where they are, with the apex set there (Step 8). Disconnected places the rider at the lower end. A ride is never saved. getSaveLocation() returns the lower end (Step 9, 9.6).
7. The Locomotion.State.RopeRide tag blocks attacks, sprint and crouch through Docs R03 and R04 (problem 9).

```cpp
void UAwakenMovementComponent::physRopeRide(float deltaTime){
    const float now = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    const float progress = FMath::Clamp((now - ropeRide.startTime) / ropeRide.duration, 0.0f, 1.0f);
    const FVector nextPoint = FMath::Lerp(ropeRide.fromPoint, ropeRide.toPoint, progress);
    const FVector here = UpdatedComponent->GetComponentLocation();
    const FRotator facing = FRotationMatrix::MakeFromX(ropeRide.toPoint - ropeRide.fromPoint).Rotator();
    FHitResult hit;
    SafeMoveUpdatedComponent(nextPoint - here, facing, false, hit);
    Velocity = (nextPoint - here) / deltaTime;
    if(progress >= 1.0f && CharacterOwner->HasAuthority()){
        endRopeRide(E_RideEndReason::Arrived);
    }
}
```

**Dodge.** Enemies only in version one (R04-R08-IG31). The state belongs to any character that has the ability, so build it for any character. The player does not enter it.

1. GA\_Dodge::ActivateAbility calls beginDodge(direction, dashDistance, durationSeconds) on the character's movement component, on the host only (check HasAuthority, as the ability already does for its invulnerability). The Action.Dodge tag does not start the dash: the movement component uses it only for the speed rules. The engine grants the ability's owned tags before ActivateAbility runs (PreActivate, *engine name*), so the tag cannot carry the direction. The dash lasts for the ability's active window, the durationSeconds of its UDA\_ActionDefinition.
2. dashDistance and durationSeconds are fields of UDA\_ActionDefinition (Doc R04), which GA\_Dodge already reads with getDefinition(). Do not copy them into DA\_MovementTuning. beginDodge(direction, dashDistance, durationSeconds) is the one entry point (PROPOSED guide, problem 14). It replaces the setDodgeDirection of version 1. beginDodge resolves the direction in this order: the one passed in, otherwise the last movement input, otherwise the facing (3.6). Update the comment in GA\_Dodge.h, and the comment on dashDistance in DA\_ActionDefinition.h ("The movement component (Doc R07) reads Action.Dodge and moves this far"), which both say that the movement component reads the tag.
3. The dash is velocity-driven, not input-driven, so it works without a player. The spec asks you to check that an AI-controlled character accepts the dash. Make sure the AI's own move request does not overwrite the velocity during the dash (Doc B12 owns path following).
4. Remote machines see the state through the replicated locomotion state, and the Dodge cue (4.2) plays the animation (Step 12). The dash is host-run and not predicted.

```cpp
// In UGA_Dodge::ActivateAbility (it already exists), after the line that reads `seconds`. `definition` is declared one line
// after applyInvulnerability(), so the block cannot go directly after that call (problem 37):
    if(HasAuthority(&CurrentActivationInfo) && definition != nullptr){
        const ACharacter* character = Cast<ACharacter>(actorInfo->AvatarActor.Get());
        UAwakenMovementComponent* movement = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
        if(movement != nullptr){
            const FVector direction = FVector::ZeroVector; // the direction the trigger passes in (Doc R04), or zero when it passes none
            movement->beginDodge(direction, definition->dashDistance, definition->durationSeconds);
        }
    }

void UAwakenMovementComponent::beginDodge(const FVector& direction, float dashDistance, float durationSeconds){
    if(!CharacterOwner->HasAuthority() || durationSeconds <= KINDA_SMALL_NUMBER){
        return;
    }
    FVector resolved = direction.GetSafeNormal2D();
    if(resolved.IsNearlyZero()){
        resolved = GetLastInputVector().GetSafeNormal2D();
    }
    if(resolved.IsNearlyZero()){
        resolved = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    }
    dodgeDirection = resolved;
    dodgeDistance = dashDistance;
    dodgeDuration = durationSeconds;
    dodgeStartTime = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    SetMovementMode(MOVE_Custom, static_cast<uint8>(E_CustomMoveMode::Dodge));
}

void UAwakenMovementComponent::physDodge(float deltaTime){
    const float now = GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    if(now - dodgeStartTime >= dodgeDuration){
        endDodge();
        return;
    }
    Velocity = dodgeDirection * (dodgeDistance / dodgeDuration);
    const FVector delta = Velocity * deltaTime;
    FHitResult hit;
    SafeMoveUpdatedComponent(delta, UpdatedComponent->GetComponentRotation(), true, hit);
    if(hit.IsValidBlockingHit()){
        SlideAlongSurface(delta, 1.0f - hit.Time, hit.Normal, hit, true);
    }
}
```

**Done when.** A character carrying an item does not squeeze through a gap, and does once it has dropped the item. A ride shows the same position on the host and the client, with no stream of corrections during it, and ends in each of the six ways. An enemy with GA\_Dodge dashes the data distance in each of the three direction cases. A late-joining client sees a rider already mid-ride.

### Step 11 — Look direction and turning in place (3.14)

**Goal.** On foot and moving, the body follows the camera in a full circle. On foot and standing, the head turns first and the body turns in place past TurnInPlaceAngle. Walking backward keeps the character facing forward. Other machines see the head and the turn.

**Build.**

1. Switch off the engine's own orientation: no rotation to movement and no controller yaw on the pawn. In the constructor of AAwakenCharacter set bUseControllerRotationYaw = false (a pawn rotates with the controller by default) and GetCharacterMovement()->bOrientRotationToMovement = false (*engine names*, problem 35), and **verify** that BP\_AwakenCharacter does not override them. The Character's TEMPORARY tempMove and tempLook feed the movement and control input that PhysicsRotation and the climb read, until Camera and the Game Framework replace them. R07 binds no input. The movement component owns the body yaw, in PhysicsRotation (*engine name*), which runs on the owner and the host. A simulated proxy must not run it: the host's replicated rotation is the body yaw there, so PhysicsRotation returns at once on a ROLE\_SimulatedProxy.
2. **Moving** (input, or speed above a small threshold): the body yaw follows the control yaw. The player cannot run forward while looking behind, because forward is camera forward. Walking backward falls out of this, since the body follows the camera and the velocity is behind it.
3. **Standing:** the body stays put until the control yaw is more than turnInPlaceAngle away. Then it turns toward the control yaw until the difference is under a small done angle.
4. **Climb and RopeRide:** the body is locked. The camera clamp comes from getLookConstraint() (Steps 9 and 10). The head turn on every machine is the same offset, measured against the locked body.
5. **Replicate the offset.** The spec proposes replicating the look direction as the engine base aim rotation (3.14). **Verify** in 5.8 what the base aim rotation carries for a remote character. It has long carried pitch only, so the head yaw offset would be lost. Replicate the offset as lookYawOffsetByte, one uint8 property with COND\_SkipOwner. The host writes it from lookYawOffset with FRotator::CompressAxisToByte (*engine name*). getLookYawOffset() returns lookYawOffset on the owner and the host, and FRotator::NormalizeAxis(FRotator::DecompressAxisFromByte(lookYawOffsetByte)) on a simulated proxy. The owner uses its own value.
6. The AnimInstance derives the turn-in-place animation from the yaw rate while the speed is near zero (Step 12), so nothing else needs to replicate. The owner sees the turn on their own body too (3.13).
7. Add to DA\_MovementTuning: movingTurnRate, turnInPlaceRate, turnInPlaceDoneAngle and movingSpeedThreshold. The names TurnInPlaceAngle and RopeRideLookLimit are approved (A99).

```cpp
void UAwakenMovementComponent::PhysicsRotation(float deltaTime){ // engine name
    if(CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return; // a proxy shows the host's replicated rotation
    }
    const float controlYaw = CharacterOwner->GetControlRotation().Yaw;
    if(!isBodyLocked()){
        updateBodyYaw(controlYaw, deltaTime);
    }
    lookYawOffset = FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw);
    if(CharacterOwner->HasAuthority()){
        lookYawOffsetByte = FRotator::CompressAxisToByte(lookYawOffset); // replicated to the other machines
    }
}

float UAwakenMovementComponent::getLookYawOffset() const{
    if(CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy){
        return FRotator::NormalizeAxis(FRotator::DecompressAxisFromByte(lookYawOffsetByte));
    }
    return lookYawOffset;
}

void UAwakenMovementComponent::updateBodyYaw(float controlYaw, float deltaTime){
    const float offset = FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw);
    const bool moving = !GetLastInputVector().IsNearlyZero() || Velocity.Size2D() > tuning->movingSpeedThreshold;
    if(moving){
        turningInPlace = false;
        applyYaw(controlYaw, deltaTime, tuning->movingTurnRate);
    }else if(turningInPlace || FMath::Abs(offset) > tuning->turnInPlaceAngle){
        turningInPlace = true;
        applyYaw(controlYaw, deltaTime, tuning->turnInPlaceRate);
        if(FMath::Abs(FRotator::NormalizeAxis(controlYaw - UpdatedComponent->GetComponentRotation().Yaw)) < tuning->turnInPlaceDoneAngle){
            turningInPlace = false;
        }
    }
}
```

**Done when.** Running and looking back turns the character around. Standing still and turning the camera moves the head first, then the body past the angle, and the other player sees the head turn and the turn animation. Pressing S walks backward facing forward. On a rope or a ladder the body stays put and the other player sees the head turn inside the limit.

### Step 12 — The AnimInstance: locomotion, weapon sets, aim, carry, climbing and ability cues (3.2 to 3.4, 3.17, 4.2)

**Goal.** One AnimInstance turns replicated state into poses. It knows nothing about cost, cooldown, blocking or damage (4.2). It is a C++ base class with the animation graph in a Blueprint child.

**Build.**

1. **Two kinds of input, handled differently.** State changes arrive by delegate, message or OnRep and are cached: locomotion state, carry, life state, the wielded weapon type, the climb kind. Continuous values are read in the engine's update (NativeUpdateAnimation, *engine name*; use the thread-safe update where it fits, **verify**): ground speed, direction, look yaw offset, climb alpha and weapon charge. A blend space cannot be driven any other way, and none of these is a gameplay decision, so Doc02 5 is respected.
2. **Locomotion graph.** One state machine for Idle, Walk, Sprint, Crouch, Jump (start, loop, land), Dodge, Swim, Dive, Squeeze and RopeRide, with blend spaces for the ground states. The turn in place is derived from the yaw rate at near-zero speed (Step 11). The struggle loop plays while isStrugglingInCurrent is true (3.15). Climb is its own sub-graph, below.
3. **Weapon sets (3.2).** Sets are keyed by E\_WeaponType, not by item. When the wielded weapon type changes, link that type's layer (LinkAnimClassLayers, *engine name*) from its DA\_WeaponAnimSet. Nothing wielded resolves to Unarmed, which is a Melee weapon. The project's getHeldDefinition() already returns the Unarmed entry when nothing is wielded, and E\_WeaponType::None (a non-weapon, or the catalog not loaded yet) is treated as Unarmed too. Crossbow includes reload, Firearm includes aim, shot and reload. The type is read from the character's UHeldItemComponent: bind onHeldItemChanged, which is raised on every machine, and read getHeldDefinition()->weaponType (problem 20, closed). onHeldItemChanged is a dynamic multicast delegate (FD\_HeldItemChanged, no parameters): bind it with AddDynamic and a UFUNCTION on the AnimInstance, not with AddUObject (problem 39).
4. **Aim as an upper-body layer (3.4).** A layered blend per bone from the spine up, over whatever locomotion state is running. Its alpha follows Action.WeaponCharge for the bow and crossbow. Read the charge from UCombatComponent::getChargeFraction() (0 to 1, computed from the replicated start time on every machine, with isCharging()), so other players see the draw. The slowdown is Step 5, not here.
5. **Carry pose (3.3).** While Carry.State.Active is present, a full-body pose overrides locomotion. Cache it from Carry.Began and Carry.Ended, which are local on every machine (Doc B07).
6. **Climbing (3.17).** Load the DA\_ClimbAnimSet of the replicated climb kind. Cache it when the kind arrives and keep it until the dismount montage has started, because the host clears the kind when the climb ends, and on another machine the kind and the state change can arrive in either order. If the state change comes first, play the mount from the next update that has both. Read the alpha with getClimbAlpha() (Step 9), never from the property. The loops play at a rate that follows the actual speed, so hands and feet do not slide. Hold plays when the speed is near zero. Mount and dismount are one-shot montages chosen from Locomotion.StateChanged and the climb alpha:

| Transition | Plays |
| --- | --- |
| Into Climb, alpha below 0.5 | MountBottom |
| Into Climb, alpha 0.5 or above | MountTop |
| Out of Climb to a grounded state, alpha 0.5 or above | DismountTop |
| Out of Climb to a grounded state, alpha below 0.5 | DismountBottom |
| Out of Climb into the air (Jumped, Hit, PieceLost, HealthZero) | Nothing. The character simply falls (3.17) |

Keep the alpha (climbAlpha on the owner and the host, climbAlphaByte elsewhere) at its last value when a climb ends, so the dismount can read it. There is no separate first-person arm set. The owner sees the same animations on their own body (3.13).

7. **Ability cues (4.2).** GA\_Dodge, GA\_Block, GA\_WeaponCharge and GA\_Reload each trigger a GameplayCue. One generic cue notify class finds the AnimInstance of the cue target and asks it to play. Sprint and Crouch have no cue. Other players see them through the replicated locomotion state (R04-R08-IG21). In Mixed replication the tags and the cues reach every machine. Cue tag names are Doc R04's (GameplayCue.Action.\*, PROPOSED).

| Cue | Plays | Ends |
| --- | --- | --- |
| Dodge | The dash montage, full body | When it finishes |
| Block | Upper-body hold loop | When the cue is removed |
| WeaponCharge | The draw, driven by the charge value | On release or cancel (Dodge cancels a draw, Doc R04 3.3) |
| Reload | The reload montage of the wielded weapon's set | When it finishes. A cancelled reload stops the montage |

8. **Attack, shot and break montages (3.2).** The weapon set holds them, but the AnimInstance never decides when one plays. On the owner, bind UCombatComponent::onAttackStarted, which carries the weapon type (FD\_CombatAttackStarted is a dynamic delegate: AddDynamic with a UFUNCTION, problem 39), and play the attack montage of that type. For the other machines the cosmetic channel is the source (Doc B21): a firearm shot arrives as Cosmetic.Event.Combat.Shot and a weapon break as Cosmetic.Event.Combat.WeaponBroke, both through Cosmetic.Received. The melee swing and the throw have no cosmetic event today, so other machines would see none. PROPOSED (guide): Combat raises Cosmetic.Event.Combat.Swing on the host for each melee swing or throw (the designer decides, 7.2). FS\_CosmeticEvent carries only eventTag, location, instigator (an FGuid) and magnitude, so the AnimInstance finds the attacker from the instigator id and reads the weapon type from that character's UHeldItemComponent. Until the event exists, other players see no melee swing. The damage and the owner's own montage are not affected.
9. **Notifies (3.9, Doc R09 3.6).** Author a footstep notify (the project's UAnimNotify\_AwakenFootstep, with its state tag and foot bone) on the walk, sprint and crouch animations and a landing notify on the land animation. Author hand and foot notifies on the climb loops. Doc R09 plays the sound by locomotion state and, for climbing, by the Locomotion.ClimbKind tag. A notify never changes game state.

**Code.**

```cpp
void UAwakenAnimInstance::NativeInitializeAnimation(){ // engine name
    Super::NativeInitializeAnimation();
    const ACharacter* character = Cast<ACharacter>(TryGetPawnOwner());
    if(character == nullptr){
        return;
    }
    movement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement());
    if(movement != nullptr){
        movement->onStateChanged.AddUObject(this, &UAwakenAnimInstance::handleStateChanged);
    }
}

void UAwakenAnimInstance::NativeUpdateAnimation(float deltaSeconds){ // engine name
    Super::NativeUpdateAnimation(deltaSeconds);
    if(movement == nullptr){
        return;
    }
    groundSpeed = movement->Velocity.Size2D();
    lookYawOffset = movement->getLookYawOffset();
    climbPlayRate = computeClimbPlayRate();
    if(movement->climbKind.IsValid()){
        climbSet = loadClimbSet(movement->climbKind); // kept after the climb ends, until the dismount has started
    }
}

float UAwakenAnimInstance::computeClimbPlayRate() const{
    if(climbSet == nullptr){
        return 1.0f;
    }
    const float actual = movement->Velocity.Z;
    const float authored = actual >= 0.0f ? climbSet->authoredSpeedUp : climbSet->authoredSpeedDown;
    return authored > KINDA_SMALL_NUMBER ? FMath::Abs(actual) / authored : 1.0f;
}

void UAwakenAnimInstance::handleStateChanged(E_LocomotionState oldState, E_LocomotionState newState){
    if(climbSet == nullptr){
        return;
    }
    const bool highEnd = movement->getClimbAlpha() >= 0.5f;
    if(newState == E_LocomotionState::Climb){
        playClimbMontage(highEnd ? climbSet->mountTop : climbSet->mountBottom);
    }else if(oldState == E_LocomotionState::Climb && newState != E_LocomotionState::Jump){
        playClimbMontage(highEnd ? climbSet->dismountTop : climbSet->dismountBottom);
    }
}
```

**Done when.** Each of the five weapon types shows its own set and a new item of an existing type needs no animation work. Aiming blends over walking and over crouching. A carrying player shows the carry pose on both machines. A climber on a ladder and on a rope shows the right set, with no foot sliding at a slow climb speed (use a low-health rule to slow it). Mount and dismount are right at both ends and nothing plays after a jump-off. The cues play on the other machine too. A melee swing plays on the owner, and on the other machines once Cosmetic.Event.Combat.Swing exists (7.2).

### Step 13 — Death, Downed, Restrained and the ragdoll (3.11, 3.12)

**Goal.** Final death ragdolls the body on every machine. Downed and Restrained are poses, never a ragdoll. The ragdoll never delays death or respawn.

**Build.**

1. **Downed.** A Downed player cannot move and plays one single Downed animation. There is no ragdoll and no creep (Doc B02 3.5). The AnimInstance reads E\_PlayerLifeState (replicated COND\_None, a Doc B02 property). In the project the life state is a TEMPORARY field on the PlayerState and is not replicated yet, so the Downed, Restrained and Arriving poses (this item and the next) wait for Doc B02 to replicate it. Build the final death first. The movement lock is already done by Player.State.Incapacitated (Step 5). The camera stays on the head (Doc B04 7). Reviving returns the character to normal locomotion.
2. **Restrained and Arriving.** Restrained plays a tied-up pose and an escape animation (3.12). The pose loops while the life state is Restrained. The escape animation plays during the 3 second hold of Interaction.Escape (Doc B02 4.5) through a DA\_ContextMontageMapping row (Step 15). Arriving is a frozen state with no animation of its own. Hold the current pose.
3. **Final death (3.11).** Do not rely on Combat.Death reaching clients: it is server only and messages are local (problem 11). On the host, listen to Combat.Death. When the victim is this character, write a replicated FS\_DeathPresentation (isDead and the impulse of the killing blow), then call the repnotify yourself, because the host never receives it. Every machine ragdolls from that struct. The host keeps the direction, strength and bone of the last damage event while the character is alive: it listens to Combat.DamageApplied and, when the victim is this character, copies hitDirection (from the attacker toward the victim), the amount after mitigation (rounded and clamped to 0 to 255, stored as a uint8) and hitBone. Combat sends Combat.DamageApplied before the depletion and death messages of the same hit (Doc R03 3.7, step 9), so the capture is complete when Combat.Death arrives. Damage with no attacker (drowning, poison, bleeding, burning) has no direction, so a death by it has no impulse and the body simply collapses.
4. **Start the ragdoll** the same way on every machine: capsule collision off, movement disabled, the mesh on the ragdoll collision profile with all bodies simulating, and an impulse along the killing blow. The character collapses according to the force of the blow. It is not a scripted death animation. Add deathImpulseScale to DA\_MovementTuning.
5. **A player's ragdoll is visual only.** It has no loot (Doc B08 2) and is removed at respawn. The camera stays on the head socket, so the view drops with the body and fades to black (Doc B04 7). Each machine simulating its own copy is acceptable for a player, because nothing depends on where the limbs land.
6. **Never delay death.** Combat.Death, the respawn flow of Doc B02 and the camera fade all proceed on the event, not on the ragdoll settling (3.11).
7. **Enemy ragdoll (problem 18, open).** The host simulates the enemy ragdoll. It becomes the harvestable corpse where it settles (Doc B08, Doc02 19.7). Clients receive a low-rate replicated position. Who owns the settled body, the character or the corpse actor of Doc B08, is not decided. Build player death first and settle this with Doc B08 before enemy death.

**Code.**

```cpp
void AAwakenCharacter::onCombatDamageApplied(const FGameplayTag& channel, const FS_DamageEvent& damage){
    if(!HasAuthority() || damage.victim != this){
        return;
    }
    lastHitDirection = damage.hitDirection; // zero when there was no attacker
    lastHitStrength = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(damage.amount), 0, 255)); // after mitigation
    lastHitBone = damage.hitBone; // empty for damage that is not an attack
}

void AAwakenCharacter::onCombatDeath(const FGameplayTag& channel, const FS_DeathMessage& death){
    if(!HasAuthority() || death.victim != this){
        return;
    }
    FS_DeathPresentation presentation;
    presentation.isDead = true;
    presentation.impulseDirection = lastHitDirection;
    presentation.impulseStrength = lastHitStrength;
    presentation.hitBone = lastHitBone;
    deathPresentation = presentation;
    OnRep_deathPresentation(); // the host does not receive the repnotify
}

void AAwakenCharacter::OnRep_deathPresentation(){
    if(deathPresentation.isDead){
        startRagdoll();
    }
}

void AAwakenCharacter::startRagdoll(){
    if(isRagdolling){
        return;
    }
    isRagdolling = true;
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    getAwakenMovement()->DisableMovement();
    USkeletalMeshComponent* body = GetMesh();
    body->SetCollisionProfileName(TEXT("Ragdoll"));
    body->SetAllBodiesSimulatePhysics(true);
    body->SetSimulatePhysics(true);
    body->WakeAllRigidBodies();
    const UDA_MovementTuning* tuning = UCharacterAnimationSettings::get()->loadMovementTuning();
    const float impulseScale = tuning != nullptr ? tuning->deathImpulseScale : 0.0f;
    const FVector impulse = FVector(deathPresentation.impulseDirection) * deathPresentation.impulseStrength * impulseScale;
    body->AddImpulse(impulse, deathPresentation.hitBone, true);
    CHARACTER_LOG(Log, this, "ragdoll started");
}
```

**Done when.** A death while awake collapses the body along the killing blow on the host and on the client. A death by drowning, poison, bleeding or burning collapses the body with no impulse. Respawn proceeds even if the ragdoll is held in place. A Downed player shows the single pose with no ragdoll, and the pose ends on revive. A Restrained player shows the tied-up pose and the escape animation during the hold.

### Step 14 — Outfit, armor and the full-body first-person view (3.12, 3.13)

**Goal.** Worn clothes and armor show on every machine. The owner sees their own full body, with the head hidden from the owner's own camera only. There are no separate first-person arms.

**Build.**

1. UCharacterVisualsComponent listens to Equipment.ClothesChanged and Equipment.ArmorEquipped and ArmorUnequipped (local on every machine, raised from replicated state, Doc R05). Equipment.ArmorBroken is server only and reaches clients through the cosmetic channel (Cosmetic.Received for Cosmetic.Event.Combat.ArmorBroken, Doc B21). A message that fired before the component started is lost, so read the current equipment once at start and then follow the messages (the same rule as Doc B04 3.4).
2. **Clothes.** One outfit mesh per cosmetic mesh, in one piece (problem 2). The outfit component follows the body by leader pose (Step 3). A change of clothes is a change of the outfit component's mesh. The mesh is the outfitMesh (a soft skeletal mesh) of the clothes item: Equipment.ClothesChanged carries the itemId, and UItemCatalogSubsystem::get(this)->getDefinition(itemId) returns the definition. Wearing from the bag is Doc B17's job.
3. **Armor** shows at fixed body positions (3.12). Equipment.ArmorStack.\* names the stack positions (Doc R05 3.2). The project already holds the layout (problem 32). UEquipmentSettings::get()->armorStackLayout is a UDA\_ArmorStackLayout whose positions give each stack position tag a socketName and an offset (FS\_ArmorStackPosition, commented "read by Doc R07"), and UEquipmentComponent::findFor(playerState)->getArmorStack() lists what is worn (stack index, instance id, item id; the cap is getArmorStackCap()). Version 2 proposed a second layout asset, DA\_ArmorVisualLayout. Do not create it. Create one static mesh component per position up to the cap. The mesh of a piece is the armorMesh of its item definition. Show it on equip and remove it on unequip or break.
4. **Owner view.** The Camera framework already hides the owner's head bone on the body mesh: UFirstPersonCameraComponent::applyOwnerHeadHiding and applyOwnerHeadHidingFromConfig, called from the Character's NotifyControllerChanged and cleared by clearOwnerHeadHiding at EndPlay. R07 builds no second copy. R07's part is what the Camera does not cover: the outfit mesh, the parts attached to the head, and re-applying when a mesh changes. When the body mesh or the outfit changes (Step 4 calls onBodyMeshChanged), UCharacterVisualsComponent calls the Camera's applyOwnerHeadHidingFromConfig(GetMesh(), outfitMesh). That two-argument overload does not exist today: it is a PROPOSED edit of the Camera component (it keeps a list of meshes, not one). The hiding runs only for the locally controlled character, so other machines still show the head. Visuals itself sets SetOwnerNoSee on every part attached to the head, such as a helmet. Keep the head hidden during a ragdoll. **Verify** whether SetSkeletalMesh clears hidden bones in 5.8. If it does, the re-apply on every mesh change is required, not optional.
5. **The held item (problem 33).** Nothing in the project attaches the held item yet. UHeldItemComponent::getShownDefinition() is commented as what Animation shows in the hand (any held item, wielded or not, null for an empty hand), and nothing reads it. UCharacterVisualsComponent owns one static mesh component attached to the body's hand socket (handSocketName in DA\_MovementTuning, PROPOSED guide). On every onHeldItemChanged (a dynamic delegate: AddDynamic with a UFUNCTION) it sets that component's mesh to the worldMesh of getShownDefinition(), or hides it for an empty hand. A carried item is not drawn here: UCarryComponent draws its own on UCarrySettings::carrySocketNames. The visual is the same in both views. Hiding it while the bag is open is Doc B17's local rule.
6. **Doc B04 owns the camera side:** the head socket attachment, the near clip, the shadow and the head bone hiding itself. R07 exposes no setOwnerHeadHidden and keeps no head bone name in DA\_MovementTuning: the Camera's configuration holds the bone.
7. **The open decision (problem 19).** Doc B04 has not decided whether the body is drawn in the normal pass or on a first-person layer, nor how head bob relates to the moving body. Start simple: hide the head bone and set the near clip. If the body clips into walls when the player stands close, move it to a first-person layer. If hiding the bone also removes the head's shadow and B04 wants the shadow kept (Doc B04 3.5, PROPOSED), add a hidden shadow-only head mesh. Settle all of it in the first build and the grey-box test, with Doc B04.

```cpp
void UCharacterVisualsComponent::onBodyMeshChanged(){
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    if(character == nullptr || !character->IsLocallyControlled()){
        return;
    }
    // The Camera owns the head bone. The overload with the outfit mesh is a PROPOSED edit of UFirstPersonCameraComponent.
    if(UFirstPersonCameraComponent* camera = character->FindComponentByClass<UFirstPersonCameraComponent>()){
        camera->applyOwnerHeadHidingFromConfig(character->GetMesh(), outfitMesh);
    }
    for(UPrimitiveComponent* part : headAttachedParts){
        part->SetOwnerNoSee(true);
    }
}
```

**Done when.** Both players see each other's clothes and armor, and a late joiner sees them too. Armor appears at the same stack positions every time. Looking down shows the owner's own body and clothes and no head. The other player still sees the head.

### Step 15 — Context montages, the bag animation and movement noise (3.10, 3.16, Doc B12)

**Goal.** Presentation requests play through the existing message pipeline. The bag animation stays local. Enemies can hear the player move.

**Build.**

**15.1 Context montages (3.10).** Sleep (Doc B03), Harvest (Doc B08), Building's placement gesture (Doc B01), the escape hold (Doc B02 4.5) and a weapon break (Combat.WeaponBroke, Doc R03 3.5) each ask for a named montage. No new triggering mechanism is created, and context animation belongs to the interaction patterns, not to the Ability framework (Doc R04 3.2).

1. Fill DA\_ContextMontageMapping with one row per request: the message that starts it, the montage, whether it plays on every machine, and an optional stop message (add stopMessageTag, PROPOSED guide, for the escape hold, which stops on Interaction.HoldCancelled). A row fed by the cosmetic channel names Cosmetic.Received as its message and adds the event tag to match (matchEventTag, PROPOSED guide).
2. At start the AnimInstance loads the asset through UCharacterAnimationSettings::contextMontageMapping and subscribes to every source message in it and plays the montage in the right slot. It never decides when to play.
3. A montage plays only where its message is raised. A message that is local on every machine plays everywhere. A server-only message or one that is local to the owner plays on the host or the owner. Weapon break is server, then local to the owner (Doc R03 5), so the owner plays it from Combat.WeaponBroke. Other players play it from Cosmetic.Event.Combat.WeaponBroke, which the cosmetic channel already carries (Doc B21).
4. Ask the owners of Docs B03, B08 and B01 which message starts each gesture, and add one row each. The Tag Registry does not name them.

**15.2 The bag animation (3.16).** Opening, using and closing the bag play a local montage on the owner's body. It is started on the owning machine only. It is never replicated and sends no RPC. The replicated locomotion state does not change. How long the opening lasts before the bag is usable is data. The bag is refused in Swim, Dive, Climb, airborne Jump, RopeRide and Squeeze (Doc B17 3.6), so the animation never has to blend with those. Doc B17 calls this only after its CanOpenBag check passes.

```cpp
void UAwakenAnimInstance::playLocalMontage(UAnimMontage* montage){
    const APawn* pawn = TryGetPawnOwner();
    if(montage == nullptr || pawn == nullptr || !pawn->IsLocallyControlled()){
        return; // never started for a remote copy
    }
    Montage_Play(montage); // engine name; not replicated
}
```

**15.3 Movement noise (problem 13).** Doc B12 says R07 raises the movement noises: sprinting is loud, walking and crouching are quiet, and climbing is the same as walking (A87, A117). The radii are data.

1. On the host, while the character is moving, run one repeating timer whose interval and loudness come from the noise table in DA\_MovementTuning, keyed by locomotion state. Stop it when the state is Idle. It is short-lived and runs only while something moves (Doc02 5).
2. Each tick reports a hearing stimulus at the character, with the character as instigator, through UCombatServices::get(world)->reportNoise(location, loudness, noiseTag, instigator), the noise seam the project already has (a stub that logs PLACEHOLDER until Doc B12 fills it). The seam is server only, like the interaction noise of Doc B18 3.9. Call it from one function, reportMovementNoise(), so the call site is in one place. PROPOSED (guide): Doc B12 later defines one shared noise seam for the whole project, and R07 then changes only reportMovementNoise(). Each row of the noise table also names the noiseTag, a Noise.\* leaf in Doc B12's list of player noises (as T\_Noise\_Firearm does for the firearm in Doc R03). This is PROPOSED (guide) too.
3. Do not raise it from footstep notifies (3.9). Do not take it from Doc R09: sound is never an AI input (Doc R09 3.1).

```cpp
void UAwakenMovementComponent::reportMovementNoise() const{
    if(tuning == nullptr || !CharacterOwner->HasAuthority()){
        return;
    }
    const FS_MovementNoise* row = tuning->findNoise(locomotionState); // interval, loudness and noiseTag by state, all data
    if(row == nullptr){
        return;
    }
    if(UCombatServices* services = UCombatServices::get(this)){
        services->reportNoise(CharacterOwner->GetActorLocation(), row->loudness, row->noiseTag, CharacterOwner);
    }
}
```

**Done when.** The harvest, sleep, build and escape gestures play from data. A weapon break plays on the owner and, through the cosmetic event, on the other machines. The bag animation plays on the owner's body only, and the remote copy plays nothing. An enemy reacts to a sprinting player at a longer distance than to a crouching one, and the radii are changed in data only.

### Step 16 — What the server may rely on from animation (3.9)

**Goal.** A notify never decides anything on the host, and where one must, the host's pose is running.

**Build.**

1. **Tick the pose on the host.** Whenever a notify feeds a gameplay decision, the host advances that character's pose whether or not it is on screen (3.9). Set the mesh's visibility-based animation tick option explicitly (VisibilityBasedAnimTickOption, *engine name*, **verify** the 5.8 enum). Use a mode that always ticks the pose on the host for characters whose notifies matter: enemies in melee, and remote players on the host while a swing's hit window depends on a notify (Doc R03 3.3). Use a cheaper mode for the rest. Do not rely on the default.
2. **Decisions use timers and state.** Harvest damage, a build completing and a sleep timer use timers and state, not notify timing (3.9). Those belong to Docs B08, B01 and B03, but the rule is checked here: gameplay code must not bind to an animation notify.
3. **Notifies drive presentation only:** sound, effects and footsteps (Docs R09, R15).
4. Nothing assumes a dedicated server (Doc00 5.3). The rule matters because a listen host may not render a far-away character.

**Done when.** A melee swing by a character that is off screen on the host still hits at the right moment. No framework code outside presentation binds to an AnimNotify.

## 5. Networking and saving, in one place

| Property | On | Condition | Note |
| --- | --- | --- | --- |
| cosmeticMeshIndex | PlayerState | COND\_None | Exists. Repnotify (OnRep\_cosmeticMeshIndex). Not saved |
| locomotionState | Movement component | COND\_SkipOwner | Repnotify. The owner derives it in its own move (computeLocomotionState) |
| climbKind | Movement component | COND\_SkipOwner | The owner sets it in its own move |
| climbAlphaByte | Movement component | COND\_SkipOwner | uint8, 0 to 255. The host writes it. The owner and the host read climbAlpha |
| isStrugglingInCurrent | Movement component | COND\_SkipOwner | Not a locomotion state. The owner computes it in its own move |
| lookYawOffsetByte | Movement component | COND\_SkipOwner | One uint8 (CompressAxisToByte). The owner and the host read lookYawOffset |
| ropeRide state | Movement component | COND\_None | Doc B09's line actor is the real carrier |
| breath state | Breath component | COND\_OwnerOnly | Start time, start value, rate |
| deathPresentation | Character | COND\_None | Repnotify. Players and enemies |
| Locomotion.State.\* mirror tag | Ability system component | Replicated tag (SetLooseGameplayTagCount, TagOnly) | Read by Docs R03 and R04 |

Not replicated: the bag animation, the ragdoll physics of a player (each machine simulates from the replicated impulse), and every animation variable (derived on each machine from the replicated state). The climbAlpha and lookYawOffset floats exist on the owner and the host only: other machines read the two bytes.

The stock movement component does not replicate properties of its own. Call SetIsReplicatedByDefault(true) in the constructor of UAwakenMovementComponent (*engine name*, **verify**), or move these properties to the Character.

```cpp
void UAwakenMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& lifetimeProps) const{ // engine name
    Super::GetLifetimeReplicatedProps(lifetimeProps);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, locomotionState, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, climbKind, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, climbAlphaByte, COND_SkipOwner);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, isStrugglingInCurrent, COND_SkipOwner);
    DOREPLIFETIME(UAwakenMovementComponent, ropeRide);
    DOREPLIFETIME_CONDITION(UAwakenMovementComponent, lookYawOffsetByte, COND_SkipOwner);
}
```

**Saving.** Only one thing here touches a save, and it is not saved data. The mesh index is not saved (problem 1). Locomotion, animation, a climb, a ride, breath and the ragdoll are runtime state and never saved (Doc00 9). A character saved while climbing or riding is written at the bottom of the route or the lower end, through getSaveLocation() (Step 9).

## 6. Files to create

Layout of Doc02 20.3, inside the module TheAwaken. The folder CharacterAnimationFramework already exists with ten empty files: fill them (section 2.1). One file per category holds every type of that category. The same tree exists under Public/ and Private/. The Character, PlayerState and GameMode classes already exist (Game Framework build, Doc B19 6) and are only added to, never replaced.

Moved, deleted and edited (not created):

- Moved (PROPOSED, problem 22): AwakenMovementComponent.h and .cpp, from GameFrameworkClassTable into this folder. AwakenCharacter.cpp changes its include.
- Deleted: the empty placeholder pair AwakenCharacterMovementComponent.h and .cpp in this folder.
- Edited in version 3: GA\_Sprint.cpp, GA\_Crouch.cpp, GA\_Dodge.cpp, GA\_Block.cpp, GA\_Reload.cpp and GA\_WeaponCharge.cpp (the two Locomotion tags in ActivationBlockedTags; GA\_Dodge also calls beginDodge), CombatComponent.cpp (canAttack and getStance), AwakenPlayerState.cpp (bindGatingEvents) and the comment on dashDistance in DA\_ActionDefinition.h.
- Edited: AwakenCharacter.h and .cpp (members, refreshCosmeticMesh, the two calls to it, the damage and death listeners), AwakenPlayerState.cpp (the bodies of OnRep\_cosmeticMeshIndex and assignRandomMesh), AwakenGameMode.cpp (the block inside PostLogin), AwakenWaterBody.cpp (liftSwimmersOntoIce calls applyIceLift), GA\_Dodge.cpp and GA\_Dodge.h (the call to beginDodge, the header comment), and UFirstPersonCameraComponent (the two-argument head hiding, PROPOSED).

```
Public/CharacterAnimationFramework/
    00Enums/E_CharacterAnimationFramework.h
        E_LocomotionState, E_ClimbEndReason, E_CustomMoveMode, E_ClimbRequest, E_BreathMode
    01Structs/S_CharacterAnimationFramework.h
        FS_ClimbRoute, FS_LocomotionStateChanged, FS_CharacterMeshAssigned, FS_FallInfo,
        FS_DeathPresentation, FS_SpeedRule, FS_LookConstraint, FS_BreathState, FS_RopeRideState, FS_MovementNoise
    02Tags/T_CharacterAnimationFramework.h  (+ T_CharacterAnimationFramework.cpp)
        Locomotion.State.*, Locomotion.StateChanged, Locomotion.ClimbKind.*, Character.MeshAssigned
    03Interfaces/BPI_Climbable.h
        UBPI_Climbable / IBPI_Climbable
    04Delegates/D_CharacterAnimationFramework.h
        FD_LocomotionStateChanged
    AwakenMovementComponent.h  (moved here from GameFrameworkClassTable, PROPOSED; + the saved move and the network move data)
    AwakenAnimInstance.h
    BreathComponent.h
    CharacterVisualsComponent.h
    ClimbPointActor.h
    GCN_ActionAnimation.h
    DA_CharacterMeshPool.h  DA_WeaponAnimSet.h  DA_ClimbKind.h  DA_ClimbAnimSet.h
    DA_MovementTuning.h  DA_ContextMontageMapping.h
    UCharacterAnimationSettings.h  CharacterAnimationLog.h

Private/CharacterAnimationFramework/
    (the same 00Enums to 04Delegates tree where a type is internal to the framework)
    CharacterAnimationLog.cpp  (DEFINE_LOG_CATEGORY)
    AwakenMovementComponent.cpp (moved)  AwakenAnimInstance.cpp  BreathComponent.cpp
    CharacterVisualsComponent.cpp  ClimbPointActor.cpp  GCN_ActionAnimation.cpp
    CharacterCheatCommands.cpp  (non-shipping, FAutoConsoleCommandWithWorldAndArgs, Doc B22 4)
    Tests/  (automation specs, one file per test of section 8)
```

**Content to create:** the mesh pool; five DA\_WeaponAnimSet instances; two DA\_ClimbKind and two DA\_ClimbAnimSet instances (Ladder, Rope); DA\_MovementTuning; DA\_ContextMontageMapping; the three entries in Project Settings, Awaken Character Animation; the animation Blueprint; one test map per functional test.

## 7. Hand-off: edits to other documents and decisions

### 7.1 Edits other documents need

Each one is a ripple edit under Doc00 7.1, asserted in the owning document.

| Document | Edit |
| --- | --- |
| R07 | 7: mesh index not saved. 3.12: remove the OPEN marker. 4.3, 5, 10, 11: UBPI\_Climbable and IBPI\_Climbable. Add beginRopeRide, endRopeRide, getLookConstraint, getSaveLocation and the breath component |
| B01, Tag Registry | Rename IClimbable to the UBPI\_ and IBPI\_ names |
| B04 | Remove the sentence about first-person arm versions in the A97 amendment. Read getLookConstraint for the clamp. Extend head hiding to the outfit mesh (the two-argument applyOwnerHeadHidingFromConfig, PROPOSED). R07 does not call setOwnerHeadHidden: the Camera keeps head hiding |
| B09 | Call beginRopeRide and endRopeRide. Name the function that ends a ride for the reason Jumped. Offer an accessor to the line actor's ride state |
| R03, R04 | Add Locomotion.State.Climb and Locomotion.State.RopeRide to ActivationBlockedTags of GA\_Sprint, GA\_Crouch, GA\_Dodge, GA\_Block, GA\_Reload and GA\_WeaponCharge, to UCombatComponent::canAttack and to AAwakenPlayerState::bindGatingEvents (Step 5 item 9). Combat's getStance reads getLocomotionState (Step 5 item 10). GA\_Dodge calls beginDodge. Combat raises Cosmetic.Event.Combat.Swing (PROPOSED, 7.2) |
| R13, B06 | The pawn snapshot calls getSaveLocation |
| B21 | The C.2 queries live on UWaterRegistrySubsystem: say so. AAwakenWaterBody::liftSwimmersOntoIce switches to applyIceLift. Add Cosmetic.Event.Combat.Swing (PROPOSED, 7.2) |
| B17 | Call isDropAhead and playLocalMontage. Read the locomotion state with getLocomotionState(), not the mirror tag |
| R05 | None. UDA\_ArmorStackLayout and UEquipmentSettings already hold the stack position to socket data, and the item definitions hold armorMesh and outfitMesh. The request for new data in version 2 is withdrawn |
| R01 | Decide how the diving tool is detected. The wielded item already replicates COND\_None through UHeldItemComponent, so problem 20 is closed |
| B03, R08 | Answered by the project (problem 7). Record in B03 3.9 which tiers slow walking, so the speed rows match |
| B12 | Fill the noise seam UCombatServices::reportNoise, or replace it with one shared seam (7.2). R07 then changes only reportMovementNoise(). Name the Noise.\* tags of the movement states |
| R06 | Answered: UProgressionComponent::isUnlocked(tag), found with findProgression(world). Record it in R06 as the query for Progression.Ability.Climbing |
| B22 | New commands, the debug view and the new tests of section 8. R07 builds Awaken.Player.Teleport, which B22 assigns to it and the project does not have yet |
| B19 | UAwakenMovementComponent moves into the R07 folder (PROPOSED, 7.2). The class and its path stay the same |
| B02 | Replicate E\_PlayerLifeState. The project holds a TEMPORARY, non-replicated field (Step 13) |
| B20 | Awaken.Net.Emulate is not built. Sections 1 and 8 and Steps 6 and 9 use the engine's Net PktLag and Net PktLoss until it exists |

### 7.2 Decisions still open

| Decision | Whose | Guide's default until decided |
| --- | --- | --- |
| What aiming a firearm is, and whether it slows movement (problem 15) | Designer | No firearm slowdown. Bow and crossbow only |
| Does Explosion damage end a climb or a ride (problem 16) | Designer | No. Melee and Projectile only, as written |
| How the game knows the player has the diving tool (problem 17) | Designer, R01 | Breath stays at the base value |
| Who owns the settled enemy ragdoll (problem 18) | B08, R07 | Player death only |
| Full-body view: draw pass, shadow, head bob (problem 19) | B04, R07 | Hide the head bone and set the near clip |
| Falling into water: no damage (Step 8) | Designer | No damage |
| Rename bStrugglingInCurrent to isStrugglingInCurrent (problem 6) | Designer | Renamed |
| Where UAwakenMovementComponent lives (problem 22) | Designer | PROPOSED: the R07 folder. It moves from GameFrameworkClassTable and nothing else changes |
| How other players see a melee swing or a throw (problem 25) | Designer, R03, B21 | PROPOSED: Combat raises Cosmetic.Event.Combat.Swing on the host. Until decided, other players see no melee swing |
| Which noise seam Doc B12 uses (problem 13) | B12 | The existing UCombatServices::reportNoise. A shared seam replaces it later, in one function |

### 7.3 Entries for the Index

Every PROPOSED (guide) item must also be logged (Doc00 7.3): the speed rows (tags and multipliers) in DA\_MovementTuning, with carry read from UCarryComponent; UCharacterAnimationSettings; the held-item visual and handSocketName; getLocomotionState; requiresUnlock on the route; the Locomotion.State.\* mirror as a TagOnly replicated count; the landing offsets of DA\_ClimbKind; beginRopeRide and endRopeRide; beginDodge; the fall severity rule; the death presentation struct; UBreathComponent and FS\_BreathState; the look yaw offset byte and the climb alpha byte; the move of the movement component into the R07 folder; Cosmetic.Event.Combat.Swing; the two-argument head hiding of the Camera; matchEventTag and stopMessageTag of DA\_ContextMontageMapping; FS\_MovementNoise and its noiseTag; the movement noise timer; the new data assets (DA\_MovementTuning, DA\_ContextMontageMapping, DA\_ArmorVisualLayout); AClimbPointActor; Swim as the engine's swimming mode with Dive as a state inside it.

## 8. Dev Tools and Testing

This closing section is required by Doc B22 3.10. The commands, the debug view and the tests below are PROPOSED additions to Doc B22 3.4, 3.5 and 3.7.

### 8.1 Commands

Named by Doc B22 3.2: Awaken, then the domain, then the verb. Each one runs through the owner's public functions, writes one line to LogAwakenCharacter with the result or the refusal reason tag, never saves, and takes an optional player=\<index>, as the project's other CheatCommands files do (problem 41). The mutating ones run on the host with a target. They live in Private/CharacterAnimationFramework/CharacterCheatCommands.cpp, non-shipping, as FAutoConsoleCommandWithWorldAndArgs, the pattern of the project's other CheatCommands files (for example SurvivalCheatCommands.cpp).

| Command | What it does | Runs |
| --- | --- | --- |
| Awaken.Player.Teleport target | Named by Doc B22 3.4, owner R07, and not built yet: R07 builds it here. Moves the character through the movement component, clears velocity and sets Falling. Refuses water, lava and places outside the world | Host with target |
| Awaken.Player.Down (toggle) | Owned by R03 and R07, and not in the project yet. The lock (Player.State.Incapacitated) can be checked as soon as it exists. The Downed pose waits for the replicated life state of Doc B02 | Host with target |
| Awaken.Character.State | Prints locomotion state, movement mode, each speed rule that applies, climb target and alpha, ride state, look offset and the flow vector | Local, read |
| Awaken.Character.SetMesh index | Sets the cosmetic mesh index through the PlayerState and refuses an index outside the pool | Host with target |
| Awaken.Character.Climb | Runs the same gate as pressing E on the climbable under the cursor, so a refusal prints its reason tag | Host with target |
| Awaken.Character.EndClimb reason | Ends the climb with the chosen E\_ClimbEndReason, so every ending can be reached without building the situation | Host with target |
| Awaken.Character.SetBreath seconds | Sets the remaining breath through the breath component, so a test can sit one second from drowning | Host with target |
| Awaken.Character.Fall height | Places the character at that height above the ground and lets it fall | Host with target |

The situations most likely to break the framework are a climb under a bad network (Net PktLag and Net PktLoss until Awaken.Net.Emulate exists, Step 6) and breath at one second (Step 7). EndClimb and SetBreath exist to reach them in seconds.

### 8.2 Debug view

Awaken.Debug.Locomotion (owner R07, local only, never replicated, non-shipping), a TAutoConsoleVariable\<int32> set to 1, like Awaken.Debug.Water and Awaken.Debug.Carry. It draws the locomotion state above each character, the speed rules that apply, the climb route with the alpha marker and the occupant, the look constraint arc, the flow vector, the rope ride line and the drop-ahead trace.

### 8.3 Log category and Log-level lines

The category is LogAwakenCharacter (Doc B22 3.6), written with CHARACTER\_LOG. Every line names Host, Client or Offline and, where it applies, the stable id of the piece or line. Log level: a locomotion change to or from Climb, Swim, Dive, Squeeze, Dodge or RopeRide; mesh assigned; climb begin and end with the reason; ride begin and end with the reason; ice lift; fall damage applied; breath out and breath refilled; drowning damage; ragdoll started; every refusal with its reason tag. Verbose: changes among Idle, Walk, Sprint, Crouch and Jump, and anything per move.

### 8.4 Automated tests

Tiers are those of Doc B22 3.7. The set holds a normal case, refusals and edges, and replication.

| # | Tier | Test | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | 1 | Speed rules and fall math | Tag sets and rules, with no world | The product is order independent and 1 with no rule. The strong-current factor applies once. Fall damage is 0 at the safe limit and a value exactly at the limit is allowed (Doc02 19.9). The climb alpha is the same before and after a position correction |
| 2 | 1 | Data check | One asset with each defect of Step 2 | Each defect fails the check |
| 3 | 2 | Climbing piece (Doc B22 row, B01 and R07) | A map with a ladder (an AClimbPointActor until the Building framework exists) | Top and bottom. Refused with a carry slot occupied. A second player refused. Hand demolition refused. A collapse makes the climber fall with fall damage. Each of the seven end reasons |
| 4 | 2 | Water and ice | A river map | Swim on water. Walk on solid ice. A swimmer is lifted when the ice turns solid. Dive follows the eye point. Below the threshold a push only. Above it, slowdown and struggle. A crossing fails when the push beats the slowed speed |
| 5 | 2 | Death never waits | Hold the ragdoll in place | Combat.Death and the respawn proceed. A Downed player shows no ragdoll (once Doc B02 replicates the life state). An enemy death writes the death presentation |
| 6 | 3 | Mesh replication | A listen server and one client | Each sees the other's mesh. A late joiner sees both. A respawn keeps it, on the host's own character too. Nothing is written to a save |
| 7 | 3 | Bag animation is local (Doc B22 row) | The owner opens the bag | It plays on the owner's body and the remote copy plays nothing and receives no message |
| 8 | 3 | Climb save (Doc B22 row, R07 and R13) | A client on a climbing rope | After a save and reload the character stands at the bottom and the piece exists. A disconnect on the route places it at the bottom |
| 9 | 3 | Movement under a bad network | Net PktLag=100 and Net PktLoss=5 (Awaken.Net.Emulate Bad when it exists) | Begin and release of a climb show no snap on the owner. Corrections per minute while climbing, sprinting, crouching and riding a rope stay close to the walking baseline. A refusal reaches the owner with its reason |
| 10 | 3 | Off-screen notify | A remote character off screen on the host | A swing whose hit window depends on a notify still resolves on time (3.9) |

### 8.5 Two-player check

On a listen server with one client. The client must see every item below on the host's character as well as the other way round.

1. Both join and see each other's mesh. The client dies and respawns with the same mesh. The host dies and respawns with the same mesh too.
2. Walk, sprint, crouch and jump. Each sees the other's states and hears the footsteps.
3. The host builds a ladder. The client climbs it. The host sees the climber at the right height. The host tries to climb and is refused. The client jumps off and takes fall damage. Repeat once with a bad network on the client (Net PktLag and Net PktLoss, until Awaken.Net.Emulate exists).
4. The client rides a rope. The host sees the ride. An attack ends it and the rider falls. The client sees no stream of corrections during the ride.
5. Both swim in a river. The client dives. The breath indicator shows on the client's screen only. The host sees the struggle in a strong current.
6. The client wields a bow and draws. The host sees the draw, and the client is slowed.
7. The client opens the bag. The host sees no change.
8. The client is killed. The body ragdolls on both machines and the respawn works. A Downed teammate shows the single Downed pose (once Doc B02 replicates the life state).
9. The client turns the camera while standing. The host sees the head turn first and then the turn in place.

### 8.6 Done when

The commands run, the ten tests pass, and the two-player check has been done on a listen server plus one client.
