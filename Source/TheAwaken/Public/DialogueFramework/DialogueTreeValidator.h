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
