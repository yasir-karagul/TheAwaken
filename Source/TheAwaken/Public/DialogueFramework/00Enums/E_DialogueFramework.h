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
