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
