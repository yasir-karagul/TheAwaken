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
