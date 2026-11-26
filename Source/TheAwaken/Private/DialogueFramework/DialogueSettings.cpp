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
