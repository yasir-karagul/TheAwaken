#include "UIHUDSettingsFramework/ServerLobbyWidget.h"
#include "UIHUDSettingsFramework/PlayerRowWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "HAL/PlatformApplicationMisc.h"

namespace{
    ULocalUIManager* lobbyManager(const UUserWidget* widget){
        ULocalPlayer* localPlayer = widget->GetOwningLocalPlayer();
        return (localPlayer != nullptr) ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    }

    USessionSubsystem* lobbySession(const UObject* context){
        UGameInstance* gameInstance = getUIGameInstance(context);
        return (gameInstance != nullptr) ? gameInstance->GetSubsystem<USessionSubsystem>() : nullptr;
    }
}

void UServerLobbyWidget::registerWidgets(UPanelWidget* playersList, UTextBlock* inviteLinkText, UWidget* invitePanel, UWidget* startButton){
    playersBox = playersList;
    inviteText = inviteLinkText;
    inviteBox = invitePanel;
    startWidget = startButton;
}

void UServerLobbyWidget::NativeOnActivated(){
    Super::NativeOnActivated();
    if(playersBox == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Server lobby: registerWidgets was not called (Event Construct)"), *getUIRoleName(GetWorld()));
    }
    leaving = false;
    shownIds.Reset();
    if(inviteText != nullptr){
        inviteText->SetText(FText::GetEmpty());   // the link shows only after Invite is pressed
    }
    applyRole();
    refreshPlayers();
    stopTicker();
    tickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UServerLobbyWidget::tickLobby), 0.5f);
}

void UServerLobbyWidget::NativeOnDeactivated(){
    stopTicker();
    Super::NativeOnDeactivated();
}

void UServerLobbyWidget::stopTicker(){
    if(tickerHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(tickerHandle);
        tickerHandle.Reset();
    }
}

// Core ticker, not a world timer: the world may be paused while a menu is open.
bool UServerLobbyWidget::tickLobby(float deltaTime){
    if(leaving){
        return true;
    }
    USessionSubsystem* session = lobbySession(this);
    const bool lobbyOpen = session != nullptr
        && session->getPhase() == E_SessionPhase::Lobby
        && (session->isHost() || session->isWaitingForStart());
    if(!lobbyOpen){
        // The world is starting, the room ended, or the guest was removed: this screen has nothing left to show.
        leaving = true;
        requestClose();
        return false;
    }
    refreshPlayers();
    return true;
}

void UServerLobbyWidget::applyRole(){
    USessionSubsystem* session = lobbySession(this);
    hostView = (session != nullptr && session->isHost());
    if(inviteBox != nullptr){
        inviteBox->SetVisibility(hostView ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    if(startWidget != nullptr){
        startWidget->SetVisibility(hostView ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UServerLobbyWidget::refreshPlayers(){
    if(playersBox == nullptr){
        return;
    }
    USessionSubsystem* session = lobbySession(this);
    if(session == nullptr){
        return;
    }
    const TArray<FS_PlayerSlot> players = session->getConnectedPlayers();

    // The host's own identity: its row has no Remove and no Ban.
    FString ownId;
    if(UGameInstance* gameInstance = getUIGameInstance(this)){
        if(USessionHandshakeSubsystem* handshake = gameInstance->GetSubsystem<USessionHandshakeSubsystem>()){
            ownId = USessionHandshakeSubsystem::normalizePeerId(handshake->getLocalIdentity().primaryId);
        }
    }

    TArray<FString> ids;
    for(const FS_PlayerSlot& player : players){
        ids.Add(USessionHandshakeSubsystem::normalizePeerId(player.identityId));
    }
    if(ids == shownIds && playersBox->GetChildrenCount() == ids.Num()){
        return;   // nobody joined or left: leave the rows (and the focus on them) alone
    }
    shownIds = ids;
    playersBox->ClearChildren();
    if(rowClass == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Server lobby: rowClass is not set in Class Defaults"), *getUIRoleName(GetWorld()));
        return;
    }
    for(int32 index = 0; index < players.Num(); ++index){
        UPlayerRowWidget* row = CreateWidget<UPlayerRowWidget>(this, rowClass);
        if(row == nullptr){
            continue;
        }
        const bool canModerate = hostView && ids[index] != ownId;
        row->setPlayer(ids[index], FText::FromString(players[index].displayName), canModerate);
        row->onRemoveRequested.AddDynamic(this, &UServerLobbyWidget::onRemove);
        row->onBanRequested.AddDynamic(this, &UServerLobbyWidget::onBan);
        UPanelSlot* panelSlot = playersBox->AddChild(row);
        if(UVerticalBoxSlot* boxSlot = Cast<UVerticalBoxSlot>(panelSlot)){
            boxSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
        }
    }
}

UWidget* UServerLobbyWidget::getFirstRow() const{
    return (playersBox != nullptr && playersBox->GetChildrenCount() > 0) ? playersBox->GetChildAt(0) : nullptr;
}

void UServerLobbyWidget::onRemove(const FString& identityId){
    USessionSubsystem* session = lobbySession(this);
    if(session == nullptr){
        return;
    }
    const FS_SessionResult result = session->removePlayer(identityId);
    if(!result.success){
        showFailure(result.failReasonTag);
    }
    refreshPlayers();
}

void UServerLobbyWidget::onBan(const FString& identityId){
    USessionSubsystem* session = lobbySession(this);
    if(session == nullptr){
        return;
    }
    const FS_SessionResult result = session->banPlayer(identityId);
    if(!result.success){
        showFailure(result.failReasonTag);
    }
    refreshPlayers();
}

void UServerLobbyWidget::copyInvite(){
    USessionSubsystem* session = lobbySession(this);
    if(session == nullptr){
        return;
    }
    const FString link = session->getInviteLink();
    if(link.IsEmpty()){
        return;
    }
    FPlatformApplicationMisc::ClipboardCopy(*link);
    if(inviteText != nullptr){
        inviteText->SetText(FText::FromString(link));
    }
}

void UServerLobbyWidget::startServer(){
    USessionSubsystem* session = lobbySession(this);
    UGameInstance* gameInstance = getUIGameInstance(this);
    UGameFlowSubsystem* gameFlow = (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameFlowSubsystem>() : nullptr;
    if(session == nullptr || gameFlow == nullptr || !hostView){
        return;
    }
    // A new world: the lobby is opened only by the New Game screen, which stored the settings (setPendingNewGameSettings).
    const FS_SessionResult result = session->startServer(true, gameFlow->getPendingNewGameSettings());
    if(!result.success){
        showFailure(result.failReasonTag);
    }
    // On success the phase becomes Starting; the loading cover takes over and the ticker closes this screen.
}

void UServerLobbyWidget::leaveLobby(){
    USessionSubsystem* session = lobbySession(this);
    if(session != nullptr){
        const FS_SessionResult result = session->leaveSession();
        if(!result.success){
            showFailure(result.failReasonTag);
            return;   // e.g. the world is already loading: stay
        }
    }
    leaving = true;
    requestClose();
}

bool UServerLobbyWidget::NativeOnHandleBackAction(){
    leaveLobby();   // Back must end the room, not only hide the screen
    return true;
}

void UServerLobbyWidget::showFailure(const FGameplayTag& reasonTag) const{
    ULocalUIManager* manager = lobbyManager(this);
    if(manager != nullptr && reasonTag.IsValid()){
        manager->showRefusal(reasonTag);
    }
}
