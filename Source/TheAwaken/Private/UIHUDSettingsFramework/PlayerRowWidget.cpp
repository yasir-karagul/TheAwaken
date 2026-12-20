#include "UIHUDSettingsFramework/PlayerRowWidget.h"

void UPlayerRowWidget::setPlayer(const FString& newIdentityId, const FText& displayName, bool canModerate){
    identityId = newIdentityId;
    onPlayerSet(displayName, canModerate);
}

void UPlayerRowWidget::requestRemove(){
    onRemoveRequested.Broadcast(identityId);
}

void UPlayerRowWidget::requestBan(){
    onBanRequested.Broadcast(identityId);
}
