#include "UIHUDSettingsFramework/JoinFailedWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "LocalizationFramework/LocalizationBlueprintLibrary.h"
#include "Engine/LocalPlayer.h"
#include "GameplayTagContainer.h"

void UJoinFailedWidget::NativeOnActivated(){
    Super::NativeOnActivated();

    ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    ULocalUIManager* manager = (localPlayer != nullptr) ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    const FGameplayTag reason = (manager != nullptr) ? manager->getLastJoinFailReason() : FGameplayTag();
    // An empty tag still gives a text: the localization service shows its fallback for an unknown reason.
    onReasonKnown(ULocalizationBlueprintLibrary::getLocalizedReason(this, reason));
}
