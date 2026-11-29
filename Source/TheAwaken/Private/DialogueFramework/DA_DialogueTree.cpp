// Private/DialogueFramework/DA_DialogueTree.cpp
#include "DialogueFramework/DA_DialogueTree.h"
#if WITH_EDITOR
#include "DialogueFramework/DialogueTreeValidator.h"
#include "DialogueFramework/DialogueSettings.h"
#include "LocalizationFramework/LocalizationKeyValidator.h"
#include "LocalizationFramework/00Enums/E_LocalizationFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "Misc/DataValidation.h"
#endif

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
