#include "LoadingScreenFramework/LoadingCoverWidget.h"

ULoadingCoverWidget::ULoadingCoverWidget(const FObjectInitializer& objectInitializer) : Super(objectInitializer){
    SetVisibility(ESlateVisibility::Visible);   // a visible widget eats clicks, so nothing under the cover can be pressed
}

TOptional<FUIInputConfig> ULoadingCoverWidget::GetDesiredInputConfig() const{
    // UI-only input blocks the game; permanent capture with the hide flag hides the cursor. *Verify* the constructor overload against 5.8.
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::CapturePermanently, EMouseLockMode::DoNotLock, true);
}
