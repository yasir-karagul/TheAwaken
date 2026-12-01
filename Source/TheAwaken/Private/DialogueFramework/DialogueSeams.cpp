// Private/DialogueFramework/DialogueSeams.cpp
#include "DialogueFramework/DialogueSeams.h"
#include "DialogueFramework/DialogueComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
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
    return UAINPCLibrary::isPlayerHunted(player);   // Doc B12 3.22: any hostile aware of the player, any distance (S5-F02)
}

void FDialogueSeams::raiseNpcVoiceEvent(const UObject* worldContext, const AActor* npc, const FGameplayTag& voiceLineTag, AController* talker){
    // TODO_R09_B21: raise Cosmetic.Event.Interaction.NPCVoice with excludePlayer = talker. Blocked by question Q6.
    UE_LOG(LogAwakenDialogue, Verbose, TEXT("NPC voice event (stand-in): %s says %s"), *GetNameSafe(npc), *voiceLineTag.ToString());
}
