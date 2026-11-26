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
