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
