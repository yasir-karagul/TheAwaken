# The Awaken — Implementation Guide: NPC Framework (Doc R16)

Step-by-step build guide · Unreal Engine 5.8 · Written from Doc R16 (with every amendment up to Index A108) and the documents it touches · Code follows Doc02 §20 · Version 2: checked against the TheAwaken project source (branch yasir, after Doc R07) and against the Doc B12 and Doc R14 implementation guides in this folder, then corrected after an independent review (per-NPC data on a Blueprint class so R14's spawns keep it, the Audio result type, listener lifetime, the client prompt, the dev command that uses the stand-in)

## Fix pass 2026-12 (DECISIONS D1 to D12): read before the steps

This section was added by the fix pass of 2026-12-11 (branch `yasir`). The code in `Source/TheAwaken` now differs from some steps below. Where a step shows older code, **the code in Source is the reference**, and the rows below say what changed and why. The editor side is in `FIXPASS_EDITOR_CHANGES.md`; the list of all frameworks changed is in `FIXPASS_FRAMEWORKS_CHANGED.md`.

| Where (class / file) | What is different now | From |
|---|---|---|
| `ANPC_Base::canInteract` | The "Busy (held by a scene)" refusal logs at Verbose (it ran at the focus rate). | OPT-NPC-001 |

---
> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** This guide is "version 2", checked against the project before Doc R07's later work. The code matches its structure: the same files exist (`NPC_Base`, `NPCAmbientVoiceComponent`, `NPCBarkSubsystem`, `UNPCSettings`, `NPCLog`, `NPCCheatCommands`, `NPCDebugDraw`, the tests), and no default value of a shared member differs. What changed since, and nothing else:
> 1. **Problem 6 is closed.** `Interaction.Talk` exists and `ANPC_Base` returns it. Problems 16 and 19 are closed too (see the "Built since" row in 2.1).
> 2. **Problem 4 is closed.** `ADialogueTestNpc` is **gone** from the code. `Awaken.Dialogue.Start` now iterates every `ANPC_Base` (Doc R11 guide, Step 13.2, note). Step 11's deletion of the stand-in is done.
> 3. **The Debug switches.** `Awaken.Debug.Streaming` is read by `NPCDebugDraw` but registered by `AIDebugDraw.cpp` (Doc B12) beside `Awaken.Debug.Navigation`; the NPC guide does not name them.
> 4. **Not changed:** the NPC base, the talk lock, the scene hand-off, the barks, the ambient voice, saving.

## 1. How to use this guide

This guide turns Doc R16 into an ordered build. It changes no design decision. Where the documents are silent, contradict each other or carry stale text, section 2 says so. Anything the guide has to invent is marked **PROPOSED (guide)** so it can be logged in the Index (Doc00 7.3). Where the project already holds a class, an interface or a tag, the guide uses it and says so (section 2.1).

Every step has four parts: **Goal**, **Build**, **Code** (only where the spec leaves room for mistakes) and **Done when**. Spec sections are cited as (3.5) for Doc R16 and (Doc R11 3.2) for other documents. "The B12 guide" and "the R14 guide" mean TheAwaken\_DocB12\_StepByStep\_Implementation\_Guide.md and TheAwaken\_DocR14\_StepByStep\_Implementation\_Guide.md in this folder.

**Build order.** R16 is a thin layer on top of Doc B12 (R16 §1: "Hard: behavior and the NPC profile data asset live there"). Build B12 first, from its guide. R14 is not needed to build R16: R16 only gives R14 the actor it spawns.

**Conventions used in every code block**

- Doc02 §20: camelCase for every variable, parameter and function; no b prefix on booleans; enum values in PascalCase; the prefixes E\_, FS\_, UBPI\_/IBPI\_, FD\_, T\_ and UDA\_; braces as in 20.4 (`){` on one line, `}` alone on its line, `}else{` joined, braces always).
- The spec writes names in PascalCase (RequestAmbientVoice, AmbientVoiceTag, CooldownMin, EligibilityRadius). In code they are camelCase (requestAmbientVoice, ambientVoiceTag, barkCooldownMin, barkEligibilityRadius: the B12 guide put the bark fields on the profile with a bark prefix).
- Names that Unreal defines keep their exact spelling (Doc02 20.5): BeginPlay, EndPlay, GetLifetimeReplicatedProps, the \_Implementation suffix of interface functions and the like. They are marked *engine name* where they first appear.
- There is no new module. All code goes in the existing module TheAwaken, in the folder NPCFramework (under Public/ and Private/), with the export macro THEAWAKEN\_API.

## 2. Read this first: problems found in the documents

I read R16 together with Doc00, Doc02, the Tag Registry, the B12 and R14 guides and the documents R16 touches (B11, B12, B15, B18, B21, B22, R07, R09, R10, R11, R13, R14, R17). **Stale** and **Naming** rows are small text fixes. **Gap** rows are filled by a proposal in this guide. **Open** rows need a decision from the designer or another framework owner. **Project** rows come from the check against the project source. **Conflict** rows are two documents that disagree. **Risk** rows are timing or network risks, each handled in the step named.

| # | Type | What the documents say | What this guide does |
| --- | --- | --- | --- |
| 1 | Project | §9 lists ANPC\_Base.h/.cpp and UNPCAmbientVoiceComponent.h/.cpp. The project already has the folder NPCFramework with six empty placeholders: NPC\_Base.h/.cpp, NPCAmbientVoiceComponent.h/.cpp and 02Tags/T\_NPCFramework.h/.cpp | Fill them, keep the file names, and create the rest beside them (Step 1) |
| 2 | Project | §2: "ANPC\_Base is a base class that composes the AI components from Doc B12". The B12 guide builds those components on ABaseAICharacter, the pawn every AI character uses, and says "R16's ANPC\_Base derives from it" | ANPC\_Base derives from ABaseAICharacter. It adds only what R16 owns: the Talk hand-off, the talk lock, the scene hand-off and the barks (Step 3) |
| 3 | Project | 3.3: every friendly NPC carries a stable NPCId (GUID). The B12 guide already gives every AI character npcId (FGuid, kind 1 for placed, kind 2 for spawned) with its editor check, its PIE rule and the lookup UAINPCLibrary::findByNpcId | R16's NPCId is that inherited field. R16 adds no second id and no second editor check; it answers IBPI\_DialogueNpc::getNpcId from it (Step 5) |
| 4 | Project | 3.4 and Doc R11: the base actor holds the per-NPC lock and starts BeginDialogue. Doc R11 is built: IBPI\_DialogueNpc (getNpcId, getDialogueTree, isNpcAlive, getTalkingPlayer, tryTakeTalkLock, releaseTalkLock), UDialogueComponent (findForPlayer, canStartDialogue, startDialogue, endConversationOfNpc) and a TEMPORARY stand-in, ADialogueTestNpc, that says "DELETE this file and its .cpp when R16 lands". The dev command Awaken.Dialogue.Start iterates TActorIterator\<ADialogueTestNpc> (DialogueDevCommands.cpp); R11's automated tests are pure logic and do not use the stand-in | ANPC\_Base implements IBPI\_DialogueNpc exactly as the stand-in does. Awaken.Dialogue.Start is switched to any actor that implements UBPI\_DialogueNpc, then the stand-in is deleted (Steps 5, 11) |
| 5 | Project | 3.4: "The player looks at an NPC and presses interact". Doc B18 is built: IBPI\_Interactable has nine functions (getInteractionTag, getInteractionKind, canInteract, getPrompt, interact, getLockPolicy, getNoise, getInteractionPriority, isInteractableBy), and the stand-in shows the Talk pattern: a Press, no B18 lock (the dialogue lock is its own), canInteract delegating to canStartDialogue, interact calling startDialogue on the host | ANPC\_Base implements the nine functions the same way (Step 4) |
| 6 | Gap | No Interaction.Talk tag exists. The stand-in returns T\_Interaction\_WorldObject as a "PLACEHOLDER: R16/B18 own a real Interaction.Talk tag (question Q8)". The interaction type tags (Door ... WorldObject) are declared by B11 in T\_InteractionFrameworkExtension, and the Tag Registry names B11 their owner; B18's tag file holds only refusal reasons and messages | PROPOSED (guide): Interaction.Talk, declared in B11's T\_InteractionFrameworkExtension.h/.cpp beside T\_Interaction\_WorldObject (closes Q8 with B11 and B18). R16 uses it and does not declare it (Step 2, 7.1) |
| 7 | Gap | 3.4: "while an NPC is under scene control Talk is refused with Busy". R11's canStartDialogue checks the lock through getTalkingPlayer and knows nothing of scenes, and a scripted start (a trigger volume, R11 3.3) does not go through canInteract | Two places: canInteract refuses with Interaction.FailReason.Busy while the NPC is held by a scene, before it asks R11; and tryTakeTalkLock returns false while held, so a scripted start fails too (Steps 4, 5, 6) |
| 8 | Project | 3.6 and Doc R17 3.4: an NPC in the scene's actor list hands over control on Cinematic.SceneStarted, counted per scene, and takes its duty back on the last Cinematic.SceneEnded. The B12 guide already offers UGoalComponent::suspendForScene / resumeAfterScene with the count, and a TEMPORARY listener that "R16 replaces". R17 builds the actor list by Actor Tag = the scene tag (CinematicSubsystem::collectSceneActors). FS\_CinematicSceneMessage::actors "may be empty on SceneEnded" | ANPC\_Base owns the listener (server only), matches SceneEnded to the recorded sceneTag and player, never to the actor list, and calls B12's two functions. B12's TEMPORARY listener is deleted (Steps 6, 11) |
| 9 | Gap | 3.4 and R17 3.4: "a scene that lists the NPC ends an open conversation with it (end cause SceneTookNPC)". R17's code does not do it: it only waits while another scene holds the NPC | ANPC\_Base calls UDialogueComponent::endConversationOfNpc(this, E\_DialogueEndReason::SceneTookNPC) on SceneStarted before it suspends (Step 6) |
| 10 | Gap | Doc R11 F4 (DialogueComponent.cpp): "R16 should call endConversationOfNpc BEFORE the NPC dies or despawns". The end causes are a closed list (R11 3.6): "a despawn reuses NPCDied". The B12 guide has no hook for "this AI just died" that a subclass can use | PROPOSED edit to the B12 guide: ABaseAICharacter gets virtual void onDeathConfirmed(), called first by B12's death handling. ANPC\_Base overrides it to end the conversation with NPCDied. EndPlay with Destroyed or RemovedFromWorld does the same, earlier than R11's own warning path (Step 7) |
| 11 | Gap | IBPI\_DialogueNpc::isNpcAlive has no definition for an AI character | Alive means the core vitals' current health is above 0 and B12's woundedState is not Dead (Step 5) |
| 12 | Gap | Doc R11 G12: "R16 keeps it loaded": the host holds the dialogue tree loaded, as the stand-in does in BeginPlay | ANPC\_Base loads its tree with LoadSynchronous on the host in BeginPlay and keeps it in a Transient UPROPERTY (Step 3) |
| 13 | Gap | Doc R11 3.1 and S6-F20: "On Peaceful (bQuestsEnabled false) story-only NPCs are not spawned". A story-only NPC is one whose tree is HostOnly (R11, A87: "A non-helper NPC exists only for a story part and is host only (WhoCanTalk on its tree)"). Placed story-only NPCs exist regardless, and R14's Peaceful start places every roster NPC | PROPOSED (guide): a story-only NPC (tree whoCanTalk HostOnly) removes itself at initialization when the difficulty profile's questsEnabled is false, through a B12 hook virtual bool shouldExistInWorld() (edit to the B12 guide). R14's Peaceful start skips roster rows whose unit class has a default dialogueTree with whoCanTalk HostOnly (edit to the R14 guide; this works because the tree is a class default, problem 28) (Step 3) |
| 14 | Gap | 3.4 and Doc R11 3.6, A87 item 110: "An NPC with an open conversation is kept loaded and is not despawned or streamed out". Under World Partition a cell cannot be held loaded by one actor | The talking player is beside the NPC and is a streaming source, so its cell stays loaded. R14 already refuses to despawn a locked NPC (the R14 guide, Step 16) and B12's tiers never remove actors. Nothing else is needed; the R16 test checks it (Step 5, section 8.4) |
| 15 | Gap | §5: "Ambient barks are local, cosmetic and not authoritative ... each client decides its own." The suppression rules (no bark while a dialogue session is open, in a scene, or reacting to a threat, 3.5) need state that clients have. The talk lock is host only and never replicated (R11) | PROPOSED (guide): ANPC\_Base replicates talkingPawn (a weak pawn reference, COND\_None) that the host sets with the lock. The scene state and the threat reaction already reach clients as B12's replicated AI.State.Suspended and AI.State.\* tags (Fleeing, Warning, Defending, Hiding) (Steps 5, 8) |
| 16 | Gap | 3.5: "The shared gate is one timestamp: no other ambient bark in the area within a short window". "In the area" has no size. S5-F37 adds a per-area limit (the maximum barks at once within a radius), the numbers staying with Doc R09 | PROPOSED (guide): UNPCBarkSubsystem, a world subsystem on every machine, keeps the recent barks of that machine (location, time, sound handle). The gate refuses a bark within gateRadiusCm of another bark younger than gateSeconds (default 2, 3.5); both values are R16's, in UNPCSettings. The area limit refuses one when maxBarksInArea barks are still playing within barkAreaRadiusCm. Those two numbers "stay with Doc R09" (S5-F37), so they are PROPOSED fields of R09's UDA\_AudioTuning beside maxVoices and hearingDistance, read through UAudioSubsystem::getTuning() (Step 8, 7.1) |
| 17 | Project | 3.5: "The line to speak is an existing Audio voice identity tag (Doc R09). This framework creates no new voice tag root." Doc R09 3.7 names the root Audio.Voice.\*, and UAudioSubsystem::playVoice(voiceTag, speaker, E\_VoicePriority) is built, with the classes Ambient, Combat and Dialogue; R09 drops the lowest class first and does not repeat R16's gate | The bark calls playVoice(profile->ambientVoiceTag, npc, E\_VoicePriority::Ambient) on the local machine. A refusal from Audio is NPC.FailReason.NoValidVoiceLine (Step 8) |
| 18 | Project | 3.5 and Round 4 of B12: the bark settings live on the B12 profile. The B12 guide adds ambientVoiceTag, barkCooldownMin, barkCooldownMax, barkEligibilityRadius (defaults 16, 24, 1500) | Read from the NPC's profile; nothing on ANPC\_Base (Step 8) |
| 19 | Open | §8 RESOLVED (A112): "an NPC turns to face the player while talking (presentation, Doc R07)". Doc R11: "While a dialogue session is open the NPC keeps doing its duty (nothing pauses)". Turning the whole body would fight the duty's movement | PROPOSED (guide): the NPC turns its head and upper body toward the talking player (an aim offset in R07's AnimInstance, fed by the replicated talkingPawn); the body keeps its duty. Designer confirms (7.2) (Step 9) |
| 20 | Stale | The Tag Registry lists NPC.Behavior.\* with owner R16. R16 defines no behavior tag; §3.2 gives all behavior to B12 | Not declared. Remove the row from the Tag Registry (7.1) |
| 21 | Gap | §4 lists NPC.FailReason.NotEligibleToSpeak, AmbientVoiceGated, NoValidVoiceLine. "Gating is an expected outcome, not an error" | Declared in T\_NPCFramework; logged at Verbose, never as warnings (Steps 2, 8) |
| 22 | Gap | 3.4: the Talk prompt needs text. Doc R10 3.3 (A89): every player-facing text is a text key | PROPOSED (guide): the verb key NPC.Prompt.Talk and a per-NPC displayNameKey field on ANPC\_Base (Step 4) |
| 23 | Project | Doc B21: makeInstigatorId returns an empty GUID for NPCs "once R16 names the NPCId accessor (gap G9)" and findInstigatorActor has no NPC registry. The B12 guide already fixes both from npcId and findByNpcId | Nothing more in R16: an ANPC\_Base is an ABaseAICharacter, so the B12 fix covers it (7.1 names it) |
| 24 | Project | 3.7 and 3.8: R16 saves nothing; facts are owned by B12 (duty, orders, position, weapon list, health), R14 (alive, respawn, found place), R11 (seen nodes), R06 (discovered). The restore order row 10 names R16 | R16 has no save participant. Row 10's key is B12's AI.NPCs (the B12 guide); R16 adds nothing to it (Step 10) |
| 25 | Gap | 3.4 orders and weapon-priority edits "through the Talk dialogue as host-validated requests". The B12 guide offers requestOrder and requestWeaponPriority on the NPC and leaves the dialogue effect to R11 | Not R16's: R11 calls B12 directly. R16 only makes sure the NPC actor is the one R11 already holds (7.1, no R16 code) |
| 26 | Risk | The talk lock is host state and must never survive the end of a session or the player leaving | R11 releases it for every end cause (3.6). ANPC\_Base also drops it when the holder's PlayerState is gone (a weak reference) and on EndPlay (Step 5) |
| 27 | Gap | B22 3.6: LogAwakenNPC for R16. B22 3.5 names R16 as a co-owner of the Navigation and Streaming views. No commands or tests are listed for R16 | Section 8: commands, the NPC debug view, logs and tests. R16 adds lines to the two shared views (Navigation: a held NPC's paused path; Streaming: the talk lock and the bark gate) |
| 28 | Gap | The tree and the name are per individual NPC (3.4). If they were per level instance (EditInstanceOnly), every copy R14 spawns would lose them: R14's roster row holds only npcId, unit (class and profile), placed transform and discovery tag, and a respawn, the Peaceful start and a re-created streamed NPC all spawn the unit's class (the R14 guide, Steps 3, 14, 15) | PROPOSED (guide): dialogueTree and displayNameKey are class defaults (EditDefaultsOnly) on one Blueprint child of ANPC\_Base per individual NPC (BP\_NPC\_\<Name>). R14's roster bakes that class as the unit, so every spawned copy carries both. Awaken.NPC.Validate warns on a placed ANPC\_Base whose class has no tree, so a forgotten tree is seen (Step 3) |
| 29 | Conflict | 3.3: NPCId is "the player-created kind for one that Doc R14 spawns". Doc02 19.3 maps NPCs to kind 1, and the R14 guide (problem 33) keeps the NPC's own id on a respawn, because the id is who the NPC is | Friendly NPCs always keep their kind 1 id; R14 reuses it. Fix R16 3.3 (7.1) (Step 10) |
| 30 | Gap | The B12 guide's TEMPORARY scene listener in UGoalComponent covers every ABaseAICharacter. ANPC\_Base covers only friendly NPCs (§0.2 gives hostile creatures to B12), and R17 3.3 has scenes at enemy bases whose enemies can carry the scene's Actor Tag | B12's listener stays for owners that are not an ANPC\_Base (it returns early for an ANPC\_Base) and loses its TEMPORARY label. ANPC\_Base owns the friendly hand-off (Steps 6, 11) |
| 31 | Project | R16 §4 and A95: the Essential flag is a field of the B12 profile. The B12 guide already handles it (health floor, recovery), and an Essential NPC never dies | No R16 code. The kill command and the death test need a non-Essential profile (section 8) |
| 32 | Risk | canInteract also runs on the client for the prompt. The scene record and the lock are host state, but the guide already replicates talkingPawn and B12 replicates AI.State.Suspended | On a client, canInteract refuses with Busy when the NPC carries AI.State.Suspended or talks to another pawn, so a guest sees no prompt on a held or busy NPC. The host keeps the authoritative check (Step 4) |

### 2.1 What the project already holds

| Piece | In the project | What this guide does |
| --- | --- | --- |
| Folder NPCFramework | Six empty placeholders (problem 1) | Fill and extend (Step 1) |
| IBPI\_DialogueNpc, UDialogueComponent, E\_DialogueEndReason | Built by R11 (problem 4); NPCDied and SceneTookNPC exist | Implemented and called (Steps 5, 6, 7) |
| ADialogueTestNpc | TEMPORARY Talk stand-in, used by Awaken.Dialogue.Start | Pattern for Steps 4 and 5; deleted in Step 11 after the command is switched |
| IBPI\_Interactable | Nine functions (B18) | Implemented (Step 4) |
| Interaction.FailReason.HostOnly, Busy, EnemyAware, Cooldown, NotAllowedInState | Declared by B18 | Used, never redeclared |
| UAudioSubsystem::get, playVoice, isSoundActive, getTuning; FS\_AudioResult {handle, failReason}; E\_VoicePriority; UDA\_AudioTuning; Audio.Voice.\* | Built by R09 | The bark call and the area limit (Step 8) |
| UCinematicSubsystem, FS\_CinematicSceneMessage | Built by R17: actors by Actor Tag, the per-player record | The scene hand-off (Step 6) |
| UDifficultyProfile::questsEnabled | Built by B13 | The Peaceful story rule (Step 3) |
| From the B12 guide (build first) | ABaseAICharacter (npcId, profile, the AI components, AI.State.\* mirror tags, findByNpcId), UGoalComponent::suspendForScene / resumeAfterScene, UDA\_NPCProfile bark fields, the TEMPORARY scene listener | ANPC\_Base derives from it and replaces the listener |
| From the R14 guide | Roster rows for friendly NPCs, respawn by npcId, despawn refused while locked | ANPC\_Base is the class R14 spawns for friendly units |
| ~~Not built~~ **Built since (Dec 18, 2026, from the code)** | `Interaction.Talk` (problem 6: `T_Interaction_Talk` in B11's tag files, returned by `ANPC_Base::getInteractionTag`), the NPC-facing aim offset in R07 (problem 19: `AwakenAnimInstance` has `lookTargetYaw`, `lookTargetPitch`, `lookTargetAlpha`, and `ANPC_Base::getLookTarget`), the area limit fields in `UDA_AudioTuning` (problem 16: `barkAreaRadiusCm` 2000 and `maxBarksInArea` 2, marked PLACEHOLDER grey-box) | The PROPOSED edits of 7.1 are done for these three |

## 3. Architecture at a glance

### 3.1 What lives where

Names marked \* are PROPOSED (guide).

| Piece | Class | Lives on | State and replication | Spec |
| --- | --- | --- | --- | --- |
| The friendly NPC | ANPC\_Base : ABaseAICharacter | World (placed or spawned by R14), one Blueprint child per individual NPC | Inherits B12's replication. Adds dialogueTree and displayNameKey (class defaults, problem 28), talkingPawn (COND\_None)\*, the lock (host only, never replicated), the scene control record (host only) | §2, 3.3, 3.4, 3.6 |
| Barks | UNPCAmbientVoiceComponent | ANPC\_Base, every machine | Local only, never replicated | 3.5 |
| Bark gate and limit\* | UNPCBarkSubsystem | World subsystem, every machine | Local only | 3.5, S5-F37 |
| Tuning\* | UNPCSettings (UDeveloperSettings) | Config | gateSeconds, gateRadiusCm, barkRetrySeconds, faceTalker, talkPromptVerbKey (the area limit is R09's, problem 16) | 3.5 |

### 3.2 Three rules to keep in mind for every step

- **Thin layer.** Behavior is B12's, content is R11's, sound is R09's, spawning is R14's. R16 owns identity (through B12's field), the Talk hand-off, the lock, the scene hand-off and barks (§3.2). If a step starts to decide what the NPC does, it belongs to B12.
- **Host decides, clients present.** The lock and the scene hand-off are host state. Barks are local on every machine and decided by each one (§5).
- **One owner at a time** (3.4, A108 D6): talking, a scene and nothing else. A scene ends a conversation; a held NPC refuses Talk.

### 3.3 What R16 reads and sends

| R16 reads | How it arrives | What R16 does with it |
| --- | --- | --- |
| A Talk press | B18 calls canInteract (client and host) and interact (host) | Starts the R11 conversation (Step 4) |
| Cinematic.SceneStarted, Cinematic.SceneEnded (R17) | Messages, acted on only on the host | Scene hand-off, conversation end (Step 6) |
| The NPC's death (B12's onDeathConfirmed, PROPOSED) | Virtual call on the host | Ends the conversation with NPCDied (Step 7) |
| AI.State.\* tags (B12) | Replicated loose tags on the NPC's ASC | Bark suppression (Step 8) |
| The local player pawn | Each machine | Bark eligibility (Step 8) |

**R16 sends:** startDialogue and endConversationOfNpc to R11; suspendForScene and resumeAfterScene to B12; playVoice to R09 (local).

## 4. The build

### Step 1 — Prerequisites, folders and the log category

**Goal.** Everything R16 calls exists, and R16's files are laid out as Doc02 20.3 requires.

**Build.**

1. **Prerequisites** (problem 2): from the B12 guide, ABaseAICharacter with npcId, profile, the AI components and these accessors: getProfile(), getCoreVitals(), getGoal() (the UGoalComponent), getWounded() (woundedState), isPhaseHidden() and a state-tag query (hasStateTag) for the AI.State.\* mirror tags; UGoalComponent::suspendForScene and resumeAfterScene; UDA\_NPCProfile with the four bark fields; UAINPCLibrary::findByNpcId. From the project: R11, R09, R17, B11 and B18 as listed in section 2.1.
2. **Edits other frameworks must make first** (7.1, Step 11 lists them by file): Interaction.Talk in B11's tag files (problem 6); onDeathConfirmed and shouldExistInWorld as virtual hooks on ABaseAICharacter, plus any of the accessors of item 1 that B12 does not have yet (problems 10, 13); barkAreaRadiusCm and maxBarksInArea in R09's UDA\_AudioTuning (problem 16); the look-target interface for R07's AnimInstance (problem 19, optional until the designer confirms).
3. **Folders.** Use the existing folder NPCFramework and keep the placeholder file names (problem 1):

```
Public/NPCFramework/
    02Tags/T_NPCFramework.h                  (exists, empty; .cpp under Private/NPCFramework/02Tags, exists, empty)
    01Structs/S_NPCFramework.h               (new folder)
    NPC_Base.h                               (exists, empty: holds ANPC_Base)
    NPCAmbientVoiceComponent.h               (exists, empty)
    NPCBarkSubsystem.h  UNPCSettings.h  NPCLog.h
Private/NPCFramework/
    NPC_Base.cpp (exists)  NPCAmbientVoiceComponent.cpp (exists)
    NPCBarkSubsystem.cpp  UNPCSettings.cpp  NPCLog.cpp
    NPCCheatCommands.cpp  NPCDebugDraw.cpp
    Tests/NPCFrameworkTests.cpp
```

   R16 has no enum, interface or delegate of its own (the look-target interface of Step 9 belongs to R07), so 00Enums, 03Interfaces and 04Delegates are not created (Doc02 20.3 asks for one file per category that exists).
4. **Log category** LogAwakenNPC (Doc B22 3.6) in NPCLog.h with an NPC\_LOG macro that names Host, Client or Offline through InventoryLog::roleName, exactly like CarryLog.h.

**Done when.** The module compiles with the R16 headers present; the B11, B12 and R09 additions of item 2 exist.

### Step 2 — Tags, structs and settings

**Goal.** The few types R16 needs exist.

**Build.**

1. **Tags** in T\_NPCFramework.h / .cpp (UE\_DECLARE\_GAMEPLAY\_TAG\_EXTERN and UE\_DEFINE\_GAMEPLAY\_TAG\_COMMENT): NPC.FailReason.NotEligibleToSpeak, NPC.FailReason.AmbientVoiceGated, NPC.FailReason.NoValidVoiceLine (§4), and NPC.FailReason.AreaLimitReached (PROPOSED, S5-F37). No NPC.Behavior.\* (problem 20). Interaction.Talk is B11's (problem 6): include its header.
2. **Structs** in 01Structs/S\_NPCFramework.h: FS\_BarkRecord (location, startTime, the sound handle Audio returned, speaker weak pointer; local only) and FS\_SceneControlRecord (sceneTag, player weak pointer; host only).
3. **UNPCSettings** (UDeveloperSettings, Config = Game, DefaultConfig, static get()):

| Field | Default | Source |
| --- | --- | --- |
| gateSeconds | 2.0 | 3.5 "about 2 seconds, data" |
| gateRadiusCm | 2000 (grey-box) | problem 16: the size of "the area" |
| barkRetrySeconds | 3.0 (grey-box) | how soon an NPC tries again after a gated or ineligible attempt |
| faceTalker | true | problem 19 |
| talkPromptVerbKey | NPC.Prompt.Talk (FName, like FS\_InteractionPrompt::verbText) | problem 22 |

The area limit (barkAreaRadiusCm 2000, maxBarksInArea 2, both grey-box) lives in R09's UDA\_AudioTuning (problem 16).

**Code.**

```cpp
// 01Structs/S_NPCFramework.h
USTRUCT()
struct THEAWAKEN_API FS_BarkRecord{
    GENERATED_BODY()

    FVector location = FVector::ZeroVector;
    double startTime = 0.0;            // world seconds on this machine
    FS_SoundHandle handle;             // "still playing" for the area limit is UAudioSubsystem::isSoundActive(handle)
    TWeakObjectPtr<AActor> speaker;
};

USTRUCT()
struct THEAWAKEN_API FS_SceneControlRecord{
    GENERATED_BODY()

    FGameplayTag sceneTag;
    TWeakObjectPtr<APlayerState> player;
};
```

**Done when.** The four NPC.FailReason tags appear in the tag editor; Interaction.Talk exists once, in B11's file.

### Step 3 — ANPC\_Base: the class, its data and its life

**Goal.** One base class for every friendly NPC, derived from B12's AI character, with the data R16 owns.

**Build.**

1. **Class**: ANPC\_Base : public ABaseAICharacter, IBPI\_Interactable, IBPI\_DialogueNpc (problem 2). It inherits npcId, profile, the ASC and every B12 component. The constructor adds UNPCAmbientVoiceComponent.
2. **Data**, as class defaults (EditDefaultsOnly) on one Blueprint child of ANPC\_Base per individual NPC, BP\_NPC\_\<Name> (problem 28): dialogueTree (TSoftObjectPtr\<UDA\_DialogueTree>; empty = no Talk option, barks only, 3.4), displayNameKey (FName text key, problem 22). R14's roster bakes that class as the unit, so a respawned, Peaceful-start or re-created copy carries both.
3. **Runtime state**: loadedTree (UPROPERTY Transient, host only, problem 12); talkingPlayer (TWeakObjectPtr\<APlayerState>, host only, never replicated: the lock, R11 3.2); talkingPawn (a pawn reference in a Replicated UPROPERTY with COND\_None and an OnRep, PROPOSED, problem 15); sceneControls (TArray\<FS\_SceneControlRecord>, host only); two FGameplayMessageListenerHandle members for the Cinematic listeners.
4. **BeginPlay** (*engine name*): Super first (B12's initialization rules apply, including its wait for GameFlow.WorldRestored). B12 may initialize and destroy the actor inside Super (shouldExistInWorld, a dead copy), so the next line is `if(IsActorBeingDestroyed()){ return; }`. Then, on the host: load the tree (problem 12) and, only if UGameplayMessageSubsystem::HasInstance(GetWorld()) (the UHarvestSubsystem pattern), register the two Cinematic listeners and keep their handles (Step 6).
5. **shouldExistInWorld** (override of the PROPOSED B12 hook, problem 13): false when the tree is set, its whoCanTalk is E\_DialogueWho::HostOnly (a story-only NPC) and UDifficultySubsystem::get(this)->getProfile()->questsEnabled is false (Peaceful). B12 then destroys the actor at initialization, before anything else runs. Loading the tree here is fine: it is a small data asset and the host keeps it anyway.
6. **Who places it**: a designer in the level (kind 1 id), or R14 for a respawn or the Peaceful start (R14 spawns the roster row's class, which is an ANPC\_Base Blueprint, with the same npcId).
7. **GetLifetimeReplicatedProps** (*engine name*): Super, then talkingPawn with COND\_None.

**Code.**

```cpp
// Public/NPCFramework/NPC_Base.h (selected)
UCLASS(Blueprintable)
class THEAWAKEN_API ANPC_Base : public ABaseAICharacter, public IBPI_Interactable, public IBPI_DialogueNpc{
    GENERATED_BODY()

public:
    ANPC_Base(const FObjectInitializer& objectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& outLifetimeProps) const override;

    // ---- B12 hooks (PROPOSED edits to the B12 guide) ----
    virtual bool shouldExistInWorld() const override;   // a story-only NPC on Peaceful: no (problem 13)
    virtual void onDeathConfirmed() override;          // ends the conversation with NPCDied first (problem 10)

    bool isHeldByScene() const{
        return sceneControls.Num() > 0;
    }
    APawn* getTalkingPawn() const{
        return talkingPawn.Get();
    }

    // Per individual NPC, as class defaults of its own Blueprint child, so R14's spawned copies keep them (problem 28).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|NPC") TSoftObjectPtr<UDA_DialogueTree> dialogueTree;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Awaken|NPC") FName displayNameKey;

protected:
    UPROPERTY(VisibleAnywhere) TObjectPtr<UNPCAmbientVoiceComponent> ambientVoice;

private:
    UPROPERTY(Transient) TObjectPtr<UDA_DialogueTree> loadedTree;           // host: R11 G12
    TWeakObjectPtr<APlayerState> talkingPlayer;                             // host only, never replicated (R11 3.2)
    UPROPERTY(ReplicatedUsing = OnRep_talkingPawn) TWeakObjectPtr<APawn> talkingPawn;   // PROPOSED (problem 15)
    TArray<FS_SceneControlRecord> sceneControls;                            // host only (Step 6)
    FGameplayMessageListenerHandle sceneStartedHandle;
    FGameplayMessageListenerHandle sceneEndedHandle;

    UFUNCTION() void OnRep_talkingPawn();
    void onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);   // RegisterListener's member signature
    void onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message);
};
```

```cpp
// Private/NPCFramework/NPC_Base.cpp (selected)
bool ANPC_Base::shouldExistInWorld() const{
    const UDA_DialogueTree* tree = dialogueTree.LoadSynchronous();
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    const UDifficultyProfile* rules = difficulty != nullptr ? difficulty->getProfile() : nullptr;
    if(tree != nullptr && tree->whoCanTalk == E_DialogueWho::HostOnly && rules != nullptr && !rules->questsEnabled){
        NPC_LOG(Log, this, "story-only NPC %s removed: quests are off (R11 3.1, S6-F20)", *npcId.ToString());
        return false;
    }
    return Super::shouldExistInWorld();
}
```

**verify** the replication of a TWeakObjectPtr\<APawn> UPROPERTY in 5.8; if UHT refuses it, use TObjectPtr\<APawn> (the pawn is replicated anyway, so the reference resolves on clients).

**Done when.** A BP\_NPC\_Test child of ANPC\_Base with a profile and a tree, placed in TestMap\_AI, initializes through B12 and runs its duty; a copy spawned by R14 (or Awaken.AI.Spawn) from the same class has the same tree and name; a child whose tree is HostOnly does not exist on Peaceful.

### Step 4 — The Talk interaction (IBPI\_Interactable)

**Goal.** A player presses E on an NPC and the conversation starts on the host, exactly as R11 and B18 expect (3.4).

**Build.** The nine functions, following ADialogueTestNpc (problem 5):

| Function | Answer |
| --- | --- |
| getInteractionTag | Interaction.Talk (problem 6) |
| getInteractionKind | E\_InteractionKind::Press |
| canInteract (client for the prompt, host for the request) | On the host: isHeldByScene → Busy (problem 7). On a client: AI.State.Suspended, or talkingPawn set to a pawn other than the instigator → Busy (problem 32), so a guest sees no prompt; the host's answer stays the one that counts. Then UDialogueComponent::findForPlayer(instigator)->canStartDialogue(this, failReason); no component → NotAllowedInState |
| getPrompt | verbText = talkPromptVerbKey, objectName = displayNameKey (text keys, R10 3.3) |
| interact (host only, after B18's checks) | UDialogueComponent::findForPlayer(instigator)->startDialogue(this) |
| getLockPolicy | E\_InteractionLockPolicy::None: the dialogue lock is its own and B18's lock must not double it |
| getNoise | false: talking makes no AI noise |
| getInteractionPriority | 0 |
| isInteractableBy | true only when dialogueTree is set and the NPC is alive: no tree, no Talk option (3.4) |

Refusals show no prompt; a press anyway shows R11/B17's reason line (R11 3.3a). Orders and weapon-priority edits are R11 choice effects calling B12 (problem 25), not R16 functions.

**Code.**

```cpp
// Private/NPCFramework/NPC_Base.cpp (selected)
bool ANPC_Base::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const bool isHeld = HasAuthority() ? isHeldByScene() : hasStateTag(T_AI_State_Suspended);   // a client reads B12's replicated tag (problem 32)
    const bool isTalkingToOther = !HasAuthority() && talkingPawn.IsValid() && talkingPawn.Get() != instigator;
    if(isHeld || isTalkingToOther){
        failReason = T_Interaction_FailReason_Busy;   // one owner at a time (R16 3.4, A108 D6)
        return false;
    }
    const UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return dialogue->canStartDialogue(this, failReason);   // R11 3.3a: tree and alive, who, lock, state, hunted, cooldown, hands
}

void ANPC_Base::interact_Implementation(AActor* instigator){
    if(UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator)){
        dialogue->startDialogue(this);   // host: B18 has run its checks
    }
}
```

**Done when.** Pressing E on BP\_NPC\_Test opens the conversation for that player; an NPC with no tree shows no prompt; a second player is refused with Busy while the first talks; a HostOnly tree refuses a guest with HostOnly.

### Step 5 — The dialogue NPC interface and the talk lock (IBPI\_DialogueNpc)

**Goal.** R11 finds the NPC's id, tree, life and lock where it expects them (problem 4).

**Build.**

1. getNpcId → the inherited npcId (problem 3).
2. getDialogueTree → dialogueTree.
3. isNpcAlive → core vitals current health > 0 and woundedState is not Dead (problem 11).
4. getTalkingPlayer → talkingPlayer on the host, nullptr on a client (R11: "A client gets nullptr").
5. tryTakeTalkLock(player): host only; false when held by a scene (problem 7) or when another live player holds it; otherwise set talkingPlayer and talkingPawn (the player's pawn), and return true.
6. releaseTalkLock(player): only when that player holds it; clears both. A holder whose PlayerState is gone counts as free (problem 26).
7. **Kept loaded** (problem 14): nothing to build; the test of section 8.4 checks that the NPC is not removed while talking.
8. **OnRep\_talkingPawn**: tells the voice component (Step 8) and the AnimInstance look target (Step 9). The host does the same in the setter, because a listen server gets no OnRep.

**Code.**

```cpp
// Private/NPCFramework/NPC_Base.cpp (selected)
bool ANPC_Base::tryTakeTalkLock_Implementation(APlayerState* player){
    if(!HasAuthority() || player == nullptr || isHeldByScene()){
        return false;   // a scripted start cannot take an NPC that a scene holds (problem 7)
    }
    if(talkingPlayer.IsValid() && talkingPlayer.Get() != player){
        return false;   // Busy (R11 3.2)
    }
    talkingPlayer = player;
    setTalkingPawn(player->GetPawn());   // replicated for barks and facing; raises the local update on the host too
    NPC_LOG(Log, this, "talk lock taken on %s by %s", *npcId.ToString(), *player->GetPlayerName());
    return true;
}

void ANPC_Base::releaseTalkLock_Implementation(APlayerState* player){
    if(talkingPlayer.Get() != player){
        return;
    }
    talkingPlayer.Reset();
    setTalkingPawn(nullptr);
    NPC_LOG(Log, this, "talk lock released on %s", *npcId.ToString());
}
```

**Done when.** Awaken.Dialogue.Start works on BP\_NPC\_Test and the Dialogue test group still passes; a guest sees the NPC stop barking while the host talks to it.

### Step 6 — The scene hand-off

**Goal.** A scene borrows the NPC, ends its conversation, and gives back the same duty when the last scene that uses it ends (3.6, R17 3.4).

**Build.**

1. **Listeners**, host only (problem 8): Cinematic.SceneStarted and Cinematic.SceneEnded with FS\_CinematicSceneMessage, registered in BeginPlay with the member signature void(FGameplayTag, const FS\_CinematicSceneMessage&) and unregistered in EndPlay (Step 3). Clients also raise a local SceneStarted; the NPC registers nothing there.
2. **SceneStarted**: when this NPC is in message.actors (R17 fills it from the Actor Tag that equals the scene tag): if a conversation is open, UDialogueComponent::endConversationOfNpc(this, E\_DialogueEndReason::SceneTookNPC) (problem 9); add FS\_SceneControlRecord {sceneTag, player}; call goal->suspendForScene() (B12 counts the requests and stores the duty only on the first). R17 itself makes a second scene that lists the same NPC wait (its isAnyActorInScene), so two records exist only for scenes that R17 allowed.
3. **SceneEnded**: find the record with the same sceneTag and player, never by the actor list (it may be empty on SceneEnded); remove it and call goal->resumeAfterScene() (B12 gives the stored duty back on the last one, R16 3.6).
4. **Session.PlayerLeft** of a recorded player: AAwakenGameMode calls UCinematicSubsystem::handlePlayerLeft with the live PlayerState, which closes the record (PlayerLeft) and raises SceneEnded on the host (CinematicSubsystem.cpp), so the NPC is released with nothing extra.
5. **While held**: Talk is refused with Busy (Steps 4, 5), barks stop (B12's AI.State.Suspended, Step 8).
6. B12's listener in UGoalComponent stays for AI characters that are not an ANPC\_Base (enemies can be scene-tagged at an enemy base, R17 3.3) and returns early for an ANPC\_Base, so the friendly hand-off is not done twice; it loses its TEMPORARY label (problem 30, Step 11).

**Code.**

```cpp
// Private/NPCFramework/NPC_Base.cpp (selected)
void ANPC_Base::onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(!HasAuthority() || !message.actors.Contains(this)){
        return;
    }
    UDialogueComponent::endConversationOfNpc(this, E_DialogueEndReason::SceneTookNPC);   // no-op when nobody talks
    FS_SceneControlRecord record;
    record.sceneTag = message.sceneTag;
    record.player = message.player;
    sceneControls.Add(record);
    getGoal()->suspendForScene();   // B12 counts; the first call stores the duty
    NPC_LOG(Log, this, "NPC %s taken by scene %s (%d held)", *npcId.ToString(), *message.sceneTag.ToString(), sceneControls.Num());
}

void ANPC_Base::onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(!HasAuthority()){
        return;
    }
    const int32 index = sceneControls.IndexOfByPredicate([&message](const FS_SceneControlRecord& record){
        return record.sceneTag == message.sceneTag && record.player.Get() == message.player;
    });
    if(index == INDEX_NONE){
        return;   // a scene that did not hold this NPC
    }
    sceneControls.RemoveAt(index);
    getGoal()->resumeAfterScene();   // the last one gives the same duty back (R16 3.6)
    NPC_LOG(Log, this, "NPC %s released by scene %s (%d held)", *npcId.ToString(), *message.sceneTag.ToString(), sceneControls.Num());
}
```

**Done when.** A scene tagged on the NPC ends its open conversation with SceneTookNPC, pauses its duty and refuses Talk with Busy; when the scene ends the NPC resumes the same duty. R17 keeps a second real scene that lists the same NPC pending (Busy), so the count above 1 is checked with two synthetic messages (two players, two scene tags) or Awaken.NPC.TakeScene twice: the NPC is given back only after the second release.

### Step 7 — Death and removal

**Goal.** A conversation never outlives its NPC, and R11 is told before the NPC goes (problem 10).

**Build.**

1. **onDeathConfirmed** (override of the PROPOSED B12 hook, called first by B12's death handling on the host): endConversationOfNpc(this, NPCDied); clear the lock and talkingPawn; drop the scene records without resuming (the NPC is dead; B12's goal is stopped anyway). Then Super.
2. **EndPlay** with Destroyed or RemovedFromWorld: the same conversation end (R11: "a despawn reuses NPCDied"). Order matters: end the conversation, unregister the two listeners and clear the bark timer **before** Super::EndPlay, because R11 listens to the NPC's OnEndPlay, which AActor::EndPlay broadcasts, and would otherwise log its F4 warning. LevelTransition, EndPlayInEditor and Quit only unregister: the load ends conversations itself.
3. The respawn of a friendly NPC is R14's; the death report to R14 is B12's (recordNpcDeath). R16 adds nothing.

**Done when.** Killing an NPC mid-conversation ends it with NPCDied and no R11 warning in the log; the talking player is released at once.

### Step 8 — Ambient barks

**Goal.** An idle NPC says a line now and then when a player is near, with a personal jittered cooldown and a shared gate, on each machine for itself (3.5, §5).

**Build.**

1. **UNPCBarkSubsystem** (UWorldSubsystem, every machine, problem 16): recentBarks (TArray\<FS\_BarkRecord>, pruned when older than the gate window and no longer playing). canBark(location, failReason): refuses with NPC.FailReason.AmbientVoiceGated when a bark started within gateRadiusCm less than gateSeconds ago (3.5: "deliberately not a queue"), and with NPC.FailReason.AreaLimitReached when maxBarksInArea barks are still playing (UAudioSubsystem::isSoundActive on their handles) within barkAreaRadiusCm, both read from UAudioSubsystem::getTuning() (S5-F37). recordBark(location, speaker, handle).
2. **UNPCAmbientVoiceComponent** (on ANPC\_Base, every machine, never replicated): one timer, never a tick (Doc02 §5). On BeginPlay it schedules the first attempt after a random delay in [barkCooldownMin, barkCooldownMax] (the jitter, so two NPCs do not fire together). requestAmbientVoice(voiceLineTag) is called only by the component itself (§4).
3. **An attempt**, in order, the first failure wins and only reschedules (barkRetrySeconds) — gating is an expected outcome (problem 21), logged at Verbose:
   1. Eligible (NotEligibleToSpeak): the profile has an ambientVoiceTag; the NPC is alive; its local player pawn exists and is within barkEligibilityRadius (inclusive, Doc02 19.9); no dialogue session with it is open (talkingPawn is null, problem 15); it is not in a scene (no AI.State.Suspended); it is not reacting to a threat (none of AI.State.Fleeing, Warning, Defending, Retreating, Hiding); it is not hidden (B12's isPhaseHidden).
   2. The shared gate and the area limit (UNPCBarkSubsystem::canBark).
   3. Audio: UAudioSubsystem::playVoice(ambientVoiceTag, owner, E\_VoicePriority::Ambient). A result with a valid failReason is NoValidVoiceLine. An invalid handle with an empty failReason (a machine with no audio output) is not an error and records nothing. Audio may also drop an ambient voice when the voice limit is reached (R09 3.7): that is not R16's concern.
   On success: recordBark, and schedule the next attempt after a new random cooldown.
4. **Never gated**: dialogue lines and combat reactions call Audio directly (3.5). R16's gate applies to ambient barks only.
5. **Local only**: each machine decides its own barks; two players may hear different barks, which has no gameplay effect (§5). Nothing is sent over the network.
6. **Stopping**: the component clears its timer in EndPlay and when its NPC dies (B12's wounded state Dead), so no timer outlives the NPC.

**Code.**

```cpp
// Private/NPCFramework/NPCAmbientVoiceComponent.cpp (selected)
void UNPCAmbientVoiceComponent::attemptBark(){
    const ANPC_Base* npc = Cast<ANPC_Base>(GetOwner());
    const UDA_NPCProfile* profile = npc != nullptr ? npc->getProfile() : nullptr;
    FGameplayTag failReason;
    if(profile == nullptr || !isEligible(*npc, *profile, failReason)){
        scheduleNext(UNPCSettings::get()->barkRetrySeconds);   // NotEligibleToSpeak is expected, not an error (R16 4)
        return;
    }
    UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(this);
    if(gate == nullptr || !gate->canBark(npc->GetActorLocation(), failReason)){
        NPC_LOG(Verbose, this, "bark of %s gated: %s", *GetNameSafe(npc), *failReason.ToString());
        scheduleNext(UNPCSettings::get()->barkRetrySeconds);
        return;
    }
    requestAmbientVoice(profile->ambientVoiceTag);
    scheduleNext(FMath::FRandRange(profile->barkCooldownMin, profile->barkCooldownMax));   // the personal jittered cooldown
}

void UNPCAmbientVoiceComponent::requestAmbientVoice(const FGameplayTag& voiceLineTag){
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    if(audio == nullptr){
        return;
    }
    const FS_AudioResult result = audio->playVoice(voiceLineTag, GetOwner(), E_VoicePriority::Ambient);
    if(result.failReason.IsValid()){
        NPC_LOG(Verbose, this, "bark of %s: NoValidVoiceLine (%s)", *GetNameSafe(GetOwner()), *result.failReason.ToString());
        return;
    }
    if(UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(this)){
        gate->recordBark(GetOwner()->GetActorLocation(), GetOwner(), result.handle);   // FS_AudioResult is {handle, failReason}
    }
}
```

**Done when.** Two NPCs side by side never bark within 2 seconds of each other; an NPC stops barking while a player talks to it, during a scene and while fleeing; walking out of the eligibility radius stops its barks; each client's barks are its own.

### Step 9 — Facing the talking player

**Goal.** The NPC looks at the player it talks to (A112), without stopping its duty (problem 19).

**Build.**

1. ANPC\_Base exposes getTalkingPawn() (replicated, Step 5).
2. PROPOSED edit to R07: a small R07 interface, IBPI\_LookTargetSource::getLookTarget(), in R07's 03Interfaces folder, so R07 does not depend on R16. UAwakenAnimInstance asks its owner through it and drives the head and upper-body aim offset toward the target, with a yaw limit (data in R07's tuning). ANPC\_Base implements it: the talking pawn when UNPCSettings::faceTalker is true, otherwise null. The body keeps following its path.
3. Nothing on the host decides from it: presentation only (R07 4.2).

**Done when.** On both machines the NPC's head turns to the talking player while it keeps walking its duty; it stops looking when the conversation ends.

### Step 10 — Identity, persistence and the other frameworks

**Goal.** Confirm the contracts that R16 does not implement itself (3.3, 3.7, 3.8).

**Build.**

1. **NPCId**: B12's npcId (problem 3), always kind 1 for a friendly NPC: R14 keeps the NPC's own id on a respawn (problem 29, a Conflict with R16 3.3). B12's editor check covers duplicates. R14's roster bake reads it, together with the NPC's Blueprint class (problem 28).
2. **Facts** (3.7): R16 saves nothing and registers no save participant (problem 24). Discovery is R06's unlock (granted through B15 or R11); alive and respawn are R14's; duty, orders, position, weapon list and health are B12's AI.NPCs record; seen nodes are R11's.
3. **Cosmetic instigator id**: covered by the B12 guide's B21 edit (problem 23).
4. **Streaming** (3.8): the NPC actor is only the loaded view; B12 writes its record when it streams out and restores it when it streams in.

**Done when.** A save and reload restores a friendly NPC's duty and health (B12) and its seen dialogue nodes (R11) with no R16 data in the save.

### Step 11 — Edits to existing code and removal of stand-ins

**Goal.** Nothing answers twice, and the stand-ins that waited for R16 are gone.

| File | Edit |
| --- | --- |
| Public/InteractionFrameworkExtension/02Tags/T\_InteractionFrameworkExtension.h and Private/.../T\_InteractionFrameworkExtension.cpp (B11) | Declare Interaction.Talk beside Interaction.WorldObject (problem 6) |
| Public/AINPCFramework/BaseAICharacter.h and Private/.../BaseAICharacter.cpp (B12) | virtual bool shouldExistInWorld() const, called at the start of initializeFromProfile (destroy when false); virtual void onDeathConfirmed(), called first by B12's death handling (problems 10, 13); the accessors of Step 1 item 1 it does not have yet |
| Private/AINPCFramework/GoalComponent.cpp (B12) | The Cinematic listener returns early when its owner is an ANPC\_Base and loses its TEMPORARY label (problem 30) |
| Public/AudioFramework/DA\_AudioTuning.h (R09) | barkAreaRadiusCm and maxBarksInArea (problem 16) |
| Public/CharacterAnimationFramework/03Interfaces/BPI\_LookTargetSource.h, AwakenAnimInstance.h and .cpp (R07) | The look-target interface and the head and upper-body aim offset (problem 19), once the designer confirms |
| Private/DialogueFramework/DevTools/DialogueDevCommands.cpp (R11) | Awaken.Dialogue.Start iterates actors that implement UBPI\_DialogueNpc instead of ADialogueTestNpc (problem 4) |
| Public/DialogueFramework/Testing/DialogueTestNpc.h and Private/DialogueFramework/Testing/DialogueTestNpc.cpp (R11) | After the command is switched, delete both files (problem 4) |
| Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp | Remove TODO\_R16 from row 10: its key is B12's AI.NPCs and R16 saves nothing (problem 24) |
| Public/CombatFramework/01Structs/S\_CombatFramework.h | Comment only: the NPC id is ABaseAICharacter::npcId (no longer "until Doc R16 names one") |
| Public/DialogueFramework/03Interfaces/BPI\_DialogueNpc.h (R11) | Replace "Implemented by ANPC\_Base (Doc R16, TODO\_R16) and by the test NPC of Step 13" with "Implemented by ANPC\_Base (Doc R16)" |
| R14 guide, Step 15 item 4 | The Peaceful start skips roster rows whose unit class has a default dialogueTree with whoCanTalk HostOnly (problem 13) |

**Done when.** grep finds no TODO\_R16 and no "PLACEHOLDER: R16" in Source/; the Dialogue, Interaction and Cinematic test groups pass.

## 5. Networking and saving, in one place

**Authority.** The Talk start, the lock and the scene hand-off run on the host (R11, R17). canInteract also runs on the client for the prompt, where the lock and the scene record are unknown; the host's answer is final.

**Replicated state (Doc02 19.1).** talkingPawn on ANPC\_Base, COND\_None (problem 15). Everything else R16 adds is host only (the lock, the scene records) or local only (barks). B12's replication covers the rest of the NPC. Carrier: none for R16's own state.

**Messages (Doc02 19.2).** R16 listens to Cinematic.SceneStarted and SceneEnded on the host only. It raises no message. Barks are local calls to Audio on each machine and need no cosmetic event (§5).

**Client requests (Doc02 19.6).** The Talk press is B18's request, validated on the host by B18 (range, line of sight) and R11 (the start checks). R16 adds the scene check (Busy).

**Save.** Nothing (3.7). Restore row 10 belongs to B12's AI.NPCs.

**Streaming (Doc02 18.1).** The NPC is a loaded view of B12's record (3.8). A talking NPC stays loaded because the talking player keeps its area loaded (problem 14).

## 6. Files to create

Under Source/TheAwaken/, in the layout of Doc02 20.3. "(exists)" means an empty placeholder to fill.

```
Public/NPCFramework/
    01Structs/S_NPCFramework.h
    02Tags/T_NPCFramework.h            (exists)
    NPC_Base.h                         (exists)
    NPCAmbientVoiceComponent.h         (exists)
    NPCBarkSubsystem.h  UNPCSettings.h  NPCLog.h
Private/NPCFramework/
    02Tags/T_NPCFramework.cpp          (exists)
    NPC_Base.cpp (exists)  NPCAmbientVoiceComponent.cpp (exists)
    NPCBarkSubsystem.cpp  UNPCSettings.cpp  NPCLog.cpp
    NPCCheatCommands.cpp  NPCDebugDraw.cpp
    Tests/NPCFrameworkTests.cpp
```

Shared files changed: Config/DefaultGame.ini (UNPCSettings), the edits of Step 11. Content: BP\_NPC\_Test (an ANPC\_Base child with a mesh, a friendly, non-Essential profile with an ambientVoiceTag, and a test tree as class defaults), BP\_NPC\_TestStory (a child with a HostOnly test tree), an Audio.Voice.\* pool for the test barks, and in TestMap\_AI one scene tagged on the NPC.

## 7. Hand-off: edits to other documents and decisions

### 7.1 Edits other documents need

| Document | Edit |
| --- | --- |
| R16 | §2: ANPC\_Base derives from B12's ABaseAICharacter; NPCId is its npcId. 3.3: a friendly NPC keeps its kind 1 id when R14 respawns it (problem 29). 3.4: the tree and the name are class defaults of one Blueprint per NPC (problem 28). §4: UNPCBarkSubsystem, UNPCSettings, talkingPawn, NPC.FailReason.AreaLimitReached. 3.5: the gate radius is data in UNPCSettings, the area limit in R09's tuning. §9: the file list of section 6 |
| B12 (and the B12 guide) | shouldExistInWorld and onDeathConfirmed hooks; the accessors of Step 1 item 1; the Cinematic listener in UGoalComponent stays for non-friendly AI, returns early for an ANPC\_Base and loses its TEMPORARY label |
| B11, B18 | B11 declares Interaction.Talk (closes question Q8) |
| R09 | barkAreaRadiusCm and maxBarksInArea in UDA\_AudioTuning (S5-F37: the numbers stay with R09) |
| R11 | BPI\_DialogueNpc's comment; Awaken.Dialogue.Start no longer needs ADialogueTestNpc, which is deleted; R11's choice effects call B12's requestOrder and requestWeaponPriority (problem 25) |
| R17 | None: the hand-off follows 3.4. Confirm that every closed record raises SceneEnded on the host (Step 6 item 4) |
| R07 | IBPI\_LookTargetSource and the head and upper-body aim offset (problem 19) |
| R14 (and the R14 guide) | The roster's unit class for a friendly NPC is its BP\_NPC\_\<Name> (problem 28); the Peaceful start skips story-only NPCs (problem 13) |
| B21 | None beyond the B12 guide's makeInstigatorId edit |
| Tag Registry | Remove NPC.Behavior.\*; add NPC.FailReason.AreaLimitReached and Interaction.Talk |
| B22 | 3.4: the commands of section 8; 3.5: R16's lines in the Navigation and Streaming views and the NPC view; 3.7: the tests |
| Combat (R03), GameFlow (B06) | Comment and TODO clean-ups of Step 11 |

### 7.2 Decisions still open

| Decision | Whose | Guide's default until decided |
| --- | --- | --- |
| Facing the player while talking: head and upper body only, or the whole body with the duty paused (problem 19) | Designer | Head and upper body; the duty continues |
| The size of "the area" for the bark gate (R16) and the per-area limit (R09) (problem 16) | Designer, R09 | 20 m; 2 barks within 20 m |
| Story-only NPCs on Peaceful are removed (problem 13) | Designer | Removed when quests are off |

### 7.3 Entries for the Index

Every PROPOSED (guide) item must be logged (Doc00 7.3): ANPC\_Base derived from ABaseAICharacter; NPCId as B12's npcId; Interaction.Talk; the scene check in canInteract and tryTakeTalkLock; the scene records matched by sceneTag and player; ending the conversation on SceneStarted; onDeathConfirmed and shouldExistInWorld; isNpcAlive's definition; talkingPawn; UNPCBarkSubsystem with gateRadiusCm and the R09 area limit; NPC.FailReason.AreaLimitReached; barkRetrySeconds; the threat states that stop barks (Fleeing, Warning, Defending, Retreating, Hiding); NPC.Prompt.Talk and displayNameKey; the look-target interface for R07; story-only removal on Peaceful; the tree and name as class defaults of one Blueprint per NPC; the client-side Busy prompt; the R09 area-limit fields; B12's listener kept for non-friendly AI.

## 8. Dev Tools and Testing

This closing section is required by Doc B22 3.10. The commands, the debug view and the tests are PROPOSED additions to Doc B22.

### 8.1 Commands

Named by Doc B22 3.2; each writes one line to LogAwakenNPC with the result or the refusal reason and never saves. They live in Private/NPCFramework/NPCCheatCommands.cpp, non-shipping, as FAutoConsoleCommandWithWorldAndArgs in a file-named namespace. An NPC argument is its npcId or "nearest".

| Command | What it does | Runs |
| --- | --- | --- |
| Awaken.NPC.State npc | Prints npcId, tree, alive, talking player (host) or talking pawn (client), scene records, the bark timer and the last bark result | Local, read |
| Awaken.NPC.Bark npc | Runs one bark attempt now, through every check, and prints the first refusal | Local |
| Awaken.NPC.BarkStorm radius | Makes every NPC within the radius attempt a bark in the same frame, to see the gate and the area limit work (the situation most likely to break barks: many survivors in one base, the R16 3.5 ambiguity) | Local |
| Awaken.NPC.TakeScene npc sceneTag player=\<i> | Runs the SceneStarted handler for that NPC as if a scene for that player listed it (records match on scene tag and player) | Host |
| Awaken.NPC.ReleaseScene npc sceneTag player=\<i> | Runs the SceneEnded handler for that scene and player | Host |
| Awaken.NPC.Kill npc | Kills the NPC through Combat with a dev damage type, so the death path and the conversation end run. Refuses an Essential NPC (it cannot die, B12) | Host |
| Awaken.NPC.Validate | Lists placed ANPC\_Base actors whose class has no tree or no displayNameKey (problem 28) | Editor or any |

### 8.2 Debug view

Awaken.Debug.NPC (TAutoConsoleVariable\<int32>, local, non-shipping, drawn in NPCDebugDraw.cpp): above each NPC its displayNameKey, the lock state (host) or talking pawn, the scene record count, the time until its next bark attempt and its last bark result; the gate and limit radii around the last barks. R16 also adds the talk lock and the bark gate to the shared Streaming view, and marks a scene-held NPC's paused path in the shared Navigation view (B22 3.5).

### 8.3 Log category and Log-level lines

LogAwakenNPC, written with NPC\_LOG. Log level: talk lock taken and released; conversation ended by R16 (SceneTookNPC, NPCDied) with the reason; scene taken and released with the count; a story-only NPC removed on Peaceful; every Talk refusal R16 adds (Busy for a scene). Verbose: every bark attempt and its result (gated, ineligible, no line), because gating is expected (§4).

### 8.4 Automated tests

| # | Tier | Test | Sets up | Checks |
| --- | --- | --- | --- | --- |
| 1 | 1 | Bark gate and area limit | UNPCBarkSubsystem in a bare world with records at chosen times and places | A bark 1.9 s after a near one is gated, at 2.0 s it is allowed (inclusive); a far one is never gated; the limit refuses the third bark in the radius while two play |
| 2 | 2 | Talk and the lock | BP\_NPC\_Test with a tree; two player controllers on the host | The first Talk starts the conversation; the second is refused with Busy; releasing frees it; a HostOnly tree refuses a guest; no tree, no prompt |
| 3 | 2 | Scene hand-off | The NPC in a real scene's actor list while a conversation is open; a second real scene for another player that lists it; then two synthetic messages (two players, two scene tags) | The conversation ends with SceneTookNPC; Talk is refused with Busy; R17 keeps the second real scene pending (Busy); with the synthetic pair the duty resumes, the same one, only after the second release; a SceneEnded with an empty actor list still releases it |
| 4 | 2 | Death mid-conversation | Kill a non-Essential NPC while a player talks | The conversation ends with NPCDied; no R11 F4 warning; the player is free; the bark timer is cleared |
| 5 | 2 | Barks stop when they should | The NPC talking, in a scene, fleeing, hidden, out of radius | No bark attempt passes in any of those states |
| 6 | 2 | Story-only on Peaceful | A HostOnly-tree NPC placed in a Peaceful world | It does not exist after initialization; a helper NPC beside it does |
| 7 | 3 | Two players | A listen server and one client | The client sees the host's conversation stop the NPC's barks on the client; the client sees no Talk prompt while the host talks, and a press is refused with Busy by the host; both see the NPC look at the host; the client hears its own barks |
| 8 | 2 | Spawned copy keeps its data | Awaken.AI.Spawn (or R14's respawn) of BP\_NPC\_Test's class | The spawned NPC has the same tree and name key and can be talked to |

### 8.5 Two-player check

On a listen server with one client:

1. Both stand near an NPC: each hears barks (not necessarily the same ones), never two within 2 seconds near each other.
2. The host talks to the NPC. The client sees the NPC turn its head to the host and its barks stop; the client gets no Talk prompt, and pressing E anyway shows the Busy reason line.
3. A scene that lists the NPC starts for the client while the host talks: the host's conversation ends, the NPC is held, and both see it resume its duty when the scene ends.
4. An enemy kills the NPC while the client talks to it: the client's conversation ends at once and the client can move.

### 8.6 Done when

The commands run, the eight tests pass, the two-player check has been done on a listen server plus one client, Awaken.Dialogue.Start works on BP\_NPC\_Test, ADialogueTestNpc is deleted, and the Dialogue test group still passes.
