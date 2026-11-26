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
