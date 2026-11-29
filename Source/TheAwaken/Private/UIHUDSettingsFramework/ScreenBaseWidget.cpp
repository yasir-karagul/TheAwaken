#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "Input/CommonUIInputTypes.h"

UScreenBaseWidget::UScreenBaseWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    bIsBackHandler = true;
}

// GUIDE CHOICE (PROPOSED): Menu and Dialogue screens give Common UI the Menu input mode (cursor shown,
// nothing reaches the world). Screen screens give All (cursor shown, game input still flows; the mapping
// contexts decide which game actions flow). Gameplay, Build, Scene and Loading have no activatable screen
// on top, so Common UI falls back to its game mode and the mapping contexts do the blocking.
TOptional<FUIInputConfig> UScreenBaseWidget::GetDesiredInputConfig() const{
    if(inputMode == E_UIInputMode::Menu || inputMode == E_UIInputMode::Dialogue){
        return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
    }
    if(inputMode == E_UIInputMode::Screen){
        return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture);
    }
    return TOptional<FUIInputConfig>();
}

void UScreenBaseWidget::requestClose(){
    ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    if(localPlayer == nullptr){
        return;
    }
    ULocalUIManager* manager = localPlayer->GetSubsystem<ULocalUIManager>();
    if(manager != nullptr){
        manager->closeScreen(screenTag);
    }
}

bool UScreenBaseWidget::NativeOnHandleBackAction(){
    if(backCloses){
        requestClose();
    }
    return true;
}

void UScreenBaseWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(closeAction != nullptr){
        FBindUIActionArgs args(closeAction, FSimpleDelegate::CreateUObject(this, &UScreenBaseWidget::requestClose));
        closeBindingHandle = RegisterUIActionBinding(args);
    }
}

void UScreenBaseWidget::NativeOnDeactivated(){
    closeBindingHandle.Unregister();
    Super::NativeOnDeactivated();
}
