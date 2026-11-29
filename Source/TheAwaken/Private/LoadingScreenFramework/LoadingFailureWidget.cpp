#include "LoadingScreenFramework/LoadingFailureWidget.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace{

    ULoadingScreenSubsystem* getLoadingSubsystem(const UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
    }

}

ULoadingFailureWidget::ULoadingFailureWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    SetVisibility(ESlateVisibility::Visible);   // eats clicks so nothing under the dialogue can be pressed
}

TOptional<FUIInputConfig> ULoadingFailureWidget::GetDesiredInputConfig() const{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

void ULoadingFailureWidget::pressTryAgain(){
    ULoadingScreenSubsystem* loading = getLoadingSubsystem(GetWorld());
    if(loading != nullptr){
        loading->chooseFailureAction(E_LoadingFailChoice::TryAgain);
    }
}

void ULoadingFailureWidget::pressReturnToMenu(){
    ULoadingScreenSubsystem* loading = getLoadingSubsystem(GetWorld());
    if(loading != nullptr){
        loading->chooseFailureAction(E_LoadingFailChoice::ReturnToMainMenu);
    }
}
