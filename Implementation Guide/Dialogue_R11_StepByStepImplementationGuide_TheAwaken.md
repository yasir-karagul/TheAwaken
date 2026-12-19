# Dialogue Framework (Doc R11) — UE 5.8 Step-by-Step Implementation Guide v2

| | |
|---|---|
| **Framework** | Doc R11 — Dialogue (branching conversation between one player and a friendly NPC) |
| **Written against** | `Framework_v13.rar` (R11 with Index A87–A109 amendments, Doc02 section 20, Tag Registry) and `TheAwaken.zip` (the C++ module you uploaded on 2026-11-22). v2 applies an outside review that read the guide against `Framework_v14`. I compared v14 with v13 file by file: all 43 documents are byte-identical, so nothing in this guide is stale (Q15 closed). |
| **Engine** | Unreal Engine 5.8, C++ module `TheAwaken` |
| **Status** | **NOT COMPILED.** Every block below was written by reading your module's headers, not by building it. Lines marked `VERIFY` name an engine API from memory; check them against 5.8 on the first compile. |
| **Style** | Doc02 section 20: camelCase, no `b` prefix, `if(` and `){` on one line, `}` alone on its line, `}else{` joined, braces always, 4-space indent. Names Unreal forces (`BeginPlay`, `_Implementation`, `Execute_…`) are used as defined (Doc02 20.5). |

Markers used: **GUIDE CHOICE (PROPOSED)** = I had to decide something the spec leaves open; the designer must approve it (all are collected in section 0.4). **STAND-IN** = a temporary replacement for a framework that is not built yet. **TODO_Xnn** = work that waits for framework Xnn.

## What changed in v2

v2 applies an outside review of v1. I re-checked every point against your module's source before changing anything.

| # | Change | Where |
|---|---|---|
| F1 | **The UI handler no longer strands a player.** `openScreen` returns `false` with no refusal tag for a missing registry row, a missing widget class or a failed push, and `pickInputMode` returns Dialogue whenever the flag is set. The handler now opens the screen first, sets the flag only on success, and otherwise logs an Error and asks the host to close. (v1 wrongly said `showRefusal` covered this.) | Step 12.2, tests T24 |
| F2 | **A local close of the screen now reaches the host.** `UScreenBaseWidget::requestClose()` is public and closes only locally; `closeAction` is bound to it. `NativeOnDeactivated` now asks the host to close, **but only when the screen is really closed** (`isScreenOpen` is false). A Common UI stack also deactivates a screen that is merely covered by another one; that must not end the conversation. | Step 12.3, tests T25, T26 |
| F3 | **The validator uses Progression's own grant rule.** `isGrantableTag` becomes a public static (three-line edit in `ProgressionComponent`), and the pure validator takes it as a callback. A root, a `Progression.FailReason.*` tag or a typo now fails validation instead of silently never granting. The tag picker is narrowed to the five subtrees. | Steps 3, 8.0, 8, 15.1 |
| F4 | **A conversation ends when its NPC leaves the world.** The component binds `OnEndPlay` of the NPC (end cause `NPCDied`, or `SessionEnded` for a level change) and has a backstop in `advanceDialogue` and `selectResponse`. | Step 11, tests T23 |
| F5 | **The seen set records only nodes that grant** (R11 3.8: "for grants only"). v1 recorded every reached node. T10 expects 1, not 3. | G3, Step 11, Q2 |
| F6 | **The prompt check no longer loads the tree on a guest.** A guest uses the tree only if it is already loaded; the host decides HostOnly. | Step 11, G12, Q14 |
| F7 | Smaller: `canStartDialogue` takes `const AActor*` (no `const_cast` in the test NPC); an invalid client-sent move logs at Verbose; the settings keep `idleSeconds` below `maxConversationSeconds`; T21 wording fixed (a missing target is an **error**); the circular `AddWarning` VERIFY note is gone; Q13 is closed (`restoreWorldParticipant` returns OK for a missing record, checked in `SaveSubsystem.cpp`). | various |

> **AMENDED Dec 18, 2026 to match the code (the code is the source of truth).** What changed in this guide, and nothing else:
> 1. **The seen set is saved and restored (SIM-SAVE-004).** `UDialogueSaveParticipant` (key `DialogueSeen`, on the GameState) saves the granting nodes reached, per NPC (the set is for grants only), and Game Flow restores it in row `12b` (Doc B06). Before, it was saved and never restored.
> 2. **The test actor of Step 13.1 (`ADialogueTestNpc`) is not in the code.** The automated tests are in `DialogueFrameworkTests.cpp` (`Awaken.Dialogue.StartChecks`, `.Limits`, `.Steps`, `.Validator`, `.EndReasonTags`, `.SeenSet`); the real NPC base is `NPC_Base` (Doc R16). Treat 13.1 as an optional fixture to place in a test level by hand.
> 3. **The stand-in NPC is deleted and the Talk tag exists.** `Awaken.Dialogue.Start` iterates every `ANPC_Base` (the R11 stand-in is gone), and `Interaction.Talk` is built (Q8 closed). The Step 13.2 command table and the test NPC code of Step 13.1 describe the old stand-in.
> 4. **UE 5.8 has no `AddReplicatedLooseGameplayTag`.** `startDialogue` and `endConversation` use `AddLooseGameplayTag` with `AddMinimalReplicationGameplayTag` (and the two `Remove` twins). Step 11's code and the note below it are updated.
> 5. **Not changed:** the tree data, the rules, the screen widget, the messages.

---

---

## 0. Read this first

### 0.1 What already exists in your module

| Item | State today | What this guide does with it |
|---|---|---|
| `T_Dialogue_State_Active` (`02Tags/T_DialogueFramework.h/.cpp`) | Declared and defined. Read by Combat, Stats, Ability (Dodge, Sprint, Block, Reload), Cinematic and `AAwakenPlayerState`. | Kept exactly as is. Step 4 adds the other tags next to it. |
| `UDialogueComponent` | A **TEMPORARY** empty component, already created as `dialogue` on `AAwakenPlayerController`. | Step 11 replaces its body. The controller does not change. |
| `E_DialogueFramework.h`, `S_DialogueFramework.h`, `DA_DialogueTree.h` | Empty files (0 bytes). | Steps 2, 3, 6 fill them. |
| Interaction Core (B18) | `IBPI_Interactable`, the six server checks, and the tags `T_Interaction_FailReason_HostOnly / Busy / EnemyAware / Cooldown / HandsFull / NotAllowedInState` are **already declared and defined**. | Reused. This guide declares **no** new refusal tag. |
| Progression (R06) | `UProgressionComponent::grantUnlock`, `findProgression`, `isGrantableTag` (private, non-static today), `T_Progression_FailReason_AlreadyUnlocked`, `T_Progression_Story`. | Called on a tagged node (Step 11). `isGrantableTag` becomes a public static (Step 8.0). |
| Localization (R10) | `ULocalizationService::getText`, `FLocalizationKeyValidator::findOutcome` (editor). | Used by the tree validator (Step 8). |
| UI (B17) | `ULocalUIManager::setDialogueActive`, `T_UI_Screen_Dialogue`, `E_UIInputMode::Dialogue`, `UScreenBaseWidget`. The manager has a comment "STILL OWNER WIRING: Dialogue.*". | Step 12 adds the two listeners that comment asks for. |
| Save (R13) + Game Flow (B06) | `USaveParticipantComponent`, World scope; `GameFlowRestoreOrder.cpp` row 12 says "seen dialogue (R11)" with `TODO_R11`. | Step 10 adds the participant and the restore row. |
| Cinematic (R17) | `UCinematicSubsystem::isPlayerInScene`. `AAwakenGameMode::Logout` is the stand-in for `Session.PlayerLeft`. | Used in the start checks; Logout gets one call (Step 12). |
| Class Table (B19) | `AAwakenGameState` already holds Progression and the save participants. | Step 10 adds one participant component. |
| Cosmetic Events (B21) | `T_Cosmetic_Event_Interaction_NPCVoice` and `raiseCosmeticEvent` exist. | See open question Q6 (the event has no field for the voice tag). |

**Not built (empty files):** NPC base actor (R16), AI (B12), Audio (R09), Session (B20). See 0.3.

### 0.2 What this guide builds

```
Public/DialogueFramework/
    00Enums/E_DialogueFramework.h              (fill)
    01Structs/S_DialogueFramework.h            (fill)
    02Tags/T_DialogueFramework.h               (extend; keep Active)
    03Interfaces/BPI_DialogueNpc.h             (new)
    DA_DialogueTree.h                          (fill)
    DialogueSettings.h                         (new)
    DialogueRules.h                            (new, pure rules)
    DialogueTreeValidator.h                    (new, pure validator)
    DialogueSeams.h                            (new, stand-ins)
    DialogueSaveParticipant.h                  (new)
    DialogueComponent.h                        (replace the temporary one)
    DialogueScreenWidget.h                     (new)
    Testing/DialogueTestNpc.h                  (new, TEMPORARY)
Private/DialogueFramework/
    02Tags/T_DialogueFramework.cpp             (extend)
    DA_DialogueTree.cpp, DialogueSettings.cpp, DialogueRules.cpp,
    DialogueTreeValidator.cpp, DialogueSeams.cpp, DialogueSaveParticipant.cpp,
    DialogueComponent.cpp, DialogueScreenWidget.cpp
    Testing/DialogueTestNpc.cpp
    DevTools/DialogueDevCommands.cpp
    Tests/DialogueFrameworkTests.cpp
```

Small edits outside the folder: `ProgressionComponent.h/.cpp` (3 lines, Step 8.0), `AwakenGameState.h/.cpp`, `GameFlowRestoreOrder.cpp`, `AwakenGameMode.cpp`, `LocalUIManager.h/.cpp` (Steps 10 and 12).

`DialogueSettings`, `DialogueRules`, `DialogueTreeValidator`, `DialogueSeams`, `DialogueSaveParticipant`, `DialogueScreenWidget` and the test files are **not in R11 section 9 "Files To Create"**. Section 9 must be amended (see TODO_README).

### 0.3 What cannot be finished yet, and the stand-in used

| Waiting for | What R11 needs from it | Stand-in in this guide | Hand-off (Step 16) |
|---|---|---|---|
| **R16 NPC base actor** | The lock field, `NPCId`, the tree reference, the Talk interaction, "stay loaded while locked" | Interface `IBPI_DialogueNpc` (Step 9) plus a throw-away `ADialogueTestNpc` (Step 13) | R16 implements the interface and calls the Talk snippet |
| **B12 AI** | `IsPlayerHunted(Player)` for the `EnemyAware` check | `FDialogueSeams::isPlayerHunted` returns `false` (test switch in non-shipping) | B12 replaces the body |
| **R09 Audio** | Voice line pools, `Audio.Voice.Ended` result | Voice tag is stored and checked only if R09 supplies the check; nothing plays | R09 listens to `Dialogue.NodeReached` |
| **B21 + R09** | The 3D `NPCVoice` event for nearby players | `FDialogueSeams::raiseNpcVoiceEvent` only logs | Needs question Q6 answered first |
| **B20 Session** | `Session.PlayerLeft` | `AAwakenGameMode::Logout` calls `closeDialogue(PlayerLeft)` (same stand-in Cinematic and Interaction use) | Replace with the listener |
| **R17 scene NPC control** | `SceneTookNPC` end cause | `UDialogueComponent::endConversationOfNpc(npc, reason)` exists and is tested | R17 calls it |
| **B15 scripted start** | A volume starts a dialogue | `startDialogue(npc)` is the one entry; same checks as Talk | B15 calls it and retries on refusal |

### 0.4 Decisions this guide makes (designer review needed)

| # | GUIDE CHOICE (PROPOSED) | Why |
|---|---|---|
| G1 | **One start function.** `startDialogue(npc)` serves both the Talk press and a volume start. Range and line of sight are never checked here (Interaction Core did it for Talk; a scripted start skips them by spec). | R11 3.3 says the two paths differ only in those three checks. |
| G2 | **The NPC is reached through an interface** `IBPI_DialogueNpc`, not through `ANPC_Base`. The lock field still lives on the NPC actor, as R11 4 says. | R16 is empty; Doc00 section 7 forbids a hard dependency we cannot compile. |
| G3 | **Seen nodes** live in a new `UDialogueSaveParticipant` on the GameState (World scope, save key `DialogueSeen`, restore row `12b`). **Only nodes that carry an unlock tag are recorded**, because R11 3.8 says the set exists so a granting node does not grant twice and is "for grants only". A node whose grant was **refused** (not "already unlocked") is **not** recorded, so a later visit can grant. | R11 3.7 "a refused grant does nothing", 3.8. Needs one line in B19's GameState table and a wording fix in R11 3.8's first bullet ("reached nodes"). |
| G4 | Idle and maximum time use **world time** (frozen by the single-player pause, as Q-06 wants). The cooldown uses **real time** and keeps running during pause. | Q-06 says pause freezes idle and leaves cooldowns to Doc02 19.4 (real time). |
| G5 | Tuning values are in `UDialogueSettings` (Project Settings → Game → Awaken Dialogue), like `UCarrySettings`. Defaults are **test values**: idle 120 s, maximum 600 s (R11's recommended start), cooldown 5 s, 200 nodes per tree. | R11 says these are data and names no value except the 10 minutes. |
| G6 | Text key convention for responses: `Dialogue.<TreeId>.<NodeId>.<ResponseId>`. R10 only fixes the node key `Dialogue.<TreeId>.<NodeId>`. | A response needs a key too. |
| G7 | A node with no text key is allowed only if it is an **end node** (no voice, no responses, no next node). An end node may still carry an unlock tag (it grants, then the conversation ends). | R11 3.4 and 3.10 (Q-02). |
| G8 | Validator warning for "an empty node that is not the intended end": the only empty node it warns about is the **entry node** (the conversation would end the moment it starts). Unreachable nodes get their own warning. | There is no "intended end" field; an empty node that another node points to is how an end is written. |
| G9 | Messages: the host raises `Dialogue.NodeReached` / `Dialogue.Completed` itself **only when the talker is a remote guest**; when the talker is on the host machine the client call raises it. Each machine therefore hears one message per event. | Doc02 19.2: a message is local to the machine that sends it. |
| G10 | New enum `E_DialogueSpeaker` (Npc, Player) for the node. R11 4 lists only two enums. | The node field needs a type. |
| G11 | A refused advance or choice reuses `Interaction.FailReason.NotAllowedInState`. No new tag. | R11 section 5 lists no other tag. |
| G12 | The **host** loads the tree with `LoadSynchronous()` at the start, and R16 keeps a strong reference in its `BeginPlay`. A **guest** never loads it for a prompt check: it uses the tree only if it is already loaded, and the host decides HostOnly (question Q14). | Trees are small text data; a guest holds no reference, so loading on every prompt would reload it again and again. |

### 0.5 Order of work

Do the steps in order and compile after steps 4, 7, 9, 11 and 12. Steps 1–10 do not change behaviour of the game; the conversation only becomes reachable at Step 13.

---

## Step 1 — Build.cs: nothing to add

`TheAwaken.Build.cs` already lists `GameplayAbilities`, `GameplayTags`, `DeveloperSettings`, `GameplayMessageRuntime`, `UMG`, `CommonUI`, `CommonInput`, `NetCore`. The Dialogue framework needs no other module. **Do not edit Build.cs.** (`UnrealEd` is already added for editor builds; the tests use `Tests/AutomationCommon.h` the same way the Cinematic tests do.)

---

## Step 2 — Enums

Replace the empty file `Public/DialogueFramework/00Enums/E_DialogueFramework.h`:

```cpp
// Public/DialogueFramework/00Enums/E_DialogueFramework.h
// Doc R11 section 4. Small and closed (Doc02 3). Content grows through data and tags, never through new values here.
#pragma once

#include "CoreMinimal.h"
#include "E_DialogueFramework.generated.h"

// Who may start a conversation with a tree (R11 3.1). Anyone is the default (item 105).
UENUM(BlueprintType)
enum class E_DialogueWho : uint8{
    Anyone UMETA(DisplayName = "Anyone"),
    HostOnly UMETA(DisplayName = "Host Only")
};

// Who speaks a node (R11 3.4). GUIDE CHOICE G10: R11 4 lists two enums, the node needs this third one.
UENUM(BlueprintType)
enum class E_DialogueSpeaker : uint8{
    Npc UMETA(DisplayName = "NPC"),
    Player UMETA(DisplayName = "Player")
};

// Every way a conversation ends (R11 3.6). Each value has a tag Dialogue.EndReason.<Name> (Step 4).
UENUM(BlueprintType)
enum class E_DialogueEndReason : uint8{
    Completed,
    ClosedByPlayer,
    Idle,
    PlayerLeft,
    NPCDied,
    FailedStep,
    SessionEnded,
    TimedOut,
    SceneTookNPC
};

// What one step of a tree does. Not reflected: only the rules and the component use it.
enum class E_DialogueStepKind : uint8{
    ShowNode,   // move to the node named in outNext
    End,        // the conversation is over (Completed)
    Invalid     // not a valid move from this node: the host refuses it
};
```

---

## Step 3 — Structs

Replace the empty `Public/DialogueFramework/01Structs/S_DialogueFramework.h`. None of these are replicated except as RPC parameters, and only `FS_DialogueSeenSaveRecord` is saved.

```cpp
// Public/DialogueFramework/01Structs/S_DialogueFramework.h
// Doc R11 3.4, 4, 5, 3.8. Text is stored as localization keys, never sentences (Doc R10 3.3).
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Misc/Guid.h"
#include "GameFramework/PlayerState.h"
#include "DialogueFramework/00Enums/E_DialogueFramework.h"
#include "S_DialogueFramework.generated.h"

// One response the player can pick (R11 3.4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueResponse{
    GENERATED_BODY()

    // Unique inside its node. A stable name, never changed once content exists.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName responseId;

    // Localization key. GUIDE CHOICE G6: Dialogue.<TreeId>.<NodeId>.<ResponseId>
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName textKey;

    // The node this response leads to. None means this response ends the conversation (Completed).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName targetNodeId;
};

// One node of a tree (R11 3.4).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueNode{
    GENERATED_BODY()

    // Unique inside its tree. A stable name, never changed once content exists.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName nodeId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    E_DialogueSpeaker speaker = E_DialogueSpeaker::Npc;

    // Localization key: Dialogue.<TreeId>.<NodeId> (Doc R10 3.3). Empty only on an end node (G7).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName textKey;

    // Optional. Names a pool of exactly one line (Doc R09). Dormant until voice ships (item 77).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue", meta = (Categories = "Audio.Voice"))
    FGameplayTag voiceLineTag;

    // Zero or more. With responses, nextNodeId is ignored.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TArray<FS_DialogueResponse> responses;

    // Used only when there are no responses: the node after one press. None plus a line means the press ends the conversation.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName nextNodeId;

    // Optional. Granted once, on the host, when the node is reached, before it is shown (R11 3.7).
    // The picker offers only the five subtrees Progression can grant from. A root itself can still be picked: the validator (Step 8) catches it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue",
        meta = (Categories = "Progression.Blueprint,Progression.Recipe,Progression.Ability,Progression.Discovery,Progression.Story"))
    FGameplayTag onReachedUnlockTag;
};

// What the screen needs for one response.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueResponseView{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName responseId;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName textKey;
};

// The snapshot the host sends to the talking player's machine only (R11 3.3 step 3, section 4 GetPresentation).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialoguePresentation{
    GENERATED_BODY()

    // False means no conversation is open on this machine.
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    bool isOpen = false;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGuid npcId;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName treeId;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName nodeId;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    E_DialogueSpeaker speaker = E_DialogueSpeaker::Npc;

    // The screen resolves this through ULocalizationService on its own machine. Text never travels (R11 3.9).
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName textKey;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGameplayTag voiceLineTag;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    TArray<FS_DialogueResponseView> responses;

    // True when one press ends the conversation (a last line, R11 3.4).
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    bool hasLastPress = false;
};

// Explained rejection (Doc02 6): never a bare false.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    bool success = false;

    // Empty on success. An Interaction.FailReason.* tag otherwise.
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGameplayTag failReason;
};

// ---- Message payloads (R11 section 5). A Gameplay Message is local to the machine that sends it (Doc02 19.2). ----

// Dialogue.NodeReached. Server, then local to the talking player.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueNodeReachedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<APlayerState> player;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGuid npcId;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FName nodeId;
};

// Dialogue.Completed. Server, then local to the talking player.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DialogueCompletedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    TObjectPtr<APlayerState> player;

    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGuid npcId;

    // One of the Dialogue.EndReason.* tags.
    UPROPERTY(BlueprintReadOnly, Category = "Dialogue")
    FGameplayTag endReason;
};

// ---- Save (R11 3.8). One NPC and the granting nodes reached with it (G3). ----
USTRUCT()
struct THEAWAKEN_API FS_DialogueSeenEntry{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    FGuid npcId;

    // Node names, not indexes: a renamed node is skipped on load and named in the log (like Progression tags).
    UPROPERTY(SaveGame)
    TArray<FName> nodeIds;
};

USTRUCT()
struct THEAWAKEN_API FS_DialogueSeenSaveRecord{
    GENERATED_BODY()

    UPROPERTY(SaveGame)
    TArray<FS_DialogueSeenEntry> entries;
};
```

---

## Step 4 — Tags

R11 section 5 plus 3.6. Open `Public/DialogueFramework/02Tags/T_DialogueFramework.h` and replace its body (the `Active` line stays). The project has **no** `DefaultGameplayTags.ini`: tags are native (Interaction guide, Step 2).

```cpp
// Public/DialogueFramework/02Tags/T_DialogueFramework.h
// Doc R11 section 5. Tag strings stay Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2).
// The four refusal reasons of a Talk (HostOnly, Busy, EnemyAware, Cooldown) are declared in T_InteractionCoreFramework.h. Do not redeclare them.
#pragma once

#include "NativeGameplayTags.h"

// State. Set on the player while a conversation is open. Combat, Stats, Ability, Cinematic and the Class Table read it already.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_State_Active);

// Messages
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_NodeReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_Completed);

// End causes (R11 3.6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_Completed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_ClosedByPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_PlayerLeft);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_NPCDied);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_FailedStep);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_SessionEnded);
// PROPOSED names (Index A108, S6-F07 and S6-F09)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_TimedOut);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_SceneTookNPC);
```

```cpp
// Private/DialogueFramework/02Tags/T_DialogueFramework.cpp
#include "DialogueFramework/02Tags/T_DialogueFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_State_Active,             "Dialogue.State.Active",             "Set on a player while a conversation is open: gates movement, damage and Talk");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_NodeReached,              "Dialogue.NodeReached",              "Message: a node was reached and shown (player, NPC id, node id)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_Completed,                "Dialogue.Completed",                "Message: a conversation ended (player, NPC id, end reason)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_Completed,      "Dialogue.EndReason.Completed",      "The last line was read or an end response was chosen");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_ClosedByPlayer, "Dialogue.EndReason.ClosedByPlayer", "The player used Back");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_Idle,           "Dialogue.EndReason.Idle",           "The idle time ran out");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_PlayerLeft,     "Dialogue.EndReason.PlayerLeft",     "The player left, was removed or lost the connection");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_NPCDied,        "Dialogue.EndReason.NPCDied",        "The NPC was killed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_FailedStep,     "Dialogue.EndReason.FailedStep",     "The host could not reach the next node (a content mistake)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_SessionEnded,   "Dialogue.EndReason.SessionEnded",   "The host ended the server, Start Again, a host change, a load or a travel");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_TimedOut,       "Dialogue.EndReason.TimedOut",       "The conversation reached MaxConversationTime (PROPOSED name)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_SceneTookNPC,   "Dialogue.EndReason.SceneTookNPC",   "A scene listing this NPC took control (PROPOSED name)");
```

**Compile now.** Then update the Tag Registry (Dialogue section): add `Dialogue.EndReason.*` (nine tags, two PROPOSED) to what is already listed (`Completed`, `NodeReached`, `State.Active`). Note the registry line says seven end reasons; 3.6 has nine.

---

## Step 5 — Settings

Every number is data (Doc00 2.7). New files:

```cpp
// Public/DialogueFramework/DialogueSettings.h
// Project Settings -> Game -> Awaken Dialogue. Same pattern as UCarrySettings. GUIDE CHOICE G5: all values are TEST VALUES, not design values.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DialogueSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Dialogue"))
class THEAWAKEN_API UDialogueSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UDialogueSettings();

    static const UDialogueSettings* get(){
        return GetDefault<UDialogueSettings>();
    }

    // R11 3.5: no choice and no advance press within this time ends the conversation (Idle). The single-player pause freezes it.
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", Units = "s"))
    float idleSeconds = 120.0f;

    // R11 3.5: MaxConversationTime, recommended start 10 minutes. Ends the conversation (TimedOut), so a hub cannot give endless protection.
    // Must stay above idleSeconds, or Idle can never fire (PostEditChangeProperty below keeps it so in the editor).
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "1.0", Units = "s"))
    float maxConversationSeconds = 600.0f;

    // R11 3.3a: a Talk is refused for this long after the last conversation ended, for every end cause (Q-01). Real time.
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.0", Units = "s"))
    float cooldownSeconds = 5.0f;

    // R11 8: the number of nodes a tree may have is data. The validator fails a tree above it.
    UPROPERTY(Config, EditAnywhere, Category = "Validator", meta = (ClampMin = "1"))
    int32 maxNodesPerTree = 200;

#if WITH_EDITOR
    // Keeps idleSeconds below maxConversationSeconds when either is edited, so Idle can always fire.
    virtual void PostEditChangeProperty(FPropertyChangedEvent& propertyChangedEvent) override;
#endif
};
```

```cpp
// Private/DialogueFramework/DialogueSettings.cpp
#include "DialogueFramework/DialogueSettings.h"

UDialogueSettings::UDialogueSettings(){
    CategoryName = TEXT("Game");
}

#if WITH_EDITOR
void UDialogueSettings::PostEditChangeProperty(FPropertyChangedEvent& propertyChangedEvent){
    Super::PostEditChangeProperty(propertyChangedEvent);
    if(idleSeconds >= maxConversationSeconds){
        idleSeconds = FMath::Max(1.0f, maxConversationSeconds * 0.5f);
        UE_LOG(LogTemp, Warning, TEXT("Awaken Dialogue: idleSeconds must stay below maxConversationSeconds; idleSeconds set to %.0f"), idleSeconds);
    }
}
#endif
```

---

## Step 6 — The tree asset `DA_DialogueTree`

A Primary Data Asset (Doc02 19.8). The primary asset name is `treeId`, so the file name does not matter. Runtime state is never stored here (Doc02 12).

```cpp
// Public/DialogueFramework/DA_DialogueTree.h
// One conversation tree per NPC or topic (R11 section 4). Static content: the running session lives on the host (UDialogueComponent).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Misc/DataValidation.h"
#include "DialogueFramework/00Enums/E_DialogueFramework.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DA_DialogueTree.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_DialogueTree : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // The stable id. Text keys are Dialogue.<treeId>.<nodeId> (Doc R10 3.3). Never renamed after release (Doc02 19.8 rule 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName treeId;

    // R11 3.1. Anyone is the default (item 105). HostOnly for a story-only NPC.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    E_DialogueWho whoCanTalk = E_DialogueWho::Anyone;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    FName entryNodeId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue")
    TArray<FS_DialogueNode> nodes;

    // Query. nullptr when no node has this id. A linear search: a tree has tens of nodes (maxNodesPerTree).
    const FS_DialogueNode* findNode(FName nodeId) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
    static FPrimaryAssetId makeAssetId(FName treeId);

#if WITH_EDITOR
    // R11 3.10: the validator runs here, so the editor and the build (cook, Data Validation) both stop on an error.
    virtual EDataValidationResult IsDataValid(FDataValidationContext& context) const override;
#endif
};
```

The `.cpp` is written in Step 8 (it needs the validator). Create it now with only the first three functions so the file compiles; Step 8 adds `IsDataValid`:

```cpp
// Private/DialogueFramework/DA_DialogueTree.cpp
#include "DialogueFramework/DA_DialogueTree.h"

const FS_DialogueNode* UDA_DialogueTree::findNode(FName nodeId) const{
    if(nodeId.IsNone()){
        return nullptr;
    }
    for(const FS_DialogueNode& node : nodes){
        if(node.nodeId == nodeId){
            return &node;
        }
    }
    return nullptr;
}

FPrimaryAssetId UDA_DialogueTree::makeAssetId(FName treeId){
    return treeId.IsNone() ? FPrimaryAssetId() : FPrimaryAssetId(FPrimaryAssetType("DialogueTree"), treeId);
}

FPrimaryAssetId UDA_DialogueTree::GetPrimaryAssetId() const{
    return makeAssetId(treeId);
}
```

Editor step for later (Step 14): register the primary asset type `DialogueTree` in Project Settings → Asset Manager so the data check scans it.

---

## Step 7 — The pure rules (`FDialogueRules`)

Same idea as `FInteractionRules`: the logic that needs no world and no actors sits in one struct. The component calls it at runtime and the automation tests (Step 15) call the very same functions.

```cpp
// Public/DialogueFramework/DialogueRules.h
// The pure rules of Doc R11: the start checks (3.3a), the step resolution (3.4) and the presentation snapshot.
// No world, no actors. UDialogueComponent calls these and Tests/DialogueFrameworkTests.cpp calls the same functions.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Templates/Function.h"
#include "DialogueFramework/00Enums/E_DialogueFramework.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"

// The start checks of R11 3.3a as callable steps. The component fills it with lazy lambdas, so a check that is never reached
// is never evaluated. A step left unset passes. validateStart() runs them in the fixed order and the FIRST failure wins (Doc02 6).
// Range and line of sight are not here: Interaction Core checked them for a Talk, and a scripted start skips them (G1).
struct FDialogueStartProbe{
    TFunction<bool()> hasTreeAndAlive;      // 1  the NPC has a tree and is alive            -> NotAllowedInState
    TFunction<bool()> whoAllows;            // 2  the tree allows this player (WhoCanTalk)   -> HostOnly
    TFunction<bool()> lockFree;             // 3  the NPC lock is free                       -> Busy
    TFunction<bool()> playerStateAllows;    // 4  not Downed, Restrained, in a scene, or already talking -> NotAllowedInState
    TFunction<bool()> notHunted;            // 5  no enemy is aware of the player            -> EnemyAware
    TFunction<bool()> cooldownPassed;       // 6  the cooldown since the last conversation   -> Cooldown
    TFunction<bool()> handsFree;            // 7  no carried item                            -> HandsFull
};

struct THEAWAKEN_API FDialogueRules{
    // R11 3.3a. True when every check passed. On false, failReason holds an Interaction.FailReason.* tag.
    static bool validateStart(const FDialogueStartProbe& probe, FGameplayTag& failReason);

    // R11 3.1: a HostOnly tree allows only the host. Anyone allows everybody.
    static bool whoAllows(E_DialogueWho who, bool isHost);

    // Doc02 19.9: a limit is inclusive. Exactly cooldownSeconds later is allowed; one millisecond earlier is not.
    static bool isCooldownOver(double nowSeconds, double lastEndSeconds, float cooldownSeconds);

    // R11 3.4: an end node has no line, no voice line, no responses and no next node. It is never shown; reaching it ends the conversation.
    static bool isEndNode(const FS_DialogueNode& node);

    // R11 3.4, the last line rule: a node with a line and no responses and no next node. One press ends the conversation.
    static bool hasLastPress(const FS_DialogueNode& node);

    // One press. Responses present: Invalid (the player must choose). Next node present: ShowNode. Otherwise End (the last press).
    static E_DialogueStepKind resolveAdvance(const FS_DialogueNode& node, FName& outNext);

    // One chosen response. Unknown id: Invalid. Target None: End. Otherwise ShowNode.
    static E_DialogueStepKind resolveChoice(const FS_DialogueNode& node, FName responseId, FName& outNext);

    // The snapshot the host sends to the talking player's machine.
    static FS_DialoguePresentation buildPresentation(FName treeId, const FGuid& npcId, const FS_DialogueNode& node);
};
```

```cpp
// Private/DialogueFramework/DialogueRules.cpp
#include "DialogueFramework/DialogueRules.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"

bool FDialogueRules::validateStart(const FDialogueStartProbe& probe, FGameplayTag& failReason){
    if(probe.hasTreeAndAlive && !probe.hasTreeAndAlive()){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    if(probe.whoAllows && !probe.whoAllows()){
        failReason = T_Interaction_FailReason_HostOnly;
        return false;
    }
    if(probe.lockFree && !probe.lockFree()){
        failReason = T_Interaction_FailReason_Busy;
        return false;
    }
    if(probe.playerStateAllows && !probe.playerStateAllows()){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    if(probe.notHunted && !probe.notHunted()){
        failReason = T_Interaction_FailReason_EnemyAware;
        return false;
    }
    if(probe.cooldownPassed && !probe.cooldownPassed()){
        failReason = T_Interaction_FailReason_Cooldown;
        return false;
    }
    if(probe.handsFree && !probe.handsFree()){
        failReason = T_Interaction_FailReason_HandsFull;
        return false;
    }
    return true;
}

bool FDialogueRules::whoAllows(E_DialogueWho who, bool isHost){
    return who == E_DialogueWho::Anyone || isHost;
}

bool FDialogueRules::isCooldownOver(double nowSeconds, double lastEndSeconds, float cooldownSeconds){
    return (nowSeconds - lastEndSeconds) >= static_cast<double>(cooldownSeconds);
}

bool FDialogueRules::isEndNode(const FS_DialogueNode& node){
    return node.textKey.IsNone() && !node.voiceLineTag.IsValid() && node.responses.Num() == 0 && node.nextNodeId.IsNone();
}

bool FDialogueRules::hasLastPress(const FS_DialogueNode& node){
    return !isEndNode(node) && node.responses.Num() == 0 && node.nextNodeId.IsNone();
}

E_DialogueStepKind FDialogueRules::resolveAdvance(const FS_DialogueNode& node, FName& outNext){
    outNext = NAME_None;
    if(node.responses.Num() > 0){
        return E_DialogueStepKind::Invalid;
    }
    if(!node.nextNodeId.IsNone()){
        outNext = node.nextNodeId;
        return E_DialogueStepKind::ShowNode;
    }
    return E_DialogueStepKind::End;
}

E_DialogueStepKind FDialogueRules::resolveChoice(const FS_DialogueNode& node, FName responseId, FName& outNext){
    outNext = NAME_None;
    for(const FS_DialogueResponse& response : node.responses){
        if(response.responseId == responseId){
            if(response.targetNodeId.IsNone()){
                return E_DialogueStepKind::End;
            }
            outNext = response.targetNodeId;
            return E_DialogueStepKind::ShowNode;
        }
    }
    return E_DialogueStepKind::Invalid;
}

FS_DialoguePresentation FDialogueRules::buildPresentation(FName treeId, const FGuid& npcId, const FS_DialogueNode& node){
    FS_DialoguePresentation presentation;
    presentation.isOpen = true;
    presentation.npcId = npcId;
    presentation.treeId = treeId;
    presentation.nodeId = node.nodeId;
    presentation.speaker = node.speaker;
    presentation.textKey = node.textKey;
    presentation.voiceLineTag = node.voiceLineTag;
    for(const FS_DialogueResponse& response : node.responses){
        FS_DialogueResponseView view;
        view.responseId = response.responseId;
        view.textKey = response.textKey;
        presentation.responses.Add(view);
    }
    presentation.hasLastPress = hasLastPress(node);
    return presentation;
}
```

**Note on check order.** When a Talk comes through Interaction Core, B18 runs its own checks first (target, state, range, line of sight, lock, hands) and only then asks the NPC's `canInteract`, which calls these. A player out of range therefore sees nothing instead of "busy". This cannot be observed because the prompt only exists in range.

---

## Step 8 — The tree validator

R11 3.10. Pure again: it reads a tree and three callbacks, so it runs in the editor, in the build and in a test with no assets.

### 8.0 One three-line change in Progression (existing file)

`UProgressionComponent::grantUnlock` refuses a tag that is not **below** Blueprint, Recipe, Ability, Discovery or Story (a root itself is refused, and so is `Progression.FailReason.*`). The rule uses no component state, so make it a public static and let the validator ask the very same question the host asks. In `Public/ProgressionFramework/ProgressionComponent.h` **remove** this line from the private section:

```cpp
    bool isGrantableTag(const FGameplayTag& tag) const;
```

and **add** it to the public section:

```cpp
    // Pure rule, no state: a grantable tag is below Blueprint, Recipe, Ability, Discovery or Story (a root is not an unlock).
    // Public so the Dialogue validator and tests ask the same question the host asks.
    static bool isGrantableTag(const FGameplayTag& tag);
```

In `Private/ProgressionFramework/ProgressionComponent.cpp` change only the definition line (drop `const`); the body and the two internal callers stay as they are:

```cpp
bool UProgressionComponent::isGrantableTag(const FGameplayTag& tag){
```

### 8.1 The validator

```cpp
// Public/DialogueFramework/DialogueTreeValidator.h
// R11 3.10. Pure: the text-key check and the voice-pool check come in as callbacks, so a test needs no String Table.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Templates/Function.h"

class UDA_DialogueTree;

struct FDialogueFinding{
    bool isError = true;   // false = a warning (editor only, never stops the build)
    FString text;
};

struct THEAWAKEN_API FDialogueTreeValidator{
    // keyExists: true when the key has text in the default language (editor: FLocalizationKeyValidator::findOutcome == Found).
    // isGrantable: true when Progression can grant the tag (editor: UProgressionComponent::isGrantableTag).
    //   Unset: only "is below Progression" is checked (a test that does not care).
    // voiceLineKeyOf: given a voice tag, returns true and fills the key of the single line in its pool. Unset (default constructed)
    //   while Doc R09 is not built: a node with a voice tag then gets a warning, not an error (STAND-IN, TODO_R09).
    static void validate(const UDA_DialogueTree& tree, int32 maxNodes, const TFunction<bool(FName)>& keyExists,
        const TFunction<bool(const FGameplayTag&)>& isGrantable,
        const TFunction<bool(const FGameplayTag&, FName&)>& voiceLineKeyOf, TArray<FDialogueFinding>& outFindings);
};
```

```cpp
// Private/DialogueFramework/DialogueTreeValidator.cpp
#include "DialogueFramework/DialogueTreeValidator.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueRules.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

namespace{
    void addFinding(TArray<FDialogueFinding>& findings, bool isError, const FString& text){
        FDialogueFinding finding;
        finding.isError = isError;
        finding.text = text;
        findings.Add(finding);
    }

    FString nodeLabel(const FS_DialogueNode& node){
        return FString::Printf(TEXT("node '%s'"), *node.nodeId.ToString());
    }
}

void FDialogueTreeValidator::validate(const UDA_DialogueTree& tree, int32 maxNodes, const TFunction<bool(FName)>& keyExists,
    const TFunction<bool(const FGameplayTag&)>& isGrantable,
    const TFunction<bool(const FGameplayTag&, FName&)>& voiceLineKeyOf, TArray<FDialogueFinding>& outFindings){
    const TArray<FS_DialogueNode>& nodes = tree.nodes;

    if(tree.treeId.IsNone()){
        addFinding(outFindings, true, TEXT("treeId is empty: the text keys and the primary asset id need it"));
    }
    if(nodes.Num() == 0){
        addFinding(outFindings, true, TEXT("the tree has no nodes"));
        return;
    }
    if(nodes.Num() > maxNodes){
        addFinding(outFindings, true, FString::Printf(TEXT("the tree has %d nodes, the limit is %d (Awaken Dialogue settings)"), nodes.Num(), maxNodes));
    }

    // Duplicate or empty NodeID (error).
    TSet<FName> ids;
    for(const FS_DialogueNode& node : nodes){
        if(node.nodeId.IsNone()){
            addFinding(outFindings, true, TEXT("a node has no nodeId"));
            continue;
        }
        if(ids.Contains(node.nodeId)){
            addFinding(outFindings, true, FString::Printf(TEXT("duplicate nodeId '%s'"), *node.nodeId.ToString()));
        }
        ids.Add(node.nodeId);
    }

    if(tree.entryNodeId.IsNone() || !ids.Contains(tree.entryNodeId)){
        addFinding(outFindings, true, TEXT("entryNodeId is empty or names no node"));
    }

    // Per node.
    for(const FS_DialogueNode& node : nodes){
        if(node.nodeId.IsNone()){
            continue;
        }
        const FString label = nodeLabel(node);
        const bool hasResponses = node.responses.Num() > 0;

        // Text key (3.10 first row, Q-02): an empty key is allowed only on an end node.
        if(node.textKey.IsNone()){
            if(!FDialogueRules::isEndNode(node)){
                addFinding(outFindings, true, label + TEXT(": the text key is empty but the node has a voice line, responses or a next node"));
            }
        }else if(keyExists && !keyExists(node.textKey)){
            addFinding(outFindings, true, label + FString::Printf(TEXT(": text key '%s' has no text in the default language"), *node.textKey.ToString()));
        }

        // Responses.
        TSet<FName> responseIds;
        for(const FS_DialogueResponse& response : node.responses){
            if(response.responseId.IsNone() || responseIds.Contains(response.responseId)){
                addFinding(outFindings, true, label + TEXT(": a response has an empty or duplicate responseId"));
            }
            responseIds.Add(response.responseId);
            if(response.textKey.IsNone() || (keyExists && !keyExists(response.textKey))){
                addFinding(outFindings, true, label + FString::Printf(TEXT(": response '%s' has an empty text key or no text in the default language"), *response.responseId.ToString()));
            }
            if(!response.targetNodeId.IsNone() && !ids.Contains(response.targetNodeId)){
                addFinding(outFindings, true, label + FString::Printf(TEXT(": response '%s' points to node '%s', which does not exist"), *response.responseId.ToString(), *response.targetNodeId.ToString()));
            }
        }

        // Next node.
        if(!node.nextNodeId.IsNone()){
            if(!ids.Contains(node.nextNodeId)){
                addFinding(outFindings, true, label + FString::Printf(TEXT(": nextNodeId '%s' does not exist"), *node.nextNodeId.ToString()));
            }
            if(hasResponses){
                addFinding(outFindings, false, label + TEXT(": nextNodeId is ignored because the node has responses"));
            }
        }

        // Unlock tag (3.7, 3.10 fourth row).
        if(node.onReachedUnlockTag.IsValid()){
            // Progression's own rule, so a tag it would refuse at runtime (InvalidTag) is caught here: a root, Progression.FailReason.*,
            // a typo'd subtree.
            const bool grantable = isGrantable ? isGrantable(node.onReachedUnlockTag)
                : node.onReachedUnlockTag.ToString().StartsWith(TEXT("Progression."));
            if(!grantable){
                addFinding(outFindings, true, label + FString::Printf(
                    TEXT(": onReachedUnlockTag '%s' is not a tag Progression can grant (it must be below Blueprint, Recipe, Ability, Discovery or Story)"),
                    *node.onReachedUnlockTag.ToString()));
            }
            if(node.onReachedUnlockTag.MatchesTag(T_Progression_Story.GetTag()) && tree.whoCanTalk != E_DialogueWho::HostOnly){
                addFinding(outFindings, true, label + TEXT(": grants a Progression.Story tag but the tree is not HostOnly (only the host advances the story)"));
            }
        }

        // Voice (3.4, S6-F12).
        if(node.voiceLineTag.IsValid()){
            if(!voiceLineKeyOf){
                addFinding(outFindings, false, label + TEXT(": has a voice tag, but Doc R09 is not built so it cannot be checked (TODO_R09)"));
            }else{
                FName lineKey;
                if(!voiceLineKeyOf(node.voiceLineTag, lineKey) || lineKey.IsNone()){
                    addFinding(outFindings, true, label + TEXT(": the voice tag does not name a pool of exactly one line"));
                }else if(lineKey != node.textKey){
                    addFinding(outFindings, true, label + TEXT(": the voice line key differs from the node text key"));
                }
            }
        }
    }

    // Every node needs a path to an end (3.10, S6-F07). Fixed point: grow the set of nodes that can end.
    TSet<FName> canEnd;
    bool changed = true;
    while(changed){
        changed = false;
        for(const FS_DialogueNode& node : nodes){
            if(node.nodeId.IsNone() || canEnd.Contains(node.nodeId)){
                continue;
            }
            bool reaches = FDialogueRules::isEndNode(node);
            if(!reaches && node.responses.Num() == 0){
                // A last line (no next node) ends on one press; otherwise it needs its next node to end.
                reaches = node.nextNodeId.IsNone() || canEnd.Contains(node.nextNodeId);
            }
            if(!reaches){
                for(const FS_DialogueResponse& response : node.responses){
                    if(response.targetNodeId.IsNone() || canEnd.Contains(response.targetNodeId)){
                        reaches = true;
                        break;
                    }
                }
            }
            if(reaches){
                canEnd.Add(node.nodeId);
                changed = true;
            }
        }
    }
    for(const FS_DialogueNode& node : nodes){
        if(!node.nodeId.IsNone() && !canEnd.Contains(node.nodeId)){
            addFinding(outFindings, true, nodeLabel(node) + TEXT(": has no path to an end (a hub that can never finish)"));
        }
    }

    // Reachability from the entry node (warning, editor only) and the entry-is-empty warning (G8).
    if(ids.Contains(tree.entryNodeId)){
        TSet<FName> reached;
        TArray<FName> pending;
        pending.Add(tree.entryNodeId);
        while(pending.Num() > 0){
            const FName current = pending.Pop();
            if(reached.Contains(current)){
                continue;
            }
            reached.Add(current);
            const FS_DialogueNode* node = tree.findNode(current);
            if(node == nullptr){
                continue;
            }
            if(!node->nextNodeId.IsNone()){
                pending.Add(node->nextNodeId);
            }
            for(const FS_DialogueResponse& response : node->responses){
                if(!response.targetNodeId.IsNone()){
                    pending.Add(response.targetNodeId);
                }
            }
        }
        for(const FS_DialogueNode& node : nodes){
            if(!node.nodeId.IsNone() && !reached.Contains(node.nodeId)){
                addFinding(outFindings, false, nodeLabel(node) + TEXT(": cannot be reached from the entry node"));
            }
        }
        const FS_DialogueNode* entry = tree.findNode(tree.entryNodeId);
        if(entry != nullptr && FDialogueRules::isEndNode(*entry)){
            addFinding(outFindings, false, TEXT("the entry node has no line: the conversation would end the moment it starts"));
        }
    }
}
```

Now finish `DA_DialogueTree.cpp`: add the editor hook at the bottom of the file from Step 6.

```cpp
// add to the includes at the top of Private/DialogueFramework/DA_DialogueTree.cpp
#if WITH_EDITOR
#include "DialogueFramework/DialogueTreeValidator.h"
#include "DialogueFramework/DialogueSettings.h"
#include "LocalizationFramework/LocalizationKeyValidator.h"
#include "LocalizationFramework/00Enums/E_LocalizationFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "Misc/DataValidation.h"
#endif

// add at the bottom
#if WITH_EDITOR
EDataValidationResult UDA_DialogueTree::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);

    // The key check reads the String Tables without a running game (R10 3.10).
    const TFunction<bool(FName)> keyExists = [](FName key){
        return FLocalizationKeyValidator::findOutcome(key) == E_LocalizationLookupOutcome::Found;
    };
    // Progression's own rule (Step 8.0): the validator and the host ask the same question.
    const TFunction<bool(const FGameplayTag&)> isGrantable = [](const FGameplayTag& tag){
        return UProgressionComponent::isGrantableTag(tag);
    };
    // STAND-IN (TODO_R09): no voice pool check until Doc R09 exists. Pass an unset function.
    const TFunction<bool(const FGameplayTag&, FName&)> noVoiceCheck;

    TArray<FDialogueFinding> findings;
    FDialogueTreeValidator::validate(*this, UDialogueSettings::get()->maxNodesPerTree, keyExists, isGrantable, noVoiceCheck, findings);
    for(const FDialogueFinding& finding : findings){
        if(finding.isError){
            context.AddError(FText::FromString(finding.text));
            result = EDataValidationResult::Invalid;
        }else{
            context.AddWarning(FText::FromString(finding.text));
        }
    }
    if(result != EDataValidationResult::Invalid){
        result = EDataValidationResult::Valid;
    }
    return result;
}
#endif
```

`E_LocalizationLookupOutcome::Found` exists in your module (Localization uses it), and `FDataValidationContext::AddError(FText)` / `AddWarning(FText)` are the engine's calls (`Misc/DataValidation.h`).

---

## Step 9 — The NPC contract and the stand-ins

### 9.1 `IBPI_DialogueNpc`

R16's `ANPC_Base` is empty. The lock must still live on the NPC actor (R11 4), so Dialogue talks to the NPC only through this interface (G2). As with `IBPI_Interactable`, **every function must be overridden**: a default body for a native event is not portable.

```cpp
// Public/DialogueFramework/03Interfaces/BPI_DialogueNpc.h
// Implemented by ANPC_Base (Doc R16, TODO_R16) and by the test NPC of Step 13.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Misc/Guid.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "BPI_DialogueNpc.generated.h"

class APlayerState;

UINTERFACE(BlueprintType)
class UBPI_DialogueNpc : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_DialogueNpc{
    GENERATED_BODY()

public:
    // The stable NPCId (Doc02 19.3, a GUID, R16 3.1). The key of the seen-nodes set.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    FGuid getNpcId() const;

    // Empty means: no Talk option, ambient barks only (R16 3.3). The component loads it with LoadSynchronous (G12).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    TSoftObjectPtr<UDA_DialogueTree> getDialogueTree() const;

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    bool isNpcAlive() const;

    // ---- The lock (R11 3.2). HOST ONLY, never saved, never replicated. A client gets nullptr. ----

    // The player now talking, or nullptr.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    APlayerState* getTalkingPlayer() const;

    // Takes the lock when it is free (or already this player's). Returns false when another player holds it.
    // While locked the NPC must not despawn or stream out (R11 3.6, Doc02 18.1): R16 and R14 read the lock for that.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    bool tryTakeTalkLock(APlayerState* player);

    // Releases it only if this player holds it.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Dialogue")
    void releaseTalkLock(APlayerState* player);
};
```

### 9.2 `FDialogueSeams` (STAND-INS)

```cpp
// Public/DialogueFramework/DialogueSeams.h
// TEMPORARY STAND-INS for frameworks that are not built. Each function names its owner. Replace the body when the owner lands.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class AActor;
class AController;
class APlayerState;
class UObject;

struct THEAWAKEN_API FDialogueSeams{
    // STAND-IN, owner Doc B12 3.22 (IsPlayerHunted): true when ANY NPC has this player as an acquired target, at any distance
    // (Index A107, S5-F02). Host only. Returns false until the AI framework exists.
    static bool isPlayerHunted(const APlayerState* player);

    // STAND-IN, owners Doc R09 and Doc B21 (R11 3.9): the 3D NPC voice that nearby players hear. Logs only. See question Q6.
    static void raiseNpcVoiceEvent(const UObject* worldContext, const AActor* npc, const FGameplayTag& voiceLineTag, AController* talker);

#if !UE_BUILD_SHIPPING
    // Tests and the dev command Awaken.Dialogue.Hunted switch this on to see EnemyAware.
    static bool testForceHunted;
#endif
};
```

```cpp
// Private/DialogueFramework/DialogueSeams.cpp
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/DialogueComponent.h"
#include "GameFramework/Actor.h"

#if !UE_BUILD_SHIPPING
bool FDialogueSeams::testForceHunted = false;
#endif

bool FDialogueSeams::isPlayerHunted(const APlayerState* player){
#if !UE_BUILD_SHIPPING
    if(testForceHunted){
        return true;
    }
#endif
    return false;   // TODO_B12: ask the awareness registry (IsPlayerHunted, B12 3.22)
}

void FDialogueSeams::raiseNpcVoiceEvent(const UObject* worldContext, const AActor* npc, const FGameplayTag& voiceLineTag, AController* talker){
    // TODO_R09_B21: raise Cosmetic.Event.Interaction.NPCVoice with excludePlayer = talker. Blocked by question Q6.
    UE_LOG(LogAwakenDialogue, Verbose, TEXT("NPC voice event (stand-in): %s says %s"), *GetNameSafe(npc), *voiceLineTag.ToString());
}
```

---

## Step 10 — The seen-nodes set (World save)

R11 3.8. The set is host-only (no carrier needed, "server only, clients do not need it", Doc02 19.1). It is keyed by `NPCId` and `NodeID`, shared by all players, and saved in the World save.

### 10.1 The participant

```cpp
// Public/DialogueFramework/DialogueSaveParticipant.h
// The granting nodes reached, per NPC (R11 3.8: the set is for grants only, G3). Host only. The component is the store AND the Save participant, because the set has no
// replication and no other logic (GUIDE CHOICE G3). Sits on AAwakenGameState next to the Progression participant.
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDialogueSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UDialogueSaveParticipant();

    // Finds the component on the GameState. nullptr when there is no world or no GameState yet.
    static UDialogueSaveParticipant* find(const UObject* worldContextObject);

    // ---- Queries ----
    bool hasSeen(const FGuid& npcId, FName nodeId) const;
    int32 countSeen() const;

    // ---- Commands, host only ----
    // Records a reached node. Returns true when it was new.
    bool markSeen(const FGuid& npcId, FName nodeId);
    void clear();

    // ---- Save contract (Doc02 9) ----
    FS_DialogueSeenSaveRecord getSnapshot() const;
    void restore(const FS_DialogueSeenSaveRecord& record);

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

private:
    // Host only. Not replicated, never read by a client.
    TMap<FGuid, TSet<FName>> seen;
};
```

```cpp
// Private/DialogueFramework/DialogueSaveParticipant.cpp
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

UDialogueSaveParticipant::UDialogueSaveParticipant(){
    saveKey = TEXT("DialogueSeen");   // never rename or reuse after release (Doc02 19.3). Step 10.3 uses this exact string.
    scope = E_SaveScope::World;       // shared by all players (R11 3.8, Doc R13 3.4)
    snapshotVersion = 1;
}

UDialogueSaveParticipant* UDialogueSaveParticipant::find(const UObject* worldContextObject){
    UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return gameState != nullptr ? gameState->FindComponentByClass<UDialogueSaveParticipant>() : nullptr;
}

bool UDialogueSaveParticipant::hasSeen(const FGuid& npcId, FName nodeId) const{
    const TSet<FName>* nodes = seen.Find(npcId);
    return nodes != nullptr && nodes->Contains(nodeId);
}

int32 UDialogueSaveParticipant::countSeen() const{
    int32 total = 0;
    for(const TPair<FGuid, TSet<FName>>& pair : seen){
        total += pair.Value.Num();
    }
    return total;
}

bool UDialogueSaveParticipant::markSeen(const FGuid& npcId, FName nodeId){
    if(!npcId.IsValid() || nodeId.IsNone()){
        return false;
    }
    bool alreadyThere = false;
    seen.FindOrAdd(npcId).Add(nodeId, &alreadyThere);   // the out parameter is true when the node was already in the set
    return !alreadyThere;
}

void UDialogueSaveParticipant::clear(){
    seen.Reset();
}

FS_DialogueSeenSaveRecord UDialogueSaveParticipant::getSnapshot() const{
    // Sorted, so two saves of the same state are identical files.
    TArray<FGuid> ids;
    seen.GetKeys(ids);
    ids.Sort([](const FGuid& left, const FGuid& right){
        return left.ToString() < right.ToString();
    });
    FS_DialogueSeenSaveRecord record;
    for(const FGuid& id : ids){
        FS_DialogueSeenEntry entry;
        entry.npcId = id;
        entry.nodeIds = seen[id].Array();
        entry.nodeIds.Sort([](const FName& left, const FName& right){
            return left.LexicalLess(right);
        });
        record.entries.Add(entry);
    }
    return record;
}

void UDialogueSaveParticipant::restore(const FS_DialogueSeenSaveRecord& record){
    seen.Reset();
    for(const FS_DialogueSeenEntry& entry : record.entries){
        if(!entry.npcId.IsValid()){
            UE_LOG(LogAwakenDialogue, Warning, TEXT("Seen-nodes restore: an entry has an invalid NPC id and is skipped."));
            continue;
        }
        for(const FName& nodeId : entry.nodeIds){
            if(!nodeId.IsNone()){
                seen.FindOrAdd(entry.npcId).Add(nodeId);
            }
        }
    }
}

bool UDialogueSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    snapshot = FInstancedStruct::Make(getSnapshot());
    return true;
}

bool UDialogueSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct refuses the restore instead of crashing (same as the Progression participant).
    const FS_DialogueSeenSaveRecord* record = snapshot.GetPtr<FS_DialogueSeenSaveRecord>();
    if(record == nullptr){
        return false;
    }
    restore(*record);
    return true;
}
```

`VERIFY`: the second parameter of `TSet::Add` reports "already in the set" (true means it was there). `getSnapshot` reads `seen[id]` on a const map; if the compiler objects, use `seen.FindChecked(id)`.

### 10.2 Put it on the GameState

`Public/GameFrameworkClassTable/AwakenGameState.h`: add the forward declaration `class UDialogueSaveParticipant;`, the getter next to `getDifficultySave()`, and the member:

```cpp
    UDialogueSaveParticipant* getDialogueSave() const{
        return dialogueSave;
    }
    // ... in the private section, after difficultySave:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UDialogueSaveParticipant> dialogueSave;
```

`Private/GameFrameworkClassTable/AwakenGameState.cpp`: include `"DialogueFramework/DialogueSaveParticipant.h"` and, after the `difficultySave` line:

```cpp
    dialogueSave = CreateDefaultSubobject<UDialogueSaveParticipant>(TEXT("DialogueSave"));
```

`GS_Awaken…` (the GameState Blueprint) is a child of `AAwakenGameState`, so the component appears in it with no editor work. Check it in the Components list.

### 10.3 Restore order

`Private/GameFlowSaveSlotFramework/GameFlowRestoreOrder.cpp`, in `FGameFlowRestoreOrder::world()`. Change row 12 and add row `12b` after it (the seen set is restored after the unlocked set):

```cpp
        rows.Add(makeStep(TEXT("12"),  TEXT("Unlocked set and story progression (R06)"), TEXT("Progression")));
        rows.Add(makeStep(TEXT("12b"), TEXT("Seen dialogue nodes (R11)"), TEXT("DialogueSeen")));   // matches UDialogueSaveParticipant::saveKey
```

The test `Awaken.GameFlow.RestoreOrder` only compares the order of the keys it names, so it still passes. **Old saves are safe (checked in v2).** A save file written before this participant existed has no `DialogueSeen` record, and `USaveSubsystem::restoreWorldParticipant` returns OK for a missing record (it only logs at Verbose). Test T11 still proves it. Save and load once with one seen node and read it back with `Awaken.Dialogue.Seen` (Step 13).

Also tell Doc B19 (GameState table) and Doc B06 (restore table) about the new row. These are ripple edits listed in TODO_README.

---

## Step 11 — `UDialogueComponent` (the session, run on the host)

Replace the TEMPORARY component. It stays on `AAwakenPlayerController` exactly as created (`dialogue`); the controller needs **no edit**. It keeps `SetIsReplicatedByDefault(true)` because it uses RPCs, and it has **no replicated properties** (R11 6: no carrier for the session).

How it works, in one picture:

```
client (talking player)                  host
press E ─ Interaction Core (B18) ───────► six checks ─► NPC.canInteract ─► canStartDialogue
                                          NPC.interact ─► startDialogue
                                            takes NPC lock, adds Dialogue.State.Active,
                                            reachNode(entry): grant unlock once, mark seen
         ◄── clientShowNode(presentation) ──┘
Dialogue.NodeReached (local) ─► UI opens the screen
press / choose / Back ── serverRequestAdvance / Choose / Close ──► advance, select, close
                                          endConversation: release lock, remove tag,
         ◄── clientEnded(reason) ───────────  raise Dialogue.Completed
```

### 11.1 Header

```cpp
// Public/DialogueFramework/DialogueComponent.h
// Doc R11 (Dialogue). Lives on the PlayerController (Doc B19 3.4). The session is run only on the host (Doc R11 2): the host holds the NPC
// lock, sets Dialogue.State.Active, grants unlocks and sends the talking player's machine a presentation snapshot (owner only).
// Clients send intent, the host decides (Doc02 19.6). Nothing is applied partially (Doc02 6). Nothing here is saved (Doc00 section 9).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"
#include "DialogueFramework/00Enums/E_DialogueFramework.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueComponent.generated.h"

class AActor;
class AController;
class APlayerState;
class UAbilitySystemComponent;
class UDA_DialogueTree;
struct FS_GameFlowLoadStartedMessage;

// Doc B22 3.6 assigns this category to R11.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenDialogue, Log, All);

UCLASS(ClassGroup = (Awaken), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDialogueComponent : public UActorComponent{
    GENERATED_BODY()

public:
    UDialogueComponent();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

    // ---- Finders. This framework never includes the Class Table (Doc00 section 7). ----
    // Accepts a pawn or a controller. nullptr on a client for a pawn it does not control.
    static UDialogueComponent* findForPlayer(const AActor* pawnOrController);
    static UDialogueComponent* findForPlayerState(const APlayerState* playerState);

    // ---- Queries (never mutate, Doc02 4) ----

    // R11 3.3a CanStartDialogue. Host: every check. Client: only the checks it has data for (the lock, the cooldown and
    // the awareness are host state; the tree is used only if it is already loaded), so the prompt is right and the host still decides.
    // First failure wins. Takes a const actor: a query never changes the NPC.
    bool canStartDialogue(const AActor* npc, FGameplayTag& outReason) const;

    // R11 4 IsTalking. True while a conversation is open for this player on this machine.
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    bool isTalking() const;

    // R11 4 GetPresentation. The snapshot the screen draws. isOpen is false when nothing is open.
    UFUNCTION(BlueprintPure, Category = "Dialogue")
    FS_DialoguePresentation getPresentation() const;

    // R11 4 IsTalking(Player), readable on EVERY machine: it reads the replicated loose tag Dialogue.State.Active.
    static bool isPlayerTalking(const APlayerState* playerState);

    // R11 4 IsNPCBusy. Host: true while the NPC lock is held.
    static bool isNpcBusy(const AActor* npc);

    // R11 3.6: the tag that matches an end cause. Public so the test can check every value has one.
    static FGameplayTag endReasonTag(E_DialogueEndReason reason);

    // ---- Commands, host only ----

    // R11 3.3. The one entry for a Talk and for a volume start (G1). Runs the start checks, takes the lock, sets the tag, shows the entry node.
    FS_DialogueResult startDialogue(AActor* npc);

    // R11 4 AdvanceDialogue / SelectResponse / CloseDialogue.
    FS_DialogueResult advanceDialogue();
    FS_DialogueResult selectResponse(FName responseId);
    void closeDialogue(E_DialogueEndReason reason);

    // Ends the conversation held with this NPC, whoever is talking. For R16 (NPCDied) and R17 (SceneTookNPC). No-op when nobody talks to it.
    static void endConversationOfNpc(AActor* npc, E_DialogueEndReason reason);

    // ---- Owning machine: the screen calls these. Each sends a server request; the host validates it (Doc02 19.6). ----
    void requestAdvance();
    void requestChoose(FName responseId);
    void requestClose();

    // Local, every machine. A host change, a load, a join or a travel clears the local dialogue state (R11 3.6 SessionEnded).
    void clearLocalState();

    // ---- RPCs. Unreal forces the _Implementation names (Doc02 20.5). ----
    UFUNCTION(Server, Reliable)
    void serverRequestAdvance();

    UFUNCTION(Server, Reliable)
    void serverRequestChoose(FName responseId);

    UFUNCTION(Server, Reliable)
    void serverRequestClose();

    // Host to the owning client only: the node to draw.
    UFUNCTION(Client, Reliable)
    void clientShowNode(const FS_DialoguePresentation& presentation);

    // Host to the owning client only: the conversation is over. The client closes its screen through the local message.
    UFUNCTION(Client, Reliable)
    void clientEnded(FGameplayTag endReason, FGuid npcId);

private:
    // ---- Helpers ----
    APlayerState* getPlayerState() const;
    UAbilitySystemComponent* getAbilitySystem() const;
    bool isHostPlayer() const;
    bool isLocalOwner() const;
    const FS_DialogueNode* findCurrentNode() const;

    // ---- Host: steps ----
    bool reachNode(FName nodeId);
    void grantForNode(const FS_DialogueNode& node, bool& outMarkSeen);
    FS_DialogueResult applyStep(E_DialogueStepKind kind, FName next);
    void endConversation(E_DialogueEndReason reason, bool shouldNotify);
    void armIdleTimer();
    void onIdleElapsed();
    void onMaxElapsed();

    // Host. The NPC left the world (destroyed, streamed out, level change) while the conversation was open.
    UFUNCTION()
    void onNpcEndPlay(AActor* actor, EEndPlayReason::Type reason);

    // Backstop for the request paths: ends the conversation if the NPC pointer went stale. True when it ended it.
    bool endIfNpcGone();

    // ---- Messages (Doc02 11, 19.2). G9: the host raises them only for a remote talker; a local talker raises them in the client call. ----
    void raiseNodeReached(const FGuid& npcId, FName nodeId) const;
    void raiseCompleted(const FGuid& npcId, const FGameplayTag& reasonTag) const;
    void onLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message);

    // ---- Host state of the open conversation. Never replicated, never saved. ----
    bool isSessionOpen = false;

    // Keeps the tree alive while the conversation runs.
    UPROPERTY(Transient)
    TObjectPtr<UDA_DialogueTree> activeTree;

    TWeakObjectPtr<AActor> activeNpc;
    FGuid activeNpcId;
    FName currentNodeId;

    FTimerHandle idleTimer;
    FTimerHandle maxTimer;

    // Real seconds (UWorld::GetRealTimeSeconds) of the last end, for the cooldown (G4). Far in the past means no cooldown.
    double lastEndRealSeconds = -1.0e9;

    // ---- Owning machine state ----
    FS_DialoguePresentation localPresentation;
    FGameplayMessageListenerHandle loadStartedHandle;
};
```

### 11.2 Source

Write `Private/DialogueFramework/DialogueComponent.cpp` in the order below (one file). Read the numbered comments: they tie each block to the R11 clause.

```cpp
// Private/DialogueFramework/DialogueComponent.cpp
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueRules.h"
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/DialogueSettings.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CarryEncumbranceFramework/UBFL_Carry.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CinematicFramework/CinematicSubsystem.h"
#include "Engine/World.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"

DEFINE_LOG_CATEGORY(LogAwakenDialogue);

UDialogueComponent::UDialogueComponent(){
    SetIsReplicatedByDefault(true);   // RPCs need it. No replicated properties (R11 6).
    PrimaryComponentTick.bCanEverTick = false;   // Doc02 5: nothing here polls. Two timers run only while a conversation is open.
}

// ---------------------------------------------------------------------------------------------------------------------
// Wiring
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::BeginPlay(){
    Super::BeginPlay();
    // The host (every controller) and the owning machine listen. R11 3.6 SessionEnded: GameFlow.LoadStarted clears the local state.
    if(GetOwner() != nullptr && (GetOwner()->HasAuthority() || isLocalOwner())){
        loadStartedHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_GameFlow_LoadStarted.GetTag(), this, &UDialogueComponent::onLoadStarted);
    }
}

void UDialogueComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    // The world may be going away: release what we hold, but raise nothing (no messages, no RPCs) while it is torn down.
    if(isSessionOpen){
        endConversation(E_DialogueEndReason::SessionEnded, false);
    }
    loadStartedHandle.Unregister();
    Super::EndPlay(endPlayReason);
}

UDialogueComponent* UDialogueComponent::findForPlayer(const AActor* pawnOrController){
    if(pawnOrController == nullptr){
        return nullptr;
    }
    const AController* controller = Cast<AController>(pawnOrController);
    if(controller == nullptr){
        const APawn* pawn = Cast<APawn>(pawnOrController);
        controller = pawn != nullptr ? pawn->GetController() : nullptr;
    }
    return controller != nullptr ? controller->FindComponentByClass<UDialogueComponent>() : nullptr;
}

UDialogueComponent* UDialogueComponent::findForPlayerState(const APlayerState* playerState){
    // VERIFY: APlayerState::GetOwningController() in 5.8. The fallback is playerState->GetPlayerController().
    const AController* controller = playerState != nullptr ? playerState->GetOwningController() : nullptr;
    return controller != nullptr ? controller->FindComponentByClass<UDialogueComponent>() : nullptr;
}

APlayerState* UDialogueComponent::getPlayerState() const{
    const AController* controller = Cast<AController>(GetOwner());
    return controller != nullptr ? controller->PlayerState : nullptr;
}

UAbilitySystemComponent* UDialogueComponent::getAbilitySystem() const{
    // The ASC lives on the PlayerState for players (Doc02 18, D5).
    return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(getPlayerState());
}

bool UDialogueComponent::isLocalOwner() const{
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    return controller != nullptr && controller->IsLocalController();
}

// The host is the player whose controller is local on the machine that has authority. Offline, the player is the host (R11 3.1).
bool UDialogueComponent::isHostPlayer() const{
    return GetOwner() != nullptr && GetOwner()->HasAuthority() && isLocalOwner();
}

const FS_DialogueNode* UDialogueComponent::findCurrentNode() const{
    return (isSessionOpen && activeTree != nullptr) ? activeTree->findNode(currentNodeId) : nullptr;
}

FGameplayTag UDialogueComponent::endReasonTag(E_DialogueEndReason reason){
    // One switch, tested for completeness (Step 15, test Awaken.Dialogue.EndReasonTags).
    switch(reason){
        case E_DialogueEndReason::Completed:
            return T_Dialogue_EndReason_Completed.GetTag();
        case E_DialogueEndReason::ClosedByPlayer:
            return T_Dialogue_EndReason_ClosedByPlayer.GetTag();
        case E_DialogueEndReason::Idle:
            return T_Dialogue_EndReason_Idle.GetTag();
        case E_DialogueEndReason::PlayerLeft:
            return T_Dialogue_EndReason_PlayerLeft.GetTag();
        case E_DialogueEndReason::NPCDied:
            return T_Dialogue_EndReason_NPCDied.GetTag();
        case E_DialogueEndReason::FailedStep:
            return T_Dialogue_EndReason_FailedStep.GetTag();
        case E_DialogueEndReason::SessionEnded:
            return T_Dialogue_EndReason_SessionEnded.GetTag();
        case E_DialogueEndReason::TimedOut:
            return T_Dialogue_EndReason_TimedOut.GetTag();
        case E_DialogueEndReason::SceneTookNPC:
            return T_Dialogue_EndReason_SceneTookNPC.GetTag();
    }
    return FGameplayTag();
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries
// ---------------------------------------------------------------------------------------------------------------------

bool UDialogueComponent::isTalking() const{
    return isSessionOpen || localPresentation.isOpen;
}

FS_DialoguePresentation UDialogueComponent::getPresentation() const{
    return localPresentation;
}

bool UDialogueComponent::isPlayerTalking(const APlayerState* playerState){
    const UAbilitySystemComponent* abilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(playerState);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active);
}

bool UDialogueComponent::isNpcBusy(const AActor* npc){
    if(npc == nullptr || !npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        return false;
    }
    return IBPI_DialogueNpc::Execute_getTalkingPlayer(npc) != nullptr;
}

// R11 3.3a. The checks run in the fixed order of FDialogueRules::validateStart; a check that is never reached is never evaluated.
bool UDialogueComponent::canStartDialogue(const AActor* npc, FGameplayTag& outReason) const{
    const bool isHost = GetOwner() != nullptr && GetOwner()->HasAuthority();
    const APlayerState* playerState = getPlayerState();
    const UDialogueSettings* settings = UDialogueSettings::get();
    const bool isNpc = npc != nullptr && npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass());
    UDA_DialogueTree* tree = nullptr;

    FDialogueStartProbe probe;
    probe.hasTreeAndAlive = [&](){
        if(!isNpc){
            return false;
        }
        const TSoftObjectPtr<UDA_DialogueTree> softTree = IBPI_DialogueNpc::Execute_getDialogueTree(npc);
        if(softTree.IsNull()){
            return false;   // no tree, no Talk (R16 3.3)
        }
        // G12. The host loads it (R16 keeps it loaded). A guest never loads it for a prompt check: it holds no reference, so the
        // asset would be loaded again on every check. It uses the tree only when it is already loaded.
        tree = isHost ? softTree.LoadSynchronous() : softTree.Get();
        if(isHost && tree == nullptr){
            return false;
        }
        return IBPI_DialogueNpc::Execute_isNpcAlive(npc);
    };
    probe.whoAllows = [&](){
        if(tree == nullptr){
            return true;   // a guest with the tree not loaded: the host decides HostOnly when the request arrives (Q14)
        }
        return FDialogueRules::whoAllows(tree->whoCanTalk, isHostPlayer());
    };
    probe.lockFree = [&](){
        if(!isHost){
            return true;   // the lock is host state; a client cannot see it. The host refuses with Busy.
        }
        const APlayerState* holder = IBPI_DialogueNpc::Execute_getTalkingPlayer(npc);
        return holder == nullptr || holder == playerState;
    };
    probe.playerStateAllows = [&](){
        if(playerState == nullptr){
            return false;
        }
        const AAwakenPlayerState* awakenState = Cast<AAwakenPlayerState>(playerState);
        if(awakenState != nullptr && awakenState->getLifeState() != E_PlayerLifeState::Healthy){
            return false;   // Downed, Restrained, Arriving or Dead
        }
        if(isTalking()){
            return false;   // one conversation per player (3.2)
        }
        const UCinematicSubsystem* cinematic = UCinematicSubsystem::get(this);
        if(cinematic != nullptr && cinematic->isPlayerInScene(playerState)){
            return false;   // the host record of the player's scene (R17 3.4)
        }
        return true;
    };
    probe.notHunted = [&](){
        return !isHost || !FDialogueSeams::isPlayerHunted(playerState);   // STAND-IN for B12 IsPlayerHunted
    };
    probe.cooldownPassed = [&](){
        if(!isHost || GetWorld() == nullptr){
            return true;
        }
        return FDialogueRules::isCooldownOver(GetWorld()->GetRealTimeSeconds(), lastEndRealSeconds, settings->cooldownSeconds);
    };
    probe.handsFree = [&](){
        const AController* controller = Cast<AController>(GetOwner());
        const APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
        return pawn == nullptr || !UBFL_Carry::isCarryActive(pawn);   // B07 IsCarryActive
    };
    return FDialogueRules::validateStart(probe, outReason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Host: start
// ---------------------------------------------------------------------------------------------------------------------

FS_DialogueResult UDialogueComponent::startDialogue(AActor* npc){
    FS_DialogueResult result;
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        UE_LOG(LogAwakenDialogue, Warning, TEXT("startDialogue refused: only the host starts a conversation"));
        return result;
    }

    // 1. Validate everything first (Doc02 6). Nothing is changed before this passes.
    FGameplayTag reason;
    if(!canStartDialogue(npc, reason)){
        result.failReason = reason;
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("startDialogue(%s) refused: %s"), *GetNameSafe(npc), *reason.ToString());
        return result;
    }
    UDA_DialogueTree* tree = IBPI_DialogueNpc::Execute_getDialogueTree(npc).LoadSynchronous();
    APlayerState* playerState = getPlayerState();
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(tree == nullptr || tree->findNode(tree->entryNodeId) == nullptr || abilitySystem == nullptr || playerState == nullptr){
        // A content mistake (no entry node) or a player with no Ability System: no protection is possible, so no conversation starts.
        UE_LOG(LogAwakenDialogue, Error, TEXT("startDialogue(%s) refused: the tree has no entry node or the player has no Ability System"), *GetNameSafe(npc));
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        return result;
    }

    // 2. The lock first: it is the step that can lose a race between two players (R11 3.2, Q-09). All of this runs in one host frame.
    if(!IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, playerState)){
        result.failReason = T_Interaction_FailReason_Busy;
        return result;
    }

    // 3. Open the session. The replicated tag holds the player still, protects them and gates Talk (R11 3.5, R04-R08-IG23). Amended Dec 18: the call is the pair below (5.8 has no AddReplicatedLooseGameplayTag).
    // UE 5.8 has no (Add|Remove)ReplicatedLooseGameplayTag (same pattern as Cinematic setProtection and the low-health tag): the loose tag is the
    // host's state, the minimal replication tag carries it to the other machines (the PlayerState ASC is in Mixed mode).
    abilitySystem->AddLooseGameplayTag(T_Dialogue_State_Active);
    abilitySystem->AddMinimalReplicationGameplayTag(T_Dialogue_State_Active);
    isSessionOpen = true;
    activeNpc = npc;
    npc->OnEndPlay.AddUniqueDynamic(this, &UDialogueComponent::onNpcEndPlay);   // F4: the NPC leaving the world ends the conversation
    activeTree = tree;
    activeNpcId = IBPI_DialogueNpc::Execute_getNpcId(npc);
    currentNodeId = NAME_None;

    // 4. The two timers (R11 3.5). World time, so the single-player pause freezes them (G4).
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(maxTimer, this, &UDialogueComponent::onMaxElapsed, UDialogueSettings::get()->maxConversationSeconds, false);
    }
    armIdleTimer();
    UE_LOG(LogAwakenDialogue, Log, TEXT("conversation started: %s with %s (tree %s)"), *playerState->GetPlayerName(), *GetNameSafe(npc), *tree->treeId.ToString());

    // 5. Show the entry node. If it ends the conversation at once (an end node), the end has already been raised.
    reachNode(tree->entryNodeId);
    result.success = true;
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// Host: steps
// ---------------------------------------------------------------------------------------------------------------------

// R11 3.3 steps 3 and 5. A node is checked BEFORE anything is granted, so a failed step grants nothing (3.6 FailedStep).
bool UDialogueComponent::reachNode(FName nodeId){
    const FS_DialogueNode* node = activeTree != nullptr ? activeTree->findNode(nodeId) : nullptr;
    if(node == nullptr){
        UE_LOG(LogAwakenDialogue, Error, TEXT("tree '%s': node '%s' does not exist. The conversation ends (FailedStep), nothing is granted."),
            activeTree != nullptr ? *activeTree->treeId.ToString() : TEXT("?"), *nodeId.ToString());
        endConversation(E_DialogueEndReason::FailedStep, true);
        return false;
    }
    currentNodeId = nodeId;

    // Grant once, on the host, before the node is shown (3.7). The set is for grants only (3.8, G3): only a node that carries an
    // unlock tag is recorded, and not when the grant was refused.
    bool shouldMarkSeen = true;
    grantForNode(*node, shouldMarkSeen);
    if(shouldMarkSeen && node->onReachedUnlockTag.IsValid()){
        if(UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(this)){
            seen->markSeen(activeNpcId, nodeId);
        }
    }

    // An end node has nothing to show: reaching it ends the conversation (3.4).
    if(FDialogueRules::isEndNode(*node)){
        endConversation(E_DialogueEndReason::Completed, true);
        return true;
    }

    const FS_DialoguePresentation presentation = FDialogueRules::buildPresentation(activeTree->treeId, activeNpcId, *node);
    if(node->voiceLineTag.IsValid()){
        FDialogueSeams::raiseNpcVoiceEvent(this, activeNpc.Get(), node->voiceLineTag, Cast<AController>(GetOwner()));   // STAND-IN, dormant until voice ships
    }
    if(!isLocalOwner()){
        raiseNodeReached(activeNpcId, nodeId);   // a remote talker: the host hears it here (G9). A local talker raises it in clientShowNode.
    }
    clientShowNode(presentation);            // the talking player's machine only
    armIdleTimer();                          // a new node means the player is active
    return true;
}

// R11 3.7. A seen node grants nothing again (3.8). A refused grant does nothing, is logged, and the conversation goes on (S6-F01).
void UDialogueComponent::grantForNode(const FS_DialogueNode& node, bool& outMarkSeen){
    outMarkSeen = true;
    if(!node.onReachedUnlockTag.IsValid()){
        return;
    }
    const UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(this);
    if(seen != nullptr && seen->hasSeen(activeNpcId, node.nodeId)){
        return;
    }
    // Belt and braces for the validator error: a story tag comes only from a HostOnly tree (3.7).
    if(node.onReachedUnlockTag.MatchesTag(T_Progression_Story.GetTag()) && activeTree->whoCanTalk != E_DialogueWho::HostOnly){
        UE_LOG(LogAwakenDialogue, Error, TEXT("node '%s' grants a Story tag from a tree that is not HostOnly: not granted"), *node.nodeId.ToString());
        outMarkSeen = false;
        return;
    }
    UProgressionComponent* progression = UProgressionComponent::findProgression(this);
    if(progression == nullptr){
        UE_LOG(LogAwakenDialogue, Warning, TEXT("node '%s': no Progression component, nothing granted"), *node.nodeId.ToString());
        outMarkSeen = false;
        return;
    }
    const FS_ProgressionResult grant = progression->grantUnlock(node.onReachedUnlockTag);
    if(grant.success){
        UE_LOG(LogAwakenDialogue, Log, TEXT("node '%s' granted '%s'"), *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString());
        return;
    }
    if(grant.failReason == T_Progression_FailReason_AlreadyUnlocked.GetTag()){
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("node '%s': '%s' was already unlocked"), *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString());
        return;
    }
    UE_LOG(LogAwakenDialogue, Warning, TEXT("node '%s': grant of '%s' refused (%s). The conversation goes on; the node is not marked seen."),
        *node.nodeId.ToString(), *node.onReachedUnlockTag.ToString(), *grant.failReason.ToString());
    outMarkSeen = false;
}

FS_DialogueResult UDialogueComponent::applyStep(E_DialogueStepKind kind, FName next){
    FS_DialogueResult result;
    if(kind == E_DialogueStepKind::ShowNode){
        reachNode(next);
        result.success = true;
    }else if(kind == E_DialogueStepKind::End){
        endConversation(E_DialogueEndReason::Completed, true);
        result.success = true;
    }else{
        // Not a valid move from this node: refused, nothing changes (R11 6, G11). Verbose: the id came from a client, so a
        // modified client must not be able to flood the log.
        result.failReason = T_Interaction_FailReason_NotAllowedInState;
        UE_LOG(LogAwakenDialogue, Verbose, TEXT("a move that is not valid from node '%s' was refused"), *currentNodeId.ToString());
    }
    return result;
}

FS_DialogueResult UDialogueComponent::advanceDialogue(){
    if(endIfNpcGone()){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    const FS_DialogueNode* node = findCurrentNode();
    if(node == nullptr){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    FName next;
    const E_DialogueStepKind kind = FDialogueRules::resolveAdvance(*node, next);
    return applyStep(kind, next);
}

FS_DialogueResult UDialogueComponent::selectResponse(FName responseId){
    if(endIfNpcGone()){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    const FS_DialogueNode* node = findCurrentNode();
    if(node == nullptr){
        FS_DialogueResult refused;
        refused.failReason = T_Interaction_FailReason_NotAllowedInState;
        return refused;
    }
    FName next;
    const E_DialogueStepKind kind = FDialogueRules::resolveChoice(*node, responseId, next);
    return applyStep(kind, next);
}

void UDialogueComponent::closeDialogue(E_DialogueEndReason reason){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    endConversation(reason, true);
}

// F4. R16 should call endConversationOfNpc BEFORE the NPC dies or despawns, which also unbinds this. If this runs, R16 skipped that:
// the Warning below is how you find it. The player is released either way.
void UDialogueComponent::onNpcEndPlay(AActor* actor, EEndPlayReason::Type reason){
    if(!isSessionOpen || actor != activeNpc.Get()){
        return;
    }
    // Destroyed or removed from the world: the NPC is gone. A level transition, the end of PIE or a quit: the load already ends
    // conversations, so SessionEnded says so. (The end causes are a closed list, R11 3.6, so a despawn reuses NPCDied.)
    const bool isGone = reason == EEndPlayReason::Destroyed || reason == EEndPlayReason::RemovedFromWorld;
    UE_LOG(LogAwakenDialogue, Warning, TEXT("the NPC %s left the world with the conversation open (end play reason %d)"),
        *GetNameSafe(actor), static_cast<int32>(reason));
    endConversation(isGone ? E_DialogueEndReason::NPCDied : E_DialogueEndReason::SessionEnded, true);
}

bool UDialogueComponent::endIfNpcGone(){
    if(isSessionOpen && !activeNpc.IsValid()){
        UE_LOG(LogAwakenDialogue, Warning, TEXT("the NPC is gone and the conversation was still open: ending it"));
        endConversation(E_DialogueEndReason::NPCDied, true);
        return true;
    }
    return false;
}

void UDialogueComponent::endConversationOfNpc(AActor* npc, E_DialogueEndReason reason){
    if(npc == nullptr || !npc->HasAuthority() || !npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        return;
    }
    UDialogueComponent* component = findForPlayerState(IBPI_DialogueNpc::Execute_getTalkingPlayer(npc));
    if(component != nullptr && component->activeNpc.Get() == npc){
        component->closeDialogue(reason);
    }
}

// R11 3.6: in every case the host releases the NPC lock, clears Dialogue.State.Active, raises Dialogue.Completed with the reason,
// and the client closes the screen. Safe to call twice.
void UDialogueComponent::endConversation(E_DialogueEndReason reason, bool shouldNotify){
    if(!isSessionOpen){
        return;
    }
    isSessionOpen = false;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(idleTimer);
        world->GetTimerManager().ClearTimer(maxTimer);
        lastEndRealSeconds = world->GetRealTimeSeconds();   // the cooldown starts for EVERY end cause (Q-01)
    }
    AActor* npc = activeNpc.Get();
    APlayerState* playerState = getPlayerState();
    if(npc != nullptr){
        npc->OnEndPlay.RemoveDynamic(this, &UDialogueComponent::onNpcEndPlay);
    }
    if(npc != nullptr && npc->GetClass()->ImplementsInterface(UBPI_DialogueNpc::StaticClass())){
        IBPI_DialogueNpc::Execute_releaseTalkLock(npc, playerState);
    }
    if(UAbilitySystemComponent* abilitySystem = getAbilitySystem()){
        abilitySystem->RemoveLooseGameplayTag(T_Dialogue_State_Active);   // ends the protection and the movement lock
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Dialogue_State_Active);
    }
    const FGuid npcId = activeNpcId;
    const FGameplayTag reasonTag = endReasonTag(reason);
    activeNpc.Reset();
    activeTree = nullptr;
    activeNpcId.Invalidate();
    currentNodeId = NAME_None;
    UE_LOG(LogAwakenDialogue, Log, TEXT("conversation ended: %s"), *reasonTag.ToString());

    if(shouldNotify){
        if(GetOwner() != nullptr && !isLocalOwner()){
            raiseCompleted(npcId, reasonTag);   // a remote talker: the host hears it here (G9)
        }
        clientEnded(reasonTag, npcId);
    }
}

void UDialogueComponent::armIdleTimer(){
    UWorld* world = GetWorld();
    if(world == nullptr || !isSessionOpen){
        return;
    }
    // Setting a timer on a live handle restarts it.
    world->GetTimerManager().SetTimer(idleTimer, this, &UDialogueComponent::onIdleElapsed, UDialogueSettings::get()->idleSeconds, false);
}

void UDialogueComponent::onIdleElapsed(){
    endConversation(E_DialogueEndReason::Idle, true);
}

void UDialogueComponent::onMaxElapsed(){
    endConversation(E_DialogueEndReason::TimedOut, true);
}

// ---------------------------------------------------------------------------------------------------------------------
// Requests from the owning machine (Doc02 19.6: the host validates everything a client sends)
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::requestAdvance(){
    serverRequestAdvance();
}

void UDialogueComponent::requestChoose(FName responseId){
    serverRequestChoose(responseId);
}

void UDialogueComponent::requestClose(){
    serverRequestClose();
}

void UDialogueComponent::serverRequestAdvance_Implementation(){
    advanceDialogue();
}

void UDialogueComponent::serverRequestChoose_Implementation(FName responseId){
    selectResponse(responseId);
}

void UDialogueComponent::serverRequestClose_Implementation(){
    closeDialogue(E_DialogueEndReason::ClosedByPlayer);
}

// ---------------------------------------------------------------------------------------------------------------------
// The owning machine
// ---------------------------------------------------------------------------------------------------------------------

void UDialogueComponent::clientShowNode_Implementation(const FS_DialoguePresentation& presentation){
    localPresentation = presentation;   // stored BEFORE the message, so a screen that opens on the message can read it
    raiseNodeReached(presentation.npcId, presentation.nodeId);
}

void UDialogueComponent::clientEnded_Implementation(FGameplayTag endReason, FGuid npcId){
    localPresentation = FS_DialoguePresentation();
    raiseCompleted(npcId, endReason);   // the UI closes the screen and returns the input mode
}

void UDialogueComponent::clearLocalState(){
    if(!localPresentation.isOpen){
        return;
    }
    const FGuid npcId = localPresentation.npcId;
    localPresentation = FS_DialoguePresentation();
    raiseCompleted(npcId, T_Dialogue_EndReason_SessionEnded.GetTag());
}

void UDialogueComponent::onLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message){
    if(GetOwner() != nullptr && GetOwner()->HasAuthority() && isSessionOpen){
        endConversation(E_DialogueEndReason::SessionEnded, true);
    }
    clearLocalState();
}

// ---------------------------------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------------------------------

// Plain broadcast on the machine that calls it. G9 decides WHO calls: reachNode calls it only for a remote talker (the host hears it there),
// and clientShowNode always calls it on the talker's own machine. For the host's own player the second call runs on the host machine too,
// so every machine hears exactly one message per event.
void UDialogueComponent::raiseNodeReached(const FGuid& npcId, FName nodeId) const{
    FS_DialogueNodeReachedMessage message;
    message.player = getPlayerState();
    message.npcId = npcId;
    message.nodeId = nodeId;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Dialogue_NodeReached.GetTag(), message);
}

void UDialogueComponent::raiseCompleted(const FGuid& npcId, const FGameplayTag& reasonTag) const{
    FS_DialogueCompletedMessage message;
    message.player = getPlayerState();
    message.npcId = npcId;
    message.endReason = reasonTag;
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Dialogue_Completed.GetTag(), message);
}
```

**Things to know about this file**

1. **Who raises the messages (G9).** `reachNode` and `endConversation` raise on the host only when the talker is a guest (`!isLocalOwner()`). The talker's own machine raises in `clientShowNode` and `clientEnded`; for the host's own player those RPCs run locally, so the host machine still hears one message. Test T7 (Step 15) counts the messages on both machines.
2. **The tag calls (amended Dec 18, 2026).** UE 5.8 has **no** `AddReplicatedLooseGameplayTag` / `RemoveReplicatedLooseGameplayTag`. The component adds `AddLooseGameplayTag` (the host's own gates read it) and `AddMinimalReplicationGameplayTag` (it reaches the clients), and removes both. They are counted, which is why `isSessionOpen` guards every add and remove: one add per conversation, one remove per conversation. The tag reaches other machines because the PlayerState ASC uses Mixed replication (Doc02 D5); if it does not, `isPlayerTalking` is false on clients, so check this in test T9.
3. **`UCinematicSubsystem::get`** returns a non-const pointer and `isPlayerInScene` takes `const APlayerState*`, which the lambda has.
4. **No Class Table header is included in a header.** `DialogueComponent.cpp` includes `AwakenPlayerState.h` only to read `getLifeState()`, the same way `AreaTriggerVolume.cpp` does.
5. **The world timers.** `SetTimer` on the world's timer manager does not advance while the world is paused. That is the behaviour Q-06 wants for the idle timer; test T14 proves it with the single-player pause (since Dec 2026: the Settings page of the field tablet, Doc B17 v5).
6. **Timers and `EndPlay`.** `endConversation(…, false)` in `EndPlay` clears the timers but raises nothing. The controller is destroyed on a level change and on logout, after `Logout` already ended the conversation with `PlayerLeft` (Step 12).
7. **The NPC leaving the world (F4).** `startDialogue` binds `OnEndPlay` of the NPC; `endConversation` unbinds it. If the NPC is destroyed or streamed out while the conversation is open, the component ends it at once (`NPCDied`; `SessionEnded` for a level change or the end of PIE) and logs a Warning naming the NPC. `advanceDialogue` and `selectResponse` also check the weak pointer (`endIfNpcGone`) as a backstop, so a stale pointer can never leave the player held and invulnerable until the maximum time. `VERIFY`: `AddUniqueDynamic` / `RemoveDynamic` on `AActor::OnEndPlay` with a `UFUNCTION()` taking `EEndPlayReason::Type` is the usual pattern. Removing the binding inside the broadcast (the unbind in `endConversation` runs inside `onNpcEndPlay`) should be safe because the multicast delegate iterates a copy; if your build disagrees, call `endConversation` through `SetTimerForNextTick` from `onNpcEndPlay`.
8. **The guest prompt (F6).** On a guest, `canStartDialogue` does not load the tree. Without it the guest cannot know HostOnly, so a guest may see the prompt at a HostOnly NPC and gets the refusal line when it presses (Q14).

---

## Step 12 — Wiring into existing files

### 12.1 `AAwakenGameMode::Logout` — `PlayerLeft`

STAND-IN for `Session.PlayerLeft` (Doc B20), the same one Cinematic and Interaction already use. In `Private/GameFrameworkClassTable/AwakenGameMode.cpp` add `#include "DialogueFramework/DialogueComponent.h"` and put this block **before** the Interaction block (the conversation must end while the pawn and the PlayerState still exist):

```cpp
    // Doc R11 3.6 (PlayerLeft): the leaving player's conversation ends at once and the NPC is free again. Nothing is granted for steps not reached.
    // Stands in for the Session.PlayerLeft listener until Doc B20 raises that message.
    if(UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(exiting)){
        dialogue->closeDialogue(E_DialogueEndReason::PlayerLeft);
    }
```

### 12.2 `ULocalUIManager` — listen to the two messages

The comment in `LocalUIManager.cpp` ("STILL OWNER WIRING: Dialogue.*") asks for exactly this. B17 says the manager is told by messages and never called by a framework (3.3).

`LocalUIManager.h`: next to the forward declaration of `FS_CinematicSceneMessage` add

```cpp
struct FS_DialogueNodeReachedMessage;
struct FS_DialogueCompletedMessage;
```

and next to `handleSceneStarted` (private section) add

```cpp
    void handleDialogueNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message);
    void handleDialogueCompleted(FGameplayTag channel, const FS_DialogueCompletedMessage& message);
```

`LocalUIManager.cpp`: add the includes (the manager is the presentation layer calling a gameplay component, which B17 3.3 allows; it forbids the other direction, and the manager already does it elsewhere, for example `UBagOpenCheck::canOpenBag`)

```cpp
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
```

in `registerMessageListeners`, after the `T_Session_PeerJoinRejected` line, add

```cpp
    listenerHandles.Add(router->RegisterListener(T_Dialogue_NodeReached, this, &ULocalUIManager::handleDialogueNodeReached));
    listenerHandles.Add(router->RegisterListener(T_Dialogue_Completed, this, &ULocalUIManager::handleDialogueCompleted));
```

and **delete the word "Dialogue.* (Doc R16 messages)," from the STILL OWNER WIRING comment**. Add the handlers next to `handleSceneEnded`:

```cpp
// Doc R11 5 / B17 3.3. The screen opens on the first node and closes on Completed. The input mode follows setDialogueActive.
void ULocalUIManager::handleDialogueNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;   // the host also hears a guest's messages; only the talking player's own machine draws
    }
    if(dialogueActive){
        return;   // the screen is open and reads the later nodes itself
    }

    // F1. Open the screen FIRST. dialogueActive switches the input mode to Dialogue whatever is on screen (pickInputMode), so it is
    // set only once there is a screen to answer that input mode.
    FGameplayTag refusal;
    if(openScreen(T_UI_Screen_Dialogue, message.npcId, refusal)){
        setDialogueActive(true);
        return;
    }

    // openScreen sets a refusal tag only for HostOnly and Incapacitated. A screen missing from DA_UIScreenRegistry, a missing widget
    // class or a failed push returns false with NO tag, so this log line is the only sign of those.
    UE_LOG(LogAwakenUI, Error, TEXT("[%s] The dialogue screen did not open for NPC %s (refusal '%s'). Check DA_UIScreenRegistry and the widget class (guide Step 14.4)."),
        *getRoleName(), *message.npcId.ToString(), *refusal.ToString());
    if(refusal.IsValid()){
        showRefusal(refusal);
    }

    // The host still holds this player. Ask it to end the conversation now instead of at the idle time.
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    APlayerController* controller = localPlayer != nullptr ? localPlayer->GetPlayerController(localPlayer->GetWorld()) : nullptr;
    UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(controller);
    if(dialogue != nullptr){
        dialogue->requestClose();
    }
}

void ULocalUIManager::handleDialogueCompleted(FGameplayTag channel, const FS_DialogueCompletedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    setDialogueActive(false);
    closeScreen(T_UI_Screen_Dialogue);
}
```

`openScreen` takes an `FGuid subjectId`; the NPC id is a natural subject. `openScreen` sets a refusal tag only for HostOnly and Incapacitated. A screen missing from `DA_UIScreenRegistry`, a missing widget class or a failed push returns `false` with no tag: the handler logs an Error from `LogAwakenUI` and asks the host to close the conversation, so the player is never left in Dialogue input mode with no screen. Do Step 14.4 first. `VERIFY`: `getRoleName()` and `getOwningLocalPlayer()` are the manager's own helpers (both exist in `LocalUIManager.h`).

### 12.3 The screen widget base

R11 does not own the screen (B17 does), but a Blueprint screen needs a C++ parent that talks to the component. Provide it here; B17's `W_Dialogue` is a Blueprint child of it.

```cpp
// Public/DialogueFramework/DialogueScreenWidget.h
// The C++ parent of W_Dialogue (Doc B17 owns the look). It draws nothing itself. It listens for Dialogue.NodeReached, tells the Blueprint
// what to show, and sends the player's press, choice and Back to UDialogueComponent. The screen closes only when Dialogue.Completed arrives.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueScreenWidget.generated.h"

class UDialogueComponent;

UCLASS(Abstract, Blueprintable)
class THEAWAKEN_API UDialogueScreenWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    UDialogueScreenWidget(const FObjectInitializer& objectInitializer);

    // Blueprint draws the node: resolve presentation.textKey with the Localization service, list the responses, show the "press to continue" hint when hasLastPress or no responses.
    UFUNCTION(BlueprintImplementableEvent, Category = "Dialogue")
    void onPresentation(const FS_DialoguePresentation& presentation);

    // One press to continue (a node with no responses). The host decides; the next node arrives as a new presentation.
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void advance();

    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void chooseResponse(FName responseId);

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    // Back asks the host to close with ClosedByPlayer. The screen itself closes when Completed arrives (B17 3.3).
    virtual bool NativeOnHandleBackAction() override;

private:
    UDialogueComponent* findComponent() const;
    void onNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message);

    FGameplayMessageListenerHandle nodeHandle;
};
```

```cpp
// Private/DialogueFramework/DialogueScreenWidget.cpp
#include "DialogueFramework/DialogueScreenWidget.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

UDialogueScreenWidget::UDialogueScreenWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    screenTag = T_UI_Screen_Dialogue.GetTag();
    inputMode = E_UIInputMode::Dialogue;   // advance, choose and Back only; no item use (B17 3.3)
    backCloses = false;                    // Back asks the host instead of closing locally
}

UDialogueComponent* UDialogueScreenWidget::findComponent() const{
    return UDialogueComponent::findForPlayer(GetOwningPlayer());
}

void UDialogueScreenWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    nodeHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_Dialogue_NodeReached.GetTag(), this, &UDialogueScreenWidget::onNodeReached);
    // The first node arrived before this screen existed: read it now.
    const UDialogueComponent* component = findComponent();
    if(component != nullptr && component->getPresentation().isOpen){
        onPresentation(component->getPresentation());
    }
}

void UDialogueScreenWidget::NativeOnDeactivated(){
    nodeHandle.Unregister();

    // F2. Every local close path ends here: Back (already asked), closeAction, a Blueprint call of Request Close, the manager.
    // But a Common UI stack also deactivates a screen that is merely COVERED by another screen, and that must not end the
    // conversation. closeScreen removes the screen from the manager BEFORE it removes the widget, so isScreenOpen is false here
    // only when the screen was really closed.
    bool isStillOpen = false;
    if(const ULocalPlayer* localPlayer = GetOwningLocalPlayer()){
        const ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
        isStillOpen = manager != nullptr && manager->isScreenOpen(screenTag);
    }
    if(!isStillOpen && GetOwningPlayer() != nullptr){
        // If the host ended the conversation first, clientEnded / clearLocalState already reset localPresentation (they do it BEFORE
        // raising Completed), so this finds it closed and asks for nothing.
        UDialogueComponent* component = findComponent();
        if(component != nullptr && component->getPresentation().isOpen){
            component->requestClose();
        }
    }
    Super::NativeOnDeactivated();
}

void UDialogueScreenWidget::onNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message){
    const UDialogueComponent* component = findComponent();
    if(component == nullptr || message.player != GetOwningPlayerState()){
        return;
    }
    onPresentation(component->getPresentation());
}

void UDialogueScreenWidget::advance(){
    if(UDialogueComponent* component = findComponent()){
        component->requestAdvance();
    }
}

void UDialogueScreenWidget::chooseResponse(FName responseId){
    if(UDialogueComponent* component = findComponent()){
        component->requestChoose(responseId);
    }
}

bool UDialogueScreenWidget::NativeOnHandleBackAction(){
    if(UDialogueComponent* component = findComponent()){
        component->requestClose();
    }
    return true;
}
```

`NativeOnDeactivated` asks the host to close when the screen is really closed and the conversation is still open, so a local close by any path (`closeAction`, a Blueprint call of Request Close) cannot leave the host holding the player. Back still asks first and the screen closes when `Completed` arrives. `dialogueActive` stays true until `Completed` comes back, so the input mode returns the moment the host confirms.

`VERIFY`: `UScreenBaseWidget` constructor takes `const FObjectInitializer&` (it does); `GetOwningPlayerState()` is a `UUserWidget` function and returns the controller's PlayerState; `T_UI_Screen_Dialogue` is already declared and defined.

---

## Step 13 — A test NPC and dev commands

R16 does not exist, so nothing in the world can be talked to. This TEMPORARY actor stands in for `ANPC_Base` (delete it when R16 ships, like `TestInteractables`). It is the reference for what R16 must implement.

### 13.1 `ADialogueTestNpc`

```cpp
// Public/DialogueFramework/Testing/DialogueTestNpc.h (TEMPORARY, TEST ONLY)
// A cube you can talk to. Stands in for ANPC_Base (Doc R16) until it exists: it implements the Talk side of IBPI_Interactable and IBPI_DialogueNpc.
// DELETE this file and its .cpp when R16 lands. The interaction tag is a placeholder: no Interaction.Talk tag exists yet (question Q8).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractionCoreFramework/03Interfaces/BPI_Interactable.h"
#include "DialogueFramework/03Interfaces/BPI_DialogueNpc.h"
#include "DialogueTestNpc.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class THEAWAKEN_API ADialogueTestNpc : public AActor, public IBPI_Interactable, public IBPI_DialogueNpc{
    GENERATED_BODY()

public:
    ADialogueTestNpc();

    // Set in the level: the tree this NPC speaks. Empty = no Talk (barks only).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    TSoftObjectPtr<UDA_DialogueTree> tree;

    // Set a fixed id in the level (Doc02 19.3, designer-placed). PostActorCreated and PostEditImport give a new one.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    FGuid npcId;

    // Tests: untick to act as a dead NPC.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
    bool isAlive = true;

    virtual void PostActorCreated() override;
#if WITH_EDITOR
    virtual void PostEditImport() override;
#endif

    // ---- IBPI_Interactable: ALL nine functions ----
    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionKind getInteractionKind_Implementation() const override;
    virtual bool canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const override;
    virtual FS_InteractionPrompt getPrompt_Implementation(AActor* instigator) const override;
    virtual void interact_Implementation(AActor* instigator) override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
    virtual bool getNoise_Implementation(FS_InteractionNoise& noise) const override;
    virtual int32 getInteractionPriority_Implementation() const override;
    virtual bool isInteractableBy_Implementation(AActor* instigator) const override;

    // ---- IBPI_DialogueNpc ----
    virtual FGuid getNpcId_Implementation() const override;
    virtual TSoftObjectPtr<UDA_DialogueTree> getDialogueTree_Implementation() const override;
    virtual bool isNpcAlive_Implementation() const override;
    virtual APlayerState* getTalkingPlayer_Implementation() const override;
    virtual bool tryTakeTalkLock_Implementation(APlayerState* player) override;
    virtual void releaseTalkLock_Implementation(APlayerState* player) override;

    // Tests: kills the NPC the way R16 will (ends the conversation with NPCDied).
    UFUNCTION(BlueprintCallable, Category = "Dialogue")
    void killForTest();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UBoxComponent> box;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UStaticMeshComponent> cube;

private:
    // The lock (R11 3.2). Host only: not replicated, never saved.
    TWeakObjectPtr<APlayerState> talkingPlayer;

    // R16 must do the same in BeginPlay: hold the tree loaded (G12).
    UPROPERTY(Transient)
    TObjectPtr<UDA_DialogueTree> loadedTree;
};
```

```cpp
// Private/DialogueFramework/Testing/DialogueTestNpc.cpp (TEMPORARY, TEST ONLY)
#include "DialogueFramework/Testing/DialogueTestNpc.h"
#include "DialogueFramework/DialogueComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerState.h"
#include "UObject/ConstructorHelpers.h"

ADialogueTestNpc::ADialogueTestNpc(){
    bReplicates = true;
    box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
    SetRootComponent(box);
    box->SetBoxExtent(FVector(50.0f, 50.0f, 90.0f));
    // The focus sweep finds interactables on the Interaction channel: overlap every channel explicitly (same as TestInteractables).
    box->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    box->SetCollisionResponseToAllChannels(ECR_Overlap);

    cube = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cube"));
    cube->SetupAttachment(box);
    cube->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> cubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(cubeMesh.Succeeded()){
        cube->SetStaticMesh(cubeMesh.Object);
        cube->SetWorldScale3D(FVector(0.6f, 0.6f, 1.8f));
    }
}

void ADialogueTestNpc::PostActorCreated(){
    Super::PostActorCreated();
    if(!npcId.IsValid()){
        npcId = FGuid::NewGuid();
    }
}

#if WITH_EDITOR
void ADialogueTestNpc::PostEditImport(){
    Super::PostEditImport();
    npcId = FGuid::NewGuid();   // a pasted actor gets its own id
}
#endif

void ADialogueTestNpc::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()){
        loadedTree = tree.LoadSynchronous();   // G12
    }
}

// ---- IBPI_Interactable ----

FGameplayTag ADialogueTestNpc::getInteractionTag_Implementation() const{
    return T_Interaction_WorldObject;   // PLACEHOLDER: R16/B18 own a real Interaction.Talk tag (Q8)
}

E_InteractionKind ADialogueTestNpc::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

// Check 6 of B18 (the object's own say). It runs on the client for the prompt and on the host for the request.
bool ADialogueTestNpc::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    const UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue == nullptr){
        failReason = T_Interaction_FailReason_NotAllowedInState;
        return false;
    }
    return dialogue->canStartDialogue(this, failReason);
}

FS_InteractionPrompt ADialogueTestNpc::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Interaction.Test.Verb");     // PLACEHOLDER keys, like the other test actors
    prompt.objectName = TEXT("Interaction.Test.Object");
    return prompt;
}

// Runs on the host only, after the six checks passed (B18). The Talk interaction is a press that calls startDialogue.
void ADialogueTestNpc::interact_Implementation(AActor* instigator){
    UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(instigator);
    if(dialogue != nullptr){
        dialogue->startDialogue(this);
    }
}

E_InteractionLockPolicy ADialogueTestNpc::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;   // the dialogue lock (Busy) is its own: B18's lock must not double it
}

bool ADialogueTestNpc::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 ADialogueTestNpc::getInteractionPriority_Implementation() const{
    return 0;
}

bool ADialogueTestNpc::isInteractableBy_Implementation(AActor* instigator) const{
    return !tree.IsNull();   // no tree, no Talk option (R16 3.3)
}

// ---- IBPI_DialogueNpc ----

FGuid ADialogueTestNpc::getNpcId_Implementation() const{
    return npcId;
}

TSoftObjectPtr<UDA_DialogueTree> ADialogueTestNpc::getDialogueTree_Implementation() const{
    return tree;
}

bool ADialogueTestNpc::isNpcAlive_Implementation() const{
    return isAlive;
}

APlayerState* ADialogueTestNpc::getTalkingPlayer_Implementation() const{
    return HasAuthority() ? talkingPlayer.Get() : nullptr;
}

bool ADialogueTestNpc::tryTakeTalkLock_Implementation(APlayerState* player){
    if(!HasAuthority() || player == nullptr){
        return false;
    }
    if(talkingPlayer.IsValid() && talkingPlayer.Get() != player){
        return false;
    }
    talkingPlayer = player;
    return true;
}

void ADialogueTestNpc::releaseTalkLock_Implementation(APlayerState* player){
    if(talkingPlayer.Get() == player){
        talkingPlayer.Reset();
    }
}

void ADialogueTestNpc::killForTest(){
    isAlive = false;
    UDialogueComponent::endConversationOfNpc(this, E_DialogueEndReason::NPCDied);
}
```

### 13.2 Dev commands (non-shipping)

Same style as `CinematicCheatCommands.cpp`: they register straight with the console. All are **host commands**; one typed on a client is refused with a log line.

| Command | What it does |
|---|---|
| `Awaken.Dialogue.Start` | The local player starts a conversation with the nearest `ADialogueTestNpc` (calls `startDialogue`, logs the refusal tag). |
| `Awaken.Dialogue.Close` | Closes the local player's conversation (`ClosedByPlayer`). |
| `Awaken.Dialogue.Hunted <0\|1>` | Switches `FDialogueSeams::testForceHunted` (test T5). |
| `Awaken.Dialogue.Seen` | Logs how many nodes are in the seen set (test T10). |
| `Awaken.Dialogue.ClearSeen` | Empties the seen set. |
| `Awaken.Dialogue.Describe` | Logs the session: open, NPC, node, tag present, cooldown left. |

```cpp
// Private/DialogueFramework/DevTools/DialogueDevCommands.cpp
// Non-shipping dev commands (Doc B22: Awaken.Dialogue.*). They register straight with the console, like CinematicCheatCommands.cpp.
// Delete this file to remove them.
#include "DialogueFramework/DialogueComponent.h"

#if !UE_BUILD_SHIPPING

#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/Testing/DialogueTestNpc.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace{
    // Doc B22 3.2: a Host command typed on a client is refused with a log line.
    bool refusedOnClient(const UWorld* world, const TCHAR* command){
        if(world != nullptr && world->GetNetMode() == NM_Client){
            UE_LOG(LogAwakenDialogue, Warning, TEXT("%s is a host command: refused on a client"), command);
            return true;
        }
        return false;
    }

    UDialogueComponent* localDialogue(UWorld* world){
        APlayerController* controller = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        return UDialogueComponent::findForPlayer(controller);
    }

    FAutoConsoleCommandWithWorldAndArgs cmdStart(TEXT("Awaken.Dialogue.Start"),
        TEXT("Awaken.Dialogue.Start. Host. The first player starts a conversation with the nearest test NPC and logs the result."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Start"))){
                return;
            }
            UDialogueComponent* dialogue = localDialogue(world);
            APlayerController* controller = world->GetFirstPlayerController();
            APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
            if(dialogue == nullptr || pawn == nullptr){
                UE_LOG(LogAwakenDialogue, Warning, TEXT("Awaken.Dialogue.Start: no player"));
                return;
            }
            ADialogueTestNpc* nearest = nullptr;
            float nearestDistance = TNumericLimits<float>::Max();
            for(TActorIterator<ADialogueTestNpc> iterator(world); iterator; ++iterator){
                const float distance = FVector::Dist(iterator->GetActorLocation(), pawn->GetActorLocation());
                if(distance < nearestDistance){
                    nearestDistance = distance;
                    nearest = *iterator;
                }
            }
            if(nearest == nullptr){
                UE_LOG(LogAwakenDialogue, Warning, TEXT("Awaken.Dialogue.Start: no ADialogueTestNpc in the level"));
                return;
            }
            const FS_DialogueResult result = dialogue->startDialogue(nearest);
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Start -> %s %s"), result.success ? TEXT("started") : TEXT("refused"), *result.failReason.ToString());
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClose(TEXT("Awaken.Dialogue.Close"),
        TEXT("Awaken.Dialogue.Close. Host. Closes the first player's conversation (ClosedByPlayer)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Close"))){
                return;
            }
            if(UDialogueComponent* dialogue = localDialogue(world)){
                dialogue->closeDialogue(E_DialogueEndReason::ClosedByPlayer);
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdHunted(TEXT("Awaken.Dialogue.Hunted"),
        TEXT("Awaken.Dialogue.Hunted <0|1>. Pretends an enemy is aware of every player, so Talk is refused with EnemyAware."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            FDialogueSeams::testForceHunted = args.Num() > 0 && args[0] == TEXT("1");
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Hunted = %d"), FDialogueSeams::testForceHunted ? 1 : 0);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdSeen(TEXT("Awaken.Dialogue.Seen"),
        TEXT("Awaken.Dialogue.Seen. Host. Logs how many nodes the seen set holds."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.Seen"))){
                return;
            }
            const UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(world);
            UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Seen: %d nodes"), seen != nullptr ? seen->countSeen() : -1);
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdClearSeen(TEXT("Awaken.Dialogue.ClearSeen"),
        TEXT("Awaken.Dialogue.ClearSeen. Host. Empties the seen set."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            if(refusedOnClient(world, TEXT("Awaken.Dialogue.ClearSeen"))){
                return;
            }
            if(UDialogueSaveParticipant* seen = UDialogueSaveParticipant::find(world)){
                seen->clear();
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs cmdDescribe(TEXT("Awaken.Dialogue.Describe"),
        TEXT("Awaken.Dialogue.Describe. Logs the first player's dialogue state on this machine."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
            const UDialogueComponent* dialogue = localDialogue(world);
            if(dialogue == nullptr){
                UE_LOG(LogAwakenDialogue, Log, TEXT("Awaken.Dialogue.Describe: no component"));
                return;
            }
            const FS_DialoguePresentation presentation = dialogue->getPresentation();
            APlayerController* controller = world->GetFirstPlayerController();
            UE_LOG(LogAwakenDialogue, Log, TEXT("talking=%d tagOnPlayer=%d node=%s"), dialogue->isTalking() ? 1 : 0,
                UDialogueComponent::isPlayerTalking(controller != nullptr ? controller->PlayerState : nullptr) ? 1 : 0, *presentation.nodeId.ToString());
        }));
}

#endif
```

---

## Step 14 — Editor setup (no code)

### 14.1 Asset Manager

Project Settings → Game → Asset Manager → Primary Asset Types to Scan → add: Primary Asset Type `DialogueTree`, Asset Base Class `DA_DialogueTree`, Directory `/Game/Dialogue/Trees`, Has Blueprint Classes off. (Without this the data check does not scan the trees.)

### 14.2 The String Table route

R10 3.2 names `ST_Dialogue`. Create the String Table asset `ST_Dialogue`, then in the Localization settings asset (`DA_LocalizationSettings`) add a route: key root `Dialogue` → `ST_Dialogue`. Add the keys of the test tree (14.5). The validator reads the **default language** text, so every key needs English text.

### 14.3 Refusal text for the four Talk reasons

Doc R10 3.9: one `DT_ReasonText` row per refusal tag, one `ST_Reasons` key per row. The tags exist already (Interaction Core); the rows may not. Suggested keys and English text (the last part of the key matches the tag):

| Tag | Key | English text |
|---|---|---|
| `Interaction.FailReason.HostOnly` | `Reason.Interaction.HostOnly` | Only the host can talk to this person. |
| `Interaction.FailReason.Busy` | `Reason.Interaction.Busy` | This person is busy. |
| `Interaction.FailReason.EnemyAware` | `Reason.Interaction.EnemyAware` | You cannot talk while an enemy is hunting you. |
| `Interaction.FailReason.Cooldown` | `Reason.Interaction.Cooldown` | Wait a moment before talking again. |

(The wording is placeholder; R11 3.3a says only what each line must mean.)

### 14.4 The screen Blueprint

1. Create `W_Dialogue`, parent class **DialogueScreenWidget**. Screen tag, input mode and Back behaviour are set by the C++ constructor; leave them.
2. Layout: a speaker name, one text block for the line, a vertical box for the responses, and a "continue" hint.
3. Event Graph → **On Presentation** (the event this guide declares): resolve `Text Key` with the Localization service **Get Text** node, set the text block. Clear the response box; for each entry in `Responses` add a button whose label is **Get Text** of its `Text Key` and whose click calls **Choose Response** with its `Response Id`. If `Responses` is empty, make the whole screen (or a "continue" button) call **Advance**.
4. `Has Last Press` true: show "end" instead of "continue".
5. `DA_UIScreenRegistry`: add a row for `UI.Screen.Dialogue` → `W_Dialogue`.
6. `DA_UIConfig`: the **Dialogue** input mode must use a mapping context set with **no** move, look, jump, sprint, attack or interact actions: only advance (the interact action or a click), choose (click) and Back (B17 3.3, designer-approved Index A112). This is the only thing that stops a player walking away until Doc R07 reads the tag (see Q9).

### 14.5 A test tree

Create `DA_Dialogue_Test` (Misc → Data Asset → `DA_DialogueTree`): `treeId = Test`, `whoCanTalk = Anyone`, `entryNodeId = Hello`.

| nodeId | speaker | textKey | responses / next | unlock |
|---|---|---|---|---|
| `Hello` | Npc | `Dialogue.Test.Hello` | `AskTeach` (`Dialogue.Test.Hello.AskTeach`) → `Teach`; `Goodbye` (`Dialogue.Test.Hello.Goodbye`) → *none (ends)* | |
| `Teach` | Npc | `Dialogue.Test.Teach` | next: `Last` | any leaf tag that exists below `Progression.Blueprint` or `Progression.Discovery` (take one the Progression tests use; `Awaken.Unlock.Grant` lists the result) |
| `Last` | Npc | `Dialogue.Test.Last` | none (one press ends) | |

Add the five keys to `ST_Dialogue` with any English text. Save: **the asset must show no validation error** (Tools → Data Validation). Then create `DA_Dialogue_TestHostOnly` the same way with `treeId = TestHost`, `whoCanTalk = HostOnly` (keys `Dialogue.TestHost.Hello`, one node, no responses; the node is a last line).

### 14.6 The test map

Place an `ADialogueTestNpc` (search "Dialogue Test Npc") in the level, set `tree = DA_Dialogue_Test`. Place a second one with the HostOnly tree. Check the Interaction settings: the Interaction collision channel must be **overlapped** by the cube's box (the test actor does it in C++). Open `GS_Awaken…` and confirm the **DialogueSave** component is listed.

---

## Step 15 — Tests

### 15.1 Automation tests (tier 1, no world)

`Automation RunTests Awaken.Dialogue`. They call the same pure functions the component calls.

```cpp
// Private/DialogueFramework/Tests/DialogueFrameworkTests.cpp
// Run: Automation RunTests Awaken.Dialogue
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/DialogueRules.h"
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueTreeValidator.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "UObject/Package.h"

namespace{
    FS_DialogueNode makeNode(FName id, FName textKey, FName next = NAME_None){
        FS_DialogueNode node;
        node.nodeId = id;
        node.textKey = textKey;
        node.nextNodeId = next;
        return node;
    }

    FS_DialogueResponse makeResponse(FName id, FName target){
        FS_DialogueResponse response;
        response.responseId = id;
        response.textKey = FName(TEXT("Dialogue.T.R"));
        response.targetNodeId = target;
        return response;
    }

    UDA_DialogueTree* makeTree(){
        UDA_DialogueTree* tree = NewObject<UDA_DialogueTree>(GetTransientPackage());
        tree->treeId = TEXT("T");
        return tree;
    }

    int32 countOf(const TArray<FDialogueFinding>& findings, bool isError){
        int32 total = 0;
        for(const FDialogueFinding& finding : findings){
            if(finding.isError == isError){
                total++;
            }
        }
        return total;
    }

    TArray<FDialogueFinding> validateTree(const UDA_DialogueTree& tree, int32 maxNodes = 200, bool tagsAreGrantable = true){
        TArray<FDialogueFinding> findings;
        const TFunction<bool(FName)> keyExists = [](FName key){
            return true;   // every key has text: the String Table is not under test here
        };
        const TFunction<bool(const FGameplayTag&)> isGrantable = [tagsAreGrantable](const FGameplayTag& tag){
            return tagsAreGrantable;   // Progression's real rule is tested below, on its own
        };
        const TFunction<bool(const FGameplayTag&, FName&)> noVoiceCheck;
        FDialogueTreeValidator::validate(tree, maxNodes, keyExists, isGrantable, noVoiceCheck, findings);
        return findings;
    }

    bool isTag(const FGameplayTag& actual, const FNativeGameplayTag& expected){
        return actual == expected.GetTag();
    }
}

// ---- The start checks: fixed order, first failure wins, each check gives its own tag (3.3a) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueStartChecksTest, "Awaken.Dialogue.StartChecks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueStartChecksTest::RunTest(const FString& parameters){
    FGameplayTag reason;
    FDialogueStartProbe empty;
    TestTrue(TEXT("a probe with nothing set passes"), FDialogueRules::validateStart(empty, reason));

    auto failing = [](){
        return false;
    };
    {
        FDialogueStartProbe probe;
        probe.hasTreeAndAlive = failing;
        TestFalse(TEXT("no tree or dead refuses"), FDialogueRules::validateStart(probe, reason));
        TestTrue(TEXT("with NotAllowedInState"), isTag(reason, T_Interaction_FailReason_NotAllowedInState));
    }
    {
        FDialogueStartProbe probe;
        probe.whoAllows = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a guest at a HostOnly tree gives HostOnly"), isTag(reason, T_Interaction_FailReason_HostOnly));
    }
    {
        FDialogueStartProbe probe;
        probe.lockFree = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a held lock gives Busy"), isTag(reason, T_Interaction_FailReason_Busy));
    }
    {
        FDialogueStartProbe probe;
        probe.playerStateAllows = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a Downed, scene-locked or talking player gives NotAllowedInState"), isTag(reason, T_Interaction_FailReason_NotAllowedInState));
    }
    {
        FDialogueStartProbe probe;
        probe.notHunted = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a hunted player gives EnemyAware"), isTag(reason, T_Interaction_FailReason_EnemyAware));
    }
    {
        FDialogueStartProbe probe;
        probe.cooldownPassed = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a cooldown gives Cooldown"), isTag(reason, T_Interaction_FailReason_Cooldown));
    }
    {
        FDialogueStartProbe probe;
        probe.handsFree = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a carried item gives HandsFull"), isTag(reason, T_Interaction_FailReason_HandsFull));
    }
    {
        // Order: Busy comes before Cooldown. And the later check is never evaluated after a failure (lazy).
        int32 cooldownCalls = 0;
        FDialogueStartProbe probe;
        probe.lockFree = failing;
        probe.cooldownPassed = [&cooldownCalls](){
            cooldownCalls++;
            return false;
        };
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("first failure wins: Busy before Cooldown"), isTag(reason, T_Interaction_FailReason_Busy));
        TestEqual(TEXT("a check after the failure is not evaluated"), cooldownCalls, 0);
    }
    return true;
}

// ---- Who, cooldown: inclusive limits (Doc02 19.9) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueLimitsTest, "Awaken.Dialogue.Limits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueLimitsTest::RunTest(const FString& parameters){
    TestTrue(TEXT("Anyone allows a guest"), FDialogueRules::whoAllows(E_DialogueWho::Anyone, false));
    TestFalse(TEXT("HostOnly refuses a guest"), FDialogueRules::whoAllows(E_DialogueWho::HostOnly, false));
    TestTrue(TEXT("HostOnly allows the host"), FDialogueRules::whoAllows(E_DialogueWho::HostOnly, true));

    TestTrue(TEXT("exactly the cooldown later is allowed"), FDialogueRules::isCooldownOver(10.0, 5.0, 5.0f));
    TestFalse(TEXT("one millisecond earlier is not"), FDialogueRules::isCooldownOver(9.999, 5.0, 5.0f));
    TestTrue(TEXT("no earlier conversation means no cooldown"), FDialogueRules::isCooldownOver(1.0, -1.0e9, 5.0f));
    return true;
}

// ---- Steps: last line rule, responses, hubs (3.4) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueStepsTest, "Awaken.Dialogue.Steps", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueStepsTest::RunTest(const FString& parameters){
    FName next;
    const FS_DialogueNode empty = makeNode(TEXT("E"), NAME_None);
    TestTrue(TEXT("no line, no voice, no responses, no next is an end node"), FDialogueRules::isEndNode(empty));

    const FS_DialogueNode lastLine = makeNode(TEXT("L"), TEXT("Dialogue.T.L"));
    TestFalse(TEXT("a node with a line is never an end node: a last line is never skipped"), FDialogueRules::isEndNode(lastLine));
    TestTrue(TEXT("it has a last press"), FDialogueRules::hasLastPress(lastLine));
    TestTrue(TEXT("one press ends it"), FDialogueRules::resolveAdvance(lastLine, next) == E_DialogueStepKind::End);

    const FS_DialogueNode chain = makeNode(TEXT("A"), TEXT("Dialogue.T.A"), TEXT("B"));
    TestTrue(TEXT("a next node shows it"), FDialogueRules::resolveAdvance(chain, next) == E_DialogueStepKind::ShowNode && next == TEXT("B"));
    TestFalse(TEXT("a node with a next node has no last press"), FDialogueRules::hasLastPress(chain));

    FS_DialogueNode choice = makeNode(TEXT("C"), TEXT("Dialogue.T.C"));
    choice.responses.Add(makeResponse(TEXT("Go"), TEXT("B")));
    choice.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    TestTrue(TEXT("a press on a node with responses is invalid: the player must choose"), FDialogueRules::resolveAdvance(choice, next) == E_DialogueStepKind::Invalid);
    TestTrue(TEXT("a response shows its target"), FDialogueRules::resolveChoice(choice, TEXT("Go"), next) == E_DialogueStepKind::ShowNode && next == TEXT("B"));
    TestTrue(TEXT("a response with no target ends"), FDialogueRules::resolveChoice(choice, TEXT("Bye"), next) == E_DialogueStepKind::End);
    TestTrue(TEXT("an unknown response id is invalid (the host refuses it)"), FDialogueRules::resolveChoice(choice, TEXT("Nope"), next) == E_DialogueStepKind::Invalid);

    const FS_DialoguePresentation view = FDialogueRules::buildPresentation(TEXT("T"), FGuid::NewGuid(), choice);
    TestTrue(TEXT("the snapshot is open and carries both responses"), view.isOpen && view.responses.Num() == 2 && !view.hasLastPress);
    return true;
}

// ---- The tree validator (3.10) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueValidatorTest, "Awaken.Dialogue.Validator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueValidatorTest::RunTest(const FString& parameters){
    // A good tree: Hello -> (Teach -> Last) or end. No errors, no warnings.
    UDA_DialogueTree* good = makeTree();
    good->entryNodeId = TEXT("Hello");
    FS_DialogueNode hello = makeNode(TEXT("Hello"), TEXT("Dialogue.T.Hello"));
    hello.responses.Add(makeResponse(TEXT("Teach"), TEXT("Last")));
    hello.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    good->nodes.Add(hello);
    good->nodes.Add(makeNode(TEXT("Last"), TEXT("Dialogue.T.Last")));
    const TArray<FDialogueFinding> goodFindings = validateTree(*good);
    TestEqual(TEXT("a good tree has no errors"), countOf(goodFindings, true), 0);
    TestEqual(TEXT("and no warnings"), countOf(goodFindings, false), 0);

    // Duplicate node id.
    UDA_DialogueTree* duplicate = makeTree();
    duplicate->entryNodeId = TEXT("A");
    duplicate->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A")));
    duplicate->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A2")));
    TestTrue(TEXT("a duplicate nodeId is an error"), countOf(validateTree(*duplicate), true) > 0);

    // A response that points to a node that does not exist.
    UDA_DialogueTree* missing = makeTree();
    missing->entryNodeId = TEXT("A");
    FS_DialogueNode a = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    a.responses.Add(makeResponse(TEXT("Go"), TEXT("Ghost")));
    missing->nodes.Add(a);
    TestTrue(TEXT("a target that does not exist is an error"), countOf(validateTree(*missing), true) > 0);

    // A hub that can never finish: A <-> B, no end.
    UDA_DialogueTree* hub = makeTree();
    hub->entryNodeId = TEXT("A");
    FS_DialogueNode hubA = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    hubA.responses.Add(makeResponse(TEXT("ToB"), TEXT("B")));
    FS_DialogueNode hubB = makeNode(TEXT("B"), TEXT("Dialogue.T.B"));
    hubB.responses.Add(makeResponse(TEXT("ToA"), TEXT("A")));
    hub->nodes.Add(hubA);
    hub->nodes.Add(hubB);
    TestTrue(TEXT("a hub with no path to an end is an error"), countOf(validateTree(*hub), true) >= 2);
    // The same hub with one response that ends is fine.
    hubB.responses.Add(makeResponse(TEXT("Leave"), NAME_None));
    hub->nodes[1] = hubB;
    TestEqual(TEXT("one ending response fixes the hub"), countOf(validateTree(*hub), true), 0);

    // A Story tag on a tree that is not HostOnly.
    UDA_DialogueTree* story = makeTree();
    story->entryNodeId = TEXT("A");
    FS_DialogueNode storyNode = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    storyNode.onReachedUnlockTag = T_Progression_Story_Complete.GetTag();
    story->nodes.Add(storyNode);
    TestTrue(TEXT("a Story grant on an Anyone tree is an error"), countOf(validateTree(*story), true) > 0);
    story->whoCanTalk = E_DialogueWho::HostOnly;
    TestEqual(TEXT("the same tree HostOnly is fine"), countOf(validateTree(*story), true), 0);

    // A tag Progression refuses at runtime is an error even when it sits below Progression (F3).
    TestTrue(TEXT("a tag Progression cannot grant is an error"), countOf(validateTree(*story, 200, false), true) > 0);

    // The real rule, so the callback and the host cannot drift apart.
    TestFalse(TEXT("a root is not grantable"), UProgressionComponent::isGrantableTag(T_Progression_Story.GetTag()));
    TestTrue(TEXT("a Story leaf is grantable"), UProgressionComponent::isGrantableTag(T_Progression_Story_Complete.GetTag()));
    TestFalse(TEXT("an unset tag is not grantable"), UProgressionComponent::isGrantableTag(FGameplayTag()));

    // An empty text key on a node that has responses (only an end node may have none).
    UDA_DialogueTree* noKey = makeTree();
    noKey->entryNodeId = TEXT("A");
    FS_DialogueNode noKeyNode = makeNode(TEXT("A"), NAME_None);
    noKeyNode.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    noKey->nodes.Add(noKeyNode);
    TestTrue(TEXT("an empty key on a node with responses is an error"), countOf(validateTree(*noKey), true) > 0);

    // Too many nodes (a data value).
    TestTrue(TEXT("more nodes than the limit is an error"), countOf(validateTree(*good, 1), true) > 0);

    // Warnings only: an unreachable node, and an entry node that is an end node.
    UDA_DialogueTree* island = makeTree();
    island->entryNodeId = TEXT("A");
    island->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A")));
    island->nodes.Add(makeNode(TEXT("Island"), TEXT("Dialogue.T.Island")));
    const TArray<FDialogueFinding> islandFindings = validateTree(*island);
    TestEqual(TEXT("an unreachable node is no error"), countOf(islandFindings, true), 0);
    TestEqual(TEXT("it is one warning"), countOf(islandFindings, false), 1);
    return true;
}

// ---- Every end cause has its own valid tag (3.6) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueEndReasonTagsTest, "Awaken.Dialogue.EndReasonTags", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueEndReasonTagsTest::RunTest(const FString& parameters){
    TSet<FGameplayTag> seen;
    const int32 lastValue = static_cast<int32>(E_DialogueEndReason::SceneTookNPC);   // keep this the LAST enum value
    for(int32 value = 0; value <= lastValue; value++){
        const FGameplayTag tag = UDialogueComponent::endReasonTag(static_cast<E_DialogueEndReason>(value));
        TestTrue(FString::Printf(TEXT("end cause %d has a valid tag"), value), tag.IsValid());
        TestFalse(FString::Printf(TEXT("end cause %d has its own tag"), value), seen.Contains(tag));
        seen.Add(tag);
    }
    TestEqual(TEXT("nine causes, nine tags"), seen.Num(), 9);
    return true;
}

// ---- The seen set: new, again, snapshot, restore, order (3.8) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueSeenSetTest, "Awaken.Dialogue.SeenSet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueSeenSetTest::RunTest(const FString& parameters){
    UDialogueSaveParticipant* seen = NewObject<UDialogueSaveParticipant>(GetTransientPackage());
    const FGuid npcA = FGuid::NewGuid();
    const FGuid npcB = FGuid::NewGuid();

    TestTrue(TEXT("a new node is new"), seen->markSeen(npcA, TEXT("Hello")));
    TestFalse(TEXT("the same node again is not new"), seen->markSeen(npcA, TEXT("Hello")));
    TestTrue(TEXT("the same node of another NPC is new (the key is NPC id plus node id)"), seen->markSeen(npcB, TEXT("Hello")));
    TestFalse(TEXT("an invalid id is refused"), seen->markSeen(FGuid(), TEXT("Hello")));
    TestFalse(TEXT("an empty node name is refused"), seen->markSeen(npcA, NAME_None));
    TestEqual(TEXT("two nodes in the set"), seen->countSeen(), 2);

    const FS_DialogueSeenSaveRecord record = seen->getSnapshot();
    TestEqual(TEXT("the snapshot holds two NPCs"), record.entries.Num(), 2);
    TestTrue(TEXT("two snapshots of the same state are identical (sorted)"), seen->getSnapshot().entries[0].npcId == record.entries[0].npcId);

    UDialogueSaveParticipant* loaded = NewObject<UDialogueSaveParticipant>(GetTransientPackage());
    loaded->markSeen(FGuid::NewGuid(), TEXT("Old"));
    loaded->restore(record);
    TestTrue(TEXT("restore replaces the set"), loaded->hasSeen(npcA, TEXT("Hello")) && loaded->hasSeen(npcB, TEXT("Hello")) && loaded->countSeen() == 2);

    seen->clear();
    TestEqual(TEXT("clear empties it"), seen->countSeen(), 0);
    return true;
}

#endif
```

`VERIFY` while compiling this file: `NewObject<UDialogueSaveParticipant>(GetTransientPackage())` makes a component with no owner, which is fine because the tests only call the store functions. `T_Progression_Story_Complete` exists (declared in `T_ProgressionFramework.h`). If the "a hub with no path" count assertion (`>= 2`) is off by one on your data, print the findings: both hub nodes must be reported.

### 15.2 Manual tests (tier 2): listen server with one client

Setup: Step 14.6 map, play as **listen server with 1 client** (the host is player 1, the client player 2). Use the dev commands of 13.2 for what no input does yet. Pass criteria are exact; write the result in the Developer Notes.

| # | Do | Expect |
|---|---|---|
| T1 | Host looks at the NPC and presses interact. | Dialogue screen opens with the `Hello` text and two responses. `Awaken.Dialogue.Describe` shows `talking=1 tagOnPlayer=1`. |
| T2 | Pick "AskTeach", then press continue on `Teach`, then on `Last`. | The screen shows `Teach`, then `Last`; the press on `Last` closes the screen (last press, never skipped). `tagOnPlayer=0`. Log: `ended: Dialogue.EndReason.Completed`. |
| T3 | Talk again, pick "Goodbye". | The conversation ends at once (end response). |
| T4 | **Client** presses interact on the HostOnly NPC. | Refused, the reason line says only the host can talk. No screen. Then the **host** talks to it: works. |
| T5 | `Awaken.Dialogue.Hunted 1`, press interact. | Refused with the EnemyAware line. `Hunted 0`: works again. |
| T6 | Host starts talking and leaves the screen open. **Client** presses interact on the same NPC. | Client refused with Busy; host's conversation unchanged. Host closes it. The client can now talk. |
| T7 | In T1, watch the log of **both** machines. | One `Dialogue.NodeReached` per node on the host machine, and (for a client talker) one on the client machine. No duplicates for the host's own conversation. |
| T8 | While the host talks, apply damage with the Combat dev test (any source, including a fall). | Refused, health unchanged (the Combat and Stats guards already read the tag). After the conversation damage works again. |
| T9 | While the **client** talks, on the host run `Awaken.Dialogue.Describe`; on the client too. | The tag is present on both machines (`tagOnPlayer=1`): the loose tag replicates. The client cannot move (input mode only, see Q9). |
| T10 | Run T2 once, then `Awaken.Dialogue.Seen`, then talk again through `Teach`. | After T2 the count is **1** (`Teach`, the only node with an unlock; `Hello` and `Last` are not recorded, G3). The unlock was granted the first time; the second visit logs nothing new and grants nothing. |
| T11 | After T10 save, quit to the menu, load that slot. `Awaken.Dialogue.Seen`. Also load a slot saved **before** this guide. | Count is the same as before the save. The old slot loads with no `World restore step 12b FAILED` line. |
| T12 | The client talks; kill the client application. | Host log: `conversation ended: Dialogue.EndReason.PlayerLeft`. The host can talk to that NPC immediately. |
| T13 | Set `idleSeconds` to 10. Open a conversation and do nothing. | After 10 s the conversation ends (`Idle`). Each press restarts the clock: pressing every 8 s keeps it open. |
| T14 | Single player. Set `idleSeconds` to 20, open a conversation, open the Settings page of the tablet (the pause) for 40 s, close it. | The conversation is still open (the pause froze the idle clock). Then wait 20 s: it ends. |
| T15 | Set `maxConversationSeconds` to 15 and `idleSeconds` to 100. Keep pressing. | Ends with `TimedOut` at 15 s whatever the presses. |
| T16 | Open a conversation, then call `killForTest` on the NPC (Blueprint or a button). | Ends with `NPCDied`; nothing is granted for steps not reached. |
| T17 | Finish a conversation, press interact again within 5 s, then after 5 s. | Cooldown line first; works after. (Cooldown is real time: it also runs while the pause menu is open.) |
| T18 | Pick up a carry item (Carry dev command), press interact on the NPC. | Refused with HandsFull. Drop it: works. |
| T19 | Open a conversation and press Back. | `ClosedByPlayer`; nothing after the current node happens (a node with a grant that was not reached grants nothing). |
| T20 | Make `Teach` grant a tag that is refused (a Story tag in a HostOnly tree on Peaceful, or a tag whose prerequisite is missing). | The conversation goes on; log shows `grant … refused`; `Awaken.Dialogue.Seen` does **not** count that node (G3). |
| T21 | Make a node point to a missing node and choose that response. (The validator reports this as an **error**; save the asset anyway for this test: Data Validation does not block saving, it blocks the cook.) | Ends with `FailedStep`, error log names the node, **nothing** from that step was granted. |
| T22 | Open a conversation, then start a travel or a load (`GameFlow.LoadStarted`). | The screen closes, the input mode returns, the NPC is free again (`SessionEnded`). |
| T23 | Open a conversation, then destroy the NPC (`DestroyAll DialogueTestNpc` in the console, `VERIFY`, or a debug key that calls Destroy Actor). | Ends at once with `NPCDied`. The screen closes, the input mode returns, `Dialogue.State.Active` is gone. The log has a Warning "left the world with the conversation open". |
| T24 | Remove the `UI.Screen.Dialogue` row from `DA_UIScreenRegistry`, then Talk to the NPC. Put the row back afterwards. | An Error from `LogAwakenUI`. The player keeps normal input (never Dialogue mode). The conversation closes within a moment (`ClosedByPlayer`) instead of at the idle time. |
| T25 | Set `closeAction` on `W_Dialogue` to the interact action (or call Request Close from a button), open a conversation and press it. | The host ends it with `ClosedByPlayer`. The screen closes when `Completed` arrives, the input mode returns, the NPC is free. Nothing stays held. |
| T26 | Only if some other Screen-layer screen can be opened while a conversation is open: open it. Then close it. | The dialogue screen is covered, **not** closed: the conversation stays open and the screen shows the same node again when it is uncovered. (`isScreenOpen` stays true while it is covered.) If no such screen can be opened, skip this test. |

---

## Step 16 — Hand-offs to the frameworks that are not built

Paste these into the guide of each owner. They are the exact contracts this guide assumes.

**Doc R16 (NPC base actor).** (1) `ANPC_Base` implements `IBPI_DialogueNpc` (Step 9.1). The lock is `TWeakObjectPtr<APlayerState> talkingPlayer`, host only, not replicated, not saved. (2) The Talk interaction: `canInteract` = `UDialogueComponent::findForPlayer(instigator)->canStartDialogue(this, failReason)`; `interact` = `…->startDialogue(this)`; `isInteractableBy` false when `getDialogueTree()` is empty. Lock policy `None` (the dialogue lock is its own). (3) In `BeginPlay` on the host, `LoadSynchronous()` the tree and keep it in a `UPROPERTY` (G12). (4) While the lock is held the NPC must not despawn or stream out (Doc02 18.1). (5) When the NPC dies, call `UDialogueComponent::endConversationOfNpc(this, E_DialogueEndReason::NPCDied)` **before** the death cleanup. If R16 forgets, the component still ends the conversation when the NPC leaves the world (`OnEndPlay`) and logs a Warning naming the NPC; a Warning in the log means R16 skipped the call. (6) R16 3.3 calls the function `BeginDialogue`; R11 names it `StartDialogue` (code: `startDialogue`). Correct R16. (7) R16 must own the `Interaction.Talk` tag (Q8).

**Doc B12 (AI).** Replace the body of `FDialogueSeams::isPlayerHunted` with `IsPlayerHunted` (B12 3.22, any distance). Remove `testForceHunted` only if you also remove the dev command.

**Doc R09 (Audio).** Listen to `Dialogue.NodeReached` (the talking player's machine) and read the voice tag from `UDialogueComponent::getPresentation().voiceLineTag`. Supply the single-line pool check to `UDA_DialogueTree::IsDataValid` (the `voiceLineKeyOf` function). Raise `Audio.Voice.Ended` with the result (item 116) — it does **not** advance the conversation.

**Doc B21 / R09 (the NPCVoice event).** Blocked by Q6.

**Doc B20 (Session).** Replace the `AAwakenGameMode::Logout` call (Step 12.1) with a `Session.PlayerLeft` listener that calls `closeDialogue(PlayerLeft)`.

**Doc R17 (Cinematic).** When a scene lists an NPC: `UDialogueComponent::endConversationOfNpc(npc, E_DialogueEndReason::SceneTookNPC)`, and while the scene owns the NPC the Talk is refused with `Busy`. The "player is in a scene" start check is already wired (`isPlayerInScene`).

**Doc B15 (Area triggers).** A dialogue started by a volume calls `UDialogueComponent::findForPlayer(pawn)->startDialogue(npc)` after the grant (B15 3.2 "grant first, then ask for the presentation"). If the result is a refusal the request waits (S6-F05). The comment "Step 12 adds the optional dialogue or scene here" in `AreaTriggerVolume.cpp` is the place.

**Doc R07 (Character / locomotion).** Lock locomotion while `UDialogueComponent::isPlayerTalking(playerState)` is true (the replicated tag). See Q9.

**Docs R03, R08, R04, R12 (already done in your code).** I checked: `CombatComponentDamage.cpp` and `AS_CoreVitals.cpp` refuse health loss while the tag is set; `GA_Dodge`, `GA_Sprint`, `GA_Block`, `GA_Reload` block activation on it; `CombatComponent` refuses an attack; `AAwakenPlayerState` listens to the tag. R12's `canRegisterToSleep` still has the comment "Dialogue adds its own check" and does not read the tag: see Q10.

---

## Open points and questions for the designer

**Questions that block nothing built today but need an answer:**

| # | Question | Recommendation |
|---|---|---|
| Q1 | **Idle time, cooldown and node limit are not decided** (R11 gives only "10 minutes" as a recommended maximum). The guide ships idle 120 s, cooldown 5 s, 200 nodes as test values. | Keep as test values until a play test; they are data. |
| Q2 | **Seen set content. Decided in v2:** only nodes that carry an unlock tag are recorded (R11 3.8: the set exists so a granting node does not grant twice, and is "for grants only"). Today Progression already refuses a second grant (`AlreadyUnlocked`), so the set changes no outcome; it is kept because R11 3.8 and R13's coverage table name it, and in case an unlock can ever be taken away. | Amend R11 3.8's first bullet from "reached nodes" to "granting nodes reached". |
| Q3 | **A refused grant (not `AlreadyUnlocked`) is not marked seen** (G3), so a later visit can still grant. R11 says only "does nothing". | Approve G3. |
| Q4 | **Key of the seen set is NPCId + NodeID.** If one NPC ever gets two trees with the same node id, they collide. | Keep NodeIDs unique per NPC, or add the tree id to the key before the first save format ships. |
| Q5 | **A player who becomes Downed, Restrained or Dead while talking has no end cause.** 3.5 says health loss is refused with no exceptions, but a kill volume, a void fall or a dev kill can still remove the pawn. The conversation would stay open until Idle. | Add a tenth end cause (for example `PlayerStateChanged`) and end the conversation when the PlayerState life state leaves Healthy. Needs a decision because the enum is closed. |
| Q6 | **The NPCVoice cosmetic event cannot carry the voice tag.** `FS_CosmeticEvent` has four fields (tag, location, instigator GUID, magnitude); R11 3.9 says the event carries "the NPC and the voice line tag". | Either amend Doc02 19.2 (a fifth field, gap G4 of B21), or send the NPC id only and let the receiving machine ask the NPC for its current voice tag. Dormant until voice ships. |
| Q7 | **R11 4 lists two enums; the node needs a speaker type** (G10) and the missing items of section 9 (rules, validator, settings, seams, participant, screen base). | Approve and amend R11 section 4 and section 9. |
| Q8 | ~~No Talk interaction tag exists.~~ **Closed Dec 18, 2026 (code):** `Interaction.Talk` (`T_Interaction_Talk`) is declared in B11's `T_InteractionFrameworkExtension`, and `ANPC_Base` returns it. | |
| Q9 | **Nothing in code stops a talking player from walking away except the UI input mode.** `AwakenMovementComponent` and `AwakenCharacterMovementComponent` do not read `Dialogue.State.Active`; R07 owns the lock (R11 3.5). A modified client could still move. | R07 reads the replicated tag and zeroes movement on the host. Until then the Dialogue input-mode mapping context must contain no movement action (Step 14.4). |
| Q10 | **Group sleep.** R11 3.5 says a talking player counts as awake and cannot register for sleep because interaction input is not read. `canRegisterToSleep` has a comment about it but does not read the tag. | One line: return false while `UDialogueComponent::isPlayerTalking(this)`. Not my framework, so not changed. |
| Q11 | **The PROPOSED part of D5** (refuse a conversation while the player is burning or submerged, `NotAllowedInState`) is not implemented: no burning or submerged player state exists in code yet. | Add the check to `playerStateAllows` when B03/B14 expose the states. |
| Q12 | **Two Talk requests in the same moment.** R11 says "in the order they reach the host, ties by player id order". The lock is taken on the host game thread, so exactly one wins; the tie order is the engine's connection order, not a rule I can enforce. | Accept: nobody can observe the difference. |
| Q13 | ~~Old save files have no `DialogueSeen` record.~~ **Closed in v2:** `restoreWorldParticipant` returns OK when the file has no record for the key (only a Verbose log), so old saves load. T11 still proves it. | |
| Q14 | **A guest may see the Talk prompt at a HostOnly NPC.** A guest does not load the tree for a prompt check (F6), so it cannot read `whoCanTalk`; the host refuses with HostOnly when the guest presses. R11 3.3a says a refused Talk shows no prompt. | Either accept (the refusal line explains it), or expose `whoCanTalk` through `IBPI_DialogueNpc` and let R16 store it on the NPC (a replicated or placed value), so the guest can hide the prompt. |
| Q15 | ~~Framework_v14 vs v13.~~ **Closed:** I compared all 43 documents of `Framework_v14.zip` with `Framework_v13.rar` after converting them to text; every file is byte-identical, so R11, B18 and the Tag Registry are the same in both. | |

---

## TODO_README (text ready to copy into Developer Notes)

```
TODO_README — Dialogue Framework (Doc R11)

STATUS: C++ guide v1 written, not compiled. Code in the guide: enums, structs, tags, settings, tree asset + validator,
rules, component, seen-nodes save participant, screen base class, test NPC, dev commands, automation tests.

OPEN WORK, AND WHICH FRAMEWORK BLOCKS IT
- R16 NPC base actor: implement IBPI_DialogueNpc, the Talk interaction, hold the tree, call endConversationOfNpc on death.
  Until then only ADialogueTestNpc can be talked to. (Blocks everything in the real game.)
- B12 AI: IsPlayerHunted replaces FDialogueSeams::isPlayerHunted (EnemyAware check is a stand-in returning false).
- R09 Audio: voice playback, Audio.Voice.Ended result, voice pool check in the validator. Dormant (text first).
- B21 + Doc02 19.2: the NPCVoice event has no field for the voice tag (Q6).
- B20 Session: replace the AAwakenGameMode::Logout call with a Session.PlayerLeft listener.
- R17: call endConversationOfNpc(…, SceneTookNPC); Talk refused with Busy while a scene owns the NPC.
- B15: a volume start calls startDialogue and waits on refusal.
- R07: lock locomotion while the replicated tag is set (nothing reads it today) (Q9).
- R12: canRegisterToSleep must read the tag (Q10).
- B17: W_Dialogue Blueprint, UI.Screen.Dialogue registry row, Dialogue input-mode mapping context (Step 14.4).

DOCUMENT AMENDMENTS TO MAKE
- R11 section 4 and 9: add E_DialogueSpeaker, UDialogueSettings, FDialogueRules, FDialogueTreeValidator, FDialogueSeams,
  UDialogueSaveParticipant, UDialogueScreenWidget, IBPI_DialogueNpc, the test files (Q7). R11 3.3: one StartDialogue for Talk and volume (G1).
- B19 GameState table: add the Dialogue save participant (G3). B06 restore table: step 12b (saveKey DialogueSeen).
- R16 3.3: BeginDialogue -> StartDialogue. Tag Registry: Dialogue.EndReason.* has nine tags, two PROPOSED.
- R10: key convention for responses (G6). DT_ReasonText rows for HostOnly, Busy, EnemyAware, Cooldown.
- R11 3.8 first bullet: "granting nodes reached", not "reached nodes" (G3, Q2). R06 guide: isGrantableTag is now a public static (Step 8.0).

DESIGNER DECISIONS NEEDED: G1-G12 (section 0.4) and Q1-Q12, Q14 (Q13 and Q15 are closed).
```

---

## Checklist before this guide is accepted (Doc02 20.7)

- [x] No PascalCase variable or function declared by the project, and no `b` prefix on any boolean (`isOpen`, `isSessionOpen`, `hasLastPress`, `shouldNotify`, `shouldMarkSeen`).
- [x] Every enum is `E_`, struct `FS_`, interface `UBPI_`/`IBPI_`, tag variable `T_`. `FDialogueRules`, `FDialogueTreeValidator`, `FDialogueSeams` and `FDialogueStartProbe` are plain C++ helper structs with no reflection, named like `FInteractionRules` and `FInteractionRequestProbe`.
- [x] Enum values are PascalCase; tag strings are unchanged.
- [x] Files To Create follows the `00Enums`–`03Interfaces` layout, one file per category.
- [x] Braces follow 20.4 (`){`, `}` alone, `}else{`, always present).
- [x] Names Unreal forces, used as defined (20.5): `BeginPlay`, `EndPlay`, `PostActorCreated`, `PostEditImport`, `IsDataValid`, `GetPrimaryAssetId`, `NativeOnActivated`, `NativeOnDeactivated`, `NativeOnHandleBackAction`, `_Implementation` functions, `Execute_…`, `OutLifetimeProps` (not used: the component has no replicated properties).
- [ ] **Compiled.** No. First compile will show the `VERIFY` lines: `APlayerState::GetOwningController`, `AActor::OnEndPlay` binding and unbinding, the second parameter of `TSet::Add`, and the console command in T23.
