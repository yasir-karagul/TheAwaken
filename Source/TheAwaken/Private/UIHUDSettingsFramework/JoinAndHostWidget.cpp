#include "UIHUDSettingsFramework/JoinAndHostWidget.h"
#include "UIHUDSettingsFramework/ServerRowWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "CommonButtonBase.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableText.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

namespace{
    ULocalUIManager* joinHostManager(const UUserWidget* widget){
        ULocalPlayer* localPlayer = widget->GetOwningLocalPlayer();
        return (localPlayer != nullptr) ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    }

    USessionSubsystem* joinHostSession(const UObject* context){
        UGameInstance* gameInstance = getUIGameInstance(context);
        return (gameInstance != nullptr) ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    }
}

void UJoinAndHostWidget::registerWidgets(UPanelWidget* serversList, UEditableText* inviteLink, UWidget* passwordPanel, UEditableText* passwordText, UCommonButtonBase* joinServerBtn, UCommonButtonBase* joinLinkBtn){
    serversBox = serversList;
    inviteLinkField = inviteLink;
    passwordOverlay = passwordPanel;
    passwordField = passwordText;
    joinServerButton = joinServerBtn;
    joinLinkButton = joinLinkBtn;
    hidePassword();
    updateButtons();
}

void UJoinAndHostWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(serversBox == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Join and host: registerWidgets was not called (Event Construct)"), *getUIRoleName(GetWorld()));
    }
    // Also the way back from the join-failed screen: the buttons work again and the list is read again.
    setJoining(false);
    hidePassword();
    refreshServers();
}

void UJoinAndHostWidget::NativeDestruct(){
    stopWatchingForLobby();
    ++refreshToken;   // a callback that arrives later finds a different token
    Super::NativeDestruct();
}

void UJoinAndHostWidget::refreshServers(){
    const int32 token = ++refreshToken;
    selectedIndex = INDEX_NONE;
    rooms.Reset();
    if(serversBox != nullptr){
        serversBox->ClearChildren();
    }
    updateButtons();

    USessionSubsystem* session = joinHostSession(this);
    if(session == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Join and host: no SessionSubsystem"), *getUIRoleName(GetWorld()));
        return;
    }
    TWeakObjectPtr<UJoinAndHostWidget> weakThis(this);
    session->findOpenSessions([weakThis, token](const TArray<FS_RoomInfo>& found){
        UJoinAndHostWidget* self = weakThis.Get();
        if(self == nullptr || self->refreshToken != token){
            return;   // the screen is gone or a newer refresh runs
        }
        self->showRooms(found);
    });
}

void UJoinAndHostWidget::showRooms(const TArray<FS_RoomInfo>& found){
    rooms = found;
    selectedIndex = INDEX_NONE;
    if(serversBox != nullptr){
        serversBox->ClearChildren();
        if(rowClass == nullptr){
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Join and host: rowClass is not set in Class Defaults"), *getUIRoleName(GetWorld()));
        }else{
            for(int32 index = 0; index < rooms.Num(); ++index){
                UServerRowWidget* row = CreateWidget<UServerRowWidget>(this, rowClass);
                if(row == nullptr){
                    continue;
                }
                row->setRoom(rooms[index], index);
                row->onPicked.AddDynamic(this, &UJoinAndHostWidget::onRowPicked);
                UPanelSlot* panelSlot = serversBox->AddChild(row);
                if(UVerticalBoxSlot* boxSlot = Cast<UVerticalBoxSlot>(panelSlot)){
                    boxSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
                }
            }
        }
    }
    updateButtons();
}

UWidget* UJoinAndHostWidget::getFirstRow() const{
    return (serversBox != nullptr && serversBox->GetChildrenCount() > 0) ? serversBox->GetChildAt(0) : nullptr;
}

void UJoinAndHostWidget::onRowPicked(int32 rowIndex){
    if(isJoining || !rooms.IsValidIndex(rowIndex)){
        return;
    }
    selectedIndex = rowIndex;
    if(serversBox != nullptr){
        for(int32 index = 0; index < serversBox->GetChildrenCount(); ++index){
            if(UServerRowWidget* row = Cast<UServerRowWidget>(serversBox->GetChildAt(index))){
                row->SetIsSelected(row->getRowIndex() == rowIndex, false);
            }
        }
    }
    updateButtons();
}

void UJoinAndHostWidget::joinSelected(){
    if(isJoining || !rooms.IsValidIndex(selectedIndex)){
        return;
    }
    if(rooms[selectedIndex].hasPassword){
        showPassword();
        return;
    }
    joinRoom(rooms[selectedIndex], FString());
}

void UJoinAndHostWidget::confirmPassword(){
    if(isJoining || !rooms.IsValidIndex(selectedIndex)){
        hidePassword();
        return;
    }
    const FString password = (passwordField != nullptr) ? passwordField->GetText().ToString() : FString();
    hidePassword();   // clears the field: the password is not kept in the widget
    joinRoom(rooms[selectedIndex], password);
}

void UJoinAndHostWidget::cancelPassword(){
    hidePassword();
}

void UJoinAndHostWidget::joinFromLink(){
    if(isJoining){
        return;
    }
    const FString link = (inviteLinkField != nullptr) ? inviteLinkField->GetText().ToString().TrimStartAndEnd() : FString();
    if(link.IsEmpty()){
        return;
    }
    USessionSubsystem* session = joinHostSession(this);
    if(session == nullptr){
        return;
    }
    const FS_SessionResult result = session->joinByLink(link);
    if(!result.success){
        showFailure(result.failReasonTag);
        return;
    }
    setJoining(true);
}

void UJoinAndHostWidget::joinRoom(const FS_RoomInfo& room, const FString& password){
    USessionSubsystem* session = joinHostSession(this);
    if(session == nullptr){
        return;
    }
    const FS_SessionResult result = session->joinSession(room, password);
    if(!result.success){
        showFailure(result.failReasonTag);
        return;
    }
    setJoining(true);   // the answer comes later: a refusal opens the join-failed screen, an acceptance is handled in the lobby step
}

void UJoinAndHostWidget::showPassword(){
    if(passwordField != nullptr){
        passwordField->SetText(FText::GetEmpty());
    }
    if(passwordOverlay != nullptr){
        passwordOverlay->SetVisibility(ESlateVisibility::Visible);
    }
    if(passwordField != nullptr){
        passwordField->SetKeyboardFocus();
    }
}

void UJoinAndHostWidget::hidePassword(){
    if(passwordField != nullptr){
        passwordField->SetText(FText::GetEmpty());
    }
    if(passwordOverlay != nullptr){
        passwordOverlay->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UJoinAndHostWidget::setJoining(bool joining){
    isJoining = joining;
    updateButtons();
    if(joining){
        startWatchingForLobby();
    }else{
        stopWatchingForLobby();
    }
}

void UJoinAndHostWidget::startWatchingForLobby(){
    stopWatchingForLobby();
    watchHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UJoinAndHostWidget::tickWatch), 0.25f);
}

void UJoinAndHostWidget::stopWatchingForLobby(){
    if(watchHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(watchHandle);
        watchHandle.Reset();
    }
}

// Core ticker, not a world timer: the world may be paused while a menu is open.
bool UJoinAndHostWidget::tickWatch(float deltaTime){
    USessionSubsystem* session = joinHostSession(this);
    if(session == nullptr || session->getPhase() == E_SessionPhase::Idle){
        return false;   // the join ended without a room (a refusal opens the join-failed screen by itself)
    }
    if(!session->isWaitingForStart()){
        return true;    // the answer has not come yet, or the world is already loading
    }
    watchHandle.Reset();   // returning false removes the ticker: forget the handle
    ULocalUIManager* manager = joinHostManager(this);
    FGameplayTag refusal;
    if(manager == nullptr || !manager->openScreen(T_UI_Screen_ServerLobby, FGuid(), refusal)){
        showFailure(refusal);
    }
    return false;
}

void UJoinAndHostWidget::updateButtons(){
    if(joinServerButton != nullptr){
        joinServerButton->SetIsEnabled(!isJoining && rooms.IsValidIndex(selectedIndex));
    }
    if(joinLinkButton != nullptr){
        joinLinkButton->SetIsEnabled(!isJoining);
    }
    if(inviteLinkField != nullptr){
        inviteLinkField->SetIsEnabled(!isJoining);
    }
}

void UJoinAndHostWidget::showFailure(const FGameplayTag& reasonTag) const{
    // The version courtesy check of joinSession already raised the join-failed screen: do not show the same refusal twice.
    if(reasonTag.IsValid() && reasonTag == T_Session_JoinFailReason_VersionMismatch.GetTag()){
        return;
    }
    ULocalUIManager* manager = joinHostManager(this);
    if(manager != nullptr && reasonTag.IsValid()){
        manager->showRefusal(reasonTag);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Join and host refused: %s"), *getUIRoleName(GetWorld()), *reasonTag.ToString());
    }
}
