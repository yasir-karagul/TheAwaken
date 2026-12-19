#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "ServerLobbyWidget.generated.h"

class UPanelWidget;
class UPlayerRowWidget;
class UTextBlock;
class UWidget;

// UI.Screen.ServerLobby (Step 12.2.8, D-79). GUIDE CHOICE, PROPOSED. One screen for two people:
//  - the host (opened by W_NewGameSetup after createServer): Invite, the players in the room, Remove and Ban, Start Server, Back;
//  - a guest whose join was accepted while the host has not started yet (USessionSubsystem::isWaitingForStart): only Back (leave).
// Joins and leaves in the room raise no message (the lobby phase only refreshes the room), so the list is read again twice a second
// while the screen is open. The screen closes by itself when the lobby is over (world starting, room ended, guest kicked).
UCLASS(Abstract)
class THEAWAKEN_API UServerLobbyWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The row Blueprint (W_PlayerRow, parent UPlayerRowWidget). Set it in Class Defaults. DEFERRED with the other Class Defaults.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ServerLobby")
    TSubclassOf<UPlayerRowWidget> rowClass;

    // Event Construct calls this once with four Designer widgets (Is Variable on).
    // playersList = VB_Players, inviteLinkText = Txt_InviteLink, invitePanel = HB_Invite, startButton = Btn_StartServer.
    UFUNCTION(BlueprintCallable, Category="ServerLobby")
    void registerWidgets(UPanelWidget* playersList, UTextBlock* inviteLinkText, UWidget* invitePanel, UWidget* startButton);

    // Btn_Invite click: copies the invite link to the clipboard and shows it in Txt_InviteLink.
    UFUNCTION(BlueprintCallable, Category="ServerLobby")
    void copyInvite();

    // Btn_StartServer click: starts the new world with the settings the New Game screen stored.
    UFUNCTION(BlueprintCallable, Category="ServerLobby")
    void startServer();

    // Btn_Back click: the host closes the room, a guest leaves it, then the screen closes. Back (Esc, B) does the same.
    UFUNCTION(BlueprintCallable, Category="ServerLobby")
    void leaveLobby();

    // The first row, or null: for GetDesiredFocusTarget (which then falls back to Btn_StartServer or Btn_Back).
    UFUNCTION(BlueprintPure, Category="ServerLobby")
    UWidget* getFirstRow() const;

    // True on the host's screen: for GetDesiredFocusTarget.
    UFUNCTION(BlueprintPure, Category="ServerLobby")
    bool isHostView() const{ return hostView; }

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;
    virtual bool NativeOnHandleBackAction() override;

private:
    bool tickLobby(float deltaTime);
    void refreshPlayers();
    void applyRole();
    void stopTicker();

    UFUNCTION()
    void onRemove(const FString& identityId);

    UFUNCTION()
    void onBan(const FString& identityId);

    void showFailure(const FGameplayTag& reasonTag) const;

    UPROPERTY(Transient) TObjectPtr<UPanelWidget> playersBox;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> inviteText;
    UPROPERTY(Transient) TObjectPtr<UWidget> inviteBox;
    UPROPERTY(Transient) TObjectPtr<UWidget> startWidget;

    // Row identities currently shown, in order: the list is rebuilt only when this changes.
    TArray<FString> shownIds;
    bool hostView = true;
    bool leaving = false;
    FTSTicker::FDelegateHandle tickerHandle;
};
