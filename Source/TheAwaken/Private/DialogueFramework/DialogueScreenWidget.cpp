// Private/DialogueFramework/DialogueScreenWidget.cpp
#include "DialogueFramework/DialogueScreenWidget.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

UDialogueScreenWidget::UDialogueScreenWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    screenTag = T_UI_Screen_Dialogue.GetTag();
    inputMode = E_UIInputMode::Dialogue;   // advance, choose and Back only; no item use (B17 3.3)
    backCloses = false;                    // Back asks the host instead of closing locally
}

UDialogueComponent* UDialogueScreenWidget::findComponent() const{
    return UDialogueComponent::findForPlayer(GetOwningPlayer());
}

void UDialogueScreenWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    nodeHandle = UGameplayMessageSubsystem::Get(this).RegisterListener(T_Dialogue_NodeReached.GetTag(), this, &UDialogueScreenWidget::onNodeReached);
    // The first node arrived before this screen existed: read it now.
    const UDialogueComponent* component = findComponent();
    if(component != nullptr && component->getPresentation().isOpen){
        onPresentation(component->getPresentation());
    }
}

void UDialogueScreenWidget::NativeOnDeactivated(){
    nodeHandle.Unregister();

    // F2. Every local close path ends here: Back (already asked), closeAction, a Blueprint call of Request Close, the manager.
    // But a Common UI stack also deactivates a screen that is merely COVERED by another screen, and that must not end the
    // conversation. closeScreen removes the screen from the manager BEFORE it removes the widget, so isScreenOpen is false here
    // only when the screen was really closed.
    bool isStillOpen = false;
    if(const ULocalPlayer* localPlayer = GetOwningLocalPlayer()){
        const ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
        isStillOpen = manager != nullptr && manager->isScreenOpen(screenTag);
    }
    if(!isStillOpen && GetOwningPlayer() != nullptr){
        // If the host ended the conversation first, clientEnded / clearLocalState already reset localPresentation (they do it BEFORE
        // raising Completed), so this finds it closed and asks for nothing.
        UDialogueComponent* component = findComponent();
        if(component != nullptr && component->getPresentation().isOpen){
            component->requestClose();
        }
    }
    Super::NativeOnDeactivated();
}

void UDialogueScreenWidget::onNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message){
    const UDialogueComponent* component = findComponent();
    if(component == nullptr || message.player != GetOwningPlayerState()){
        return;
    }
    onPresentation(component->getPresentation());
}

void UDialogueScreenWidget::advance(){
    if(UDialogueComponent* component = findComponent()){
        component->requestAdvance();
    }
}

void UDialogueScreenWidget::chooseResponse(FName responseId){
    if(UDialogueComponent* component = findComponent()){
        component->requestChoose(responseId);
    }
}

bool UDialogueScreenWidget::NativeOnHandleBackAction(){
    if(UDialogueComponent* component = findComponent()){
        component->requestClose();
    }
    return true;
}
